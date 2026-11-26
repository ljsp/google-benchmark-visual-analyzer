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

std::array<ChartViewState, chart_view_count> MakeDefaultChartViews()
{
    std::array<ChartViewState, chart_view_count> chart_views;
    chart_views[0].request.kind = chart::ChartKind::Bar;
    chart_views[1].request.kind = chart::ChartKind::Scaling;
    chart_views[2].request.kind = chart::ChartKind::Counter;
    chart_views[2].request.query.metric = ParseMetric("bytes_per_second");
    constexpr std::size_t compare_view_index = 3;
    chart_views[compare_view_index].request.kind = chart::ChartKind::Compare;
    chart_views[compare_view_index].request.options.horizontal_bars = true;
    chart_views[compare_view_index].request.options.legend_position = chart::LegendPosition::Bottom;
    return chart_views;
}

ComparedFiles FindComparedFiles(const AppState& state)
{
    const bool has_choice = state.baseline_file_index || state.contender_file_index;
    const std::optional<std::size_t> baseline_index =
        has_choice ? state.baseline_file_index : std::optional<std::size_t>(0);
    const std::optional<std::size_t> contender_index =
        has_choice ? state.contender_file_index : std::optional<std::size_t>(1);
    const auto file_at = [&state](const std::optional<std::size_t>& index) -> const LoadedFile*
    { return index && *index < state.files.size() ? &state.files[*index] : nullptr; };
    return {file_at(baseline_index), file_at(contender_index)};
}

Expected<chart::ChartSpec, std::string> BuildViewChart(AppState& state, ViewTab tab)
{
    const ChartViewState* chart_view = ChartViewFor(state, tab);
    if (chart_view == nullptr)
        return Unexpected(std::string("The table has no chart."));
    if (chart_view->request.kind == chart::ChartKind::Compare)
    {
        const ComparedFiles compared_files = FindComparedFiles(state);
        if (compared_files.baseline == nullptr || compared_files.contender == nullptr)
            return Unexpected(std::string("Mark a baseline (B) and a contender (C) in the Files panel."));
        return chart::BuildCompareChart(compared_files.baseline->data, compared_files.contender->data,
                                        chart_view->request);
    }
    const LoadedFile* file = SelectedFile(state);
    if (file == nullptr)
        return Unexpected(std::string("Open a file first."));
    return chart::BuildChart(file->data, chart_view->request);
}

std::vector<std::filesystem::path> ViewInputs(AppState& state, ViewTab tab)
{
    if (tab == ViewTab::Compare)
    {
        const ComparedFiles compared_files = FindComparedFiles(state);
        if (compared_files.baseline == nullptr || compared_files.contender == nullptr)
            return {};
        return {compared_files.baseline->data.source_path, compared_files.contender->data.source_path};
    }
    const LoadedFile* file = SelectedFile(state);
    return file == nullptr ? std::vector<std::filesystem::path>() : std::vector{file->data.source_path};
}

ChartViewState* ChartViewFor(AppState& state, ViewTab tab)
{
    const std::optional<chart::ChartKind> chart_kind = ChartKindFor(tab);
    if (!chart_kind)
        return nullptr;
    const auto chart_view =
        std::ranges::find(state.chart_views, *chart_kind, [](const ChartViewState& view) { return view.request.kind; });
    return chart_view == state.chart_views.end() ? nullptr : &*chart_view;
}

std::optional<chart::ChartKind> ChartKindFor(ViewTab tab)
{
    switch (tab)
    {
        case ViewTab::Table:
            return std::nullopt;
        case ViewTab::Bar:
            return chart::ChartKind::Bar;
        case ViewTab::Scaling:
            return chart::ChartKind::Scaling;
        case ViewTab::Counter:
            return chart::ChartKind::Counter;
        case ViewTab::Compare:
            return chart::ChartKind::Compare;
    }
    return std::nullopt;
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
    std::error_code error_code;
    const std::filesystem::path absolute_path = std::filesystem::absolute(file_path, error_code);
    AddRecentFile(state.user_settings.recent_files, PathToUtf8(error_code ? file_path : absolute_path));
    SaveUserSettings(state);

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
    for (std::optional<std::size_t>* compared_index : {&state.baseline_file_index, &state.contender_file_index})
    {
        if (*compared_index == file_index)
        {
            compared_index->reset();
        }
        else if (*compared_index && **compared_index > file_index)
        {
            --**compared_index;
        }
    }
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
