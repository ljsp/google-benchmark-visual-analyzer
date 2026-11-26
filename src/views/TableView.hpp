#pragma once

#include "core/RunTable.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace gbva::views
{
struct TableViewState
{
    std::string name_filter;            // see MatchesTextFilter
    std::vector<std::size_t> row_order; // indices into RunTable::rows, in display order
};

// Sortable, filterable table of every run; copies the visible rows as Markdown or CSV.
void DrawTableView(const RunTable& table, TableViewState& state);
}
