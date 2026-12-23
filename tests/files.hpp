// Files for tests.
#pragma once

#include <tests/bytes.hpp>

#include <gtest/gtest.h>
#include <sys/resource.h>

#include <csignal>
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

/// As on a full disk: no file grows beyond `size` as long as this exists. Programs started
/// meanwhile inherit it.
class FileSizeLimit {
public:
    explicit FileSizeLimit(rlim_t size) {
        static_cast<void>(std::signal(SIGXFSZ, SIG_IGN));
        getrlimit(RLIMIT_FSIZE, &before_);
        const rlimit limit{.rlim_cur = size, .rlim_max = before_.rlim_max};
        setrlimit(RLIMIT_FSIZE, &limit);
    }
    ~FileSizeLimit() { setrlimit(RLIMIT_FSIZE, &before_); }
    FileSizeLimit(const FileSizeLimit&) = delete;
    FileSizeLimit& operator=(const FileSizeLimit&) = delete;

private:
    rlimit before_{};
};

}  // namespace magarray::test
