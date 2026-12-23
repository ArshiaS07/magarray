#include <magarray/frames.hpp>

#include <tests/encode.hpp>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

using namespace magarray;
using namespace magarray::test;
using testing::ElementsAreArray;
using testing::IsEmpty;
using testing::SizeIs;

namespace {

const Bytes kPayload = bytes({1, 2, 3});
const Bytes kGood = envelope(1, frame(0, kPayload));  // 19 bytes

TEST(FrameParser, ReadsTheBytesOfTheProtocol) {
    const Bytes stream = bytes({0xAD, 0x69, 0xAA, 0x02, 0x09, 0x00,        // envelope, channel 2
                                0xFA, 0x70, 0x54, 0x03, 0x01, 0x00, 0x05,  // type 54, board 3
                                0x5D, 0x00,                                // sum of the frame
                                0xD9, 0x02});                              // sum of the envelope
    FrameParser parser;
    const auto frames = parser.parse(stream);
    ASSERT_THAT(frames, SizeIs(1));
    EXPECT_EQ(frames[0].type, 0x54);
    EXPECT_EQ(frames[0].board, 3);
    EXPECT_EQ(frames[0].channel, 2);
    EXPECT_THAT(frames[0].payload, ElementsAreArray(bytes({5})));
}

TEST(FrameParser, TakesOneByteAtATime) {
    const Bytes stream = bytes({0x00, 0xAD, 0xFF}) + kGood + kGood;
    FrameParser parser;
    int frames = 0;
    for (const std::byte b : stream) {
        for (const Frame& frame : parser.parse({&b, 1})) {
            EXPECT_THAT(frame.payload, ElementsAreArray(kPayload));
            ++frames;
        }
    }
    EXPECT_EQ(frames, 2);
    EXPECT_EQ(parser.errors().skipped_bytes, 3U);
}

TEST(FrameParser, GivesAllFramesOfOnePiece) {
    FrameParser parser;
    EXPECT_THAT(parser.parse(kGood + frame(0, {}) + kGood + kGood), SizeIs(3));
    EXPECT_EQ(parser.errors().skipped_bytes, 8U);  // the frame without an envelope
}

TEST(FrameParser, AnEmptyPayloadIsAFrame) {
    FrameParser parser;
    const auto frames = parser.parse(envelope(1, frame(0, {})));
    ASSERT_THAT(frames, SizeIs(1));
    EXPECT_THAT(frames[0].payload, IsEmpty());
}

TEST(FrameParser, EveryChangedByteIsNoticed) {
    for (std::size_t i = 0; i < kGood.size(); ++i) {
        // The second frame has to be found whatever happened to the first. The zeros are there
        // because a changed length can make the parser wait for more bytes.
        FrameParser parser;
        const auto frames = parser.parse(damaged(kGood, i) + kGood + Bytes(300));
        EXPECT_THAT(frames, SizeIs(1)) << "byte " << i;
        EXPECT_EQ(parser.errors().skipped_bytes, kGood.size() + 300 - 5) << "byte " << i;
    }
}

TEST(FrameParser, AnotherTypeIsNoEnvelope) {
    const Bytes other = message(bytes({0xAD, 0x69}), 0xAB, 1, frame(0, kPayload));
    FrameParser parser;
    EXPECT_THAT(parser.parse(other + kGood), SizeIs(1));
    EXPECT_EQ(parser.errors().skipped_bytes, other.size());
    EXPECT_EQ(parser.errors().checksum, 0U);
}

TEST(FrameParser, FindsAFrameInsideARejectedOne) {
    // A sync pattern by chance, whose length reaches into the next envelope.
    const Bytes chance = bytes({0xAD, 0x69, 0xAA, 0x00, 0x05, 0x00, 0x00});
    FrameParser parser;
    EXPECT_THAT(parser.parse(chance + kGood), SizeIs(1));
    EXPECT_EQ(parser.errors().checksum, 1U);
    EXPECT_EQ(parser.errors().skipped_bytes, chance.size());
}

TEST(FrameParser, AnImpossibleLengthHoldsNothingBack) {
    const Bytes chance = bytes({0xAD, 0x69, 0xAA, 0x00, 0xFF, 0xFF});
    FrameParser parser;
    EXPECT_THAT(parser.parse(chance + kGood), SizeIs(1));
    EXPECT_EQ(parser.errors().checksum, 0U);
}

TEST(FrameParser, ReadsTheLongestFrameAndNoLongerOne) {
    FrameParser parser;
    EXPECT_THAT(parser.parse(envelope(1, frame(0, Bytes(229)))), SizeIs(1));
    EXPECT_THAT(parser.parse(envelope(1, frame(0, Bytes(230)))), IsEmpty());
}

TEST(FrameParser, CountsEnvelopesAroundSomethingElse) {
    const Bytes inside = frame(0, kPayload);
    const Bytes cut(inside.begin(), inside.end() - 1);
    const Bytes longer = inside + bytes({0});
    FrameParser parser;
    for (std::size_t i = 0; i < inside.size(); ++i) {
        EXPECT_THAT(parser.parse(envelope(1, damaged(inside, i))), IsEmpty()) << "byte " << i;
    }
    EXPECT_THAT(parser.parse(envelope(1, cut) + envelope(1, longer) + envelope(1, {})), IsEmpty());
    EXPECT_THAT(parser.parse(envelope(1, bytes({0xFA, 0x70, 0x54, 0, 0, 0}))), IsEmpty());
    EXPECT_EQ(parser.errors().malformed, inside.size() + 4);
    EXPECT_EQ(parser.errors().checksum, 0U);
    EXPECT_EQ(parser.errors().skipped_bytes, 0U);
}

}  // namespace
