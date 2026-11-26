#pragma once

#include "app/AppState.hpp"

namespace gbva::app
{
chart::SvgOptions MakeSvgOptions(const ExportSettings& settings);

// Asks for a file name and writes the chart of the active tab; runs between frames.
void ExportActiveChart(AppState& state);
void OpenLastExport(AppState& state);
}
