#include "board_view.hpp"

#include "text.hpp"

#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QTextOption>
#include <QToolTip>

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

/// Of a tile: what is between the number of the sensor and the value.
QRectF middle_of(QRectF tile) {
    return tile.adjusted(8, 26, -8, -30);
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

void BoardView::turn() {
    quarters_ = (quarters_ + 1) % 4;
    update();
}

QRectF BoardView::board_area() const {
    const bool upright = quarters_ % 2 == 0;
    const double wide = kSide * (upright ? kColumnPitch : kRowPitch);
    const double high = kSide * (upright ? kRowPitch : kColumnPitch);
    const QRectF space = QRectF(rect()).adjusted(0, kHeadline, -kScale, 0);
    const double scale =
        std::min((space.width() - 2 * kMargin) / wide, (space.height() - 2 * kMargin) / high);
    QRectF area(0, 0, scale * wide + 2 * kMargin, scale * high + 2 * kMargin);
    area.moveCenter(space.center());
    return area;
}

QRectF BoardView::tile(std::size_t sensor) const {
    // Sensors 0 to 4 are the first row from the left, beginning at the processor's corner.
    int row = static_cast<int>(sensor) / kSide;
    int column = static_cast<int>(sensor) % kSide;
    for (int i = 0; i < quarters_; ++i) {
        const int before = row;
        row = column;
        column = kSide - 1 - before;
    }
    const QRectF tiles = board_area().adjusted(kMargin, kMargin, -kMargin, -kMargin);
    const double width = tiles.width() / kSide;
    const double height = tiles.height() / kSide;
    return QRectF(tiles.x() + column * width, tiles.y() + row * height, width, height)
        .adjusted(kGap / 2, kGap / 2, -kGap / 2, -kGap / 2);
}

bool BoardView::shows_needles() const {
    constexpr double kSmallest = 20;  // px, to see a direction
    const QRectF middle = middle_of(tile(0));
    return look_->needle != nullptr && std::min(middle.width(), middle.height()) >= kSmallest;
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

bool BoardView::event(QEvent* event) {
    if (event->type() != QEvent::ToolTip) {
        return QWidget::event(event);
    }
    const auto* help = static_cast<QHelpEvent*>(event);
    const auto sensor = sensor_at(help->pos());
    if (!sensor || !values_) {
        QToolTip::hideText();
        return true;
    }
    const SensorValues& v = values_->sensors[*sensor];
    QToolTip::showText(help->globalPos(),
                       QString("Sensor %1: %2\nfield: %3\nchange: %4\npeak: %5")
                           .arg(*sensor)
                           .arg(state_sentence(v.check), quantity(size_of(v.field), "µT"),
                                quantity(size_of(v.change), "µT"), quantity(v.peak, "µT")),
                       this);
    return true;
}

void BoardView::paintEvent(QPaintEvent* /*event*/) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    draw_headline(painter);

    painter.setPen(QPen(theme_->axis, 1));
    painter.setBrush(theme_->surface);
    painter.drawRoundedRect(board_area().adjusted(0.5, 0.5, -0.5, -0.5), 12, 12);
    draw_processor(painter);
    for (std::size_t sensor = 0; sensor < kSensors; ++sensor) {
        draw_tile(painter, sensor);
    }
    if (look_->scale) {
        draw_scale(painter, *look_->scale);
    }
    if (shows_needles()) {
        draw_needle_key(painter);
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

/// Marks the corner that tells how the board lies.
void BoardView::draw_processor(QPainter& painter) const {
    const QRectF board = board_area();
    const bool right = quarters_ == 1 || quarters_ == 2;
    const bool bottom = quarters_ == 2 || quarters_ == 3;
    const double x = right ? board.right() - kMargin - 12 : board.left() + kMargin;
    const double y = bottom ? board.bottom() - kMargin / 2 : board.top() + kMargin / 2;

    painter.setPen(QPen(theme_->muted, 1.5));
    for (const double offset : {-3.0, 0.0, 3.0}) {
        painter.drawLine(QPointF(x, y + offset), QPointF(x + 12, y + offset));
    }
    painter.setPen(Qt::NoPen);
    painter.setBrush(theme_->muted);
    painter.drawRoundedRect(QRectF(x + 2.5, y - 5, 7, 10), 1.5, 1.5);

    painter.setPen(theme_->muted);
    painter.setFont(scaled(font(), 0.85));
    const QRectF text = right ? QRectF(x - 126, y - 9, 120, 18) : QRectF(x + 18, y - 9, 120, 18);
    const Qt::Alignment side = right ? Qt::AlignRight : Qt::AlignLeft;
    painter.drawText(text, "processor", QTextOption(side | Qt::AlignVCenter));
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
    if (values_ && v.check.state != SensorState::ok) {
        draw_state(painter, area, v.check, ink);
    }

    if (readable && shows_needles()) {
        if (const auto direction = look_->needle(v)) {
            draw_needle(painter, middle_of(area), *direction, fill);
        }
    }
    if (readable && !look_->scale && values_->usual_noise) {
        draw_noise(painter, middle_of(area), v, *values_->usual_noise);
    }

    painter.setPen(ink);
    painter.setFont(scaled(font(), 1.2, QFont::DemiBold));
    painter.drawText(inside, Qt::AlignHCenter | Qt::AlignBottom, readable ? digits(value) : "–");
}

/// The direction of `v` as a needle in a ball seen from above. It reaches the circle when it lies in
/// the board's plane and is short when it stands on it. A full tip points to the viewer, a hollow
/// one away.
void BoardView::draw_needle(QPainter& painter, QRectF area, const Vector& v,
                            const QColor& fill) const {
    const double size = size_of(v);
    if (size == 0) {
        return;
    }
    // A sensor's x points up in this drawing, y to the right and z into the board.
    double right = v[1] / size;
    double up = v[0] / size;
    const bool to_the_viewer = v[2] < 0;
    for (int i = 0; i < quarters_; ++i) {
        const double before = right;
        right = up;
        up = -before;
    }

    const QColor ink = ink_on(fill);
    const double radius = std::min(area.width(), area.height()) / 2;
    const QPointF center = area.center();
    const QPointF tip = center + radius * QPointF(right, -up);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(faded(ink, 0.3F), 1));
    painter.drawEllipse(center, radius, radius);
    painter.setPen(QPen(ink, 2, Qt::SolidLine, Qt::RoundCap));
    painter.drawLine(center, tip);
    painter.setBrush(to_the_viewer ? ink : fill);
    painter.drawEllipse(tip, 3.5, 3.5);
}

/// What a full and a hollow tip mean, in the margin of the board that the processor leaves free.
void BoardView::draw_needle_key(QPainter& painter) const {
    const QRectF board = board_area();
    const double y = quarters_ < 2 ? board.bottom() - kMargin / 2 : board.top() + kMargin / 2;
    painter.setFont(scaled(font(), 0.85));
    double x = board.left() + kMargin;
    for (const bool full : {true, false}) {
        painter.setPen(QPen(theme_->muted, 1.5));
        painter.setBrush(full ? theme_->muted : theme_->surface);
        painter.drawEllipse(QPointF(x + 4, y), 3.5, 3.5);
        const QString text = full ? "field toward you" : "away from you";
        painter.drawText(QRectF(x + 13, y - 9, 140, 18), Qt::AlignLeft | Qt::AlignVCenter, text);
        x += 13 + painter.fontMetrics().horizontalAdvance(text) + 18;
    }
}

void BoardView::draw_noise(QPainter& painter, QRectF area, const SensorValues& v,
                           const Vector& usual_noise) const {
    constexpr double kFullScale = 3;  // times the usual noise
    const QRectF bars = area.adjusted(0, 0, 0, -14);
    const double pitch = bars.width() / 3;
    const double width = std::min(16.0, pitch - 6);
    painter.setFont(scaled(font(), 0.8));
    for (std::size_t axis = 0; axis < 3; ++axis) {
        const double x = bars.x() + (static_cast<double>(axis) + 0.5) * pitch;
        const double ratio = v.noise[axis] / usual_noise[axis];
        const double height = std::min(ratio / kFullScale, 1.0) * bars.height();
        painter.setPen(Qt::NoPen);
        painter.setBrush(faded(theme_->axes[axis], v.check.at_rest ? 1.0F : 0.35F));
        painter.drawRoundedRect(QRectF(x - width / 2, bars.bottom() - height, width, height), 3, 3);
        painter.setPen(theme_->muted);
        painter.drawText(QRectF(x - 10, bars.bottom(), 20, 14), Qt::AlignCenter,
                         QString("xyz"[axis]));
    }
    const double usual = bars.bottom() - bars.height() / kFullScale;
    painter.setPen(QPen(theme_->ink, 1));
    painter.drawLine(QPointF(bars.left(), usual), QPointF(bars.right(), usual));
}

void BoardView::draw_state(QPainter& painter, QRectF tile, const SensorCheck& check,
                           const QColor& ink) const {
    constexpr double kRadius = 8;
    const QRectF mark(tile.right() - 2 * kRadius - 5, tile.top() + 5, 2 * kRadius, 2 * kRadius);
    const QColor color = state_color(*theme_, check.state);
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawEllipse(mark);
    painter.setPen(ink_on(color));
    painter.setFont(scaled(font(), 0.95, QFont::Bold));
    painter.drawText(mark, Qt::AlignCenter, check.state == SensorState::silent ? "×" : "!");

    painter.setFont(scaled(font(), 0.85, QFont::DemiBold));
    const QString word = QString::fromStdString(to_string(check));
    const double width = painter.fontMetrics().horizontalAdvance(word);
    const double left = mark.left() - 4 - width;
    if (left > tile.left() + 24) {
        painter.setPen(ink);
        painter.drawText(QRectF(left, mark.top(), width + 2, mark.height()), Qt::AlignVCenter,
                         word);
    }
}
