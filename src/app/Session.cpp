#include "app/AppState.hpp"

#include "core/JsonParser.hpp"
#include "core/Paths.hpp"

#include <imgui.h>
#include <implot.h>

#include <format>
#include <system_error>

namespace gbva::app
{
namespace
{
constexpr std::chrono::milliseconds reload_check_interval{500};

void ReloadIfChanged(AppState& state, LoadedFile& file)
{
    std::error_code error_code;
    const auto write_time = std::filesystem::last_write_time(file.data.source_path, error_code);
    if (error_code || write_time == file.last_write_time)
        return;
    file.last_write_time = write_time;

    // A benchmark may still be writing the file: keep the old data and try again at the next change.
    Expected<BenchmarkFile, ParseError> reloaded_file = LoadBenchmarkFile(file.data.source_path);
    const std::string file_name = DisplayName(file);
    if (!reloaded_file)
    {
        Log(state, LogLevel::Warning,
            std::format("{} changed but cannot be read: {}", file_name, reloaded_file.error().message));
        return;
    }
    file.data = std::move(*reloaded_file);
    file.table = BuildRunTable(file.data);
    file.table_state.row_order.clear();
    Log(state, LogLevel::Info, std::format("Reloaded {} ({} runs)", file_name, file.data.runs.size()));
}
}

void LoadUserSettings(AppState& state, const std::filesystem::path& settings_path)
{
    state.user_settings_path = settings_path;
    const auto settings_text = ReadFileText(settings_path);
    if (settings_text)
        state.user_settings = ParseUserSettings(*settings_text);
    const std::optional<chart::ThemeKind> theme = chart::ParseThemeKind(state.user_settings.gui_theme);
    ApplyGuiTheme(state, theme == chart::ThemeKind::Light ? chart::ThemeKind::Light : chart::ThemeKind::Dark);
}

void SaveUserSettings(AppState& state)
{
    if (state.user_settings_path.empty())
        return;
    const auto saved = WriteFileText(state.user_settings_path, FormatUserSettings(state.user_settings));
    if (!saved)
        Log(state, LogLevel::Warning, saved.error());
}

void ApplyGuiTheme(AppState& state, chart::ThemeKind theme)
{
    state.gui_theme = theme;
    state.user_settings.gui_theme = std::string(chart::ThemeKindKey(theme));
    if (theme == chart::ThemeKind::Light)
    {
        ImGui::StyleColorsLight();
        ImPlot::StyleColorsLight();
    }
    else
    {
        ImGui::StyleColorsDark();
        ImPlot::StyleColorsDark();
    }
    // Charts refit and recolour on their next frame.
    for (ChartViewState& chart_view : state.chart_views)
    {
        chart_view.displayed_spec.reset();
    }
}

void ReloadChangedFiles(AppState& state)
{
    const auto now = std::chrono::steady_clock::now();
    if (now - state.last_reload_check < reload_check_interval)
        return;
    state.last_reload_check = now;
    for (LoadedFile& file : state.files)
    {
        ReloadIfChanged(state, file);
    }
}
}
