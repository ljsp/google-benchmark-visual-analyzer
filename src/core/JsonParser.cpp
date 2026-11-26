#include "core/JsonParser.hpp"

#include "core/NameParser.hpp"
#include "core/Paths.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <fstream>
#include <limits>
#include <optional>
#include <sstream>

namespace gbva
{
namespace
{
using Json = nlohmann::json;

constexpr std::array<std::string_view, 4> non_finite_tokens = {"-Infinity", "Infinity", "-NaN", "NaN"};
constexpr int supported_json_schema_version = 1;

constexpr std::array<std::string_view, 12> known_context_keys = {
    "date",         "host_name", "executable", "num_cpus",        "mhz_per_cpu",        "cpu_scaling_enabled",
    "aslr_enabled", "caches",    "load_avg",   "library_version", "library_build_type", "json_schema_version"};

// Keys with a fixed meaning; every other numeric key of a run is a user counter.
constexpr std::array<std::string_view, 25> known_run_keys = {"name",
                                                             "family_index",
                                                             "per_family_instance_index",
                                                             "run_name",
                                                             "run_type",
                                                             "repetitions",
                                                             "repetition_index",
                                                             "threads",
                                                             "aggregate_name",
                                                             "aggregate_unit",
                                                             "error_occurred",
                                                             "error_message",
                                                             "skipped",
                                                             "skip_message",
                                                             "iterations",
                                                             "real_time",
                                                             "cpu_time",
                                                             "time_unit",
                                                             "cpu_coefficient",
                                                             "real_coefficient",
                                                             "big_o",
                                                             "rms",
                                                             "label",
                                                             "bytes_per_second",
                                                             "items_per_second"};

template<std::size_t KeyCount>
bool Contains(const std::array<std::string_view, KeyCount>& keys, std::string_view key)
{
    return std::ranges::find(keys, key) != keys.end();
}

std::string_view FindNonFiniteToken(std::string_view remaining_text)
{
    for (const std::string_view token : non_finite_tokens)
    {
        if (remaining_text.starts_with(token))
            return token;
    }
    return {};
}

std::optional<double> NumberFromJson(const Json& value)
{
    if (value.is_number())
        return value.get<double>();
    if (!value.is_string())
        return std::nullopt;

    const auto& text = value.get_ref<const std::string&>();
    if (text == "NaN" || text == "-NaN")
        return std::numeric_limits<double>::quiet_NaN();
    if (text == "Infinity")
        return std::numeric_limits<double>::infinity();
    if (text == "-Infinity")
        return -std::numeric_limits<double>::infinity();
    return std::nullopt;
}

std::optional<double> ReadNumber(const Json& object, std::string_view key)
{
    const auto found = object.find(key);
    if (found == object.end())
        return std::nullopt;
    return NumberFromJson(*found);
}

std::string ReadString(const Json& object, std::string_view key)
{
    const auto found = object.find(key);
    if (found == object.end() || !found->is_string())
        return {};
    return found->get<std::string>();
}

std::optional<bool> ReadBool(const Json& object, std::string_view key)
{
    const auto found = object.find(key);
    if (found == object.end() || !found->is_boolean())
        return std::nullopt;
    return found->get<bool>();
}

template<class Integer>
Integer ReadInteger(const Json& object, std::string_view key, Integer default_value)
{
    const std::optional<double> number = ReadNumber(object, key);
    if (!number || !std::isfinite(*number))
        return default_value;
    return static_cast<Integer>(*number);
}

std::vector<CacheInfo> ParseCaches(const Json& context_json)
{
    std::vector<CacheInfo> caches;
    const auto found = context_json.find("caches");
    if (found == context_json.end() || !found->is_array())
        return caches;

    for (const Json& cache_json : *found)
    {
        if (!cache_json.is_object())
            continue;
        caches.push_back({ReadString(cache_json, "type"), ReadInteger(cache_json, "level", 0),
                          ReadInteger<std::int64_t>(cache_json, "size", 0), ReadInteger(cache_json, "num_sharing", 0)});
    }
    return caches;
}

std::vector<double> ParseLoadAverage(const Json& context_json)
{
    std::vector<double> load_average;
    const auto found = context_json.find("load_avg");
    if (found == context_json.end() || !found->is_array())
        return load_average;

    for (const Json& value : *found)
    {
        const std::optional<double> load = NumberFromJson(value);
        if (load)
            load_average.push_back(*load);
    }
    return load_average;
}

std::map<std::string, std::string> ParseCustomEntries(const Json& context_json)
{
    std::map<std::string, std::string> custom_entries;
    for (const auto& [key, value] : context_json.items())
    {
        if (!Contains(known_context_keys, key) && value.is_string())
            custom_entries.emplace(key, value.get<std::string>());
    }
    return custom_entries;
}

Context ParseContext(const Json& context_json)
{
    Context context;
    context.date = ReadString(context_json, "date");
    context.host_name = ReadString(context_json, "host_name");
    context.executable = ReadString(context_json, "executable");
    context.cpu_count = ReadInteger(context_json, "num_cpus", 0);
    context.cpu_frequency_mhz = ReadNumber(context_json, "mhz_per_cpu").value_or(0.0);
    context.cpu_scaling_enabled = ReadBool(context_json, "cpu_scaling_enabled");
    context.aslr_enabled = ReadBool(context_json, "aslr_enabled");
    context.caches = ParseCaches(context_json);
    context.load_average = ParseLoadAverage(context_json);
    context.library_version = ReadString(context_json, "library_version");
    context.library_build_type = ReadString(context_json, "library_build_type");
    if (context_json.contains("json_schema_version"))
        context.json_schema_version = ReadInteger(context_json, "json_schema_version", 0);
    context.custom_entries = ParseCustomEntries(context_json);
    return context;
}

void ReadRunIdentity(const Json& run_json, BenchmarkRun& run)
{
    run.aggregate_name = ReadString(run_json, "aggregate_name");
    const std::string run_type_text = ReadString(run_json, "run_type");
    const bool is_aggregate = run_type_text == "aggregate" || (run_type_text.empty() && !run.aggregate_name.empty());
    run.run_type = is_aggregate ? RunType::Aggregate : RunType::Iteration;
    const bool is_percentage = ReadString(run_json, "aggregate_unit") == "percentage";
    run.aggregate_unit = is_percentage ? AggregateUnit::Percentage : AggregateUnit::Time;

    // Files written before Google Benchmark 1.5 have no run_name.
    run.run_name = ReadString(run_json, "run_name");
    if (run.run_name.empty())
        run.run_name = std::string(RemoveAggregateSuffix(run.name, run.aggregate_name));

    run.family_index = ReadInteger(run_json, "family_index", 0);
    run.per_family_instance_index = ReadInteger(run_json, "per_family_instance_index", 0);
    run.repetition_count = ReadInteger(run_json, "repetitions", 1);
    run.repetition_index = ReadInteger(run_json, "repetition_index", 0);
    run.thread_count = ReadInteger(run_json, "threads", 1);

    ParsedRunName parsed_name = ParseRunName(run.run_name);
    run.family = std::move(parsed_name.family);
    run.arguments = std::move(parsed_name.arguments);
    run.modifiers = std::move(parsed_name.modifiers);
}

bool ReadRunMeasurements(const Json& run_json, BenchmarkRun& run, std::vector<std::string>& warnings)
{
    const std::string time_unit_text = ReadString(run_json, "time_unit");
    const std::optional<TimeUnit> time_unit =
        time_unit_text.empty() ? std::optional<TimeUnit>(TimeUnit::Nanosecond) : ParseTimeUnit(time_unit_text);
    if (!time_unit)
    {
        warnings.push_back(std::format("{}: unknown time unit \"{}\", run skipped", run.name, time_unit_text));
        return false;
    }
    run.time_unit = *time_unit;
    run.iteration_count = ReadInteger<std::int64_t>(run_json, "iterations", 0);

    const double real_time = ReadNumber(run_json, "real_time").value_or(0.0);
    const double cpu_time = ReadNumber(run_json, "cpu_time").value_or(0.0);
    if (run.aggregate_unit == AggregateUnit::Percentage)
    {
        run.real_time_ratio = real_time;
        run.cpu_time_ratio = cpu_time;
    }
    else
    {
        run.real_time_nanoseconds = ToNanoseconds(real_time, run.time_unit);
        run.cpu_time_nanoseconds = ToNanoseconds(cpu_time, run.time_unit);
    }

    run.big_o_notation = ReadString(run_json, "big_o");
    const double cpu_coefficient = ReadNumber(run_json, "cpu_coefficient").value_or(0.0);
    const double real_coefficient = ReadNumber(run_json, "real_coefficient").value_or(0.0);
    run.big_o_cpu_coefficient_nanoseconds = ToNanoseconds(cpu_coefficient, run.time_unit);
    run.big_o_real_coefficient_nanoseconds = ToNanoseconds(real_coefficient, run.time_unit);
    run.rms_ratio = ReadNumber(run_json, "rms");
    return true;
}

void ReadSkipState(const Json& run_json, BenchmarkRun& run)
{
    if (ReadBool(run_json, "error_occurred").value_or(false))
    {
        run.skipped = true;
        run.error_occurred = true;
        run.skip_message = ReadString(run_json, "error_message");
    }
    else if (ReadBool(run_json, "skipped").value_or(false))
    {
        run.skipped = true;
        run.skip_message = ReadString(run_json, "skip_message");
    }
}

void ReadThroughputAndCounters(const Json& run_json, BenchmarkRun& run)
{
    run.bytes_per_second = ReadNumber(run_json, "bytes_per_second");
    run.items_per_second = ReadNumber(run_json, "items_per_second");
    for (const auto& [key, value] : run_json.items())
    {
        if (Contains(known_run_keys, key))
            continue;
        const std::optional<double> counter_value = NumberFromJson(value);
        if (counter_value)
            run.counters.emplace(key, *counter_value);
    }
}

std::optional<BenchmarkRun> ParseRun(const Json& run_json, std::size_t run_position, std::vector<std::string>& warnings)
{
    if (!run_json.is_object())
    {
        warnings.push_back(std::format("benchmark #{} is not an object, skipped", run_position + 1));
        return std::nullopt;
    }

    BenchmarkRun run;
    run.name = ReadString(run_json, "name");
    if (run.name.empty())
    {
        warnings.push_back(std::format("benchmark #{} has no name, skipped", run_position + 1));
        return std::nullopt;
    }

    ReadRunIdentity(run_json, run);
    if (!ReadRunMeasurements(run_json, run, warnings))
        return std::nullopt;
    ReadSkipState(run_json, run);
    ReadThroughputAndCounters(run_json, run);
    run.label = ReadString(run_json, "label");
    return run;
}

Expected<BenchmarkFile, ParseError> ParseDocument(const Json& document)
{
    if (!document.is_object())
        return Unexpected(ParseError{"the top level is not a JSON object"});
    const auto benchmarks = document.find("benchmarks");
    if (benchmarks == document.end() || !benchmarks->is_array())
        return Unexpected(ParseError{"no \"benchmarks\" array: this is not Google Benchmark JSON output"});

    BenchmarkFile file;
    const auto context = document.find("context");
    if (context != document.end() && context->is_object())
    {
        file.context = ParseContext(*context);
    }
    else
    {
        file.warnings.emplace_back("no \"context\" object: machine information is missing");
    }
    if (file.context.json_schema_version.value_or(supported_json_schema_version) > supported_json_schema_version)
        file.warnings.emplace_back("newer json_schema_version than this tool knows: some fields may be ignored");

    for (std::size_t i = 0; i < benchmarks->size(); ++i)
    {
        std::optional<BenchmarkRun> run = ParseRun((*benchmarks)[i], i, file.warnings);
        if (run)
            file.runs.push_back(std::move(*run));
    }
    return file;
}
}

std::string QuoteNonFiniteTokens(std::string_view json_text)
{
    std::string quoted_text;
    quoted_text.reserve(json_text.size());
    bool is_inside_string = false;
    bool is_escaped = false;
    for (std::size_t i = 0; i < json_text.size(); ++i)
    {
        const char character = json_text[i];
        if (is_inside_string)
        {
            is_inside_string = is_escaped || character != '"';
            is_escaped = !is_escaped && character == '\\';
            quoted_text += character;
            continue;
        }

        const std::string_view token = FindNonFiniteToken(json_text.substr(i));
        if (!token.empty())
        {
            quoted_text += '"';
            quoted_text += token;
            quoted_text += '"';
            i += token.size() - 1;
            continue;
        }
        is_inside_string = character == '"';
        quoted_text += character;
    }
    return quoted_text;
}

Expected<BenchmarkFile, ParseError> ParseJson(std::string_view json_text)
{
    // The only place where nlohmann/json may throw; every field access below the parse is checked.
    try
    {
        const Json document = Json::parse(QuoteNonFiniteTokens(json_text));
        return ParseDocument(document);
    }
    catch (const Json::exception& error)
    {
        return Unexpected(ParseError{std::format("not valid JSON: {}", error.what())});
    }
}

Expected<BenchmarkFile, ParseError> LoadBenchmarkFile(const std::filesystem::path& file_path)
{
    std::ifstream file_stream(file_path, std::ios::binary);
    if (!file_stream)
        return Unexpected(ParseError{std::format("cannot open {}", PathToUtf8(file_path))});

    std::ostringstream file_text;
    file_text << file_stream.rdbuf();
    Expected<BenchmarkFile, ParseError> parsed_file = ParseJson(file_text.str());
    if (parsed_file)
        parsed_file->source_path = file_path;
    return parsed_file;
}

std::vector<std::string> DescribeContextWarnings(const Context& context)
{
    std::vector<std::string> warnings;
    if (context.library_build_type == "debug")
        warnings.emplace_back("Google Benchmark was built in debug mode: timings are not representative");
    if (context.cpu_scaling_enabled.value_or(false))
        warnings.emplace_back("CPU frequency scaling was enabled: timings may be noisy");
    return warnings;
}
}
