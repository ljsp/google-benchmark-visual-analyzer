#include "app/Panels.hpp"

#include <imgui_internal.h>

namespace gbva::app
{
namespace
{
constexpr float left_column_ratio = 0.22F;
constexpr float right_column_ratio = 0.24F;
constexpr float log_row_ratio = 0.2F;
constexpr float files_row_ratio = 0.35F;
}

// Used when imgui.ini holds no layout yet: files and query on the left, views in the centre,
// context on the right, log at the bottom.
void BuildDefaultDockLayout(ImGuiID dockspace_id)
{
    ImGui::DockBuilderRemoveNode(dockspace_id);
    ImGui::DockBuilderAddNode(dockspace_id, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dockspace_id, ImGui::GetMainViewport()->WorkSize);

    ImGuiID center_id = dockspace_id;
    const ImGuiID left_id =
        ImGui::DockBuilderSplitNode(center_id, ImGuiDir_Left, left_column_ratio, nullptr, &center_id);
    const ImGuiID right_id =
        ImGui::DockBuilderSplitNode(center_id, ImGuiDir_Right, right_column_ratio, nullptr, &center_id);
    const ImGuiID bottom_id = ImGui::DockBuilderSplitNode(center_id, ImGuiDir_Down, log_row_ratio, nullptr, &center_id);
    ImGuiID query_id = 0;
    const ImGuiID files_id = ImGui::DockBuilderSplitNode(left_id, ImGuiDir_Up, files_row_ratio, nullptr, &query_id);

    ImGui::DockBuilderDockWindow(window_names::files, files_id);
    ImGui::DockBuilderDockWindow(window_names::query, query_id);
    ImGui::DockBuilderDockWindow(window_names::views, center_id);
    ImGui::DockBuilderDockWindow(window_names::context, right_id);
    ImGui::DockBuilderDockWindow(window_names::log, bottom_id);
    ImGui::DockBuilderFinish(dockspace_id);
}
}
