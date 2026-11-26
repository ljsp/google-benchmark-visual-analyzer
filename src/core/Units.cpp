#include "core/Units.hpp"

#include <array>
#include <cmath>
#include <format>
#include <utility>

namespace gbva
{
namespace
{
constexpr double nanoseconds_per_microsecond = 1e3;
constexpr double nanoseconds_per_millisecond = 1e6;
constexpr double nanoseconds_per_second = 1e9;
constexpr double binary_prefix_step = 1024.0;
constexpr double decimal_prefix_step = 1000.0;

constexpr std::array<std::string_view, 5> byte_rate_symbols = {"B/s", "KiB/s", "MiB/s", "GiB/s", "TiB/s"};
constexpr std::array<std::string_view, 5> decimal_prefixes = {"", "k", "M", "G", "T"};

// Returns the index of the prefix to use and the matching divisor.
std::pair<std::size_t, double> ChoosePrefix(double value, double step, std::size_t prefix_count)
{
    double divisor = 1.0;
    std::size_t prefix_index = 0;
    if (!std::isfinite(value))
        return {prefix_index, divisor};
    while (std::abs(value) >= divisor * step && prefix_index + 1 < prefix_count)
    {
        divisor *= step;
        ++prefix_index;
    }
    return {prefix_index, divisor};
}
}

std::optional<TimeUnit> ParseTimeUnit(std::string_view unit_text)
{
    if (unit_text == "ns")
        return TimeUnit::Nanosecond;
    if (unit_text == "us")
        return TimeUnit::Microsecond;
    if (unit_text == "ms")
        return TimeUnit::Millisecond;
    if (unit_text == "s")
        return TimeUnit::Second;
    return std::nullopt;
}

double NanosecondsPerUnit(TimeUnit unit)
{
    switch (unit)
    {
        case TimeUnit::Nanosecond:
            return 1.0;
        case TimeUnit::Microsecond:
            return nanoseconds_per_microsecond;
        case TimeUnit::Millisecond:
            return nanoseconds_per_millisecond;
        case TimeUnit::Second:
            return nanoseconds_per_second;
    }
    return 1.0;
}

double ToNanoseconds(double value, TimeUnit unit)
{
    return value * NanosecondsPerUnit(unit);
}

double FromNanoseconds(double nanoseconds, TimeUnit unit)
{
    return nanoseconds / NanosecondsPerUnit(unit);
}

TimeUnit ChooseTimeUnit(double nanoseconds)
{
    const double magnitude = std::abs(nanoseconds);
    if (magnitude >= nanoseconds_per_second)
        return TimeUnit::Second;
    if (magnitude >= nanoseconds_per_millisecond)
        return TimeUnit::Millisecond;
    if (magnitude >= nanoseconds_per_microsecond)
        return TimeUnit::Microsecond;
    return TimeUnit::Nanosecond;
}

std::string_view TimeUnitSymbol(TimeUnit unit)
{
    switch (unit)
    {
        case TimeUnit::Nanosecond:
            return "ns";
        case TimeUnit::Microsecond:
            return "µs";
        case TimeUnit::Millisecond:
            return "ms";
        case TimeUnit::Second:
            return "s";
    }
    return "ns";
}

ScaledUnit ChooseByteRateUnit(double bytes_per_second)
{
    const auto [prefix_index, divisor] = ChoosePrefix(bytes_per_second, binary_prefix_step, byte_rate_symbols.size());
    return {divisor, std::string(byte_rate_symbols[prefix_index])};
}

ScaledUnit ChooseDecimalUnit(double value, std::string_view base_symbol)
{
    const auto [prefix_index, divisor] = ChoosePrefix(value, decimal_prefix_step, decimal_prefixes.size());
    const std::string_view prefix = decimal_prefixes[prefix_index];
    if (prefix.empty())
        return {divisor, std::string(base_symbol)};
    if (base_symbol.empty())
        return {divisor, std::string(prefix)};
    return {divisor, std::string(prefix) + " " + std::string(base_symbol)};
}

std::string FormatNumber(double value)
{
    constexpr double one_decimal_threshold = 10.0;
    constexpr double no_decimal_threshold = 100.0;
    constexpr double scientific_threshold = 0.01;

    if (std::isnan(value))
        return "NaN";
    if (std::isinf(value))
        return value > 0.0 ? "inf" : "-inf";

    const double magnitude = std::abs(value);
    if (magnitude >= no_decimal_threshold)
        return std::format("{:.0f}", value);
    if (magnitude >= one_decimal_threshold)
        return std::format("{:.1f}", value);
    if (magnitude >= scientific_threshold || magnitude == 0.0)
        return std::format("{:.2f}", value);
    return std::format("{:.2e}", value);
}

std::string FormatDuration(double nanoseconds)
{
    const TimeUnit unit = ChooseTimeUnit(nanoseconds);
    return FormatNumber(FromNanoseconds(nanoseconds, unit)) + " " + std::string(TimeUnitSymbol(unit));
}

std::string FormatByteRate(double bytes_per_second)
{
    const ScaledUnit unit = ChooseByteRateUnit(bytes_per_second);
    return FormatNumber(bytes_per_second / unit.divisor) + " " + unit.symbol;
}

std::string FormatDecimal(double value, std::string_view base_symbol)
{
    const ScaledUnit unit = ChooseDecimalUnit(value, base_symbol);
    const std::string number = FormatNumber(value / unit.divisor);
    return unit.symbol.empty() ? number : number + " " + unit.symbol;
}
}
