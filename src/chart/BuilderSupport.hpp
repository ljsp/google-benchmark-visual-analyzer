#pragma once

#include "chart/Builders.hpp"

#include <span>
#include <string>
#include <vector>

// Helpers shared by the chart builders; not part of the library interface.
namespace gbva::chart::detail
{
// The unit the values of an axis are divided into, and the axis title.
struct ValueScale
{
    double divisor = 1.0;
    std::string unit;
    std::string title;
};

using RunList = std::vector<const BenchmarkRun*>;

ValueScale ChooseValueScale(const Metric& metric, double largest_value);
double LargestMetricValue(std::span<const BenchmarkRun* const> runs, const Metric& metric);

// Runs selected by the query, or an error when none matches.
Expected<RunList, std::string> SelectChartRuns(const BenchmarkFile& file, const Query& query);

// The run name without one of its arguments: runs that differ only in that argument share this key.
std::string SeriesKeyWithoutArgument(const BenchmarkRun& run, std::size_t argument_index);
std::string ArgumentText(const Argument& argument);
std::string DescribeArgument(std::span<const BenchmarkRun* const> runs, std::size_t argument_index);

// "Release build, 20 CPUs, mean of 5 repetitions".
std::string DescribeContext(const BenchmarkFile& file, std::span<const BenchmarkRun* const> runs);

// Applies the user's titles and the legend rule (no legend for a single series).
void ApplyTitles(const ChartOptions& options, ChartSpec& spec);

// What the details of a bar list about its run: the charted metric first, then the other measurements,
// how the run was repeated, and its label.
std::vector<Detail> DescribeRunDetails(const BenchmarkFile& file, const BenchmarkRun& run, const Metric& metric);
}
