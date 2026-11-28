#pragma once

#include "chart/ChartSpec.hpp"
#include "core/Expected.hpp"
#include "core/Model.hpp"
#include "core/Query.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace gbva::constants
{
constexpr double noise_threshold_percent = 5.0;
}

namespace gbva::chart
{
enum class ChartKind
{
    Bar,
    Scaling,
    Counter,
    Compare
};

// How bar charts form their categories: one per family, one per value of an argument, or one per run.
enum class BarGrouping
{
    Family,
    Argument,
    None
};

enum class CounterStyle
{
    Bars,
    Lines
};

// Everything the user can change about a chart besides the query. Empty titles are generated.
struct ChartOptions
{
    std::string title;
    std::string subtitle;
    std::string x_axis_title;
    std::string y_axis_title;
    LegendPosition legend_position = LegendPosition::TopRight;
    bool horizontal_bars = false;
    BarGrouping bar_grouping = BarGrouping::Family;
    std::size_t argument_index = 0; // x axis of scaling and line charts, categories of argument-grouped bars
    AxisScale x_scale = AxisScale::Log2;
    AxisScale y_scale = AxisScale::Linear;
    CounterStyle counter_style = CounterStyle::Lines;
    bool show_big_o = true;
    bool show_error_bars = true;
    bool show_value_labels = false;                                      // bar, counter bars and compare charts
    double noise_threshold_percent = constants::noise_threshold_percent; // compare charts

    bool operator==(const ChartOptions&) const = default;
};

struct ChartRequest
{
    ChartKind kind = ChartKind::Bar;
    Query query;
    ChartOptions options;
};

Expected<ChartSpec, std::string> BuildChart(const BenchmarkFile& file, const ChartRequest& request);
Expected<ChartSpec, std::string> BuildBarChart(const BenchmarkFile& file, const ChartRequest& request);
Expected<ChartSpec, std::string> BuildScalingChart(const BenchmarkFile& file, const ChartRequest& request);

// Percent change of each benchmark found in both files, coloured faster, slower or within the noise threshold.
Expected<ChartSpec, std::string> BuildCompareChart(const BenchmarkFile& baseline, const BenchmarkFile& contender,
                                                   const ChartRequest& request);

// Command line and config names.
std::optional<ChartKind> ParseChartKind(std::string_view key);
std::string_view ChartKindKey(ChartKind kind);
std::optional<BarGrouping> ParseBarGrouping(std::string_view key);
std::string_view BarGroupingKey(BarGrouping grouping);
std::optional<AxisScale> ParseAxisScale(std::string_view key);
std::string_view AxisScaleKey(AxisScale scale);
std::optional<LegendPosition> ParseLegendPosition(std::string_view key);
std::string_view LegendPositionKey(LegendPosition position);
std::optional<CounterStyle> ParseCounterStyle(std::string_view key);
std::string_view CounterStyleKey(CounterStyle style);
}
