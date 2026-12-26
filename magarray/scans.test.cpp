#include <magarray/scans.hpp>

#include <tests/encode.hpp>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <vector>

using namespace magarray;
using namespace magarray::test;
using namespace std::chrono_literals;
using testing::IsEmpty;
using testing::SizeIs;

namespace {

/// Every number of a scan is different, and both signs occur.
Readings some_readings() {
    Readings readings;
    for (std::size_t sensor = 0; sensor < kSensors; ++sensor) {
        for (std::size_t axis = 0; axis < 3; ++axis) {
            const auto n = static_cast<int>(3 * sensor + axis);
            readings[sensor][axis] = static_cast<std::int16_t>((n % 2 == 0 ? 1 : -1) * (300 + n));
        }
    }
    return readings;
}

/// Decodes everything in one chunk.
std::vector<Scan> decode(ScanDecoder& decoder, const Bytes& stream) {
    return decoder.decode(Time(1s), stream);
}

TEST(AmbiguousCount, IsTheFirstThatTheOverflowReaches) {
    const auto converted = [](int chip) { return chip * 8000 / 6842; };
    const auto sent = [&](int chip) { return static_cast<std::int16_t>(converted(chip)); };
    for (int chip = -32768; chip < 32768; ++chip) {
        if (std::abs(sent(chip)) < kAmbiguousCount) {
            ASSERT_EQ(sent(chip), converted(chip)) << "count " << chip << " of the chip";
        }
    }
    EXPECT_EQ(sent(-32768), kAmbiguousCount) << "and this one comes out positive";
}

TEST(AmbiguousCount, SpoilsTheWholeReading) {
    constexpr std::int16_t kLimit = kAmbiguousCount;
    EXPECT_TRUE(is_ambiguous({0, kLimit, 0}));
    EXPECT_TRUE(is_ambiguous({0, 0, -kLimit}));
    EXPECT_FALSE(is_ambiguous({kLimit - 1, 1 - kLimit, 0}));
}

TEST(AmbiguousCount, IsFoundOnEachAxis) {
    constexpr std::int16_t kLimit = kAmbiguousCount;
    EXPECT_EQ(ambiguous_axes({kLimit, 0, 0}), 0b001);
    EXPECT_EQ(ambiguous_axes({0, -kLimit, 0}), 0b010);
    EXPECT_EQ(ambiguous_axes({0, 1 - kLimit, kLimit}), 0b100);
}

TEST(ReadingKind, IsRepeatedIfNothingChanged) {
    EXPECT_EQ(kind_of({1, 2, 3}, {1, 2, 3}, {1, 2, 3}), ReadingKind::repeated);
    EXPECT_EQ(kind_of({1, 2, 3}, {1, 2, 3}, {4, 5, 6}), ReadingKind::repeated);
}

TEST(ReadingKind, IsTornIfTheNextScanCompletesIt) {
    EXPECT_EQ(kind_of({1, 2, 3}, {1, 2, 6}, {4, 5, 6}), ReadingKind::torn) << "only z is new";
    EXPECT_EQ(kind_of({1, 2, 3}, {1, 5, 6}, {4, 5, 6}), ReadingKind::torn) << "y and z are new";
    EXPECT_EQ(kind_of({1, 2, 3}, {1, 2, 6}, {4, 2, 6}), ReadingKind::torn) << "y stays by chance";
}

TEST(ReadingKind, IsWholeIfItChangedAndStays) {
    EXPECT_EQ(kind_of({1, 2, 3}, {4, 5, 6}, {4, 5, 6}), ReadingKind::whole);
    EXPECT_EQ(kind_of({1, 2, 3}, {1, 5, 6}, {1, 5, 6}), ReadingKind::whole) << "x stays by chance";
    EXPECT_EQ(kind_of({1, 2, 3}, {1, 2, 6}, {1, 2, 6}), ReadingKind::whole) << "x and y do";
}

TEST(ReadingKind, IsWholeIfTheNextScanHasAnother) {
    EXPECT_EQ(kind_of({1, 2, 3}, {4, 5, 6}, {7, 8, 9}), ReadingKind::whole);
    EXPECT_EQ(kind_of({1, 2, 3}, {4, 5, 6}, {7, 8, 6}), ReadingKind::whole) << "z stays by chance";
    EXPECT_EQ(kind_of({1, 2, 3}, {1, 5, 6}, {7, 8, 9}), ReadingKind::whole) << "x stays by chance";
}

TEST(ReadingKind, IsWholeIfAnAxisIsNewTwice) {
    EXPECT_EQ(kind_of({1, 2, 3}, {4, 5, 6}, {7, 5, 6}), ReadingKind::whole) << "x";
    EXPECT_EQ(kind_of({1, 2, 3}, {1, 5, 6}, {7, 8, 6}), ReadingKind::whole) << "y";
    EXPECT_EQ(kind_of({1, 2, 3}, {1, 2, 6}, {4, 5, 9}), ReadingKind::whole) << "z";
}

TEST(ScanDecoder, ReadsEveryNumberOfAScan) {
    ScanDecoder decoder;
    const Readings readings = some_readings();
    const auto scans = decode(decoder, scan(960, readings, 3, 2));
    ASSERT_THAT(scans, SizeIs(1));
    EXPECT_EQ(scans[0].board, 3);
    EXPECT_EQ(scans[0].channel, 2);
    EXPECT_EQ(scans[0].time, BoardTime(1s)) << "960 ticks";
    EXPECT_EQ(scans[0].readings, readings);
}

TEST(ScanDecoder, TheRecordSaysWhichSensorItIs) {
    // The record of sensor 0 changes places with that of sensor 24.
    Bytes payload = scan_payload(0, some_readings());
    std::swap_ranges(payload.begin() + 4, payload.begin() + 13, payload.end() - 9);
    ScanDecoder decoder;
    const auto scans = decode(decoder, envelope(1, frame(0, payload)));
    ASSERT_THAT(scans, SizeIs(1));
    EXPECT_EQ(scans[0].readings, some_readings());
}

TEST(ScanDecoder, AScanArrivesWithItsLastByte) {
    const Bytes stream = scan(0, some_readings());
    const auto middle = stream.begin() + 100;
    ScanDecoder decoder;
    EXPECT_THAT(decoder.decode(Time(1s), {stream.begin(), middle}), IsEmpty());
    const auto scans = decoder.decode(Time(2s), {middle, stream.end()});
    ASSERT_THAT(scans, SizeIs(1));
    EXPECT_EQ(scans[0].arrival, Time(2s));
}

TEST(ScanDecoder, CountsWhatIsNoScan) {
    const Bytes payload = scan_payload(0, some_readings());
    Bytes twice = payload;
    twice[4 + 9] = std::byte{0};  // sensor 1 calls itself 0
    Bytes unknown = payload;
    unknown[4] = std::byte{25};
    const Bytes cut(payload.begin(), payload.end() - 9);

    ScanDecoder decoder;
    for (const Bytes& wrong : {twice, unknown, cut, Bytes{}}) {
        EXPECT_THAT(decode(decoder, envelope(1, frame(0, wrong))), IsEmpty());
    }
    EXPECT_THAT(decode(decoder, envelope(1, frame(0, payload, 0x55))), IsEmpty());
    const LineReport report = decoder.report();
    EXPECT_EQ(report.malformed_scans, 4U);
    EXPECT_EQ(report.other_messages, 1U);
    EXPECT_EQ(report.scans, 0U);
}

TEST(ScanDecoder, MarksTheReadingsThatChanged) {
    Readings readings = some_readings();
    ScanDecoder decoder;
    EXPECT_THAT(decode(decoder, scan(0, readings))[0].updated.count(), 0U) << "nobody can know";
    EXPECT_EQ(decode(decoder, scan(12, readings))[0].updated.count(), 0U);

    ++readings[0][0];
    ++readings[7][1];
    ++readings[24][2];
    const auto scans = decode(decoder, scan(24, readings) + scan(36, readings));
    ASSERT_THAT(scans, SizeIs(2));
    EXPECT_EQ(scans[0].updated, std::bitset<kSensors>(1U | 1U << 7 | 1U << 24));
    EXPECT_EQ(scans[1].updated.count(), 0U);
}

TEST(ScanDecoder, TimeGoesOnPastTheEndOfItsNumber) {
    ScanDecoder decoder;
    const auto scans = decode(decoder, scan(0xFFFFFFFCU, {}) + scan(8, {}) + scan(20, {}));
    ASSERT_THAT(scans, SizeIs(3));
    EXPECT_EQ(scans[1].time - scans[0].time, kScanPeriod);
    EXPECT_EQ(scans[2].time - scans[1].time, kScanPeriod);
    EXPECT_EQ(scans[1].time.time_since_epoch().count(), 0x100000008);
    EXPECT_EQ(decoder.report().lost_scans, 0U);
    EXPECT_EQ(decoder.report().restarts, 0U);
}

TEST(ScanDecoder, CountsLostScans) {
    ScanDecoder decoder;
    decode(decoder, scan(0, {}) + scan(12, {}) + scan(24 + 12, {}) + scan(48 + 5 * 12, {}));
    EXPECT_EQ(decoder.report().lost_scans, 1U + 5U);
    EXPECT_EQ(decoder.report().scans, 4U);
}

TEST(ScanDecoder, TheSameTimeTwiceIsNoRestart) {
    ScanDecoder decoder;
    decode(decoder, scan(12, {}) + scan(12, {}));
    EXPECT_EQ(decoder.report().restarts, 0U);
    EXPECT_EQ(decoder.report().lost_scans, 0U);
}

TEST(ScanDecoder, ARestartedBoardBeginsAgain) {
    ScanDecoder decoder;
    const auto scans = decode(decoder, scan(96000, {}) + scan(24, {}) + scan(36, {}));
    ASSERT_THAT(scans, SizeIs(3));
    EXPECT_EQ(scans[1].time, BoardTime(2 * kScanPeriod));
    EXPECT_EQ(scans[2].time, BoardTime(3 * kScanPeriod));
    EXPECT_EQ(decoder.report().restarts, 1U);
    EXPECT_EQ(decoder.report().lost_scans, 0U);
}

TEST(ScanDecoder, KeepsBoardsApart) {
    Readings changed = some_readings();
    ++changed[5][0];
    ScanDecoder decoder;
    const auto scans =
        decode(decoder, scan(9600, some_readings(), 0, 1) +  //
                            scan(12, changed, 1, 2) +        //
                            scan(9612, some_readings(), 0, 1) + scan(24, changed, 1, 2));
    ASSERT_THAT(scans, SizeIs(4));
    EXPECT_EQ(scans[2].updated.count(), 0U);
    EXPECT_EQ(scans[3].updated.count(), 0U);
    EXPECT_EQ(decoder.report().restarts, 0U);
    EXPECT_EQ(decoder.report().lost_scans, 0U);
}

TEST(ScanDecoder, ReportsWhatTheParserFound) {
    ScanDecoder decoder;
    decode(decoder, bytes({1, 2}) + damaged(scan(0, {}), 50) + scan(12, {}));
    const LineReport report = decoder.report();
    EXPECT_EQ(report.bytes, 2U + 245U + 245U);
    EXPECT_EQ(report.frames.checksum, 1U);
    EXPECT_EQ(report.frames.skipped_bytes, 2U + 245U);
}

}  // namespace
