#pragma once

#include "core/Expected.hpp"
#include "core/Model.hpp"
#include "core/Query.hpp"

#include <optional>
#include <string>
#include <vector>

namespace gbva
{
enum class ChangeKind
{
    Faster,
    Slower,
    Unchanged, // within the noise threshold
    OnlyInBaseline,
    OnlyInContender
};

struct Comparison
{
    std::string name; // the run name, with the aggregate suffix when comparing aggregates
    std::optional<double> baseline_value;
    std::optional<double> contender_value;
    std::optional<double> percent_change; // (contender - baseline) / baseline * 100
    ChangeKind change = ChangeKind::Unchanged;
};

// Matches the runs both queries select by name: baseline order first, then runs only in the contender.
Expected<std::vector<Comparison>, QueryError> CompareFiles(const BenchmarkFile& baseline,
                                                           const BenchmarkFile& contender, const Query& query,
                                                           double noise_threshold_percent);

std::optional<double> PercentChange(double baseline_value, double contender_value);

// Times are better when lower; throughput and counters when higher.
bool IsHigherBetter(const Metric& metric);
ChangeKind ClassifyChange(double percent_change, double noise_threshold_percent, bool is_higher_better);
}
