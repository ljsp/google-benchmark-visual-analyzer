#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace gbva::chart
{
enum class AxisScale
{
    Linear,
    Log2,
    Log10
};

struct Axis
{
    std::string title;
    std::string unit; // already applied to the values: "µs", "GiB/s", "M"
    AxisScale scale = AxisScale::Linear;
    std::vector<std::string> categories; // non-empty means a categorical axis (bar charts)
    std::optional<double> minimum;
    std::optional<double> maximum;

    bool operator==(const Axis&) const = default;
};

// One line of the information shown when the pointer is over a bar: "CPU time", "1.25 µs ± 0.02 µs".
struct Detail
{
    std::string name;
    std::string value;

    bool operator==(const Detail&) const = default;
};

struct Point
{
    double x = 0.0; // category index on a categorical axis
    double y = 0.0;
    std::optional<double> error_low;  // distance below y
    std::optional<double> error_high; // distance above y
    std::string value_label;          // written at the end of a bar when the chart shows value labels
    std::string benchmark_name;       // heads the details; bars and markers, not fitted curves
    std::vector<Detail> details;

    bool operator==(const Point&) const = default;
};

enum class SeriesKind
{
    Bars,
    Line,
    LineWithMarkers
};

// Palette colours tell series apart; the other roles carry a meaning (compare charts).
enum class ColorRole
{
    Palette,
    Faster,
    Slower,
    Unchanged
};

struct Series
{
    std::string name;
    SeriesKind kind = SeriesKind::Line;
    std::vector<Point> points;
    int color_index = 0;
    bool is_dashed = false; // fitted complexity curves
    ColorRole color_role = ColorRole::Palette;

    bool operator==(const Series&) const = default;
};

enum class LegendPosition
{
    None,
    TopRight,
    Right,
    Bottom
};

// The contract between the builders and both renderers: x is always the category or independent axis and
// y the value axis; horizontal_bars only swaps how they are drawn.
struct ChartSpec
{
    std::string title;
    std::string subtitle; // e.g. "Release build, 16 CPUs, median of 10 repetitions"
    Axis x_axis;
    Axis y_axis;
    std::vector<Series> series;
    bool horizontal_bars = false;
    bool bars_share_slot = false; // each category has one bar, whichever series holds it (compare charts)
    bool shows_value_labels = false;
    LegendPosition legend_position = LegendPosition::TopRight;

    bool operator==(const ChartSpec&) const = default;
};

// Position of one bar inside its category, in category units, shared by both renderers.
struct BarSlot
{
    double offset = 0.0;
    double width = 0.0;
};

BarSlot ComputeBarSlot(std::size_t bar_series_index, std::size_t bar_series_count);
std::size_t CountBarSeries(const ChartSpec& spec);

// The slot of the n-th bar series of a chart, taking bars_share_slot into account.
BarSlot BarSlotForSeries(const ChartSpec& spec, std::size_t bar_series_index);

// The bar whose slot contains a position on the category axis, wherever the pointer is along the value axis,
// so that short bars are as easy to point at as long ones.
struct BarHit
{
    const Point* point = nullptr;
    double center = 0.0; // on the category axis
    double width = 0.0;
};

std::optional<BarHit> FindBarAt(const ChartSpec& spec, double category_position);

struct PixelPosition
{
    double x = 0.0;
    double y = 0.0;
};

// Where a renderer draws a point, so that hovering is measured in pixels whatever the axis scales.
using PixelMapping = std::function<PixelPosition(const Point&)>;

// The marker of a line series nearest to the pointer, or null when none lies within max_distance pixels.
// Fitted curves have no markers and are never found.
const Point* FindMarkerNear(const ChartSpec& spec, PixelPosition pointer, double max_distance,
                            const PixelMapping& to_pixel);

// Where a value label starts: past the error bar when there is one, on the side the bar grows towards.
double ValueLabelAnchor(const Point& point);

// "CPU time (µs)", or the title alone when there is no unit.
std::string AxisLabel(const Axis& axis);
}
