// Recordings of the serial line: every read, with the time it arrived.
//
// docs/raw-file.md describes the layout.
#pragma once

#include <magarray/chunk.hpp>

#include <chrono>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>

namespace magarray {

/// A moment in UTC.
using WallTime = std::chrono::sys_time<std::chrono::nanoseconds>;

class RawFileReader {
public:
    /// The error says what is wrong with the file.
    static std::expected<RawFileReader, std::string> open(const std::filesystem::path& path);

    /// The beginning of the recording, on two clocks.
    Time started() const { return started_; }
    WallTime started_at() const { return started_at_; }

    /// What the recorder wrote about the recording.
    const std::string& note() const { return note_; }

    /// The next read of the port, or nothing at the end of the file. The file may be growing: ask
    /// again later.
    std::optional<Chunk> next();

    /// The bytes after the last whole read. There are some if the recording was cut off, is damaged
    /// there or is still being written.
    std::uint64_t unread_bytes();

private:
    explicit RawFileReader(std::ifstream file);

    std::ifstream file_;
    std::streamoff position_ = 0;  // the end of the last whole read
    Time started_;
    WallTime started_at_;
    std::string note_;
};

class RawFileWriter {
public:
    /// Begins a recording now, in a new file. `note` is a JSON object. The error says why there is
    /// no file.
    static std::expected<RawFileWriter, std::string> create(const std::filesystem::path& path,
                                                            std::string_view note);

    /// Appends a read of the port, of at most kLargestChunk bytes. The operating system has it when
    /// this returns, so that nothing is lost if the program is killed. After an error the file is
    /// good up to the last whole read.
    std::expected<void, std::string> write(const Chunk& chunk);

private:
    explicit RawFileWriter(std::ofstream file);

    std::ofstream file_;
};

}  // namespace magarray
