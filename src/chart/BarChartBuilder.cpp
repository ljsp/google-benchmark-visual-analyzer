#include "chart/BuilderSupport.hpp"

#include "core/NameParser.hpp"

#include <algorithm>
#include <format>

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
    const std::vector<std::string> series_names = UniqueInOrder(cells, &BarCell::series_name);
    for (std::size_t i = 0; i < series_names.size(); ++i)
    {
        Series& series = spec.series.emplace_back();
        series.name = series_names[i].empty() ? value_scale.title : series_names[i];
        series.kind = SeriesKind::Bars;
        series.color_index = static_cast<int>(i);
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
    spec.x_axis.categories = UniqueInOrder(cells, &BarCell::category);
    if (request.options.bar_grouping == BarGrouping::Argument)
        SortNumericCategories(spec.x_axis.categories);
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
