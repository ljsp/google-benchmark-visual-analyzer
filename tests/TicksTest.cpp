#include "chart/Ticks.hpp"

#include <gtest/gtest.h>

#include <algorithm>

namespace gbva::tests
{
namespace
{
std::vector<double> TickValues(const std::vector<chart::Tick>& ticks)
{
    std::vector<double> values;
    std::ranges::transform(ticks, std::back_inserter(values), &chart::Tick::value);
    return values;
}

std::vector<std::string> TickLabels(const std::vector<chart::Tick>& ticks)
{
    std::vector<std::string> labels;
    std::ranges::transform(ticks, std::back_inserter(labels), &chart::Tick::label);
    return labels;
}

TEST(TicksTest, UsesOneTwoFiveSteps)
{
    constexpr double range_maximum = 87.0;
    const auto ticks = chart::ComputeLinearTicks({0.0, range_maximum}, 6);
    const std::vector<double> expected_values = {0, 20, 40, 60, 80};

    EXPECT_EQ(TickValues(ticks), expected_values);
    EXPECT_EQ(ticks.back().label, "80");
}

TEST(TicksTest, FormatsDecimalStepsWithoutNoise)
{
    constexpr double range_maximum = 0.7;
    const auto ticks = chart::ComputeLinearTicks({0.0, range_maximum}, 8);
    const std::vector<std::string> expected_labels = {"0", "0.1", "0.2", "0.3", "0.4", "0.5", "0.6", "0.7"};

    EXPECT_EQ(TickLabels(ticks), expected_labels);
}

TEST(TicksTest, PlacesLogTicksAtPowers)
{
    constexpr double smallest_size = 64.0;
    constexpr double largest_size = 65536.0;
    const auto log2_ticks = chart::ComputeLogTicks({smallest_size, largest_size}, chart::AxisScale::Log2, 12);
    const auto log10_ticks = chart::ComputeLogTicks({1.0, 1e8}, chart::AxisScale::Log10, 10);
    constexpr std::size_t power_of_two_count = 11;

    EXPECT_EQ(log2_ticks.size(), power_of_two_count);
    EXPECT_EQ(log2_ticks.front().label, "64");
    EXPECT_EQ(log2_ticks.back().label, "65536");
    EXPECT_EQ(log10_ticks.back().label, "1e8");
}

TEST(TicksTest, ThinsLogTicksToTheMaximum)
{
    constexpr double largest_size = 1048576.0;
    const auto ticks = chart::ComputeLogTicks({1.0, largest_size}, chart::AxisScale::Log2, 6);

    EXPECT_LE(ticks.size(), 6U);
    EXPECT_EQ(ticks.front().value, 1.0);
}

TEST(TicksTest, FallsBackToLinearTicksInsideOnePower)
{
    constexpr double range_minimum = 3.0;
    constexpr double range_maximum = 7.0;
    const auto ticks = chart::ComputeLogTicks({range_minimum, range_maximum}, chart::AxisScale::Log10, 6);

    EXPECT_GE(ticks.size(), 2U);
    EXPECT_GE(ticks.front().value, range_minimum);
}

TEST(TicksTest, WidensRangesToNiceBounds)
{
    constexpr double data_maximum = 87.0;
    const chart::ValueRange linear_range = chart::NiceRange({0.0, data_maximum}, chart::AxisScale::Linear, 6);
    const chart::ValueRange log_range = chart::NiceRange({3.0, data_maximum}, chart::AxisScale::Log10, 6);
    constexpr double expected_linear_maximum = 100.0;

    EXPECT_DOUBLE_EQ(linear_range.minimum, 0.0);
    EXPECT_DOUBLE_EQ(linear_range.maximum, expected_linear_maximum);
    EXPECT_DOUBLE_EQ(log_range.minimum, 1.0);
    EXPECT_DOUBLE_EQ(log_range.maximum, expected_linear_maximum);
}
}
}
