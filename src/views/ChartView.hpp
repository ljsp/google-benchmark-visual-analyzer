#pragma once

#include "chart/ChartSpec.hpp"
#include "chart/Theme.hpp"

#include <imgui.h>

namespace gbva::views
{
// Draws a ChartSpec with ImPlot in the current ImGui window, in the same colours as the SVG writer.
// A size of (-1, -1) fills the remaining space; fit_axes refits the view after the chart changed.
void DrawChart(const chart::ChartSpec& spec, const chart::Theme& theme, ImVec2 size, bool fit_axes);
}
