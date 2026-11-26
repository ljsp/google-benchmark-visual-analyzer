#include "chart/BuilderSupport.hpp"

#include "core/Units.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>

namespace gbva::chart::detail
{
ValueScale ChooseValueScale(const Metric& metric, double largest_value)
{
    const std::string metric_description = DescribeMetric(metric);
    switch (metric.kind)
    {
        case MetricKind::RealTime:
        case MetricKind::CpuTime:
        {
            const TimeUnit unit = ChooseTimeUnit(largest_value);
            return {NanosecondsPerUnit(unit), std::string(TimeUnitSymbol(unit)), metric_description};
        }
        case MetricKind::BytesPerSecond:
        {
            const ScaledUnit unit = ChooseByteRateUnit(largest_value);
            return {unit.divisor, unit.symbol, metric_description};
        }
        case MetricKind::ItemsPerSecond:
        {
            const ScaledUnit unit = ChooseDecimalUnit(largest_value, "items/s");
            return {unit.divisor, unit.symbol, metric_description};
        }
        case MetricKind::Counter:
        {
            const ScaledUnit unit = ChooseDecimalUnit(largest_value, "");
            return {unit.divisor, unit.symbol, metric_description};
        }
    }
    return {1.0, {}, metric_description};
}

double LargestMetricValue(std::span<const BenchmarkRun* const> runs, const Metric& metric)
{
    double largest_value = 0.0;
    for (const BenchmarkRun* run : runs)
    {
        largest_value = std::max(largest_value, std::abs(MetricValue(*run, metric).value_or(0.0)));
    }
    return largest_value;
}

Expected<RunList, std::string> SelectChartRuns(const BenchmarkFile& file, const Query& query)
{
    Expected<RunList, QueryError> selected_runs = SelectRuns(file, query);
    if (!selected_runs)
        return Unexpected(selected_runs.error().message);
    if (selected_runs->empty())
    {
        return Unexpected(
            std::format("No run matches the query and has a value for {}.", DescribeMetric(query.metric)));
    }
    return std::move(*selected_runs);
}

std::string ArgumentText(const Argument& argument)
{
    return argument.name.empty() ? argument.raw_text : argument.name + ":" + argument.raw_text;
}

std::string SeriesKeyWithoutArgument(const BenchmarkRun& run, std::size_t argument_index)
{
    std::string series_key = run.family;
    for (std::size_t i = 0; i < run.arguments.size(); ++i)
    {
        if (i != argument_index)
            series_key += "/" + ArgumentText(run.arguments[i]);
    }
    for (const NameModifier& modifier : run.modifiers)
    {
        series_key += "/" + (modifier.value.empty() ? modifier.key : modifier.key + ":" + modifier.value);
    }
    return series_key;
}

std::string DescribeArgument(std::span<const BenchmarkRun* const> runs, std::size_t argument_index)
{
    for (const BenchmarkRun* run : runs)
    {
        if (argument_index < run->arguments.size() && !run->arguments[argument_index].name.empty())
            return run->arguments[argument_index].name;
    }
    // Google Benchmark's complexity support calls the first argument N.
    return argument_index == 0 ? std::string("N") : std::format("Argument {}", argument_index);
}

std::string DescribeContext(const BenchmarkFile& file, std::span<const BenchmarkRun* const> runs)
{
    std::vector<std::string> parts;
    const std::string& build_type = file.context.library_build_type;
    if (!build_type.empty())
    {
        const auto capital_letter = static_cast<char>(std::toupper(static_cast<unsigned char>(build_type.front())));
        parts.push_back(std::format("{}{} build", capital_letter, build_type.substr(1)));
    }
    if (file.context.cpu_count > 0)
        parts.push_back(std::format("{} CPUs", file.context.cpu_count));

    const auto aggregate_run =
        std::ranges::find(runs, RunType::Aggregate, [](const BenchmarkRun* run) { return run->run_type; });
    if (aggregate_run != runs.end())
    {
        const BenchmarkRun& aggregate = **aggregate_run;
        parts.push_back(std::format("{} of {} repetitions", aggregate.aggregate_name, aggregate.repetition_count));
    }

    std::string description;
    for (const std::string& part : parts)
    {
        description += description.empty() ? part : ", " + part;
    }
    return description;
}

void ApplyTitles(const ChartOptions& options, ChartSpec& spec)
{
    if (!options.title.empty())
        spec.title = options.title;
    if (!options.subtitle.empty())
        spec.subtitle = options.subtitle;
    if (!options.x_axis_title.empty())
        spec.x_axis.title = options.x_axis_title;
    if (!options.y_axis_title.empty())
        spec.y_axis.title = options.y_axis_title;
    spec.legend_position = spec.series.size() > 1 ? options.legend_position : LegendPosition::None;
}
}
