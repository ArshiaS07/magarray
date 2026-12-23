// How the sensors are doing, judged from a few seconds of scans.
#pragma once

#include <magarray/scans.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>

namespace magarray {

/// x, y, z along a sensor's own axes, in counts.
using Vector = std::array<double, 3>;

/// The scans that arrived after `from` and not after `to`. `scans` must be in the order of arrival.
std::span<const Scan> between(std::span<const Scan> scans, Time from, Time to);

/// The mean of each sensor's readings. There must be a scan.
std::array<Vector, kSensors> mean_readings(std::span<const Scan> scans);

enum class SensorState {
    ok,
    silent,     ///< no new reading in the last half second
    saturated,  ///< an ambiguous reading, of 3.4 gauss or more
    stuck,      ///< an axis has less than a quarter of the usual noise
    noisy,      ///< an axis has more than 1.75 times the usual noise
};

struct SensorCheck {
    SensorState state = SensorState::ok;
    std::size_t axis = 0;  ///< the stuck or noisy one
    double ratio = 1;      ///< its noise to the usual one

    double rate = 0;       ///< new readings per second
    Vector noise{};        ///< of one reading, counts rms
    bool at_rest = false;  ///< the field did not change, so that `noise` is the sensor's own
};

/// "ok", "silent", "saturated", "stuck x", "noisy x".
std::string to_string(const SensorCheck& check);

struct BoardCheck {
    std::array<SensorCheck, kSensors> sensors;

    /// The median of the sensors at rest, counts rms. With fewer than 5 of them there is none, and
    /// nothing is called stuck or noisy.
    std::optional<Vector> usual_noise;
};

/// Checks every sensor over `scans` of one board, 5 s of them. From less than half of that, the noise
/// is not judged.
BoardCheck check_board(std::span<const Scan> scans);

}  // namespace magarray
