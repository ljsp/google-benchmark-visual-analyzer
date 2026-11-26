#pragma once

#include "core/Units.hpp"

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace gbva
{
enum class RunType
{
    Iteration,
    Aggregate
};

// "time" aggregates hold durations; "percentage" aggregates (cv, RMS, user-defined) hold fractions.
enum class AggregateUnit
{
    Time,
    Percentage
};

struct Argument
{
    std::string name;            // empty for a positional or captured argument
    std::optional<double> value; // empty for a captured argument such as "short_text"
    std::string raw_text;
};

// A run-name segment that is not an argument: threads:4, real_time, min_time:0.500, repeats:5...
struct NameModifier
{
    std::string key;
    std::string value; // empty for flags such as real_time
};

struct CacheInfo
{
    std::string type;
    int level = 0;
    std::int64_t size_bytes = 0;
    int sharing_cpu_count = 0;
};

struct Context
{
    std::string date;
    std::string host_name;
    std::string executable;
    int cpu_count = 0;
    double cpu_frequency_mhz = 0.0;
    std::optional<bool> cpu_scaling_enabled; // left out of the JSON when unknown (always on Windows)
    std::optional<bool> aslr_enabled;
    std::vector<CacheInfo> caches;
    std::vector<double> load_average;
    std::string library_version;
    std::string library_build_type;
    std::optional<int> json_schema_version;
    std::map<std::string, std::string> custom_entries; // from --benchmark_context or AddCustomContext
};

struct BenchmarkRun
{
    std::string name;     // run_name plus "_<aggregate_name>" for aggregates
    std::string run_name; // identifies the instance: family, arguments and modifiers
    std::string family;   // e.g. "BM_Sort" or "BM_Fill<std::vector<int>>"
    std::vector<Argument> arguments;
    std::vector<NameModifier> modifiers;
    int family_index = 0;
    int per_family_instance_index = 0;
    int thread_count = 1;
    RunType run_type = RunType::Iteration;
    std::string aggregate_name; // "mean", "median", "stddev", "cv", "BigO", "RMS" or user-defined
    AggregateUnit aggregate_unit = AggregateUnit::Time;
    int repetition_count = 1;
    int repetition_index = 0;
    std::int64_t iteration_count = 0; // for aggregates, Google Benchmark writes the repetition count here
    TimeUnit time_unit = TimeUnit::Nanosecond;
    double real_time_nanoseconds = 0.0; // normalised to nanoseconds at parse time
    double cpu_time_nanoseconds = 0.0;
    double real_time_ratio = 0.0; // only for percentage aggregates such as cv
    double cpu_time_ratio = 0.0;
    std::optional<double> bytes_per_second;
    std::optional<double> items_per_second;
    std::map<std::string, double> counters;
    std::string label;
    std::string big_o_notation; // "N", "NlgN", "N^2", "lgN", "f(N)"...
    double big_o_cpu_coefficient_nanoseconds = 0.0;
    double big_o_real_coefficient_nanoseconds = 0.0;
    std::optional<double> rms_ratio;
    bool skipped = false;
    bool error_occurred = false; // a skip through SkipWithError rather than SkipWithMessage
    std::string skip_message;
};

struct BenchmarkFile
{
    std::filesystem::path source_path;
    Context context;
    std::vector<BenchmarkRun> runs;
    std::vector<std::string> warnings; // parse problems, shown in the UI
};

struct ParseError
{
    std::string message;
};
}
