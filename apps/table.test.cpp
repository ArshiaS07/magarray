#include "table.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <chrono>
#include <sstream>
#include <string>
#include <vector>

using namespace magarray;
using namespace std::chrono_literals;
using testing::FieldsAre;
using testing::IsEmpty;
using testing::SizeIs;

namespace {

/// One scan after the other, in which only sensor 3 says something.
std::vector<Scan> scans_of(const std::vector<Counts>& readings, std::uint8_t board = 0) {
    std::vector<Scan> scans;
    for (const Counts& reading : readings) {
        const auto number = std::ssize(scans);
        Scan scan{.board = board,
                  .channel = 1,
                  .arrival = Time(5s + number * 1us),
                  .time = BoardTime(number * kScanPeriod),
                  .readings = {},
                  .updated = {}};
        scan.readings[3] = reading;
        scans.push_back(scan);
    }
    return scans;
}

std::string rows_of(const std::vector<Scan>& scans) {
    std::ostringstream out;
    write_rows(out, scans, 1e-4 / 8000);
    return out.str();
}

Tally tally_of(const std::vector<Scan>& scans) {
    std::ostringstream out;
    return write_rows(out, scans, 1e-4 / 8000);
}

}  // namespace

TEST(Table, HasARowForEachMeasurement) {
    EXPECT_EQ(rows_of(scans_of({{1, 2, 3}, {1, 2, 3}, {8000, -4000, 1}, {8000, -4000, 1}})),
              "25000000,5000002000,3,0.0001,-5e-05,1.25e-08,0\n");
}

TEST(Table, KeepsTheLastDigitOfTheLargestNumbers) {
    EXPECT_EQ(rows_of(scans_of({{0, 0, 0}, {27221, -27221, 27219}})),
              "12500000,5000001000,3,0.0003402625,-0.0003402625,0.0003402375,0\n");
}

TEST(Table, MarksTheAxesBeyondTheRange) {
    const auto scans = scans_of({{0, 0, 0}, {32767, 1, 1}, {1, 1, -32768}, {2, 2, 2}});
    EXPECT_EQ(rows_of(scans), "12500000,5000001000,3,0.0004095875,1.25e-08,1.25e-08,1\n"
                              "25000000,5000002000,3,1.25e-08,1.25e-08,-0.0004096,4\n"
                              "37500000,5000003000,3,2.5e-08,2.5e-08,2.5e-08,0\n");
    EXPECT_EQ(tally_of(scans).clipped, 2U);
}

TEST(Table, NumbersTheSensorsOfAllBoards) {
    EXPECT_EQ(rows_of(scans_of({{0, 0, 0}, {1, 1, 1}}, 2)),
              "12500000,5000001000,67,1.25e-08,1.25e-08,1.25e-08,0\n");
}

TEST(Table, LeavesOutWhatIsTornAndCountsIt) {
    const auto scans = scans_of({{1, 2, 3}, {1, 2, 6}, {4, 5, 6}, {4, 5, 6}});
    EXPECT_EQ(rows_of(scans), "25000000,5000002000,3,5e-08,6.25e-08,7.5e-08,0\n");
    EXPECT_THAT(tally_of(scans), FieldsAre(1, 0, 24 * 4 + 2, 1));
}

TEST(Table, IsEmptyWithoutASecondScan) {
    EXPECT_THAT(rows_of({}), IsEmpty());
    EXPECT_THAT(rows_of(scans_of({{1, 2, 3}})), IsEmpty()) << "nobody knows how old it is";
}

TEST(BeforeRestart, EndsWhereTheClockGoesBack) {
    auto scans = scans_of({{}, {}, {}, {}});
    EXPECT_THAT(before_restart(scans), SizeIs(4));
    scans[2].time = scans[1].time;
    EXPECT_THAT(before_restart(scans), SizeIs(4)) << "the same time twice is no restart";
    scans[2].time = scans[1].time - kScanPeriod;
    EXPECT_THAT(before_restart(scans), SizeIs(2));
}
