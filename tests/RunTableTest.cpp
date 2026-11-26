#include "TestSupport.hpp"

#include "core/RunTable.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <numeric>

namespace gbva::tests
{
namespace
{
std::vector<std::size_t> AllRows(const RunTable& table)
{
    std::vector<std::size_t> row_order(table.rows.size());
    std::iota(row_order.begin(), row_order.end(), std::size_t{0});
    return row_order;
}

std::ptrdiff_t ColumnIndex(const RunTable& table, std::string_view header)
{
    return std::ranges::find(table.headers, header) - table.headers.begin();
}

TEST(RunTableTest, HasOneRowPerRunAndOptionalColumnsOnlyWhenUsed)
{
    const RunTable counters_table = BuildRunTable(LoadFixture("counters.json"));
    const RunTable arguments_table = BuildRunTable(LoadFixture("arguments.json"));
    constexpr std::size_t counters_run_count = 36;
    constexpr std::size_t arguments_column_count = 6;

    EXPECT_EQ(counters_table.rows.size(), counters_run_count);
    EXPECT_NE(std::ranges::find(counters_table.headers, "Bytes/s"), counters_table.headers.end());
    EXPECT_NE(std::ranges::find(counters_table.headers, "load_factor"), counters_table.headers.end());
    EXPECT_NE(std::ranges::find(counters_table.headers, "Label"), counters_table.headers.end());
    EXPECT_EQ(arguments_table.headers.size(), arguments_column_count);
}

TEST(RunTableTest, LeavesTimesOfSkippedRunsEmptyAndDescribesThem)
{
    const BenchmarkFile file = LoadFixture("edge_cases.json");
    const RunTable table = BuildRunTable(file);
    const auto skipped_run = std::ranges::find(file.runs, "BM_GpuUpload", &BenchmarkRun::name);
    ASSERT_NE(skipped_run, file.runs.end());
    const std::vector<TableCell>& row = table.rows[static_cast<std::size_t>(skipped_run - file.runs.begin())];

    EXPECT_TRUE(row[static_cast<std::size_t>(ColumnIndex(table, "Real time"))].text.empty());
    EXPECT_EQ(row[static_cast<std::size_t>(ColumnIndex(table, "Status"))].text, "skipped: no GPU device selected");
}

TEST(RunTableTest, SortsNumbersBeforeEmptyCells)
{
    const RunTable table = BuildRunTable(LoadFixture("edge_cases.json"));
    std::vector<std::size_t> row_order = AllRows(table);
    const auto real_time_column = static_cast<std::size_t>(ColumnIndex(table, "Real time"));

    SortRows(table, row_order, real_time_column, true);

    EXPECT_TRUE(table.rows[row_order.front()][real_time_column].number.has_value());
    EXPECT_FALSE(table.rows[row_order.back()][real_time_column].number.has_value());
    EXPECT_LT(*table.rows[row_order[0]][real_time_column].number, *table.rows[row_order[1]][real_time_column].number);
}

TEST(RunTableTest, FormatsMarkdownAndCsv)
{
    const RunTable table = BuildRunTable(LoadFixture("edge_cases.json"));
    const std::vector<std::size_t> first_row = {0};

    const std::string markdown = FormatMarkdown(table, first_row);
    EXPECT_TRUE(markdown.starts_with("| Name | Type | Threads |"));
    EXPECT_NE(markdown.find("| --- |"), std::string::npos);
    EXPECT_NE(markdown.find("| BM_HealthyBaseline/1024 |"), std::string::npos);

    const std::string csv = FormatCsv(table, first_row);
    EXPECT_TRUE(csv.starts_with("name,type,threads,iterations,real_time_ns,cpu_time_ns"));
    EXPECT_NE(csv.find("\nBM_HealthyBaseline/1024,iteration,1,"), std::string::npos);
}

TEST(RunTableTest, FiltersWithIncludeAndExcludeTerms)
{
    EXPECT_TRUE(MatchesTextFilter("BM_StdSort/64", ""));
    EXPECT_TRUE(MatchesTextFilter("BM_StdSort/64", "sort"));
    EXPECT_FALSE(MatchesTextFilter("BM_StdStableSort/64", "sort, -stable"));
    EXPECT_TRUE(MatchesTextFilter("BM_LinearSearch/64", "sort,search"));
    EXPECT_FALSE(MatchesTextFilter("BM_LinearSearch/64", "sort"));
    EXPECT_TRUE(MatchesTextFilter("BM_LinearSearch/64", "-sort"));
}
}
}
