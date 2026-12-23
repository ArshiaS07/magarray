#include "text.hpp"

#include <QStringList>

#include <cmath>
#include <optional>
#include <utility>

using magarray::kSensors;
using magarray::SensorCheck;
using magarray::SensorState;
using magarray::Vector;

namespace {

/// A row of the table: x, y and z, and the size of all three.
QString row(const QString& title, const std::optional<Vector>& field) {
    QString html = QString("<tr><td>%1&nbsp;</td>").arg(title);
    for (std::size_t axis = 0; axis < 3; ++axis) {
        html += QString("<td align='right' width='64'>%1</td>")
                    .arg(field ? digits((*field)[axis]) : "–");
    }
    return html +
           QString("<td align='right' width='72'><b>%1</b></td></tr>").arg(digits(size_of(field)));
}

QString colored(const QString& text, const QColor& color) {
    return QString("<span style='color:%1'>%2</span>").arg(color.name(), text);
}

}  // namespace

QString digits(double value) {
    if (value == kBeyond) {
        return "beyond";
    }
    const double size = std::abs(value);
    return QString::number(value, 'f', size < 9.995 ? 2 : size < 99.95 ? 1 : 0);
}

QString quantity(double value, const QString& unit) {
    return value == kBeyond ? "beyond the range" : digits(value) + " " + unit;
}

QString clock_text(double seconds) {
    const auto tenths = static_cast<int>(seconds * 10);
    return QString("%1:%2.%3")
        .arg(tenths / 600)
        .arg(tenths / 10 % 60, 2, 10, QChar('0'))
        .arg(tenths % 10);
}

QString state_sentence(const SensorCheck& check) {
    const QString word = QString::fromStdString(to_string(check));
    switch (check.state) {
    case SensorState::ok:
        return "nothing conspicuous";
    case SensorState::silent:
        return word + ": no new reading in the last half second";
    case SensorState::saturated:
        return word + ": beyond the range in the last 5 s";
    case SensorState::stuck:
    case SensorState::noisy:
        return QString("%1: %2 times the usual noise").arg(word, digits(check.ratio));
    }
    std::unreachable();
}

QString sensor_text(const std::optional<BoardValues>& values, std::size_t sensor,
                    const Theme& theme) {
    QString text = QString("<b style='font-size:large'>Sensor %1</b>").arg(sensor);
    if (!values) {
        return text;
    }
    const SensorValues& v = values->sensors[sensor];
    const QString state =
        colored("●", state_color(theme, v.check.state)) + " " + state_sentence(v.check);
    const QString table =
        QString("<table cellspacing='0' cellpadding='2'><tr style='color:%1'><td>µT</td>"
                "<td align='right'>x</td><td align='right'>y</td><td align='right'>z</td>"
                "<td align='right'>total</td></tr>%2%3%4</table>")
            .arg(theme.muted.name(), row("field", v.field), row("change", v.change),
                 row("noise", v.noise));
    const QString rest =
        QString("%1 new readings per second, signal %2, peak %3")
            .arg(digits(v.check.rate), quantity(v.signal, "× noise"), quantity(v.peak, "µT"));
    return text + " &nbsp; " + state + table + colored(rest, theme.muted);
}

QString findings_text(const std::optional<BoardValues>& values, const Theme& theme) {
    constexpr qsizetype kMost = 6;
    if (!values) {
        return {};
    }
    QStringList lines;
    for (std::size_t sensor = 0; sensor < kSensors; ++sensor) {
        const SensorCheck& check = values->sensors[sensor].check;
        if (check.state != SensorState::ok) {
            lines += QString("<a href='%1' style='color:%2'>Sensor %1</a>&nbsp; %3")
                         .arg(sensor)
                         .arg(theme.axes[0].name(), state_sentence(check));
        }
    }
    if (lines.isEmpty()) {
        return colored("No sensor is conspicuous", theme.muted);
    }
    if (lines.size() > kMost) {
        const QString rest = QString("and %1 more").arg(lines.size() - kMost + 1);
        lines = lines.first(kMost - 1) + QStringList(rest);
    }
    return lines.join("<br>");
}
