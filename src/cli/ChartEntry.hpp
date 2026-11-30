#pragma once

#include "chart/Builders.hpp"
#include "chart/SvgWriter.hpp"
#include "core/Expected.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace gbva::cli
{
// One chart as written on the command line or in a batch config entry, before validation.
// An empty field takes its default; the names match the batch config keys.
struct ChartEntry
{
    std::vector<std::string> inputs;
    std::optional<std::string> view;
    std::optional<std::string> filter;
    std::optional<std::string> metric;
    std::optional<std::string> aggregate;
    std::optional<int> x_argument;
    std::optional<std::string> group_by;
    std::optional<std::string> x_scale;
    std::optional<std::string> y_scale;
    std::optional<std::string> legend;
    std::optional<std::string> style;
    std::optional<std::string> order;         // bars: "file", "name", "value-ascending" or "value-descending"
    std::vector<std::string> benchmark_order; // bars: these benchmarks first, in this order
    std::optional<bool> horizontal;
    std::optional<bool> big_o;
    std::optional<bool> error_bars;
    std::optional<bool> value_labels;
    std::optional<double> threshold;
    std::vector<std::string> hidden_families;
    std::optional<std::string> title;
    std::optional<std::string> subtitle;
    std::optional<std::string> x_title;
    std::optional<std::string> y_title;
    std::optional<int> width;
    std::optional<int> height;
    std::optional<std::string> theme;
    std::optional<std::string> background; // "transparent" or "opaque"
    std::optional<std::string> text_as;    // "text" or "paths"
    std::optional<bool> tooltips;          // SVG: the details of each bar and marker when pointed at
    std::optional<double> scale;           // PNG pixels per SVG pixel
    std::optional<std::string> out;

    bool operator==(const ChartEntry&) const = default;
};

// A validated chart to render; the output extension (.svg or .png) picks the format.
struct RenderJob
{
    std::vector<std::filesystem::path> inputs;
    chart::ChartRequest request;
    chart::SvgOptions image_options;
    double pixel_scale = 1.0;
    std::filesystem::path output_path;
};

// Fields set in entry win over those in defaults.
ChartEntry MergeEntries(const ChartEntry& defaults, const ChartEntry& entry);

// Checks every option; relative paths are resolved against base_directory.
Expected<RenderJob, std::string> MakeRenderJob(const ChartEntry& entry, const std::filesystem::path& base_directory);

// "800x450" into width and height.
Expected<std::pair<int, int>, std::string> ParseImageSize(std::string_view size_text);
}
