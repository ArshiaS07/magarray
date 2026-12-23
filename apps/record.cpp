// magarray-record: stores what the boards send, and when it arrived.

#include "serial_port.hpp"

#include <magarray/raw_file.hpp>

#include <charconv>
#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>

using namespace magarray;
using namespace std::chrono_literals;

namespace {

constexpr std::string_view kUsage = "usage: magarray-record [--seconds S] [--port PATH] FILE.bsr";

/// The USB adapter of the central board, by the name that it has in every socket of the computer.
constexpr std::string_view kPort =
    "/dev/serial/by-id/usb-Silicon_Labs_CP2102_USB_to_UART_Bridge_Controller_0001-if00-port0";
constexpr std::uint32_t kBaud = 921600;  // fixed in the central board

using Seconds = std::chrono::duration<double>;

struct Options {
    std::string file;
    std::string port{kPort};
    Seconds length{std::numeric_limits<double>::infinity()};
};

/// The number that `text` is, if it is one and greater than zero.
std::optional<double> positive_number(std::string_view text) {
    double number = 0;  // and still 0 if there is none in the text
    const char* end = std::to_address(text.end());
    const char* rest = std::from_chars(std::to_address(text.begin()), end, number).ptr;
    return rest == end && number > 0 ? std::optional(number) : std::nullopt;
}

std::optional<Options> parse(std::span<char*> arguments) {
    Options options;
    for (std::size_t i = 1; i < arguments.size(); ++i) {
        const std::string_view argument = arguments[i];
        const bool has_value = i + 1 < arguments.size();
        if (argument == "--seconds" && has_value) {
            const auto seconds = positive_number(arguments[++i]);
            if (!seconds) {
                return std::nullopt;
            }
            options.length = Seconds(*seconds);
        } else if (argument == "--port" && has_value) {
            options.port = arguments[++i];
        } else if (options.file.empty() && !argument.starts_with("--")) {
            options.file = argument;
        } else {
            return std::nullopt;
        }
    }
    return options.file.empty() ? std::nullopt : std::optional(options);
}

/// The note of docs/raw-file.md.
std::string note(const std::string& port) {
    return std::format(
        R"({{"device":"magarray","port":{:?},"baud":{},"recorder":"magarray-record {}"}})", port,
        kBaud, MAGARRAY_VERSION);
}

volatile std::sig_atomic_t stop_requested = 0;

struct Outcome {
    std::uint64_t bytes = 0;
    Seconds length{};
    std::optional<std::string> error;  ///< what ended the recording too early
};

/// Stores what arrives until the time is over or a signal asks for the end.
Outcome record(SerialPort& port, RawFileWriter& file, Seconds length) {
    Outcome outcome;
    const Time start = std::chrono::steady_clock::now();
    Time shown = start;  // when the line below was written last, and with how many bytes
    std::uint64_t shown_bytes = 0;
    for (bool last = false; !last;) {
        // Then one more read: what has arrived by now may still wait there if the disk was slow.
        last = stop_requested != 0 || outcome.length >= length;
        const auto chunks = port.read(100ms);
        if (!chunks) {
            outcome.error = chunks.error();
            return outcome;
        }
        for (const Chunk& chunk : *chunks) {
            if (const auto written = file.write(chunk); !written) {
                outcome.error = written.error();
                return outcome;
            }
            outcome.bytes += chunk.bytes.size();
        }
        const Time now = std::chrono::steady_clock::now();
        outcome.length = now - start;
        if (const Seconds since = now - shown; since >= 1s) {
            const auto rate = static_cast<double>(outcome.bytes - shown_bytes) / since.count();
            std::print(stderr, "\r{:6.0f} s {:8} kB {:6.1f} kB/s{}", outcome.length.count(),
                       outcome.bytes / 1000, rate / 1000,
                       port.has_lost_bytes() ? "   bytes were lost" : "");
            shown = now;
            shown_bytes = outcome.bytes;
        }
    }
    return outcome;
}

int run(const Options& options) {
    // The file first: it holds the beginning of the recording, and the port takes times at once.
    auto file = RawFileWriter::create(options.file, note(options.port));
    if (!file) {
        std::println(stderr, "{}", file.error());
        return 1;
    }
    auto port = SerialPort::open(options.port, kBaud);
    if (!port) {
        std::filesystem::remove(options.file);
        std::println(stderr, "{}", port.error());
        return 1;
    }
    std::println(stderr, "recording {}, Ctrl-C ends it", options.port);

    const Outcome outcome = record(*port, *file, options.length);
    std::println(stderr, "");
    if (outcome.error) {
        std::println(stderr, "{}", *outcome.error);
    }
    if (outcome.bytes == 0) {
        std::filesystem::remove(options.file);
        std::println(stderr, "nothing has arrived, so there is no file");
        return 1;
    }
    std::println(stderr, "{:.1f} s, {} kB in {}{}", outcome.length.count(), outcome.bytes / 1000,
                 options.file, port->has_lost_bytes() ? ", bytes were lost" : "");
    return outcome.error ? 1 : 0;
}

}  // namespace

int main(int argc, char** argv) {
    const auto options = parse({argv, static_cast<std::size_t>(argc)});
    if (!options) {
        std::println(stderr, "{}", kUsage);
        return 2;
    }
    // Ctrl-Z as well: a program that is only halted would leave a gap in the recording.
    for (const int signal : {SIGINT, SIGTERM, SIGHUP, SIGTSTP}) {
        static_cast<void>(std::signal(signal, [](int) { stop_requested = 1; }));
    }
    return run(*options);
}
