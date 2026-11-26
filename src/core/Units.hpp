#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace gbva
{
enum class TimeUnit
{
    Nanosecond,
    Microsecond,
    Millisecond,
    Second
};

// A display unit: values are divided by divisor and shown with symbol.
struct ScaledUnit
{
    double divisor = 1.0;
    std::string symbol;
};

// Parses the time_unit field of Google Benchmark JSON: "ns", "us", "ms" or "s".
std::optional<TimeUnit> ParseTimeUnit(std::string_view unit_text);

double NanosecondsPerUnit(TimeUnit unit);
double ToNanoseconds(double value, TimeUnit unit);
double FromNanoseconds(double nanoseconds, TimeUnit unit);

// The largest unit in which the value is still at least 1.
TimeUnit ChooseTimeUnit(double nanoseconds);
std::string_view TimeUnitSymbol(TimeUnit unit);

// Binary prefixes, as Google Benchmark counts bytes_per_second in base 1024: B/s, KiB/s, MiB/s, GiB/s, TiB/s.
ScaledUnit ChooseByteRateUnit(double bytes_per_second);

// Decimal prefixes k, M, G, T in front of base_symbol, for items/s and user counters.
ScaledUnit ChooseDecimalUnit(double value, std::string_view base_symbol);
}
