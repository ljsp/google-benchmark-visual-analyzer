#include "app/Panels.hpp"

#include "core/Paths.hpp"

#include <format>
#include <optional>

namespace gbva::app
{
namespace
{
// Returns true when the close button was pressed.
bool DrawFileEntry(AppState& state, std::size_t file_index)
{
    const LoadedFile& file = state.files[file_index];
    ImGui::PushID(static_cast<int>(file_index));
    const bool close_pressed = ImGui::SmallButton("x");
    ImGui::SameLine();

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
