#include "core/RunTable.hpp"

#include "core/Query.hpp"
#include "core/Units.hpp"

#include <algorithm>
#include <cctype>
#include <format>
#include <functional>
#include <iterator>

namespace gbva
{
namespace
{
constexpr double percent_per_ratio = 100.0;

struct ColumnDefinition
{
    std::string header;
    std::string csv_header;
    std::function<TableCell(const BenchmarkRun&)> make_cell;
};

TableCell TextCell(std::string text)
{
    return {std::move(text), std::nullopt};
}

TableCell NumberCell(std::string text, double number)
{
    return {std::move(text), number};
}

TableCell OptionalNumberCell(const std::optional<double>& number, const std::function<std::string(double)>& format)
{
    if (!number)
        return {};
    return NumberCell(format(*number), *number);
}

std::string DescribeRunType(const BenchmarkRun& run)
{
    if (run.run_type == RunType::Aggregate)
        return run.aggregate_name;
    if (run.repetition_count > 1)
        return std::format("repetition {}/{}", run.repetition_index + 1, run.repetition_count);
    return "iteration";
}

TableCell TimeCell(const BenchmarkRun& run, double nanoseconds, double ratio)
{
    if (run.skipped || !run.big_o_notation.empty() || run.rms_ratio)
        return {};
    if (run.aggregate_unit == AggregateUnit::Percentage)
        return NumberCell(FormatNumber(ratio * percent_per_ratio) + " %", ratio);
    return NumberCell(FormatDuration(nanoseconds), nanoseconds);
}

std::string DescribeStatus(const BenchmarkRun& run)
{
    if (!run.skipped)
        return {};
    return (run.error_occurred ? "error: " : "skipped: ") + run.skip_message;
}

bool AnyRun(const BenchmarkFile& file, const std::function<bool(const BenchmarkRun&)>& predicate)
{
    return std::ranges::any_of(file.runs, predicate);
}

std::vector<ColumnDefinition> DefineFixedColumns()
{
    return {
        {"Name", "name", [](const BenchmarkRun& run) { return TextCell(run.name); }},
        {"Type", "type", [](const BenchmarkRun& run) { return TextCell(DescribeRunType(run)); }},
        {"Threads", "threads",
         [](const BenchmarkRun& run) { return NumberCell(std::to_string(run.thread_count), run.thread_count); }},
        {"Iterations", "iterations", [](const BenchmarkRun& run)
         { return NumberCell(std::to_string(run.iteration_count), static_cast<double>(run.iteration_count)); }},
        {"Real time", "real_time_ns",
         [](const BenchmarkRun& run) { return TimeCell(run, run.real_time_nanoseconds, run.real_time_ratio); }},
        {"CPU time", "cpu_time_ns",
         [](const BenchmarkRun& run) { return TimeCell(run, run.cpu_time_nanoseconds, run.cpu_time_ratio); }},
    };
}

void AddThroughputColumns(const BenchmarkFile& file, std::vector<ColumnDefinition>& columns)
{
    if (AnyRun(file, [](const BenchmarkRun& run) { return run.bytes_per_second.has_value(); }))
    {
        columns.push_back({"Bytes/s", "bytes_per_second", [](const BenchmarkRun& run)
                           { return OptionalNumberCell(run.bytes_per_second, FormatByteRate); }});
    }
    if (AnyRun(file, [](const BenchmarkRun& run) { return run.items_per_second.has_value(); }))
    {
        columns.push_back({"Items/s", "items_per_second", [](const BenchmarkRun& run)
                           {
                               return OptionalNumberCell(run.items_per_second,
                                                         [](double value) { return FormatDecimal(value, "items/s"); });
                           }});
    }
    for (const std::string& counter_name : ListCounterNames(file))
    {
        columns.push_back({counter_name, counter_name, [counter_name](const BenchmarkRun& run)
                           {
                               const auto found = run.counters.find(counter_name);
                               if (found == run.counters.end())
                                   return TableCell{};
                               return NumberCell(FormatDecimal(found->second, ""), found->second);
                           }});
    }
}

void AddDescriptiveColumns(const BenchmarkFile& file, std::vector<ColumnDefinition>& columns)
{
    if (AnyRun(file, [](const BenchmarkRun& run) { return !run.label.empty(); }))
        columns.push_back({"Label", "label", [](const BenchmarkRun& run) { return TextCell(run.label); }});
    if (AnyRun(file, [](const BenchmarkRun& run) { return !run.big_o_notation.empty(); }))
        columns.push_back({"Big O", "big_o", [](const BenchmarkRun& run) { return TextCell(run.big_o_notation); }});
    if (AnyRun(file, [](const BenchmarkRun& run) { return run.rms_ratio.has_value(); }))
    {
        columns.push_back({"RMS", "rms", [](const BenchmarkRun& run)
                           {
                               return OptionalNumberCell(run.rms_ratio, [](double ratio)
                                                         { return FormatNumber(ratio * percent_per_ratio) + " %"; });
                           }});
    }
    if (AnyRun(file, [](const BenchmarkRun& run) { return run.skipped; }))
        columns.push_back({"Status", "status", [](const BenchmarkRun& run) { return TextCell(DescribeStatus(run)); }});
}

bool CellLess(const TableCell& left, const TableCell& right)
{
    if (left.number && right.number)
        return *left.number < *right.number;
    if (left.number != right.number)
        return left.number.has_value();
    if (left.text.empty() != right.text.empty())
        return !left.text.empty();
    return left.text < right.text;
}

std::string EscapeMarkdown(const std::string& text)
{
    std::string escaped_text;
    for (const char character : text)
    {
        if (character == '|')
            escaped_text += '\\';
        escaped_text += character;
    }
    return escaped_text;
}

std::string QuoteCsv(const std::string& text)
{
    if (text.find_first_of(",\"\n") == std::string::npos)
        return text;
    std::string quoted_text = "\"";
    for (const char character : text)
    {
        quoted_text += character;
        if (character == '"')
            quoted_text += '"';
    }
    return quoted_text + "\"";
}

bool ContainsIgnoringCase(std::string_view text, std::string_view term)
{
    const auto equal_ignoring_case = [](char left, char right)
    { return std::tolower(static_cast<unsigned char>(left)) == std::tolower(static_cast<unsigned char>(right)); };
    return !std::ranges::search(text, term, equal_ignoring_case).empty();
}

std::string_view TrimSpaces(std::string_view text)
{
    const std::size_t first = text.find_first_not_of(' ');
    if (first == std::string_view::npos)
        return {};
    return text.substr(first, text.find_last_not_of(' ') - first + 1);
}

std::string JoinRow(const std::vector<std::string>& cells, std::string_view separator, std::string_view prefix,
                    std::string_view suffix)
{
    std::string line(prefix);
    for (std::size_t i = 0; i < cells.size(); ++i)
    {
        if (i > 0)
            line += separator;
        line += cells[i];
    }
    return line + std::string(suffix) + "\n";
}
}

RunTable BuildRunTable(const BenchmarkFile& file)
{
    std::vector<ColumnDefinition> columns = DefineFixedColumns();
    AddThroughputColumns(file, columns);
    AddDescriptiveColumns(file, columns);

    RunTable table;
    for (const ColumnDefinition& column : columns)
    {
        table.headers.push_back(column.header);
        table.csv_headers.push_back(column.csv_header);
    }
    for (const BenchmarkRun& run : file.runs)
    {
        std::vector<TableCell>& row = table.rows.emplace_back();
        for (const ColumnDefinition& column : columns)
        {
            row.push_back(column.make_cell(run));
        }
    }
    return table;
}

void SortRows(const RunTable& table, std::vector<std::size_t>& row_order, std::size_t column_index, bool is_ascending)
{
    std::ranges::stable_sort(row_order,
                             [&table, column_index, is_ascending](std::size_t first_row, std::size_t second_row)
                             {
                                 const TableCell& first = table.rows[first_row][column_index];
                                 const TableCell& second = table.rows[second_row][column_index];
                                 return is_ascending ? CellLess(first, second) : CellLess(second, first);
                             });
}

bool MatchesTextFilter(std::string_view text, std::string_view filter)
{
    bool has_include_term = false;
    bool matches_include_term = false;
    std::size_t term_start = 0;
    while (term_start <= filter.size())
    {
        const std::size_t term_end = std::min(filter.find(',', term_start), filter.size());
        const std::string_view term = TrimSpaces(filter.substr(term_start, term_end - term_start));
        term_start = term_end + 1;
        if (term.empty() || term == "-")
            continue;
        if (term.front() == '-')
        {
            if (ContainsIgnoringCase(text, term.substr(1)))
                return false;
            continue;
        }
        has_include_term = true;
        matches_include_term = matches_include_term || ContainsIgnoringCase(text, term);
    }
    return !has_include_term || matches_include_term;
}

std::string FormatMarkdown(const RunTable& table, std::span<const std::size_t> row_order)
{
    std::vector<std::string> header_cells;
    std::ranges::transform(table.headers, std::back_inserter(header_cells), EscapeMarkdown);
    std::string markdown = JoinRow(header_cells, " | ", "| ", " |");
    markdown += JoinRow(std::vector<std::string>(table.headers.size(), "---"), " | ", "| ", " |");
    for (const std::size_t row_index : row_order)
    {
        std::vector<std::string> cells;
        for (const TableCell& cell : table.rows[row_index])
        {
            cells.push_back(EscapeMarkdown(cell.text));
        }
        markdown += JoinRow(cells, " | ", "| ", " |");
    }
    return markdown;
}

std::string FormatCsv(const RunTable& table, std::span<const std::size_t> row_order)
{
    std::string csv = JoinRow(table.csv_headers, ",", "", "");
    for (const std::size_t row_index : row_order)
    {
        std::vector<std::string> cells;
        for (const TableCell& cell : table.rows[row_index])
        {
            cells.push_back(cell.number ? std::format("{}", *cell.number) : QuoteCsv(cell.text));
        }
        csv += JoinRow(cells, ",", "", "");
    }
    return csv;
}
}
