#include "TestSupport.hpp"

#include "core/Query.hpp"

#include <gtest/gtest.h>

#include <algorithm>

namespace gbva::tests
{
namespace
{
std::size_t CountSelectedRuns(const BenchmarkFile& file, const Query& query)
{
    const auto selected_runs = SelectRuns(file, query);
    EXPECT_TRUE(selected_runs.has_value());
    return selected_runs ? selected_runs->size() : 0;
}

Query MakeQuery(AggregateChoice aggregate_choice, std::string_view metric_key = "cpu_time")
{
    Query query;
    query.aggregate_choice = aggregate_choice;
    query.metric = ParseMetric(metric_key);
    return query;
}

TEST(QueryTest, PicksOneAggregatePerRepeatedInstance)
{
    const BenchmarkFile file = LoadFixture("repetitions.json");

    EXPECT_EQ(CountSelectedRuns(file, MakeQuery(AggregateChoice::Mean)), 4U);
    EXPECT_EQ(CountSelectedRuns(file, MakeQuery(AggregateChoice::Median)), 4U);
    EXPECT_EQ(CountSelectedRuns(file, MakeQuery(AggregateChoice::Repetitions)), 15U);
}

TEST(QueryTest, FallsBackToIterationRunsWithoutRepetitions)
{
    EXPECT_EQ(CountSelectedRuns(LoadFixture("arguments.json"), MakeQuery(AggregateChoice::Mean)), 43U);
    EXPECT_EQ(CountSelectedRuns(LoadFixture("scaling.json"), MakeQuery(AggregateChoice::Mean)), 34U);
}

TEST(QueryTest, LeavesOutSkippedRunsAndNonFiniteValues)
{
    const BenchmarkFile file = LoadFixture("edge_cases.json");

    EXPECT_EQ(CountSelectedRuns(file, MakeQuery(AggregateChoice::Mean)), 4U);
    EXPECT_EQ(CountSelectedRuns(file, MakeQuery(AggregateChoice::Mean, "seconds_per_collision")), 0U);
}

TEST(QueryTest, SelectsRunsThatHaveTheMetric)
{
    const BenchmarkFile file = LoadFixture("counters.json");

    EXPECT_EQ(CountSelectedRuns(file, MakeQuery(AggregateChoice::Mean, "bytes_per_second")), 24U);
    EXPECT_EQ(CountSelectedRuns(file, MakeQuery(AggregateChoice::Mean, "items_per_second")), 6U);
    EXPECT_EQ(CountSelectedRuns(file, MakeQuery(AggregateChoice::Mean, "load_factor")), 3U);
}

TEST(QueryTest, FiltersByNameAndFamily)
{
    const BenchmarkFile file = LoadFixture("counters.json");
    Query query = MakeQuery(AggregateChoice::Mean, "bytes_per_second");

    query.name_filter = "^BM_Memcpy/";
    EXPECT_EQ(CountSelectedRuns(file, query), 8U);

    query.name_filter.clear();
    query.hidden_families = {"BM_Memcpy"};
    EXPECT_EQ(CountSelectedRuns(file, query), 16U);
}

TEST(QueryTest, ReportsAnInvalidFilter)
{
    Query query = MakeQuery(AggregateChoice::Mean);
    query.name_filter = "(";

    const auto selected_runs = SelectRuns(LoadFixture("counters.json"), query);
    ASSERT_FALSE(selected_runs.has_value());
    EXPECT_NE(selected_runs.error().message.find("invalid filter"), std::string::npos);
}

TEST(QueryTest, FindsTheStandardDeviationOfAMean)
{
    const BenchmarkFile file = LoadFixture("repetitions.json");
    const BenchmarkRun* mean_run = FindRunByName(file, "BM_VectorAccumulate/1024/repeats:5_mean");
    const BenchmarkRun* iteration_run = FindRunByName(file, "BM_VectorAccumulate/1024/repeats:5");
    ASSERT_NE(mean_run, nullptr);
    ASSERT_NE(iteration_run, nullptr);

    const Metric cpu_time = ParseMetric("cpu_time");
    const std::optional<double> standard_deviation = FindStandardDeviation(file, *mean_run, cpu_time);
    ASSERT_TRUE(standard_deviation.has_value());
    EXPECT_GT(*standard_deviation, 0.0);
    EXPECT_FALSE(FindStandardDeviation(file, *iteration_run, cpu_time).has_value());
}

TEST(QueryTest, ListsFamiliesCountersAndArguments)
{
    const BenchmarkFile arguments_file = LoadFixture("arguments.json");
    const std::vector<std::string> families = ListFamilies(arguments_file);
    constexpr std::size_t arguments_family_count = 13;

    EXPECT_EQ(families.size(), arguments_family_count);
    EXPECT_NE(std::ranges::find(families, "BM_ContainerPushBack<std::vector<int>>"), families.end());
    EXPECT_EQ(CountArguments(arguments_file), 2U);

    const std::vector<std::string> counter_names = ListCounterNames(LoadFixture("counters.json"));
    constexpr std::size_t counters_counter_count = 8;
    ASSERT_EQ(counter_names.size(), counters_counter_count);
    EXPECT_EQ(counter_names.front(), "bucket_count");
}

TEST(QueryTest, LabelsInstancesWithoutTheirFamily)
{
    const BenchmarkFile file = LoadFixture("arguments.json");
    const BenchmarkRun* two_argument_run = FindRunByName(file, "BM_StringFind/64/1");
    const BenchmarkRun* plain_run = FindRunByName(file, "BM_EmptyLoop");
    ASSERT_NE(two_argument_run, nullptr);
    ASSERT_NE(plain_run, nullptr);

    EXPECT_EQ(InstanceLabel(*two_argument_run), "64/1");
    EXPECT_EQ(InstanceLabel(*plain_run), "BM_EmptyLoop");
    EXPECT_EQ(ArgumentValue(*two_argument_run, 1), 1.0);
    EXPECT_FALSE(ArgumentValue(*plain_run, 0).has_value());
}

TEST(QueryTest, FormatsMetricValuesWithTheirUnit)
{
    constexpr double nanoseconds = 1250.0;
    constexpr double rate = 2.5e9;

    EXPECT_EQ(FormatMetricValue(ParseMetric("cpu_time"), nanoseconds), "1.25 µs");
    EXPECT_EQ(FormatMetricValue(ParseMetric("real_time"), nanoseconds), "1.25 µs");
    EXPECT_EQ(FormatMetricValue(ParseMetric("bytes_per_second"), rate), FormatByteRate(rate));
    EXPECT_EQ(FormatMetricValue(ParseMetric("items_per_second"), rate), "2.50 G items/s");
    EXPECT_EQ(FormatMetricValue(ParseMetric("nodes"), rate), "2.50 G");
}

TEST(QueryTest, RoundTripsMetricAndAggregateKeys)
{
    for (const std::string_view metric_key : {"real_time", "cpu_time", "bytes_per_second", "items_per_second", "nodes"})
    {
        EXPECT_EQ(MetricKey(ParseMetric(metric_key)), metric_key);
    }
    EXPECT_EQ(ParseMetric("nodes").kind, MetricKind::Counter);
    EXPECT_EQ(ParseAggregateChoice("median"), AggregateChoice::Median);
    EXPECT_FALSE(ParseAggregateChoice("max").has_value());
}
}
}
