// How the window writes numbers and findings.
#pragma once

#include "inspector.hpp"
#include "theme.hpp"

#include <magarray/monitor.hpp>

#include <QString>

#include <cstddef>
#include <optional>

/// Two decimals below 10, one below 100: 0.12, 12.3, 123. "beyond" for kBeyond.
QString digits(double value);

/// "12.3 µT", or "beyond the range".
QString quantity(double value, const QString& unit);

/// Minutes, seconds and tenths: 3:07.5.
QString clock_text(double seconds);

/// What was found, in a sentence.
QString state_sentence(const magarray::SensorCheck& check);

// HTML for the labels of the window. Without values, there is only the sensor's name.

/// The state of a sensor, and its fields in a table.
QString sensor_text(const std::optional<BoardValues>& values, std::size_t sensor,
                    const Theme& theme);

/// The conspicuous sensors, a line for each. The link in it is the sensor's number.
QString findings_text(const std::optional<BoardValues>& values, const Theme& theme);
