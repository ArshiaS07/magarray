// What the tiles of the board can show. The window has a button for each of them.
#pragma once

#include "inspector.hpp"

#include <QString>

#include <optional>
#include <span>
#include <vector>

/// From a value to a color. Logarithmic, because the field of a magnet falls with the third power of
/// the distance.
struct Scale {
    QString unit;
    std::vector<double> ticks;  ///< the first and the last one are its ends

    /// 0 at the first tick, 1 at the last one.
    double position(double value) const;
};

struct Look {
    QString name;  ///< of the button
    QString note;  ///< what the values are, in a line

    /// The most important thing about them, in a few words.
    QString (*headline)(const BoardValues&);

    /// The number in a tile.
    double (*value)(const SensorValues&);

    /// The direction of a needle in the tile, if there is something to point to. Null: no needles.
    std::optional<magarray::Vector> (*needle)(const SensorValues&) = nullptr;

    /// The colors of the tiles. Without them, the tiles have a bar for the noise of each axis.
    std::optional<Scale> scale = std::nullopt;

    double least_signal = 0;  ///< a tile with less stays gray
    bool as_read = false;     ///< the values are not differences to the zero
};

/// All of them, in the order of the buttons.
std::span<const Look> looks();
