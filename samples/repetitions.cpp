// Repeated runs and their aggregates, written to tests/fixtures/repetitions.json:
// every repetition plus the mean, median, stddev and cv (a percentage) entries, user-defined min and max
// statistics, aggregated counters, and a family that reports its aggregates only.
#include <benchmark/benchmark.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <numeric>
#include <string>
#include <vector>

namespace gbva::samples
{
namespace
{
constexpr int repetition_count = 5;
constexpr int aggregates_only_repetition_count = 3;
constexpr std::int64_t small_vector_size = 1024;
constexpr std::int64_t large_vector_size = 16384;
constexpr std::int64_t concatenated_piece_count = 64;
constexpr std::int64_t inserted_key_count = 256;

double ComputeMinimum(const std::vector<double>& values)
{
    return *std::ranges::min_element(values);
}

double ComputeMaximum(const std::vector<double>& values)
{
    return *std::ranges::max_element(values);
}

void BM_VectorAccumulate(benchmark::State& state)
{
    std::vector<double> values(static_cast<std::size_t>(state.range(0)));
    std::iota(values.begin(), values.end(), 0.0);
    for (auto iteration : state)
    {
        double sum = std::accumulate(values.begin(), values.end(), 0.0);
        benchmark::DoNotOptimize(sum);
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}
BENCHMARK(BM_VectorAccumulate)->Arg(small_vector_size)->Arg(large_vector_size)->Repetitions(repetition_count);

void BM_StringConcat(benchmark::State& state)
{
    const std::string piece = "piece";
    for (auto iteration : state)
    {
        std::string text;
        for (std::int64_t i = 0; i < state.range(0); ++i)
        {
            text += piece;
        }
        benchmark::DoNotOptimize(text);
    }
}
BENCHMARK(BM_StringConcat)
    ->Arg(concatenated_piece_count)
    ->Repetitions(repetition_count)
    ->ComputeStatistics("min", ComputeMinimum)
    ->ComputeStatistics("max", ComputeMaximum);

void BM_MapInsert(benchmark::State& state)
{
    for (auto iteration : state)
    {
        std::map<std::int64_t, std::int64_t> values;
        for (std::int64_t key = 0; key < state.range(0); ++key)
        {
            values.emplace(key, key);
        }
        benchmark::DoNotOptimize(values);
    }
}
BENCHMARK(BM_MapInsert)
    ->Arg(inserted_key_count)
    ->Repetitions(aggregates_only_repetition_count)
    ->ReportAggregatesOnly(true);
}
}
