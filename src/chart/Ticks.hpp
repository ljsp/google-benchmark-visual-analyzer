#pragma once

#include "chart/ChartSpec.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace gbva::chart
{
struct Tick
{
    double value = 0.0;
    std::string label;

    bool operator==(const Tick&) const = default;
};

struct ValueRange
{
    double minimum = 0.0;
    double maximum = 0.0;
};

// 1-2-5 "nice numbers" covering [minimum, maximum] with about target_count ticks.
std::vector<Tick> ComputeLinearTicks(ValueRange range, std::size_t target_count);

// Powers of 2 or 10 inside the range, thinned to at most max_count; falls back to linear ticks when the
// range spans less than one power.
std::vector<Tick> ComputeLogTicks(ValueRange range, AxisScale scale, std::size_t max_count);

std::vector<Tick> ComputeTicks(ValueRange range, AxisScale scale, std::size_t target_count);

// The range of an axis as drawn: linear axes start at zero for bars and widen to the next ticks;
// log axes widen to the enclosing powers.
ValueRange NiceRange(ValueRange data_range, AxisScale scale, std::size_t target_count);

// Shortest fixed notation that tells neighbouring ticks apart; scientific for very large or small values.
std::string FormatTickValue(double value, double step);
}
