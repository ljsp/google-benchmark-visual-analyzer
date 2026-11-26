// Argument forms and run-name modifiers, written to tests/fixtures/arguments.json:
// a plain benchmark, one range, two ranges, named arguments, a captured argument, a templated family,
// threads, the min_time, min_warmup_time, iterations, process_time, real_time and manual_time suffixes,
// and the ns, us, ms and s time units.
#include <benchmark/benchmark.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <deque>
#include <list>
#include <mutex>
#include <numeric>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace gbva::samples
{
namespace
{
constexpr std::int64_t shortest_string_length = 8;
constexpr std::int64_t longest_string_length = 8 << 10;

constexpr std::int64_t shortest_haystack_length = 64;
constexpr std::int64_t longest_haystack_length = 4096;
constexpr std::int64_t shortest_needle_length = 1;
constexpr std::int64_t longest_needle_length = 16;

constexpr std::int64_t small_map_size = 64;
constexpr std::int64_t large_map_size = 4096;
constexpr std::int64_t all_lookups_miss_percent = 0;
constexpr std::int64_t all_lookups_hit_percent = 100;
constexpr std::int64_t percent_scale = 100;
constexpr std::int64_t lookup_count = 256;

constexpr int container_range_multiplier = 4;
constexpr std::int64_t smallest_container_size = 64;
constexpr std::int64_t largest_container_size = 4096;

constexpr int max_thread_count = 4;

constexpr std::int64_t compared_string_length = 1024;
constexpr double compare_min_time_seconds = 0.25;
constexpr double compare_min_warmup_time_seconds = 0.05;

constexpr std::int64_t summed_vector_size = 4096;
constexpr benchmark::IterationCount fixed_iteration_count = 1000;

constexpr std::int64_t reversed_vector_size = 1024;

void BM_EmptyLoop(benchmark::State& state)
{
    for (auto iteration : state)
    {
        benchmark::ClobberMemory();
    }
}
BENCHMARK(BM_EmptyLoop);

void BM_StringCopy(benchmark::State& state)
{
    const std::string source(static_cast<std::size_t>(state.range(0)), 'x');
    for (auto iteration : state)
    {
        std::string copy(source);
        benchmark::DoNotOptimize(copy);
    }
}
BENCHMARK(BM_StringCopy)->Range(shortest_string_length, longest_string_length);

// The needle is never found, so every search scans the whole haystack.
void BM_StringFind(benchmark::State& state)
{
    const std::string haystack(static_cast<std::size_t>(state.range(0)), 'a');
    const std::string needle(static_cast<std::size_t>(state.range(1)), 'b');
    for (auto iteration : state)
    {
        std::size_t found_position = haystack.find(needle);
        benchmark::DoNotOptimize(found_position);
    }
}
BENCHMARK(BM_StringFind)
    ->Ranges({{shortest_haystack_length, longest_haystack_length}, {shortest_needle_length, longest_needle_length}})
    ->Unit(benchmark::kMicrosecond);

std::vector<std::int64_t> MakeLookupKeys(std::int64_t map_size, std::int64_t hit_percent)
{
    std::vector<std::int64_t> lookup_keys;
    lookup_keys.reserve(static_cast<std::size_t>(lookup_count));
    for (std::int64_t i = 0; i < lookup_count; ++i)
    {
        const bool is_hit = (i % percent_scale) < hit_percent;
        lookup_keys.push_back(is_hit ? i % map_size : map_size + i);
    }
    return lookup_keys;
}

void BM_HashMapLookup(benchmark::State& state)
{
    const std::int64_t map_size = state.range(0);
    std::unordered_map<std::int64_t, std::int64_t> values;
    for (std::int64_t key = 0; key < map_size; ++key)
    {
        values.emplace(key, key);
    }

    const std::vector<std::int64_t> lookup_keys = MakeLookupKeys(map_size, state.range(1));
    for (auto iteration : state)
    {
        std::int64_t found_count = 0;
        for (const std::int64_t key : lookup_keys)
        {
            found_count += static_cast<std::int64_t>(values.contains(key));
        }
        benchmark::DoNotOptimize(found_count);
    }
}
BENCHMARK(BM_HashMapLookup)
    ->ArgNames({"size", "hit_percent"})
    ->ArgsProduct({{small_map_size, large_map_size}, {all_lookups_miss_percent, all_lookups_hit_percent}})
    ->Unit(benchmark::kMillisecond);

void BM_StringEquals(benchmark::State& state, std::string_view text)
{
    const std::string left(text);
    const std::string right(text);
    for (auto iteration : state)
    {
        bool are_equal = left == right;
        benchmark::DoNotOptimize(are_equal);
    }
}
BENCHMARK_CAPTURE(BM_StringEquals, short_text, "benchmark");
BENCHMARK_CAPTURE(BM_StringEquals, long_text, "a longer text that does not fit in the small string buffer");

template<class Container>
void BM_ContainerPushBack(benchmark::State& state)
{
    const std::int64_t element_count = state.range(0);
    for (auto iteration : state)
    {
        Container container;
        for (std::int64_t i = 0; i < element_count; ++i)
        {
            // Growing the container one element at a time is what this benchmark measures.
            // NOLINTNEXTLINE(performance-inefficient-vector-operation)
            container.push_back(static_cast<Container::value_type>(i));
        }
        benchmark::DoNotOptimize(container);
    }
}
BENCHMARK_TEMPLATE(BM_ContainerPushBack, std::vector<int>)
    ->RangeMultiplier(container_range_multiplier)
    ->Range(smallest_container_size, largest_container_size);
BENCHMARK_TEMPLATE(BM_ContainerPushBack, std::deque<int>)
    ->RangeMultiplier(container_range_multiplier)
    ->Range(smallest_container_size, largest_container_size);
BENCHMARK_TEMPLATE(BM_ContainerPushBack, std::list<int>)
    ->RangeMultiplier(container_range_multiplier)
    ->Range(smallest_container_size, largest_container_size);

void BM_AtomicIncrement(benchmark::State& state)
{
    static std::atomic<std::int64_t> shared_counter{0};
    for (auto iteration : state)
    {
        shared_counter.fetch_add(1, std::memory_order_relaxed);
    }
}
BENCHMARK(BM_AtomicIncrement)->ThreadRange(1, max_thread_count);

void BM_MutexIncrement(benchmark::State& state)
{
    static std::mutex counter_mutex;
    static std::int64_t shared_counter = 0;
    for (auto iteration : state)
    {
        const std::scoped_lock lock(counter_mutex);
        ++shared_counter;
    }
}
BENCHMARK(BM_MutexIncrement)->ThreadRange(1, max_thread_count)->UseRealTime();

void BM_StringCompare(benchmark::State& state)
{
    const std::string left(static_cast<std::size_t>(state.range(0)), 'x');
    const std::string right(static_cast<std::size_t>(state.range(0)), 'x');
    for (auto iteration : state)
    {
        int comparison = left.compare(right);
        benchmark::DoNotOptimize(comparison);
    }
}
BENCHMARK(BM_StringCompare)
    ->Arg(compared_string_length)
    ->MinTime(compare_min_time_seconds)
    ->MinWarmUpTime(compare_min_warmup_time_seconds);

void BM_VectorSum(benchmark::State& state)
{
    std::vector<std::int64_t> values(static_cast<std::size_t>(state.range(0)));
    std::iota(values.begin(), values.end(), std::int64_t{0});
    for (auto iteration : state)
    {
        std::int64_t sum = std::accumulate(values.begin(), values.end(), std::int64_t{0});
        benchmark::DoNotOptimize(sum);
    }
}
BENCHMARK(BM_VectorSum)->Arg(summed_vector_size)->Iterations(fixed_iteration_count);
BENCHMARK(BM_VectorSum)->Arg(summed_vector_size)->MeasureProcessCPUTime()->UseRealTime();

// Times only the reversal itself, not the copy of the input, through SetIterationTime.
void BM_ReverseTimedManually(benchmark::State& state)
{
    std::vector<int> input(static_cast<std::size_t>(state.range(0)));
    std::iota(input.begin(), input.end(), 0);
    for (auto iteration : state)
    {
        std::vector<int> values = input;
        const auto start_time = std::chrono::steady_clock::now();
        std::ranges::reverse(values);
        const auto end_time = std::chrono::steady_clock::now();
        benchmark::DoNotOptimize(values.data());
        state.SetIterationTime(std::chrono::duration<double>(end_time - start_time).count());
    }
}
BENCHMARK(BM_ReverseTimedManually)->Arg(reversed_vector_size)->UseManualTime()->Unit(benchmark::kSecond);
}
}
