// Files for tests.
#pragma once

#include <tests/bytes.hpp>

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

namespace magarray::test {

/// A file, or only a place for one, in a new folder that exists as long as the test.
class TemporaryFile {
public:
    TemporaryFile() = default;
    explicit TemporaryFile(const Bytes& content) { append(content); }
    ~TemporaryFile() { std::filesystem::remove_all(folder_); }
    TemporaryFile(const TemporaryFile&) = delete;
    TemporaryFile& operator=(const TemporaryFile&) = delete;

    const std::filesystem::path& path() const { return path_; }

    void append(const Bytes& content) const {
        std::ofstream file(path_, std::ios::binary | std::ios::app);
        for (const std::byte b : content) {
            file.put(static_cast<char>(b));
        }
    }

private:
    static std::filesystem::path new_folder() {
        std::string name = std::filesystem::temp_directory_path() / "magarray-XXXXXX";
        EXPECT_NE(mkdtemp(name.data()), nullptr);
        return name;
    }

    std::filesystem::path folder_ = new_folder();
    std::filesystem::path path_ = folder_ / "test.bsr";
};

}  // namespace magarray::test
