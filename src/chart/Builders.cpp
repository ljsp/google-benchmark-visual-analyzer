#include "chart/Builders.hpp"

#include <array>
#include <utility>

namespace gbva::chart
{
namespace
{
template<class Value, std::size_t KeyCount>
std::optional<Value> FindValue(const std::array<std::pair<std::string_view, Value>, KeyCount>& entries,
                               std::string_view key)
{
    for (const auto& [entry_key, value] : entries)
    {
        if (entry_key == key)
            return value;
    }
    return std::nullopt;
}

template<class Value, std::size_t KeyCount>
std::string_view FindKey(const std::array<std::pair<std::string_view, Value>, KeyCount>& entries, Value value)
{
    for (const auto& [entry_key, entry_value] : entries)
    {
        if (entry_value == value)
            return entry_key;
    }
    return entries.front().first;
}

constexpr std::array<std::pair<std::string_view, ChartKind>, 4> chart_kind_keys = {{{"bar", ChartKind::Bar},
                                                                                    {"scaling", ChartKind::Scaling},
                                                                                    {"counter", ChartKind::Counter},
                                                                                    {"compare", ChartKind::Compare}}};
constexpr std::array<std::pair<std::string_view, BarGrouping>, 3> bar_grouping_keys = {
    {{"family", BarGrouping::Family}, {"argument", BarGrouping::Argument}, {"none", BarGrouping::None}}};
constexpr std::array<std::pair<std::string_view, AxisScale>, 3> axis_scale_keys = {
    {{"linear", AxisScale::Linear}, {"log2", AxisScale::Log2}, {"log10", AxisScale::Log10}}};
constexpr std::array<std::pair<std::string_view, LegendPosition>, 4> legend_position_keys = {
    {{"top-right", LegendPosition::TopRight},
     {"right", LegendPosition::Right},
     {"bottom", LegendPosition::Bottom},
     {"none", LegendPosition::None}}};
constexpr std::array<std::pair<std::string_view, CounterStyle>, 2> counter_style_keys = {
    {{"lines", CounterStyle::Lines}, {"bars", CounterStyle::Bars}}};
constexpr std::array<std::pair<std::string_view, BenchmarkOrder>, 4> benchmark_order_keys = {
    {{"file", BenchmarkOrder::File},
     {"name", BenchmarkOrder::Name},
     {"value-ascending", BenchmarkOrder::ValueAscending},
     {"value-descending", BenchmarkOrder::ValueDescending}}};
}

std::vector<std::string> ListBarBenchmarks(const ChartSpec& spec, BarGrouping grouping)
{
    if (grouping != BarGrouping::Argument)
        return spec.x_axis.categories;
    std::vector<std::string> series_names;
    for (const Series& series : spec.series)
    {
        series_names.push_back(series.name);
    }
    return series_names;
}

Expected<ChartSpec, std::string> BuildChart(const BenchmarkFile& file, const ChartRequest& request)
{
    switch (request.kind)
    {
        case ChartKind::Bar:
            return BuildBarChart(file, request);
        case ChartKind::Scaling:
            return BuildScalingChart(file, request);
        case ChartKind::Counter:
            if (request.options.counter_style == CounterStyle::Lines)
                return BuildScalingChart(file, request);
            return BuildBarChart(file, request);
        case ChartKind::Compare:
            return Unexpected(std::string("A comparison chart needs a baseline and a contender file."));
    }
    return Unexpected(std::string("Unknown chart kind."));
}

std::optional<ChartKind> ParseChartKind(std::string_view key)
{
    return FindValue(chart_kind_keys, key);
}

std::string_view ChartKindKey(ChartKind kind)
{
    return FindKey(chart_kind_keys, kind);
}

std::optional<BarGrouping> ParseBarGrouping(std::string_view key)
{
    return FindValue(bar_grouping_keys, key);
}

std::string_view BarGroupingKey(BarGrouping grouping)
{
    return FindKey(bar_grouping_keys, grouping);
}

std::optional<AxisScale> ParseAxisScale(std::string_view key)
{
    return FindValue(axis_scale_keys, key);
}

std::string_view AxisScaleKey(AxisScale scale)
{
    return FindKey(axis_scale_keys, scale);
}

std::optional<LegendPosition> ParseLegendPosition(std::string_view key)
{
    return FindValue(legend_position_keys, key);
}

std::string_view LegendPositionKey(LegendPosition position)
{
    return FindKey(legend_position_keys, position);
}

std::optional<CounterStyle> ParseCounterStyle(std::string_view key)
{
    return FindValue(counter_style_keys, key);
}

std::string_view CounterStyleKey(CounterStyle style)
{
    return FindKey(counter_style_keys, style);
}

std::optional<BenchmarkOrder> ParseBenchmarkOrder(std::string_view key)
{
    return FindValue(benchmark_order_keys, key);
}

std::string_view BenchmarkOrderKey(BenchmarkOrder order)
{
    return FindKey(benchmark_order_keys, order);
}
}
