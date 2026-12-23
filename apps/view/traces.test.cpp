#include "traces.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

using namespace magarray;
using namespace std::chrono_literals;
using testing::IsEmpty;
using testing::SizeIs;

namespace {

constexpr Time kStart{100s};

/// 20 s in which sensor 3 has a new reading in every second scan: 10 uT on z, and from 10 s to 12 s
/// 40 uT.
std::vector<Scan> a_step() {
    std::vector<Scan> scans(20 * 80 + 1);
    for (std::size_t i = 0; i < scans.size(); ++i) {
        const auto t = static_cast<int>(i) * 12500us;
        scans[i].arrival = kStart + t;
        scans[i].updated[3] = i % 2 == 0;
        scans[i].readings[3][2] = t > 10s && t <= 12s ? 3200 : 800;
    }
    return scans;
}

class Traces : public testing::Test {
protected:
    Traces() { inspector_.set_zero(scans_, kStart + 5s); }

    const std::vector<Scan> scans_ = a_step();
    Inspector inspector_{0.0125};
};

TEST_F(Traces, OfTheAxesHaveOnePointPerNewReading) {
    const auto traces = axes_traces(scans_, kStart + 11s, inspector_, 3, inspector_.zero()[3]);
    ASSERT_THAT(traces[2], SizeIs(400));
    EXPECT_NEAR(traces[2].front().x(), -10 + 0.025, 1e-9);
    EXPECT_NEAR(traces[2].front().y(), 0, 1e-9);
    EXPECT_NEAR(traces[2].back().x(), 0, 1e-9);
    EXPECT_NEAR(traces[2].back().y(), 30, 1e-9);
    EXPECT_NEAR(axes_traces(scans_, kStart + 11s, inspector_, 3, {})[2].back().y(), 40, 1e-9);
}

TEST_F(Traces, OfTheChangesFollowEverySensor) {
    const auto traces = change_traces(scans_, kStart + 11s, inspector_);
    ASSERT_THAT(traces[3], SizeIs(200));
    EXPECT_NEAR(traces[3].front().x(), -9.9125, 1e-9) << "the last of the scans 84 to 87";
    EXPECT_NEAR(traces[3].front().y(), 0, 1e-9);
    EXPECT_NEAR(traces[3].back().x(), 0, 1e-9);
    EXPECT_NEAR(traces[3].back().y(), 30, 1e-9);
    EXPECT_NEAR(traces[4].back().y(), 0, 1e-9);
}

TEST_F(Traces, OfTheChangesOnlyMoveWhileTimePasses) {
    auto scans = scans_;
    for (std::size_t i = 0; i < scans.size(); ++i) {
        scans[i].readings[3][0] = static_cast<std::int16_t>(i * i % 97);
    }
    const auto before = change_traces(scans, kStart + 12s, inspector_)[3];
    const auto after = change_traces(scans, kStart + 12s + 25ms, inspector_)[3];
    ASSERT_EQ(before.size(), after.size());
    for (std::size_t i = 0; i + 1 < before.size(); ++i) {
        EXPECT_NEAR(after[i].x(), before[i].x() - 0.025, 1e-9);
        EXPECT_EQ(after[i].y(), before[i].y());
    }
}

TEST_F(Traces, LeaveOutWhatIsBeyondTheRange) {
    auto scans = scans_;
    const std::size_t at = 11UZ * 80;  // in which sensor 3 has a new reading
    scans[at].readings[3][0] = -kAmbiguousCount;
    const Time now = scans[at].arrival;
    const auto axes = axes_traces(scans, now, inspector_, 3, {});
    EXPECT_THAT(axes[0], SizeIs(399));
    EXPECT_NEAR(axes[0].back().x(), -0.025, 1e-9);

    const auto changes = change_traces(scans, now, inspector_);
    EXPECT_THAT(changes[3], SizeIs(199));
    EXPECT_THAT(changes[4], SizeIs(200));

    scans.resize(at + 1);
    EXPECT_EQ(overview(scans, inspector_).back(), 1);
}

TEST_F(Traces, TheOverviewShowsWhereSomethingHappened) {
    const auto heights = overview(scans_, inspector_);
    ASSERT_THAT(heights, SizeIs(600));
    // Second 10 begins at part 300, second 12 at part 360.
    for (std::size_t i = 0; i < heights.size(); ++i) {
        if (i < 299 || i > 360) {
            EXPECT_EQ(heights[i], 0) << "part " << i;
        } else if (i > 300 && i < 359) {
            EXPECT_NEAR(heights[i], std::log(30.0 / 2) / std::log(300.0 / 2), 1e-9);
        }
    }
    EXPECT_THAT(overview({}, inspector_), IsEmpty());
}

TEST_F(Traces, TheOverviewShowsASingleReading) {
    auto scans = scans_;
    scans[403].readings[3][0] = 8000;  // the first of three scans in part 151
    EXPECT_NEAR(overview(scans, inspector_)[151], std::log(100.0 / 2) / std::log(300.0 / 2), 1e-9);
}

}  // namespace
