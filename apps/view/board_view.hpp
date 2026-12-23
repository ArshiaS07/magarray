// The board as it lies there, seen from the side of the chips: one tile per sensor.
#pragma once

#include "inspector.hpp"
#include "looks.hpp"
#include "theme.hpp"

#include <QWidget>

#include <cstddef>
#include <optional>

class BoardView : public QWidget {
    Q_OBJECT

public:
    explicit BoardView(QWidget* parent = nullptr);

    void set_theme(const Theme& theme);
    void set_look(const Look& look);

    /// `notice` stands in the place of the explanation when there are no values.
    void set_values(const std::optional<BoardValues>& values, const QString& notice);
    const QString& notice() const { return notice_; }

    void select(std::size_t sensor);

    /// Turns the drawing by a quarter, clockwise.
    void turn();

    QSize sizeHint() const override { return {720, 640}; }
    QSize minimumSizeHint() const override { return {360, 380}; }

signals:
    void selected(std::size_t sensor);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    bool event(QEvent* event) override;

private:
    QRectF board_area() const;
    QRectF tile(std::size_t sensor) const;
    bool shows_needles() const;
    std::optional<std::size_t> sensor_at(QPointF position) const;

    void draw_headline(QPainter& painter) const;
    void draw_scale(QPainter& painter, const Scale& scale) const;
    void draw_processor(QPainter& painter) const;
    void draw_needle_key(QPainter& painter) const;
    void draw_tile(QPainter& painter, std::size_t sensor) const;
    void draw_needle(QPainter& painter, QRectF area, const magarray::Vector& v,
                     const QColor& fill) const;
    void draw_noise(QPainter& painter, QRectF area, const SensorValues& v,
                    const magarray::Vector& usual_noise) const;
    void draw_state(QPainter& painter, QRectF tile, const magarray::SensorCheck& check,
                    const QColor& ink) const;

    const Theme* theme_ = &light_theme();
    const Look* look_ = &looks().front();
    std::optional<BoardValues> values_;
    QString notice_;
    std::size_t selected_ = 0;
    int quarters_ = 0;
};
