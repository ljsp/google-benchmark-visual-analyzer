#include "app/Application.hpp"

#include "app/Export.hpp"
#include "app/Panels.hpp"
#include "platform/FileDialog.hpp"
#include "platform/Window.hpp"

#include <imgui_internal.h>

#include <cstdlib>
#include <format>
#include <iostream>

namespace gbva::app
{
namespace
{
constexpr int initial_window_width = 1280;
constexpr int initial_window_height = 800;
constexpr const char* window_title = "Google Benchmark Visual Analyzer";
constexpr ImVec4 clear_color{0.08F, 0.08F, 0.09F, 1.0F};

void DrawFrame(AppState& state)
{
    DrawMainMenu(state);
    const ImGuiID dockspace_id = ImGui::GetID("main_dockspace");
    if (ImGui::DockBuilderGetNode(dockspace_id) == nullptr)
        BuildDefaultDockLayout(dockspace_id);
    ImGui::DockSpaceOverViewport(dockspace_id, ImGui::GetMainViewport());

    DrawFilePanel(state);
    DrawViewPanel(state);
    DrawQueryPanel(state);
    DrawContextPanel(state);
    DrawLogPanel(state);
    DrawAboutPopup(state);
}

// Native dialogs block, so they run between frames rather than inside one.
void ShowOpenFileDialog(AppState& state)
{
    state.is_open_dialog_requested = false;
    const std::vector<platform::FileFilter> filters = {{"Google Benchmark JSON", "json"}};
    const auto selected_paths = platform::ShowOpenDialog(filters);
    if (!selected_paths)
    {
        Log(state, LogLevel::Error, selected_paths.error());
        return;
    }
    for (const std::filesystem::path& file_path : *selected_paths)
    {
        OpenFile(state, file_path);
    }
}

void RunMainLoop(platform::Window& window, AppState& state)
{
    while (!window.ShouldClose() && !state.is_quit_requested)
    {
        platform::Window::PollEvents();
        if (window.IsMinimized())
        {
            platform::Window::WaitBriefly();
            continue;
        }
        for (const std::filesystem::path& dropped_path : window.TakeDroppedPaths())
        {
            OpenFile(state, dropped_path);
        }

        platform::Window::BeginFrame();
        DrawFrame(state);
        window.EndFrame(clear_color);

        if (state.is_open_dialog_requested)
            ShowOpenFileDialog(state);
        if (state.is_export_requested)
            ExportActiveChart(state);
        if (state.is_save_to_config_requested)
            SaveViewToConfig(state);
    }
}
}

int RunGui(std::span<const std::filesystem::path> initial_files)
{
    const auto window =
        platform::Window::Create({initial_window_width, initial_window_height, std::string(window_title)});
    if (!window)
    {
        std::cerr << std::format("gbva: {}\n", window.error());
        return EXIT_FAILURE;
    }

    AppState state;
    for (const std::filesystem::path& file_path : initial_files)
    {
        OpenFile(state, file_path);
    }
    RunMainLoop(**window, state);
    return EXIT_SUCCESS;
}
}
