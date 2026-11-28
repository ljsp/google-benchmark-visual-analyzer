#include "app/Panels.hpp"

#include "chart/Theme.hpp"
#include "views/ChartView.hpp"

#include <array>
#include <utility>

namespace gbva::app
{
namespace
{
constexpr std::array<std::pair<const char*, ViewTab>, 5> view_tabs = {{{"Table", ViewTab::Table},
                                                                       {"Bar", ViewTab::Bar},
                                                                       {"Scaling", ViewTab::Scaling},
                                                                       {"Counter", ViewTab::Counter},
                                                                       {"Compare", ViewTab::Compare}}};

void DrawChartTab(AppState& state, ViewTab tab, ChartViewState& chart_view)
{
    const Expected<chart::ChartSpec, std::string> spec = BuildViewChart(state, tab);
    if (!spec)
    {
        ImGui::TextColored(colors::warning_text, "%s", spec.error().c_str());
        ImGui::TextDisabled("Change the query in the Query panel.");
        chart_view.displayed_spec.reset();
        return;
    }
    if (!chart_view.displayed_spec || *chart_view.displayed_spec != *spec)
    {
        chart_view.displayed_spec = *spec;
        chart_view.remaining_fit_frames = constants::chart_fit_frame_count;
    }
    const bool fit_axes = chart_view.remaining_fit_frames > 0;
    views::DrawChart(*spec, chart::GetTheme(state.gui_theme), ImVec2(-1.0F, -1.0F), fit_axes);
    if (fit_axes)
        --chart_view.remaining_fit_frames;
}

void DrawTab(AppState& state, LoadedFile& file, ViewTab tab)
{
    state.active_view = tab;
    ChartViewState* chart_view = ChartViewFor(state, tab);
    if (chart_view == nullptr)
    {
        ImGui::PushID(DisplayName(file).c_str());
        views::DrawTableView(file.table, file.table_state);
        ImGui::PopID();
        return;
    }
    DrawChartTab(state, tab, *chart_view);
}
}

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
            for (const auto& [tab_name, tab] : view_tabs)
            {
                if (ImGui::BeginTabItem(tab_name))
                {
                    DrawTab(state, *file, tab);
                    ImGui::EndTabItem();
                }
            }
            ImGui::EndTabBar();
        }
    }
    ImGui::End();
}
}
