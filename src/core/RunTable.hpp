#pragma once

#include "core/Model.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace gbva
{
struct TableCell
{
    std::string text;             // as displayed and copied as Markdown
    std::optional<double> number; // raw value for sorting and CSV; times in nanoseconds
};

// Every field of every run, one row per run in file order. Optional columns (throughput, counters, label,
// complexity, status) appear only when at least one run has a value for them.
struct RunTable
{
    std::vector<std::string> headers;
    std::vector<std::string> csv_headers;
    std::vector<std::vector<TableCell>> rows;
};

RunTable BuildRunTable(const BenchmarkFile& file);

// Numbers sort before text; rows without a value sort last when ascending.
void SortRows(const RunTable& table, std::vector<std::size_t>& row_order, std::size_t column_index, bool is_ascending);

// Comma-separated, case-insensitive terms: "sort,-stable" keeps names containing "sort" but not "stable".
bool MatchesTextFilter(std::string_view text, std::string_view filter);

std::string FormatMarkdown(const RunTable& table, std::span<const std::size_t> row_order);
std::string FormatCsv(const RunTable& table, std::span<const std::size_t> row_order);
}
