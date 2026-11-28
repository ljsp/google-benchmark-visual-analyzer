#include "views/ChartView.hpp"

#include "chart/Layout.hpp"
#include "chart/Ticks.hpp"

#include <implot.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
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
constexpr float value_label_gap_font_sizes = 0.3F;
constexpr float value_label_edge_margin_font_sizes = 0.8F;
constexpr float hover_band_alpha = 0.12F;
constexpr float marker_hover_distance_font_sizes = 0.8F;
constexpr float hovered_marker_ring_ratio = 2.0F;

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

// The bars and their error bars along the value axis: from zero on a linear axis, positive values on a log axis.
chart::ValueRange FindBarValueRange(const chart::ChartSpec& spec)
{
    const bool is_linear = spec.y_axis.scale == chart::AxisScale::Linear;
    chart::ValueRange range =
        is_linear ? chart::ValueRange{0.0, 0.0}
                  : chart::ValueRange{std::numeric_limits<double>::max(), std::numeric_limits<double>::lowest()};
    for (const chart::Series& series : spec.series)
    {
        for (const chart::Point& point : series.points)
        {
            for (const double value : {point.y, chart::ValueLabelAnchor(point)})
            {
                if (!is_linear && value <= 0.0)
                    continue;
                range.minimum = std::min(range.minimum, value);
                range.maximum = std::max(range.maximum, value);
            }
        }
    }
    return range;
}

// The gap from its bar, the label, and a margin from the edge of the plot.
float MeasureValueLabelExtent(const chart::ChartSpec& spec)
{
    const float gap = ImGui::GetFontSize() * value_label_gap_font_sizes;
    const float edge_margin = ImGui::GetFontSize() * value_label_edge_margin_font_sizes;
    if (!spec.horizontal_bars)
        return gap + ImGui::GetTextLineHeight() + edge_margin;
    float widest_label = 0.0F;
    for (const chart::Series& series : spec.series)
    {
        for (const chart::Point& point : series.points)
        {
            widest_label = std::max(widest_label, ImGui::CalcTextSize(point.value_label.c_str()).x);
        }
    }
    return gap + widest_label + edge_margin;
}

// As in the SVG layout: the bars, and room for the labels past them, which is a share of the plot length.
// Without this, the axis fit would convert the labels' pixel sizes with the limits of the frame before.
void SetupLabelledValueAxis(const chart::ChartSpec& spec, ImAxis value_axis, float plot_length)
{
    const chart::ValueRange bar_range = FindBarValueRange(spec);
    if (bar_range.minimum >= bar_range.maximum)
        return;
    const chart::AxisScale scale = spec.y_axis.scale;
    chart::ValueRange range = chart::AddValueLabelRoom(bar_range, scale, MeasureValueLabelExtent(spec), plot_length);
    if (scale != chart::AxisScale::Linear)
        range = chart::NiceRange(range, scale, log_tick_maximum);
    ImPlot::SetupAxisLimits(value_axis, range.minimum, range.maximum, ImPlotCond_Always);
}

void SetupAxes(const chart::ChartSpec& spec, bool fit_axes, float plot_length)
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
    if (fit_axes && spec.shows_value_labels)
        SetupLabelledValueAxis(spec, value_axis, plot_length);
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

void DrawValueLabels(const chart::Series& series, const std::vector<double>& positions, bool is_horizontal,
                     const chart::Theme& theme)
{
    const float gap = ImGui::GetFontSize() * value_label_gap_font_sizes;
    ImPlot::PushStyleColor(ImPlotCol_InlayText, ToImVec4(theme.text));
    for (std::size_t i = 0; i < series.points.size(); ++i)
    {
        const chart::Point& point = series.points[i];
        const ImVec2 text_size = ImGui::CalcTextSize(point.value_label.c_str());
        const float direction = point.y < 0.0 ? -1.0F : 1.0F;
        // PlotText centres the text on its anchor; pixel y grows downwards.
        const ImVec2 offset = is_horizontal ? ImVec2(direction * (text_size.x / 2.0F + gap), 0.0F)
                                            : ImVec2(0.0F, -direction * (text_size.y / 2.0F + gap));
        const double anchor = chart::ValueLabelAnchor(point);
        ImPlot::PlotText(point.value_label.c_str(), is_horizontal ? anchor : positions[i],
                         is_horizontal ? positions[i] : anchor, offset);
    }
    ImPlot::PopStyleColor();
}

void DrawBars(const chart::Series& series, chart::BarSlot slot, bool is_horizontal, bool shows_value_labels,
              const chart::Theme& theme)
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
    if (shows_value_labels)
        DrawValueLabels(series, positions, is_horizontal, theme);
}

// A faint band over the whole slot of the hovered bar, under the bars.
void HighlightBarSlot(const chart::BarHit& hit, bool is_horizontal, const chart::Theme& theme)
{
    const ImPlotRect limits = ImPlot::GetPlotLimits();
    const double slot_start = hit.center - hit.width / 2.0;
    const double slot_end = hit.center + hit.width / 2.0;
    const ImVec2 first_corner =
        is_horizontal ? ImPlot::PlotToPixels(limits.X.Min, slot_start) : ImPlot::PlotToPixels(slot_start, limits.Y.Min);
    const ImVec2 second_corner =
        is_horizontal ? ImPlot::PlotToPixels(limits.X.Max, slot_end) : ImPlot::PlotToPixels(slot_end, limits.Y.Max);
    const ImVec2 top_left(std::min(first_corner.x, second_corner.x), std::min(first_corner.y, second_corner.y));
    const ImVec2 bottom_right(std::max(first_corner.x, second_corner.x), std::max(first_corner.y, second_corner.y));
    ImPlot::PushPlotClipRect();
    ImPlot::GetPlotDrawList()->AddRectFilled(top_left, bottom_right,
                                             ImGui::GetColorU32(ToImVec4(theme.text, hover_band_alpha)));
    ImPlot::PopPlotClipRect();
}

void DrawPointDetails(const chart::Point& point)
{
    if (point.benchmark_name.empty() || !ImGui::BeginTooltip())
        return;
    ImGui::TextUnformatted(point.benchmark_name.c_str());
    ImGui::Separator();
    if (ImGui::BeginTable("point_details", 2, ImGuiTableFlags_SizingFixedFit))
    {
        for (const chart::Detail& detail : point.details)
        {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextDisabled("%s", detail.name.c_str());
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(detail.value.c_str());
        }
        ImGui::EndTable();
    }
    ImGui::EndTooltip();
}

// Never true while rendering a PNG: the offscreen context has no pointer.
void DrawHoveredBar(const chart::ChartSpec& spec, const chart::Theme& theme)
{
    if (!ImPlot::IsPlotHovered())
        return;
    const ImPlotPoint pointer = ImPlot::GetPlotMousePos();
    const std::optional<chart::BarHit> hit = chart::FindBarAt(spec, spec.horizontal_bars ? pointer.y : pointer.x);
    if (!hit)
        return;
    HighlightBarSlot(*hit, spec.horizontal_bars, theme);
    DrawPointDetails(*hit->point);
}

// A ring around the marker nearest to the pointer, over the lines, and its details in a tooltip.
void DrawHoveredMarker(const chart::ChartSpec& spec, const chart::Theme& theme)
{
    if (!ImPlot::IsPlotHovered())
        return;
    const auto to_pixel = [](const chart::Point& point)
    {
        const ImVec2 pixel = ImPlot::PlotToPixels(point.x, point.y);
        return chart::PixelPosition{pixel.x, pixel.y};
    };
    const ImVec2 pointer = ImGui::GetMousePos();
    const chart::Point* point = chart::FindMarkerNear(
        spec, {pointer.x, pointer.y}, ImGui::GetFontSize() * marker_hover_distance_font_sizes, to_pixel);
    if (point == nullptr)
        return;
    ImPlot::PushPlotClipRect();
    ImPlot::GetPlotDrawList()->AddCircle(ImPlot::PlotToPixels(point->x, point->y),
                                         theme.marker_radius * hovered_marker_ring_ratio,
                                         ImGui::GetColorU32(ToImVec4(theme.text)), 0, theme.line_width);
    ImPlot::PopPlotClipRect();
    DrawPointDetails(*point);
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

void DrawSeries(const chart::ChartSpec& spec, const chart::Theme& theme)
{
    std::size_t bar_series_index = 0;
    for (const chart::Series& series : spec.series)
    {
        if (series.kind == chart::SeriesKind::Bars)
        {
            DrawBars(series, chart::BarSlotForSeries(spec, bar_series_index), spec.horizontal_bars,
                     spec.shows_value_labels, theme);
            ++bar_series_index;
        }
        else
        {
            DrawLine(series, theme);
        }
    }
}

ImPlotFlags ChoosePlotFlags(const chart::ChartSpec& spec)
{
    ImPlotFlags plot_flags =
        spec.legend_position == chart::LegendPosition::None ? ImPlotFlags_NoLegend : ImPlotFlags_None;
    // The tooltip describes the bar under the pointer; coordinates on a category axis mean nothing.
    if (!spec.x_axis.categories.empty())
        plot_flags |= ImPlotFlags_NoMouseText;
    return plot_flags;
}

// The length of the plot area along the value axis, kept in Dear ImGui's storage from one frame to the next.
class PlotLengthMemory
{
public:
    PlotLengthMemory(const std::string& plot_id, bool is_horizontal)
        : storage(ImGui::GetStateStorage())
        , storage_id(ImGui::GetID((plot_id + "_value_axis_length").c_str()))
        , is_horizontal_length(is_horizontal)
    {
    }

    // Before the plot was first drawn, the whole region stands for it; the next fitted frame corrects it.
    float Recall() const
    {
        const ImVec2 available_size = ImGui::GetContentRegionAvail();
        return storage->GetFloat(storage_id, is_horizontal_length ? available_size.x : available_size.y);
    }

    // Inside the plot, once its setup is done.
    void Store() const
    {
        const ImVec2 plot_size = ImPlot::GetPlotSize();
        storage->SetFloat(storage_id, is_horizontal_length ? plot_size.x : plot_size.y);
    }

private:
    ImGuiStorage* storage;
    ImGuiID storage_id;
    bool is_horizontal_length;
};
}

void DrawChart(const chart::ChartSpec& spec, const chart::Theme& theme, ImVec2 size, bool fit_axes)
{
    if (!spec.subtitle.empty())
        ImGui::TextDisabled("%s", spec.subtitle.c_str());

    if (fit_axes)
        ImPlot::SetNextAxesToFit();
    const std::string plot_id = spec.title + "##chart";
    const PlotLengthMemory plot_length_memory(plot_id, spec.horizontal_bars);
    const float plot_length = plot_length_memory.Recall();
    if (!ImPlot::BeginPlot(plot_id.c_str(), size, ChoosePlotFlags(spec)))
        return;

    SetupAxes(spec, fit_axes, plot_length);
    SetupLegend(spec.legend_position);
    DrawHoveredBar(spec, theme); // under the bars
    DrawSeries(spec, theme);
    DrawHoveredMarker(spec, theme); // over the lines
    plot_length_memory.Store();
    ImPlot::EndPlot();
}
}
