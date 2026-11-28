#pragma once

#include "core/Expected.hpp"
#include "core/Model.hpp"

#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace gbva
{
enum class MetricKind
{
    RealTime,
    CpuTime,
    BytesPerSecond,
    ItemsPerSecond,
    Counter
};

struct Metric
{
    MetricKind kind = MetricKind::CpuTime;
    std::string counter_name; // only for MetricKind::Counter
};

// Which runs stand for a benchmark instance that was repeated. Without repetitions, Mean and Median
// fall back to the single iteration run, so every file shows something.
enum class AggregateChoice
{
    Repetitions,
    Mean,
    Median
};

struct Query
{
    std::string name_filter;               // ECMAScript regular expression searched in run names; empty keeps all
    std::set<std::string> hidden_families; // families unchecked in the GUI
    Metric metric;
    AggregateChoice aggregate_choice = AggregateChoice::Mean;
};

struct QueryError
{
    std::string message;
};

// Runs that match the query and have a finite value for its metric, in file order. Skipped runs,
// BigO/RMS entries and aggregates other than the chosen one are left out.
Expected<std::vector<const BenchmarkRun*>, QueryError> SelectRuns(const BenchmarkFile& file, const Query& query);

std::optional<double> MetricValue(const BenchmarkRun& run, const Metric& metric);

// The value of the stddev aggregate of the same instance; empty when the run is not a mean or median aggregate.
std::optional<double> FindStandardDeviation(const BenchmarkFile& file, const BenchmarkRun& run, const Metric& metric);

bool IsTimeMetric(const Metric& metric);
std::string DescribeMetric(const Metric& metric);

// A value of the metric as MetricValue returns it, with its unit: "1.25 µs", "3.20 GiB/s", "2.34 M items/s".
std::string FormatMetricValue(const Metric& metric, double value);

// Command line and config names: "real_time", "cpu_time", "bytes_per_second", "items_per_second",
// anything else is a user counter name.
Metric ParseMetric(std::string_view metric_key);
std::string MetricKey(const Metric& metric);

std::optional<AggregateChoice> ParseAggregateChoice(std::string_view choice_key);
std::string_view AggregateChoiceKey(AggregateChoice choice);

std::vector<std::string> ListFamilies(const BenchmarkFile& file);
std::vector<std::string> ListCounterNames(const BenchmarkFile& file);
std::size_t CountArguments(const BenchmarkFile& file);

// The run name without its family, such as "1024/real_time", or the family when there is nothing else.
std::string InstanceLabel(const BenchmarkRun& run);
std::optional<double> ArgumentValue(const BenchmarkRun& run, std::size_t argument_index);
}
