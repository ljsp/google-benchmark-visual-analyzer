#include "app/Export.hpp"
#include "app/Panels.hpp"

#include <GLFW/glfw3.h>
#include <implot.h>

namespace gbva::app
{
namespace
{
constexpr const char* about_popup_name = "About gbva";

void DrawFileMenu(AppState& state)
{
    if (!ImGui::BeginMenu("File"))
        return;
    if (ImGui::MenuItem("Open...", "Ctrl+O"))
        state.is_open_dialog_requested = true;
    const bool has_selection = SelectedFile(state) != nullptr;
    if (ImGui::MenuItem("Close", nullptr, false, has_selection))
        CloseFile(state, *state.selected_file_index);
    ImGui::Separator();
    const bool shows_chart = has_selection && ChartViewFor(state, state.active_view) != nullptr;
    if (ImGui::MenuItem("Export view...", "Ctrl+E", false, shows_chart))
        state.is_export_requested = true;
    if (ImGui::MenuItem("Save view to config...", nullptr, false, shows_chart))
        state.is_save_to_config_requested = true;
    if (ImGui::MenuItem("Open last export", nullptr, false, state.export_settings.last_export_path.has_value()))
        OpenLastExport(state);
    ImGui::Separator();
    if (ImGui::MenuItem("Exit"))
        state.is_quit_requested = true;
    ImGui::EndMenu();
}
}

void DrawMainMenu(AppState& state)
{
    if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_O, ImGuiInputFlags_RouteGlobal))
        state.is_open_dialog_requested = true;
    if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_E, ImGuiInputFlags_RouteGlobal))
        state.is_export_requested = true;

    if (!ImGui::BeginMainMenuBar())
        return;
    DrawFileMenu(state);
    if (ImGui::BeginMenu("Help"))
    {
        if (ImGui::MenuItem("About"))
            state.is_about_requested = true;
        ImGui::EndMenu();
    }
    ImGui::EndMainMenuBar();
}

void DrawAboutPopup(AppState& state)
{
    if (state.is_about_requested)
    {
        ImGui::OpenPopup(about_popup_name);
        state.is_about_requested = false;
    }
    if (!ImGui::BeginPopupModal(about_popup_name, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;

    ImGui::TextUnformatted("Google Benchmark Visual Analyzer");
    ImGui::TextDisabled("Charts for Google Benchmark JSON output. MIT License.");
    ImGui::Separator();
    ImGui::Text("Dear ImGui %s, ImPlot %s, GLFW %s", IMGUI_VERSION, IMPLOT_VERSION, glfwGetVersionString());
    ImGui::TextDisabled("Font: Inter, SIL Open Font License 1.1");
    if (ImGui::Button("Close"))
        ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}
}
