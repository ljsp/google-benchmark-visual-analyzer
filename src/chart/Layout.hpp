#pragma once

#include "chart/ChartSpec.hpp"
#include "chart/TextMetrics.hpp"
#include "chart/Theme.hpp"
#include "chart/Ticks.hpp"

#include <optional>
#include <string>
#include <vector>

namespace gbva::chart
{
struct Rect
{
    double left = 0.0;
    double top = 0.0;
    double width = 0.0;
    double height = 0.0;

    double Right() const;
    double Bottom() const;
};

// Maps axis values to pixels, linearly or logarithmically.
struct AxisMap
{
    ValueRange range;
    AxisScale scale = AxisScale::Linear;
    double pixel_start = 0.0; // pixel of range.minimum
    double pixel_end = 0.0;   // pixel of range.maximum

    double ToPixel(double value) const;
};

// The bottom or the left axis as drawn; with horizontal bars the value axis is at the bottom.
struct DrawnAxis
{
    AxisMap map;
    std::vector<Tick> ticks;
    std::string title;
    bool is_categorical = false;
};

struct LegendEntry
{
    std::string name;
    int color_index = 0;
    ColorRole color_role = ColorRole::Palette;
    SeriesKind kind = SeriesKind::Line;
    bool is_dashed = false;
    double swatch_left = 0.0;
    double center_y = 0.0;
};

struct ChartLayout
{
    double width = 0.0;
    double height = 0.0;
    Rect plot_area;
    double title_baseline = 0.0;
    double subtitle_baseline = 0.0;
    DrawnAxis bottom_axis;
    DrawnAxis left_axis;
    bool rotates_bottom_labels = false; // long category names are drawn at 45 degrees
    double bottom_labels_top = 0.0;
    double bottom_title_baseline = 0.0;
    double left_labels_right = 0.0;
    double left_title_center_x = 0.0;
    std::optional<Rect> legend_box;
    std::vector<LegendEntry> legend_entries;
};

namespace layout_constants
{
constexpr double padding = 16.0;
constexpr double title_gap = 4.0;
constexpr double header_gap = 14.0;
constexpr double tick_length = 5.0;
constexpr double tick_label_gap = 4.0;
constexpr double axis_title_gap = 8.0;
constexpr double swatch_width = 18.0;
constexpr double swatch_gap = 6.0;
constexpr double legend_inner_padding = 8.0;
constexpr double legend_entry_gap = 16.0;
constexpr double legend_row_spacing = 1.35;
constexpr double rotated_label_angle_degrees = 45.0;
constexpr double value_label_gap = 4.0; // between the end of a bar and its value label
}

double LineHeight(const FontMetrics& font, double font_size);

ChartLayout ComputeLayout(const ChartSpec& spec, const Theme& theme, const FontMetrics& font, double width,
                          double height);

// The value-axis pixel bars grow from: zero, or the axis minimum on a log axis.
double BarBasePixel(const AxisMap& value_map);

// Widens a value range so that labels label_extent pixels long, past the bars at the ends they grow towards,
// stay inside an axis pixel_length pixels long. Both renderers leave room for value labels with it.
ValueRange AddValueLabelRoom(ValueRange range, AxisScale scale, double label_extent, double pixel_length);
}
