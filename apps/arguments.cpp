#include "arguments.hpp"

#include <charconv>
#include <cstddef>
#include <memory>
#include <string_view>

namespace {

/// The number that `text` is, if it is one and greater than zero.
std::optional<double> positive_number(std::string_view text) {
    double number = 0;  // and still 0 if there is none in the text
    const char* end = std::to_address(text.end());
    const char* rest = std::from_chars(std::to_address(text.begin()), end, number).ptr;
    return rest == end && number > 0 ? std::optional(number) : std::nullopt;
}

}  // namespace

std::optional<Options> parse_options(std::span<char*> arguments) {
    Options options;
    for (std::size_t i = 1; i < arguments.size(); ++i) {
        const std::string_view argument = arguments[i];
        if (argument == "--counts-per-gauss" && i + 1 < arguments.size()) {
            const auto number = positive_number(arguments[++i]);
            if (!number) {
                return std::nullopt;
            }
            options.counts_per_gauss = *number;
        } else if (options.file.empty() && !argument.starts_with("--")) {
            options.file = argument;
        } else {
            return std::nullopt;
        }
    }
    return options.file.empty() ? std::nullopt : std::optional(options);
}
