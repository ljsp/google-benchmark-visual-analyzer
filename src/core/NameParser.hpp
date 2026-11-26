#pragma once

#include "core/Model.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace gbva
{
struct ParsedRunName
{
    std::string family;
    std::vector<Argument> arguments;
    std::vector<NameModifier> modifiers;
    std::optional<int> thread_count; // from a threads:N modifier
};

// Splits a run name such as "BM_Map/size:64/real_time/threads:4" on '/' outside template angle brackets,
// then sorts each segment into a positional, named or captured argument, or a known modifier.
ParsedRunName ParseRunName(std::string_view run_name);

std::vector<std::string_view> SplitRunName(std::string_view run_name);

// "BM_Sort_BigO" with aggregate "BigO" gives "BM_Sort"; for files written before run_name existed.
std::string_view RemoveAggregateSuffix(std::string_view name, std::string_view aggregate_name);

// Parses a whole segment as a number ("64", "-1", "0.500"); nothing else may follow it.
std::optional<double> ParseNumber(std::string_view text);
}
