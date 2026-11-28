#include "chart/ChartSpec.hpp"

#include <algorithm>
#include <cmath>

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

std::optional<BarHit> FindBarAt(const ChartSpec& spec, double category_position)
{
    std::size_t bar_series_index = 0;
    for (const Series& series : spec.series)
    {
        if (series.kind != SeriesKind::Bars)
            continue;
        const BarSlot slot = BarSlotForSeries(spec, bar_series_index);
        ++bar_series_index;
        for (const Point& point : series.points)
        {
            const double center = point.x + slot.offset;
            if (std::abs(category_position - center) <= slot.width / 2.0)
                return BarHit{&point, center, slot.width};
        }
    }
    return std::nullopt;
}

const Point* FindMarkerNear(const ChartSpec& spec, PixelPosition pointer, double max_distance,
                            const PixelMapping& to_pixel)
{
    const Point* nearest_point = nullptr;
    double nearest_distance = max_distance;
    for (const Series& series : spec.series)
    {
        if (series.kind != SeriesKind::LineWithMarkers)
            continue;
        for (const Point& point : series.points)
        {
            const PixelPosition pixel = to_pixel(point);
            const double distance = std::hypot(pixel.x - pointer.x, pixel.y - pointer.y);
            if (distance <= nearest_distance)
            {
                nearest_point = &point;
                nearest_distance = distance;
            }
        }
    }
    return nearest_point;
}

double ValueLabelAnchor(const Point& point)
{
    if (point.y < 0.0)
        return point.y - point.error_low.value_or(0.0);
    return point.y + point.error_high.value_or(0.0);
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
