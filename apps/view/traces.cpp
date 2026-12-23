#include "traces.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <ranges>

using namespace magarray;

namespace {

double seconds_between(Time from, Time to) {
    return std::chrono::duration<double>(to - from).count();
}

/// Of all sensors in one scan, uT.
double largest_change(const Scan& scan, const Inspector& inspector) {
    double largest = 0;
    for (const auto& [reading, zero] : std::views::zip(scan.readings, inspector.zero())) {
        const auto field = inspector.microtesla(reading);
        largest = std::max(largest, field ? size_of(*field - zero) : kBeyond);
    }
    return largest;
}

/// In the timeline, from 0 to 1.
double height(double change) {
    constexpr double kNoise = 2;      // uT; the largest of so many readings reaches this at rest
    constexpr double kLargest = 300;  // uT
    return std::log(std::clamp(change, kNoise, kLargest) / kNoise) / std::log(kLargest / kNoise);
}

}  // namespace

std::array<Trace, 3> axes_traces(std::span<const Scan> scans, Time now, const Inspector& inspector,
                                 std::size_t sensor, const Vector& zero) {
    std::array<Trace, 3> traces;
    for (const Scan& scan : between(scans, now - kShown, now)) {
        const auto field = inspector.microtesla(scan.readings[sensor]);
        if (!field || !scan.updated[sensor]) {
            continue;
        }
        for (std::size_t axis = 0; axis < 3; ++axis) {
            traces[axis].emplace_back(seconds_between(now, scan.arrival),
                                      (*field)[axis] - zero[axis]);
        }
    }
    return traces;
}

std::array<Trace, kSensors> change_traces(std::span<const Scan> scans, Time now,
                                          const Inspector& inspector) {
    constexpr std::ptrdiff_t kTogether = 4;
    // The groups begin at every fourth scan of the recording and not of what is shown. Otherwise the
    // curves would flicker while they move.
    auto shown = between(scans, now - kShown, now);
    while (!shown.empty() && (shown.data() - scans.data()) % kTogether != 0) {
        shown = shown.subspan(1);
    }

    std::array<Trace, kSensors> traces;
    for (const std::span<const Scan> group : shown | std::views::chunk(kTogether)) {
        const double seconds = seconds_between(now, group.back().arrival);
        const auto means = mean_readings(group);
        for (std::size_t sensor = 0; sensor < kSensors; ++sensor) {
            const auto reading_of = [sensor](const Scan& scan) { return scan.readings[sensor]; };
            if (std::ranges::none_of(group, is_ambiguous, reading_of)) {
                const Vector field = inspector.microtesla(means[sensor]);
                traces[sensor].emplace_back(seconds, size_of(field - inspector.zero()[sensor]));
            }
        }
    }
    return traces;
}

std::vector<double> overview(std::span<const Scan> scans, const Inspector& inspector) {
    constexpr int kParts = 600;
    // More than that take too long. In a recording of 90 minutes it is still one every 0.2 s.
    constexpr std::size_t kLooks = 40;  // per part
    if (scans.empty()) {
        return {};
    }
    std::vector<double> heights;
    heights.reserve(kParts);
    const Time start = scans.front().arrival;
    const auto length = scans.back().arrival - start;
    for (int i = 0; i < kParts; ++i) {
        const auto part =
            between(scans, start + length * i / kParts, start + length * (i + 1) / kParts);
        const auto step = static_cast<std::ptrdiff_t>(std::max(part.size() / kLooks, 1UZ));
        double largest = 0;
        for (const Scan& scan : part | std::views::stride(step)) {
            largest = std::max(largest, largest_change(scan, inspector));
        }
        heights.push_back(height(largest));
    }
    return heights;
}
