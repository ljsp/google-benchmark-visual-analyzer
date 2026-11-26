// Runs without normal results, written to tests/fixtures/edge_cases.json: a skip with an error
// (error_occurred), a plain skip with a message (skipped), a family where only one instance fails,
// and a counter that is not finite, which Google Benchmark writes as a bare Infinity token (not valid JSON).
#include <benchmark/benchmark.h>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <numeric>
#include <string>
#include <vector>

namespace gbva::samples
{
namespace
{
constexpr std::int64_t baseline_vector_size = 1024;
constexpr std::int64_t smallest_record_length = 8;
constexpr std::int64_t largest_record_length = 512;
constexpr std::int64_t max_supported_record_length = 256;

void BM_HealthyBaseline(benchmark::State& state)
{
    std::vector<std::int64_t> values(static_cast<std::size_t>(state.range(0)));
    std::iota(values.begin(), values.end(), std::int64_t{0});
    for (auto iteration : state)
    {
        std::int64_t sum = std::accumulate(values.begin(), values.end(), std::int64_t{0});
        benchmark::DoNotOptimize(sum);
    }
}
BENCHMARK(BM_HealthyBaseline)->Arg(baseline_vector_size);

void BM_LoadInputFile(benchmark::State& state)
{
    const std::filesystem::path input_path = "gbva-sample-input-that-does-not-exist.bin";
    if (!std::filesystem::exists(input_path))
    {
        state.SkipWithError("could not open " + input_path.string());
        return;
    }
    for (auto iteration : state)
    {
        benchmark::ClobberMemory();
    }
}
BENCHMARK(BM_LoadInputFile);

void BM_GpuUpload(benchmark::State& state)
{
    state.SkipWithMessage("no GPU device selected");
}
BENCHMARK(BM_GpuUpload);

void BM_ParseRecord(benchmark::State& state)
{
    if (state.range(0) > max_supported_record_length)
    {
        state.SkipWithError("record longer than " + std::to_string(max_supported_record_length) + " bytes");
        return;
    }
    const std::string record(static_cast<std::size_t>(state.range(0)), '7');
    for (auto iteration : state)
    {
        std::int64_t digit_sum = 0;
        for (const char digit : record)
        {
            digit_sum += digit - '0';
        }
        benchmark::DoNotOptimize(digit_sum);
    }
}
BENCHMARK(BM_ParseRecord)->Range(smallest_record_length, largest_record_length);

// No collision happens, so the inverted rate (seconds between collisions) is 1 / 0.
void BM_CollisionFreeHash(benchmark::State& state)
{
    const std::int64_t collision_count = 0;
    for (auto iteration : state)
    {
        std::size_t hash_value = std::hash<std::int64_t>{}(collision_count);
        benchmark::DoNotOptimize(hash_value);
    }
    state.counters["seconds_per_collision"] = benchmark::Counter(
        static_cast<double>(collision_count), benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
}
BENCHMARK(BM_CollisionFreeHash);
}
}
