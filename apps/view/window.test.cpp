// The whole window with recordings of real boards, driven by its keys.

#include "window.hpp"

#include <pl_record.hpp>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <tests/encode.hpp>
#include <tests/files.hpp>

#include <QApplication>
#include <QComboBox>
#include <QImage>
#include <QLabel>
#include <QPushButton>
#include <QTest>

#include <algorithm>
#include <chrono>
#include <string>

using namespace magarray;
using namespace magarray::test;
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

QImage picture_of(Window& window) {
    return window.grab().toImage();
}

/// Waits for it, 5 s at most. After a click, a button fades to its new look.
void expect_picture(Window& window, const QImage& expected) {
    EXPECT_TRUE(QTest::qWaitFor([&] { return picture_of(window) == expected; }));
}

void press(Window& window, Qt::Key key) {
    window.show();
    ASSERT_TRUE(QTest::qWaitForWindowActive(&window)) << "else it gets no keys";
    QTest::keyClick(&window, key);
    // A button that is pressed by its key acts when it comes up again, 100 ms later.
    EXPECT_TRUE(QTest::qWaitFor([&window] {
        return std::ranges::none_of(window.findChildren<QPushButton*>(), &QPushButton::isDown);
    }));
}

TEST(Window, ShowsARecording) {
    Window window(player_of(kBoard, 2s), kBoard, kScale);
    EXPECT_THAT(text_of(window), HasSubstr("board1-channel2.bsr"));
    EXPECT_THAT(text_of(window), HasSubstr("whole recording: 191 scans, 0 lost"));
    window.select(24);
    EXPECT_THAT(text_of(window), HasSubstr("Sensor 24"));
}

TEST(Window, EveryKeyWorks) {
    Window window(player_of(kBoard, 1s), kBoard, kScale);
    QImage last = picture_of(window);
    for (const Qt::Key key : {Qt::Key_2, Qt::Key_3, Qt::Key_4, Qt::Key_5, Qt::Key_1, Qt::Key_D,
                              Qt::Key_R, Qt::Key_T, Qt::Key_Home, Qt::Key_Right, Qt::Key_Z,
                              Qt::Key_Left, Qt::Key_PageDown, Qt::Key_PageUp, Qt::Key_End}) {
        press(window, key);
        const QImage now = picture_of(window);
        EXPECT_FALSE(now == last) << "key " << QKeySequence(key).toString().toStdString();
        last = now;
    }
}

TEST(Window, PlaysAndStopsAtTheEnd) {
    Window at_the_end(player_of(kBoard, 10s), kBoard, kScale);
    Window window(player_of(kBoard, 2s), kBoard, kScale);
    ASSERT_FALSE(picture_of(window) == picture_of(at_the_end));
    press(window, Qt::Key_Space);
    expect_picture(window, picture_of(at_the_end));
}

TEST(Window, SaysWhenBytesAreNoScans) {
    Window window(player_of(kNoBoard), kNoBoard, kScale);
    EXPECT_THAT(text_of(window), HasSubstr("no messages of a board"));
    for (const Qt::Key key :
         {Qt::Key_Z, Qt::Key_Space, Qt::Key_Left, Qt::Key_End, Qt::Key_T, Qt::Key_4}) {
        press(window, key);
    }
}

TEST(Window, BeginsAfreshWithAnotherRecording) {
    Window fresh(player_of(kNoBoard), kNoBoard, kScale);
    Window window(player_of(kBoard, 2s), kBoard, kScale);
    press(window, Qt::Key_Z);
    window.set_recording(player_of(kNoBoard), kNoBoard);
    expect_picture(window, picture_of(fresh));
}

TEST(Window, FollowsAGrowingFile) {
    const TemporaryFile file;
    auto writer = pl::record::Writer::create(file.path(), "{}").value();
    const QString path = QString::fromStdString(file.path().string());
    Player player = player_of(path);
    player.follow();
    Window window(std::move(player), path, kScale);
    EXPECT_THAT(text_of(window), HasSubstr("Nothing has arrived yet"));

    const auto add_scan = [&](Time::duration at, int board) {
        ASSERT_TRUE(writer.write(Time(100s) + at, scan(0, {}, board)));
    };
    const auto comes = [&window](const std::string& text) {
        return QTest::qWaitFor([&] { return text_of(window).contains(text); });
    };
    add_scan(0s, 1);
    EXPECT_TRUE(comes("whole recording: 1 scans")) << text_of(window);
    add_scan(1s, 1);
    EXPECT_TRUE(comes("whole recording: 2 scans")) << text_of(window);

    // A second board joins. The window offers it and stays with the first.
    window.show();
    const auto* boards = window.findChild<QComboBox*>("boards");
    EXPECT_FALSE(boards->isVisible());
    add_scan(2s, 0);
    EXPECT_TRUE(QTest::qWaitFor([&] { return boards->isVisible(); }));
    EXPECT_EQ(boards->currentText(), "Board 1");
}

}  // namespace

int main(int argc, char** argv) {
    testing::InitGoogleMock(&argc, argv);
    qputenv("QT_QPA_PLATFORM", "offscreen");  // no screen is needed
    const QApplication app(argc, argv);
    return RUN_ALL_TESTS();
}
