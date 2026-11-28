#include "TestSupport.hpp"

#include "chart/Builders.hpp"
#include "chart/Layout.hpp"
#include "chart/TextMetrics.hpp"
#include "chart/Theme.hpp"

#include <gtest/gtest.h>

namespace gbva::tests
{
namespace
{
constexpr double chart_width = 800.0;
constexpr double chart_height = 450.0;

chart::ChartRequest MakeLabelledRequest(chart::ChartKind kind, std::string name_filter = {})
{
    chart::ChartRequest request;
    request.kind = kind;
    request.query.metric = ParseMetric("cpu_time");
    request.query.name_filter = std::move(name_filter);
    request.options.show_value_labels = true;
    return request;
}

// Checks the far edge of every value label, along the value axis, against the plot area.
void ExpectValueLabelsInsidePlot(const chart::ChartSpec& spec)
{
    const chart::Theme& theme = chart::GetTheme(chart::ThemeKind::Auto);
    const chart::FontMetrics& font = chart::EmbeddedFontMetrics();
    const chart::ChartLayout layout = chart::ComputeLayout(spec, theme, font, chart_width, chart_height);
    const chart::Rect& plot = layout.plot_area;
    const chart::AxisMap& value_map = spec.horizontal_bars ? layout.bottom_axis.map : layout.left_axis.map;
    const double gap = chart::layout_constants::value_label_gap;
    for (const chart::Series& series : spec.series)
    {
        for (const chart::Point& point : series.points)
        {
            const double end = value_map.ToPixel(chart::ValueLabelAnchor(point));
            const double direction = point.y < 0.0 ? -1.0 : 1.0;
            if (spec.horizontal_bars)
            {
                const double label_width = font.MeasureWidth(point.value_label, theme.tick_font_size) + gap;
                const double label_edge = end + direction * label_width;
                EXPECT_GE(label_edge, plot.left) << point.benchmark_name;
                EXPECT_LE(label_edge, plot.Right()) << point.benchmark_name;
            }
            else
            {
                // Pixel y grows downwards.
                const double label_edge = end - direction * (font.Ascent(theme.tick_font_size) + gap);
                EXPECT_GE(label_edge, plot.top) << point.benchmark_name;
                EXPECT_LE(label_edge, plot.Bottom()) << point.benchmark_name;
            }
        }
    }
}

TEST(LayoutTest, KeepsValueLabelsOfVerticalBarsInsideThePlot)
{
    const auto spec = chart::BuildChart(LoadFixture("repetitions.json"),
                                        MakeLabelledRequest(chart::ChartKind::Bar, "BM_VectorAccumulate"));
    ASSERT_TRUE(spec.has_value()) << spec.error();
    ExpectValueLabelsInsidePlot(*spec);
}

TEST(LayoutTest, KeepsValueLabelsOfHorizontalBarsInsideThePlot)
{
    chart::ChartRequest request = MakeLabelledRequest(chart::ChartKind::Bar, "/4096$");
    request.options.horizontal_bars = true;
    const auto spec = chart::BuildChart(LoadFixture("scaling.json"), request);
    ASSERT_TRUE(spec.has_value()) << spec.error();
    ExpectValueLabelsInsidePlot(*spec);
}

TEST(LayoutTest, KeepsValueLabelsOnALogAxisInsideThePlot)
{
    chart::ChartRequest request = MakeLabelledRequest(chart::ChartKind::Bar, "^BM_ContainerPushBack");
    request.options.bar_grouping = chart::BarGrouping::Argument;
    request.options.y_scale = chart::AxisScale::Log10;
    const auto spec = chart::BuildChart(LoadFixture("arguments.json"), request);
    ASSERT_TRUE(spec.has_value()) << spec.error();
    ExpectValueLabelsInsidePlot(*spec);
}

TEST(LayoutTest, KeepsValueLabelsOfNegativeChangesInsideThePlot)
{
    const BenchmarkFile baseline = LoadFixture("compare_before.json");
    const BenchmarkFile contender = LoadFixture("compare_after.json");
    for (const bool is_horizontal : {true, false})
    {
        chart::ChartRequest request = MakeLabelledRequest(chart::ChartKind::Compare);
        request.options.horizontal_bars = is_horizontal;
        const auto spec = chart::BuildCompareChart(baseline, contender, request);
        ASSERT_TRUE(spec.has_value()) << spec.error();
        ExpectValueLabelsInsidePlot(*spec);
    }
}
}
}
