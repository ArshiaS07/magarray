// Numbers as the boards and recordings store them: least significant byte first.
#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <span>

namespace magarray {

/// The number in the first bytes of `bytes`, which must be at least sizeof(T) long.
template <std::integral T>
T read_little_endian(std::span<const std::byte> bytes) {
    std::array<std::byte, sizeof(T)> number{};
    std::ranges::copy(bytes.first<sizeof(T)>(), number.begin());
    if constexpr (std::endian::native == std::endian::big) {
        std::ranges::reverse(number);
    }
    return std::bit_cast<T>(number);
}

/// The bytes of `number`.
template <std::integral T>
std::array<std::byte, sizeof(T)> to_little_endian(T number) {
    auto bytes = std::bit_cast<std::array<std::byte, sizeof(T)>>(number);
    if constexpr (std::endian::native == std::endian::big) {
        std::ranges::reverse(bytes);
    }
    return bytes;
}

}  // namespace magarray
