#include "core/Compare.hpp"

#include <algorithm>
#include <cmath>

namespace gbva
{
namespace
{
constexpr double percent_per_ratio = 100.0;

const BenchmarkRun* FindByName(const std::vector<const BenchmarkRun*>& runs, const std::string& name)
{
    const auto found = std::ranges::find(runs, name, [](const BenchmarkRun* run) { return run->name; });
    return found == runs.end() ? nullptr : *found;
}

Comparison CompareRun(const BenchmarkRun& baseline_run, const BenchmarkRun* contender_run, const Metric& metric,
                      double noise_threshold_percent)
{
    Comparison comparison;
    comparison.name = baseline_run.name;
    comparison.baseline_value = MetricValue(baseline_run, metric);
    if (contender_run == nullptr)
    {
        comparison.change = ChangeKind::OnlyInBaseline;
        return comparison;
    }
    comparison.contender_value = MetricValue(*contender_run, metric);
    comparison.percent_change = PercentChange(*comparison.baseline_value, *comparison.contender_value);
    if (comparison.percent_change)
    {
        comparison.change = ClassifyChange(*comparison.percent_change, noise_threshold_percent, IsHigherBetter(metric));
    }
    return comparison;
}
}

Expected<std::vector<Comparison>, QueryError> CompareFiles(const BenchmarkFile& baseline,
                                                           const BenchmarkFile& contender, const Query& query,
                                                           double noise_threshold_percent)
{
    const auto baseline_runs = SelectRuns(baseline, query);
    if (!baseline_runs)
        return Unexpected(baseline_runs.error());
    const auto contender_runs = SelectRuns(contender, query);
    if (!contender_runs)
        return Unexpected(contender_runs.error());

    std::vector<Comparison> comparisons;
    for (const BenchmarkRun* baseline_run : *baseline_runs)
    {
        const BenchmarkRun* contender_run = FindByName(*contender_runs, baseline_run->name);
        comparisons.push_back(CompareRun(*baseline_run, contender_run, query.metric, noise_threshold_percent));
    }
    for (const BenchmarkRun* contender_run : *contender_runs)
    {
        if (FindByName(*baseline_runs, contender_run->name) != nullptr)
            continue;
        Comparison comparison;
        comparison.name = contender_run->name;
        comparison.contender_value = MetricValue(*contender_run, query.metric);
        comparison.change = ChangeKind::OnlyInContender;
        comparisons.push_back(std::move(comparison));
    }
    return comparisons;
}

std::optional<double> PercentChange(double baseline_value, double contender_value)
{
    if (baseline_value == 0.0 || !std::isfinite(baseline_value) || !std::isfinite(contender_value))
        return std::nullopt;
    return (contender_value - baseline_value) / std::abs(baseline_value) * percent_per_ratio;
}

bool IsHigherBetter(const Metric& metric)
{
    return !IsTimeMetric(metric);
}

ChangeKind ClassifyChange(double percent_change, double noise_threshold_percent, bool is_higher_better)
{
    if (std::abs(percent_change) <= noise_threshold_percent)
        return ChangeKind::Unchanged;
    const bool has_increased = percent_change > 0.0;
    return has_increased == is_higher_better ? ChangeKind::Faster : ChangeKind::Slower;
}
}
