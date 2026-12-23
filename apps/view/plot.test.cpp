#include "plot.hpp"

#include <gtest/gtest.h>

#include <vector>

namespace {

TEST(FittingAxis, EndsAtRoundNumbers) {
    const std::vector<Line> lines{{.points = {{-2, -31}, {-1, 12}}}, {.points = {{-2, 96}}}};
    const ValueAxis axis = fitting_axis(lines, 4);
    EXPECT_DOUBLE_EQ(axis.low, -50);
    EXPECT_DOUBLE_EQ(axis.high, 100);
    EXPECT_DOUBLE_EQ(axis.step, 50);
}

TEST(FittingAxis, IsNotNarrowerThanWanted) {
    const std::vector<Line> lines{{.points = {{-2, 0.9}, {-1, 1.1}}}};
    const ValueAxis axis = fitting_axis(lines, 4);
    EXPECT_DOUBLE_EQ(axis.low, -1);
    EXPECT_DOUBLE_EQ(axis.high, 3);
    EXPECT_DOUBLE_EQ(axis.step, 1);
}

TEST(FittingAxis, LiesAroundZeroWithoutPoints) {
    const ValueAxis axis = fitting_axis(std::vector<Line>(3), 4);
    EXPECT_DOUBLE_EQ(axis.low, -2);
    EXPECT_DOUBLE_EQ(axis.high, 2);
}

}  // namespace
