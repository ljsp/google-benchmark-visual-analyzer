#pragma once

#include "chart/Builders.hpp"
#include "chart/SvgWriter.hpp"
#include "core/Model.hpp"
#include "core/RunTable.hpp"
#include "core/UserSettings.hpp"
#include "views/TableView.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace gbva::app
{
enum class LogLevel
{
    Info,
    Warning,
    Error
};

struct LogEntry
{
    LogLevel level = LogLevel::Info;
    std::string message;
};

struct LoadedFile
{
    BenchmarkFile data;
    RunTable table;
    views::TableViewState table_state;
    std::filesystem::file_time_type last_write_time;
};

enum class ViewTab
{
    Table,
    Bar,
    Scaling,
    Counter,
    Compare
};

constexpr std::size_t chart_view_count = 4;

// One per chart tab: what the query panel edits, and the last chart drawn, to refit the axes when it changes.
struct ChartViewState
{
    chart::ChartRequest request;
    std::optional<chart::ChartSpec> displayed_spec;
    int remaining_fit_frames = 0;
};

std::array<ChartViewState, chart_view_count> MakeDefaultChartViews();

// How "Export view" writes the current chart; the GUI theme does not apply to exported files.
struct ExportSettings
{
    int width = constants::default_image_width;
    int height = constants::default_image_height;
    chart::ThemeKind theme = chart::ThemeKind::Auto;
    bool is_transparent = true;
    chart::TextMode text_mode = chart::TextMode::Text;
    bool includes_tooltips = false; // SVG only
    double pixel_scale = 2.0;       // PNG pixels per SVG pixel
    std::optional<std::filesystem::path> last_export_path;
};

struct AppState
{
    std::vector<LoadedFile> files;
    std::optional<std::size_t> selected_file_index;
    std::optional<std::size_t> baseline_file_index; // without a choice, the first two files are compared
    std::optional<std::size_t> contender_file_index;
    ViewTab active_view = ViewTab::Table;
    std::array<ChartViewState, chart_view_count> chart_views = MakeDefaultChartViews();
    ExportSettings export_settings;
    UserSettings user_settings;
    std::filesystem::path user_settings_path; // empty: settings are not saved
    chart::ThemeKind gui_theme = chart::ThemeKind::Dark;
    std::chrono::steady_clock::time_point last_reload_check;
    std::vector<LogEntry> log;
    bool is_open_dialog_requested = false;
    bool is_export_requested = false;
    bool is_save_to_config_requested = false;
    bool is_about_requested = false;
    bool is_quit_requested = false;
};

void Log(AppState& state, LogLevel level, std::string message);

// Loads a file, or reloads it when it is already open, and selects it. Problems go to the log.
void OpenFile(AppState& state, const std::filesystem::path& file_path);
void CloseFile(AppState& state, std::size_t file_index);

LoadedFile* SelectedFile(AppState& state);
std::string DisplayName(const LoadedFile& file);

// The chart state of a chart tab, or null for the table.
ChartViewState* ChartViewFor(AppState& state, ViewTab tab);
std::optional<chart::ChartKind> ChartKindFor(ViewTab tab);

struct ComparedFiles
{
    const LoadedFile* baseline = nullptr;
    const LoadedFile* contender = nullptr;
};

ComparedFiles FindComparedFiles(const AppState& state);

// The chart of a tab: from the selected file, or from the baseline and contender for the compare tab.
Expected<chart::ChartSpec, std::string> BuildViewChart(AppState& state, ViewTab tab);

// The files a chart tab reads, for "Save view to config".
std::vector<std::filesystem::path> ViewInputs(AppState& state, ViewTab tab);

// Reads gbva.ini from the settings folder and applies the GUI theme it names.
void LoadUserSettings(AppState& state, const std::filesystem::path& settings_path);
void SaveUserSettings(AppState& state);

// Switches the Dear ImGui and ImPlot colours and the chart theme of the GUI (dark or light).
void ApplyGuiTheme(AppState& state, chart::ThemeKind theme);

// Hot reload: re-parses open files whose modification time changed, at most twice a second.
void ReloadChangedFiles(AppState& state);
}
