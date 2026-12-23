#include "looks.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>

using namespace magarray;
using testing::ElementsAre;
using testing::Optional;

namespace {

const Look& look(const QString& name) {
    return *std::ranges::find(looks(), name, &Look::name);
}

/// Every sensor has a field and a change of 0.
BoardValues quiet_board() {
    BoardValues board;
    board.sensors.fill({.field = Vector{}, .change = Vector{}});
    return board;
}

TEST(Looks, ScaleIsLogarithmic) {
    const Scale scale{.unit = "µT", .ticks = {1, 10, 100}};
    EXPECT_DOUBLE_EQ(scale.position(1), 0);
    EXPECT_DOUBLE_EQ(scale.position(10), 0.5);
    EXPECT_DOUBLE_EQ(scale.position(100), 1);
    EXPECT_DOUBLE_EQ(scale.position(0), 0) << "below its beginning";
    EXPECT_GT(scale.position(kBeyond), 1);
}

TEST(Looks, NameTheSensorWithTheLargestValue) {
    BoardValues board = quiet_board();
    board.sensors[7] = {.field = Vector{0, 30, 40}, .change = Vector{3, 0, -4}, .peak = 6};
    EXPECT_EQ(look("Field").headline(board), "Up to 50.0 µT, at sensor 7");
    EXPECT_EQ(look("Change").headline(board), "Up to 5.00 µT, at sensor 7");
    EXPECT_EQ(look("Peak").headline(board), "Up to 6.00 µT, at sensor 7");
}

TEST(Looks, SayWhatIsBeyondTheRange) {
    BoardValues board = quiet_board();
    board.sensors[7] = {.signal = kBeyond};
    EXPECT_EQ(look("Change").headline(board), "Beyond the range, at sensor 7");
    board.sensors[9] = {.signal = kBeyond};
    EXPECT_EQ(look("Change").headline(board), "Beyond the range, at 2 sensors");
    EXPECT_EQ(look("Change").needle(board.sensors[7]), std::nullopt);
    EXPECT_EQ(look("Field").needle(board.sensors[7]), std::nullopt);
}

TEST(Looks, CountTheSensorsThatSeeTheMagnet) {
    BoardValues board = quiet_board();
    board.sensors[3].signal = 2.9;
    board.sensors[4].signal = 3;
    board.sensors[5].signal = 1000;
    EXPECT_EQ(look("Signal").headline(board), "2 of 25 sensors see it");
}

TEST(Looks, NeedlePointsNowhereInTheNoise) {
    SensorValues v{.field = Vector{1, 2, 3}, .change = Vector{0.1, 0, 0}, .signal = 0.9};
    EXPECT_EQ(look("Change").needle(v), std::nullopt);
    EXPECT_THAT(look("Field").needle(v), Optional(ElementsAre(1, 2, 3)));
    v.signal = 1;
    EXPECT_THAT(look("Change").needle(v), Optional(ElementsAre(0.1, 0, 0)));
}

TEST(Looks, GiveTheUsualNoise) {
    BoardValues board = quiet_board();
    board.sensors[2].noise = {0.4, 0.9, 0.3};
    EXPECT_EQ(look("Noise").headline(board), "The field is changing");
    board.usual_noise = {0.35, 0.36, 0.3};
    EXPECT_EQ(look("Noise").headline(board), "Usually 0.35, 0.36, 0.30 µT on x, y, z");
    EXPECT_EQ(look("Noise").value(board.sensors[2]), 0.9);
}

}  // namespace
