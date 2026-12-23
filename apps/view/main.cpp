// magarray-view: looks at a recording of the board, also while it is being made.

#include "looks.hpp"
#include "player.hpp"
#include "window.hpp"

#include <magarray/scans.hpp>

#include <QApplication>
#include <QCommandLineParser>
#include <QFileDialog>
#include <QStyleHints>

#include <algorithm>
#include <chrono>
#include <print>
#include <utility>

using namespace magarray;

int main(int argc, char** argv) {
    const QApplication app(argc, argv);
    QApplication::setApplicationName("magarray-view");
    QApplication::setStyle("Fusion");

    QStringList names;
    for (const Look& look : looks()) {
        names += look.name.toLower();
    }
    QCommandLineParser parser;
    parser.setApplicationDescription("Shows a recording of the magnetometer board.");
    parser.addHelpOption();
    parser.addPositionalArgument("FILE", "The recording (.bsr). Without it, a dialog asks.",
                                 "[FILE]");
    parser.addOptions({
        {"follow", "Stay at the end of a recording that is still being made."},
        {"at", "Stand still at this time, in seconds from the start.", "S"},
        {"show", "What the tiles show: " + names.join(", ") + ".", "WHAT", names.first()},
        {"sensor", "The selected sensor, 0 to 24.", "N", "12"},
        {"counts-per-gauss", "The scale of the readings.", "N", QString::number(kCountsPerGauss)},
        {"colors", "light or dark. Without it, as the desktop.", "COLORS"},
        {"save", "Write a picture of the window to this file and end.", "PNG"},
    });
    parser.process(app);

    const auto look = names.indexOf(parser.value("show"));
    const double counts_per_gauss = parser.value("counts-per-gauss").toDouble();
    bool is_number = false;
    const std::size_t sensor = parser.value("sensor").toUInt(&is_number);
    if (look < 0 || !(counts_per_gauss > 0) || !is_number || sensor >= kSensors ||
        parser.positionalArguments().size() > 1) {
        parser.showHelp(2);
    }

    const QString path =
        parser.positionalArguments().isEmpty()
            ? QFileDialog::getOpenFileName(nullptr, "Open a recording", {}, "Recordings (*.bsr)")
            : parser.positionalArguments().first();
    if (path.isEmpty()) {
        return 0;
    }
    auto recording = Recording::open(path.toStdString());
    if (!recording) {
        std::println(stderr, "{}", recording.error());
        return 1;
    }
    Player player(std::move(*recording));
    if (parser.isSet("follow")) {
        player.follow();
    } else if (parser.isSet("at")) {
        const std::chrono::duration<double> at(parser.value("at").toDouble());
        player.go_to(player.start() + std::chrono::duration_cast<Time::duration>(at));
    } else {
        player.play();
    }

    Window window(std::move(player), path, 100 / counts_per_gauss);  // 1 gauss is 100 uT
    window.set_dark(parser.isSet("colors")
                        ? parser.value("colors") == "dark"
                        : QApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark);
    window.set_look(static_cast<std::size_t>(look));
    window.select(sensor);
    if (parser.isSet("save")) {
        if (!window.grab().save(parser.value("save"))) {
            std::println(stderr, "{} cannot be written", parser.value("save").toStdString());
            return 1;
        }
        return 0;
    }
    window.show();
    return QApplication::exec();
}
