#pragma once

#include "app/AppState.hpp"

#include <imgui.h>

namespace gbva::app
{
namespace window_names
{
constexpr const char* files = "Files";
constexpr const char* query = "Query";
constexpr const char* views = "Views";
constexpr const char* context = "Context";
constexpr const char* log = "Log";
}

namespace colors
{
constexpr ImVec4 warning_text{1.0F, 0.75F, 0.25F, 1.0F};
constexpr ImVec4 error_text{1.0F, 0.4F, 0.4F, 1.0F};
}

void BuildDefaultDockLayout(ImGuiID dockspace_id);
void DrawMainMenu(AppState& state);
void DrawAboutPopup(AppState& state);
void DrawFilePanel(AppState& state);
void DrawQueryPanel(AppState& state);
void DrawContextPanel(AppState& state);
void DrawLogPanel(AppState& state);
void DrawViewPanel(AppState& state);
}
