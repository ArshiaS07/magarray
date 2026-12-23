#include "theme.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

// One hue from light to dark, in steps of equal contrast.
constexpr std::array<QRgb, 13> kBlues{0xCCE3FD, 0xB6D5F8, 0x9DC8F7, 0x84B9F3, 0x6AABF1,
                                      0x519CED, 0x338CED, 0x257DE0, 0x2370CD, 0x1B64BE,
                                      0x1757AC, 0x0F4A96, 0x0E3D7E};

std::array<QColor, 13> blues(bool light_first) {
    std::array<QColor, 13> ramp;
    std::ranges::transform(kBlues, ramp.begin(), [](QRgb rgb) { return QColor(rgb); });
    if (!light_first) {
        std::ranges::reverse(ramp);
    }
    return ramp;
}

/// WCAG 2.2, "relative luminance".
double luminance(const QColor& color) {
    const auto linear = [](float component) {
        const auto c = static_cast<double>(component);
        return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF()) +
           0.0722 * linear(color.blueF());
}

}  // namespace

const Theme& light_theme() {
    static const Theme theme{
        .page = 0xF3F4F6,
        .surface = 0xFFFFFF,
        .ink = 0x191919,
        .muted = 0x666666,
        .grid = 0xE7E7E7,
        .axis = 0xC2C2C2,
        .quiet = 0xB8B8B8,
        .neutral = 0xEFEFEF,
        .axes = {QColor(0x257DE0), QColor(0xF47230), QColor(0x00B894)},
        .ramp = blues(true),
        .good = 0x0AAC23,
        .warning = 0xFBB315,
        .serious = 0xF18A59,
        .critical = 0xDC3C3D,
    };
    return theme;
}

const Theme& dark_theme() {
    static const Theme theme{
        .page = 0x0B0B0B,
        .surface = 0x191919,
        .ink = 0xEFEFEF,
        .muted = 0x9C9C9C,
        .grid = 0x303030,
        .axis = 0x474747,
        .quiet = 0x646464,
        .neutral = 0x2C2C2C,
        .axes = {QColor(0x338CED), QColor(0xE76624), QColor(0x00C49A)},
        .ramp = blues(false),
        .good = 0x0AAC23,
        .warning = 0xFBB315,
        .serious = 0xF18A59,
        .critical = 0xDC3C3D,
    };
    return theme;
}

QColor ramp_color(const Theme& theme, double t) {
    const double position = std::clamp(t, 0.0, 1.0) * static_cast<double>(theme.ramp.size() - 1);
    const auto step = std::min(static_cast<std::size_t>(position), theme.ramp.size() - 2);
    const auto part = static_cast<float>(position - static_cast<double>(step));
    const QColor& a = theme.ramp[step];
    const QColor& b = theme.ramp[step + 1];
    return QColor::fromRgbF(std::lerp(a.redF(), b.redF(), part),
                            std::lerp(a.greenF(), b.greenF(), part),
                            std::lerp(a.blueF(), b.blueF(), part));
}

QColor state_color(const Theme& theme, magarray::SensorState state) {
    switch (state) {
    case magarray::SensorState::ok:
        return theme.good;
    case magarray::SensorState::silent:
    case magarray::SensorState::saturated:
        return theme.critical;
    case magarray::SensorState::stuck:
        return theme.serious;
    case magarray::SensorState::noisy:
        return theme.warning;
    }
    std::unreachable();
}

QColor ink_on(const QColor& fill) {
    // The contrast ratio of WCAG 2.2 against white and against black is the same at this luminance.
    return luminance(fill) > 0.179 ? QColor(0x111111) : QColor(0xFFFFFF);
}

QPalette qt_palette(const Theme& theme) {
    QPalette palette;
    palette.setColor(QPalette::Window, theme.page);
    palette.setColor(QPalette::WindowText, theme.ink);
    palette.setColor(QPalette::Base, theme.surface);
    palette.setColor(QPalette::AlternateBase, theme.page);
    palette.setColor(QPalette::Text, theme.ink);
    palette.setColor(QPalette::PlaceholderText, theme.muted);
    palette.setColor(QPalette::Button, theme.surface);
    palette.setColor(QPalette::ButtonText, theme.ink);
    palette.setColor(QPalette::ToolTipBase, theme.surface);
    palette.setColor(QPalette::ToolTipText, theme.ink);
    palette.setColor(QPalette::Highlight, theme.axes[0]);
    palette.setColor(QPalette::HighlightedText, QColor(0xFFFFFF));
    palette.setColor(QPalette::Mid, theme.axis);
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, theme.axis);
    palette.setColor(QPalette::Disabled, QPalette::Text, theme.axis);
    return palette;
}
