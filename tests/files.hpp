// Files for tests.
#pragma once

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <string>

namespace magarray::test {

/// A place for a file, in a new folder that exists as long as the test.
class TemporaryFile {
public:
    TemporaryFile() = default;
    ~TemporaryFile() { std::filesystem::remove_all(folder_); }
    TemporaryFile(const TemporaryFile&) = delete;
    TemporaryFile& operator=(const TemporaryFile&) = delete;

    const std::filesystem::path& path() const { return path_; }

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
