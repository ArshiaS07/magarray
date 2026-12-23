#include <magarray/raw_file.hpp>

#include <tests/bytes.hpp>
#include <tests/files.hpp>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <filesystem>

using namespace magarray;
using namespace magarray::test;
using testing::ElementsAreArray;
using testing::HasSubstr;
using testing::IsEmpty;

namespace {

const Bytes kHeader = text("BSTREAM1") +                                 //
                      number(std::int64_t{123'456'789'000}) +            // steady clock, ns
                      number(std::int64_t{1'765'100'000'000'000'007}) +  // UTC, ns since 1970
                      number(std::uint32_t{5}) + text("hello");

Bytes chunk(std::int64_t arrival, const Bytes& content) {
    return number(arrival) + number(static_cast<std::uint32_t>(content.size())) + content;
}

TEST(RawFileReader, ReadsTheHeaderAndEveryRead) {
    const TemporaryFile file(kHeader + chunk(123'456'789'001, bytes({1, 2, 3})) +
                             chunk(123'456'790'000, bytes({0xFF})));
    auto reader = RawFileReader::open(file.path());
    ASSERT_TRUE(reader) << reader.error();
    EXPECT_EQ(reader->started().time_since_epoch().count(), 123'456'789'000);
    EXPECT_EQ(reader->started_at().time_since_epoch().count(), 1'765'100'000'000'000'007);
    EXPECT_EQ(reader->note(), "hello");

    const Chunk first = reader->next().value();
    EXPECT_EQ(first.arrival.time_since_epoch().count(), 123'456'789'001);
    EXPECT_THAT(first.bytes, ElementsAreArray(bytes({1, 2, 3})));
    const Chunk second = reader->next().value();
    EXPECT_THAT(second.bytes, ElementsAreArray(bytes({0xFF})));
    EXPECT_FALSE(reader->next());
    EXPECT_EQ(reader->unread_bytes(), 0U);
}

TEST(RawFileReader, FollowsAGrowingFile) {
    const Bytes whole = chunk(5, bytes({1, 2, 3}));
    const TemporaryFile file(kHeader);
    auto reader = RawFileReader::open(file.path());
    ASSERT_TRUE(reader);
    for (std::size_t i = 0; i < whole.size(); ++i) {
        EXPECT_FALSE(reader->next()) << i << " bytes are there";
        EXPECT_EQ(reader->unread_bytes(), i);
        file.append({whole[i]});
    }
    EXPECT_THAT(reader->next().value().bytes, ElementsAreArray(bytes({1, 2, 3})));
}

TEST(RawFileReader, StopsAtDamage) {
    const Bytes damaged = number(std::int64_t{6}) + number(std::uint32_t{0x7FFFFFFF}) + Bytes(100);
    const TemporaryFile file(kHeader + chunk(5, bytes({1})) + damaged);
    auto reader = RawFileReader::open(file.path());
    ASSERT_TRUE(reader);
    EXPECT_TRUE(reader->next());
    EXPECT_FALSE(reader->next());
    EXPECT_FALSE(reader->next());
    EXPECT_EQ(reader->unread_bytes(), damaged.size());
}

TEST(RawFileReader, SaysWhatIsWrong) {
    EXPECT_THAT(RawFileReader::open("/no/such/file").error(), HasSubstr("cannot be opened"));

    const TemporaryFile other(text("BSTREAM2") + Bytes(100));
    EXPECT_THAT(RawFileReader::open(other.path()).error(), HasSubstr("is no recording"));
}

TEST(RawFileReader, NoticesACutHeader) {
    for (std::size_t size = 0; size < kHeader.size(); ++size) {
        const TemporaryFile file(Bytes(kHeader.begin(), kHeader.begin() + static_cast<long>(size)));
        const auto reader = RawFileReader::open(file.path());
        ASSERT_FALSE(reader) << size << " bytes";
        EXPECT_THAT(reader.error(),
                    HasSubstr(size < 8 ? "is no recording" : "ends inside its header"));
    }
}

}  // namespace
