#include "inspector.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <numbers>
#include <optional>
#include <vector>

using namespace magarray;
using namespace std::chrono_literals;
using testing::DoubleNear;
using testing::ElementsAre;

namespace {

constexpr Time kStart{100s};
constexpr double kScale = 0.0125;  // uT per count

/// 80 scans per second. A magnet visits sensors 7 and 8 from 6 s to 7 s, with 1600 counts on y. All
/// sensors but 7 have a noise on x that jumps between -40 and 40 counts, which is 40 * sqrt(2) by the
/// differences.
std::vector<Scan> a_visit() {
    std::vector<Scan> scans(10 * 80 + 1);
    for (std::size_t i = 0; i < scans.size(); ++i) {
        const auto t = static_cast<int>(i) * 12500us;
        const std::int16_t noise = i % 2 == 0 ? 40 : -40;
        const std::int16_t visit = t > 6s && t <= 7s ? 1600 : 0;
        scans[i].arrival = kStart + t;
        scans[i].updated.set();
        scans[i].readings.fill({noise, 0, 0});
        scans[i].readings[7] = {0, visit, 800};
        scans[i].readings[8] = {noise, visit, 0};
    }
    return scans;
}

TEST(SizeOf, TakesAllAxes) {
    EXPECT_DOUBLE_EQ(size_of(Vector{2, 3, 6}), 7);
    EXPECT_EQ(size_of(std::nullopt), kBeyond);
}

TEST(Inspector, ShowsTheChangeSinceTheZero) {
    const auto scans = a_visit();
    Inspector inspector(kScale);
    inspector.set_zero(scans, kStart + 5s);
    const BoardValues values = inspector.at(scans, kStart + 7s).value();
    EXPECT_THAT(values.sensors[7].field.value(),
                ElementsAre(0, DoubleNear(20, 1e-9), DoubleNear(10, 1e-9)));
    EXPECT_THAT(values.sensors[7].change.value(),
                ElementsAre(0, DoubleNear(20, 1e-9), DoubleNear(0, 1e-9)));
    EXPECT_THAT(values.sensors[9].change.value(), ElementsAre(0, 0, 0));
}

TEST(Inspector, MeasuresTheSignalInTheNoise) {
    const auto scans = a_visit();
    Inspector inspector(kScale);
    inspector.set_zero(scans, kStart + 5s);
    const BoardValues values = inspector.at(scans, kStart + 7s).value();
    const double noise = 0.5 * std::numbers::sqrt2;  // uT, 40 counts are 0.5 uT
    EXPECT_NEAR(values.sensors[8].signal, 20 / noise, 0.1);
    EXPECT_NEAR(values.sensors[9].noise[0], noise, 1e-9);
    EXPECT_NEAR(values.usual_noise.value()[0], noise, 1e-9);
    EXPECT_NEAR(values.sensors[7].signal, 20 / 0.61, 1e-6)
        << "without noise, that of the data sheet";
}

TEST(Inspector, KeepsThePeakWhateverTheWayToTheMoment) {
    const auto scans = a_visit();
    Inspector inspector(kScale);
    inspector.set_zero(scans, kStart + 5s);
    const auto peak = [&](Time t) { return inspector.at(scans, t).value().sensors[7].peak; };
    EXPECT_NEAR(peak(kStart + 6s), 0, 1e-9);
    EXPECT_NEAR(peak(kStart + 9s), 20, 1e-9) << "over the visit";
    EXPECT_NEAR(peak(kStart + 6s), 0, 1e-9) << "back before it";
    EXPECT_NEAR(peak(kStart + 6100ms), 20, 1e-9);
    EXPECT_NEAR(peak(kStart + 2s), 0, 1e-9) << "before the zero";
    EXPECT_NEAR(peak(kStart + 9s), 20, 1e-9);
    inspector.set_zero(scans, kStart + 9500ms);
    EXPECT_NEAR(peak(kStart + 10s), 0, 1e-9) << "a new zero forgets it";
    EXPECT_NEAR(peak(kStart + 5s), 0, 1e-9);
    EXPECT_NEAR(peak(kStart + 10s), 0, 1e-9) << "only what comes after the zero counts";

    inspector.set_zero(scans, kStart + 5s);
    EXPECT_NEAR(peak(kStart + 5500ms), 0, 1e-9);
    inspector.set_zero(scans, kStart + 9500ms);
    EXPECT_NEAR(peak(kStart + 10s), 0, 1e-9) << "a zero after the visit does not see it";
}

TEST(Inspector, HasNoValuesBeyondTheRange) {
    auto scans = a_visit();
    scans[408].readings[3][2] = kAmbiguousCount;  // at 5.1 s
    Inspector inspector(kScale);
    inspector.set_zero(scans, kStart + 5s);
    const auto sensor = [&](Time t) { return inspector.at(scans, t).value().sensors[3]; };
    EXPECT_TRUE(sensor(kStart + 5s).field);

    const SensorValues beyond = sensor(kStart + 5200ms);
    EXPECT_FALSE(beyond.field);
    EXPECT_FALSE(beyond.change);
    EXPECT_EQ(beyond.signal, kBeyond);
    EXPECT_EQ(beyond.peak, kBeyond);
    EXPECT_EQ(beyond.check.state, SensorState::saturated);

    const SensorValues later = sensor(kStart + 10s);
    EXPECT_TRUE(later.field);
    EXPECT_NEAR(later.signal, 0, 1);
    EXPECT_EQ(later.peak, kBeyond) << "since the zero";
    EXPECT_EQ(later.check.state, SensorState::saturated) << "in the last 5 s";
}

TEST(Inspector, KeepsItsZeroWhereThereAreNoScans) {
    const auto scans = a_visit();
    Inspector inspector(kScale);
    inspector.set_zero(scans, kStart + 1h);
    EXPECT_NEAR(inspector.at(scans, kStart + 5s).value().sensors[7].signal, 10 / 0.61, 1e-6)
        << "no zero yet, but the noise of the data sheet";
    inspector.set_zero(scans, kStart + 5s);
    inspector.set_zero(scans, kStart + 1h);
    EXPECT_EQ(inspector.zero_time(), kStart + 5s);
    EXPECT_NEAR(inspector.zero()[7][2], 10, 1e-9);
}

TEST(Inspector, SaysWhenThereAreNoScans) {
    const auto scans = a_visit();
    Inspector inspector(kScale);
    EXPECT_FALSE(inspector.at(scans, kStart - 1s));
    EXPECT_FALSE(inspector.at(scans, kStart + 11s));
    EXPECT_FALSE(inspector.at({}, kStart));
}

}  // namespace
