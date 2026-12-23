// The boards' end of the serial line, for tests.
#pragma once

#include <tests/bytes.hpp>

#include <gtest/gtest.h>

#include <fcntl.h>
#include <unistd.h>

#include <array>
#include <cstddef>
#include <cstdlib>
#include <iterator>
#include <string>

namespace magarray::test {

/// A pseudo-terminal in place of the central board.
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

/// As long as a scan of a board. The recorder does not look into it.
inline Bytes message(int value) {
    return Bytes(245, static_cast<std::byte>(value));
}

}  // namespace magarray::test
