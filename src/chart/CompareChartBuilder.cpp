#include "chart/BuilderSupport.hpp"

#include "core/Compare.hpp"
#include "core/Paths.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <utility>

namespace gbva::chart
{
namespace
{
constexpr std::size_t faster_series_index = 0;
constexpr std::size_t slower_series_index = 1;
constexpr std::size_t unchanged_series_index = 2;
constexpr std::size_t change_series_count = 3;

Series MakeChangeSeries(std::string name, ColorRole color_role)
{
    Series series;
    series.name = std::move(name);
    series.kind = SeriesKind::Bars;
    series.color_role = color_role;
    return series;
}

std::size_t SeriesIndexFor(ChangeKind change)
{
    switch (change)
    {
        case ChangeKind::Faster:
            return faster_series_index;
        case ChangeKind::Slower:
            return slower_series_index;
        default:
            return unchanged_series_index;
    }
}

std::size_t CountChanges(const std::vector<Comparison>& comparisons, ChangeKind change)
{
    return static_cast<std::size_t>(std::ranges::count(comparisons, change, &Comparison::change));
}

std::string DescribeCounts(const std::vector<Comparison>& comparisons, double noise_threshold_percent)
{
    std::string description =
        std::format("{} faster, {} slower, {} within ±{:g}%", CountChanges(comparisons, ChangeKind::Faster),
                    CountChanges(comparisons, ChangeKind::Slower), CountChanges(comparisons, ChangeKind::Unchanged),
                    noise_threshold_percent);
    const std::size_t only_baseline_count = CountChanges(comparisons, ChangeKind::OnlyInBaseline);
    const std::size_t only_contender_count = CountChanges(comparisons, ChangeKind::OnlyInContender);
    if (only_baseline_count > 0)
        description += std::format(", {} only in the baseline", only_baseline_count);
    if (only_contender_count > 0)
        description += std::format(", {} only in the contender", only_contender_count);
    return description;
}

std::string FileLabel(const BenchmarkFile& file, std::string_view fallback)
{
    const std::string stem = PathToUtf8(file.source_path.stem());
    return stem.empty() ? std::string(fallback) : stem;
}

// Changes read as "+12.3" and "-4.56": the sign is the point of a comparison.
std::string FormatSignedNumber(double value)
{
    return value > 0.0 ? "+" + FormatNumber(value) : FormatNumber(value);
}

Point MakeChangePoint(const Comparison& comparison, double category_index, const Metric& metric,
                      const std::string& result)
{
    Point point;
    point.x = category_index;
    point.y = comparison.percent_change.value_or(0.0);
    point.value_label = FormatSignedNumber(point.y);
    point.benchmark_name = comparison.name;
    for (const auto& [name, value] :
         {std::pair{"Baseline", comparison.baseline_value}, std::pair{"Contender", comparison.contender_value}})
    {
        if (value)
            point.details.push_back({name, FormatMetricValue(metric, *value)});
    }
    point.details.push_back({"Change", point.value_label + "%"});
    point.details.push_back({"Result", result});
    return point;
}
}

Expected<ChartSpec, std::string> BuildCompareChart(const BenchmarkFile& baseline, const BenchmarkFile& contender,
                                                   const ChartRequest& request)
{
    const double noise_threshold_percent = request.options.noise_threshold_percent;
    const auto comparisons = CompareFiles(baseline, contender, request.query, noise_threshold_percent);
    if (!comparisons)
        return Unexpected(comparisons.error().message);

    ChartSpec spec;
    std::array<Series, change_series_count> change_series = {
        MakeChangeSeries("Faster", ColorRole::Faster), MakeChangeSeries("Slower", ColorRole::Slower),
        MakeChangeSeries(std::format("Within ±{:g}%", noise_threshold_percent), ColorRole::Unchanged)};
    for (const Comparison& comparison : *comparisons)
    {
        if (!comparison.percent_change)
            continue;
        const auto category_index = static_cast<double>(spec.x_axis.categories.size());
        Series& series = change_series[SeriesIndexFor(comparison.change)];
        series.points.push_back(MakeChangePoint(comparison, category_index, request.query.metric, series.name));
        spec.x_axis.categories.push_back(comparison.name);
    }
    if (spec.x_axis.categories.empty())
    {
        return Unexpected(std::format("No benchmark appears in both files with a value for {}.",
                                      DescribeMetric(request.query.metric)));
    }
    for (Series& series : change_series)
    {
        if (!series.points.empty())
            spec.series.push_back(std::move(series));
    }

    spec.bars_share_slot = true;
    spec.horizontal_bars = request.options.horizontal_bars;
    spec.shows_value_labels = request.options.show_value_labels;
    spec.x_axis.title = "Benchmark";
    spec.y_axis.title = std::format("Change in {}", DescribeMetric(request.query.metric));
    spec.y_axis.unit = "%";
    spec.title = std::format("{} vs {}", FileLabel(contender, "contender"), FileLabel(baseline, "baseline"));
    spec.subtitle = DescribeCounts(*comparisons, noise_threshold_percent);
    detail::ApplyTitles(request.options, spec);
    return spec;
}
}
