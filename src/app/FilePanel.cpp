#include "app/Panels.hpp"

#include "core/Paths.hpp"

#include <format>
#include <optional>

namespace gbva::app
{
namespace
{
constexpr ImVec4 active_role_color{0.85F, 0.5F, 0.1F, 1.0F};

// A small toggle marking the file as the baseline (B) or the contender (C) of the Compare tab.
void DrawRoleToggle(const char* label, const char* tooltip, std::size_t file_index, bool is_active,
                    std::optional<std::size_t>& role_index, std::optional<std::size_t>& other_role_index)
{
    if (is_active)
        ImGui::PushStyleColor(ImGuiCol_Button, active_role_color);
    if (ImGui::SmallButton(label))
    {
        role_index = is_active ? std::nullopt : std::optional<std::size_t>(file_index);
        if (other_role_index == role_index)
            other_role_index.reset();
    }
    if (is_active)
        ImGui::PopStyleColor();
    ImGui::SetItemTooltip("%s", tooltip);
    ImGui::SameLine();
}

void DrawRoleToggles(AppState& state, std::size_t file_index)
{
    const ComparedFiles compared_files = FindComparedFiles(state);
    const LoadedFile* file = &state.files[file_index];
    DrawRoleToggle("B", "Baseline of the Compare tab", file_index, compared_files.baseline == file,
                   state.baseline_file_index, state.contender_file_index);
    DrawRoleToggle("C", "Contender of the Compare tab", file_index, compared_files.contender == file,
                   state.contender_file_index, state.baseline_file_index);
}

// Returns true when the close button was pressed.
bool DrawFileEntry(AppState& state, std::size_t file_index)
{
    ImGui::PushID(static_cast<int>(file_index));
    const bool close_pressed = ImGui::SmallButton("x");
    ImGui::SameLine();
    DrawRoleToggles(state, file_index);
    const LoadedFile& file = state.files[file_index];

    const bool is_selected = state.selected_file_index == file_index;
    const std::string label = std::format("{} ({} runs)", DisplayName(file), file.data.runs.size());
    if (ImGui::Selectable(label.c_str(), is_selected))
        state.selected_file_index = file_index;
    ImGui::SetItemTooltip("%s", PathToUtf8(file.data.source_path).c_str());
    if (!file.data.warnings.empty())
    {
        ImGui::SameLine();
        ImGui::TextColored(colors::warning_text, "(%zu warnings)", file.data.warnings.size());
    }
    ImGui::PopID();
    return close_pressed;
}
}

void DrawFilePanel(AppState& state)
{
    if (ImGui::Begin(window_names::files))
    {
        if (ImGui::Button("Open..."))
            state.is_open_dialog_requested = true;
        ImGui::SameLine();
        ImGui::TextDisabled("or drop JSON files on the window");
        ImGui::Separator();

        std::optional<std::size_t> file_to_close;
        for (std::size_t i = 0; i < state.files.size(); ++i)
        {
            if (DrawFileEntry(state, i))
                file_to_close = i;
        }
        if (file_to_close)
            CloseFile(state, *file_to_close);
    }
    ImGui::End();
}
}
