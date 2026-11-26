#include "TestSupport.hpp"

#include "core/JsonParser.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <fstream>
#include <sstream>

namespace gbva::tests
{
std::filesystem::path FixturePath(std::string_view fixture_file_name)
{
    return std::filesystem::path(GBVA_FIXTURE_DIR) / fixture_file_name;
}

std::string ReadTextFile(const std::filesystem::path& file_path)
{
    const std::ifstream file_stream(file_path, std::ios::binary);
    std::ostringstream file_text;
    file_text << file_stream.rdbuf();
    return file_text.str();
}

BenchmarkFile LoadFixture(std::string_view fixture_file_name)
{
    Expected<BenchmarkFile, ParseError> file = LoadBenchmarkFile(FixturePath(fixture_file_name));
    if (!file)
    {
        ADD_FAILURE() << fixture_file_name << ": " << file.error().message;
        return {};
    }
    return std::move(*file);
}

const BenchmarkRun* FindRunByName(const BenchmarkFile& file, std::string_view run_name)
{
    const auto found = std::ranges::find(file.runs, run_name, &BenchmarkRun::name);
    return found == file.runs.end() ? nullptr : &*found;
}
}
