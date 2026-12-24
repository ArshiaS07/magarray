// Captures from real boards, from the file to the scans.

#include <magarray/monitor.hpp>
#include <magarray/raw_file.hpp>
#include <magarray/scans.hpp>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <chrono>
#include <ranges>
#include <span>
#include <string>
#include <vector>

using namespace magarray;
using testing::Each;
using testing::ElementsAre;
using testing::Ge;
using testing::IsEmpty;
using testing::Le;
using testing::SizeIs;

namespace {

struct Capture {
    std::vector<Scan> scans;
    LineReport report;
};

Capture decode(const std::string& name) {
    auto file = RawFileReader::open(std::string(MAGARRAY_TESTDATA) + "/" + name);
    EXPECT_TRUE(file) << file.error();
    ScanDecoder decoder;
    Capture capture;
    while (const auto chunk = file->next()) {
        for (const Scan& scan : decoder.decode(chunk->arrival, chunk->bytes)) {
            capture.scans.push_back(scan);
        }
    }
    EXPECT_EQ(file->unread_bytes(), 0U);
    capture.report = decoder.report();
    return capture;
}

TEST(Captures, ABoardForTwoSeconds) {
    const auto [scans, report] = decode("board1-channel2.bsr");
    ASSERT_THAT(scans, SizeIs(191));
    EXPECT_EQ(scans.front().time.time_since_epoch().count(), 428844);
    EXPECT_EQ(scans.back().time.time_since_epoch().count(), 431124);
    EXPECT_THAT(scans.front().readings[0], ElementsAre(2211, -4616, 1304));
    EXPECT_THAT(scans.front().readings[24], ElementsAre(-328, -5352, -541));

    std::size_t updated = 0;
    for (const Scan& scan : scans) {
        EXPECT_EQ(scan.board, 1);
        EXPECT_EQ(scan.channel, 2);
        updated += scan.updated.count();
    }
    // The chips run at 40 Hz, within a few percent.
    const double seconds =
        std::chrono::duration<double>(scans.back().time - scans.front().time).count();
    EXPECT_NEAR(static_cast<double>(updated) / kSensors / seconds, 40, 1);

    // The capture begins inside a scan.
    EXPECT_EQ(report.bytes, 47227U);
    EXPECT_EQ(report.frames.skipped_bytes, 233U);
    EXPECT_EQ(report.frames.checksum, 0U);
    EXPECT_EQ(report.lost_scans, 0U);
}

TEST(Captures, BeyondTheRangeANumberChangesItsSign) {
    // A magnet is lowered onto sensor 12. When its field on z passes the end of the 16 bits, it goes
    // on from -32742 to what would be -32777.
    const auto [scans, report] = decode("overflow.bsr");
    ASSERT_THAT(scans, SizeIs(47));
    const auto z =
        scans |
        std::views::transform([](const Scan& scan) -> int { return scan.readings[12][2]; }) |
        std::ranges::to<std::vector>();
    EXPECT_THAT(std::span(z).first(16), Each(Le(-kAmbiguousCount)));
    EXPECT_THAT(std::span(z).subspan(16), Each(Ge(kAmbiguousCount)));
    EXPECT_EQ(z[15], -32742);
    EXPECT_EQ(z[16], -32777 + 65536);

    const auto [sensors, usual_noise] = check_board(scans);
    for (std::size_t sensor = 0; sensor < kSensors; ++sensor) {
        EXPECT_EQ(sensors[sensor].state, sensor == 12 ? SensorState::saturated : SensorState::ok);
    }
}

TEST(Captures, ALostLinkGivesBytesButNoScans) {
    const auto [scans, report] = decode("lost-link.bsr");
    EXPECT_THAT(scans, IsEmpty());
    EXPECT_EQ(report.bytes, 1071U);
    // The last 5 bytes could still be the start of an envelope.
    EXPECT_EQ(report.frames.skipped_bytes, 1071U - 5U);
}

}  // namespace
