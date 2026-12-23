#include "player.hpp"

#include <magarray/raw_file.hpp>

#include <tests/encode.hpp>
#include <tests/files.hpp>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <chrono>

using namespace magarray;
using namespace magarray::test;
using namespace std::chrono_literals;
using testing::IsEmpty;
using testing::SizeIs;

namespace {

constexpr Time kStart{100s};

/// A recording that is still being made.
class GrowingFile {
public:
    void add_scan(Time::duration at, int board = 0) {
        ASSERT_TRUE(writer_.write({.arrival = kStart + at, .bytes = scan(0, {}, board)}));
    }
    Recording open() const { return Recording::open(file_.path()).value(); }

private:
    TemporaryFile file_;
    RawFileWriter writer_ = RawFileWriter::create(file_.path(), "{}").value();
};

class PlayerTest : public testing::Test {
protected:
    PlayerTest() {
        for (const auto at : {0s, 1s, 2s, 3s}) {
            file_.add_scan(at);
        }
    }

    GrowingFile file_;
};

TEST_F(PlayerTest, BeginsAtTheFirstScan) {
    const Player player(file_.open());
    EXPECT_EQ(player.board(), 0);
    EXPECT_THAT(player.scans(), SizeIs(4));
    EXPECT_EQ(player.now(), kStart);
    EXPECT_EQ(player.state(), Player::State::paused);
}

TEST_F(PlayerTest, StaysWithinTheRecording) {
    Player player(file_.open());
    player.go_to(kStart + 1500ms);
    EXPECT_EQ(player.now(), kStart + 1500ms);
    player.go_to(kStart + 4s);
    EXPECT_EQ(player.now(), kStart + 3s);
    player.go_to(kStart - 1s);
    EXPECT_EQ(player.now(), kStart);
}

TEST_F(PlayerTest, PlaysAndStopsAtTheEnd) {
    Player player(file_.open());
    EXPECT_FALSE(player.advance(1s)) << "paused";
    player.play();
    EXPECT_TRUE(player.advance(1s));
    EXPECT_EQ(player.now(), kStart + 1s);
    player.go_to(kStart + 2s);
    EXPECT_EQ(player.state(), Player::State::playing) << "goes on from there";
    EXPECT_TRUE(player.advance(5s));
    EXPECT_EQ(player.now(), kStart + 3s);
    EXPECT_EQ(player.state(), Player::State::paused);

    player.play();
    EXPECT_EQ(player.now(), kStart) << "once more from the beginning";
    player.advance(1s);
    player.pause();
    EXPECT_FALSE(player.advance(1s));
    EXPECT_EQ(player.now(), kStart + 1s);
}

TEST_F(PlayerTest, FollowsAGrowingFile) {
    Player player(file_.open());
    player.follow();
    EXPECT_EQ(player.now(), kStart + 3s);
    EXPECT_FALSE(player.read_on());
    EXPECT_FALSE(player.advance(1s));

    file_.add_scan(4s);
    EXPECT_TRUE(player.read_on());
    EXPECT_TRUE(player.advance(1ms));
    EXPECT_EQ(player.now(), kStart + 4s);

    player.go_to(kStart + 1s);
    EXPECT_EQ(player.state(), Player::State::paused);
    file_.add_scan(5s);
    EXPECT_TRUE(player.read_on());
    EXPECT_FALSE(player.advance(1ms));
    EXPECT_EQ(player.now(), kStart + 1s);
}

TEST_F(PlayerTest, AnotherBoardJoins) {
    Player player(file_.open());
    player.go_to(kStart + 1s);
    file_.add_scan(4s, 2);
    file_.add_scan(5s, 2);
    ASSERT_TRUE(player.read_on());
    EXPECT_EQ(player.board(), 0);
    EXPECT_EQ(player.now(), kStart + 1s);

    player.choose_board(2);
    EXPECT_EQ(player.board(), 2);
    EXPECT_THAT(player.scans(), SizeIs(2));
    EXPECT_EQ(player.now(), kStart + 4s);
    player.follow();
    player.choose_board(0);
    EXPECT_EQ(player.now(), kStart + 3s) << "following, so to its end";
}

TEST(Player, WaitsForTheFirstBoard) {
    GrowingFile file;
    Player player(file.open());
    EXPECT_FALSE(player.board());
    EXPECT_THAT(player.scans(), IsEmpty());
    player.go_to(kStart);
    player.play();
    player.advance(1s);
    EXPECT_EQ(player.state(), Player::State::paused) << "there is nothing to play";
    player.follow();
    EXPECT_FALSE(player.advance(1s));

    file.add_scan(1s, 3);
    file.add_scan(2s, 3);
    EXPECT_TRUE(player.read_on());
    EXPECT_EQ(player.board(), 3);
    EXPECT_EQ(player.now(), kStart + 2s);
}

}  // namespace
