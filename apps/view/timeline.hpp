// The whole recording as a strip: shows where something happened, and goes there.
#pragma once

#include "theme.hpp"

#include <QWidget>

#include <optional>
#include <vector>

/// All times are seconds from the start of the recording.
class Timeline : public QWidget {
    Q_OBJECT

public:
    explicit Timeline(QWidget* parent = nullptr);

    void set_theme(const Theme& theme);

    /// `heights` are values from 0 to 1, in equal steps over the `length` of the recording.
    void set_overview(std::vector<double> heights, double length);
    double length() const { return length_; }

    void set_positions(double now, double zero);

    QSize sizeHint() const override { return {600, 54}; }
    QSize minimumSizeHint() const override { return {200, 54}; }

signals:
    /// Somebody wants to see this moment.
    void moved(double seconds);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    QRectF strip() const;
    double x_of(double seconds) const;
    double seconds_at(double x) const;
    void draw_overview(QPainter& painter) const;
    void draw_label(QPainter& painter, double seconds, const QString& text,
                    const QColor& color) const;

    const Theme* theme_ = &light_theme();
    std::vector<double> heights_;
    double length_ = 0;
    double now_ = 0;
    double zero_ = 0;
    std::optional<double> pointer_;
};
