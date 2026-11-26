// A baseline and a contender run with known differences, written to tests/fixtures/compare_before.json and
// compare_after.json: built twice, with GBVA_SAMPLE_VARIANT 0 (baseline) and 1 (contender). The contender does half
// the work in BM_Faster, twice the work in BM_Slower, the same work in BM_Unchanged and three quarters of it in
// BM_Scaled; each file also has one benchmark the other lacks.
#include <benchmark/benchmark.h>

#include <cstdint>
#include <numeric>
#include <vector>

#ifndef GBVA_SAMPLE_VARIANT
#error "Build compare.cpp with GBVA_SAMPLE_VARIANT=0 (baseline) or 1 (contender)"
#endif

namespace gbva::samples
{
namespace
{
constexpr bool is_contender = GBVA_SAMPLE_VARIANT == 1;
constexpr std::int64_t base_work = 4096;
constexpr std::int64_t faster_work = is_contender ? base_work / 2 : base_work;
constexpr std::int64_t slower_work = is_contender ? base_work * 2 : base_work;
constexpr std::int64_t scaled_work_numerator = is_contender ? 3 : 4;
constexpr std::int64_t scaled_work_denominator = 4;
constexpr std::int64_t smallest_scaled_size = 1024;
constexpr std::int64_t largest_scaled_size = 8192;

void SumVector(benchmark::State& state, std::int64_t work)
{
    std::vector<std::int64_t> values(static_cast<std::size_t>(work));
    std::iota(values.begin(), values.end(), std::int64_t{0});
    for (auto iteration : state)
    {
        std::int64_t sum = std::accumulate(values.begin(), values.end(), std::int64_t{0});
        benchmark::DoNotOptimize(sum);
    }
}

void BM_Faster(benchmark::State& state)
{
    SumVector(state, faster_work);
}
BENCHMARK(BM_Faster);

void BM_Slower(benchmark::State& state)
{
    SumVector(state, slower_work);
}
BENCHMARK(BM_Slower);

void BM_Unchanged(benchmark::State& state)
{
    SumVector(state, base_work);
}
BENCHMARK(BM_Unchanged);

void BM_Scaled(benchmark::State& state)
{
    SumVector(state, state.range(0) * scaled_work_numerator / scaled_work_denominator);
}
BENCHMARK(BM_Scaled)->Range(smallest_scaled_size, largest_scaled_size);

#if GBVA_SAMPLE_VARIANT == 0
void BM_OnlyInBaseline(benchmark::State& state)
{
    SumVector(state, base_work);
}
BENCHMARK(BM_OnlyInBaseline);
#else
void BM_OnlyInContender(benchmark::State& state)
{
    SumVector(state, base_work);
}
BENCHMARK(BM_OnlyInContender);
#endif
}
}
