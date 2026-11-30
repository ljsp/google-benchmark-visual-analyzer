#include "app/Export.hpp"

#include "cli/BatchConfig.hpp"
#include "cli/PngRenderer.hpp"
#include "core/Paths.hpp"
#include "platform/FileDialog.hpp"
#include "platform/Shell.hpp"

#include <format>
#include <system_error>

namespace gbva::app
{
namespace
{
std::string RelativePathText(const std::filesystem::path& path, const std::filesystem::path& base_directory)
{
    std::error_code error_code;
    const std::filesystem::path relative_path = std::filesystem::relative(path, base_directory, error_code);
    return PathToGenericUtf8(error_code || relative_path.empty() ? path : relative_path);
}

void DescribeChartOptions(const chart::ChartRequest& request, cli::ChartEntry& entry)
{
    const chart::ChartOptions& options = request.options;
    entry.x_argument = static_cast<int>(options.argument_index);
    entry.group_by = chart::BarGroupingKey(options.bar_grouping);
    entry.x_scale = chart::AxisScaleKey(options.x_scale);
    entry.y_scale = chart::AxisScaleKey(options.y_scale);
    entry.legend = chart::LegendPositionKey(options.legend_position);
    if (request.kind == chart::ChartKind::Counter)
        entry.style = chart::CounterStyleKey(options.counter_style);
    if (options.benchmark_order != chart::BenchmarkOrder::File)
        entry.order = chart::BenchmarkOrderKey(options.benchmark_order);
    entry.benchmark_order = options.custom_benchmark_order;
    if (options.horizontal_bars)
        entry.horizontal = true;
    if (!options.show_big_o)
        entry.big_o = false;
    if (!options.show_error_bars)
        entry.error_bars = false;
    if (options.show_value_labels)
        entry.value_labels = true;
    for (auto [text, field] :
         {std::pair{&options.title, &cli::ChartEntry::title}, std::pair{&options.subtitle, &cli::ChartEntry::subtitle},
          std::pair{&options.x_axis_title, &cli::ChartEntry::x_title},
          std::pair{&options.y_axis_title, &cli::ChartEntry::y_title}})
    {
        if (!text->empty())
            entry.*field = *text;
    }
}

const ChartViewState* ActiveChartView(AppState& state)
{
    return SelectedFile(state) == nullptr ? nullptr : ChartViewFor(state, state.active_view);
}

Expected<void, std::string> WriteImage(const chart::ChartSpec& spec, const ExportSettings& settings,
                                       const std::filesystem::path& export_path)
{
    if (export_path.extension() == ".png")
    {
        const cli::PngOptions png_options{settings.width, settings.height, settings.pixel_scale, settings.theme,
                                          settings.is_transparent};
        return cli::RenderPng(spec, png_options, export_path);
    }
    return chart::SaveSvg(spec, MakeSvgOptions(settings), export_path);
}
}

chart::SvgOptions MakeSvgOptions(const ExportSettings& settings)
{
    chart::SvgOptions options;
    options.width = settings.width;
    options.height = settings.height;
    options.theme = settings.theme;
    options.transparent_background = settings.is_transparent;
    options.text_mode = settings.text_mode;
    options.includes_tooltips = settings.includes_tooltips;
    return options;
}

cli::ChartEntry DescribeView(const std::vector<std::filesystem::path>& inputs, const chart::ChartRequest& request,
                             const std::filesystem::path& config_directory)
{
    cli::ChartEntry entry;
    for (const std::filesystem::path& input : inputs)
    {
        entry.inputs.push_back(RelativePathText(input, config_directory));
    }
    entry.view = chart::ChartKindKey(request.kind);
    if (!request.query.name_filter.empty())
        entry.filter = request.query.name_filter;
    entry.metric = MetricKey(request.query.metric);
    entry.aggregate = AggregateChoiceKey(request.query.aggregate_choice);
    entry.hidden_families = {request.query.hidden_families.begin(), request.query.hidden_families.end()};
    DescribeChartOptions(request, entry);
    const std::string input_stem = inputs.empty() ? std::string("chart") : PathToUtf8(inputs.back().stem());
    entry.out = std::format("images/{}-{}.svg", input_stem, *entry.view);
    return entry;
}

cli::ChartEntry DescribeExportSettings(const ExportSettings& settings)
{
    cli::ChartEntry defaults;
    defaults.width = settings.width;
    defaults.height = settings.height;
    defaults.theme = chart::ThemeKindKey(settings.theme);
    defaults.background = settings.is_transparent ? "transparent" : "opaque";
    defaults.text_as = chart::TextModeKey(settings.text_mode);
    if (settings.includes_tooltips)
        defaults.tooltips = true;
    return defaults;
}

void ExportActiveChart(AppState& state)
{
    state.is_export_requested = false;
    const ChartViewState* chart_view = ActiveChartView(state);
    if (chart_view == nullptr)
    {
        Log(state, LogLevel::Warning, "Select a chart tab to export it.");
        return;
    }
    const auto spec = BuildViewChart(state, state.active_view);
    if (!spec)
    {
        Log(state, LogLevel::Error, spec.error());
        return;
    }
    const std::vector<platform::FileFilter> filters = {{"SVG image", "svg"}, {"PNG image", "png"}};
    const auto selected_path = platform::ShowSaveDialog(filters, "chart.svg");
    if (!selected_path || !*selected_path)
    {
        if (!selected_path)
            Log(state, LogLevel::Error, selected_path.error());
        return;
    }
    const std::filesystem::path& export_path = **selected_path;
    const auto written = WriteImage(*spec, state.export_settings, export_path);
    if (!written)
    {
        Log(state, LogLevel::Error, written.error());
        return;
    }
    state.export_settings.last_export_path = export_path;
    Log(state, LogLevel::Info, std::format("Exported {}", PathToUtf8(export_path)));
}

void SaveViewToConfig(AppState& state)
{
    state.is_save_to_config_requested = false;
    const ChartViewState* chart_view = ActiveChartView(state);
    if (chart_view == nullptr)
    {
        Log(state, LogLevel::Warning, "Select a chart tab to save it to a batch config.");
        return;
    }
    const std::vector<platform::FileFilter> filters = {{"gbva batch config", "json"}};
    const auto selected_path = platform::ShowSaveDialog(filters, "site-charts.json");
    if (!selected_path || !*selected_path)
    {
        if (!selected_path)
            Log(state, LogLevel::Error, selected_path.error());
        return;
    }
    const std::filesystem::path& config_path = **selected_path;
    const cli::ChartEntry entry =
        DescribeView(ViewInputs(state, state.active_view), chart_view->request, config_path.parent_path());
    const auto saved = cli::AppendChartToConfig(config_path, entry, DescribeExportSettings(state.export_settings));
    if (!saved)
    {
        Log(state, LogLevel::Error, saved.error());
        return;
    }
    Log(state, LogLevel::Info, std::format("Added the view to {} (out: {})", PathToUtf8(config_path), *entry.out));
}

void OpenLastExport(AppState& state)
{
    if (!state.export_settings.last_export_path)
        return;
    const auto opened = platform::OpenWithDefaultApplication(*state.export_settings.last_export_path);
    if (!opened)
        Log(state, LogLevel::Error, opened.error());
}
}
