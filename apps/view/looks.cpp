#include "looks.hpp"

#include "text.hpp"

#include <algorithm>
#include <array>
#include <cmath>

using namespace magarray;

namespace {

// Below this, a change is not told apart from noise.
constexpr double kSeen = 3;

double field(const SensorValues& v) {
    return size_of(v.field);
}

double change(const SensorValues& v) {
    return size_of(v.change);
}

double peak(const SensorValues& v) {
    return v.peak;
}

/// Where the largest value is, or how many sensors are beyond their range.
template <double value(const SensorValues&)>
QString largest(const BoardValues& board) {
    if (const auto beyond = std::ranges::count(board.sensors, kBeyond, value); beyond > 1) {
        return QString("Beyond the range, at %1 sensors").arg(beyond);
    }
    const auto sensor = std::ranges::max_element(board.sensors, {}, value);
    const double size = value(*sensor);
    return QString("%1, at sensor %2")
        .arg(size == kBeyond ? "Beyond the range" : "Up to " + quantity(size, "µT"))
        .arg(sensor - board.sensors.begin());
}

std::optional<Vector> direction_of_change(const SensorValues& v) {
    return v.signal >= 1 ? v.change : std::nullopt;
}

}  // namespace

double Scale::position(double value) const {
    const double low = ticks.front();
    return std::log(std::max(value, low) / low) / std::log(ticks.back() / low);
}

std::span<const Look> looks() {
    static const Scale changes{.unit = "µT", .ticks = {1, 3, 10, 30, 100, 300}};
    static const std::array table{
        Look{
            .name = "Change",
            .note = "Change of the field since the zero",
            .headline = largest<change>,
            .value = change,
            .needle = direction_of_change,
            .scale = changes,
            .least_signal = 1,
        },
        Look{
            .name = "Field",
            .note = "Field as read, with the earth's field and the sensors' offsets",
            .headline = largest<field>,
            .value = field,
            .needle = [](const SensorValues& v) { return v.field; },
            .scale = Scale{.unit = "µT", .ticks = {10, 20, 50, 100, 200, 400}},
            .as_read = true,
        },
        Look{
            .name = "Signal",
            .note = "Change since the zero ÷ noise of one reading. Gray: below 3",
            .headline =
                [](const BoardValues& board) {
                    const auto seen = [](double signal) { return signal >= kSeen; };
                    return QString("%1 of 25 sensors see it")
                        .arg(std::ranges::count_if(board.sensors, seen, &SensorValues::signal));
                },
            .value = [](const SensorValues& v) { return v.signal; },
            .needle = direction_of_change,
            .scale = Scale{.unit = "× noise", .ticks = {1, 3, 10, 30, 100, 300, 1000}},
            .least_signal = kSeen,
        },
        Look{
            .name = "Noise",
            .note = "Noise of one reading, over the last 5 s. Line: the usual noise. Pale: the "
                    "field is changing",
            .headline =
                [](const BoardValues& board) {
                    const auto& usual = board.usual_noise;
                    return usual ? QString("Usually %1, %2, %3 µT on x, y, z")
                                       .arg(digits((*usual)[0]), digits((*usual)[1]),
                                            digits((*usual)[2]))
                                 : QString("The field is changing");
                },
            .value = [](const SensorValues& v) { return std::ranges::max(v.noise); },
        },
        Look{
            .name = "Peak",
            .note = "Largest change since the zero",
            .headline = largest<peak>,
            .value = peak,
            .scale = changes,
        },
    };
    return table;
}
