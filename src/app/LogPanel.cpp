#include "app/Panels.hpp"

namespace gbva::app
{
namespace
{
void DrawLogEntry(const LogEntry& entry)
{
    switch (entry.level)
    {
        case LogLevel::Info:
            ImGui::TextUnformatted(entry.message.c_str());
            break;
        case LogLevel::Warning:
            ImGui::TextColored(colors::warning_text, "%s", entry.message.c_str());
            break;
        case LogLevel::Error:
            ImGui::TextColored(colors::error_text, "%s", entry.message.c_str());
            break;
    }
}
}

void DrawLogPanel(AppState& state)
{
    if (ImGui::Begin(window_names::log))
    {
        if (ImGui::SmallButton("Clear"))
            state.log.clear();
        ImGui::Separator();
        if (ImGui::BeginChild("log_lines"))
        {
            for (const LogEntry& entry : state.log)
            {
                DrawLogEntry(entry);
            }
            // Follow new messages unless the user scrolled up to read older ones.
            if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
                ImGui::SetScrollHereY(1.0F);
        }
        ImGui::EndChild();
    }
    ImGui::End();
}
}
