#include "chart/BuilderSupport.hpp"

#include "core/Compare.hpp"
#include "core/Paths.hpp"

#include <algorithm>
#include <array>
#include <format>

namespace gbva::chart
{
namespace
{
constexpr std::size_t faster_series_index = 0;
constexpr std::size_t slower_series_index = 1;
constexpr std::size_t unchanged_series_index = 2;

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
}

Expected<ChartSpec, std::string> BuildCompareChart(const BenchmarkFile& baseline, const BenchmarkFile& contender,
                                                   const ChartRequest& request)
{
    const double noise_threshold_percent = request.options.noise_threshold_percent;
    const auto comparisons = CompareFiles(baseline, contender, request.query, noise_threshold_percent);
    if (!comparisons)
        return Unexpected(comparisons.error().message);

    ChartSpec spec;
    std::array<Series, 3> change_series = {
        MakeChangeSeries("Faster", ColorRole::Faster), MakeChangeSeries("Slower", ColorRole::Slower),
        MakeChangeSeries(std::format("Within ±{:g}%", noise_threshold_percent), ColorRole::Unchanged)};
    for (const Comparison& comparison : *comparisons)
    {
        if (!comparison.percent_change)
            continue;
        const auto category_index = static_cast<double>(spec.x_axis.categories.size());
        change_series[SeriesIndexFor(comparison.change)].points.push_back(
            {category_index, *comparison.percent_change, {}, {}});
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
    spec.x_axis.title = "Benchmark";
    spec.y_axis.title = std::format("Change in {}", DescribeMetric(request.query.metric));
    spec.y_axis.unit = "%";
    spec.title = std::format("{} vs {}", FileLabel(contender, "contender"), FileLabel(baseline, "baseline"));
    spec.subtitle = DescribeCounts(*comparisons, noise_threshold_percent);
    detail::ApplyTitles(request.options, spec);
    return spec;
}
}
