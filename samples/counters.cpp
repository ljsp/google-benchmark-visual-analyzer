// Throughput and user counters, written to tests/fixtures/counters.json:
// bytes_per_second and items_per_second, labels, and user counters with each Counter flag
// (default, rate, iteration invariant, average per iteration, average per thread, inverted, base 1024).
#include <benchmark/benchmark.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <cstring>
#include <string>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>

namespace gbva::samples
{
namespace
{
constexpr int block_size_range_multiplier = 4;
constexpr std::int64_t smallest_block_size = 64;
constexpr std::int64_t largest_block_size = 1 << 20;

constexpr int integer_count_range_multiplier = 8;
constexpr std::int64_t smallest_integer_count = 64;
constexpr std::int64_t largest_integer_count = 4096;
constexpr std::size_t integer_text_capacity = 24;

constexpr std::int64_t smallest_map_size = 64;
constexpr std::int64_t largest_map_size = 4096;

constexpr int max_thread_count = 4;
constexpr std::int64_t filled_vector_size = 4096;

void BM_Memcpy(benchmark::State& state)
{
    const auto block_size = static_cast<std::size_t>(state.range(0));
    const std::vector<char> source(block_size, 'x');
    std::vector<char> destination(block_size);
    for (auto iteration : state)
    {
        std::memcpy(destination.data(), source.data(), block_size);
        benchmark::ClobberMemory();
    }
    state.SetBytesProcessed(state.iterations() * state.range(0));
}
BENCHMARK(BM_Memcpy)->RangeMultiplier(block_size_range_multiplier)->Range(smallest_block_size, largest_block_size);

void BM_Memmove(benchmark::State& state)
{
    const auto block_size = static_cast<std::size_t>(state.range(0));
    const std::vector<char> source(block_size, 'x');
    std::vector<char> destination(block_size);
    for (auto iteration : state)
    {
        std::memmove(destination.data(), source.data(), block_size);
        benchmark::ClobberMemory();
    }
    state.SetBytesProcessed(state.iterations() * state.range(0));
}
BENCHMARK(BM_Memmove)->RangeMultiplier(block_size_range_multiplier)->Range(smallest_block_size, largest_block_size);

void BM_StdCopy(benchmark::State& state)
{
    const auto block_size = static_cast<std::size_t>(state.range(0));
    const std::vector<char> source(block_size, 'x');
    std::vector<char> destination(block_size);
    for (auto iteration : state)
    {
        std::ranges::copy(source, destination.begin());
        benchmark::ClobberMemory();
    }
    state.SetBytesProcessed(state.iterations() * state.range(0));
}
BENCHMARK(BM_StdCopy)->RangeMultiplier(block_size_range_multiplier)->Range(smallest_block_size, largest_block_size);

std::vector<std::string> MakeIntegerTexts(std::int64_t integer_count)
{
    std::vector<std::string> integer_texts;
    integer_texts.reserve(static_cast<std::size_t>(integer_count));
    for (std::int64_t i = 0; i < integer_count; ++i)
    {
        integer_texts.push_back(std::to_string(i * i));
    }
    return integer_texts;
}

void BM_ParseIntegers(benchmark::State& state)
{
    const std::vector<std::string> integer_texts = MakeIntegerTexts(state.range(0));
    for (auto iteration : state)
    {
        std::int64_t sum = 0;
        for (const std::string& integer_text : integer_texts)
        {
            std::int64_t parsed_value = 0;
            std::from_chars(integer_text.data(), integer_text.data() + integer_text.size(), parsed_value);
            sum += parsed_value;
        }
        benchmark::DoNotOptimize(sum);
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
    state.SetLabel("from_chars");
}
BENCHMARK(BM_ParseIntegers)
    ->RangeMultiplier(integer_count_range_multiplier)
    ->Range(smallest_integer_count, largest_integer_count);

void BM_FormatIntegers(benchmark::State& state)
{
    std::array<char, integer_text_capacity> integer_text{};
    char* const text_begin = integer_text.data();
    char* const text_end = text_begin + integer_text.size();
    for (auto iteration : state)
    {
        std::size_t total_length = 0;
        for (std::int64_t i = 0; i < state.range(0); ++i)
        {
            const std::to_chars_result result = std::to_chars(text_begin, text_end, i * i);
            total_length += static_cast<std::size_t>(result.ptr - text_begin);
        }
        benchmark::DoNotOptimize(total_length);
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
    state.SetLabel("to_chars");
}
BENCHMARK(BM_FormatIntegers)
    ->RangeMultiplier(integer_count_range_multiplier)
    ->Range(smallest_integer_count, largest_integer_count);

void BM_HashMapInsert(benchmark::State& state)
{
    const std::int64_t insert_count = state.range(0);
    std::size_t final_bucket_count = 0;
    float final_load_factor = 0.0F;
    for (auto iteration : state)
    {
        std::unordered_map<std::int64_t, std::int64_t> values;
        for (std::int64_t key = 0; key < insert_count; ++key)
        {
            values.emplace(key, key);
        }
        final_bucket_count = values.bucket_count();
        final_load_factor = values.load_factor();
        benchmark::DoNotOptimize(values);
    }

    const auto total_insert_count = static_cast<double>(state.iterations() * insert_count);
    const auto inserted_bytes_per_iteration =
        static_cast<double>(insert_count * static_cast<std::int64_t>(sizeof(std::pair<std::int64_t, std::int64_t>)));
    state.counters["bucket_count"] = static_cast<double>(final_bucket_count);
    state.counters["load_factor"] = final_load_factor;
    state.counters["inserts_per_second"] = benchmark::Counter(total_insert_count, benchmark::Counter::kIsRate);
    state.counters["inserts_per_iteration"] =
        benchmark::Counter(total_insert_count, benchmark::Counter::kAvgIterations);
    state.counters["seconds_per_insert"] =
        benchmark::Counter(total_insert_count, benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
    state.counters["inserted_bytes_per_second"] = benchmark::Counter(
        inserted_bytes_per_iteration, benchmark::Counter::kIsIterationInvariantRate, benchmark::Counter::kIs1024);
}
BENCHMARK(BM_HashMapInsert)->Range(smallest_map_size, largest_map_size);

void BM_ParallelFill(benchmark::State& state)
{
    std::vector<int> values(static_cast<std::size_t>(filled_vector_size));
    for (auto iteration : state)
    {
        std::ranges::fill(values, state.thread_index());
        benchmark::ClobberMemory();
    }
    const auto filled_element_count = static_cast<double>(state.iterations() * filled_vector_size);
    state.counters["elements_per_thread"] = benchmark::Counter(filled_element_count, benchmark::Counter::kAvgThreads);
    state.counters["elements_per_second_per_thread"] =
        benchmark::Counter(filled_element_count, benchmark::Counter::kAvgThreadsRate);
}
BENCHMARK(BM_ParallelFill)->ThreadRange(1, max_thread_count);
}
}
