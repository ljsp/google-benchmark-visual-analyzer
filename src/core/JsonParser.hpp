#pragma once

#include "core/Expected.hpp"
#include "core/Model.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace gbva
{
// Parses the output of --benchmark_out_format=json. Only a file that is not Google Benchmark JSON at all
// is an error; a broken run is skipped and reported in BenchmarkFile::warnings.
Expected<BenchmarkFile, ParseError> ParseJson(std::string_view json_text);

Expected<BenchmarkFile, ParseError> LoadBenchmarkFile(const std::filesystem::path& file_path);

// Google Benchmark writes non-finite doubles as bare NaN and Infinity tokens, which are not valid JSON.
// Wraps those tokens, outside strings, in quotes so a standard parser accepts the text.
std::string QuoteNonFiniteTokens(std::string_view json_text);

// Reasons not to trust the timings: a debug build of the library, CPU frequency scaling.
std::vector<std::string> DescribeContextWarnings(const Context& context);
}
