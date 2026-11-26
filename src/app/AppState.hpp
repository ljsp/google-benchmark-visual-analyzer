#pragma once

#include "core/Model.hpp"
#include "core/RunTable.hpp"
#include "views/TableView.hpp"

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

struct AppState
{
    std::vector<LoadedFile> files;
    std::optional<std::size_t> selected_file_index;
    std::vector<LogEntry> log;
    bool is_open_dialog_requested = false;
    bool is_about_requested = false;
    bool is_quit_requested = false;
};

void Log(AppState& state, LogLevel level, std::string message);

// Loads a file, or reloads it when it is already open, and selects it. Problems go to the log.
void OpenFile(AppState& state, const std::filesystem::path& file_path);
void CloseFile(AppState& state, std::size_t file_index);

LoadedFile* SelectedFile(AppState& state);
std::string DisplayName(const LoadedFile& file);
}
