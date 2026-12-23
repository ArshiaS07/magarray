// The boards' messages, made for tests.
#pragma once

#include <tests/bytes.hpp>

#include <cstddef>
#include <cstdint>

namespace magarray::test {

/// With the lowest bit of one byte changed.
inline Bytes damaged(Bytes b, std::size_t index) {
    b.at(index) ^= std::byte{0x01};
    return b;
}

/// type | id | length | payload | sum, behind its sync.
inline Bytes message(const Bytes& sync, int type, int id, const Bytes& payload) {
    const Bytes body =
        bytes({type, id}) + number(static_cast<std::uint16_t>(payload.size())) + payload;
    std::uint16_t sum = 0;
    for (const std::byte b : body) {
        sum = static_cast<std::uint16_t>(sum + std::to_integer<int>(b));
    }
    return sync + body + number(sum);
}

inline Bytes frame(int board, const Bytes& payload, int type = 0x54) {
    return message(bytes({0xFA, 0x70}), type, board, payload);
}

inline Bytes envelope(int channel, const Bytes& content) {
    return message(bytes({0xAD, 0x69}), 0xAA, channel, content);
}

}  // namespace magarray::test
