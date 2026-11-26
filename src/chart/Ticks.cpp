#include "chart/Ticks.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>

namespace gbva::chart
{
namespace
{
constexpr double nice_step_two = 2.0;
constexpr double nice_step_five = 5.0;
constexpr double nice_step_ten = 10.0;
constexpr double rounding_tolerance = 1e-9;
constexpr double scientific_upper_limit = 1e7;
constexpr double scientific_lower_limit = 1e-4;
constexpr int maximum_decimals = 9;

// Smallest of 1, 2, 5, 10 times a power of ten that is at least raw_step.
double NiceStep(double raw_step)
{
    const double power_of_ten = std::pow(nice_step_ten, std::floor(std::log10(raw_step)));
    const double fraction = raw_step / power_of_ten;
    if (fraction <= 1.0 + rounding_tolerance)
        return power_of_ten;
    if (fraction <= nice_step_two + rounding_tolerance)
        return nice_step_two * power_of_ten;
    if (fraction <= nice_step_five + rounding_tolerance)
        return nice_step_five * power_of_ten;
    return nice_step_ten * power_of_ten;
}

double LinearStep(ValueRange range, std::size_t target_count)
{
    const double span = range.maximum - range.minimum;
    const auto interval_count = static_cast<double>(std::max<std::size_t>(target_count, 2) - 1);
    if (span <= 0.0)
        return NiceStep(std::max(std::abs(range.maximum), 1.0));
    return NiceStep(span / interval_count);
}

double LogBase(AxisScale scale)
{
    return scale == AxisScale::Log2 ? nice_step_two : nice_step_ten;
}

std::string FormatPower(double value, AxisScale scale)
{
    if (scale == AxisScale::Log10 && (value >= scientific_upper_limit || value < scientific_lower_limit))
        return std::format("1e{}", static_cast<int>(std::round(std::log10(value))));
    if (value >= 1.0)
        return std::format("{:.0f}", value);
    return FormatTickValue(value, value);
}
}

std::vector<Tick> ComputeLinearTicks(ValueRange range, std::size_t target_count)
{
    const double step = LinearStep(range, target_count);
    std::vector<Tick> ticks;
    const double first_tick = std::ceil(range.minimum / step - rounding_tolerance) * step;
    const auto tick_count = static_cast<int>(std::floor((range.maximum - first_tick) / step + rounding_tolerance)) + 1;
    for (int i = 0; i < tick_count; ++i)
    {
        const double value = first_tick + step * i;
        const double cleaned_value = std::abs(value) < step * rounding_tolerance ? 0.0 : value;
        ticks.push_back({cleaned_value, FormatTickValue(cleaned_value, step)});
    }
    return ticks;
}

std::vector<Tick> ComputeLogTicks(ValueRange range, AxisScale scale, std::size_t max_count)
{
    const double base = LogBase(scale);
    if (range.minimum <= 0.0 || range.maximum <= range.minimum)
        return ComputeLinearTicks(range, max_count);

    const auto first_power = static_cast<int>(std::ceil(std::log(range.minimum) / std::log(base) - rounding_tolerance));
    const auto last_power = static_cast<int>(std::floor(std::log(range.maximum) / std::log(base) + rounding_tolerance));
    if (last_power - first_power < 1)
        return ComputeLinearTicks(range, max_count);

    const int power_count = last_power - first_power + 1;
    const int power_stride = (power_count + static_cast<int>(max_count) - 1) / std::max(static_cast<int>(max_count), 1);
    std::vector<Tick> ticks;
    for (int power = first_power; power <= last_power; power += std::max(power_stride, 1))
    {
        const double value = std::pow(base, power);
        ticks.push_back({value, FormatPower(value, scale)});
    }
    return ticks;
}

std::vector<Tick> ComputeTicks(ValueRange range, AxisScale scale, std::size_t target_count)
{
    if (scale == AxisScale::Linear)
        return ComputeLinearTicks(range, target_count);
    return ComputeLogTicks(range, scale, target_count);
}

ValueRange NiceRange(ValueRange data_range, AxisScale scale, std::size_t target_count)
{
    if (scale != AxisScale::Linear && data_range.minimum > 0.0)
    {
        const double base = LogBase(scale);
        return {std::pow(base, std::floor(std::log(data_range.minimum) / std::log(base) + rounding_tolerance)),
                std::pow(base, std::ceil(std::log(data_range.maximum) / std::log(base) - rounding_tolerance))};
    }
    const double step = LinearStep(data_range, target_count);
    return {std::floor(data_range.minimum / step + rounding_tolerance) * step,
            std::ceil(data_range.maximum / step - rounding_tolerance) * step};
}

std::string FormatTickValue(double value, double step)
{
    if (value == 0.0)
        return "0";
    const double magnitude = std::abs(value);
    if (magnitude >= scientific_upper_limit || magnitude < scientific_lower_limit)
        return std::format("{:.2g}", value);
    const int decimals =
        std::clamp(static_cast<int>(std::ceil(-std::log10(std::abs(step)) - rounding_tolerance)), 0, maximum_decimals);
    return std::format("{:.{}f}", value, decimals);
}
}
