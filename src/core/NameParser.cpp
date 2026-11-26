#include "core/NameParser.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <memory>
#include <system_error>

namespace gbva
{
namespace
{
// Every modifier Google Benchmark appends to a run name, in the order it writes them.
constexpr std::array<std::string_view, 8> modifier_keys = {"min_time",     "min_warmup_time", "iterations", "repeats",
                                                           "process_time", "manual_time",     "real_time",  "threads"};

bool IsModifierKey(std::string_view key)
{
    return std::ranges::find(modifier_keys, key) != modifier_keys.end();
}

void AddSegment(std::string_view segment, ParsedRunName& parsed_name)
{
    const std::size_t colon_position = segment.find(':');
    const std::string_view key = segment.substr(0, colon_position);
    const std::string_view value_text =
        colon_position == std::string_view::npos ? std::string_view() : segment.substr(colon_position + 1);

    if (IsModifierKey(key))
    {
        parsed_name.modifiers.push_back({std::string(key), std::string(value_text)});
        if (key == "threads")
        {
            const std::optional<double> thread_count = ParseNumber(value_text);
            if (thread_count)
                parsed_name.thread_count = static_cast<int>(*thread_count);
        }
        return;
    }

    if (colon_position != std::string_view::npos && !key.empty())
    {
        parsed_name.arguments.push_back({std::string(key), ParseNumber(value_text), std::string(value_text)});
        return;
    }
    parsed_name.arguments.push_back({std::string(), ParseNumber(segment), std::string(segment)});
}
}

std::optional<double> ParseNumber(std::string_view text)
{
    if (text.empty())
        return std::nullopt;

    double value = 0.0;
    const char* const text_begin = std::to_address(text.begin());
    const char* const text_end = std::to_address(text.end());
    const auto [parse_end, error_code] = std::from_chars(text_begin, text_end, value);
    if (error_code != std::errc() || parse_end != text_end)
        return std::nullopt;
    return value;
}

std::vector<std::string_view> SplitRunName(std::string_view run_name)
{
    std::vector<std::string_view> segments;
    int angle_bracket_depth = 0;
    std::size_t segment_start = 0;
    for (std::size_t i = 0; i < run_name.size(); ++i)
    {
        const char character = run_name[i];
        if (character == '<')
        {
            ++angle_bracket_depth;
        }
        else if (character == '>' && angle_bracket_depth > 0)
        {
            --angle_bracket_depth;
        }
        else if (character == '/' && angle_bracket_depth == 0)
        {
            segments.push_back(run_name.substr(segment_start, i - segment_start));
            segment_start = i + 1;
        }
    }
    segments.push_back(run_name.substr(segment_start));
    return segments;
}

ParsedRunName ParseRunName(std::string_view run_name)
{
    const std::vector<std::string_view> segments = SplitRunName(run_name);
    ParsedRunName parsed_name;
    parsed_name.family = std::string(segments.front());
    for (std::size_t i = 1; i < segments.size(); ++i)
    {
        AddSegment(segments[i], parsed_name);
    }
    return parsed_name;
}

std::string_view RemoveAggregateSuffix(std::string_view name, std::string_view aggregate_name)
{
    // At least one character, then '_', then the aggregate name.
    if (aggregate_name.empty() || name.size() < aggregate_name.size() + 2)
        return name;

    const std::size_t suffix_start = name.size() - aggregate_name.size() - 1;
    if (name[suffix_start] == '_' && name.substr(suffix_start + 1) == aggregate_name)
        return name.substr(0, suffix_start);
    return name;
}
}
