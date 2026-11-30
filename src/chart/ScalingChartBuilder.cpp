#include "chart/BuilderSupport.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include <utility>

namespace gbva::chart
{
namespace
{
constexpr std::size_t fit_sample_count = 64;

using ComplexityFunction = double (*)(double);

// The complexity curves Google Benchmark fits, with its own big_o strings; lgN is log base 2.
std::optional<ComplexityFunction> FindComplexityFunction(std::string_view notation)
{
    if (notation == "(1)")
        return [](double /*input_size*/) { return 1.0; };
    if (notation == "N")
        return [](double input_size) { return input_size; };
    if (notation == "lgN")
        return [](double input_size) { return std::log2(input_size); };
    if (notation == "NlgN")
        return [](double input_size) { return input_size * std::log2(input_size); };
    if (notation == "N^2")
        return [](double input_size) { return input_size * input_size; };
    if (notation == "N^3")
        return [](double input_size) { return input_size * input_size * input_size; };
    return std::nullopt; // f(N) from a user lambda cannot be evaluated here
}

const BenchmarkRun* FindBigORun(const BenchmarkFile& file, std::string_view series_key)
{
    const auto big_o_run = std::ranges::find_if(
        file.runs, [series_key](const BenchmarkRun& run)
        { return run.run_type == RunType::Aggregate && run.aggregate_name == "BigO" && run.run_name == series_key; });
    return big_o_run == file.runs.end() ? nullptr : &*big_o_run;
}

std::vector<double> SampleRange(double minimum, double maximum, bool is_geometric)
{
    std::vector<double> samples;
    for (std::size_t i = 0; i < fit_sample_count; ++i)
    {
        const double fraction = static_cast<double>(i) / static_cast<double>(fit_sample_count - 1);
        samples.push_back(is_geometric ? minimum * std::pow(maximum / minimum, fraction)
                                       : minimum + (maximum - minimum) * fraction);
    }
    return samples;
}

std::optional<Series> MakeFitSeries(const BenchmarkFile& file, const Series& data_series, const ChartRequest& request,
                                    double divisor)
{
    const BenchmarkRun* big_o_run = FindBigORun(file, data_series.name);
    if (big_o_run == nullptr || data_series.points.size() < 2)
        return std::nullopt;
    const std::optional<ComplexityFunction> complexity_function = FindComplexityFunction(big_o_run->big_o_notation);
    if (!complexity_function)
        return std::nullopt;

    const bool is_real_time = request.query.metric.kind == MetricKind::RealTime;
    const double coefficient =
        is_real_time ? big_o_run->big_o_real_coefficient_nanoseconds : big_o_run->big_o_cpu_coefficient_nanoseconds;
    const double minimum_x = data_series.points.front().x;
    const double maximum_x = data_series.points.back().x;
    const bool is_geometric = request.options.x_scale != AxisScale::Linear && minimum_x > 0.0;

    Series fit_series;
    fit_series.name = std::format("{} fit O({})", data_series.name, big_o_run->big_o_notation);
    fit_series.kind = SeriesKind::Line;
    fit_series.is_dashed = true;
    fit_series.color_index = data_series.color_index;
    for (const double x : SampleRange(minimum_x, maximum_x, is_geometric))
    {
        Point fit_point;
        fit_point.x = x;
        fit_point.y = coefficient * (*complexity_function)(x) / divisor;
        fit_series.points.push_back(std::move(fit_point));
    }
    return fit_series;
}

Point MakeScalingPoint(const BenchmarkFile& file, const BenchmarkRun& run, double x, const ChartRequest& request,
                       double divisor)
{
    Point point;
    point.x = x;
    point.y = MetricValue(run, request.query.metric).value_or(0.0) / divisor;
    point.benchmark_name = run.name;
    point.details = detail::DescribeRunDetails(file, run, request.query.metric);
    if (!request.options.show_error_bars)
        return point;
    const std::optional<double> standard_deviation = FindStandardDeviation(file, run, request.query.metric);
    if (standard_deviation)
    {
        point.error_low = *standard_deviation / divisor;
        point.error_high = point.error_low;
    }
    return point;
}

void AddDataSeries(const BenchmarkFile& file, std::span<const BenchmarkRun* const> runs, const ChartRequest& request,
                   double divisor, ChartSpec& spec)
{
    const std::size_t argument_index = request.options.argument_index;
    for (const BenchmarkRun* run : runs)
    {
        const std::optional<double> x = ArgumentValue(*run, argument_index);
        if (!x)
            continue;
        const std::string series_key = detail::SeriesKeyWithoutArgument(*run, argument_index);
        auto series = std::ranges::find(spec.series, series_key, &Series::name);
        if (series == spec.series.end())
        {
            spec.series.push_back({series_key, SeriesKind::LineWithMarkers, {}, static_cast<int>(spec.series.size())});
            series = std::prev(spec.series.end());
        }
        series->points.push_back(MakeScalingPoint(file, *run, *x, request, divisor));
    }
    for (Series& series : spec.series)
    {
        std::ranges::sort(series.points, {}, &Point::x);
    }
}

void AddFitSeries(const BenchmarkFile& file, const ChartRequest& request, double divisor, ChartSpec& spec)
{
    if (!request.options.show_big_o || !IsTimeMetric(request.query.metric))
        return;
    const std::size_t data_series_count = spec.series.size();
    for (std::size_t i = 0; i < data_series_count; ++i)
    {
        std::optional<Series> fit_series = MakeFitSeries(file, spec.series[i], request, divisor);
        if (fit_series)
            spec.series.push_back(std::move(*fit_series));
    }
}
}

Expected<ChartSpec, std::string> BuildScalingChart(const BenchmarkFile& file, const ChartRequest& request)
{
    const Expected<detail::RunList, std::string> runs = detail::SelectChartRuns(file, request.query);
    if (!runs)
        return Unexpected(runs.error());

    const detail::ValueScale value_scale =
        detail::ChooseValueScale(request.query.metric, detail::LargestMetricValue(*runs, request.query.metric));
    ChartSpec spec;
    AddDataSeries(file, *runs, request, value_scale.divisor, spec);
    if (spec.series.empty())
        return Unexpected(std::format("No selected run has a numeric argument {}.", request.options.argument_index));
    AddFitSeries(file, request, value_scale.divisor, spec);

    spec.x_axis.title = detail::DescribeArgument(*runs, request.options.argument_index);
    spec.x_axis.scale = request.options.x_scale;
    spec.y_axis.title = value_scale.title;
    spec.y_axis.unit = value_scale.unit;
    spec.y_axis.scale = request.options.y_scale;
    spec.title = std::format("{} by {}", value_scale.title, spec.x_axis.title);
    spec.subtitle = detail::DescribeContext(file, *runs);
    detail::ApplyTitles(request.options, spec);
    return spec;
}
}
