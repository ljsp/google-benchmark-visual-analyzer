// Checks that every Google Benchmark feature the samples were written for appears in the committed fixtures,
// so a regenerated fixture cannot silently lose one. The text is searched directly because the files are not
// always valid JSON: Google Benchmark writes non-finite values as bare Infinity or NaN tokens.
#include <gtest/gtest.h>

#include <array>
#include <filesystem>
#include <fstream>
#include <regex>
#include <sstream>
#include <string>
#include <string_view>

namespace gbva::tests
{
namespace
{
struct FixtureFeature
{
    std::string_view test_name;
    std::string_view fixture_file_name;
    std::string_view pattern;
};

constexpr auto fixture_features = std::to_array<FixtureFeature>({
    {"PlainBenchmark", "arguments.json", R"("run_name": "BM_\w+")"},
    {"OneRange", "arguments.json", R"("run_name": "BM_\w+/\d+")"},
    {"TwoRanges", "arguments.json", R"("run_name": "BM_\w+/\d+/\d+")"},
    {"NamedArguments", "arguments.json", R"("run_name": "BM_\w+/[a-z_]+:\d+/[a-z_]+:\d+")"},
    {"CapturedArgument", "arguments.json", R"("run_name": "BM_\w+/[a-z_]+")"},
    {"TemplatedFamily", "arguments.json", R"("run_name": "BM_\w+<[^"]+>/\d+")"},
    {"MultipleThreads", "arguments.json", R"("threads": [2-9])"},
    {"RealTimeBeforeThreads", "arguments.json", R"(/real_time/threads:\d+")"},
    {"ProcessTime", "arguments.json", R"(/process_time/real_time")"},
    {"ManualTime", "arguments.json", R"(/manual_time")"},
    {"MinTimeAndMinWarmupTime", "arguments.json", R"(/min_time:\d+\.\d{3}/min_warmup_time:\d+\.\d{3}")"},
    {"FixedIterations", "arguments.json", R"(/iterations:\d+")"},
    {"NanosecondUnit", "arguments.json", R"("time_unit": "ns")"},
    {"MicrosecondUnit", "arguments.json", R"("time_unit": "us")"},
    {"MillisecondUnit", "arguments.json", R"("time_unit": "ms")"},
    {"SecondUnit", "arguments.json", R"("time_unit": "s")"},
    {"ExplicitComplexity", "scaling.json", R"("big_o": "NlgN")"},
    {"QuadraticComplexity", "scaling.json", R"("big_o": "N\^2")"},
    {"LambdaComplexity", "scaling.json", R"pattern("big_o": "f\(N\)")pattern"},
    {"BigOEntry", "scaling.json", R"("name": "BM_\w+_BigO",)"},
    {"RmsEntry", "scaling.json", R"("aggregate_name": "RMS",\s+"aggregate_unit": "percentage",\s+"rms": )"},
    {"RepeatsSuffix", "repetitions.json", R"("run_name": "BM_\w+/\d+/repeats:\d+")"},
    {"RepetitionIndex", "repetitions.json", R"("repetition_index": 4)"},
    {"MeanAggregate", "repetitions.json", R"("aggregate_name": "mean")"},
    {"MedianAggregate", "repetitions.json", R"("aggregate_name": "median")"},
    {"StddevAggregate", "repetitions.json", R"("aggregate_name": "stddev")"},
    {"CvAggregate", "repetitions.json", R"("aggregate_name": "cv",\s+"aggregate_unit": "percentage")"},
    {"UserDefinedAggregate", "repetitions.json", R"("aggregate_name": "max",\s+"aggregate_unit": "time")"},
    {"BytesPerSecond", "counters.json", R"("bytes_per_second": )"},
    {"ItemsPerSecond", "counters.json", R"("items_per_second": )"},
    {"Label", "counters.json", R"("label": "from_chars")"},
    {"UserCounter", "counters.json", R"("load_factor": )"},
    {"SkipWithError", "edge_cases.json", R"("error_occurred": true,\s+"error_message": "[^"]+")"},
    {"SkipWithMessage", "edge_cases.json", R"("skipped": true,\s+"skip_message": "[^"]+")"},
    {"NonFiniteCounter", "edge_cases.json", R"(": Infinity)"},
    {"CustomContext", "edge_cases.json", R"("compiler": "[^"]+")"},
    {"SanitizedHostName", "edge_cases.json", R"("host_name": "fixture-host")"},
});

std::string ReadFixture(std::string_view fixture_file_name)
{
    const std::filesystem::path fixture_directory = GBVA_FIXTURE_DIR;
    const std::ifstream fixture_file(fixture_directory / fixture_file_name, std::ios::binary);
    std::ostringstream fixture_text;
    fixture_text << fixture_file.rdbuf();
    return fixture_text.str();
}

class FixtureCoverageTest : public testing::TestWithParam<FixtureFeature>
{
};

TEST_P(FixtureCoverageTest, FeatureAppearsInFixture)
{
    const FixtureFeature& feature = GetParam();
    const std::string fixture_text = ReadFixture(feature.fixture_file_name);
    ASSERT_FALSE(fixture_text.empty()) << "missing or empty fixture: " << feature.fixture_file_name;

    const std::regex feature_pattern{std::string(feature.pattern)};
    EXPECT_TRUE(std::regex_search(fixture_text, feature_pattern))
        << feature.pattern << " not found in " << feature.fixture_file_name;
}

INSTANTIATE_TEST_SUITE_P(Fixtures, FixtureCoverageTest, testing::ValuesIn(fixture_features),
                         [](const testing::TestParamInfo<FixtureFeature>& parameter_info)
                         { return std::string(parameter_info.param.test_name); });
}
}
