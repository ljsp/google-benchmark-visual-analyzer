#include "CommandLine.hpp"

#include "app/Application.hpp"
#include "cli/BatchConfig.hpp"
#include "cli/RenderJob.hpp"
#include "core/Paths.hpp"
#include "platform/Shell.hpp"

#include <CLI/CLI.hpp>

#include <cstdlib>
#include <filesystem>
#include <format>
#include <iostream>
#include <system_error>

namespace gbva
{
namespace
{
struct RenderArguments
{
    cli::ChartEntry entry;
    std::string size_text;
    bool is_horizontal = false;
    bool hides_big_o = false;
    bool hides_error_bars = false;
    bool shows_value_labels = false;
    bool includes_tooltips = false;
};

void AddQueryOptions(CLI::App& render_command, cli::ChartEntry& entry)
{
    render_command.add_option("inputs", entry.inputs, "JSON file; baseline and contender files for --view compare")
        ->required();
    render_command.add_option("--view", entry.view, "bar, scaling, counter or compare (default: bar)");
    render_command.add_option("--filter", entry.filter, "regular expression searched in run names");
    render_command.add_option("--metric", entry.metric,
                              "cpu_time, real_time, bytes_per_second, items_per_second or a counter name");
    render_command.add_option("--aggregate", entry.aggregate, "mean, median or repetitions (default: mean)");
    render_command.add_option("--x-arg", entry.x_argument, "argument on the x axis, or grouping the bars");
    render_command.add_option("--group-by", entry.group_by, "bars: family, argument or none (default: family)");
    render_command.add_option("--hide-family", entry.hidden_families, "family to leave out; repeat for several");
}

void AddChartOptions(CLI::App& render_command, RenderArguments& arguments)
{
    cli::ChartEntry& entry = arguments.entry;
    render_command.add_option("--x-scale", entry.x_scale, "linear, log2 or log10");
    render_command.add_option("--y-scale", entry.y_scale, "linear, log2 or log10");
    render_command.add_option("--legend", entry.legend, "top-right, right, bottom or none");
    render_command.add_option("--style", entry.style, "counter view: lines or bars");
    render_command.add_option("--order", entry.order,
                              "bars: file, name, value-ascending or value-descending (default: file)");
    render_command.add_option("--benchmark-order", entry.benchmark_order,
                              "bars: benchmark to put first; repeat for several, in order");
    render_command.add_option("--threshold", entry.threshold, "compare view: noise threshold in percent");
    render_command.add_option("--title", entry.title, "chart title (default: generated)");
    render_command.add_option("--subtitle", entry.subtitle, "subtitle (default: from the context)");
    render_command.add_option("--x-title", entry.x_title, "x axis title");
    render_command.add_option("--y-title", entry.y_title, "y axis title");
    render_command.add_flag("--horizontal", arguments.is_horizontal, "horizontal bars");
    render_command.add_flag("--no-big-o", arguments.hides_big_o, "scaling view: no complexity fit");
    render_command.add_flag("--no-error-bars", arguments.hides_error_bars, "no stddev error bars");
    render_command.add_flag("--value-labels", arguments.shows_value_labels, "bars: write each value past its bar");
}

void AddImageOptions(CLI::App& render_command, RenderArguments& arguments)
{
    cli::ChartEntry& entry = arguments.entry;
    render_command.add_option("--size", arguments.size_text, "WIDTHxHEIGHT in pixels (default: 800x450)");
    render_command.add_option("--theme", entry.theme, "auto, publication, light or dark (default: auto)");
    render_command.add_option("--background", entry.background, "transparent or opaque (default: transparent)");
    render_command.add_option("--text-as", entry.text_as, "SVG text: text or paths (default: text)");
    render_command.add_flag("--tooltips", arguments.includes_tooltips,
                            "SVG: show the details of each bar and marker when pointed at");
    render_command.add_option("--scale", entry.scale, "PNG pixels per SVG pixel (default: 1)");
    render_command.add_option("--out,-o", entry.out, "output file, .svg or .png")->required();
}

Expected<cli::ChartEntry, std::string> CompleteEntry(const RenderArguments& arguments)
{
    cli::ChartEntry entry = arguments.entry;
    if (arguments.is_horizontal)
        entry.horizontal = true;
    if (arguments.hides_big_o)
        entry.big_o = false;
    if (arguments.hides_error_bars)
        entry.error_bars = false;
    if (arguments.shows_value_labels)
        entry.value_labels = true;
    if (arguments.includes_tooltips)
        entry.tooltips = true;
    if (!arguments.size_text.empty())
    {
        const auto size = cli::ParseImageSize(arguments.size_text);
        if (!size)
            return Unexpected(size.error());
        entry.width = size->first;
        entry.height = size->second;
    }
    return entry;
}

int ReportError(std::string_view message)
{
    std::cerr << std::format("gbva: {}\n", message);
    return EXIT_FAILURE;
}

int RunRender(const RenderArguments& arguments)
{
    const auto entry = CompleteEntry(arguments);
    if (!entry)
        return ReportError(entry.error());
    const auto job = cli::MakeRenderJob(*entry, std::filesystem::current_path());
    if (!job)
        return ReportError(job.error());
    const auto written = cli::RunRenderJob(*job);
    if (!written)
        return ReportError(written.error());
    std::cout << std::format("wrote {}\n", PathToUtf8(*written));
    return EXIT_SUCCESS;
}

Expected<std::filesystem::path, std::string> RunBatchChart(const cli::BatchConfig& config, std::size_t chart_index,
                                                           const std::filesystem::path& base_directory)
{
    const auto job = cli::MakeRenderJob(cli::MergeEntries(config.defaults, config.charts[chart_index]), base_directory);
    if (!job)
        return Unexpected(job.error());
    return cli::RunRenderJob(*job);
}

int RunBatch(const std::string& config_argument)
{
    std::error_code error_code;
    const std::filesystem::path config_path = std::filesystem::absolute(PathFromUtf8(config_argument), error_code);
    const auto config_text = ReadFileText(config_path);
    if (!config_text)
        return ReportError(config_text.error());
    const auto config = cli::ParseBatchConfig(*config_text);
    if (!config)
        return ReportError(std::format("{}: {}", PathToUtf8(config_path), config.error()));
    if (config->charts.empty())
        return ReportError(std::format("{}: no charts", PathToUtf8(config_path)));

    std::size_t written_count = 0;
    for (std::size_t i = 0; i < config->charts.size(); ++i)
    {
        const auto written = RunBatchChart(*config, i, config_path.parent_path());
        if (!written)
        {
            std::cerr << std::format("gbva: charts[{}]: {}\n", i, written.error());
            continue;
        }
        ++written_count;
        std::cout << std::format("wrote {}\n", PathToUtf8(*written));
    }
    std::cout << std::format("{} of {} charts written\n", written_count, config->charts.size());
    return written_count == config->charts.size() ? EXIT_SUCCESS : EXIT_FAILURE;
}

int RunGuiWithFiles(const std::vector<std::string>& file_arguments)
{
    std::vector<std::filesystem::path> file_paths;
    file_paths.reserve(file_arguments.size());
    for (const std::string& file_argument : file_arguments)
    {
        file_paths.push_back(PathFromUtf8(file_argument));
    }
    return app::RunGui(file_paths);
}
}

int RunCommandLine(int argc, char** argv)
{
    platform::UseUtf8ConsoleOutput();
    CLI::App command_line{"Google Benchmark Visual Analyzer: charts for Google Benchmark JSON output", "gbva"};
    argv = command_line.ensure_utf8(argv);

    std::vector<std::string> file_arguments;
    command_line.add_option("files", file_arguments, "JSON files to open in the GUI");
    CLI::App* render_command = command_line.add_subcommand("render", "Write one chart as SVG or PNG");
    RenderArguments render_arguments;
    AddQueryOptions(*render_command, render_arguments.entry);
    AddChartOptions(*render_command, render_arguments);
    AddImageOptions(*render_command, render_arguments);
    CLI::App* batch_command = command_line.add_subcommand("batch", "Write every chart listed in a JSON config");
    std::string config_argument;
    batch_command->add_option("config", config_argument, "batch config file, e.g. site-charts.json")->required();
    command_line.require_subcommand(0, 1);

    // CLI11 reports parse errors by throwing; this macro catches them and prints usage.
    CLI11_PARSE(command_line, argc, argv);
    if (render_command->parsed())
        return RunRender(render_arguments);
    if (batch_command->parsed())
        return RunBatch(config_argument);
    return RunGuiWithFiles(file_arguments);
}
}
