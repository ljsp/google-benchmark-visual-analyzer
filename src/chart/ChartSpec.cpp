#include "chart/ChartSpec.hpp"

#include <algorithm>

namespace gbva::chart
{
namespace
{
constexpr double bar_group_width = 0.8;
}

BarSlot ComputeBarSlot(std::size_t bar_series_index, std::size_t bar_series_count)
{
    const double width = bar_group_width / static_cast<double>(std::max<std::size_t>(bar_series_count, 1));
    const double offset = -bar_group_width / 2.0 + width * (static_cast<double>(bar_series_index) + 0.5);
    return {offset, width};
}

std::size_t CountBarSeries(const ChartSpec& spec)
{
    return static_cast<std::size_t>(
        std::ranges::count(spec.series, SeriesKind::Bars, [](const Series& series) { return series.kind; }));
}

BarSlot BarSlotForSeries(const ChartSpec& spec, std::size_t bar_series_index)
{
    if (spec.bars_share_slot)
        return ComputeBarSlot(0, 1);
    return ComputeBarSlot(bar_series_index, CountBarSeries(spec));
}

std::string AxisLabel(const Axis& axis)
{
    if (axis.unit.empty())
        return axis.title;
    if (axis.title.empty())
        return axis.unit;
    return axis.title + " (" + axis.unit + ")";
}
}
