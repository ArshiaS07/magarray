#include <magarray/monitor.hpp>

#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <functional>
#include <iterator>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

namespace magarray {
namespace {

using namespace std::chrono_literals;

// A working sensor has a new reading every 25 ms.
constexpr auto kSilence = 500ms;

// In 5 s windows of recordings at rest, the axes of a good sensor stay below 1.5 times the median,
// and the conspicuous ones have 2 to 4 times as much.
constexpr double kNoisy = 1.75;
constexpr double kStuck = 0.25;

// 5 s give 200 readings.
constexpr std::size_t kEnoughReadings = 100;
constexpr std::size_t kEnoughSensors = 5;

double square(double value) {
    return value * value;
}

double mean_of(std::ranges::sized_range auto&& values) {
    return std::ranges::fold_left(values, 0.0, std::plus{}) /
           static_cast<double>(std::ranges::size(values));
}

/// Measures the noise of readings in a row, of which there must be two.
///
/// It is taken from the differences of neighbors, which leave out slow changes. At rest their mean
/// square is twice the variance (the ratio of von Neumann); a changing field adds to the variance
/// only.
void measure_noise(SensorCheck& check, std::span<const Counts> readings) {
    check.at_rest = true;
    for (std::size_t axis = 0; axis < 3; ++axis) {
        const auto value = [axis](const Counts& reading) -> double { return reading[axis]; };
        const auto values = readings | std::views::transform(value);
        const double mean = mean_of(values);
        const auto deviation = [mean](double v) { return square(v - mean); };
        const auto step = [](double a, double b) { return square(b - a); };
        const double variance = mean_of(values | std::views::transform(deviation));
        const double steps = mean_of(values | std::views::pairwise_transform(step));
        check.noise[axis] = std::sqrt(steps / 2);
        check.at_rest = check.at_rest && steps >= variance;
    }
}

/// Everything about one sensor that does not depend on the others.
SensorCheck check_alone(std::span<const Scan> scans, std::size_t sensor) {
    const auto reading_of = [sensor](const Scan& scan) { return scan.readings[sensor]; };
    const auto is_new = [sensor](const Scan& scan) { return scan.updated[sensor]; };
    // What is new in the first scan came before the time that is looked at.
    const auto later = scans.subspan(1);
    const auto readings = later | std::views::filter(is_new) | std::views::transform(reading_of) |
                          std::ranges::to<std::vector>();
    const auto last = std::ranges::find_last_if(later, is_new);
    const Time end = scans.back().arrival;

    SensorCheck check;
    if (const std::chrono::duration<double> length = end - scans.front().arrival; length > 0s) {
        check.rate = static_cast<double>(readings.size()) / length.count();
    }
    if (end - (last.empty() ? scans.front() : last.front()).arrival > kSilence) {
        check.state = SensorState::silent;
    } else if (std::ranges::any_of(scans, is_ambiguous, reading_of)) {
        check.state = SensorState::saturated;
    }
    if (readings.size() >= kEnoughReadings) {
        measure_noise(check, readings);
    }
    return check;
}

std::optional<Vector> median_at_rest(std::span<const SensorCheck> checks) {
    auto noise = checks | std::views::filter(&SensorCheck::at_rest) |
                 std::views::transform(&SensorCheck::noise) | std::ranges::to<std::vector>();
    if (noise.size() < kEnoughSensors) {
        return std::nullopt;
    }
    const auto middle = noise.begin() + std::ssize(noise) / 2;
    Vector medians{};
    for (std::size_t axis = 0; axis < 3; ++axis) {
        std::ranges::nth_element(noise, middle, {}, [axis](const Vector& v) { return v[axis]; });
        medians[axis] = (*middle)[axis];
    }
    return medians;
}

/// Calls a sensor stuck or noisy if one of its axes is. The first one counts.
void judge_noise(SensorCheck& check, const Vector& usual_noise) {
    for (std::size_t axis = 0; axis < 3 && check.state == SensorState::ok; ++axis) {
        const double noise = check.noise[axis];
        const bool stuck = noise <= kStuck * usual_noise[axis];  // also when both are 0
        if (stuck || noise > kNoisy * usual_noise[axis]) {
            check.state = stuck ? SensorState::stuck : SensorState::noisy;
            check.axis = axis;
            check.ratio = noise == 0 ? 0 : noise / usual_noise[axis];
        }
    }
}

}  // namespace

std::span<const Scan> between(std::span<const Scan> scans, Time from, Time to) {
    const auto first = std::ranges::upper_bound(scans, from, {}, &Scan::arrival);
    const auto last = std::ranges::upper_bound(scans, to, {}, &Scan::arrival);
    return first < last ? std::span(first, last) : std::span<const Scan>{};
}

std::array<Vector, kSensors> mean_readings(std::span<const Scan> scans) {
    assert(!scans.empty());
    std::array<Vector, kSensors> means{};
    for (const Scan& scan : scans) {
        for (const auto& [mean, reading] : std::views::zip(means, scan.readings)) {
            for (std::size_t axis = 0; axis < 3; ++axis) {
                mean[axis] += reading[axis] / static_cast<double>(scans.size());
            }
        }
    }
    return means;
}

std::string to_string(const SensorCheck& check) {
    switch (check.state) {
    case SensorState::ok:
        return "ok";
    case SensorState::silent:
        return "silent";
    case SensorState::saturated:
        return "saturated";
    case SensorState::stuck:
        return std::string("stuck ") + "xyz"[check.axis];
    case SensorState::noisy:
        return std::string("noisy ") + "xyz"[check.axis];
    }
    std::unreachable();
}

BoardCheck check_board(std::span<const Scan> scans) {
    BoardCheck board;
    if (scans.empty()) {
        return board;
    }
    for (std::size_t sensor = 0; sensor < kSensors; ++sensor) {
        board.sensors[sensor] = check_alone(scans, sensor);
    }
    board.usual_noise = median_at_rest(board.sensors);
    for (SensorCheck& check : board.sensors) {
        if (board.usual_noise && check.at_rest) {
            judge_noise(check, *board.usual_noise);
        }
    }
    return board;
}

}  // namespace magarray
