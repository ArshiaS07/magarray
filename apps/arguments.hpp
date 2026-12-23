// What the programs share in reading their command line.
#pragma once

#include <charconv>
#include <memory>
#include <optional>
#include <string_view>

/// The number that `text` is, if it is one and greater than zero.
inline std::optional<double> positive_number(std::string_view text) {
    double number = 0;  // and still 0 if there is none in the text
    const char* end = std::to_address(text.end());
    const char* rest = std::from_chars(std::to_address(text.begin()), end, number).ptr;
    return rest == end && number > 0 ? std::optional(number) : std::nullopt;
}
