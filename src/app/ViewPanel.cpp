#include "app/Panels.hpp"

namespace gbva::app
{
void DrawViewPanel(AppState& state)
{
    if (ImGui::Begin(window_names::views))
    {
        LoadedFile* file = SelectedFile(state);
        if (file == nullptr)
        {
            ImGui::TextDisabled("Open a Google Benchmark JSON file with File > Open, or drop it on the window.");
        }
        else if (ImGui::BeginTabBar("view_tabs"))
        {
            if (ImGui::BeginTabItem("Table"))
            {
                ImGui::PushID(DisplayName(*file).c_str());
                views::DrawTableView(file->table, file->table_state);
                ImGui::PopID();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
    }
    ImGui::End();
}
}
