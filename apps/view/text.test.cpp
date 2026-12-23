#include "text.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <QTextDocumentFragment>

#include <string>

using namespace magarray;
using testing::HasSubstr;
using testing::Not;

namespace {

std::string plain(const QString& html) {
    return QTextDocumentFragment::fromHtml(html).toPlainText().simplified().toStdString();
}

TEST(Text, WritesNumbersWithThreeDigits) {
    EXPECT_EQ(digits(0.123), "0.12");
    EXPECT_EQ(digits(-9.994), "-9.99");
    EXPECT_EQ(digits(9.996), "10.0");
    EXPECT_EQ(digits(-99.94), "-99.9");
    EXPECT_EQ(digits(99.96), "100");
    EXPECT_EQ(quantity(12.34, "µT"), "12.3 µT");
}

TEST(Text, HasNoNumberBeyondTheRange) {
    EXPECT_EQ(digits(kBeyond), "beyond");
    EXPECT_EQ(quantity(kBeyond, "µT"), "beyond the range");
}

TEST(Text, WritesTimes) {
    EXPECT_EQ(clock_text(187.59), "3:07.5");
    EXPECT_EQ(clock_text(0), "0:00.0");
}

TEST(Text, SaysWhatWasFound) {
    EXPECT_EQ(state_sentence({}), "nothing conspicuous");
    EXPECT_EQ(state_sentence({.state = SensorState::saturated}),
              "saturated: beyond the range in the last 5 s");
    EXPECT_EQ(state_sentence({.state = SensorState::noisy, .axis = 1, .ratio = 2.5}),
              "noisy y: 2.50 times the usual noise");
}

TEST(Text, DescribesASensor) {
    BoardValues board{};
    board.sensors[7] = {
        .field = Vector{10, 20, 20},
        .change = Vector{0, 3, -4},
        .signal = 25,
        .peak = 60,
        .noise = {0.35, 0.36, 0.3},
        .check = {.rate = 40},
    };
    const std::string text = plain(sensor_text(board, 7, light_theme()));
    EXPECT_THAT(text, HasSubstr("Sensor 7 ● nothing conspicuous"));
    EXPECT_THAT(text, HasSubstr("field 10.0 20.0 20.0 30.0"));
    EXPECT_THAT(text, HasSubstr("change 0.00 3.00 -4.00 5.00"));
    EXPECT_THAT(text, HasSubstr("noise 0.35 0.36 0.30 0.58"));
    EXPECT_THAT(text, HasSubstr("40.0 new readings per second, signal 25.0 × noise, peak 60.0 µT"));
}

TEST(Text, HasNoAxesBeyondTheRange) {
    const std::string text = plain(sensor_text(BoardValues{}, 7, light_theme()));
    EXPECT_THAT(text, HasSubstr("field – – – beyond"));
    EXPECT_THAT(text, HasSubstr("change – – – beyond"));
}

TEST(Text, ListsWhatIsConspicuous) {
    BoardValues board{};
    EXPECT_EQ(plain(findings_text(board, light_theme())), "No sensor is conspicuous");

    for (std::size_t sensor = 0; sensor < 6; ++sensor) {
        board.sensors[sensor].check.state = SensorState::silent;
    }
    const QString six = findings_text(board, light_theme());
    EXPECT_THAT(plain(six), HasSubstr("Sensor 5 silent: no new reading"));
    EXPECT_THAT(six.toStdString(), HasSubstr("href='5'"));

    board.sensors[6].check.state = SensorState::silent;
    const std::string seven = plain(findings_text(board, light_theme()));
    EXPECT_THAT(seven, HasSubstr("Sensor 4 silent"));
    EXPECT_THAT(seven, Not(HasSubstr("Sensor 5")));
    EXPECT_THAT(seven, HasSubstr("and 2 more"));
}

TEST(Text, NamesTheSensorWithoutValues) {
    EXPECT_EQ(plain(sensor_text(std::nullopt, 7, light_theme())), "Sensor 7");
    EXPECT_EQ(plain(findings_text(std::nullopt, light_theme())), "");
}

}  // namespace
