#pragma once

#include "core/Model.hpp"

#include <filesystem>
#include <string>
#include <string_view>

namespace gbva::tests
{
std::filesystem::path FixturePath(std::string_view fixture_file_name);
std::string ReadTextFile(const std::filesystem::path& file_path);

// Parses a fixture; reports a test failure and returns an empty file when it cannot.
BenchmarkFile LoadFixture(std::string_view fixture_file_name);

const BenchmarkRun* FindRunByName(const BenchmarkFile& file, std::string_view run_name);
}
