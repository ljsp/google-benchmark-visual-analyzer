#include "app/Panels.hpp"

#include <imgui_stdlib.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace gbva::app
{
namespace
{
template<class Value, std::size_t ChoiceCount>
using Choices = std::array<std::pair<const char*, Value>, ChoiceCount>;

constexpr Choices<AggregateChoice, 3> aggregate_choices = {{{"Mean", AggregateChoice::Mean},
                                                            {"Median", AggregateChoice::Median},
                                                            {"Every repetition", AggregateChoice::Repetitions}}};
constexpr Choices<chart::BarGrouping, 3> bar_grouping_choices = {{{"Family", chart::BarGrouping::Family},
                                                                  {"Argument", chart::BarGrouping::Argument},
                                                                  {"Each run", chart::BarGrouping::None}}};
constexpr Choices<chart::AxisScale, 3> axis_scale_choices = {
    {{"Linear", chart::AxisScale::Linear}, {"Log 2", chart::AxisScale::Log2}, {"Log 10", chart::AxisScale::Log10}}};
constexpr Choices<chart::LegendPosition, 4> legend_choices = {{{"Top right", chart::LegendPosition::TopRight},
                                                               {"Right", chart::LegendPosition::Right},
                                                               {"Bottom", chart::LegendPosition::Bottom},
                                                               {"Hidden", chart::LegendPosition::None}}};
constexpr Choices<chart::CounterStyle, 2> counter_style_choices = {
    {{"Lines", chart::CounterStyle::Lines}, {"Bars", chart::CounterStyle::Bars}}};
constexpr Choices<chart::ThemeKind, 4> theme_choices = {{{"Auto (follows the page)", chart::ThemeKind::Auto},
                                                         {"Publication", chart::ThemeKind::Publication},
                                                         {"Light", chart::ThemeKind::Light},
                                                         {"Dark", chart::ThemeKind::Dark}}};
constexpr Choices<chart::TextMode, 2> text_mode_choices = {
    {{"Text elements", chart::TextMode::Text}, {"Glyph outlines", chart::TextMode::Paths}}};
constexpr int smallest_image_side = 100;
constexpr int largest_image_side = 8000;
constexpr double smallest_pixel_scale = 0.5;
constexpr double largest_pixel_scale = 4.0;
constexpr double threshold_fast_step = 5.0;
constexpr Choices<chart::BenchmarkOrder, 4> benchmark_order_choices = {
    {{"File order", chart::BenchmarkOrder::File},
     {"Name", chart::BenchmarkOrder::Name},
     {"Value, ascending", chart::BenchmarkOrder::ValueAscending},
     {"Value, descending", chart::BenchmarkOrder::ValueDescending}}};
constexpr std::size_t visible_benchmark_rows = 8;

template<class Value, std::size_t ChoiceCount>
void DrawChoiceCombo(const char* label, Value& value, const Choices<Value, ChoiceCount>& choices)
{
    const auto current_choice = std::ranges::find(choices, value, &std::pair<const char*, Value>::second);
    const char* preview = current_choice == choices.end() ? "" : current_choice->first;
    if (!ImGui::BeginCombo(label, preview))
        return;
    for (const auto& [choice_name, choice] : choices)
    {
        if (ImGui::Selectable(choice_name, choice == value))
            value = choice;
    }
    ImGui::EndCombo();
}

std::vector<Metric> ListAvailableMetrics(const BenchmarkFile& file)
{
    std::vector<Metric> metrics = {ParseMetric("cpu_time"), ParseMetric("real_time")};
    if (std::ranges::any_of(file.runs, [](const BenchmarkRun& run) { return run.bytes_per_second.has_value(); }))
        metrics.push_back(ParseMetric("bytes_per_second"));
    if (std::ranges::any_of(file.runs, [](const BenchmarkRun& run) { return run.items_per_second.has_value(); }))
        metrics.push_back(ParseMetric("items_per_second"));
    for (const std::string& counter_name : ListCounterNames(file))
    {
        metrics.push_back({MetricKind::Counter, counter_name});
    }
    return metrics;
}

void DrawMetricCombo(const BenchmarkFile& file, Metric& metric)
{
    if (!ImGui::BeginCombo("Metric", DescribeMetric(metric).c_str()))
        return;
    for (const Metric& available_metric : ListAvailableMetrics(file))
    {
        const bool is_selected = MetricKey(available_metric) == MetricKey(metric);
        if (ImGui::Selectable(DescribeMetric(available_metric).c_str(), is_selected))
            metric = available_metric;
    }
    ImGui::EndCombo();
}

void DrawFamilyChecklist(const BenchmarkFile& file, Query& query)
{
    if (!ImGui::CollapsingHeader("Families", ImGuiTreeNodeFlags_DefaultOpen))
        return;
    const std::vector<std::string> families = ListFamilies(file);
    if (ImGui::SmallButton("All"))
        query.hidden_families.clear();
    ImGui::SameLine();
    if (ImGui::SmallButton("None"))
        query.hidden_families = {families.begin(), families.end()};
    for (const std::string& family : families)
    {
        bool is_shown = !query.hidden_families.contains(family);
        if (!ImGui::Checkbox(family.c_str(), &is_shown))
            continue;
        if (is_shown)
        {
            query.hidden_families.erase(family);
        }
        else
        {
            query.hidden_families.insert(family);
        }
    }
}

std::string DescribeArgumentChoice(const BenchmarkFile& file, std::size_t argument_index)
{
    for (const BenchmarkRun& run : file.runs)
    {
        if (argument_index < run.arguments.size() && !run.arguments[argument_index].name.empty())
            return std::format("Argument {} ({})", argument_index, run.arguments[argument_index].name);
    }
    return std::format("Argument {}", argument_index);
}

void DrawArgumentCombo(const char* label, const BenchmarkFile& file, std::size_t& argument_index)
{
    if (!ImGui::BeginCombo(label, DescribeArgumentChoice(file, argument_index).c_str()))
        return;
    const std::size_t argument_count = std::max<std::size_t>(CountArguments(file), 1);
    for (std::size_t i = 0; i < argument_count; ++i)
    {
        if (ImGui::Selectable(DescribeArgumentChoice(file, i).c_str(), i == argument_index))
            argument_index = i;
    }
    ImGui::EndCombo();
}

void DrawQuerySection(const BenchmarkFile& file, Query& query)
{
    ImGui::InputTextWithHint("Filter", "regular expression, e.g. ^BM_Sort", &query.name_filter);
    DrawMetricCombo(file, query.metric);
    DrawChoiceCombo("Repetitions", query.aggregate_choice, aggregate_choices);
    DrawFamilyChecklist(file, query);
}

void DrawCompareOptions(chart::ChartOptions& options)
{
    ImGui::InputDouble("Noise threshold (%)", &options.noise_threshold_percent, 1.0, threshold_fast_step, "%.1f");
    options.noise_threshold_percent = std::max(options.noise_threshold_percent, 0.0);
    ImGui::Checkbox("Horizontal bars", &options.horizontal_bars);
    ImGui::Checkbox("Value labels", &options.show_value_labels);
    DrawChoiceCombo("Legend", options.legend_position, legend_choices);
    ImGui::TextDisabled("Mark the baseline (B) and contender (C) in the Files panel.");
}

bool UsesBars(const chart::ChartRequest& request)
{
    return request.kind == chart::ChartKind::Bar ||
           (request.kind == chart::ChartKind::Counter && request.options.counter_style == chart::CounterStyle::Bars);
}

struct BenchmarkMove
{
    std::size_t from_index = 0;
    std::size_t to_index = 0;
};

// While a benchmark is dragged above or below its row, it moves one row a frame towards the pointer, until it is
// under the pointer again. Comparing positions rather than the drag distance keeps it from running away when the
// list itself moves.
std::optional<BenchmarkMove> FindDraggedBenchmarkMove(std::size_t benchmark_index, std::size_t benchmark_count)
{
    if (!ImGui::IsItemActive())
        return std::nullopt;
    const float pointer_y = ImGui::GetIO().MousePos.y;
    if (pointer_y < ImGui::GetItemRectMin().y && benchmark_index > 0)
        return BenchmarkMove{benchmark_index, benchmark_index - 1};
    if (pointer_y > ImGui::GetItemRectMax().y && benchmark_index + 1 < benchmark_count)
        return BenchmarkMove{benchmark_index, benchmark_index + 1};
    return std::nullopt;
}

// The benchmarks in the order the chart draws them. Dragging one writes the whole list as the custom order.
void DrawBenchmarkOrderList(const chart::ChartSpec& displayed_spec, chart::ChartOptions& options)
{
    std::vector<std::string> benchmarks = chart::ListBarBenchmarks(displayed_spec, options.bar_grouping);
    const auto row_count = static_cast<float>(std::min(benchmarks.size(), visible_benchmark_rows));
    const float list_height =
        ImGui::GetTextLineHeightWithSpacing() * row_count + ImGui::GetStyle().FramePadding.y * 2.0F;
    // A width of minus the smallest float makes Dear ImGui fill the panel's width.
    const float full_width = -std::numeric_limits<float>::min();
    if (!ImGui::BeginListBox("##benchmark_order", ImVec2(full_width, list_height)))
        return;
    std::optional<BenchmarkMove> move;
    for (std::size_t i = 0; i < benchmarks.size(); ++i)
    {
        // The name is the item's identifier, so the drag follows the benchmark when it moves.
        ImGui::Selectable(benchmarks[i].c_str());
        if (!move)
            move = FindDraggedBenchmarkMove(i, benchmarks.size());
    }
    ImGui::EndListBox();
    ImGui::SetItemTooltip("Drag a benchmark to move it");
    // Moved after the list is drawn, so that no benchmark appears twice in one frame.
    if (!move)
        return;
    std::swap(benchmarks[move->from_index], benchmarks[move->to_index]);
    options.custom_benchmark_order = std::move(benchmarks);
}

void DrawBenchmarkOrder(const std::optional<chart::ChartSpec>& displayed_spec, chart::ChartOptions& options)
{
    const chart::BenchmarkOrder previous_order = options.benchmark_order;
    DrawChoiceCombo("Order", options.benchmark_order, benchmark_order_choices);
    // A custom order holds every benchmark that was dragged: clearing it lets the new sort show at once.
    if (options.benchmark_order != previous_order)
        options.custom_benchmark_order.clear();
    if (displayed_spec)
        DrawBenchmarkOrderList(*displayed_spec, options);
    // Below the list, so that the list does not move under the pointer when the first drag makes this appear.
    if (!options.custom_benchmark_order.empty())
    {
        ImGui::TextDisabled("Custom order");
        ImGui::SameLine();
        if (ImGui::SmallButton("Reset"))
            options.custom_benchmark_order.clear();
    }
}

void DrawBarOptions(const BenchmarkFile& file, const std::optional<chart::ChartSpec>& displayed_spec,
                    chart::ChartOptions& options)
{
    const chart::BarGrouping previous_grouping = options.bar_grouping;
    const std::size_t previous_argument_index = options.argument_index;
    DrawChoiceCombo("Group by", options.bar_grouping, bar_grouping_choices);
    if (options.bar_grouping == chart::BarGrouping::Argument)
        DrawArgumentCombo("Grouping argument", file, options.argument_index);
    // Another grouping charts other benchmarks: names dragged into order for this one no longer apply.
    if (options.bar_grouping != previous_grouping || options.argument_index != previous_argument_index)
        options.custom_benchmark_order.clear();
    ImGui::Checkbox("Horizontal bars", &options.horizontal_bars);
    ImGui::Checkbox("Value labels", &options.show_value_labels);
    DrawBenchmarkOrder(displayed_spec, options);
}

void DrawChartOptions(const BenchmarkFile& file, ChartViewState& chart_view)
{
    chart::ChartRequest& request = chart_view.request;
    chart::ChartOptions& options = request.options;
    ImGui::SeparatorText("Chart");
    if (request.kind == chart::ChartKind::Compare)
    {
        DrawCompareOptions(options);
        return;
    }
    if (request.kind == chart::ChartKind::Counter)
        DrawChoiceCombo("Style", options.counter_style, counter_style_choices);
    if (UsesBars(request))
    {
        DrawBarOptions(file, chart_view.displayed_spec, options);
    }
    else
    {
        DrawArgumentCombo("X axis", file, options.argument_index);
        DrawChoiceCombo("X scale", options.x_scale, axis_scale_choices);
        if (request.kind == chart::ChartKind::Scaling)
            ImGui::Checkbox("Complexity fit (BigO)", &options.show_big_o);
    }
    DrawChoiceCombo("Y scale", options.y_scale, axis_scale_choices);
    ImGui::Checkbox("Error bars (stddev)", &options.show_error_bars);
    DrawChoiceCombo("Legend", options.legend_position, legend_choices);
}

void DrawTitleOptions(chart::ChartOptions& options)
{
    ImGui::SeparatorText("Titles (empty: automatic)");
    ImGui::InputText("Title", &options.title);
    ImGui::InputText("Subtitle", &options.subtitle);
    ImGui::InputText("X axis", &options.x_axis_title);
    ImGui::InputText("Y axis", &options.y_axis_title);
}

void DrawExportOptions(ExportSettings& settings)
{
    ImGui::SeparatorText("Export (File > Export view)");
    ImGui::InputInt("Width", &settings.width);
    ImGui::InputInt("Height", &settings.height);
    settings.width = std::clamp(settings.width, smallest_image_side, largest_image_side);
    settings.height = std::clamp(settings.height, smallest_image_side, largest_image_side);
    DrawChoiceCombo("Theme", settings.theme, theme_choices);
    ImGui::Checkbox("Transparent background", &settings.is_transparent);
    DrawChoiceCombo("Text", settings.text_mode, text_mode_choices);
    ImGui::Checkbox("Tooltips (SVG)", &settings.includes_tooltips);
    ImGui::SetItemTooltip("Each bar and marker shows its benchmark when pointed at, where the page inlines the SVG or "
                          "opens it directly (not in an <img>)");
    ImGui::InputDouble("PNG scale", &settings.pixel_scale, 0.5, 1.0, "%.1f");
    settings.pixel_scale = std::clamp(settings.pixel_scale, smallest_pixel_scale, largest_pixel_scale);
}
}

void DrawQueryPanel(AppState& state)
{
    if (ImGui::Begin(window_names::query))
    {
        const LoadedFile* file = SelectedFile(state);
        ChartViewState* chart_view = ChartViewFor(state, state.active_view);
        if (file == nullptr || chart_view == nullptr)
        {
            ImGui::TextDisabled("Open a file and select a chart tab to edit its query.");
        }
        else
        {
            DrawQuerySection(file->data, chart_view->request.query);
            DrawChartOptions(file->data, *chart_view);
            DrawTitleOptions(chart_view->request.options);
            DrawExportOptions(state.export_settings);
        }
    }
    ImGui::End();
}
}
