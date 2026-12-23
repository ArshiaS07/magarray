#include "plot.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <ranges>

namespace {

/// The round number (1, 2 or 5 times a power of ten) at or above `value`.
double round_up(double value) {
    const double power = std::pow(10, std::floor(std::log10(value)));
    for (const double factor : {1.0, 2.0, 5.0}) {
        if (value <= factor * power * 1.0001) {
            return factor * power;
        }
    }
    return 10 * power;
}

}  // namespace

ValueAxis fitting_axis(std::span<const Line> lines, double least_width) {
    const auto values = lines | std::views::transform(&Line::points) | std::views::join |
                        std::views::transform(&QPointF::y);
    auto [low, high] =
        values.empty() ? std::ranges::min_max_result{0.0, 0.0} : std::ranges::minmax(values);
    if (high - low < least_width) {
        const double middle = std::midpoint(low, high);
        low = middle - least_width / 2;
        high = middle + least_width / 2;
    }
    const double step = round_up((high - low) / 5);
    return {
        .low = std::floor(low / step) * step, .high = std::ceil(high / step) * step, .step = step};
}
