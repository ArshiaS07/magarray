// The curves of the plots and of the timeline, computed from the scans.
#pragma once

#include "inspector.hpp"

#include <magarray/scans.hpp>

#include <QPointF>

#include <array>
#include <chrono>
#include <cstddef>
#include <span>
#include <vector>

/// The time that the plots show, up to the moment that is looked at.
constexpr std::chrono::seconds kShown{10};

/// Points of time and value: seconds from that moment, which is 0, and uT. Readings beyond the range
/// are left out.
using Trace = std::vector<QPointF>;

/// x, y and z of one sensor, from `zero` on. Every new reading is a point.
std::array<Trace, 3> axes_traces(std::span<const magarray::Scan> scans, magarray::Time now,
                                 const Inspector& inspector, std::size_t sensor,
                                 const magarray::Vector& zero);

/// How far every sensor is from its zero, in means of 4 scans.
std::array<Trace, magarray::kSensors> change_traces(std::span<const magarray::Scan> scans,
                                                    magarray::Time now, const Inspector& inspector);

/// The largest change of any sensor in equal parts of the recording. 0 is noise, 1 is 300 uT or
/// more, with a logarithmic scale between them.
std::vector<double> overview(std::span<const magarray::Scan> scans, const Inspector& inspector);
