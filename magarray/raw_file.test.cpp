#include <magarray/raw_file.hpp>

#include <tests/bytes.hpp>
#include <tests/files.hpp>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <chrono>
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

TEST(RawFileWriter, WritesWhatTheReaderReads) {
    const TemporaryFile file;
    const Time before = std::chrono::steady_clock::now();
    const WallTime before_at = std::chrono::system_clock::now();
    auto writer = RawFileWriter::create(file.path(), R"({"device":"magarray"})");
    ASSERT_TRUE(writer) << writer.error();
    auto reader = RawFileReader::open(file.path());
    ASSERT_TRUE(reader) << reader.error();
    EXPECT_EQ(reader->note(), R"({"device":"magarray"})");
    EXPECT_GE(reader->started(), before);
    EXPECT_LE(reader->started(), std::chrono::steady_clock::now());
    EXPECT_GE(reader->started_at(), before_at);
    EXPECT_LE(reader->started_at(), std::chrono::system_clock::now());

    // Every read is in the file at once, also if it is larger than the stream's buffer.
    for (const std::size_t size : {std::size_t{0}, std::size_t{245}, kLargestChunk}) {
        const Chunk chunk{.arrival = std::chrono::steady_clock::now(),
                          .bytes = Bytes(size, std::byte{0xAD})};
        ASSERT_TRUE(writer->write(chunk));
        const Chunk read = reader->next().value();
        EXPECT_EQ(read.arrival, chunk.arrival);
        EXPECT_EQ(read.bytes, chunk.bytes);
        EXPECT_EQ(reader->unread_bytes(), 0U);
    }
}

TEST(RawFileWriter, NeverReplacesAFile) {
    const TemporaryFile file(kHeader);
    EXPECT_THAT(RawFileWriter::create(file.path(), "{}").error(), HasSubstr("File exists"));
    EXPECT_EQ(std::filesystem::file_size(file.path()), kHeader.size());
}

TEST(RawFileWriter, SaysThatTheFileCannotGrow) {
    const TemporaryFile file;
    auto writer = RawFileWriter::create(file.path(), "{}");
    ASSERT_TRUE(writer) << writer.error();
    const FileSizeLimit limit(1500);
    const Chunk chunk{.arrival = Time{}, .bytes = Bytes(1000)};
    EXPECT_TRUE(writer->write(chunk));
    EXPECT_THAT(writer->write(chunk).error(), HasSubstr("File too large"));

    auto reader = RawFileReader::open(file.path());
    ASSERT_TRUE(reader) << reader.error();
    EXPECT_EQ(reader->next().value().bytes, chunk.bytes);
    EXPECT_FALSE(reader->next());
}

}  // namespace
