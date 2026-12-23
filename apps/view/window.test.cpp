// The whole window with recordings of real boards, driven by its keys.

#include "window.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <QApplication>
#include <QLabel>
#include <QTest>

#include <chrono>
#include <string>

using namespace magarray;
using namespace std::chrono_literals;
using testing::HasSubstr;

namespace {

constexpr double kScale = 0.0125;  // uT per count

const QString kBoard = MAGARRAY_TESTDATA "/board1-channel2.bsr";  // 191 scans in 2.3 s
const QString kNoBoard = MAGARRAY_TESTDATA "/lost-link.bsr";

/// Stands at a time of the recording, or at the end that is closer.
Player player_of(const QString& path, Time::duration at = 0s) {
    Player player(Recording::open(path.toStdString()).value());
    player.go_to(player.start() + at);
    return player;
}

/// Everything that the window writes in its labels, and what it says in the place of the values.
std::string text_of(const Window& window) {
    std::string text = window.findChild<BoardView*>()->notice().toStdString() + "\n";
    for (const QLabel* label : window.findChildren<QLabel*>()) {
        text += label->text().toStdString() + "\n";
    }
    return text;
}

TEST(Window, ShowsARecording) {
    Window window(player_of(kBoard, 2s), kBoard, kScale);
    EXPECT_THAT(text_of(window), HasSubstr("board1-channel2.bsr"));
    EXPECT_THAT(text_of(window), HasSubstr("whole recording: 191 scans, 0 lost"));
    window.select(24);
    EXPECT_THAT(text_of(window), HasSubstr("Sensor 24"));
}

TEST(Window, SaysWhenBytesAreNoScans) {
    Window window(player_of(kNoBoard), kNoBoard, kScale);
    EXPECT_THAT(text_of(window), HasSubstr("no messages of a board"));
}

}  // namespace

int main(int argc, char** argv) {
    testing::InitGoogleMock(&argc, argv);
    qputenv("QT_QPA_PLATFORM", "offscreen");  // no screen is needed
    const QApplication app(argc, argv);
    return RUN_ALL_TESTS();
}
