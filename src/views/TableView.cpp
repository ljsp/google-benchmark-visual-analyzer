#include "views/TableView.hpp"

#include <imgui.h>
#include <imgui_stdlib.h>

#include <numeric>
#include <span>

namespace gbva::views
{
namespace
{
constexpr float filter_width_in_font_sizes = 16.0F;
constexpr int frozen_column_count = 1;
constexpr int frozen_row_count = 1;
constexpr ImGuiTableFlags table_flags = ImGuiTableFlags_Sortable | ImGuiTableFlags_Resizable |
                                        ImGuiTableFlags_Reorderable | ImGuiTableFlags_Hideable | ImGuiTableFlags_RowBg |
                                        ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollX |
                                        ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingFixedFit;

void ResetRowOrderIfStale(const RunTable& table, TableViewState& state)
{
    if (state.row_order.size() == table.rows.size())
        return;
    state.row_order.resize(table.rows.size());
    std::iota(state.row_order.begin(), state.row_order.end(), std::size_t{0});
}

std::vector<std::size_t> FindVisibleRows(const RunTable& table, const TableViewState& state)
{
    std::vector<std::size_t> visible_rows;
    for (const std::size_t row_index : state.row_order)
    {
        const std::string& run_name = table.rows[row_index].front().text;
        if (MatchesTextFilter(run_name, state.name_filter))
            visible_rows.push_back(row_index);
    }
    return visible_rows;
}

void DrawToolbar(const RunTable& table, TableViewState& state, std::span<const std::size_t> visible_rows)
{
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * filter_width_in_font_sizes);
    ImGui::InputTextWithHint("##name_filter", "Filter: sort,-stable", &state.name_filter);
    ImGui::SameLine();
    if (ImGui::Button("Copy as Markdown"))
        ImGui::SetClipboardText(FormatMarkdown(table, visible_rows).c_str());
    ImGui::SameLine();
    if (ImGui::Button("Copy as CSV"))
        ImGui::SetClipboardText(FormatCsv(table, visible_rows).c_str());
    ImGui::SameLine();
    ImGui::TextDisabled("%zu of %zu runs", visible_rows.size(), table.rows.size());
}

// Returns true when the order changed.
bool ApplySortSpecs(const RunTable& table, TableViewState& state)
{
    ImGuiTableSortSpecs* sort_specs = ImGui::TableGetSortSpecs();
    if (sort_specs == nullptr || !sort_specs->SpecsDirty)
        return false;
    if (sort_specs->SpecsCount > 0)
    {
        const ImGuiTableColumnSortSpecs& column_specs = sort_specs->Specs[0];
        const bool is_ascending = column_specs.SortDirection == ImGuiSortDirection_Ascending;
        SortRows(table, state.row_order, static_cast<std::size_t>(column_specs.ColumnIndex), is_ascending);
    }
    sort_specs->SpecsDirty = false;
    return true;
}

void DrawRows(const RunTable& table, std::span<const std::size_t> visible_rows)
{
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(visible_rows.size()));
    while (clipper.Step())
    {
        for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i)
        {
            ImGui::TableNextRow();
            for (const TableCell& cell : table.rows[visible_rows[static_cast<std::size_t>(i)]])
            {
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(cell.text.c_str());
            }
        }
    }
}
}

void DrawTableView(const RunTable& table, TableViewState& state)
{
    ResetRowOrderIfStale(table, state);
    std::vector<std::size_t> visible_rows = FindVisibleRows(table, state);
    DrawToolbar(table, state, visible_rows);

    const int column_count = static_cast<int>(table.headers.size());
    if (!ImGui::BeginTable("runs", column_count, table_flags))
        return;

    ImGui::TableSetupScrollFreeze(frozen_column_count, frozen_row_count);
    for (std::size_t i = 0; i < table.headers.size(); ++i)
    {
        const ImGuiTableColumnFlags column_flags = i == 0 ? ImGuiTableColumnFlags_NoHide : ImGuiTableColumnFlags_None;
        ImGui::TableSetupColumn(table.headers[i].c_str(), column_flags);
    }
    ImGui::TableHeadersRow();

    if (ApplySortSpecs(table, state))
        visible_rows = FindVisibleRows(table, state);
    DrawRows(table, visible_rows);
    ImGui::EndTable();
}
}
