// Colors, for a light and a dark window.
#pragma once

#include <magarray/monitor.hpp>

#include <QColor>
#include <QPalette>

#include <array>

struct Theme {
    QColor page;                  ///< behind everything
    QColor surface;               ///< behind tiles and plots
    QColor ink;                   ///< text
    QColor muted;                 ///< labels and ticks
    QColor grid;                  ///< hairlines in a plot
    QColor axis;                  ///< frames and base lines
    QColor quiet;                 ///< lines in the background of a plot
    QColor neutral;               ///< a tile without a value
    std::array<QColor, 3> axes;   ///< x, y, z
    std::array<QColor, 13> ramp;  ///< a value from low to high
    QColor good;
    QColor warning;
    QColor serious;
    QColor critical;
};

const Theme& light_theme();
const Theme& dark_theme();

/// The color of the ramp at `t`, from 0 to 1.
QColor ramp_color(const Theme& theme, double t);

/// Always beside a word, never alone.
QColor state_color(const Theme& theme, magarray::SensorState state);

/// White or almost black, whichever is easier to read on `fill`.
QColor ink_on(const QColor& fill);

/// For Qt's own widgets.
QPalette qt_palette(const Theme& theme);
