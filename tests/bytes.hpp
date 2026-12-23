// Bytes for tests.
#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string_view>
#include <vector>

namespace magarray::test {

using Bytes = std::vector<std::byte>;

/// Bytes from numbers: bytes({0xAD, 0x69}).
inline Bytes bytes(std::initializer_list<int> values) {
    Bytes out;
    for (const int value : values) {
        out.push_back(static_cast<std::byte>(value));
    }
    return out;
}

inline Bytes operator+(Bytes a, const Bytes& b) {
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

/// `value` with the least significant byte first.
template <typename T>
Bytes number(T value) {
    Bytes out;
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        out.push_back(static_cast<std::byte>(static_cast<std::uint64_t>(value) >> (8 * i)));
    }
    return out;
}

inline Bytes text(std::string_view characters) {
    Bytes out;
    for (const char c : characters) {
        out.push_back(static_cast<std::byte>(c));
    }
    return out;
}

}  // namespace magarray::test
