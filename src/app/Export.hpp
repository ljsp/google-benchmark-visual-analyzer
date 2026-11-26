#pragma once

#include "app/AppState.hpp"
#include "cli/ChartEntry.hpp"

#include <filesystem>
#include <vector>

namespace gbva::app
{
chart::SvgOptions MakeSvgOptions(const ExportSettings& settings);

// The current view as a batch config entry, with paths relative to the config's directory.
cli::ChartEntry DescribeView(const std::vector<std::filesystem::path>& inputs, const chart::ChartRequest& request,
                             const std::filesystem::path& config_directory);
cli::ChartEntry DescribeExportSettings(const ExportSettings& settings);

// These ask for a file name, so they run between frames.
void ExportActiveChart(AppState& state);
void SaveViewToConfig(AppState& state);
void OpenLastExport(AppState& state);
}
