#include "TestSupport.hpp"

#include "chart/Builders.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

namespace gbva::tests
{
namespace
{
chart::ChartRequest MakeRequest(chart::ChartKind kind, std::string_view metric_key, std::string name_filter = {})
{
    chart::ChartRequest request;
    request.kind = kind;
    request.query.metric = ParseMetric(metric_key);
    request.query.name_filter = std::move(name_filter);
    return request;
}

std::size_t CountDashedSeries(const chart::ChartSpec& spec)
{
    return static_cast<std::size_t>(std::ranges::count(spec.series, true, &chart::Series::is_dashed));
}

const chart::Detail* FindDetail(const chart::Point& point, std::string_view name)
{
    const auto found = std::ranges::find(point.details, name, &chart::Detail::name);
    return found == point.details.end() ? nullptr : &*found;
}

TEST(ChartBuilderTest, DescribesTheAggregateUnderEachBar)
{
    const BenchmarkFile file = LoadFixture("repetitions.json");
    const auto spec = chart::BuildChart(file, MakeRequest(chart::ChartKind::Bar, "cpu_time", "BM_VectorAccumulate"));
    ASSERT_TRUE(spec.has_value()) << spec.error();
    ASSERT_FALSE(spec->series.empty());
    ASSERT_FALSE(spec->series.front().points.empty());
    const chart::Point& point = spec->series.front().points.front();
    const BenchmarkRun* run = FindRunByName(file, point.benchmark_name);
    ASSERT_NE(run, nullptr) << point.benchmark_name;

    EXPECT_EQ(run->aggregate_name, "mean");
    ASSERT_FALSE(point.details.empty());
    EXPECT_EQ(point.details.front().name, "CPU time");
    EXPECT_TRUE(point.details.front().value.starts_with(FormatDuration(run->cpu_time_nanoseconds) + " ± "));
    EXPECT_EQ(std::ranges::count(point.details, "CPU time", &chart::Detail::name), 1);
    const chart::Detail* real_time = FindDetail(point, "Real time");
    ASSERT_NE(real_time, nullptr);
    EXPECT_EQ(real_time->value, FormatDuration(run->real_time_nanoseconds));
    const chart::Detail* aggregate = FindDetail(point, "Aggregate");
    ASSERT_NE(aggregate, nullptr);
    EXPECT_EQ(aggregate->value, "mean of 5 repetitions");
    // An aggregate's iteration count is its repetition count.
    EXPECT_EQ(FindDetail(point, "Iterations"), nullptr);
}

TEST(ChartBuilderTest, DescribesTheIterationsAndCountersOfARun)
{
    const BenchmarkFile file = LoadFixture("counters.json");
    const auto spec = chart::BuildChart(file, MakeRequest(chart::ChartKind::Bar, "cpu_time"));
    ASSERT_TRUE(spec.has_value()) << spec.error();
    for (const chart::Series& series : spec->series)
    {
        for (const chart::Point& point : series.points)
        {
            const BenchmarkRun* run = FindRunByName(file, point.benchmark_name);
            ASSERT_NE(run, nullptr) << point.benchmark_name;
            const chart::Detail* iterations = FindDetail(point, "Iterations");
            ASSERT_NE(iterations, nullptr);
            EXPECT_EQ(iterations->value, std::to_string(run->iteration_count));
            for (const auto& [counter_name, counter_value] : run->counters)
            {
                const chart::Detail* counter = FindDetail(point, counter_name);
                ASSERT_NE(counter, nullptr) << counter_name;
                EXPECT_EQ(counter->value, FormatDecimal(counter_value, ""));
            }
        }
    }
}

TEST(ChartBuilderTest, LabelsBarsWithTheirValueInTheAxisUnit)
{
    const BenchmarkFile file = LoadFixture("scaling.json");
    chart::ChartRequest request = MakeRequest(chart::ChartKind::Bar, "cpu_time", "/4096$");
    const auto unlabelled_spec = chart::BuildChart(file, request);
    request.options.show_value_labels = true;
    const auto spec = chart::BuildChart(file, request);
    ASSERT_TRUE(unlabelled_spec.has_value()) << unlabelled_spec.error();
    ASSERT_TRUE(spec.has_value()) << spec.error();
    ASSERT_FALSE(spec->series.empty());

    EXPECT_FALSE(unlabelled_spec->shows_value_labels);
    EXPECT_TRUE(spec->shows_value_labels);
    for (const chart::Point& point : spec->series.front().points)
    {
        EXPECT_EQ(point.value_label, FormatNumber(point.y));
    }
}

TEST(ChartBuilderTest, FindsTheBarUnderThePointerAcrossItsWholeSlot)
{
    const BenchmarkFile file = LoadFixture("arguments.json");
    chart::ChartRequest request = MakeRequest(chart::ChartKind::Bar, "cpu_time", "^BM_ContainerPushBack");
    request.options.bar_grouping = chart::BarGrouping::Argument;
    const auto spec = chart::BuildChart(file, request);
    ASSERT_TRUE(spec.has_value()) << spec.error();
    ASSERT_EQ(spec->series.size(), 3U);
    ASSERT_FALSE(spec->series[1].points.empty());
    constexpr double near_edge_ratio = 0.49;
    constexpr double between_categories = 0.5;

    const chart::BarSlot slot = chart::BarSlotForSeries(*spec, 1);
    const chart::Point& point = spec->series[1].points.front();
    const double center = point.x + slot.offset;
    for (const double position : {center, center - slot.width * near_edge_ratio, center + slot.width * near_edge_ratio})
    {
        const chart::BarHit hit = chart::FindBarAt(*spec, position).value_or(chart::BarHit{});
        EXPECT_EQ(hit.point, &point) << position;
        EXPECT_DOUBLE_EQ(hit.center, center) << position;
    }
    EXPECT_FALSE(chart::FindBarAt(*spec, point.x + between_categories).has_value());
}

TEST(ChartBuilderTest, DescribesTheRunOfEachScalingMarker)
{
    const BenchmarkFile file = LoadFixture("scaling.json");
    const auto spec = chart::BuildChart(file, MakeRequest(chart::ChartKind::Scaling, "cpu_time"));
    ASSERT_TRUE(spec.has_value()) << spec.error();
    ASSERT_GT(CountDashedSeries(*spec), 0U);

    for (const chart::Series& series : spec->series)
    {
        for (const chart::Point& point : series.points)
        {
            if (series.is_dashed)
            {
                EXPECT_TRUE(point.benchmark_name.empty());
                continue;
            }
            const BenchmarkRun* run = FindRunByName(file, point.benchmark_name);
            ASSERT_NE(run, nullptr) << point.benchmark_name;
            EXPECT_EQ(ArgumentValue(*run, 0), point.x);
            ASSERT_FALSE(point.details.empty());
            EXPECT_EQ(point.details.front().name, "CPU time");
            EXPECT_EQ(point.details.front().value, FormatDuration(run->cpu_time_nanoseconds));
        }
    }
}

TEST(ChartBuilderTest, FindsTheMarkerNearestToThePointer)
{
    const auto spec = chart::BuildChart(LoadFixture("scaling.json"),
                                        MakeRequest(chart::ChartKind::Scaling, "cpu_time", "^BM_StdSort/"));
    ASSERT_TRUE(spec.has_value()) << spec.error();
    ASSERT_EQ(spec->series.size(), 2U);
    const chart::Series& data_series = spec->series[0];
    const chart::Series& fit_series = spec->series[1];
    ASSERT_GT(data_series.points.size(), 1U);
    ASSERT_TRUE(fit_series.is_dashed);
    ASSERT_GT(fit_series.points.size(), 1U);
    // Data coordinates as pixels: the arguments 64, 256, 1024... lie far apart.
    const chart::PixelMapping to_pixel = [](const chart::Point& point)
    { return chart::PixelPosition{point.x, point.y}; };
    constexpr double pointer_offset = 3.0;
    constexpr double wide_distance = 5.0;
    constexpr double narrow_distance = 2.0;
    constexpr double tiny_distance = 1.0;

    const chart::Point& marker = data_series.points[1];
    const chart::PixelPosition pointer{marker.x + pointer_offset, marker.y};
    EXPECT_EQ(chart::FindMarkerNear(*spec, pointer, wide_distance, to_pixel), &marker);
    EXPECT_EQ(chart::FindMarkerNear(*spec, pointer, narrow_distance, to_pixel), nullptr);
    // The second sample of the fitted curve lies between the first two markers.
    const chart::Point& fit_sample = fit_series.points[1];
    EXPECT_EQ(chart::FindMarkerNear(*spec, {fit_sample.x, fit_sample.y}, tiny_distance, to_pixel), nullptr);
}

TEST(ChartBuilderTest, AnchorsValueLabelsPastTheErrorBar)
{
    constexpr double value = 10.0;
    constexpr double error_low = 1.0;
    constexpr double error_high = 2.0;
    chart::Point point;
    point.y = value;

    EXPECT_DOUBLE_EQ(chart::ValueLabelAnchor(point), value);
    point.error_low = error_low;
    point.error_high = error_high;
    EXPECT_DOUBLE_EQ(chart::ValueLabelAnchor(point), value + error_high);
    point.y = -value;
    EXPECT_DOUBLE_EQ(chart::ValueLabelAnchor(point), -value - error_low);
}

TEST(ChartBuilderTest, GroupsBarsByFamily)
{
    const BenchmarkFile file = LoadFixture("scaling.json");
    const auto spec = chart::BuildChart(file, MakeRequest(chart::ChartKind::Bar, "cpu_time", "/4096$"));
    ASSERT_TRUE(spec.has_value()) << spec.error();
    constexpr std::size_t family_count = 6;

    EXPECT_EQ(spec->x_axis.categories.size(), family_count);
    EXPECT_EQ(spec->x_axis.categories.front(), "BM_StdSort");
    ASSERT_EQ(spec->series.size(), 1U);
    EXPECT_EQ(spec->series[0].points.size(), family_count);
    EXPECT_EQ(spec->legend_position, chart::LegendPosition::None);
    EXPECT_EQ(spec->title, "CPU time by Benchmark");
}

TEST(ChartBuilderTest, GroupsBarsByArgumentInNumericOrder)
{
    const BenchmarkFile file = LoadFixture("arguments.json");
    chart::ChartRequest request = MakeRequest(chart::ChartKind::Bar, "cpu_time", "^BM_ContainerPushBack");
    request.options.bar_grouping = chart::BarGrouping::Argument;
    const auto spec = chart::BuildChart(file, request);
    ASSERT_TRUE(spec.has_value()) << spec.error();

    const std::vector<std::string> expected_categories = {"64", "256", "1024", "4096"};
    EXPECT_EQ(spec->x_axis.categories, expected_categories);
    ASSERT_EQ(spec->series.size(), 3U);
    EXPECT_EQ(spec->series[0].name, "BM_ContainerPushBack<std::vector<int>>");
    EXPECT_EQ(spec->x_axis.title, "N");
}

TEST(ChartBuilderTest, AddsErrorBarsFromTheStandardDeviation)
{
    const BenchmarkFile file = LoadFixture("repetitions.json");
    const auto spec = chart::BuildChart(file, MakeRequest(chart::ChartKind::Bar, "cpu_time", "BM_VectorAccumulate"));
    ASSERT_TRUE(spec.has_value()) << spec.error();
    ASSERT_FALSE(spec->series.empty());

    for (const chart::Point& point : spec->series.front().points)
    {
        ASSERT_TRUE(point.error_low.has_value());
        EXPECT_GT(*point.error_low, 0.0);
    }
    EXPECT_NE(spec->subtitle.find("mean of 5 repetitions"), std::string::npos);
}

TEST(ChartBuilderTest, DrawsScalingLinesWithComplexityFits)
{
    const BenchmarkFile file = LoadFixture("scaling.json");
    const auto spec = chart::BuildChart(file, MakeRequest(chart::ChartKind::Scaling, "cpu_time"));
    ASSERT_TRUE(spec.has_value()) << spec.error();
    constexpr std::size_t data_series_count = 6;
    constexpr std::size_t fitted_series_count = 5; // the f(N) lambda cannot be evaluated

    EXPECT_EQ(spec->series.size(), data_series_count + fitted_series_count);
    EXPECT_EQ(CountDashedSeries(*spec), fitted_series_count);
    EXPECT_EQ(spec->x_axis.scale, chart::AxisScale::Log2);
    const auto slowest_run = std::ranges::max_element(file.runs, {}, &BenchmarkRun::cpu_time_nanoseconds);
    EXPECT_EQ(spec->y_axis.unit, TimeUnitSymbol(ChooseTimeUnit(slowest_run->cpu_time_nanoseconds)));

    const chart::Series& sort_series = spec->series.front();
    EXPECT_EQ(sort_series.name, "BM_StdSort");
    EXPECT_TRUE(std::ranges::is_sorted(sort_series.points, {}, &chart::Point::x));
    EXPECT_EQ(sort_series.points.front().x, 64.0);
}

TEST(ChartBuilderTest, DrawsThroughputAsLinesPerFamily)
{
    const BenchmarkFile file = LoadFixture("counters.json");
    const auto spec = chart::BuildChart(file, MakeRequest(chart::ChartKind::Counter, "bytes_per_second"));
    ASSERT_TRUE(spec.has_value()) << spec.error();

    ASSERT_EQ(spec->series.size(), 3U);
    EXPECT_EQ(spec->series[1].name, "BM_Memmove");
    EXPECT_TRUE(spec->y_axis.unit.ends_with("iB/s"));
    EXPECT_EQ(CountDashedSeries(*spec), 0U);
}

TEST(ChartBuilderTest, AppliesUserTitles)
{
    const BenchmarkFile file = LoadFixture("counters.json");
    chart::ChartRequest request = MakeRequest(chart::ChartKind::Counter, "load_factor");
    request.options.counter_style = chart::CounterStyle::Bars;
    request.options.title = "Load factor";
    request.options.y_axis_title = "Ratio";
    const auto spec = chart::BuildChart(file, request);
    ASSERT_TRUE(spec.has_value()) << spec.error();

    EXPECT_EQ(spec->title, "Load factor");
    EXPECT_EQ(spec->y_axis.title, "Ratio");
    EXPECT_EQ(spec->series.front().kind, chart::SeriesKind::Bars);
}

TEST(ChartBuilderTest, ExplainsWhyAChartIsEmpty)
{
    const BenchmarkFile file = LoadFixture("arguments.json");
    const auto no_runs = chart::BuildChart(file, MakeRequest(chart::ChartKind::Bar, "cpu_time", "^NoSuchBenchmark"));
    const auto no_metric = chart::BuildChart(file, MakeRequest(chart::ChartKind::Bar, "bytes_per_second"));
    const auto bad_filter = chart::BuildChart(file, MakeRequest(chart::ChartKind::Bar, "cpu_time", "("));

    EXPECT_FALSE(no_runs.has_value());
    EXPECT_FALSE(no_metric.has_value());
    ASSERT_FALSE(bad_filter.has_value());
    EXPECT_NE(bad_filter.error().find("invalid filter"), std::string::npos);
}

TEST(ChartBuilderTest, PlacesGroupedBarsSideBySide)
{
    const chart::BarSlot first_slot = chart::ComputeBarSlot(0, 2);
    const chart::BarSlot second_slot = chart::ComputeBarSlot(1, 2);

    EXPECT_DOUBLE_EQ(first_slot.width, second_slot.width);
    EXPECT_DOUBLE_EQ(first_slot.offset + first_slot.width, second_slot.offset);
    EXPECT_DOUBLE_EQ(first_slot.offset, -second_slot.offset);
}

TEST(ChartBuilderTest, RoundTripsOptionKeys)
{
    EXPECT_EQ(chart::ParseChartKind(chart::ChartKindKey(chart::ChartKind::Scaling)), chart::ChartKind::Scaling);
    EXPECT_EQ(chart::ParseAxisScale("log2"), chart::AxisScale::Log2);
    EXPECT_EQ(chart::LegendPositionKey(chart::LegendPosition::Bottom), "bottom");
    EXPECT_FALSE(chart::ParseBarGrouping("diagonal").has_value());
    EXPECT_EQ(chart::ParseBenchmarkOrder(chart::BenchmarkOrderKey(chart::BenchmarkOrder::ValueDescending)),
              chart::BenchmarkOrder::ValueDescending);
    EXPECT_FALSE(chart::ParseBenchmarkOrder("random").has_value());
}

// The values of a single-series bar chart, in the order of its categories.
std::vector<double> ValuesInCategoryOrder(const chart::ChartSpec& spec)
{
    std::vector<chart::Point> points = spec.series.front().points;
    std::ranges::sort(points, {}, &chart::Point::x);
    std::vector<double> values;
    for (const chart::Point& point : points)
    {
        values.push_back(point.y);
    }
    return values;
}

TEST(ChartBuilderTest, KeepsTheFileOrderOfBenchmarksByDefault)
{
    const BenchmarkFile file = LoadFixture("scaling.json");
    const auto spec = chart::BuildChart(file, MakeRequest(chart::ChartKind::Bar, "cpu_time", "/4096$"));
    ASSERT_TRUE(spec.has_value()) << spec.error();

    const std::vector<std::string> file_order = {"BM_StdSort",      "BM_StdStableSort", "BM_InsertionSort",
                                                 "BM_LinearSearch", "BM_BinarySearch",  "BM_NthElement"};
    EXPECT_EQ(spec->x_axis.categories, file_order);
}

TEST(ChartBuilderTest, SortsBenchmarksByValue)
{
    const BenchmarkFile file = LoadFixture("scaling.json");
    chart::ChartRequest request = MakeRequest(chart::ChartKind::Bar, "cpu_time", "/4096$");
    request.options.benchmark_order = chart::BenchmarkOrder::ValueDescending;
    const auto descending = chart::BuildChart(file, request);
    request.options.benchmark_order = chart::BenchmarkOrder::ValueAscending;
    const auto ascending = chart::BuildChart(file, request);
    ASSERT_TRUE(descending.has_value()) << descending.error();
    ASSERT_TRUE(ascending.has_value()) << ascending.error();
    ASSERT_EQ(descending->series.size(), 1U);

    EXPECT_TRUE(std::ranges::is_sorted(ValuesInCategoryOrder(*descending), std::greater<>()));
    EXPECT_TRUE(std::ranges::is_sorted(ValuesInCategoryOrder(*ascending)));
    EXPECT_EQ(descending->x_axis.categories.front(), "BM_InsertionSort");
    EXPECT_EQ(ascending->x_axis.categories.front(), "BM_BinarySearch");
}

TEST(ChartBuilderTest, SortsBenchmarksByNameWithNumbersByValue)
{
    const BenchmarkFile file = LoadFixture("scaling.json");
    chart::ChartRequest request =
        MakeRequest(chart::ChartKind::Bar, "cpu_time", "^BM_(StdSort|BinarySearch)/(1024|256|64)$");
    request.options.bar_grouping = chart::BarGrouping::None;
    request.options.benchmark_order = chart::BenchmarkOrder::Name;
    const auto spec = chart::BuildChart(file, request);
    ASSERT_TRUE(spec.has_value()) << spec.error();

    // The file lists BM_StdSort first; compared as text, "1024" would come before "256" and "64".
    const std::vector<std::string> expected = {"BM_BinarySearch/64", "BM_BinarySearch/256", "BM_BinarySearch/1024",
                                               "BM_StdSort/64",      "BM_StdSort/256",      "BM_StdSort/1024"};
    EXPECT_EQ(spec->x_axis.categories, expected);
}

TEST(ChartBuilderTest, PutsTheListedBenchmarksFirst)
{
    const BenchmarkFile file = LoadFixture("scaling.json");
    chart::ChartRequest request = MakeRequest(chart::ChartKind::Bar, "cpu_time", "/4096$");
    request.options.benchmark_order = chart::BenchmarkOrder::Name;
    request.options.custom_benchmark_order = {"BM_NthElement", "BM_NotInTheFile", "BM_LinearSearch"};
    const auto spec = chart::BuildChart(file, request);
    ASSERT_TRUE(spec.has_value()) << spec.error();

    const std::vector<std::string> expected = {"BM_NthElement",    "BM_LinearSearch", "BM_BinarySearch",
                                               "BM_InsertionSort", "BM_StdSort",      "BM_StdStableSort"};
    EXPECT_EQ(spec->x_axis.categories, expected);
    EXPECT_EQ(chart::ListBarBenchmarks(*spec, request.options.bar_grouping), expected);
}

// Grouped by argument, the benchmarks are the series: moving one moves its bars and its legend entry, not its colour.
TEST(ChartBuilderTest, ReordersTheSeriesOfArgumentGroupedBarsWithTheirColours)
{
    const BenchmarkFile file = LoadFixture("scaling.json");
    chart::ChartRequest request = MakeRequest(chart::ChartKind::Bar, "cpu_time", "Sort");
    request.options.bar_grouping = chart::BarGrouping::Argument;
    const auto file_order = chart::BuildChart(file, request);
    request.options.custom_benchmark_order = {"BM_InsertionSort"};
    const auto reordered = chart::BuildChart(file, request);
    ASSERT_TRUE(file_order.has_value()) << file_order.error();
    ASSERT_TRUE(reordered.has_value()) << reordered.error();

    EXPECT_EQ(reordered->x_axis.categories, file_order->x_axis.categories);
    ASSERT_EQ(reordered->series.size(), file_order->series.size());
    EXPECT_EQ(reordered->series.front().name, "BM_InsertionSort");
    const auto original = std::ranges::find(file_order->series, "BM_InsertionSort", &chart::Series::name);
    ASSERT_NE(original, file_order->series.end());
    EXPECT_NE(original, file_order->series.begin());
    EXPECT_EQ(reordered->series.front().color_index, original->color_index);
    EXPECT_EQ(reordered->series.front().points, original->points);
    EXPECT_EQ(chart::ListBarBenchmarks(*reordered, request.options.bar_grouping).front(), "BM_InsertionSort");
}
}
}
