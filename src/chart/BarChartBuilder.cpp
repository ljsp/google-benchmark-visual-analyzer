#include "chart/BuilderSupport.hpp"

#include "core/NameParser.hpp"

#include <algorithm>
#include <format>
#include <map>
#include <string_view>
#include <utility>

namespace gbva::chart
{
namespace
{
struct BarCell
{
    std::string category;
    std::string series_name; // empty when every run of a category is alone in it
    const BenchmarkRun* run = nullptr;
};

std::optional<BarCell> AssignBarCell(const BenchmarkRun& run, const ChartOptions& options)
{
    switch (options.bar_grouping)
    {
        case BarGrouping::Family:
        {
            std::string instance_label = InstanceLabel(run);
            if (instance_label == run.family)
                instance_label.clear();
            return BarCell{run.family, std::move(instance_label), &run};
        }
        case BarGrouping::Argument:
            if (options.argument_index >= run.arguments.size())
                return std::nullopt;
            return BarCell{run.arguments[options.argument_index].raw_text,
                           detail::SeriesKeyWithoutArgument(run, options.argument_index), &run};
        case BarGrouping::None:
            return BarCell{run.run_name, std::string(), &run};
    }
    return std::nullopt;
}

std::vector<std::string> UniqueInOrder(const std::vector<BarCell>& cells, std::string BarCell::* member)
{
    std::vector<std::string> unique_values;
    for (const BarCell& cell : cells)
    {
        if (std::ranges::find(unique_values, cell.*member) == unique_values.end())
            unique_values.push_back(cell.*member);
    }
    return unique_values;
}

// Argument values are numbers in most files: order them by value rather than by first appearance.
void SortNumericCategories(std::vector<std::string>& categories)
{
    const auto is_number = [](const std::string& category) { return ParseNumber(category).has_value(); };
    if (std::ranges::all_of(categories, is_number))
        std::ranges::sort(categories, {}, [](const std::string& category) { return *ParseNumber(category); });
}

std::size_t IndexOf(const std::vector<std::string>& values, const std::string& value)
{
    return static_cast<std::size_t>(std::ranges::find(values, value) - values.begin());
}

bool IsDigit(char character)
{
    return character >= '0' && character <= '9';
}

// The number starting at position, without its leading zeros; moves position past its digits.
std::string_view TakeNumber(std::string_view text, std::size_t& position)
{
    const std::size_t start_position = position;
    while (position < text.size() && IsDigit(text[position]))
    {
        ++position;
    }
    const std::string_view digits = text.substr(start_position, position - start_position);
    const std::size_t first_significant_digit = digits.find_first_not_of('0');
    return first_significant_digit == std::string_view::npos ? std::string_view()
                                                             : digits.substr(first_significant_digit);
}

// Compares names with the numbers in them compared by value, so that "BM_A/64" comes before "BM_A/256".
bool NaturalLess(std::string_view left, std::string_view right)
{
    std::size_t left_position = 0;
    std::size_t right_position = 0;
    while (left_position < left.size() && right_position < right.size())
    {
        if (IsDigit(left[left_position]) && IsDigit(right[right_position]))
        {
            const std::string_view left_number = TakeNumber(left, left_position);
            const std::string_view right_number = TakeNumber(right, right_position);
            // Without leading zeros, the longer number is the larger one.
            if (left_number.size() != right_number.size())
                return left_number.size() < right_number.size();
            if (left_number != right_number)
                return left_number < right_number;
            continue;
        }
        if (left[left_position] != right[right_position])
            return left[left_position] < right[right_position];
        ++left_position;
        ++right_position;
    }
    return left.size() - left_position < right.size() - right_position;
}

using BenchmarkMember = std::string BarCell::*;

// The mean value of the bars of one benchmark, so that a benchmark with several bars still has one rank.
double MeanValue(const std::vector<BarCell>& cells, BenchmarkMember benchmark_member, const std::string& benchmark,
                 const Metric& metric)
{
    double value_total = 0.0;
    std::size_t bar_count = 0;
    for (const BarCell& cell : cells)
    {
        if (cell.*benchmark_member != benchmark)
            continue;
        value_total += MetricValue(*cell.run, metric).value_or(0.0);
        ++bar_count;
    }
    return bar_count == 0 ? 0.0 : value_total / static_cast<double>(bar_count);
}

void SortByValue(std::vector<std::string>& benchmarks, const std::vector<BarCell>& cells,
                 BenchmarkMember benchmark_member, const ChartRequest& request)
{
    std::map<std::string, double> mean_values;
    for (const std::string& benchmark : benchmarks)
    {
        mean_values[benchmark] = MeanValue(cells, benchmark_member, benchmark, request.query.metric);
    }
    const bool is_descending = request.options.benchmark_order == BenchmarkOrder::ValueDescending;
    std::ranges::stable_sort(benchmarks,
                             [&mean_values, is_descending](const std::string& left, const std::string& right)
                             {
                                 const double left_value = mean_values.at(left);
                                 const double right_value = mean_values.at(right);
                                 return is_descending ? left_value > right_value : left_value < right_value;
                             });
}

// The benchmarks the user listed come first, in that order; the others keep their sorted order.
void MoveListedBenchmarksFirst(std::vector<std::string>& benchmarks, const std::vector<std::string>& listed_benchmarks)
{
    std::vector<std::string> ordered_benchmarks;
    for (const std::string& listed_benchmark : listed_benchmarks)
    {
        const bool is_charted = std::ranges::find(benchmarks, listed_benchmark) != benchmarks.end();
        if (is_charted && std::ranges::find(ordered_benchmarks, listed_benchmark) == ordered_benchmarks.end())
            ordered_benchmarks.push_back(listed_benchmark);
    }
    for (const std::string& benchmark : benchmarks)
    {
        if (std::ranges::find(ordered_benchmarks, benchmark) == ordered_benchmarks.end())
            ordered_benchmarks.push_back(benchmark);
    }
    benchmarks = std::move(ordered_benchmarks);
}

std::vector<std::string> OrderBenchmarks(const std::vector<BarCell>& cells, BenchmarkMember benchmark_member,
                                         const ChartRequest& request)
{
    std::vector<std::string> benchmarks = UniqueInOrder(cells, benchmark_member);
    switch (request.options.benchmark_order)
    {
        case BenchmarkOrder::File:
            break;
        case BenchmarkOrder::Name:
            std::ranges::stable_sort(benchmarks, NaturalLess);
            break;
        case BenchmarkOrder::ValueAscending:
        case BenchmarkOrder::ValueDescending:
            SortByValue(benchmarks, cells, benchmark_member, request);
            break;
    }
    MoveListedBenchmarksFirst(benchmarks, request.options.custom_benchmark_order);
    return benchmarks;
}

// Grouped by argument, the categories are argument values in numeric order and the benchmarks are the series;
// otherwise the benchmarks are the categories.
std::vector<std::string> OrderCategories(const std::vector<BarCell>& cells, const ChartRequest& request)
{
    if (request.options.bar_grouping != BarGrouping::Argument)
        return OrderBenchmarks(cells, &BarCell::category, request);
    std::vector<std::string> categories = UniqueInOrder(cells, &BarCell::category);
    SortNumericCategories(categories);
    return categories;
}

Point MakeBarPoint(const BenchmarkFile& file, const BarCell& cell, std::size_t category_index,
                   const ChartRequest& request, double divisor)
{
    Point point;
    point.x = static_cast<double>(category_index);
    point.y = MetricValue(*cell.run, request.query.metric).value_or(0.0) / divisor;
    point.value_label = FormatNumber(point.y);
    point.benchmark_name = cell.run->name;
    point.details = detail::DescribeRunDetails(file, *cell.run, request.query.metric);
    if (!request.options.show_error_bars)
        return point;
    const std::optional<double> standard_deviation = FindStandardDeviation(file, *cell.run, request.query.metric);
    if (standard_deviation)
    {
        point.error_low = *standard_deviation / divisor;
        point.error_high = point.error_low;
    }
    return point;
}

std::vector<BarCell> AssignBarCells(std::span<const BenchmarkRun* const> runs, const ChartOptions& options)
{
    std::vector<BarCell> cells;
    for (const BenchmarkRun* run : runs)
    {
        std::optional<BarCell> cell = AssignBarCell(*run, options);
        if (cell)
            cells.push_back(std::move(*cell));
    }
    return cells;
}

void AddBarSeries(const BenchmarkFile& file, const std::vector<BarCell>& cells, const ChartRequest& request,
                  const detail::ValueScale& value_scale, ChartSpec& spec)
{
    // Colours follow the file order, so that a benchmark keeps its colour wherever it is moved.
    const std::vector<std::string> series_in_file_order = UniqueInOrder(cells, &BarCell::series_name);
    const std::vector<std::string> series_names = request.options.bar_grouping == BarGrouping::Argument
                                                      ? OrderBenchmarks(cells, &BarCell::series_name, request)
                                                      : series_in_file_order;
    for (const std::string& series_name : series_names)
    {
        Series& series = spec.series.emplace_back();
        series.name = series_name.empty() ? value_scale.title : series_name;
        series.kind = SeriesKind::Bars;
        series.color_index = static_cast<int>(IndexOf(series_in_file_order, series_name));
    }
    for (const BarCell& cell : cells)
    {
        const std::size_t category_index = IndexOf(spec.x_axis.categories, cell.category);
        Series& series = spec.series[IndexOf(series_names, cell.series_name)];
        series.points.push_back(MakeBarPoint(file, cell, category_index, request, value_scale.divisor));
    }
    for (Series& series : spec.series)
    {
        std::ranges::sort(series.points, {}, &Point::x);
    }
}

std::string DescribeCategories(std::span<const BenchmarkRun* const> runs, const ChartOptions& options)
{
    switch (options.bar_grouping)
    {
        case BarGrouping::Family:
            return "Benchmark";
        case BarGrouping::Argument:
            return detail::DescribeArgument(runs, options.argument_index);
        case BarGrouping::None:
            return "Run";
    }
    return {};
}
}

Expected<ChartSpec, std::string> BuildBarChart(const BenchmarkFile& file, const ChartRequest& request)
{
    const Expected<detail::RunList, std::string> runs = detail::SelectChartRuns(file, request.query);
    if (!runs)
        return Unexpected(runs.error());
    const std::vector<BarCell> cells = AssignBarCells(*runs, request.options);
    if (cells.empty())
        return Unexpected(std::format("No selected run has argument {}.", request.options.argument_index));

    ChartSpec spec;
    spec.x_axis.categories = OrderCategories(cells, request);
    spec.x_axis.title = DescribeCategories(*runs, request.options);

    const detail::ValueScale value_scale =
        detail::ChooseValueScale(request.query.metric, detail::LargestMetricValue(*runs, request.query.metric));
    spec.y_axis.title = value_scale.title;
    spec.y_axis.unit = value_scale.unit;
    spec.y_axis.scale = request.options.y_scale;
    AddBarSeries(file, cells, request, value_scale, spec);

    spec.horizontal_bars = request.options.horizontal_bars;
    spec.shows_value_labels = request.options.show_value_labels;
    spec.title = std::format("{} by {}", value_scale.title, spec.x_axis.title);
    spec.subtitle = detail::DescribeContext(file, *runs);
    detail::ApplyTitles(request.options, spec);
    return spec;
}
}
