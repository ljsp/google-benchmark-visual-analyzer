#include "TestSupport.hpp"

#include "chart/Builders.hpp"
#include "cli/RenderJob.hpp"
#include "core/Compare.hpp"
#include "core/Paths.hpp"

#include <gtest/gtest.h>

#include <algorithm>

namespace gbva::tests
{
namespace
{
std::vector<Comparison> CompareFixtures(std::string_view metric_key = "cpu_time")
{
    Query query;
    query.metric = ParseMetric(metric_key);
    const auto comparisons = CompareFiles(LoadFixture("compare_before.json"), LoadFixture("compare_after.json"), query,
                                          constants::noise_threshold_percent);
    EXPECT_TRUE(comparisons.has_value());
    return comparisons ? *comparisons : std::vector<Comparison>();
}

ChangeKind ChangeOf(const std::vector<Comparison>& comparisons, std::string_view name)
{
    const auto found = std::ranges::find(comparisons, name, &Comparison::name);
    EXPECT_NE(found, comparisons.end()) << name;
    return found == comparisons.end() ? ChangeKind::Unchanged : found->change;
}

TEST(CompareTest, FindsTheExpectedFasterAndSlowerEntries)
{
    const std::vector<Comparison> comparisons = CompareFixtures();
    constexpr std::size_t compared_name_count = 8;

    EXPECT_EQ(comparisons.size(), compared_name_count);
    EXPECT_EQ(ChangeOf(comparisons, "BM_Faster"), ChangeKind::Faster);
    EXPECT_EQ(ChangeOf(comparisons, "BM_Slower"), ChangeKind::Slower);
    EXPECT_EQ(ChangeOf(comparisons, "BM_Unchanged"), ChangeKind::Unchanged);
    EXPECT_EQ(ChangeOf(comparisons, "BM_Scaled/8192"), ChangeKind::Faster);
    EXPECT_EQ(ChangeOf(comparisons, "BM_OnlyInBaseline"), ChangeKind::OnlyInBaseline);
    EXPECT_EQ(ChangeOf(comparisons, "BM_OnlyInContender"), ChangeKind::OnlyInContender);
    EXPECT_EQ(comparisons.back().name, "BM_OnlyInContender");
}

TEST(CompareTest, ComputesSignedPercentChanges)
{
    const std::vector<Comparison> comparisons = CompareFixtures();
    const auto faster = std::ranges::find(comparisons, "BM_Faster", &Comparison::name);
    const auto slower = std::ranges::find(comparisons, "BM_Slower", &Comparison::name);
    ASSERT_NE(faster, comparisons.end());
    ASSERT_NE(slower, comparisons.end());

    // The contender does half the work in BM_Faster and twice the work in BM_Slower.
    ASSERT_TRUE(faster->percent_change.has_value());
    ASSERT_TRUE(slower->percent_change.has_value());
    EXPECT_LT(*faster->percent_change, -constants::noise_threshold_percent);
    EXPECT_GT(*slower->percent_change, constants::noise_threshold_percent);
}

TEST(CompareTest, ClassifiesAgainstTheThreshold)
{
    constexpr double threshold = 5.0;
    constexpr double small_change = 4.9;
    constexpr double large_change = 12.0;

    EXPECT_EQ(ClassifyChange(small_change, threshold, false), ChangeKind::Unchanged);
    EXPECT_EQ(ClassifyChange(-small_change, threshold, false), ChangeKind::Unchanged);
    EXPECT_EQ(ClassifyChange(-large_change, threshold, false), ChangeKind::Faster);
    EXPECT_EQ(ClassifyChange(large_change, threshold, false), ChangeKind::Slower);
    // Throughput is better when it grows.
    EXPECT_EQ(ClassifyChange(large_change, threshold, true), ChangeKind::Faster);
    EXPECT_TRUE(IsHigherBetter(ParseMetric("bytes_per_second")));
    EXPECT_FALSE(IsHigherBetter(ParseMetric("real_time")));
}

TEST(CompareTest, LeavesUndefinedChangesEmpty)
{
    constexpr double baseline_value = 200.0;
    constexpr double contender_value = 150.0;
    constexpr double expected_change = -25.0;

    EXPECT_DOUBLE_EQ(*PercentChange(baseline_value, contender_value), expected_change);
    EXPECT_FALSE(PercentChange(0.0, contender_value).has_value());
}

TEST(CompareTest, BuildsAChartOfMatchedBenchmarks)
{
    chart::ChartRequest request;
    request.kind = chart::ChartKind::Compare;
    request.options.horizontal_bars = true;
    const auto spec =
        chart::BuildCompareChart(LoadFixture("compare_before.json"), LoadFixture("compare_after.json"), request);
    ASSERT_TRUE(spec.has_value()) << spec.error();
    constexpr std::size_t matched_count = 6;

    EXPECT_EQ(spec->x_axis.categories.size(), matched_count);
    EXPECT_TRUE(spec->bars_share_slot);
    EXPECT_EQ(spec->y_axis.unit, "%");
    EXPECT_EQ(spec->title, "compare_after vs compare_before");
    EXPECT_NE(spec->subtitle.find("1 only in the baseline, 1 only in the contender"), std::string::npos);
    ASSERT_FALSE(spec->series.empty());
    EXPECT_EQ(spec->series.front().color_role, chart::ColorRole::Faster);
}

TEST(CompareTest, LabelsAndDescribesEachChange)
{
    chart::ChartRequest request;
    request.kind = chart::ChartKind::Compare;
    request.options.show_value_labels = true;
    const BenchmarkFile baseline = LoadFixture("compare_before.json");
    const BenchmarkFile contender = LoadFixture("compare_after.json");
    const auto spec = chart::BuildCompareChart(baseline, contender, request);
    ASSERT_TRUE(spec.has_value()) << spec.error();
    ASSERT_FALSE(spec->series.empty());

    EXPECT_TRUE(spec->shows_value_labels);
    for (const chart::Series& series : spec->series)
    {
        for (const chart::Point& point : series.points)
        {
            const std::string expected_label = point.y > 0.0 ? "+" + FormatNumber(point.y) : FormatNumber(point.y);
            const BenchmarkRun* baseline_run = FindRunByName(baseline, point.benchmark_name);
            ASSERT_NE(baseline_run, nullptr) << point.benchmark_name;
            EXPECT_EQ(point.value_label, expected_label);
            ASSERT_EQ(point.details.size(), 4U);
            EXPECT_EQ(point.details[0].name, "Baseline");
            EXPECT_EQ(point.details[0].value, FormatDuration(baseline_run->cpu_time_nanoseconds));
            EXPECT_EQ(point.details[1].name, "Contender");
            EXPECT_EQ(point.details[2].value, expected_label + "%");
            EXPECT_EQ(point.details[3].value, series.name);
        }
    }
    ASSERT_EQ(spec->series.front().color_role, chart::ColorRole::Faster);
    EXPECT_TRUE(spec->series.front().points.front().value_label.starts_with('-'));
}

TEST(CompareTest, RendersFromTheCommandLineEntry)
{
    cli::ChartEntry entry;
    entry.inputs = {PathToUtf8(FixturePath("compare_before.json")), PathToUtf8(FixturePath("compare_after.json"))};
    entry.view = "compare";
    entry.out = PathToUtf8(std::filesystem::path(GBVA_TEST_OUTPUT_DIR) / "compare.svg");
    const auto job = cli::MakeRenderJob(entry, ".");
    ASSERT_TRUE(job.has_value()) << job.error();
    EXPECT_TRUE(job->request.options.horizontal_bars);

    const auto written = cli::RunRenderJob(*job);
    ASSERT_TRUE(written.has_value()) << written.error();
    EXPECT_NE(ReadTextFile(*written).find("gbva-fill-slower"), std::string::npos);
}
}
}
