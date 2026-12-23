#include <magarray/monitor.hpp>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <numbers>
#include <random>
#include <vector>

using namespace magarray;
using namespace std::chrono_literals;
using testing::DoubleNear;
using testing::Each;
using testing::ElementsAre;
using testing::IsEmpty;
using testing::SizeIs;

namespace {

constexpr Time kStart{100s};
constexpr double kUsualNoise = 36;  // counts, 0.45 uT

/// A made-up board. Every sensor has a new reading in every second scan.
struct Board {
    std::array<Vector, kSensors> noise{};  ///< counts rms

    /// What a sensor's x axis reads besides, in counts.
    std::function<double(std::size_t sensor, double seconds)> field = [](auto, auto) { return 0; };

    Board() { noise.fill({kUsualNoise, kUsualNoise, kUsualNoise}); }

    std::vector<Scan> run(double seconds) const {
        std::mt19937 random(1);
        std::normal_distribution<double> normal;
        std::vector<Scan> scans;
        for (int i = 0; i <= std::lround(seconds * 80); ++i) {
            Scan scan = scans.empty() ? Scan{} : scans.back();
            scan.arrival = kStart + i * 12500us;
            scan.updated.reset();
            for (std::size_t sensor = i % 2 == 0 ? 0 : 1; sensor < kSensors; sensor += 2) {
                const Vector still{1000 + field(sensor, i / 80.0), 1000, -1000};
                for (std::size_t axis = 0; axis < 3; ++axis) {
                    scan.readings[sensor][axis] = static_cast<std::int16_t>(
                        std::lround(still[axis] + noise[sensor][axis] * normal(random)));
                }
                scan.updated.set(sensor);
            }
            scans.push_back(scan);
        }
        return scans;
    }
};

std::array<SensorCheck, kSensors> check(std::span<const Scan> scans) {
    return check_board(scans).sensors;
}

TEST(CheckBoard, AGoodBoard) {
    Board board;
    board.noise[4] = {1.5 * kUsualNoise, kUsualNoise, kUsualNoise};  // some have a little more
    const auto [checks, usual_noise] = check_board(board.run(5));
    EXPECT_THAT(usual_noise.value(), Each(DoubleNear(kUsualNoise, 0.05 * kUsualNoise)));
    for (std::size_t sensor = 0; sensor < kSensors; ++sensor) {
        EXPECT_EQ(checks[sensor].state, SensorState::ok) << "sensor " << sensor;
        EXPECT_TRUE(checks[sensor].at_rest) << "sensor " << sensor;
        EXPECT_NEAR(checks[sensor].rate, 40, 0.01) << "sensor " << sensor;
        for (std::size_t axis = 0; axis < 3; ++axis) {
            // 200 readings give the noise with a deviation of 6 %. None of 75 should be off by
            // four times that.
            EXPECT_NEAR(checks[sensor].noise[axis] / board.noise[sensor][axis], 1, 0.24);
        }
    }
}

TEST(CheckBoard, FindsNoisyAndStuckAxes) {
    Board board;
    board.noise[7][1] = 2.5 * kUsualNoise;
    board.noise[3][2] = 0.1 * kUsualNoise;
    const auto checks = check(board.run(5));
    EXPECT_EQ(checks[7].state, SensorState::noisy);
    EXPECT_EQ(checks[7].axis, 1U);
    EXPECT_NEAR(checks[7].ratio, 2.5, 0.4);
    EXPECT_EQ(checks[3].state, SensorState::stuck);
    EXPECT_EQ(checks[3].axis, 2U);
    EXPECT_NEAR(checks[3].ratio, 0.1, 0.02);
    EXPECT_EQ(std::ranges::count(checks, SensorState::ok, &SensorCheck::state), 23);
}

TEST(CheckBoard, AnAxisCanBeStuckOnAllSensors) {
    Board board;
    board.noise.fill({kUsualNoise, kUsualNoise, 0});
    for (const SensorCheck& sensor : check(board.run(5))) {
        EXPECT_EQ(sensor.state, SensorState::stuck);
        EXPECT_EQ(sensor.axis, 2U);
        EXPECT_EQ(sensor.ratio, 0);
    }
}

TEST(CheckBoard, FindsASilentSensor) {
    auto scans = Board().run(5);
    for (std::size_t i = scans.size() - 50; i < scans.size(); ++i) {  // the last 0.6 s
        scans[i].updated.reset(12);
    }
    for (std::size_t i = scans.size() - 30; i < scans.size(); ++i) {  // the last 0.4 s
        scans[i].updated.reset(13);
    }
    const auto checks = check(scans);
    EXPECT_EQ(checks[12].state, SensorState::silent);
    EXPECT_EQ(checks[13].state, SensorState::ok);
}

TEST(CheckBoard, FindsTheEndOfTheRange) {
    constexpr std::int16_t kLimit = kAmbiguousCount;
    auto scans = Board().run(5);
    scans[100].readings[1] = {0, kLimit, 0};
    scans[100].readings[2] = {0, 0, -kLimit};
    scans[100].readings[3] = {kLimit - 1, 0, 0};
    const auto checks = check(scans);
    EXPECT_EQ(checks[1].state, SensorState::saturated);
    EXPECT_EQ(checks[2].state, SensorState::saturated);
    EXPECT_EQ(checks[3].state, SensorState::ok);
}

TEST(CheckBoard, AChangingFieldIsNotNoise) {
    Board board;
    // A magnet passes slowly at sensors 0 to 4, with 2.5 uT, and quickly at 5 to 9, with 25 uT.
    board.field = [](std::size_t sensor, double t) {
        return sensor < 5    ? 200 * std::sin(t * std::numbers::pi / 5)
               : sensor < 10 ? 2000 * std::sin(t * std::numbers::pi * 4)
                             : 0;
    };
    board.noise[20][0] = 2.5 * kUsualNoise;
    const auto checks = check(board.run(5));
    for (std::size_t sensor = 0; sensor < kSensors; ++sensor) {
        EXPECT_EQ(checks[sensor].at_rest, sensor >= 10) << "sensor " << sensor;
        EXPECT_EQ(checks[sensor].state, sensor == 20 ? SensorState::noisy : SensorState::ok);
    }
    EXPECT_NEAR(checks[0].noise[0] / kUsualNoise, 1, 0.25)
        << "the differences leave a slow change out";
}

TEST(CheckBoard, DoesNotJudgeFromTooLittle) {
    Board board;
    board.noise[20][0] = 5 * kUsualNoise;
    for (const SensorCheck& sensor : check(board.run(2))) {
        EXPECT_EQ(sensor.state, SensorState::ok) << "from 2 s";
    }
    const auto moving = [](std::size_t sensors) {
        return [sensors](std::size_t sensor, double t) { return sensor < sensors ? 400 * t : 0; };
    };
    board.field = moving(20);
    EXPECT_EQ(check(board.run(5))[20].state, SensorState::noisy) << "from 5 sensors at rest";
    board.noise[21][0] = 5 * kUsualNoise;
    board.field = moving(21);
    EXPECT_FALSE(check_board(board.run(5)).usual_noise);
    EXPECT_EQ(check(board.run(5))[21].state, SensorState::ok) << "from 4 sensors at rest";
    for (const SensorCheck& sensor : check({})) {
        EXPECT_EQ(sensor.state, SensorState::ok) << "from nothing";
    }
}

TEST(SensorCheck, HasAWordForEveryState) {
    EXPECT_EQ(to_string({}), "ok");
    EXPECT_EQ(to_string({.state = SensorState::silent}), "silent");
    EXPECT_EQ(to_string({.state = SensorState::saturated}), "saturated");
    EXPECT_EQ(to_string({.state = SensorState::stuck, .axis = 2}), "stuck z");
    EXPECT_EQ(to_string({.state = SensorState::noisy, .axis = 0}), "noisy x");
}

TEST(Between, TakesTheEndAndNotTheBeginning) {
    const auto scans = Board().run(1);
    EXPECT_THAT(between(scans, kStart, kStart + 25ms), SizeIs(2));
    EXPECT_THAT(between(scans, kStart - 1h, kStart), SizeIs(1));
    EXPECT_THAT(between(scans, kStart - 1h, kStart + 1h), SizeIs(81));
    EXPECT_THAT(between(scans, kStart + 1h, kStart + 2h), IsEmpty());
    EXPECT_THAT(between(scans, kStart + 1h, kStart), IsEmpty());
    EXPECT_THAT(between({}, kStart, kStart + 1h), IsEmpty());
}

TEST(MeanReadings, IsTheMean) {
    std::vector<Scan> scans(4);
    scans[0].readings[24] = {4, -8, 100};
    scans[3].readings[24] = {0, 0, 1};
    EXPECT_THAT(mean_readings(scans)[24], ElementsAre(1, -2, 25.25));
    EXPECT_THAT(mean_readings(scans)[0], ElementsAre(0, 0, 0));
}

}  // namespace
