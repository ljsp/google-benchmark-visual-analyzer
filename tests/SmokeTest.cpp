#include <gtest/gtest.h>

#include <format>
#include <string>

namespace gbva::tests
{
constexpr long cpp20_language_version = 202002L;
constexpr double sample_duration_microseconds = 1.5;
}

// Fails to compile when C++20 or /Zc:__cplusplus is missing from the project flags.
static_assert(__cplusplus >= gbva::tests::cpp20_language_version);

TEST(SmokeTest, FormatsUnitLabelWithStdFormat)
{
    const std::string formatted_label = std::format("{:.1f} µs", gbva::tests::sample_duration_microseconds);

    EXPECT_EQ(formatted_label, "1.5 µs");
}
