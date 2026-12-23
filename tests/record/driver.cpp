// magarray-record as a whole, with a pseudo-terminal in place of the central board.
#include <magarray/raw_file.hpp>

#include <tests/bytes.hpp>
#include <tests/files.hpp>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <ranges>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

using namespace magarray;
using namespace magarray::test;
using namespace std::chrono_literals;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::Not;
using testing::StartsWith;

namespace {

/// The boards' end of the line.
class Boards {
public:
    Boards() : line_(posix_openpt(O_RDWR | O_NOCTTY | O_CLOEXEC)) {
        EXPECT_EQ(grantpt(line_), 0);
        EXPECT_EQ(unlockpt(line_), 0);
        std::array<char, 64> name{};
        EXPECT_EQ(ptsname_r(line_, name.data(), name.size()), 0);
        port_ = name.data();
    }
    ~Boards() { unplug(); }
    Boards(const Boards&) = delete;
    Boards& operator=(const Boards&) = delete;

    const std::string& port() const { return port_; }

    void send(const Bytes& bytes) const {
        EXPECT_EQ(write(line_, bytes.data(), bytes.size()), std::ssize(bytes));
    }

    void unplug() {
        if (line_ >= 0) {
            close(line_);
            line_ = -1;
        }
    }

private:
    int line_;
    std::string port_;
};

/// The program while it runs.
class Recorder {
public:
    explicit Recorder(std::vector<std::string> arguments) {
        arguments.insert(arguments.begin(), MAGARRAY_RECORD);
        auto argv = arguments |
                    std::views::transform([](std::string& argument) { return argument.data(); }) |
                    std::ranges::to<std::vector>();
        argv.push_back(nullptr);

        std::array<int, 2> pipe{};
        EXPECT_EQ(pipe2(pipe.data(), O_CLOEXEC), 0);
        posix_spawn_file_actions_t actions;
        posix_spawn_file_actions_init(&actions);
        posix_spawn_file_actions_adddup2(&actions, pipe[1], STDERR_FILENO);
        EXPECT_EQ(posix_spawn(&process_, argv[0], &actions, nullptr, argv.data(), environ), 0);
        posix_spawn_file_actions_destroy(&actions);
        close(pipe[1]);
        output_ = pipe[0];
    }
    ~Recorder() {
        if (process_ > 0) {
            kill(process_, SIGKILL);
            waitpid(process_, nullptr, 0);
        }
        close(output_);
    }
    Recorder(const Recorder&) = delete;
    Recorder& operator=(const Recorder&) = delete;

    /// Reads what the program says until `text` is in it.
    void wait_for(std::string_view text) {
        while (!messages_.contains(text) && read_messages()) {
        }
        EXPECT_THAT(messages_, HasSubstr(text));
    }

    void send_signal(int signal) const { kill(process_, signal); }

    /// Waits for the end of the program.
    int exit_code() {
        while (read_messages()) {
        }
        int status = 0;
        EXPECT_EQ(waitpid(process_, &status, 0), process_);
        process_ = -1;
        EXPECT_TRUE(WIFEXITED(status));
        return WEXITSTATUS(status);
    }

    const std::string& messages() const { return messages_; }

private:
    /// False at the end of the program.
    bool read_messages() {
        std::array<char, 1024> buffer{};
        const ssize_t size = read(output_, buffer.data(), buffer.size());
        messages_.append(buffer.data(), static_cast<std::size_t>(std::max(size, ssize_t{0})));
        return size > 0;
    }

    pid_t process_ = -1;
    int output_ = -1;
    std::string messages_;
};

/// Waits until a growing recording has `size` bytes, and says when the last of them arrived.
Time last_arrival(const TemporaryFile& file, std::size_t size) {
    auto reader = RawFileReader::open(file.path());
    EXPECT_TRUE(reader);
    Time arrival;
    for (std::size_t bytes = 0; reader && bytes < size;) {
        if (const auto chunk = reader->next()) {
            bytes += chunk->bytes.size();
            arrival = chunk->arrival;
        } else {
            std::this_thread::sleep_for(1ms);
        }
    }
    return arrival;
}

/// The bytes of a finished recording.
Bytes content(const TemporaryFile& file) {
    auto reader = RawFileReader::open(file.path());
    EXPECT_TRUE(reader);
    Bytes bytes;
    while (const auto chunk = reader->next()) {
        EXPECT_THAT(chunk->bytes, Not(IsEmpty()));
        bytes = bytes + chunk->bytes;
    }
    return bytes;
}

/// As long as a scan of a board. The recorder does not look into it.
Bytes message(int value) {
    return Bytes(245, static_cast<std::byte>(value));
}

const Bytes kMessages = message(1) + message(2);

TEST(Record, StoresWhatArrivesAndWhen) {
    const Boards boards;
    const TemporaryFile file;
    Recorder recorder({"--port", boards.port(), file.path()});
    recorder.wait_for("recording");
    Bytes sent;
    std::vector<Time::duration> delays;
    for (int i = 0; i < 6; ++i) {
        const Time now = std::chrono::steady_clock::now();
        boards.send(message(i));
        sent = sent + message(i);
        delays.push_back(last_arrival(file, sent.size()) - now);
    }
    recorder.send_signal(SIGINT);
    EXPECT_EQ(recorder.exit_code(), 0) << recorder.messages();

    EXPECT_EQ(content(file), sent);
    EXPECT_GT(std::ranges::min(delays), 0ns);
    // The computer may be busy now and then, but not every time.
    EXPECT_LT(std::ranges::min(delays | std::views::drop(1)), 20ms);
    EXPECT_THAT(RawFileReader::open(file.path())->note(),
                StartsWith(R"({"device":"magarray","port":")" + boards.port() +
                           R"(","baud":921600,"recorder":"magarray-record )"));
}

TEST(Record, SetsUpTheLine) {
    const Boards boards;
    const TemporaryFile file;
    Recorder recorder({"--port", boards.port(), file.path()});
    recorder.wait_for("recording");
    termios line{};
    const int port = open(boards.port().c_str(), O_RDWR | O_NOCTTY | O_CLOEXEC);
    EXPECT_EQ(tcgetattr(port, &line), 0);
    close(port);
    EXPECT_EQ(cfgetispeed(&line), 921600U);
    EXPECT_EQ(line.c_cflag & (CSIZE | PARENB | CSTOPB | CRTSCTS), tcflag_t{CS8});
    EXPECT_EQ(line.c_iflag & (IXON | IXOFF | ICRNL | ISTRIP), 0U);
}

TEST(Record, EndsWellWithEverySignalThatAsksForIt) {
    for (const int signal : {SIGINT, SIGTERM, SIGHUP, SIGTSTP}) {
        const Boards boards;
        const TemporaryFile file;
        Recorder recorder({"--port", boards.port(), file.path()});
        recorder.wait_for("recording");
        boards.send(kMessages);
        last_arrival(file, kMessages.size());
        recorder.send_signal(signal);
        EXPECT_EQ(recorder.exit_code(), 0) << "signal " << signal;
        EXPECT_EQ(content(file), kMessages);
    }
}

TEST(Record, EndsWhenTheTimeIsOver) {
    const Boards boards;
    const TemporaryFile file;
    Recorder recorder({"--seconds", "0.2", "--port", boards.port(), file.path()});
    recorder.wait_for("recording");
    boards.send(kMessages);
    EXPECT_EQ(recorder.exit_code(), 0) << recorder.messages();
    EXPECT_EQ(content(file), kMessages);
}

TEST(Record, KeepsTheFileIfThePortIsLost) {
    Boards boards;
    const TemporaryFile file;
    Recorder recorder({"--port", boards.port(), file.path()});
    recorder.wait_for("recording");
    boards.send(kMessages);
    last_arrival(file, kMessages.size());
    boards.unplug();
    EXPECT_EQ(recorder.exit_code(), 1);
    EXPECT_THAT(recorder.messages(), HasSubstr("the port is lost: Input/output error"));
    EXPECT_EQ(content(file), kMessages);
}

TEST(Record, KeepsTheFileIfTheDiskIsFull) {
    const Boards boards;
    const TemporaryFile file;
    const FileSizeLimit limit(1000);
    Recorder recorder({"--port", boards.port(), file.path()});
    recorder.wait_for("recording");
    boards.send(kMessages);
    last_arrival(file, kMessages.size());
    boards.send(kMessages);
    EXPECT_EQ(recorder.exit_code(), 1);
    EXPECT_THAT(recorder.messages(), HasSubstr("the file cannot grow: File too large"));
    EXPECT_EQ(content(file), kMessages);
}

TEST(Record, SaysThatBytesWereLost) {
    const Boards boards;
    const TemporaryFile file;
    Recorder recorder({"--port", boards.port(), file.path()});
    recorder.wait_for("recording");
    recorder.send_signal(SIGSTOP);
    std::jthread sender([&] { boards.send(Bytes(10'000)); });  // more than the system keeps
    std::this_thread::sleep_for(100ms);
    recorder.send_signal(SIGCONT);
    recorder.wait_for("bytes were lost");
}

TEST(Record, LeavesNoFileIfNothingArrives) {
    const Boards boards;
    const TemporaryFile file;
    Recorder recorder({"--seconds", "0.1", "--port", boards.port(), file.path()});
    EXPECT_EQ(recorder.exit_code(), 1);
    EXPECT_THAT(recorder.messages(), HasSubstr("nothing has arrived"));
    EXPECT_FALSE(std::filesystem::exists(file.path()));
}

TEST(Record, NeverReplacesARecording) {
    const Boards boards;
    const TemporaryFile file(kMessages);
    Recorder recorder({"--port", boards.port(), file.path()});
    EXPECT_EQ(recorder.exit_code(), 1);
    EXPECT_THAT(recorder.messages(), HasSubstr("File exists"));
    EXPECT_EQ(std::filesystem::file_size(file.path()), kMessages.size());
}

TEST(Record, SaysThatThePortIsMissing) {
    const TemporaryFile file;
    Recorder recorder({"--port", "/dev/no-such-port", file.path()});
    EXPECT_EQ(recorder.exit_code(), 1);
    EXPECT_THAT(recorder.messages(), HasSubstr("/dev/no-such-port cannot be opened: No such file"));
    EXPECT_FALSE(std::filesystem::exists(file.path()));
}

TEST(Record, RefusesWrongArguments) {
    for (const std::vector<std::string>& arguments : {std::vector<std::string>{},
                                                      {"a.bsr", "b.bsr"},
                                                      {"--seconds", "0", "a.bsr"},
                                                      {"--seconds", "60s", "a.bsr"},
                                                      {"--seconds", "", "a.bsr"},
                                                      {"a.bsr", "--port"},
                                                      {"--speed", "a.bsr"}}) {
        Recorder recorder(arguments);
        EXPECT_EQ(recorder.exit_code(), 2);
        EXPECT_THAT(recorder.messages(), HasSubstr("usage:"));
    }
}

}  // namespace
