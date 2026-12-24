// A recording in memory, for the programs.
#pragma once

#include <magarray/scans.hpp>
#include <pl_record.hpp>

#include <cstdint>
#include <expected>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

/// All scans of a recording, by board.
class Recording {
public:
    /// The error says what is wrong with the file.
    static std::expected<Recording, std::string> open(const std::filesystem::path& path);

    /// Reads what the file has got since the last call. False if there was nothing.
    bool update();

    /// The bytes that are left, see pl::record::Reader.
    std::uint64_t unread_bytes() { return file_.unread_bytes(); }

    const pl::record::Reader& file() const { return file_; }
    const std::map<std::uint8_t, std::vector<magarray::Scan>>& boards() const { return boards_; }
    magarray::LineReport report() const { return decoder_.report(); }

private:
    explicit Recording(pl::record::Reader file);

    pl::record::Reader file_;
    magarray::ScanDecoder decoder_;
    std::map<std::uint8_t, std::vector<magarray::Scan>> boards_;
};
