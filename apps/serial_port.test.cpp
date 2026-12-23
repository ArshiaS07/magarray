// The port, with a pseudo-terminal in place of the adapter.
#include "serial_port.hpp"

#include <tests/boards.hpp>
#include <tests/bytes.hpp>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <thread>

using namespace magarray;
using namespace magarray::test;
using namespace std::chrono_literals;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::Not;
using testing::SizeIs;

namespace {

constexpr std::uint32_t kBaud = 921600;
constexpr auto kLong = 10s;  // much longer than anything here takes

Time now() {
    return std::chrono::steady_clock::now();
}

TEST(SerialPort, TakesTheTimeWhenBytesArriveAndNotWhenTheyAreRead) {
    const Boards boards;
    auto port = SerialPort::open(boards.port(), kBaud);
    ASSERT_TRUE(port) << port.error();
    const Time first = now();
    boards.send(message(1));
    std::this_thread::sleep_for(50ms);
    const Time second = now();
    boards.send(message(2));
    std::this_thread::sleep_for(50ms);
    const Time third = now();

    const auto chunks = port->read(0ms);
    ASSERT_TRUE(chunks);
    ASSERT_THAT(*chunks, SizeIs(2));
    EXPECT_EQ(chunks->front().bytes, message(1));
    EXPECT_GT(chunks->front().arrival, first);
    EXPECT_LT(chunks->front().arrival, second);
    EXPECT_EQ(chunks->back().bytes, message(2));
    EXPECT_GT(chunks->back().arrival, second);
    EXPECT_LT(chunks->back().arrival, third);
}

TEST(SerialPort, ReturnsEveryByteOnceWhileMoreArrive) {
    const Boards boards;
    auto port = SerialPort::open(boards.port(), kBaud);
    ASSERT_TRUE(port) << port.error();
    Bytes expected;
    for (int i = 0; i < 100; ++i) {
        expected = expected + message(i);
    }
    const std::jthread sender([&] {
        for (int i = 0; i < 100; ++i) {
            boards.send(message(i));
            std::this_thread::sleep_for(1ms);  // the line needs 2.7 ms for a message
        }
    });
    Bytes received;
    while (received.size() < expected.size()) {
        const auto chunks = port->read(kLong);
        ASSERT_TRUE(chunks);
        ASSERT_THAT(*chunks, Not(IsEmpty()));
        for (const Chunk& chunk : *chunks) {
            received = received + chunk.bytes;
        }
    }
    EXPECT_EQ(received, expected);
    EXPECT_FALSE(port->has_lost_bytes());
}

TEST(SerialPort, ReturnsNothingIfNothingCame) {
    const Boards boards;
    auto port = SerialPort::open(boards.port(), kBaud);
    ASSERT_TRUE(port) << port.error();
    const Time start = now();
    const auto chunks = port->read(20ms);
    EXPECT_GE(now() - start, 20ms);
    ASSERT_TRUE(chunks);
    EXPECT_THAT(*chunks, IsEmpty());
}

TEST(SerialPort, ReturnsWhatArrivedBeforeItWasLost) {
    Boards boards;
    auto port = SerialPort::open(boards.port(), kBaud);
    ASSERT_TRUE(port) << port.error();
    boards.send(message(1));
    std::this_thread::sleep_for(50ms);
    boards.unplug();
    std::this_thread::sleep_for(50ms);

    const auto chunks = port->read(0ms);
    ASSERT_TRUE(chunks) << chunks.error();
    ASSERT_THAT(*chunks, SizeIs(1));
    EXPECT_EQ(chunks->front().bytes, message(1));
    const auto end = port->read(0ms);
    ASSERT_FALSE(end);
    EXPECT_THAT(end.error(), HasSubstr("the port is lost: Input/output error"));
}

TEST(SerialPort, ReturnsAsSoonAsBytesArrive) {
    const Boards boards;
    auto port = SerialPort::open(boards.port(), kBaud);
    ASSERT_TRUE(port) << port.error();
    const Time start = now();
    const std::jthread sender([&] {
        std::this_thread::sleep_for(50ms);
        boards.send(message(1));
    });
    EXPECT_TRUE(port->read(kLong));
    EXPECT_LT(now() - start, kLong / 2);
}

TEST(SerialPort, ReturnsAsSoonAsItIsLost) {
    Boards boards;
    auto port = SerialPort::open(boards.port(), kBaud);
    ASSERT_TRUE(port) << port.error();
    const Time start = now();
    const std::jthread sender([&] {
        std::this_thread::sleep_for(50ms);
        boards.unplug();
    });
    EXPECT_FALSE(port->read(kLong));
    EXPECT_LT(now() - start, kLong / 2);
}

}  // namespace
