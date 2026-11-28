#pragma once

#include "chart/ChartSpec.hpp"
#include "chart/Theme.hpp"

#include <imgui.h>

namespace gbva::constants
{
// Frames that fit the axes after a chart changed. The room for value labels is a share of the plot length, which
// is measured while drawing: the second frame uses the length the first one measured.
constexpr int chart_fit_frame_count = 2;
}

namespace gbva::views
{
// Draws a ChartSpec with ImPlot in the current ImGui window, in the same colours as the SVG writer.
// A size of (-1, -1) fills the remaining space; fit_axes refits the view, for chart_fit_frame_count frames
// after the chart changed. The details of the bar or the marker under the pointer show in a tooltip.
void DrawChart(const chart::ChartSpec& spec, const chart::Theme& theme, ImVec2 size, bool fit_axes);
}
