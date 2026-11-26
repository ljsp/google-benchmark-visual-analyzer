#pragma once

#include "cli/ChartEntry.hpp"

#include <filesystem>
#include <string>

namespace gbva::cli
{
// Loads the inputs, builds the chart and writes the SVG or PNG; returns the path written.
Expected<std::filesystem::path, std::string> RunRenderJob(const RenderJob& job);
}
