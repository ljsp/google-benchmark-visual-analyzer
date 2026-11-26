#include "TestSupport.hpp"

#include "chart/Builders.hpp"

#include <gtest/gtest.h>

#include <algorithm>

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
}
}
}
