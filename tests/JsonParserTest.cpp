#include "TestSupport.hpp"

#include "core/JsonParser.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace gbva::tests
{
namespace
{
constexpr double nanoseconds_per_millisecond = 1e6;
constexpr double fixed_real_time_milliseconds = 2.5;

struct FixtureExpectation
{
    std::string_view fixture_file_name;
    std::size_t run_count;
    std::size_t aggregate_count;
    std::size_t skipped_count;
    std::size_t runs_with_counters;
};

constexpr auto fixture_expectations = std::to_array<FixtureExpectation>({
    {"arguments.json", 43, 0, 0, 0},
    {"scaling.json", 46, 12, 0, 0},
    {"repetitions.json", 33, 18, 0, 0},
    {"counters.json", 36, 0, 0, 6},
    {"edge_cases.json", 7, 0, 3, 1},
    {"compare_before.json", 7, 0, 0, 0},
    {"compare_after.json", 7, 0, 0, 0},
});

class JsonParserFixtureTest : public testing::TestWithParam<FixtureExpectation>
{
};

TEST_P(JsonParserFixtureTest, ParsesEveryRunAndTheContext)
{
    const FixtureExpectation& expectation = GetParam();
    const BenchmarkFile file = LoadFixture(expectation.fixture_file_name);

    const auto aggregate_count = std::ranges::count(file.runs, RunType::Aggregate, &BenchmarkRun::run_type);
    const auto skipped_count = std::ranges::count(file.runs, true, &BenchmarkRun::skipped);
    const auto runs_with_counters =
        std::ranges::count_if(file.runs, [](const BenchmarkRun& run) { return !run.counters.empty(); });

    EXPECT_EQ(file.runs.size(), expectation.run_count);
    EXPECT_EQ(static_cast<std::size_t>(aggregate_count), expectation.aggregate_count);
    EXPECT_EQ(static_cast<std::size_t>(skipped_count), expectation.skipped_count);
    EXPECT_EQ(static_cast<std::size_t>(runs_with_counters), expectation.runs_with_counters);
    EXPECT_TRUE(file.warnings.empty());
    EXPECT_EQ(file.context.host_name, "fixture-host");
    EXPECT_EQ(file.context.library_build_type, "release");
    EXPECT_EQ(file.context.json_schema_version, 1);
    EXPECT_FALSE(file.context.caches.empty());
    EXPECT_TRUE(file.context.custom_entries.contains("compiler"));
    EXPECT_FALSE(file.context.cpu_scaling_enabled.has_value());
}

INSTANTIATE_TEST_SUITE_P(Fixtures, JsonParserFixtureTest, testing::ValuesIn(fixture_expectations),
                         [](const testing::TestParamInfo<FixtureExpectation>& parameter_info)
                         {
                             std::string test_name(parameter_info.param.fixture_file_name);
                             std::ranges::replace(test_name, '.', '_');
                             return test_name;
                         });

TEST(JsonParserTest, ReadsBigOAndRmsEntries)
{
    const BenchmarkFile file = LoadFixture("scaling.json");
    const BenchmarkRun* big_o_run = FindRunByName(file, "BM_StdSort_BigO");
    const BenchmarkRun* rms_run = FindRunByName(file, "BM_StdSort_RMS");
    const BenchmarkRun* lambda_run = FindRunByName(file, "BM_NthElement_BigO");
    ASSERT_NE(big_o_run, nullptr);
    ASSERT_NE(rms_run, nullptr);
    ASSERT_NE(lambda_run, nullptr);

    EXPECT_EQ(big_o_run->family, "BM_StdSort");
    EXPECT_EQ(big_o_run->aggregate_name, "BigO");
    EXPECT_EQ(big_o_run->big_o_notation, "NlgN");
    EXPECT_GT(big_o_run->big_o_cpu_coefficient_nanoseconds, 0.0);
    EXPECT_EQ(rms_run->aggregate_unit, AggregateUnit::Percentage);
    EXPECT_TRUE(rms_run->rms_ratio.has_value());
    EXPECT_EQ(lambda_run->big_o_notation, "f(N)");
}

TEST(JsonParserTest, ReadsErrorsSkipsAndNonFiniteCounters)
{
    const BenchmarkFile file = LoadFixture("edge_cases.json");
    const BenchmarkRun* error_run = FindRunByName(file, "BM_LoadInputFile");
    const BenchmarkRun* skipped_run = FindRunByName(file, "BM_GpuUpload");
    const BenchmarkRun* infinite_run = FindRunByName(file, "BM_CollisionFreeHash");
    ASSERT_NE(error_run, nullptr);
    ASSERT_NE(skipped_run, nullptr);
    ASSERT_NE(infinite_run, nullptr);

    EXPECT_TRUE(error_run->skipped);
    EXPECT_TRUE(error_run->error_occurred);
    EXPECT_EQ(error_run->skip_message, "could not open gbva-sample-input-that-does-not-exist.bin");
    EXPECT_TRUE(skipped_run->skipped);
    EXPECT_FALSE(skipped_run->error_occurred);
    EXPECT_EQ(skipped_run->skip_message, "no GPU device selected");
    ASSERT_TRUE(infinite_run->counters.contains("seconds_per_collision"));
    EXPECT_TRUE(std::isinf(infinite_run->counters.at("seconds_per_collision")));
}

TEST(JsonParserTest, KeepsPercentageAggregatesAsRatios)
{
    const BenchmarkFile file = LoadFixture("repetitions.json");
    const BenchmarkRun* cv_run = FindRunByName(file, "BM_StringConcat/64/repeats:5_cv");
    ASSERT_NE(cv_run, nullptr);

    EXPECT_EQ(cv_run->aggregate_unit, AggregateUnit::Percentage);
    EXPECT_EQ(cv_run->run_name, "BM_StringConcat/64/repeats:5");
    EXPECT_EQ(cv_run->real_time_nanoseconds, 0.0);
    EXPECT_GT(cv_run->real_time_ratio, 0.0);
}

TEST(JsonParserTest, SplitsRunNamesIntoArguments)
{
    const BenchmarkFile file = LoadFixture("arguments.json");
    const BenchmarkRun* named_run = FindRunByName(file, "BM_HashMapLookup/size:4096/hit_percent:100");
    ASSERT_NE(named_run, nullptr);
    ASSERT_EQ(named_run->arguments.size(), 2U);

    EXPECT_EQ(named_run->family, "BM_HashMapLookup");
    EXPECT_EQ(named_run->arguments[0].name, "size");
    EXPECT_EQ(named_run->arguments[0].value, 4096.0);
    EXPECT_EQ(named_run->arguments[1].name, "hit_percent");
    EXPECT_EQ(named_run->time_unit, TimeUnit::Millisecond);
}

TEST(JsonParserTest, NormalisesTimesToNanoseconds)
{
    const auto file = ParseJson(R"({"benchmarks": [{"name": "BM_A", "run_name": "BM_A", "iterations": 10,
        "real_time": 2.5, "cpu_time": 2.0, "time_unit": "ms"}]})");
    ASSERT_TRUE(file.has_value());
    ASSERT_EQ(file->runs.size(), 1U);

    EXPECT_DOUBLE_EQ(file->runs[0].real_time_nanoseconds, fixed_real_time_milliseconds * nanoseconds_per_millisecond);
    EXPECT_EQ(file->runs[0].iteration_count, 10);
}

TEST(JsonParserTest, DerivesRunNameForOlderFiles)
{
    const auto file = ParseJson(R"({"benchmarks": [{"name": "BM_A/8_mean", "run_type": "aggregate",
        "aggregate_name": "mean", "real_time": 1, "cpu_time": 1, "time_unit": "ns"}]})");
    ASSERT_TRUE(file.has_value());
    ASSERT_EQ(file->runs.size(), 1U);

    EXPECT_EQ(file->runs[0].run_name, "BM_A/8");
    EXPECT_EQ(file->runs[0].family, "BM_A");
    EXPECT_EQ(file->warnings.size(), 1U); // no context
}

TEST(JsonParserTest, SkipsBrokenRunsWithAWarning)
{
    const auto file = ParseJson(R"({"context": {}, "benchmarks": [5, {"run_name": "BM_NoName"},
        {"name": "BM_Ok", "time_unit": "ms"}, {"name": "BM_BadUnit", "time_unit": "weeks"}]})");
    ASSERT_TRUE(file.has_value());

    ASSERT_EQ(file->runs.size(), 1U);
    EXPECT_EQ(file->runs[0].name, "BM_Ok");
    EXPECT_EQ(file->warnings.size(), 3U);
}

class JsonParserMalformedTest : public testing::TestWithParam<std::string_view>
{
};

TEST_P(JsonParserMalformedTest, ReturnsAnErrorInsteadOfThrowing)
{
    const auto file = ParseJson(GetParam());
    EXPECT_FALSE(file.has_value());
}

INSTANTIATE_TEST_SUITE_P(MalformedInputs, JsonParserMalformedTest,
                         testing::Values("", "{", "[]", "null", "not json", R"({"benchmarks": 5})",
                                         R"({"context": {}})", R"({"benchmarks": [{"name": "BM_A"},)"));

TEST(JsonParserTest, RejectsEveryTruncationOfAFixture)
{
    const std::string fixture_text = ReadTextFile(FixturePath("counters.json"));
    ASSERT_FALSE(fixture_text.empty());

    constexpr std::size_t truncation_count = 16;
    for (std::size_t i = 1; i < truncation_count; ++i)
    {
        const std::size_t truncated_length = fixture_text.size() * i / truncation_count;
        EXPECT_FALSE(ParseJson(std::string_view(fixture_text).substr(0, truncated_length)).has_value())
            << "truncated at " << truncated_length;
    }
}

TEST(JsonParserTest, QuotesNonFiniteTokensOutsideStrings)
{
    const std::string json_text = R"({"a": Infinity, "b": "say \"NaN\"", "c": -Infinity, "d": [NaN, -NaN]})";
    const std::string expected_text =
        R"({"a": "Infinity", "b": "say \"NaN\"", "c": "-Infinity", "d": ["NaN", "-NaN"]})";

    EXPECT_EQ(QuoteNonFiniteTokens(json_text), expected_text);
}

TEST(JsonParserTest, DescribesUntrustworthyContexts)
{
    Context context;
    EXPECT_TRUE(DescribeContextWarnings(context).empty());

    context.library_build_type = "debug";
    context.cpu_scaling_enabled = true;
    EXPECT_EQ(DescribeContextWarnings(context).size(), 2U);
}

TEST(JsonParserTest, ReportsMissingFiles)
{
    const auto file = LoadBenchmarkFile(FixturePath("does-not-exist.json"));
    ASSERT_FALSE(file.has_value());
    EXPECT_NE(file.error().message.find("cannot open"), std::string::npos);
}
}
}
