// The library's input: bytes from the serial port, and when they arrived.
#pragma once

#include <chrono>
#include <cstddef>
#include <vector>

namespace magarray {

/// A moment on the PC's steady clock.
using Time = std::chrono::steady_clock::time_point;

/// What one read of the serial port returned.
struct Chunk {
    Time arrival;  ///< when all of the bytes were there; may be late, but is never too early
    std::vector<std::byte> bytes;
};

/// No chunk has more bytes: what a line at 921600 baud brings in 11 s.
constexpr std::size_t kLargestChunk = std::size_t{1} << 20;

}  // namespace magarray
