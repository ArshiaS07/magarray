// The numbers behind the window: what each sensor reads at one moment, against a zero.
#pragma once

#include <magarray/monitor.hpp>
#include <magarray/scans.hpp>

#include <array>
#include <limits>
#include <optional>
#include <span>

/// The size of a field that is beyond the range of a sensor.
constexpr double kBeyond = std::numeric_limits<double>::infinity();

/// One sensor at one moment. Fields in uT, along the sensor's own axes.
struct SensorValues {
    /// Mean of the last 0.2 s. Nothing if the sensor was beyond its range in this time.
    std::optional<magarray::Vector> field{};
    std::optional<magarray::Vector> change{};  ///< of the field since the zero

    double signal = 0;  ///< size of the change / noise of one reading
    double peak = 0;    ///< largest change of a single reading since the zero

    magarray::Vector noise{};       ///< of a reading, over the last 5 s
    magarray::SensorCheck check{};  ///< over the last 5 s; its noise is in counts
};

/// All sensors at one moment.
struct BoardValues {
    std::array<SensorValues, magarray::kSensors> sensors;
    std::optional<magarray::Vector> usual_noise;  ///< uT, see magarray::BoardCheck
};

magarray::Vector operator-(const magarray::Vector& a, const magarray::Vector& b);
double size_of(const magarray::Vector& v);
double size_of(const std::optional<magarray::Vector>& field);  ///< kBeyond if there is none

/// Follows one board through its scans.
class Inspector {
public:
    explicit Inspector(double microtesla_per_count);

    /// Takes the zero from the 2 s before `end`, and the noise for the signal from 5 s. Without scans
    /// in the 2 s the old zero stays.
    void set_zero(std::span<const magarray::Scan> scans, magarray::Time end);

    magarray::Time zero_time() const { return zero_time_; }
    const std::array<magarray::Vector, magarray::kSensors>& zero() const { return zero_; }

    /// The rms noise of a reading at the zero, all axes together, in uT.
    const std::array<double, magarray::kSensors>& zero_noise() const { return zero_noise_; }

    /// Nothing if no scan arrived in the 0.2 s before `now`. `scans` is all that is there of the
    /// board, in the order of arrival. It may grow between calls.
    std::optional<BoardValues> at(std::span<const magarray::Scan> scans, magarray::Time now);

    /// A reading in uT, or nothing if it is ambiguous.
    std::optional<magarray::Vector> microtesla(const magarray::Counts& reading) const;
    magarray::Vector microtesla(const magarray::Vector& counts) const;

private:
    void find_peaks(std::span<const magarray::Scan> scans, magarray::Time now);

    double microtesla_per_count_;
    magarray::Time zero_time_;
    std::array<magarray::Vector, magarray::kSensors> zero_{};
    std::array<double, magarray::kSensors> zero_noise_{};
    std::array<double, magarray::kSensors> peaks_{};
    magarray::Time peaks_until_;  // the peaks are those from the zero to here
};
