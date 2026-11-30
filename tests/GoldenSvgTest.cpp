// Renders each chart kind from a fixture and compares it with tests/golden/*.svg byte for byte.
// Set GBVA_UPDATE_GOLDEN=1 to rewrite the golden files, then review the diff before committing.
#include "TestSupport.hpp"

#include "chart/Builders.hpp"
#include "chart/SvgWriter.hpp"
#include "chart/TextMetrics.hpp"
#include "core/Units.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <fstream>
#include <string>
#include <string_view>

namespace gbva::tests
{
namespace
{
struct GoldenCase
{
    std::string_view golden_name;
    std::string_view fixture_file_name;
    chart::ChartRequest (*make_request)();
    chart::SvgOptions svg_options;
};

chart::ChartRequest MakeRequest(chart::ChartKind kind, std::string_view metric_key, std::string name_filter = {})
{
    chart::ChartRequest request;
    request.kind = kind;
    request.query.metric = ParseMetric(metric_key);
    request.query.name_filter = std::move(name_filter);
    return request;
}

chart::SvgOptions MakeSvgOptions(chart::ThemeKind theme, bool is_transparent,
                                 chart::TextMode text_mode = chart::TextMode::Text)
{
    chart::SvgOptions options;
    options.theme = theme;
    options.transparent_background = is_transparent;
    options.text_mode = text_mode;
    return options;
}

chart::SvgOptions WithTooltips(chart::SvgOptions options)
{
    options.includes_tooltips = true;
    return options;
}

std::size_t CountOccurrences(std::string_view text, std::string_view searched_text)
{
    std::size_t occurrences = 0;
    for (std::size_t position = text.find(searched_text); position != std::string_view::npos;
         position = text.find(searched_text, position + 1))
    {
        ++occurrences;
    }
    return occurrences;
}

chart::ChartRequest RepeatedBars()
{
    return MakeRequest(chart::ChartKind::Bar, "cpu_time", "BM_VectorAccumulate|BM_StringConcat");
}

chart::ChartRequest HorizontalBars()
{
    chart::ChartRequest request = MakeRequest(chart::ChartKind::Bar, "cpu_time", "/4096$");
    request.options.horizontal_bars = true;
    request.options.title = "Sorting and searching 4096 ints";
    return request;
}

chart::ChartRequest ScalingLines()
{
    return MakeRequest(chart::ChartKind::Scaling, "cpu_time", "Sort");
}

chart::ChartRequest ThroughputLines()
{
    chart::ChartRequest request = MakeRequest(chart::ChartKind::Counter, "bytes_per_second");
    request.options.legend_position = chart::LegendPosition::Bottom;
    return request;
}

chart::ChartRequest ArgumentGroupedBars()
{
    chart::ChartRequest request = MakeRequest(chart::ChartKind::Bar, "real_time", "^BM_ContainerPushBack");
    request.options.bar_grouping = chart::BarGrouping::Argument;
    request.options.legend_position = chart::LegendPosition::Right;
    request.options.y_scale = chart::AxisScale::Log10;
    return request;
}

chart::ChartRequest RotatedLabels()
{
    return MakeRequest(chart::ChartKind::Bar, "cpu_time", "^BM_(EmptyLoop|StringEquals|ContainerPushBack<std::list)");
}

chart::ChartRequest LabelledBars()
{
    chart::ChartRequest request = RepeatedBars();
    request.options.show_value_labels = true;
    return request;
}

chart::ChartRequest LabelledHorizontalBars()
{
    chart::ChartRequest request = HorizontalBars();
    request.options.show_value_labels = true;
    return request;
}

std::vector<GoldenCase> GoldenCases()
{
    return {
        {"bar_repetitions_auto", "repetitions.json", RepeatedBars, MakeSvgOptions(chart::ThemeKind::Auto, true)},
        {"bar_horizontal_light", "scaling.json", HorizontalBars, MakeSvgOptions(chart::ThemeKind::Light, false)},
        {"scaling_log2_auto", "scaling.json", ScalingLines, MakeSvgOptions(chart::ThemeKind::Auto, true)},
        {"throughput_publication", "counters.json", ThroughputLines,
         MakeSvgOptions(chart::ThemeKind::Publication, true)},
        {"bar_by_argument_log_dark", "arguments.json", ArgumentGroupedBars,
         MakeSvgOptions(chart::ThemeKind::Dark, false)},
        {"bar_rotated_labels", "arguments.json", RotatedLabels, MakeSvgOptions(chart::ThemeKind::Auto, true)},
        {"bar_text_as_paths", "scaling.json", HorizontalBars,
         MakeSvgOptions(chart::ThemeKind::Auto, true, chart::TextMode::Paths)},
        {"bar_value_labels_auto", "repetitions.json", LabelledBars, MakeSvgOptions(chart::ThemeKind::Auto, true)},
        {"bar_horizontal_value_labels_light", "scaling.json", LabelledHorizontalBars,
         MakeSvgOptions(chart::ThemeKind::Light, false)},
        {"bar_tooltips_auto", "repetitions.json", RepeatedBars,
         WithTooltips(MakeSvgOptions(chart::ThemeKind::Auto, true))},
        {"scaling_tooltips_auto", "scaling.json", ScalingLines,
         WithTooltips(MakeSvgOptions(chart::ThemeKind::Auto, true))},
    };
}

std::filesystem::path GoldenPath(std::string_view golden_name)
{
    return std::filesystem::path(GBVA_GOLDEN_DIR) / (std::string(golden_name) + ".svg");
}

bool ShouldUpdateGoldenFiles()
{
    const char* update_flag = std::getenv("GBVA_UPDATE_GOLDEN");
    return update_flag != nullptr && std::string_view(update_flag) == "1";
}

std::size_t FirstDifferentLine(std::string_view actual, std::string_view expected)
{
    std::size_t line_number = 1;
    for (std::size_t i = 0; i < std::min(actual.size(), expected.size()); ++i)
    {
        if (actual[i] != expected[i])
            return line_number;
        if (actual[i] == '\n')
            ++line_number;
    }
    return line_number;
}

std::string RenderGoldenCase(const GoldenCase& golden_case)
{
    const BenchmarkFile file = LoadFixture(golden_case.fixture_file_name);
    const auto spec = chart::BuildChart(file, golden_case.make_request());
    EXPECT_TRUE(spec.has_value()) << (spec ? std::string() : spec.error());
    return spec ? chart::WriteSvg(*spec, golden_case.svg_options) : std::string();
}

// Compares with the golden file, or rewrites it with GBVA_UPDATE_GOLDEN=1 and skips the test.
void ExpectMatchesGoldenFile(const std::string& svg, std::string_view golden_name)
{
    if (ShouldUpdateGoldenFiles())
    {
        std::ofstream(GoldenPath(golden_name), std::ios::binary) << svg;
        GTEST_SKIP() << "golden file rewritten";
    }
    const std::string golden_svg = ReadTextFile(GoldenPath(golden_name));
    ASSERT_FALSE(golden_svg.empty()) << "missing golden file; run with GBVA_UPDATE_GOLDEN=1";
    EXPECT_TRUE(svg == golden_svg) << "first difference at line " << FirstDifferentLine(svg, golden_svg);
}

std::string RenderCompareChart(bool is_horizontal, bool shows_value_labels)
{
    chart::ChartRequest request = MakeRequest(chart::ChartKind::Compare, "cpu_time");
    request.options.horizontal_bars = is_horizontal;
    request.options.show_value_labels = shows_value_labels;
    request.options.legend_position = chart::LegendPosition::Bottom;
    const auto spec =
        chart::BuildCompareChart(LoadFixture("compare_before.json"), LoadFixture("compare_after.json"), request);
    EXPECT_TRUE(spec.has_value()) << (spec ? std::string() : spec.error());
    return spec ? chart::WriteSvg(*spec, MakeSvgOptions(chart::ThemeKind::Auto, true)) : std::string();
}

class GoldenSvgTest : public testing::TestWithParam<GoldenCase>
{
};

TEST_P(GoldenSvgTest, MatchesTheReviewedFile)
{
    const GoldenCase& golden_case = GetParam();
    const std::string svg = RenderGoldenCase(golden_case);
    ASSERT_FALSE(svg.empty());
    ExpectMatchesGoldenFile(svg, golden_case.golden_name);
}

TEST_P(GoldenSvgTest, IsWellFormedAndStable)
{
    const std::string svg = RenderGoldenCase(GetParam());

    EXPECT_TRUE(svg.starts_with(R"(<?xml version="1.0" encoding="UTF-8"?>)"));
    EXPECT_TRUE(svg.ends_with("</svg>\n"));
    const auto count = [&svg](std::string_view text)
    {
        std::size_t occurrences = 0;
        for (std::size_t position = svg.find(text); position != std::string::npos;
             position = svg.find(text, position + 1))
        {
            ++occurrences;
        }
        return occurrences;
    };
    EXPECT_EQ(count("<g "), count("</g>"));
    EXPECT_EQ(count("<text "), count("</text>"));
    EXPECT_EQ(svg, RenderGoldenCase(GetParam()));
}

INSTANTIATE_TEST_SUITE_P(Charts, GoldenSvgTest, testing::ValuesIn(GoldenCases()),
                         [](const testing::TestParamInfo<GoldenCase>& parameter_info)
                         { return std::string(parameter_info.param.golden_name); });

TEST(GoldenSvgTest, CompareChartMatchesTheReviewedFile)
{
    const std::string svg = RenderCompareChart(true, false);
    ASSERT_FALSE(svg.empty());
    ExpectMatchesGoldenFile(svg, "compare_auto");
}

// Vertical, so the labels of negative changes go below their bars.
TEST(GoldenSvgTest, LabelledVerticalCompareChartMatchesTheReviewedFile)
{
    const std::string svg = RenderCompareChart(false, true);
    ASSERT_FALSE(svg.empty());
    ExpectMatchesGoldenFile(svg, "compare_vertical_value_labels");
}

TEST(SvgWriterTest, EscapesBenchmarkNames)
{
    EXPECT_EQ(chart::EscapeXml(R"(BM_Foo<int> & "x" 'y')"), "BM_Foo&lt;int&gt; &amp; &quot;x&quot; &apos;y&apos;");
}

TEST(SvgWriterTest, LeavesTheBackgroundOutWhenTransparent)
{
    const BenchmarkFile file = LoadFixture("scaling.json");
    const auto spec = chart::BuildChart(file, ScalingLines());
    ASSERT_TRUE(spec.has_value());

    EXPECT_EQ(chart::WriteSvg(*spec, MakeSvgOptions(chart::ThemeKind::Auto, true)).find("gbva-background\" "),
              std::string::npos);
    EXPECT_NE(
        chart::WriteSvg(*spec, MakeSvgOptions(chart::ThemeKind::Auto, false)).find("<rect class=\"gbva-background\""),
        std::string::npos);
}

TEST(SvgWriterTest, FollowsTheColorSchemeOnlyWithTheAutoTheme)
{
    const BenchmarkFile file = LoadFixture("scaling.json");
    const auto spec = chart::BuildChart(file, ScalingLines());
    ASSERT_TRUE(spec.has_value());

    EXPECT_NE(chart::WriteSvg(*spec, MakeSvgOptions(chart::ThemeKind::Auto, true)).find("prefers-color-scheme: dark"),
              std::string::npos);
    EXPECT_EQ(chart::WriteSvg(*spec, MakeSvgOptions(chart::ThemeKind::Light, true)).find("prefers-color-scheme"),
              std::string::npos);
}

TEST(SvgWriterTest, WritesTooltipsOnlyWhenAsked)
{
    const BenchmarkFile file = LoadFixture("scaling.json");
    const auto spec = chart::BuildChart(file, HorizontalBars());
    ASSERT_TRUE(spec.has_value()) << spec.error();
    const std::string plain_svg = chart::WriteSvg(*spec, MakeSvgOptions(chart::ThemeKind::Auto, true));
    const std::string svg = chart::WriteSvg(*spec, WithTooltips(MakeSvgOptions(chart::ThemeKind::Auto, true)));

    // Only the chart's own title, and no hover rules, without the option.
    EXPECT_EQ(CountOccurrences(plain_svg, "<title"), 1U);
    EXPECT_EQ(plain_svg.find("gbva-hit"), std::string::npos);
    constexpr std::size_t bar_count = 6;
    EXPECT_EQ(CountOccurrences(svg, R"(<rect class="gbva-hit")"), bar_count);
    EXPECT_EQ(CountOccurrences(svg, "<title"), bar_count + 1);
    EXPECT_NE(svg.find(".gbva-hit:hover{"), std::string::npos);
}

// The same text as the GUI's tooltip: the benchmark, then one line per detail.
TEST(SvgWriterTest, WritesTheDetailsOfEachBarInItsTooltip)
{
    const BenchmarkFile file = LoadFixture("scaling.json");
    const auto spec = chart::BuildChart(file, HorizontalBars());
    ASSERT_TRUE(spec.has_value()) << spec.error();
    const std::string svg = chart::WriteSvg(*spec, WithTooltips(MakeSvgOptions(chart::ThemeKind::Light, true)));

    const BenchmarkRun* run = FindRunByName(file, "BM_StdSort/4096");
    ASSERT_NE(run, nullptr);
    const std::string expected_start =
        "<title>BM_StdSort/4096&#10;CPU time: " + FormatDuration(run->cpu_time_nanoseconds) +
        "&#10;Real time: " + FormatDuration(run->real_time_nanoseconds) +
        "&#10;Iterations: " + std::to_string(run->iteration_count);
    EXPECT_NE(svg.find(expected_start), std::string::npos) << expected_start;
}

// Fitted complexity curves have no markers, so they have no tooltips either, as in the GUI.
TEST(SvgWriterTest, WritesTooltipsOnMarkersButNotOnFittedCurves)
{
    const BenchmarkFile file = LoadFixture("scaling.json");
    const auto spec = chart::BuildChart(file, ScalingLines());
    ASSERT_TRUE(spec.has_value()) << spec.error();
    const std::string svg = chart::WriteSvg(*spec, WithTooltips(MakeSvgOptions(chart::ThemeKind::Auto, true)));

    std::size_t marker_count = 0;
    for (const chart::Series& series : spec->series)
    {
        if (series.kind == chart::SeriesKind::LineWithMarkers)
            marker_count += series.points.size();
    }
    ASSERT_GT(marker_count, 0U);
    ASSERT_TRUE(std::ranges::any_of(spec->series, &chart::Series::is_dashed));
    EXPECT_EQ(CountOccurrences(svg, R"(<circle class="gbva-hit")"), marker_count);
    EXPECT_EQ(CountOccurrences(svg, "<title"), marker_count + 1);
}

TEST(TextMetricsTest, MeasuresTheEmbeddedFont)
{
    const chart::FontMetrics& font = chart::EmbeddedFontMetrics();
    constexpr double font_size = 16.0;
    ASSERT_TRUE(font.IsValid());

    EXPECT_GT(font.MeasureWidth("WWW", font_size), font.MeasureWidth("iii", font_size));
    EXPECT_GT(font.Ascent(font_size), font.Descent(font_size));
    EXPECT_NEAR(font.MeasureWidth("", font_size), 0.0, 1e-9);
    EXPECT_TRUE(font.OutlinePath("µs", 0.0, font_size, font_size).starts_with("M"));
}

TEST(TextMetricsTest, DecodesUtf8)
{
    EXPECT_EQ(chart::DecodeUtf8("aµ"), std::u32string(U"aµ"));
    EXPECT_EQ(chart::DecodeUtf8("\xFF"), std::u32string(U"�"));
    EXPECT_EQ(chart::FormatCoordinate(12.5), "12.5");
    EXPECT_EQ(chart::FormatCoordinate(-0.001), "0");
    EXPECT_EQ(chart::FormatCoordinate(3.0), "3");
}
}
}
