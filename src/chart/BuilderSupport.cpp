#include "chart/BuilderSupport.hpp"

#include "core/Units.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>

namespace gbva::chart::detail
{
namespace
{
std::string DescribeMeasurement(const BenchmarkFile& file, const BenchmarkRun& run, const Metric& metric, double value)
{
    std::string text = FormatMetricValue(metric, value);
    const std::optional<double> standard_deviation = FindStandardDeviation(file, run, metric);
    if (standard_deviation)
        text += " ± " + FormatMetricValue(metric, *standard_deviation);
    return text;
}

void AddOtherMeasurements(const BenchmarkRun& run, const Metric& charted_metric, std::vector<Detail>& details)
{
    std::vector<Metric> metrics = {ParseMetric("cpu_time"), ParseMetric("real_time"), ParseMetric("bytes_per_second"),
                                   ParseMetric("items_per_second")};
    for (const auto& [counter_name, counter_value] : run.counters)
    {
        metrics.push_back({MetricKind::Counter, counter_name});
    }
    const std::string charted_key = MetricKey(charted_metric);
    for (const Metric& metric : metrics)
    {
        const std::optional<double> value = MetricValue(run, metric);
        if (value && MetricKey(metric) != charted_key)
            details.push_back({DescribeMetric(metric), FormatMetricValue(metric, *value)});
    }
}

void AddExecutionDetails(const BenchmarkRun& run, std::vector<Detail>& details)
{
    // An aggregate's iteration count is its repetition count, so it is not shown as iterations.
    if (run.run_type == RunType::Aggregate)
    {
        details.push_back({"Aggregate", std::format("{} of {} repetitions", run.aggregate_name, run.repetition_count)});
    }
    else
    {
        if (run.repetition_count > 1)
            details.push_back({"Repetition", std::format("{} of {}", run.repetition_index + 1, run.repetition_count)});
        details.push_back({"Iterations", std::to_string(run.iteration_count)});
    }
    if (run.thread_count > 1)
        details.push_back({"Threads", std::to_string(run.thread_count)});
    if (!run.label.empty())
        details.push_back({"Label", run.label});
}
}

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

std::vector<Detail> DescribeRunDetails(const BenchmarkFile& file, const BenchmarkRun& run, const Metric& metric)
{
    std::vector<Detail> details;
    const std::optional<double> value = MetricValue(run, metric);
    if (value)
        details.push_back({DescribeMetric(metric), DescribeMeasurement(file, run, metric, *value)});
    AddOtherMeasurements(run, metric, details);
    AddExecutionDetails(run, details);
    return details;
}
}
