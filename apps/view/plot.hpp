// Lines over the last seconds, and their axis of values.
#pragma once

#include "traces.hpp"

#include <QColor>
#include <QString>

#include <span>

struct Line {
    QString name{};  ///< empty: a thin line that the legend leaves out
    QColor color{};
    Trace points{};
};

/// The values shown, from bottom to top.
struct ValueAxis {
    double low = -1;
    double high = 1;
    double step = 1;  ///< from one line of the grid to the next; 0: a logarithmic axis in decades
};

/// A linear axis that holds all points and ends at round numbers. It is not narrower than
/// `least_width`, so that noise does not fill the plot.
ValueAxis fitting_axis(std::span<const Line> lines, double least_width);
