// Scaling with input size and asymptotic complexity, written to tests/fixtures/scaling.json:
// each family runs over a range of sizes and reports a BigO and an RMS entry, for the explicit
// complexities N, NlgN, N^2 and lgN and for a lambda complexity, which Google Benchmark prints as f(N).
#include <benchmark/benchmark.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <random>
#include <vector>

namespace gbva::samples
{
namespace
{
constexpr std::uint32_t random_seed = 20261126;
constexpr int size_range_multiplier = 4;
constexpr std::int64_t smallest_input_size = 64;
constexpr std::int64_t largest_input_size = 1 << 16;
constexpr std::int64_t largest_quadratic_input_size = 4096;

// Values are never negative, so searching for a negative value always scans everything.
constexpr int absent_value = -1;

// A fixed seed gives every run, and every regeneration of the fixtures, the same input.
std::vector<int> MakeRandomValues(std::int64_t value_count)
{
    std::mt19937 generator(random_seed); // NOLINT(bugprone-random-generator-seed)
    std::uniform_int_distribution<int> distribution(0, std::numeric_limits<int>::max());
    std::vector<int> values(static_cast<std::size_t>(value_count));
    std::ranges::generate(values, [&generator, &distribution] { return distribution(generator); });
    return values;
}

void InsertionSort(std::vector<int>& values)
{
    for (std::size_t i = 1; i < values.size(); ++i)
    {
        const int inserted_value = values[i];
        std::size_t insert_position = i;
        while (insert_position > 0 && values[insert_position - 1] > inserted_value)
        {
            values[insert_position] = values[insert_position - 1];
            --insert_position;
        }
        values[insert_position] = inserted_value;
    }
}

void BM_StdSort(benchmark::State& state)
{
    const std::vector<int> input = MakeRandomValues(state.range(0));
    for (auto iteration : state)
    {
        std::vector<int> values = input;
        std::ranges::sort(values);
        benchmark::DoNotOptimize(values.data());
    }
    state.SetComplexityN(state.range(0));
}
BENCHMARK(BM_StdSort)
    ->RangeMultiplier(size_range_multiplier)
    ->Range(smallest_input_size, largest_input_size)
    ->Unit(benchmark::kMicrosecond)
    ->Complexity(benchmark::oNLogN);

void BM_StdStableSort(benchmark::State& state)
{
    const std::vector<int> input = MakeRandomValues(state.range(0));
    for (auto iteration : state)
    {
        std::vector<int> values = input;
        std::ranges::stable_sort(values);
        benchmark::DoNotOptimize(values.data());
    }
    state.SetComplexityN(state.range(0));
}
BENCHMARK(BM_StdStableSort)
    ->RangeMultiplier(size_range_multiplier)
    ->Range(smallest_input_size, largest_input_size)
    ->Unit(benchmark::kMicrosecond)
    ->Complexity(benchmark::oNLogN);

void BM_InsertionSort(benchmark::State& state)
{
    const std::vector<int> input = MakeRandomValues(state.range(0));
    for (auto iteration : state)
    {
        std::vector<int> values = input;
        InsertionSort(values);
        benchmark::DoNotOptimize(values.data());
    }
    state.SetComplexityN(state.range(0));
}
BENCHMARK(BM_InsertionSort)
    ->RangeMultiplier(size_range_multiplier)
    ->Range(smallest_input_size, largest_quadratic_input_size)
    ->Unit(benchmark::kMicrosecond)
    ->Complexity(benchmark::oNSquared);

void BM_LinearSearch(benchmark::State& state)
{
    const std::vector<int> values = MakeRandomValues(state.range(0));
    for (auto iteration : state)
    {
        auto found_position = std::ranges::find(values, absent_value);
        benchmark::DoNotOptimize(found_position);
    }
    state.SetComplexityN(state.range(0));
}
BENCHMARK(BM_LinearSearch)
    ->RangeMultiplier(size_range_multiplier)
    ->Range(smallest_input_size, largest_input_size)
    ->Complexity(benchmark::oN);

void BM_BinarySearch(benchmark::State& state)
{
    std::vector<int> values = MakeRandomValues(state.range(0));
    std::ranges::sort(values);
    for (auto iteration : state)
    {
        bool is_found = std::ranges::binary_search(values, absent_value);
        benchmark::DoNotOptimize(is_found);
    }
    state.SetComplexityN(state.range(0));
}
BENCHMARK(BM_BinarySearch)
    ->RangeMultiplier(size_range_multiplier)
    ->Range(smallest_input_size, largest_input_size)
    ->Complexity(benchmark::oLogN);

void BM_NthElement(benchmark::State& state)
{
    const std::vector<int> input = MakeRandomValues(state.range(0));
    for (auto iteration : state)
    {
        std::vector<int> values = input;
        std::ranges::nth_element(values, values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2));
        benchmark::DoNotOptimize(values.data());
    }
    state.SetComplexityN(state.range(0));
}
BENCHMARK(BM_NthElement)
    ->RangeMultiplier(size_range_multiplier)
    ->Range(smallest_input_size, largest_input_size)
    ->Unit(benchmark::kMicrosecond)
    ->Complexity([](benchmark::ComplexityN input_size) { return static_cast<double>(input_size); });
}
}
