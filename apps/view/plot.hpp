// Lines over the last seconds.
#pragma once

#include "theme.hpp"
#include "traces.hpp"

#include <QString>
#include <QWidget>

#include <optional>
#include <span>
#include <vector>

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

class Plot : public QWidget {
    Q_OBJECT

public:
    explicit Plot(QWidget* parent = nullptr);

    void set_theme(const Theme& theme);

    /// Names the values and their unit.
    void set_title(const QString& title);

    /// `level` is a dashed line across the plot, called `level_name`; 0 for none.
    void show_lines(std::vector<Line> lines, ValueAxis axis, double level = 0,
                    const QString& level_name = {});

    QSize sizeHint() const override { return {420, 210}; }
    QSize minimumSizeHint() const override { return {260, 130}; }

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    QRectF area() const;
    QPointF place(QPointF point) const;
    void draw_axes(QPainter& painter) const;
    void draw_line(QPainter& painter, const Line& line) const;
    void draw_cursor(QPainter& painter, double seconds) const;
    void draw_legend(QPainter& painter) const;

    QString title_;
    const Theme* theme_ = &light_theme();
    std::vector<Line> lines_;
    ValueAxis axis_;
    double level_ = 0;
    QString level_name_;
    std::optional<double> cursor_;  // seconds from now
};
