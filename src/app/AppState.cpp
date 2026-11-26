#include "app/AppState.hpp"

#include "core/JsonParser.hpp"
#include "core/Paths.hpp"

#include <algorithm>
#include <format>
#include <system_error>

namespace gbva::app
{
namespace
{
std::optional<std::size_t> FindOpenFile(const AppState& state, const std::filesystem::path& file_path)
{
    for (std::size_t i = 0; i < state.files.size(); ++i)
    {
        std::error_code error_code;
        if (std::filesystem::equivalent(state.files[i].data.source_path, file_path, error_code))
            return i;
    }
    return std::nullopt;
}

LoadedFile MakeLoadedFile(BenchmarkFile benchmark_file)
{
    LoadedFile loaded_file;
    std::error_code error_code;
    loaded_file.last_write_time = std::filesystem::last_write_time(benchmark_file.source_path, error_code);
    loaded_file.table = BuildRunTable(benchmark_file);
    loaded_file.data = std::move(benchmark_file);
    return loaded_file;
}
}

void Log(AppState& state, LogLevel level, std::string message)
{
    state.log.push_back({level, std::move(message)});
}

void OpenFile(AppState& state, const std::filesystem::path& file_path)
{
    Expected<BenchmarkFile, ParseError> parsed_file = LoadBenchmarkFile(file_path);
    const std::string file_name = PathToUtf8(file_path.filename());
    if (!parsed_file)
    {
        Log(state, LogLevel::Error, std::format("{}: {}", file_name, parsed_file.error().message));
        return;
    }

    LoadedFile loaded_file = MakeLoadedFile(std::move(*parsed_file));
    for (const std::string& warning : loaded_file.data.warnings)
    {
        Log(state, LogLevel::Warning, std::format("{}: {}", file_name, warning));
    }
    Log(state, LogLevel::Info, std::format("Loaded {} ({} runs)", file_name, loaded_file.data.runs.size()));

    const std::optional<std::size_t> open_file_index = FindOpenFile(state, file_path);
    if (open_file_index)
    {
        state.files[*open_file_index] = std::move(loaded_file);
        state.selected_file_index = open_file_index;
        return;
    }
    state.files.push_back(std::move(loaded_file));
    state.selected_file_index = state.files.size() - 1;
}

void CloseFile(AppState& state, std::size_t file_index)
{
    if (file_index >= state.files.size())
        return;
    state.files.erase(state.files.begin() + static_cast<std::ptrdiff_t>(file_index));
    if (state.files.empty())
    {
        state.selected_file_index.reset();
        return;
    }
    const std::size_t selected_index = state.selected_file_index.value_or(0);
    state.selected_file_index = std::min(selected_index, state.files.size() - 1);
}

LoadedFile* SelectedFile(AppState& state)
{
    if (!state.selected_file_index || *state.selected_file_index >= state.files.size())
        return nullptr;
    return &state.files[*state.selected_file_index];
}

std::string DisplayName(const LoadedFile& file)
{
    return PathToUtf8(file.data.source_path.filename());
}
}
