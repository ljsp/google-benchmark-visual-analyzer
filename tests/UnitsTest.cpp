#include "core/Units.hpp"

#include <gtest/gtest.h>

#include <limits>

namespace gbva::tests
{
namespace
{
constexpr double nanoseconds_per_microsecond = 1e3;
constexpr double nanoseconds_per_millisecond = 1e6;
constexpr double nanoseconds_per_second = 1e9;
constexpr double bytes_per_kibibyte = 1024.0;
constexpr double bytes_per_gibibyte = bytes_per_kibibyte * bytes_per_kibibyte * bytes_per_kibibyte;
constexpr double far_beyond_largest_prefix = 1e30;

TEST(UnitsTest, ParsesGoogleBenchmarkTimeUnits)
{
    EXPECT_EQ(ParseTimeUnit("ns"), TimeUnit::Nanosecond);
    EXPECT_EQ(ParseTimeUnit("us"), TimeUnit::Microsecond);
    EXPECT_EQ(ParseTimeUnit("ms"), TimeUnit::Millisecond);
    EXPECT_EQ(ParseTimeUnit("s"), TimeUnit::Second);
    EXPECT_FALSE(ParseTimeUnit("weeks").has_value());
}

TEST(UnitsTest, ConvertsEveryUnitToNanoseconds)
{
    EXPECT_DOUBLE_EQ(ToNanoseconds(1.0, TimeUnit::Nanosecond), 1.0);
    EXPECT_DOUBLE_EQ(ToNanoseconds(1.0, TimeUnit::Microsecond), nanoseconds_per_microsecond);
    EXPECT_DOUBLE_EQ(ToNanoseconds(1.0, TimeUnit::Millisecond), nanoseconds_per_millisecond);
    EXPECT_DOUBLE_EQ(ToNanoseconds(1.0, TimeUnit::Second), nanoseconds_per_second);
    EXPECT_DOUBLE_EQ(FromNanoseconds(nanoseconds_per_millisecond, TimeUnit::Millisecond), 1.0);
}

TEST(UnitsTest, ChoosesTimeUnitAtTheBoundaries)
{
    EXPECT_EQ(ChooseTimeUnit(0.0), TimeUnit::Nanosecond);
    EXPECT_EQ(ChooseTimeUnit(nanoseconds_per_microsecond - 1.0), TimeUnit::Nanosecond);
    EXPECT_EQ(ChooseTimeUnit(nanoseconds_per_microsecond), TimeUnit::Microsecond);
    EXPECT_EQ(ChooseTimeUnit(nanoseconds_per_millisecond - 1.0), TimeUnit::Microsecond);
    EXPECT_EQ(ChooseTimeUnit(nanoseconds_per_millisecond), TimeUnit::Millisecond);
    EXPECT_EQ(ChooseTimeUnit(nanoseconds_per_second), TimeUnit::Second);
    EXPECT_EQ(ChooseTimeUnit(-nanoseconds_per_microsecond), TimeUnit::Microsecond);
}

TEST(UnitsTest, UsesTheMicroSignForMicroseconds)
{
    EXPECT_EQ(TimeUnitSymbol(TimeUnit::Microsecond), "µs");
    EXPECT_EQ(TimeUnitSymbol(TimeUnit::Nanosecond), "ns");
}

TEST(UnitsTest, ScalesByteRatesWithBinaryPrefixes)
{
    EXPECT_EQ(ChooseByteRateUnit(bytes_per_kibibyte - 1.0).symbol, "B/s");
    EXPECT_EQ(ChooseByteRateUnit(bytes_per_kibibyte).symbol, "KiB/s");
    EXPECT_DOUBLE_EQ(ChooseByteRateUnit(bytes_per_kibibyte).divisor, bytes_per_kibibyte);
    EXPECT_EQ(ChooseByteRateUnit(2.0 * bytes_per_gibibyte).symbol, "GiB/s");
    EXPECT_EQ(ChooseByteRateUnit(far_beyond_largest_prefix).symbol, "TiB/s");
}

TEST(UnitsTest, FormatsNumbersForDisplay)
{
    constexpr double microseconds_in_nanoseconds = 1250.0;
    constexpr double tiny_value = 4.28e-8;

    EXPECT_EQ(FormatDuration(microseconds_in_nanoseconds), "1.25 µs");
    EXPECT_EQ(FormatByteRate(2.0 * bytes_per_gibibyte), "2.00 GiB/s");
    EXPECT_EQ(FormatNumber(tiny_value), "4.28e-08");
    EXPECT_EQ(FormatDecimal(std::numeric_limits<double>::infinity(), ""), "inf");
}

TEST(UnitsTest, ScalesCountersWithDecimalPrefixes)
{
    constexpr double below_one_thousand = 999.0;
    constexpr double one_and_a_half_thousand = 1500.0;
    constexpr double two_million = 2e6;

    EXPECT_EQ(ChooseDecimalUnit(below_one_thousand, "items/s").symbol, "items/s");
    EXPECT_EQ(ChooseDecimalUnit(one_and_a_half_thousand, "items/s").symbol, "k items/s");
    EXPECT_EQ(ChooseDecimalUnit(two_million, "").symbol, "M");
    EXPECT_DOUBLE_EQ(ChooseDecimalUnit(two_million, "").divisor, nanoseconds_per_millisecond);
}
}
}
