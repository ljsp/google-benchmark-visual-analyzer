#include "core/Query.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <regex>

namespace gbva
{
namespace
{
std::string_view AggregateNameFor(AggregateChoice choice)
{
    switch (choice)
    {
        case AggregateChoice::Repetitions:
            return {};
        case AggregateChoice::Mean:
            return "mean";
        case AggregateChoice::Median:
            return "median";
    }
    return {};
}

std::set<std::string> FindRunNamesWithAggregate(const BenchmarkFile& file, std::string_view aggregate_name)
{
    std::set<std::string> run_names;
    for (const BenchmarkRun& run : file.runs)
    {
        if (run.run_type == RunType::Aggregate && run.aggregate_name == aggregate_name)
            run_names.insert(run.run_name);
    }
    return run_names;
}

bool MatchesAggregateChoice(const BenchmarkRun& run, std::string_view aggregate_name,
                            const std::set<std::string>& aggregated_run_names)
{
    if (!aggregate_name.empty() && aggregated_run_names.contains(run.run_name))
        return run.run_type == RunType::Aggregate && run.aggregate_name == aggregate_name;
    return run.run_type == RunType::Iteration;
}

Expected<std::regex, QueryError> CompileNameFilter(const std::string& name_filter)
{
    // std::regex reports an invalid pattern only by throwing, so the exception is caught right here.
    try
    {
        return std::regex(name_filter, std::regex::ECMAScript);
    }
    catch (const std::regex_error& error)
    {
        return Unexpected(QueryError{std::format("invalid filter \"{}\": {}", name_filter, error.what())});
    }
}

bool HasFiniteMetricValue(const BenchmarkRun& run, const Metric& metric)
{
    const std::optional<double> value = MetricValue(run, metric);
    return value.has_value() && std::isfinite(*value);
}
}

Expected<std::vector<const BenchmarkRun*>, QueryError> SelectRuns(const BenchmarkFile& file, const Query& query)
{
    const Expected<std::regex, QueryError> name_filter = CompileNameFilter(query.name_filter);
    if (!name_filter)
        return Unexpected(name_filter.error());

    const std::string_view aggregate_name = AggregateNameFor(query.aggregate_choice);
    const std::set<std::string> aggregated_run_names = FindRunNamesWithAggregate(file, aggregate_name);
    std::vector<const BenchmarkRun*> selected_runs;
    for (const BenchmarkRun& run : file.runs)
    {
        const bool is_selected = !run.skipped && MatchesAggregateChoice(run, aggregate_name, aggregated_run_names) &&
                                 !query.hidden_families.contains(run.family) &&
                                 std::regex_search(run.run_name, *name_filter) &&
                                 HasFiniteMetricValue(run, query.metric);
        if (is_selected)
            selected_runs.push_back(&run);
    }
    return selected_runs;
}

std::optional<double> MetricValue(const BenchmarkRun& run, const Metric& metric)
{
    switch (metric.kind)
    {
        case MetricKind::RealTime:
            return run.real_time_nanoseconds;
        case MetricKind::CpuTime:
            return run.cpu_time_nanoseconds;
        case MetricKind::BytesPerSecond:
            return run.bytes_per_second;
        case MetricKind::ItemsPerSecond:
            return run.items_per_second;
        case MetricKind::Counter:
        {
            const auto found = run.counters.find(metric.counter_name);
            if (found == run.counters.end())
                return std::nullopt;
            return found->second;
        }
    }
    return std::nullopt;
}

std::optional<double> FindStandardDeviation(const BenchmarkFile& file, const BenchmarkRun& run, const Metric& metric)
{
    if (run.run_type != RunType::Aggregate)
        return std::nullopt;

    const auto stddev_run = std::ranges::find_if(file.runs,
                                                 [&run](const BenchmarkRun& candidate)
                                                 {
                                                     return candidate.run_type == RunType::Aggregate &&
                                                            candidate.aggregate_name == "stddev" &&
                                                            candidate.run_name == run.run_name;
                                                 });
    if (stddev_run == file.runs.end())
        return std::nullopt;
    return MetricValue(*stddev_run, metric);
}

bool IsTimeMetric(const Metric& metric)
{
    return metric.kind == MetricKind::RealTime || metric.kind == MetricKind::CpuTime;
}

std::string DescribeMetric(const Metric& metric)
{
    switch (metric.kind)
    {
        case MetricKind::RealTime:
            return "Real time";
        case MetricKind::CpuTime:
            return "CPU time";
        case MetricKind::BytesPerSecond:
            return "Throughput";
        case MetricKind::ItemsPerSecond:
            return "Items per second";
        case MetricKind::Counter:
            return metric.counter_name;
    }
    return {};
}

std::string FormatMetricValue(const Metric& metric, double value)
{
    switch (metric.kind)
    {
        case MetricKind::RealTime:
        case MetricKind::CpuTime:
            return FormatDuration(value);
        case MetricKind::BytesPerSecond:
            return FormatByteRate(value);
        case MetricKind::ItemsPerSecond:
            return FormatDecimal(value, "items/s");
        case MetricKind::Counter:
            return FormatDecimal(value, "");
    }
    return FormatNumber(value);
}

Metric ParseMetric(std::string_view metric_key)
{
    if (metric_key == "real_time")
        return {MetricKind::RealTime, {}};
    if (metric_key == "cpu_time")
        return {MetricKind::CpuTime, {}};
    if (metric_key == "bytes_per_second")
        return {MetricKind::BytesPerSecond, {}};
    if (metric_key == "items_per_second")
        return {MetricKind::ItemsPerSecond, {}};
    return {MetricKind::Counter, std::string(metric_key)};
}

std::string MetricKey(const Metric& metric)
{
    switch (metric.kind)
    {
        case MetricKind::RealTime:
            return "real_time";
        case MetricKind::CpuTime:
            return "cpu_time";
        case MetricKind::BytesPerSecond:
            return "bytes_per_second";
        case MetricKind::ItemsPerSecond:
            return "items_per_second";
        case MetricKind::Counter:
            return metric.counter_name;
    }
    return {};
}

std::optional<AggregateChoice> ParseAggregateChoice(std::string_view choice_key)
{
    if (choice_key == "repetitions")
        return AggregateChoice::Repetitions;
    if (choice_key == "mean")
        return AggregateChoice::Mean;
    if (choice_key == "median")
        return AggregateChoice::Median;
    return std::nullopt;
}

std::string_view AggregateChoiceKey(AggregateChoice choice)
{
    switch (choice)
    {
        case AggregateChoice::Repetitions:
            return "repetitions";
        case AggregateChoice::Mean:
            return "mean";
        case AggregateChoice::Median:
            return "median";
    }
    return "mean";
}

std::vector<std::string> ListFamilies(const BenchmarkFile& file)
{
    std::vector<std::string> families;
    for (const BenchmarkRun& run : file.runs)
    {
        if (std::ranges::find(families, run.family) == families.end())
            families.push_back(run.family);
    }
    return families;
}

std::vector<std::string> ListCounterNames(const BenchmarkFile& file)
{
    std::set<std::string> counter_names;
    for (const BenchmarkRun& run : file.runs)
    {
        for (const auto& [counter_name, counter_value] : run.counters)
        {
            counter_names.insert(counter_name);
        }
    }
    return {counter_names.begin(), counter_names.end()};
}

std::size_t CountArguments(const BenchmarkFile& file)
{
    std::size_t argument_count = 0;
    for (const BenchmarkRun& run : file.runs)
    {
        argument_count = std::max(argument_count, run.arguments.size());
    }
    return argument_count;
}

std::string InstanceLabel(const BenchmarkRun& run)
{
    const bool has_suffix = run.run_name.size() > run.family.size() + 1 && run.run_name.starts_with(run.family);
    if (!has_suffix)
        return run.family;
    return run.run_name.substr(run.family.size() + 1);
}

std::optional<double> ArgumentValue(const BenchmarkRun& run, std::size_t argument_index)
{
    if (argument_index >= run.arguments.size())
        return std::nullopt;
    return run.arguments[argument_index].value;
}
}
