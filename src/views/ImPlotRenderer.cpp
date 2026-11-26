#include "views/ChartView.hpp"

#include "chart/Ticks.hpp"

#include <implot.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

namespace gbva::views
{
namespace
{
constexpr float color_channel_maximum = 255.0F;
constexpr float fit_line_weight_ratio = 0.75F;
constexpr float fit_line_alpha = 0.8F;
constexpr float error_bar_alpha = 0.8F;
constexpr std::size_t log_tick_maximum = 10;
constexpr std::size_t log_tick_minimum = 3;
constexpr float font_sizes_per_log_tick = 5.0F;

// Few enough power-of-two ticks that their labels never touch, whatever the plot width.
std::size_t LogTickLimit()
{
    const float width_in_font_sizes = ImGui::GetContentRegionAvail().x / ImGui::GetFontSize();
    const auto tick_count = static_cast<std::size_t>(std::max(width_in_font_sizes / font_sizes_per_log_tick, 0.0F));
    return std::clamp(tick_count, log_tick_minimum, log_tick_maximum);
}
constexpr double category_padding = 0.5;

ImVec4 ToImVec4(chart::Color color, float alpha_multiplier = 1.0F)
{
    return {static_cast<float>(color.red) / color_channel_maximum,
            static_cast<float>(color.green) / color_channel_maximum,
            static_cast<float>(color.blue) / color_channel_maximum,
            static_cast<float>(color.alpha) / color_channel_maximum * alpha_multiplier};
}

double ForwardLog2(double value, void* /*user_data*/)
{
    return std::log2(std::max(value, std::numeric_limits<double>::min()));
}

double InverseLog2(double value, void* /*user_data*/)
{
    return std::exp2(value);
}

chart::ValueRange FindDataRange(const chart::ChartSpec& spec, double chart::Point::* coordinate)
{
    chart::ValueRange range{std::numeric_limits<double>::max(), std::numeric_limits<double>::lowest()};
    for (const chart::Series& series : spec.series)
    {
        for (const chart::Point& point : series.points)
        {
            range.minimum = std::min(range.minimum, point.*coordinate);
            range.maximum = std::max(range.maximum, point.*coordinate);
        }
    }
    return range;
}

void SetupTicks(ImAxis axis, const std::vector<chart::Tick>& ticks)
{
    if (ticks.empty())
        return;
    std::vector<double> tick_values;
    std::vector<const char*> tick_labels;
    for (const chart::Tick& tick : ticks)
    {
        tick_values.push_back(tick.value);
        tick_labels.push_back(tick.label.c_str());
    }
    ImPlot::SetupAxisTicks(axis, tick_values.data(), static_cast<int>(tick_values.size()), tick_labels.data());
}

void SetupScale(ImAxis axis, const chart::Axis& spec_axis, chart::ValueRange data_range)
{
    if (spec_axis.scale == chart::AxisScale::Log10)
    {
        ImPlot::SetupAxisScale(axis, ImPlotScale_Log10);
    }
    else if (spec_axis.scale == chart::AxisScale::Log2)
    {
        // ImPlot has no log2 scale: a custom transform, with ticks at powers of two.
        ImPlot::SetupAxisScale(axis, ForwardLog2, InverseLog2);
        SetupTicks(axis, chart::ComputeLogTicks(data_range, chart::AxisScale::Log2, LogTickLimit()));
    }
}

void SetupCategoryAxis(ImAxis axis, const chart::Axis& category_axis, bool fit_axes)
{
    std::vector<chart::Tick> ticks;
    ticks.reserve(category_axis.categories.size());
    for (std::size_t i = 0; i < category_axis.categories.size(); ++i)
    {
        ticks.push_back({static_cast<double>(i), category_axis.categories[i]});
    }
    SetupTicks(axis, ticks);
    const auto last_category = static_cast<double>(category_axis.categories.size()) - 1.0;
    ImPlot::SetupAxisLimits(axis, -category_padding, last_category + category_padding,
                            fit_axes ? ImPlotCond_Always : ImPlotCond_Once);
}

void SetupAxes(const chart::ChartSpec& spec, bool fit_axes)
{
    const chart::Axis& drawn_x_axis = spec.horizontal_bars ? spec.y_axis : spec.x_axis;
    const chart::Axis& drawn_y_axis = spec.horizontal_bars ? spec.x_axis : spec.y_axis;
    // Horizontal bars list their categories from the top down.
    const ImPlotAxisFlags y_flags = spec.horizontal_bars ? ImPlotAxisFlags_Invert : ImPlotAxisFlags_None;
    ImPlot::SetupAxes(chart::AxisLabel(drawn_x_axis).c_str(), chart::AxisLabel(drawn_y_axis).c_str(),
                      ImPlotAxisFlags_None, y_flags);

    const ImAxis value_axis = spec.horizontal_bars ? ImAxis_X1 : ImAxis_Y1;
    if (spec.x_axis.categories.empty())
    {
        SetupScale(ImAxis_X1, spec.x_axis, FindDataRange(spec, &chart::Point::x));
    }
    else
    {
        SetupCategoryAxis(spec.horizontal_bars ? ImAxis_Y1 : ImAxis_X1, spec.x_axis, fit_axes);
    }
    SetupScale(value_axis, spec.y_axis, FindDataRange(spec, &chart::Point::y));
}

void SetupLegend(chart::LegendPosition position)
{
    switch (position)
    {
        case chart::LegendPosition::None:
            return;
        case chart::LegendPosition::TopRight:
            ImPlot::SetupLegend(ImPlotLocation_NorthEast);
            return;
        case chart::LegendPosition::Right:
            ImPlot::SetupLegend(ImPlotLocation_East, ImPlotLegendFlags_Outside);
            return;
        case chart::LegendPosition::Bottom:
            ImPlot::SetupLegend(ImPlotLocation_South, ImPlotLegendFlags_Outside | ImPlotLegendFlags_Horizontal);
            return;
    }
}

// Error bars share their series' label, so its legend entry hides both.
void DrawErrorBars(const chart::Series& series, const std::vector<double>& positions, bool is_horizontal, ImVec4 color)
{
    std::vector<double> error_positions;
    std::vector<double> error_values;
    std::vector<double> error_lows;
    std::vector<double> error_highs;
    for (std::size_t i = 0; i < series.points.size(); ++i)
    {
        const chart::Point& point = series.points[i];
        if (!point.error_low || !point.error_high)
            continue;
        error_positions.push_back(positions[i]);
        error_values.push_back(point.y);
        error_lows.push_back(*point.error_low);
        error_highs.push_back(*point.error_high);
    }
    if (error_values.empty())
        return;

    ImPlotSpec error_spec;
    error_spec.LineColor = color;
    error_spec.Flags = is_horizontal ? ImPlotErrorBarsFlags_Horizontal : ImPlotErrorBarsFlags_None;
    const double* xs = is_horizontal ? error_values.data() : error_positions.data();
    const double* ys = is_horizontal ? error_positions.data() : error_values.data();
    ImPlot::PlotErrorBars(series.name.c_str(), xs, ys, error_lows.data(), error_highs.data(),
                          static_cast<int>(error_values.size()), error_spec);
}

void DrawBars(const chart::Series& series, chart::BarSlot slot, bool is_horizontal, const chart::Theme& theme)
{
    std::vector<double> positions;
    std::vector<double> values;
    for (const chart::Point& point : series.points)
    {
        positions.push_back(point.x + slot.offset);
        values.push_back(point.y);
    }
    const ImVec4 color = ToImVec4(chart::ResolveSeriesColor(theme, series.color_index, series.color_role));
    ImPlotSpec bar_spec;
    bar_spec.FillColor = color;
    bar_spec.LineColor = color;
    bar_spec.Flags = is_horizontal ? ImPlotBarsFlags_Horizontal : ImPlotBarsFlags_None;
    const double* xs = is_horizontal ? values.data() : positions.data();
    const double* ys = is_horizontal ? positions.data() : values.data();
    ImPlot::PlotBars(series.name.c_str(), xs, ys, static_cast<int>(values.size()), slot.width, bar_spec);
    DrawErrorBars(series, positions, is_horizontal, ToImVec4(theme.text, error_bar_alpha));
}

void DrawLine(const chart::Series& series, const chart::Theme& theme)
{
    std::vector<double> xs;
    std::vector<double> ys;
    for (const chart::Point& point : series.points)
    {
        xs.push_back(point.x);
        ys.push_back(point.y);
    }
    const ImVec4 color = ToImVec4(chart::ResolveSeriesColor(theme, series.color_index, series.color_role),
                                  series.is_dashed ? fit_line_alpha : 1.0F);
    ImPlotSpec line_spec;
    line_spec.LineColor = color;
    line_spec.LineWeight = theme.line_width * (series.is_dashed ? fit_line_weight_ratio : 1.0F);
    if (series.kind == chart::SeriesKind::LineWithMarkers)
    {
        line_spec.Marker = ImPlotMarker_Circle;
        line_spec.MarkerSize = theme.marker_radius;
        line_spec.MarkerFillColor = color;
        line_spec.MarkerLineColor = color;
    }
    ImPlot::PlotLine(series.name.c_str(), xs.data(), ys.data(), static_cast<int>(xs.size()), line_spec);
    DrawErrorBars(series, xs, false, color);
}
}

void DrawChart(const chart::ChartSpec& spec, const chart::Theme& theme, ImVec2 size, bool fit_axes)
{
    if (!spec.subtitle.empty())
        ImGui::TextDisabled("%s", spec.subtitle.c_str());

    const ImPlotFlags plot_flags =
        spec.legend_position == chart::LegendPosition::None ? ImPlotFlags_NoLegend : ImPlotFlags_None;
    if (fit_axes)
        ImPlot::SetNextAxesToFit();
    const std::string plot_id = spec.title + "##chart";
    if (!ImPlot::BeginPlot(plot_id.c_str(), size, plot_flags))
        return;

    SetupAxes(spec, fit_axes);
    SetupLegend(spec.legend_position);
    const std::size_t bar_series_count = chart::CountBarSeries(spec);
    std::size_t bar_series_index = 0;
    for (const chart::Series& series : spec.series)
    {
        if (series.kind == chart::SeriesKind::Bars)
        {
            DrawBars(series, chart::ComputeBarSlot(bar_series_index, bar_series_count), spec.horizontal_bars, theme);
            ++bar_series_index;
        }
        else
        {
            DrawLine(series, theme);
        }
    }
    ImPlot::EndPlot();
}
}
