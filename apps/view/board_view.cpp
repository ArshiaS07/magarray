#include "board_view.hpp"

#include "text.hpp"

#include <QMouseEvent>
#include <QPainter>

#include <algorithm>

using namespace magarray;

namespace {

constexpr int kSide = 5;

// The distances between the sensors, measured on the board, see docs/protocol.md.
constexpr double kRowPitch = 30;     // mm
constexpr double kColumnPitch = 25;  // mm

constexpr double kGap = 5;        // px, between tiles
constexpr double kMargin = 26;    // px, of the board around its tiles
constexpr double kHeadline = 58;  // px, above the board
constexpr double kScale = 76;     // px, on its right

QFont scaled(QFont font, double factor, QFont::Weight weight = QFont::Normal) {
    font.setPointSizeF(font.pointSizeF() * factor);
    font.setWeight(weight);
    return font;
}

QColor faded(QColor color, float alpha) {
    color.setAlphaF(alpha);
    return color;
}

}  // namespace

BoardView::BoardView(QWidget* parent) : QWidget(parent) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void BoardView::set_theme(const Theme& theme) {
    theme_ = &theme;
    update();
}

void BoardView::set_look(const Look& look) {
    look_ = &look;
    update();
}

void BoardView::set_values(const std::optional<BoardValues>& values, const QString& notice) {
    values_ = values;
    notice_ = notice;
    update();
}

void BoardView::select(std::size_t sensor) {
    selected_ = sensor;
    update();
}

QRectF BoardView::board_area() const {
    const double wide = kSide * kColumnPitch;
    const double high = kSide * kRowPitch;
    const QRectF space = QRectF(rect()).adjusted(0, kHeadline, -kScale, 0);
    const double scale =
        std::min((space.width() - 2 * kMargin) / wide, (space.height() - 2 * kMargin) / high);
    QRectF area(0, 0, scale * wide + 2 * kMargin, scale * high + 2 * kMargin);
    area.moveCenter(space.center());
    return area;
}

QRectF BoardView::tile(std::size_t sensor) const {
    // Sensors 0 to 4 are the first row from the left.
    const int row = static_cast<int>(sensor) / kSide;
    const int column = static_cast<int>(sensor) % kSide;
    const QRectF tiles = board_area().adjusted(kMargin, kMargin, -kMargin, -kMargin);
    const double width = tiles.width() / kSide;
    const double height = tiles.height() / kSide;
    return QRectF(tiles.x() + column * width, tiles.y() + row * height, width, height)
        .adjusted(kGap / 2, kGap / 2, -kGap / 2, -kGap / 2);
}

std::optional<std::size_t> BoardView::sensor_at(QPointF position) const {
    for (std::size_t sensor = 0; sensor < kSensors; ++sensor) {
        if (tile(sensor).contains(position)) {
            return sensor;
        }
    }
    return std::nullopt;
}

void BoardView::mousePressEvent(QMouseEvent* event) {
    if (const auto sensor = sensor_at(event->position())) {
        emit selected(*sensor);
    }
}

void BoardView::paintEvent(QPaintEvent* /*event*/) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    draw_headline(painter);

    painter.setPen(QPen(theme_->axis, 1));
    painter.setBrush(theme_->surface);
    painter.drawRoundedRect(board_area().adjusted(0.5, 0.5, -0.5, -0.5), 12, 12);
    for (std::size_t sensor = 0; sensor < kSensors; ++sensor) {
        draw_tile(painter, sensor);
    }
    if (look_->scale) {
        draw_scale(painter, *look_->scale);
    }
}

void BoardView::draw_headline(QPainter& painter) const {
    painter.setPen(theme_->ink);
    painter.setFont(scaled(font(), 1.5, QFont::DemiBold));
    painter.drawText(QRectF(0, 0, width(), 30), Qt::AlignLeft | Qt::AlignVCenter,
                     values_ ? look_->headline(*values_) : "No scans at this moment");
    painter.setPen(theme_->muted);
    painter.setFont(font());
    painter.drawText(QRectF(0, 30, width(), 20), Qt::AlignLeft | Qt::AlignVCenter,
                     values_ ? look_->note : notice_);
}

void BoardView::draw_scale(QPainter& painter, const Scale& scale) const {
    const QRectF board = board_area();
    const QRectF bar(board.right() + 18, board.top() + 24, 12, board.height() - 32);

    QLinearGradient gradient(bar.bottomLeft(), bar.topLeft());
    for (std::size_t i = 0; i < theme_->ramp.size(); ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(theme_->ramp.size() - 1);
        gradient.setColorAt(t, theme_->ramp[i]);
    }
    painter.setPen(Qt::NoPen);
    painter.setBrush(gradient);
    painter.drawRoundedRect(bar, 4, 4);

    painter.setFont(scaled(font(), 0.9));
    painter.setPen(theme_->muted);
    painter.drawText(QRectF(bar.x() - 4, board.top(), 70, 18), Qt::AlignLeft | Qt::AlignTop,
                     scale.unit);
    for (const double tick : scale.ticks) {
        const double y = bar.bottom() - scale.position(tick) * bar.height();
        painter.drawText(QRectF(bar.right() + 8, y - 9, 44, 18), Qt::AlignLeft | Qt::AlignVCenter,
                         QString::number(tick));
    }
}

void BoardView::draw_tile(QPainter& painter, std::size_t sensor) const {
    const QRectF area = tile(sensor);
    const SensorValues v = values_ ? values_->sensors[sensor] : SensorValues{};
    const double value = look_->value(v);
    const bool readable = values_ && v.check.state != SensorState::silent;
    const bool colored = readable && look_->scale && v.signal >= look_->least_signal;

    const QColor fill =
        colored ? ramp_color(*theme_, look_->scale->position(value)) : theme_->neutral;
    const QColor ink = ink_on(fill);
    painter.setPen(Qt::NoPen);
    painter.setBrush(fill);
    painter.drawRoundedRect(area, 6, 6);
    if (sensor == selected_) {
        painter.setPen(QPen(theme_->ink, 2));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(area.adjusted(-1.5, -1.5, 1.5, 1.5), 7, 7);
    }

    const QRectF inside = area.adjusted(8, 6, -8, -6);
    painter.setPen(faded(ink, 0.7F));
    painter.setFont(scaled(font(), 0.9));
    painter.drawText(inside, Qt::AlignLeft | Qt::AlignTop, QString::number(sensor));

    painter.setPen(ink);
    painter.setFont(scaled(font(), 1.2, QFont::DemiBold));
    painter.drawText(inside, Qt::AlignHCenter | Qt::AlignBottom, readable ? digits(value) : "–");
}
