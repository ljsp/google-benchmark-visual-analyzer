#pragma once

#include "cli/ChartEntry.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace gbva::cli
{
// The file read by "gbva batch": {"defaults": {...}, "charts": [{...}, ...]}, see README.md for the keys.
struct BatchConfig
{
    ChartEntry defaults;
    std::vector<ChartEntry> charts;
};

// Unknown keys are errors, so a typo never silently falls back to a default.
Expected<BatchConfig, std::string> ParseBatchConfig(std::string_view json_text);
std::string WriteBatchConfig(const BatchConfig& config);

// Adds a chart to a config file, creating the file with the given defaults when it does not exist.
Expected<void, std::string> AppendChartToConfig(const std::filesystem::path& config_path, const ChartEntry& chart,
                                                const ChartEntry& defaults_for_new_file);
}
