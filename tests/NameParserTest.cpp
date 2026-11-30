#include "core/NameParser.hpp"

#include <gtest/gtest.h>

#include <array>
#include <string>

namespace gbva::tests
{
namespace
{
struct NameCase
{
    std::string_view test_name;
    std::string_view run_name;
    std::string_view family;
    std::string_view arguments; // "8,size=64,'captured'"
    std::string_view modifiers; // "real_time,threads=4"
};

// Real names keep Google Benchmark's order: arguments, min_time, min_warmup_time, iterations, repeats,
// process_time, manual_time or real_time, threads.
constexpr auto name_cases = std::to_array<NameCase>({
    {"Plain", "BM_A", "BM_A", "", ""},
    {"OneArgument", "BM_A/8", "BM_A", "8", ""},
    {"TwoArguments", "BM_A/8/64", "BM_A", "8,64", ""},
    {"NamedArgument", "BM_A/size:8", "BM_A", "size=8", ""},
    {"TemplatedFamily", "BM_A<std::vector<int>>/8", "BM_A<std::vector<int>>", "8", ""},
    {"SlashInsideTemplate", "BM_A<Ratio<1/2>>/8", "BM_A<Ratio<1/2>>", "8", ""},
    {"CommaInsideTemplate", "BM_A<int, double>/8", "BM_A<int, double>", "8", ""},
    {"RealTimeThenThreads", "BM_A/8/real_time/threads:4", "BM_A", "8", "real_time,threads=4"},
    {"ThreadsThenRealTime", "BM_A/8/threads:4/real_time", "BM_A", "8", "threads=4,real_time"},
    {"MinTime", "BM_A/8/min_time:0.500", "BM_A", "8", "min_time=0.500"},
    {"AllModifiers", "BM_A/1/min_time:0.250/min_warmup_time:0.050/iterations:100/repeats:5/process_time/manual_time",
     "BM_A", "1", "min_time=0.250,min_warmup_time=0.050,iterations=100,repeats=5,process_time,manual_time"},
    {"BigOName", "BM_A_BigO", "BM_A_BigO", "", ""},
    {"RmsName", "BM_A_RMS", "BM_A_RMS", "", ""},
    {"CapturedArgument", "BM_StringEquals/short_text", "BM_StringEquals", "'short_text'", ""},
    {"NegativeArgument", "BM_A/-1", "BM_A", "-1", ""},
    {"TwoNamedArguments", "BM_Map/size:64/hit_percent:100", "BM_Map", "size=64,hit_percent=100", ""},
});

std::string DescribeArguments(const ParsedRunName& parsed_name)
{
    std::string description;
    for (const Argument& argument : parsed_name.arguments)
    {
        if (!description.empty())
            description += ',';
        if (!argument.value)
        {
            description += "'" + argument.raw_text + "'";
        }
        else if (argument.name.empty())
        {
            description += argument.raw_text;
        }
        else
        {
            description += argument.name + "=" + argument.raw_text;
        }
    }
    return description;
}

std::string DescribeModifiers(const ParsedRunName& parsed_name)
{
    std::string description;
    for (const NameModifier& modifier : parsed_name.modifiers)
    {
        if (!description.empty())
            description += ',';
        description += modifier.value.empty() ? modifier.key : modifier.key + "=" + modifier.value;
    }
    return description;
}

class NameParserTest : public testing::TestWithParam<NameCase>
{
};

TEST_P(NameParserTest, SplitsFamilyArgumentsAndModifiers)
{
    const NameCase& name_case = GetParam();
    const ParsedRunName parsed_name = ParseRunName(name_case.run_name);

    EXPECT_EQ(parsed_name.family, name_case.family);
    EXPECT_EQ(DescribeArguments(parsed_name), name_case.arguments);
    EXPECT_EQ(DescribeModifiers(parsed_name), name_case.modifiers);
}

INSTANTIATE_TEST_SUITE_P(RunNames, NameParserTest, testing::ValuesIn(name_cases),
                         [](const testing::TestParamInfo<NameCase>& parameter_info)
                         { return std::string(parameter_info.param.test_name); });

TEST(NameParserTest, ReadsThreadCountAndNumericValues)
{
    const ParsedRunName parsed_name = ParseRunName("BM_A/size:8/0.5/real_time/threads:4");

    EXPECT_EQ(parsed_name.thread_count, 4);
    ASSERT_EQ(parsed_name.arguments.size(), 2U);
    EXPECT_EQ(parsed_name.arguments[0].value, 8.0);
    EXPECT_EQ(parsed_name.arguments[1].value, 0.5);
}

TEST(NameParserTest, RemovesAggregateSuffixes)
{
    EXPECT_EQ(RemoveAggregateSuffix("BM_A_BigO", "BigO"), "BM_A");
    EXPECT_EQ(RemoveAggregateSuffix("BM_A/8/repeats:5_mean", "mean"), "BM_A/8/repeats:5");
    EXPECT_EQ(RemoveAggregateSuffix("BM_A_mean", "median"), "BM_A_mean");
    EXPECT_EQ(RemoveAggregateSuffix("BM_A", ""), "BM_A");
    EXPECT_EQ(RemoveAggregateSuffix("_mean", "mean"), "_mean");
}

TEST(NameParserTest, ParsesOnlyWholeNumbers)
{
    EXPECT_EQ(ParseNumber("1024"), 1024.0);
    EXPECT_EQ(ParseNumber("-1"), -1.0);
    EXPECT_EQ(ParseNumber("0.500"), 0.5);
    EXPECT_FALSE(ParseNumber("").has_value());
    EXPECT_FALSE(ParseNumber("8x").has_value());
    EXPECT_FALSE(ParseNumber("short_text").has_value());
}

// A BENCHMARK_CAPTURE name such as "nan" or "inf" is text, not a non-finite argument.
TEST(NameParserTest, ReadsInfinityAndNanAsText)
{
    for (const std::string_view text : {"nan", "NaN", "inf", "-inf", "infinity"})
    {
        EXPECT_FALSE(ParseNumber(text).has_value()) << text;
    }
    const ParsedRunName parsed_name = ParseRunName("BM_Parse/nan");
    ASSERT_EQ(parsed_name.arguments.size(), 1U);
    EXPECT_FALSE(parsed_name.arguments[0].value.has_value());
}

// The stream fallback runs only where std::from_chars cannot read doubles (Apple's libc++), so every
// platform checks here that both give the same answers.
TEST(NameParserTest, StreamFallbackReadsNumbersAsFromCharsDoes)
{
    constexpr std::array<std::string_view, 20> texts = {"1024", "-1", "0.500", "1e3",        "2.5E-2", ".5", "5.",
                                                        "-.25", "",   "8x",    "short_text", "+8",     " 8", "8 ",
                                                        "0x10", "1e", "-",     ".",          "1.2.3",  "nan"};
    for (const std::string_view text : texts)
    {
        EXPECT_EQ(detail::ParseNumberWithStream(text), ParseNumber(text)) << '"' << text << '"';
    }
    EXPECT_EQ(detail::ParseNumberWithStream("2.5E-2"), 0.025);
}
}
}
