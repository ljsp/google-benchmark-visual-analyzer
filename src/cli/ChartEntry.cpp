#include "cli/ChartEntry.hpp"

#include "core/NameParser.hpp"
#include "core/Paths.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <format>

namespace gbva::cli
{
namespace
{
constexpr int smallest_image_side = 16;
constexpr int largest_image_side = 16384;
constexpr double largest_pixel_scale = 8.0;

template<class Value>
Expected<Value, std::string> ParseChoice(const std::optional<std::string>& text, Value default_value,
                                         std::optional<Value> (*parse)(std::string_view), std::string_view option_name)
{
    if (!text)
        return default_value;
    const std::optional<Value> value = parse(*text);
    if (!value)
        return Unexpected(std::format("invalid {} \"{}\"", option_name, *text));
    return *value;
}

template<class Value>
std::optional<Value> Pick(const std::optional<Value>& preferred, const std::optional<Value>& fallback)
{
    return preferred ? preferred : fallback;
}

std::filesystem::path Resolve(const std::filesystem::path& base_directory, const std::string& path_text)
{
    const std::filesystem::path path = PathFromUtf8(path_text);
    return (path.is_absolute() ? path : base_directory / path).lexically_normal();
}

std::string LowercaseExtension(const std::filesystem::path& path)
{
    std::string extension = PathToUtf8(path.extension());
    std::ranges::transform(extension, extension.begin(), [](char character)
                           { return static_cast<char>(std::tolower(static_cast<unsigned char>(character))); });
    return extension;
}

Expected<Query, std::string> MakeQuery(const ChartEntry& entry, chart::ChartKind kind)
{
    Query query;
    query.name_filter = entry.filter.value_or("");
    const std::string default_metric = kind == chart::ChartKind::Counter ? "bytes_per_second" : "cpu_time";
    query.metric = ParseMetric(entry.metric.value_or(default_metric));
    const auto aggregate_choice =
        ParseChoice(entry.aggregate, AggregateChoice::Mean, ParseAggregateChoice, "aggregate");
    if (!aggregate_choice)
        return Unexpected(aggregate_choice.error());
    query.aggregate_choice = *aggregate_choice;
    query.hidden_families = {entry.hidden_families.begin(), entry.hidden_families.end()};
    return query;
}

template<class Value>
Expected<void, std::string> AssignChoice(const std::optional<std::string>& text, Value& target,
                                         std::optional<Value> (*parse)(std::string_view), std::string_view option_name)
{
    const Expected<Value, std::string> value = ParseChoice(text, target, parse, option_name);
    if (!value)
        return Unexpected(value.error());
    target = *value;
    return {};
}

Expected<void, std::string> ApplyAxisOptions(const ChartEntry& entry, chart::ChartOptions& options)
{
    const std::array<Expected<void, std::string>, 6> results = {
        AssignChoice(entry.group_by, options.bar_grouping, chart::ParseBarGrouping, "groupBy"),
        AssignChoice(entry.x_scale, options.x_scale, chart::ParseAxisScale, "xScale"),
        AssignChoice(entry.y_scale, options.y_scale, chart::ParseAxisScale, "yScale"),
        AssignChoice(entry.legend, options.legend_position, chart::ParseLegendPosition, "legend"),
        AssignChoice(entry.style, options.counter_style, chart::ParseCounterStyle, "style"),
        AssignChoice(entry.order, options.benchmark_order, chart::ParseBenchmarkOrder, "order")};
    for (const Expected<void, std::string>& result : results)
    {
        if (!result)
            return result;
    }
    if (entry.x_argument.value_or(0) < 0)
        return Unexpected(std::string("xArg must not be negative"));
    options.argument_index = static_cast<std::size_t>(entry.x_argument.value_or(0));
    return {};
}

void ApplyTextOptions(const ChartEntry& entry, chart::ChartOptions& options)
{
    options.horizontal_bars = entry.horizontal.value_or(false);
    options.show_big_o = entry.big_o.value_or(true);
    options.show_error_bars = entry.error_bars.value_or(true);
    options.show_value_labels = entry.value_labels.value_or(false);
    options.noise_threshold_percent = entry.threshold.value_or(constants::noise_threshold_percent);
    options.custom_benchmark_order = entry.benchmark_order;
    options.title = entry.title.value_or("");
    options.subtitle = entry.subtitle.value_or("");
    options.x_axis_title = entry.x_title.value_or("");
    options.y_axis_title = entry.y_title.value_or("");
}

Expected<chart::ChartRequest, std::string> MakeChartRequest(const ChartEntry& entry)
{
    const auto kind = ParseChoice(entry.view, chart::ChartKind::Bar, chart::ParseChartKind, "view");
    if (!kind)
        return Unexpected(kind.error());
    chart::ChartRequest request;
    request.kind = *kind;
    auto query = MakeQuery(entry, *kind);
    if (!query)
        return Unexpected(query.error());
    request.query = std::move(*query);
    const auto applied = ApplyAxisOptions(entry, request.options);
    if (!applied)
        return Unexpected(applied.error());
    ApplyTextOptions(entry, request.options);
    // Benchmark names are long; a comparison reads best as horizontal bars unless asked otherwise.
    if (request.kind == chart::ChartKind::Compare && !entry.horizontal)
        request.options.horizontal_bars = true;
    return request;
}

Expected<chart::SvgOptions, std::string> MakeImageOptions(const ChartEntry& entry)
{
    chart::SvgOptions options;
    options.width = entry.width.value_or(constants::default_image_width);
    options.height = entry.height.value_or(constants::default_image_height);
    const auto is_valid_side = [](double side) { return side >= smallest_image_side && side <= largest_image_side; };
    if (!is_valid_side(options.width) || !is_valid_side(options.height))
    {
        return Unexpected(
            std::format("size must be between {} and {} pixels", smallest_image_side, largest_image_side));
    }
    const auto theme = ParseChoice(entry.theme, chart::ThemeKind::Auto, chart::ParseThemeKind, "theme");
    const auto text_mode = ParseChoice(entry.text_as, chart::TextMode::Text, chart::ParseTextMode, "textAs");
    if (!theme)
        return Unexpected(theme.error());
    if (!text_mode)
        return Unexpected(text_mode.error());
    const std::string background = entry.background.value_or("transparent");
    if (background != "transparent" && background != "opaque")
        return Unexpected(std::format("invalid background \"{}\": use transparent or opaque", background));
    options.theme = *theme;
    options.text_mode = *text_mode;
    options.transparent_background = background == "transparent";
    options.includes_tooltips = entry.tooltips.value_or(false);
    return options;
}

Expected<void, std::string> CheckInputCount(const RenderJob& job)
{
    const std::size_t expected_count = job.request.kind == chart::ChartKind::Compare ? 2 : 1;
    if (job.inputs.size() != expected_count)
    {
        return Unexpected(std::format("the {} view needs {} input file{}", chart::ChartKindKey(job.request.kind),
                                      expected_count, expected_count == 1 ? "" : "s"));
    }
    return {};
}
}

ChartEntry MergeEntries(const ChartEntry& defaults, const ChartEntry& entry)
{
    ChartEntry merged = entry;
    merged.inputs = entry.inputs.empty() ? defaults.inputs : entry.inputs;
    merged.hidden_families = entry.hidden_families.empty() ? defaults.hidden_families : entry.hidden_families;
    merged.benchmark_order = entry.benchmark_order.empty() ? defaults.benchmark_order : entry.benchmark_order;
    for (std::optional<std::string> ChartEntry::* field :
         {&ChartEntry::view, &ChartEntry::filter, &ChartEntry::metric, &ChartEntry::aggregate, &ChartEntry::group_by,
          &ChartEntry::x_scale, &ChartEntry::y_scale, &ChartEntry::legend, &ChartEntry::style, &ChartEntry::order,
          &ChartEntry::title, &ChartEntry::subtitle, &ChartEntry::x_title, &ChartEntry::y_title, &ChartEntry::theme,
          &ChartEntry::background, &ChartEntry::text_as, &ChartEntry::out})
    {
        merged.*field = Pick(entry.*field, defaults.*field);
    }
    for (std::optional<int> ChartEntry::* field : {&ChartEntry::x_argument, &ChartEntry::width, &ChartEntry::height})
    {
        merged.*field = Pick(entry.*field, defaults.*field);
    }
    for (std::optional<bool> ChartEntry::* field :
         {&ChartEntry::horizontal, &ChartEntry::big_o, &ChartEntry::error_bars, &ChartEntry::value_labels,
          &ChartEntry::tooltips})
    {
        merged.*field = Pick(entry.*field, defaults.*field);
    }
    merged.threshold = Pick(entry.threshold, defaults.threshold);
    merged.scale = Pick(entry.scale, defaults.scale);
    return merged;
}

Expected<RenderJob, std::string> MakeRenderJob(const ChartEntry& entry, const std::filesystem::path& base_directory)
{
    if (entry.inputs.empty())
        return Unexpected(std::string("no input file"));
    if (!entry.out)
        return Unexpected(std::string("no output file (out)"));

    RenderJob job;
    for (const std::string& input : entry.inputs)
    {
        job.inputs.push_back(Resolve(base_directory, input));
    }
    job.output_path = Resolve(base_directory, *entry.out);
    const std::string extension = LowercaseExtension(job.output_path);
    if (extension != ".svg" && extension != ".png")
        return Unexpected(std::format("unsupported output \"{}\": use .svg or .png", *entry.out));

    auto request = MakeChartRequest(entry);
    if (!request)
        return Unexpected(request.error());
    job.request = std::move(*request);
    auto image_options = MakeImageOptions(entry);
    if (!image_options)
        return Unexpected(image_options.error());
    job.image_options = *image_options;
    job.pixel_scale = entry.scale.value_or(1.0);
    if (job.pixel_scale <= 0.0 || job.pixel_scale > largest_pixel_scale)
        return Unexpected(std::format("scale must be above 0 and at most {}", largest_pixel_scale));
    const auto input_count = CheckInputCount(job);
    if (!input_count)
        return Unexpected(input_count.error());
    return job;
}

Expected<std::pair<int, int>, std::string> ParseImageSize(std::string_view size_text)
{
    const std::size_t separator = size_text.find('x');
    const std::optional<double> width = ParseNumber(size_text.substr(0, separator));
    const std::optional<double> height =
        separator == std::string_view::npos ? std::nullopt : ParseNumber(size_text.substr(separator + 1));
    if (!width || !height)
        return Unexpected(std::format("invalid size \"{}\": use WIDTHxHEIGHT, e.g. 800x450", size_text));
    return std::pair{static_cast<int>(*width), static_cast<int>(*height)};
}
}
