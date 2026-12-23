// The boards' messages, made for tests.
#pragma once

#include <magarray/scans.hpp>

#include <tests/bytes.hpp>

#include <array>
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

using Readings = std::array<Counts, kSensors>;

/// The payload of a scan.
inline Bytes scan_payload(std::uint32_t ticks, const Readings& readings) {
    Bytes out = number(ticks);
    for (std::size_t sensor = 0; sensor < kSensors; ++sensor) {
        const auto [x, y, z] = readings[sensor];
        out = out + bytes({static_cast<int>(sensor)}) + number(x) + number(y) + number(z) +
              number(static_cast<std::int16_t>(-x / 8));
    }
    return out;
}

/// A scan as it comes out of the central board.
inline Bytes scan(std::uint32_t ticks, const Readings& readings, int board = 0, int channel = 1) {
    return envelope(channel, frame(board, scan_payload(ticks, readings)));
}

}  // namespace magarray::test
