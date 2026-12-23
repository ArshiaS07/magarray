#include "plot.hpp"

#include "text.hpp"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <numeric>
#include <ranges>
#include <utility>

namespace {

constexpr double kWidth = std::chrono::duration<double>(kShown).count();

// Points further apart than this are not joined: the board or the sensor was silent in between.
constexpr double kGap = 0.25;  // s

/// The round number (1, 2 or 5 times a power of ten) at or above `value`.
double round_up(double value) {
    const double power = std::pow(10, std::floor(std::log10(value)));
    for (const double factor : {1.0, 2.0, 5.0}) {
        if (value <= factor * power * 1.0001) {
            return factor * power;
        }
    }
    return 10 * power;
}

std::vector<double> ticks(const ValueAxis& axis) {
    std::vector<double> ticks;
    const bool decades = axis.step == 0;
    const long steps = std::lround(decades ? std::log10(axis.high / axis.low)
                                           : (axis.high - axis.low) / axis.step);
    for (long i = 0; i <= steps; ++i) {
        const auto n = static_cast<double>(i);
        ticks.push_back(decades ? axis.low * std::pow(10, n) : axis.low + n * axis.step);
    }
    return ticks;
}

/// The point of a line that is closest to `seconds`, if there is one near.
std::optional<QPointF> point_at(const Trace& points, double seconds) {
    const auto distance = [seconds](const QPointF& p) { return std::abs(p.x() - seconds); };
    const auto after = std::ranges::lower_bound(points, seconds, {}, &QPointF::x);
    const auto first = after == points.begin() ? after : after - 1;
    const auto last = after == points.end() ? after : after + 1;
    const auto closest = std::ranges::min_element(first, last, {}, distance);
    if (closest == last || distance(*closest) >= kGap) {
        return std::nullopt;
    }
    return *closest;
}

}  // namespace

ValueAxis fitting_axis(std::span<const Line> lines, double least_width) {
    const auto values = lines | std::views::transform(&Line::points) | std::views::join |
                        std::views::transform(&QPointF::y);
    auto [low, high] =
        values.empty() ? std::ranges::min_max_result{0.0, 0.0} : std::ranges::minmax(values);
    if (high - low < least_width) {
        const double middle = std::midpoint(low, high);
        low = middle - least_width / 2;
        high = middle + least_width / 2;
    }
    const double step = round_up((high - low) / 5);
    return {
        .low = std::floor(low / step) * step, .high = std::ceil(high / step) * step, .step = step};
}

Plot::Plot(QWidget* parent) : QWidget(parent) {
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void Plot::set_theme(const Theme& theme) {
    theme_ = &theme;
    update();
}

void Plot::set_title(const QString& title) {
    title_ = title;
    update();
}

void Plot::show_lines(std::vector<Line> lines, ValueAxis axis, double level,
                      const QString& level_name) {
    lines_ = std::move(lines);
    axis_ = axis;
    level_ = level;
    level_name_ = level_name;
    update();
}

QRectF Plot::area() const {
    return QRectF(rect()).adjusted(44, 46, -22, -26);
}

QPointF Plot::place(QPointF point) const {
    const QRectF a = area();
    const double t = axis_.step == 0
                         ? std::log(std::clamp(point.y(), axis_.low, axis_.high) / axis_.low) /
                               std::log(axis_.high / axis_.low)
                         : (point.y() - axis_.low) / (axis_.high - axis_.low);
    return {a.left() + (point.x() + kWidth) / kWidth * a.width(), a.bottom() - t * a.height()};
}

void Plot::mouseMoveEvent(QMouseEvent* event) {
    const QRectF a = area();
    const double x = event->position().x();
    if (x < a.left() || x > a.right()) {
        cursor_.reset();
    } else {
        cursor_ = ((x - a.left()) / a.width() - 1) * kWidth;
    }
    update();
}

void Plot::leaveEvent(QEvent* /*event*/) {
    cursor_.reset();
    update();
}

void Plot::paintEvent(QPaintEvent* /*event*/) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(theme_->axis, 1));
    painter.setBrush(theme_->surface);
    painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);

    draw_axes(painter);
    const QRectF a = area();
    painter.save();
    painter.setClipRect(a.adjusted(0, -2, 2, 2));
    for (const Line& line : lines_) {
        draw_line(painter, line);
    }
    if (level_ > 0) {
        const double y = place({0, level_}).y();
        painter.setPen(QPen(theme_->ink, 1, Qt::DashLine));
        painter.drawLine(QPointF(a.left(), y), QPointF(a.right(), y));
    }
    if (cursor_) {
        draw_cursor(painter, *cursor_);
    }
    painter.restore();
    draw_legend(painter);
}

void Plot::draw_axes(QPainter& painter) const {
    const QRectF a = area();
    QFont small = font();
    small.setPointSizeF(font().pointSizeF() * 0.85);
    painter.setFont(small);
    for (const double tick : ticks(axis_)) {
        const double y = std::round(place({0, tick}).y()) + 0.5;
        painter.setPen(QPen(theme_->grid, 1));
        painter.drawLine(QPointF(a.left(), y), QPointF(a.right(), y));
        painter.setPen(theme_->muted);
        painter.drawText(QRectF(0, y - 9, a.left() - 6, 18), Qt::AlignRight | Qt::AlignVCenter,
                         QString::number(tick));
    }
    for (int second = -static_cast<int>(kWidth); second <= 0; second += 2) {
        const double x = place({static_cast<double>(second), axis_.low}).x();
        painter.drawText(QRectF(x - 30, a.bottom() + 4, 60, 18), Qt::AlignHCenter | Qt::AlignTop,
                         second == 0 ? "now" : QString("%1 s").arg(second));
    }
}

void Plot::draw_line(QPainter& painter, const Line& line) const {
    // Qt draws a line of one pixel about 50 times as fast as a wider one. A strong line is therefore
    // three of them side by side.
    static constexpr std::array<QPointF, 3> kStrong{{{-0.4, -0.4}, {0.4, -0.4}, {0, 0.4}}};
    static constexpr std::array<QPointF, 1> kThin{};

    QPainterPath path;
    double last = -kWidth - 2 * kGap;
    for (const QPointF& point : line.points) {
        if (point.x() - last > kGap) {
            path.moveTo(place(point));
        } else {
            path.lineTo(place(point));
        }
        last = point.x();
    }
    painter.setPen(QPen(line.color, 0));
    painter.setBrush(Qt::NoBrush);
    for (const QPointF& offset : line.name.isEmpty() ? std::span<const QPointF>(kThin) : kStrong) {
        painter.drawPath(path.translated(offset));
    }
}

void Plot::draw_cursor(QPainter& painter, double seconds) const {
    const QRectF a = area();
    const double x = place({seconds, axis_.low}).x();
    painter.setPen(QPen(theme_->muted, 1));
    painter.drawLine(QPointF(x, a.top()), QPointF(x, a.bottom()));
    for (const Line& line : lines_) {
        const auto point = point_at(line.points, seconds);
        if (point && !line.name.isEmpty()) {
            painter.setPen(QPen(theme_->surface, 2));
            painter.setBrush(line.color);
            painter.drawEllipse(place(*point), 5, 5);
        }
    }
}

/// The title, and below it each line's name with its value at the cursor or now.
void Plot::draw_legend(QPainter& painter) const {
    QFont bold = font();
    bold.setWeight(QFont::DemiBold);
    painter.setFont(bold);
    painter.setPen(theme_->ink);
    painter.drawText(QPointF(12, 19), title_);

    painter.setFont(font());
    double x = 12;
    for (const Line& line : lines_) {
        if (line.name.isEmpty()) {
            continue;
        }
        const auto point = point_at(line.points, cursor_.value_or(0));
        const QString text = line.name + "  " + (point ? digits(point->y()) : "–");
        painter.setPen(QPen(line.color, 3, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(QPointF(x, 32), QPointF(x + 12, 32));
        painter.setPen(theme_->ink);
        painter.drawText(QPointF(x + 18, 36), text);
        x += 18 + std::max(76.0, painter.fontMetrics().horizontalAdvance(text) + 14.0);
    }
    if (level_ > 0) {
        painter.setPen(QPen(theme_->ink, 1, Qt::DashLine));
        painter.drawLine(QPointF(x, 32), QPointF(x + 14, 32));
        painter.drawText(QPointF(x + 20, 36), level_name_ + "  " + digits(level_));
    }
    if (cursor_) {
        painter.setPen(theme_->muted);
        painter.drawText(QRectF(0, 6, width() - 12, 18), Qt::AlignRight,
                         QString("%1 s").arg(*cursor_, 0, 'f', 2));
    }
}
