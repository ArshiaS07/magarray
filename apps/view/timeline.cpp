#include "timeline.hpp"

#include "text.hpp"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>
#include <utility>

Timeline::Timeline(QWidget* parent) : QWidget(parent) {
    setMouseTracking(true);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void Timeline::set_theme(const Theme& theme) {
    theme_ = &theme;
    update();
}

void Timeline::set_overview(std::vector<double> heights, double length) {
    heights_ = std::move(heights);
    length_ = length;
    update();
}

void Timeline::set_positions(double now, double zero) {
    now_ = now;
    zero_ = zero;
    update();
}

QRectF Timeline::strip() const {
    return QRectF(rect()).adjusted(6, 2, -6, -18);
}

double Timeline::x_of(double seconds) const {
    const double part = length_ > 0 ? std::clamp(seconds / length_, 0.0, 1.0) : 0;
    return strip().left() + part * strip().width();
}

double Timeline::seconds_at(double x) const {
    return std::clamp((x - strip().left()) / strip().width(), 0.0, 1.0) * length_;
}

void Timeline::mousePressEvent(QMouseEvent* event) {
    emit moved(seconds_at(event->position().x()));
}

void Timeline::mouseMoveEvent(QMouseEvent* event) {
    pointer_ = seconds_at(event->position().x());
    if (event->buttons().testFlag(Qt::LeftButton)) {
        emit moved(*pointer_);
    }
    update();
}

void Timeline::leaveEvent(QEvent* /*event*/) {
    pointer_.reset();
    update();
}

void Timeline::paintEvent(QPaintEvent* /*event*/) {
    constexpr double kApart = 60;  // px, between two labels
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    draw_overview(painter);

    const QRectF s = strip();
    const double zero = x_of(zero_);
    const double now = x_of(now_);
    painter.setPen(QPen(theme_->muted, 1, Qt::DashLine));
    painter.drawLine(QPointF(zero, s.top()), QPointF(zero, s.bottom()));
    painter.setPen(QPen(theme_->ink, 2, Qt::SolidLine, Qt::RoundCap));
    painter.drawLine(QPointF(now, s.top()), QPointF(now, s.bottom()));
    painter.setPen(Qt::NoPen);
    painter.setBrush(theme_->ink);
    painter.drawEllipse(QPointF(now, s.top() + 3), 5, 5);

    draw_label(painter, now_, clock_text(now_), theme_->ink);
    if (pointer_ && std::abs(x_of(*pointer_) - now) > kApart) {
        draw_label(painter, *pointer_, clock_text(*pointer_), theme_->muted);
    } else if (!pointer_ && std::abs(zero - now) > kApart) {
        draw_label(painter, zero_, "zero", theme_->muted);
    }
}

void Timeline::draw_overview(QPainter& painter) const {
    const QRectF s = strip();
    QPainterPath frame;
    frame.addRoundedRect(s.adjusted(0.5, 0.5, -0.5, -0.5), 6, 6);
    painter.fillPath(frame, theme_->surface);

    QPainterPath mountains(s.bottomLeft());
    for (std::size_t i = 0; i < heights_.size(); ++i) {
        const double part = (static_cast<double>(i) + 0.5) / static_cast<double>(heights_.size());
        mountains.lineTo(s.left() + part * s.width(), s.bottom() - heights_[i] * (s.height() - 4));
    }
    mountains.lineTo(s.bottomRight());
    QColor color = theme_->axes[0];
    color.setAlphaF(0.45F);
    painter.save();
    painter.setClipPath(frame);
    painter.fillPath(mountains, color);
    painter.restore();
    painter.strokePath(frame, QPen(theme_->axis, 1));
}

/// Below the strip, at its place in time.
void Timeline::draw_label(QPainter& painter, double seconds, const QString& text,
                          const QColor& color) const {
    constexpr double kHalf = 36;  // px, half the width of a label
    QFont small = font();
    small.setPointSizeF(font().pointSizeF() * 0.85);
    painter.setFont(small);
    painter.setPen(color);
    const double x = std::clamp(x_of(seconds), kHalf, std::max(kHalf, width() - kHalf));
    painter.drawText(QRectF(x - kHalf, strip().bottom() + 2, 2 * kHalf, 16), Qt::AlignCenter, text);
}
