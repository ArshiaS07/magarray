// A raw file in memory, for the programs.
#pragma once

#include <magarray/raw_file.hpp>
#include <magarray/scans.hpp>

#include <cstdint>
#include <expected>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

/// All scans of a raw file, by board.
class Recording {
public:
    /// The error says what is wrong with the file.
    static std::expected<Recording, std::string> open(const std::filesystem::path& path);

    /// Reads what the file has got since the last call. False if there was nothing.
    bool update();

    /// The bytes that are left, see RawFileReader.
    std::uint64_t unread_bytes() { return file_.unread_bytes(); }

    const magarray::RawFileReader& file() const { return file_; }
    const std::map<std::uint8_t, std::vector<magarray::Scan>>& boards() const { return boards_; }
    magarray::LineReport report() const { return decoder_.report(); }

private:
    explicit Recording(magarray::RawFileReader file);

    magarray::RawFileReader file_;
    magarray::ScanDecoder decoder_;
    std::map<std::uint8_t, std::vector<magarray::Scan>> boards_;
};
