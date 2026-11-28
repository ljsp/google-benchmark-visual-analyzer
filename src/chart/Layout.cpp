#include "chart/Layout.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace gbva::chart
{
namespace
{
using namespace layout_constants;

constexpr double pixels_per_value_tick = 55.0;
constexpr double pixels_per_independent_tick = 90.0;
constexpr std::size_t minimum_tick_count = 3;
constexpr std::size_t maximum_tick_count = 10;
constexpr double provisional_axis_margin = 80.0;
constexpr double category_label_fill_ratio = 0.9;
constexpr double category_half_width = 0.5;
constexpr double minimum_plot_size = 20.0;
constexpr double degrees_per_half_turn = 180.0;
constexpr double log_axis_default_ratio = 10.0;
constexpr double decimal_base = 10.0;

double Transform(double value, AxisScale scale)
{
    const double positive_value = std::max(value, std::numeric_limits<double>::min());
    switch (scale)
    {
        case AxisScale::Linear:
            return value;
        case AxisScale::Log2:
            return std::log2(positive_value);
        case AxisScale::Log10:
            return std::log10(positive_value);
    }
    return value;
}

std::size_t TickTarget(double pixel_length, double pixels_per_tick)
{
    const auto tick_count = static_cast<std::size_t>(std::max(pixel_length / pixels_per_tick, 0.0));
    return std::clamp(tick_count, minimum_tick_count, maximum_tick_count);
}

// The extent of the values; on a log axis only positive values count.
ValueRange FindRange(const ChartSpec& spec, bool is_value_axis, bool positive_only)
{
    ValueRange range{std::numeric_limits<double>::max(), std::numeric_limits<double>::lowest()};
    for (const Series& series : spec.series)
    {
        for (const Point& point : series.points)
        {
            const double value = is_value_axis ? point.y : point.x;
            const double low = value - (is_value_axis ? point.error_low.value_or(0.0) : 0.0);
            const double high = value + (is_value_axis ? point.error_high.value_or(0.0) : 0.0);
            if (positive_only && value <= 0.0)
                continue;
            range.minimum = std::min(range.minimum, positive_only && low <= 0.0 ? value : low);
            range.maximum = std::max(range.maximum, high);
        }
    }
    if (range.minimum > range.maximum)
        return positive_only ? ValueRange{1.0, log_axis_default_ratio} : ValueRange{0.0, 1.0};
    return range;
}

double InverseTransform(double value, AxisScale scale)
{
    switch (scale)
    {
        case AxisScale::Linear:
            return value;
        case AxisScale::Log2:
            return std::exp2(value);
        case AxisScale::Log10:
            return std::pow(decimal_base, value);
    }
    return value;
}

ValueRange WidenEmptyRange(ValueRange range, AxisScale scale)
{
    if (range.maximum > range.minimum)
        return range;
    if (scale == AxisScale::Linear)
        return {range.minimum - 1.0, range.maximum + 1.0};
    return {range.minimum / log_axis_default_ratio, range.maximum * log_axis_default_ratio};
}

// The space a value label takes past the end of its bar, along the value axis.
double ValueLabelExtent(const ChartSpec& spec, const Theme& theme, const FontMetrics& font)
{
    if (!spec.shows_value_labels || CountBarSeries(spec) == 0)
        return 0.0;
    if (!spec.horizontal_bars)
        return font.Ascent(theme.tick_font_size) + value_label_gap;
    double widest_label = 0.0;
    for (const Series& series : spec.series)
    {
        for (const Point& point : series.points)
        {
            if (series.kind == SeriesKind::Bars)
                widest_label = std::max(widest_label, font.MeasureWidth(point.value_label, theme.tick_font_size));
        }
    }
    return widest_label + value_label_gap;
}

DrawnAxis MakeValueAxis(const ChartSpec& spec, double label_extent, double pixel_length)
{
    const AxisScale scale = spec.y_axis.scale;
    ValueRange data_range = FindRange(spec, true, scale != AxisScale::Linear);
    if (scale == AxisScale::Linear)
    {
        // Bars and rates read honestly only from zero.
        data_range.minimum = std::min(data_range.minimum, 0.0);
        data_range.maximum = std::max(data_range.maximum, 0.0);
    }
    const std::size_t tick_target = TickTarget(pixel_length, pixels_per_value_tick);
    const ValueRange labelled_range =
        AddValueLabelRoom(WidenEmptyRange(data_range, scale), scale, label_extent, pixel_length);
    DrawnAxis axis;
    axis.title = AxisLabel(spec.y_axis);
    axis.map.scale = scale;
    axis.map.range = NiceRange(labelled_range, scale, tick_target);
    axis.ticks = ComputeTicks(axis.map.range, scale, tick_target);
    return axis;
}

DrawnAxis MakeIndependentAxis(const ChartSpec& spec, double pixel_length)
{
    DrawnAxis axis;
    axis.title = AxisLabel(spec.x_axis);
    if (!spec.x_axis.categories.empty())
    {
        axis.is_categorical = true;
        const auto category_count = static_cast<double>(spec.x_axis.categories.size());
        axis.map.range = {-category_half_width, category_count - category_half_width};
        for (std::size_t i = 0; i < spec.x_axis.categories.size(); ++i)
        {
            axis.ticks.push_back({static_cast<double>(i), spec.x_axis.categories[i]});
        }
        return axis;
    }
    const AxisScale scale = spec.x_axis.scale;
    const std::size_t tick_target = TickTarget(pixel_length, pixels_per_independent_tick);
    const ValueRange data_range = WidenEmptyRange(FindRange(spec, false, scale != AxisScale::Linear), scale);
    axis.map.scale = scale;
    axis.map.range = NiceRange(data_range, scale, tick_target);
    axis.ticks = ComputeTicks(axis.map.range, scale, tick_target);
    return axis;
}

double MaxLabelWidth(const std::vector<Tick>& ticks, const FontMetrics& font, double font_size)
{
    double maximum_width = 0.0;
    for (const Tick& tick : ticks)
    {
        maximum_width = std::max(maximum_width, font.MeasureWidth(tick.label, font_size));
    }
    return maximum_width;
}

double ComputeTopMargin(const ChartSpec& spec, const Theme& theme, const FontMetrics& font, ChartLayout& layout)
{
    double top = padding;
    if (!spec.title.empty())
    {
        layout.title_baseline = top + font.Ascent(theme.title_font_size);
        top += LineHeight(font, theme.title_font_size) + title_gap;
    }
    if (!spec.subtitle.empty())
    {
        layout.subtitle_baseline = top + font.Ascent(theme.subtitle_font_size);
        top += LineHeight(font, theme.subtitle_font_size) + title_gap;
    }
    return top + header_gap;
}

double LegendEntryWidth(const Series& series, const Theme& theme, const FontMetrics& font)
{
    return swatch_width + swatch_gap + font.MeasureWidth(series.name, theme.label_font_size);
}

double LegendRowHeight(const Theme& theme, const FontMetrics& font)
{
    return LineHeight(font, theme.label_font_size) * legend_row_spacing;
}

double LegendColumnWidth(const ChartSpec& spec, const Theme& theme, const FontMetrics& font)
{
    double maximum_width = 0.0;
    for (const Series& series : spec.series)
    {
        maximum_width = std::max(maximum_width, LegendEntryWidth(series, theme, font));
    }
    return maximum_width + 2.0 * legend_inner_padding;
}

// Splits the legend into rows that fit the width, for a legend below the chart.
std::vector<std::vector<std::size_t>> WrapLegendRows(const ChartSpec& spec, const Theme& theme, const FontMetrics& font,
                                                     double available_width)
{
    std::vector<std::vector<std::size_t>> rows(1);
    double row_width = 0.0;
    for (std::size_t i = 0; i < spec.series.size(); ++i)
    {
        const double entry_width = LegendEntryWidth(spec.series[i], theme, font) + legend_entry_gap;
        if (!rows.back().empty() && row_width + entry_width > available_width)
        {
            rows.emplace_back();
            row_width = 0.0;
        }
        rows.back().push_back(i);
        row_width += entry_width;
    }
    return rows;
}

LegendEntry MakeLegendEntry(const Series& series, double swatch_left, double center_y)
{
    return {series.name, series.color_index, series.color_role, series.kind, series.is_dashed, swatch_left, center_y};
}

void PlaceLegendColumn(const ChartSpec& spec, const Theme& theme, const FontMetrics& font, Rect box,
                       ChartLayout& layout)
{
    const double row_height = LegendRowHeight(theme, font);
    box.height = row_height * static_cast<double>(spec.series.size()) + 2.0 * legend_inner_padding;
    layout.legend_box = box;
    for (std::size_t i = 0; i < spec.series.size(); ++i)
    {
        const double center_y = box.top + legend_inner_padding + row_height * (static_cast<double>(i) + 0.5);
        layout.legend_entries.push_back(MakeLegendEntry(spec.series[i], box.left + legend_inner_padding, center_y));
    }
}

void PlaceLegendRows(const ChartSpec& spec, const Theme& theme, const FontMetrics& font, double top,
                     ChartLayout& layout)
{
    const double row_height = LegendRowHeight(theme, font);
    const auto rows = WrapLegendRows(spec, theme, font, layout.width - 2.0 * padding);
    for (std::size_t row_index = 0; row_index < rows.size(); ++row_index)
    {
        double row_width = 0.0;
        for (const std::size_t series_index : rows[row_index])
        {
            row_width += LegendEntryWidth(spec.series[series_index], theme, font) + legend_entry_gap;
        }
        double swatch_left = (layout.width - row_width + legend_entry_gap) / 2.0;
        const double center_y = top + row_height * (static_cast<double>(row_index) + 0.5);
        for (const std::size_t series_index : rows[row_index])
        {
            const Series& series = spec.series[series_index];
            layout.legend_entries.push_back(MakeLegendEntry(series, swatch_left, center_y));
            swatch_left += LegendEntryWidth(series, theme, font) + legend_entry_gap;
        }
    }
}

double BottomLegendHeight(const ChartSpec& spec, const Theme& theme, const FontMetrics& font, double width)
{
    if (spec.legend_position != LegendPosition::Bottom)
        return 0.0;
    const auto rows = WrapLegendRows(spec, theme, font, width - 2.0 * padding);
    return LegendRowHeight(theme, font) * static_cast<double>(rows.size()) + header_gap;
}

double BottomLabelExtent(const ChartLayout& layout, const Theme& theme, const FontMetrics& font)
{
    if (!layout.rotates_bottom_labels)
        return LineHeight(font, theme.tick_font_size);
    const double angle = rotated_label_angle_degrees * std::numbers::pi / degrees_per_half_turn;
    const double label_width = MaxLabelWidth(layout.bottom_axis.ticks, font, theme.tick_font_size);
    return label_width * std::sin(angle) + font.Ascent(theme.tick_font_size) * std::cos(angle);
}

double ComputeLeftMargin(const ChartLayout& layout, const Theme& theme, const FontMetrics& font)
{
    const double title_width =
        layout.left_axis.title.empty() ? 0.0 : LineHeight(font, theme.label_font_size) + axis_title_gap;
    const double labels_width = MaxLabelWidth(layout.left_axis.ticks, font, theme.tick_font_size);
    return padding + title_width + labels_width + tick_label_gap + tick_length;
}

double ComputeRightMargin(const ChartSpec& spec, const ChartLayout& layout, const Theme& theme, const FontMetrics& font)
{
    double right_margin = padding;
    if (spec.legend_position == LegendPosition::Right)
        right_margin += LegendColumnWidth(spec, theme, font) + header_gap;
    if (!layout.bottom_axis.is_categorical && !layout.bottom_axis.ticks.empty())
        right_margin += font.MeasureWidth(layout.bottom_axis.ticks.back().label, theme.tick_font_size) / 2.0;
    return right_margin;
}

void PlaceLegend(const ChartSpec& spec, const Theme& theme, const FontMetrics& font, ChartLayout& layout)
{
    const Rect& plot = layout.plot_area;
    const double column_width = LegendColumnWidth(spec, theme, font);
    switch (spec.legend_position)
    {
        case LegendPosition::None:
            return;
        case LegendPosition::TopRight:
            PlaceLegendColumn(spec, theme, font,
                              {plot.Right() - column_width - legend_inner_padding, plot.top + legend_inner_padding,
                               column_width, 0.0},
                              layout);
            return;
        case LegendPosition::Right:
            PlaceLegendColumn(spec, theme, font, {layout.width - padding - column_width, plot.top, column_width, 0.0},
                              layout);
            return;
        case LegendPosition::Bottom:
            PlaceLegendRows(spec, theme, font, layout.bottom_title_baseline + header_gap, layout);
            return;
    }
}

void PlaceAxes(const ChartSpec& spec, const Theme& theme, const FontMetrics& font, double top, ChartLayout& layout)
{
    const double left = ComputeLeftMargin(layout, theme, font);
    const double right_margin = ComputeRightMargin(spec, layout, theme, font);
    const double plot_width = std::max(layout.width - left - right_margin, minimum_plot_size);
    if (layout.bottom_axis.is_categorical && !layout.bottom_axis.ticks.empty())
    {
        const double slot_width = plot_width / static_cast<double>(layout.bottom_axis.ticks.size());
        const double label_width = MaxLabelWidth(layout.bottom_axis.ticks, font, theme.tick_font_size);
        layout.rotates_bottom_labels = label_width > slot_width * category_label_fill_ratio;
    }
    const double labels_extent = BottomLabelExtent(layout, theme, font);
    const double title_height =
        layout.bottom_axis.title.empty() ? 0.0 : LineHeight(font, theme.label_font_size) + axis_title_gap;
    const double bottom_margin = padding + BottomLegendHeight(spec, theme, font, layout.width) + title_height +
                                 labels_extent + tick_label_gap + tick_length;

    layout.plot_area = {left, top, plot_width, std::max(layout.height - top - bottom_margin, minimum_plot_size)};
    const Rect& plot = layout.plot_area;
    layout.bottom_axis.map.pixel_start = plot.left;
    layout.bottom_axis.map.pixel_end = plot.Right();
    // Categories run from the top down; values grow upwards.
    layout.left_axis.map.pixel_start = layout.left_axis.is_categorical ? plot.top : plot.Bottom();
    layout.left_axis.map.pixel_end = layout.left_axis.is_categorical ? plot.Bottom() : plot.top;

    layout.bottom_labels_top = plot.Bottom() + tick_length + tick_label_gap;
    layout.bottom_title_baseline =
        layout.bottom_labels_top + labels_extent + axis_title_gap + font.Ascent(theme.label_font_size);
    layout.left_labels_right = plot.left - tick_length - tick_label_gap;
    layout.left_title_center_x = padding + LineHeight(font, theme.label_font_size) / 2.0;
}

void AssignAxes(const ChartSpec& spec, const Theme& theme, const FontMetrics& font, double plot_width,
                double plot_height, ChartLayout& layout)
{
    DrawnAxis value_axis =
        MakeValueAxis(spec, ValueLabelExtent(spec, theme, font), spec.horizontal_bars ? plot_width : plot_height);
    DrawnAxis independent_axis = MakeIndependentAxis(spec, spec.horizontal_bars ? plot_height : plot_width);
    if (spec.horizontal_bars)
    {
        layout.bottom_axis = std::move(value_axis);
        layout.left_axis = std::move(independent_axis);
    }
    else
    {
        layout.bottom_axis = std::move(independent_axis);
        layout.left_axis = std::move(value_axis);
    }
}
}

double Rect::Right() const
{
    return left + width;
}

double Rect::Bottom() const
{
    return top + height;
}

double AxisMap::ToPixel(double value) const
{
    const double start = Transform(range.minimum, scale);
    const double end = Transform(range.maximum, scale);
    if (end == start)
        return pixel_start;
    const double fraction = (Transform(value, scale) - start) / (end - start);
    return pixel_start + fraction * (pixel_end - pixel_start);
}

double LineHeight(const FontMetrics& font, double font_size)
{
    return font.Ascent(font_size) + font.Descent(font_size);
}

ChartLayout ComputeLayout(const ChartSpec& spec, const Theme& theme, const FontMetrics& font, double width,
                          double height)
{
    ChartLayout layout;
    layout.width = width;
    layout.height = height;
    const double top = ComputeTopMargin(spec, theme, font, layout);

    // Tick density needs the plot size, which needs the tick labels: a provisional size breaks the cycle.
    const double provisional_width = width - 2.0 * padding - provisional_axis_margin;
    const double provisional_height = height - top - padding - provisional_axis_margin;
    AssignAxes(spec, theme, font, provisional_width, provisional_height, layout);
    PlaceAxes(spec, theme, font, top, layout);
    // The room value labels need is a share of the plot size: once it is known, the axes are made again with it.
    if (spec.shows_value_labels)
    {
        AssignAxes(spec, theme, font, layout.plot_area.width, layout.plot_area.height, layout);
        PlaceAxes(spec, theme, font, top, layout);
    }
    PlaceLegend(spec, theme, font, layout);
    return layout;
}

ValueRange AddValueLabelRoom(ValueRange range, AxisScale scale, double label_extent, double pixel_length)
{
    if (label_extent <= 0.0)
        return range;
    const bool needs_room_below = scale == AxisScale::Linear && range.minimum < 0.0;
    const bool needs_room_above = scale != AxisScale::Linear || range.maximum > 0.0;
    const double room_count = (needs_room_below ? 1.0 : 0.0) + (needs_room_above ? 1.0 : 0.0);
    const double room_fraction = label_extent / std::max(pixel_length - room_count * label_extent, minimum_plot_size);
    const double transformed_minimum = Transform(range.minimum, scale);
    const double transformed_maximum = Transform(range.maximum, scale);
    const double room = (transformed_maximum - transformed_minimum) * room_fraction;
    return {needs_room_below ? InverseTransform(transformed_minimum - room, scale) : range.minimum,
            needs_room_above ? InverseTransform(transformed_maximum + room, scale) : range.maximum};
}

double BarBasePixel(const AxisMap& value_map)
{
    if (value_map.scale != AxisScale::Linear)
        return value_map.pixel_start;
    return value_map.ToPixel(std::clamp(0.0, value_map.range.minimum, value_map.range.maximum));
}
}
