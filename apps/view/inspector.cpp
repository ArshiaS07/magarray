#include "inspector.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

using namespace magarray;
using namespace std::chrono_literals;

namespace {

constexpr auto kNow = 200ms;
constexpr auto kZero = 2s;
constexpr auto kCheck = 5s;

// The noise of a reading by the data sheet, all axes together, for the time when too few readings
// are there to measure it. LIS3MDL, DS9463 table 2: 3.2, 3.2 and 4.1 mgauss.
constexpr double kDataSheetNoise = 0.61;  // uT

}  // namespace

Vector operator-(const Vector& a, const Vector& b) {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

double size_of(const Vector& v) {
    return std::hypot(v[0], v[1], v[2]);
}

double size_of(const std::optional<Vector>& field) {
    return field ? size_of(*field) : kBeyond;
}

Inspector::Inspector(double microtesla_per_count) : microtesla_per_count_(microtesla_per_count) {
    zero_noise_.fill(kDataSheetNoise);
}

std::optional<Vector> Inspector::microtesla(const Counts& reading) const {
    if (is_ambiguous(reading)) {
        return std::nullopt;
    }
    return microtesla(Vector{static_cast<double>(reading[0]), static_cast<double>(reading[1]),
                             static_cast<double>(reading[2])});
}

Vector Inspector::microtesla(const Vector& counts) const {
    return {microtesla_per_count_ * counts[0], microtesla_per_count_ * counts[1],
            microtesla_per_count_ * counts[2]};
}

void Inspector::set_zero(std::span<const Scan> scans, Time end) {
    const auto recent = between(scans, end - kZero, end);
    if (recent.empty()) {
        return;
    }
    zero_time_ = end;
    peaks_.fill(0);
    peaks_until_ = end;
    const auto means = mean_readings(recent);
    const BoardCheck check = check_board(between(scans, end - kCheck, end));
    for (std::size_t sensor = 0; sensor < kSensors; ++sensor) {
        zero_[sensor] = microtesla(means[sensor]);
        const double noise = size_of(microtesla(check.sensors[sensor].noise));
        zero_noise_[sensor] = noise > 0 ? noise : kDataSheetNoise;
    }
}

std::optional<BoardValues> Inspector::at(std::span<const Scan> scans, Time now) {
    const auto recent = between(scans, now - kNow, now);
    if (recent.empty()) {
        return std::nullopt;
    }
    find_peaks(scans, now);
    const auto means = mean_readings(recent);
    const BoardCheck check = check_board(between(scans, now - kCheck, now));
    BoardValues values;
    if (check.usual_noise) {
        values.usual_noise = microtesla(*check.usual_noise);
    }
    for (std::size_t sensor = 0; sensor < kSensors; ++sensor) {
        const auto reading_of = [sensor](const Scan& scan) { return scan.readings[sensor]; };
        SensorValues& v = values.sensors[sensor];
        if (std::ranges::none_of(recent, is_ambiguous, reading_of)) {
            v.field = microtesla(means[sensor]);
            v.change = *v.field - zero_[sensor];
        }
        v.signal = size_of(v.change) / zero_noise_[sensor];
        v.peak = peaks_[sensor];
        v.check = check.sensors[sensor];
        v.noise = microtesla(v.check.noise);
    }
    return values;
}

void Inspector::find_peaks(std::span<const Scan> scans, Time now) {
    if (now < peaks_until_) {
        peaks_.fill(0);
        peaks_until_ = zero_time_;
    }
    for (const Scan& scan : between(scans, peaks_until_, now)) {
        for (std::size_t sensor = 0; sensor < kSensors; ++sensor) {
            const auto field = microtesla(scan.readings[sensor]);
            const double change = field ? size_of(*field - zero_[sensor]) : kBeyond;
            peaks_[sensor] = std::max(peaks_[sensor], change);
        }
    }
    peaks_until_ = std::max(peaks_until_, now);
}
