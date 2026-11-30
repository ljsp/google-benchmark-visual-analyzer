#include "chart/SvgWriter.hpp"

#include "chart/Layout.hpp"
#include "chart/TextMetrics.hpp"
#include "core/Paths.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <fstream>
#include <system_error>

namespace gbva::chart
{
namespace
{
using namespace layout_constants;

constexpr double rotated_label_degrees = -45.0;
constexpr double vertical_title_degrees = -90.0;
constexpr double error_whisker_half_width = 4.0;
constexpr double legend_swatch_height = 10.0;
constexpr double legend_box_corner_radius = 4.0;
constexpr std::size_t indent_width = 2;
constexpr std::uint32_t fnv_offset_basis = 2166136261U;
constexpr std::uint32_t fnv_prime = 16777619U;
constexpr std::string_view font_family = "Inter, 'Segoe UI', sans-serif";

enum class TextAnchor
{
    Start,
    Middle,
    End
};

struct TextStyle
{
    double font_size = 0.0;
    std::string_view css_classes; // size class and colour class
};

struct Rotation
{
    double degrees = 0.0;
    double center_x = 0.0;
    double center_y = 0.0;
};

std::string Fmt(double value)
{
    return FormatCoordinate(value);
}

double AnchorOffset(TextAnchor anchor, double text_width)
{
    switch (anchor)
    {
        case TextAnchor::Start:
            return 0.0;
        case TextAnchor::Middle:
            return -text_width / 2.0;
        case TextAnchor::End:
            return -text_width;
    }
    return 0.0;
}

std::string_view AnchorAttribute(TextAnchor anchor)
{
    switch (anchor)
    {
        case TextAnchor::Start:
            return "";
        case TextAnchor::Middle:
            return R"( text-anchor="middle")";
        case TextAnchor::End:
            return R"( text-anchor="end")";
    }
    return "";
}

class SvgDocument
{
public:
    SvgDocument(const FontMetrics& text_font, TextMode mode)
        : font(text_font)
        , text_mode(mode)
    {
    }

    void OpenElement(std::string_view tag_and_attributes)
    {
        AppendLine(std::format("<{}>", tag_and_attributes));
        ++depth;
    }

    void CloseElement(std::string_view tag)
    {
        --depth;
        AppendLine(std::format("</{}>", tag));
    }

    void EmptyElement(std::string_view tag_and_attributes)
    {
        AppendLine(std::format("<{}/>", tag_and_attributes));
    }

    void Indent()
    {
        ++depth;
    }

    void Outdent()
    {
        --depth;
    }

    void AppendLine(std::string_view line)
    {
        output.append(static_cast<std::size_t>(depth) * indent_width, ' ');
        output += line;
        output += '\n';
    }

    void Text(std::string_view text, double x, double baseline_y, TextAnchor anchor, const TextStyle& style,
              const std::optional<Rotation>& rotation = std::nullopt)
    {
        const std::string transform =
            rotation ? std::format(R"svg( transform="rotate({} {} {})")svg", Fmt(rotation->degrees),
                                   Fmt(rotation->center_x), Fmt(rotation->center_y))
                     : std::string();
        if (text_mode == TextMode::Text)
        {
            AppendLine(std::format(R"(<text x="{}" y="{}" class="{}"{}{}>{}</text>)", Fmt(x), Fmt(baseline_y),
                                   style.css_classes, AnchorAttribute(anchor), transform, EscapeXml(text)));
            return;
        }
        const double start_x = x + AnchorOffset(anchor, font.MeasureWidth(text, style.font_size));
        const std::string outline = font.OutlinePath(text, start_x, baseline_y, style.font_size);
        if (!outline.empty())
            EmptyElement(std::format(R"(path class="{}" d="{}"{})", style.css_classes, outline, transform));
    }

    std::string TakeOutput()
    {
        return std::move(output);
    }

private:
    const FontMetrics& font;
    TextMode text_mode;
    std::string output;
    int depth = 0;
};

double CenterOffset(const FontMetrics& font, double font_size)
{
    return (font.Ascent(font_size) - font.Descent(font_size)) / 2.0;
}

std::string ColorClass(std::string_view property, int color_index, ColorRole color_role, const Theme& theme)
{
    switch (color_role)
    {
        case ColorRole::Palette:
        {
            const auto palette_size = static_cast<int>(std::max<std::size_t>(theme.series_colors.size(), 1));
            return std::format("gbva-{}-{}", property, ((color_index % palette_size) + palette_size) % palette_size);
        }
        case ColorRole::Faster:
            return std::format("gbva-{}-faster", property);
        case ColorRole::Slower:
            return std::format("gbva-{}-slower", property);
        case ColorRole::Unchanged:
            return std::format("gbva-{}-unchanged", property);
    }
    return {};
}

std::string ColorRules(const Theme& theme)
{
    std::string rules = std::format(
        ".gbva-background{{fill:{}}}\n.gbva-text{{fill:{}}}\n.gbva-muted{{fill:{}}}\n.gbva-grid{{stroke:{}}}\n"
        ".gbva-axis{{stroke:{}}}\n.gbva-error{{stroke:{}}}\n.gbva-legend-box{{fill:{};stroke:{}}}\n",
        ToHex(theme.background), ToHex(theme.text), ToHex(theme.muted_text), ToHex(theme.grid), ToHex(theme.axis),
        ToHex(theme.text), ToHex(theme.background), ToHex(theme.grid));
    for (std::size_t i = 0; i < theme.series_colors.size(); ++i)
    {
        rules += std::format(".gbva-fill-{0}{{fill:{1}}}\n.gbva-stroke-{0}{{stroke:{1}}}\n", i,
                             ToHex(theme.series_colors[i]));
    }
    for (const auto& [role_name, color] : {std::pair{"faster", theme.faster}, std::pair{"slower", theme.slower},
                                           std::pair{"unchanged", theme.unchanged}})
    {
        rules += std::format(".gbva-fill-{0}{{fill:{1}}}\n.gbva-stroke-{0}{{stroke:{1}}}\n", role_name, ToHex(color));
    }
    return rules;
}

std::string StructureRules(const Theme& theme)
{
    return std::format(
        ".gbva-chart text{{font-family:{}}}\n.gbva-title{{font-size:{}px}}\n.gbva-subtitle{{font-size:{}px}}\n"
        ".gbva-label{{font-size:{}px}}\n.gbva-tick{{font-size:{}px}}\n.gbva-grid,.gbva-axis{{stroke-width:1;fill:none}}"
        "\n"
        ".gbva-line{{fill:none;stroke-width:{};stroke-linejoin:round;stroke-linecap:round}}\n"
        ".gbva-fit{{stroke-dasharray:6 4;opacity:0.85}}\n.gbva-error{{fill:none;stroke-width:1.25;opacity:0.75}}\n"
        ".gbva-legend-box{{fill-opacity:0.85;stroke-width:1}}\n",
        font_family, Fmt(theme.title_font_size), Fmt(theme.subtitle_font_size), Fmt(theme.label_font_size),
        Fmt(theme.tick_font_size), Fmt(theme.line_width));
}

void AppendLines(SvgDocument& document, std::string_view text)
{
    while (!text.empty())
    {
        const std::size_t line_end = text.find('\n');
        document.AppendLine(text.substr(0, line_end));
        text.remove_prefix(line_end == std::string_view::npos ? text.size() : line_end + 1);
    }
}

// The areas that carry tooltips are invisible until hovered, then shaded like the GUI's hovered slot.
std::string HoverRules()
{
    return std::format(".gbva-hit{{fill-opacity:0}}\n.gbva-hit:hover{{fill-opacity:{}}}\n", Fmt(hover_band_alpha));
}

std::string HoverColorRule(const Theme& theme)
{
    return std::format(".gbva-hit{{fill:{}}}\n", ToHex(theme.text));
}

void WriteStyle(SvgDocument& document, const Theme& theme, const SvgOptions& options)
{
    document.OpenElement("style");
    AppendLines(document, StructureRules(theme));
    if (options.includes_tooltips)
        AppendLines(document, HoverRules());
    AppendLines(document, ColorRules(theme));
    if (options.includes_tooltips)
        AppendLines(document, HoverColorRule(theme));
    if (options.theme == ThemeKind::Auto)
    {
        document.AppendLine("@media (prefers-color-scheme: dark) {");
        document.Indent();
        AppendLines(document, ColorRules(DarkVariant(theme)));
        if (options.includes_tooltips)
            AppendLines(document, HoverColorRule(DarkVariant(theme)));
        document.Outdent();
        document.AppendLine("}");
    }
    document.CloseElement("style");
}

// Unique per chart, so several charts inlined in one page keep separate ids.
std::string MakeIdPrefix(const ChartSpec& spec)
{
    std::uint32_t hash = fnv_offset_basis;
    const auto add_text = [&hash](std::string_view text)
    {
        for (const char character : text)
        {
            hash = (hash ^ static_cast<unsigned char>(character)) * fnv_prime;
        }
    };
    add_text(spec.title);
    add_text(spec.subtitle);
    for (const Series& series : spec.series)
    {
        add_text(series.name);
    }
    return std::format("gbva-{:08x}", hash);
}

void WriteHeader(SvgDocument& document, const ChartSpec& spec, const SvgOptions& options, std::string_view id)
{
    document.AppendLine(R"(<?xml version="1.0" encoding="UTF-8"?>)");
    document.OpenElement(std::format(R"(svg xmlns="http://www.w3.org/2000/svg" class="gbva-chart" )"
                                     R"(viewBox="0 0 {0} {1}" width="{0}" height="{1}" role="img" )"
                                     R"(aria-labelledby="{2}-title {2}-desc")",
                                     Fmt(options.width), Fmt(options.height), id));
    const std::string title = spec.title.empty() ? std::string("Benchmark chart") : spec.title;
    const std::string description =
        std::format("{} by {}. {}", AxisLabel(spec.y_axis), AxisLabel(spec.x_axis), spec.subtitle);
    document.AppendLine(std::format(R"(<title id="{}-title">{}</title>)", id, EscapeXml(title)));
    document.AppendLine(std::format(R"(<desc id="{}-desc">{}</desc>)", id, EscapeXml(description)));
}

void WriteClipPath(SvgDocument& document, const ChartLayout& layout, std::string_view id)
{
    const Rect& plot = layout.plot_area;
    document.OpenElement("defs");
    document.OpenElement(std::format(R"(clipPath id="{}-plot")", id));
    document.EmptyElement(std::format(R"(rect x="{}" y="{}" width="{}" height="{}")", Fmt(plot.left), Fmt(plot.top),
                                      Fmt(plot.width), Fmt(plot.height)));
    document.CloseElement("clipPath");
    document.CloseElement("defs");
}

void WriteGrid(SvgDocument& document, const ChartLayout& layout)
{
    const Rect& plot = layout.plot_area;
    std::string path;
    if (!layout.left_axis.is_categorical)
    {
        for (const Tick& tick : layout.left_axis.ticks)
        {
            path += std::format("M{} {}H{}", Fmt(plot.left), Fmt(layout.left_axis.map.ToPixel(tick.value)),
                                Fmt(plot.Right()));
        }
    }
    if (!layout.bottom_axis.is_categorical)
    {
        for (const Tick& tick : layout.bottom_axis.ticks)
        {
            path += std::format("M{} {}V{}", Fmt(layout.bottom_axis.map.ToPixel(tick.value)), Fmt(plot.top),
                                Fmt(plot.Bottom()));
        }
    }
    if (!path.empty())
        document.EmptyElement(std::format(R"(path class="gbva-grid" d="{}")", path));
}

std::string ErrorBarPath(const Point& point, double position, const AxisMap& value_map, bool is_horizontal)
{
    if (!point.error_low || !point.error_high)
        return {};
    const double low = value_map.ToPixel(point.y - *point.error_low);
    const double high = value_map.ToPixel(point.y + *point.error_high);
    const std::string whisker_start = Fmt(position - error_whisker_half_width);
    const std::string whisker_length = Fmt(2.0 * error_whisker_half_width);
    if (is_horizontal)
    {
        return std::format("M{0} {1}H{2}M{0} {3}v{4}M{2} {3}v{4}", Fmt(low), Fmt(position), Fmt(high), whisker_start,
                           whisker_length);
    }
    return std::format("M{0} {1}V{2}M{3} {1}h{4}M{3} {2}h{4}", Fmt(position), Fmt(low), Fmt(high), whisker_start,
                       whisker_length);
}

void WriteErrorBars(SvgDocument& document, const std::string& error_path)
{
    if (!error_path.empty())
        document.EmptyElement(std::format(R"(path class="gbva-error" d="{}")", error_path));
}

Rect BarRectangle(double band_start, double band_end, double base, double value, bool is_horizontal)
{
    const double band_low = std::min(band_start, band_end);
    const double band_size = std::abs(band_end - band_start);
    const double value_low = std::min(base, value);
    const double value_size = std::abs(value - base);
    return is_horizontal ? Rect{value_low, band_low, value_size, band_size}
                         : Rect{band_low, value_low, band_size, value_size};
}

void WriteBarSeries(SvgDocument& document, const Series& series, BarSlot slot, const ChartLayout& layout,
                    bool is_horizontal, const Theme& theme)
{
    const AxisMap& category_map = is_horizontal ? layout.left_axis.map : layout.bottom_axis.map;
    const AxisMap& value_map = is_horizontal ? layout.bottom_axis.map : layout.left_axis.map;
    const double base = BarBasePixel(value_map);
    document.OpenElement(
        std::format(R"(g class="{}")", ColorClass("fill", series.color_index, series.color_role, theme)));
    std::string error_path;
    for (const Point& point : series.points)
    {
        const double center = point.x + slot.offset;
        const Rect bar = BarRectangle(category_map.ToPixel(center - slot.width / 2.0),
                                      category_map.ToPixel(center + slot.width / 2.0), base, value_map.ToPixel(point.y),
                                      is_horizontal);
        document.EmptyElement(std::format(R"(rect x="{}" y="{}" width="{}" height="{}")", Fmt(bar.left), Fmt(bar.top),
                                          Fmt(bar.width), Fmt(bar.height)));
        error_path += ErrorBarPath(point, category_map.ToPixel(center), value_map, is_horizontal);
    }
    document.CloseElement("g");
    WriteErrorBars(document, error_path);
}

void WriteLineSeries(SvgDocument& document, const Series& series, const ChartLayout& layout, const Theme& theme)
{
    const AxisMap& x_map = layout.bottom_axis.map;
    const AxisMap& y_map = layout.left_axis.map;
    std::string points;
    std::string error_path;
    for (const Point& point : series.points)
    {
        points +=
            std::format("{}{},{}", points.empty() ? "" : " ", Fmt(x_map.ToPixel(point.x)), Fmt(y_map.ToPixel(point.y)));
        error_path += ErrorBarPath(point, x_map.ToPixel(point.x), y_map, false);
    }
    const std::string stroke_class = ColorClass("stroke", series.color_index, series.color_role, theme);
    document.EmptyElement(std::format(R"(polyline class="gbva-line{} {}" points="{}")",
                                      series.is_dashed ? " gbva-fit" : "", stroke_class, points));
    WriteErrorBars(document, error_path);
    if (series.kind != SeriesKind::LineWithMarkers)
        return;

    document.OpenElement(
        std::format(R"(g class="{}")", ColorClass("fill", series.color_index, series.color_role, theme)));
    for (const Point& point : series.points)
    {
        document.EmptyElement(std::format(R"(circle cx="{}" cy="{}" r="{}")", Fmt(x_map.ToPixel(point.x)),
                                          Fmt(y_map.ToPixel(point.y)), Fmt(theme.marker_radius)));
    }
    document.CloseElement("g");
}

void WriteSeries(SvgDocument& document, const ChartSpec& spec, const ChartLayout& layout, const Theme& theme,
                 std::string_view id)
{
    document.OpenElement(std::format(R"svg(g clip-path="url(#{}-plot)")svg", id));
    std::size_t bar_series_index = 0;
    for (const Series& series : spec.series)
    {
        if (series.kind == SeriesKind::Bars)
        {
            WriteBarSeries(document, series, BarSlotForSeries(spec, bar_series_index), layout, spec.horizontal_bars,
                           theme);
            ++bar_series_index;
        }
        else
        {
            WriteLineSeries(document, series, layout, theme);
        }
    }
    document.CloseElement("g");
}

void WriteValueLabel(SvgDocument& document, const Point& point, double center, double end, bool is_horizontal,
                     const TextStyle& style, const FontMetrics& font)
{
    const bool is_negative = point.y < 0.0;
    if (is_horizontal)
    {
        const double x = is_negative ? end - value_label_gap : end + value_label_gap;
        document.Text(point.value_label, x, center + CenterOffset(font, style.font_size),
                      is_negative ? TextAnchor::End : TextAnchor::Start, style);
        return;
    }
    const double baseline_y =
        is_negative ? end + value_label_gap + font.Ascent(style.font_size) : end - value_label_gap;
    document.Text(point.value_label, center, baseline_y, TextAnchor::Middle, style);
}

// Outside the clipped plot group: the layout keeps the labels inside the plot, and a label is never cut.
void WriteValueLabels(SvgDocument& document, const ChartSpec& spec, const ChartLayout& layout, const Theme& theme,
                      const FontMetrics& font)
{
    if (!spec.shows_value_labels || CountBarSeries(spec) == 0)
        return;
    const bool is_horizontal = spec.horizontal_bars;
    const AxisMap& category_map = is_horizontal ? layout.left_axis.map : layout.bottom_axis.map;
    const AxisMap& value_map = is_horizontal ? layout.bottom_axis.map : layout.left_axis.map;
    const TextStyle label_style{theme.tick_font_size, "gbva-tick gbva-text"};
    document.OpenElement(R"(g class="gbva-values")");
    std::size_t bar_series_index = 0;
    for (const Series& series : spec.series)
    {
        if (series.kind != SeriesKind::Bars)
            continue;
        const BarSlot slot = BarSlotForSeries(spec, bar_series_index);
        ++bar_series_index;
        for (const Point& point : series.points)
        {
            WriteValueLabel(document, point, category_map.ToPixel(point.x + slot.offset),
                            value_map.ToPixel(ValueLabelAnchor(point)), is_horizontal, label_style, font);
        }
    }
    document.CloseElement("g");
}

// The benchmark, then one "name: value" line per detail, as in the GUI. A character reference for each line break
// keeps the element on one line of the file.
std::string TooltipText(const Point& point)
{
    std::string text = EscapeXml(point.benchmark_name);
    for (const Detail& detail : point.details)
    {
        text += std::format("&#10;{}: {}", EscapeXml(detail.name), EscapeXml(detail.value));
    }
    return text;
}

void WriteHitArea(SvgDocument& document, std::string_view tag, std::string_view geometry, const Point& point)
{
    document.AppendLine(
        std::format(R"(<{0} class="gbva-hit" {1}><title>{2}</title></{0}>)", tag, geometry, TooltipText(point)));
}

// The whole slot of each bar along the value axis, so that short bars are as easy to point at as long ones.
void WriteBarHitAreas(SvgDocument& document, const ChartSpec& spec, const ChartLayout& layout)
{
    const bool is_horizontal = spec.horizontal_bars;
    const AxisMap& category_map = is_horizontal ? layout.left_axis.map : layout.bottom_axis.map;
    const Rect& plot = layout.plot_area;
    std::size_t bar_series_index = 0;
    for (const Series& series : spec.series)
    {
        if (series.kind != SeriesKind::Bars)
            continue;
        const BarSlot slot = BarSlotForSeries(spec, bar_series_index);
        ++bar_series_index;
        for (const Point& point : series.points)
        {
            if (point.benchmark_name.empty())
                continue;
            const double center = point.x + slot.offset;
            const double band_start = category_map.ToPixel(center - slot.width / 2.0);
            const double band_end = category_map.ToPixel(center + slot.width / 2.0);
            const Rect area = is_horizontal ? BarRectangle(band_start, band_end, plot.left, plot.Right(), true)
                                            : BarRectangle(band_start, band_end, plot.Bottom(), plot.top, false);
            WriteHitArea(document, "rect",
                         std::format(R"(x="{}" y="{}" width="{}" height="{}")", Fmt(area.left), Fmt(area.top),
                                     Fmt(area.width), Fmt(area.height)),
                         point);
        }
    }
}

// Fitted curves have no markers, and no benchmark behind their points, so they get no tooltip.
void WriteMarkerHitAreas(SvgDocument& document, const ChartSpec& spec, const ChartLayout& layout, const Theme& theme)
{
    const double radius = theme.label_font_size * marker_hover_distance_font_sizes;
    for (const Series& series : spec.series)
    {
        if (series.kind != SeriesKind::LineWithMarkers)
            continue;
        for (const Point& point : series.points)
        {
            if (point.benchmark_name.empty())
                continue;
            WriteHitArea(document, "circle",
                         std::format(R"(cx="{}" cy="{}" r="{}")", Fmt(layout.bottom_axis.map.ToPixel(point.x)),
                                     Fmt(layout.left_axis.map.ToPixel(point.y)), Fmt(radius)),
                         point);
        }
    }
}

// Above the bars, lines and value labels, so that they receive the pointer; below the legend, which stays readable.
void WriteTooltips(SvgDocument& document, const ChartSpec& spec, const ChartLayout& layout, const Theme& theme,
                   std::string_view id)
{
    document.OpenElement(std::format(R"svg(g class="gbva-hover" clip-path="url(#{}-plot)")svg", id));
    WriteBarHitAreas(document, spec, layout);
    WriteMarkerHitAreas(document, spec, layout, theme);
    document.CloseElement("g");
}

void WriteAxisLines(SvgDocument& document, const ChartLayout& layout)
{
    const Rect& plot = layout.plot_area;
    std::string path =
        std::format("M{0} {1}H{2}M{0} {3}V{1}", Fmt(plot.left), Fmt(plot.Bottom()), Fmt(plot.Right()), Fmt(plot.top));
    for (const Tick& tick : layout.bottom_axis.ticks)
    {
        path += std::format("M{} {}v{}", Fmt(layout.bottom_axis.map.ToPixel(tick.value)), Fmt(plot.Bottom()),
                            Fmt(tick_length));
    }
    for (const Tick& tick : layout.left_axis.ticks)
    {
        path +=
            std::format("M{} {}h{}", Fmt(plot.left), Fmt(layout.left_axis.map.ToPixel(tick.value)), Fmt(-tick_length));
    }
    document.EmptyElement(std::format(R"(path class="gbva-axis" d="{}")", path));
}

void WriteTickLabels(SvgDocument& document, const ChartLayout& layout, const Theme& theme, const FontMetrics& font)
{
    const TextStyle tick_style{theme.tick_font_size, "gbva-tick gbva-muted"};
    for (const Tick& tick : layout.bottom_axis.ticks)
    {
        const double x = layout.bottom_axis.map.ToPixel(tick.value);
        if (layout.rotates_bottom_labels)
        {
            const double anchor_y = layout.bottom_labels_top + font.Ascent(theme.tick_font_size) / 2.0;
            document.Text(tick.label, x, anchor_y, TextAnchor::End, tick_style,
                          Rotation{rotated_label_degrees, x, anchor_y});
        }
        else
        {
            document.Text(tick.label, x, layout.bottom_labels_top + font.Ascent(theme.tick_font_size),
                          TextAnchor::Middle, tick_style);
        }
    }
    for (const Tick& tick : layout.left_axis.ticks)
    {
        const double baseline_y = layout.left_axis.map.ToPixel(tick.value) + CenterOffset(font, theme.tick_font_size);
        document.Text(tick.label, layout.left_labels_right, baseline_y, TextAnchor::End, tick_style);
    }
}

void WriteAxisTitles(SvgDocument& document, const ChartLayout& layout, const Theme& theme, const FontMetrics& font)
{
    const TextStyle label_style{theme.label_font_size, "gbva-label gbva-text"};
    const Rect& plot = layout.plot_area;
    if (!layout.bottom_axis.title.empty())
    {
        document.Text(layout.bottom_axis.title, plot.left + plot.width / 2.0, layout.bottom_title_baseline,
                      TextAnchor::Middle, label_style);
    }
    if (!layout.left_axis.title.empty())
    {
        const double center_x = layout.left_title_center_x;
        const double center_y = plot.top + plot.height / 2.0;
        document.Text(layout.left_axis.title, center_x, center_y + CenterOffset(font, theme.label_font_size),
                      TextAnchor::Middle, label_style, Rotation{vertical_title_degrees, center_x, center_y});
    }
}

void WriteTitles(SvgDocument& document, const ChartSpec& spec, const ChartLayout& layout, const Theme& theme)
{
    if (!spec.title.empty())
    {
        document.Text(spec.title, padding, layout.title_baseline, TextAnchor::Start,
                      {theme.title_font_size, "gbva-title gbva-text"});
    }
    if (!spec.subtitle.empty())
    {
        document.Text(spec.subtitle, padding, layout.subtitle_baseline, TextAnchor::Start,
                      {theme.subtitle_font_size, "gbva-subtitle gbva-muted"});
    }
}

void WriteLegendSwatch(SvgDocument& document, const LegendEntry& entry, const Theme& theme)
{
    const std::string fill_class = ColorClass("fill", entry.color_index, entry.color_role, theme);
    if (entry.kind == SeriesKind::Bars)
    {
        document.EmptyElement(std::format(R"(rect class="{}" x="{}" y="{}" width="{}" height="{}")", fill_class,
                                          Fmt(entry.swatch_left), Fmt(entry.center_y - legend_swatch_height / 2.0),
                                          Fmt(swatch_width), Fmt(legend_swatch_height)));
        return;
    }
    const std::string stroke_class = ColorClass("stroke", entry.color_index, entry.color_role, theme);
    document.EmptyElement(std::format(R"(path class="gbva-line{} {}" d="M{} {}h{}")",
                                      entry.is_dashed ? " gbva-fit" : "", stroke_class, Fmt(entry.swatch_left),
                                      Fmt(entry.center_y), Fmt(swatch_width)));
    if (entry.kind == SeriesKind::LineWithMarkers)
    {
        document.EmptyElement(std::format(R"(circle class="{}" cx="{}" cy="{}" r="{}")", fill_class,
                                          Fmt(entry.swatch_left + swatch_width / 2.0), Fmt(entry.center_y),
                                          Fmt(theme.marker_radius)));
    }
}

void WriteLegend(SvgDocument& document, const ChartLayout& layout, const Theme& theme, const FontMetrics& font)
{
    if (layout.legend_entries.empty())
        return;
    document.OpenElement(R"(g class="gbva-legend")");
    if (layout.legend_box)
    {
        const Rect& box = *layout.legend_box;
        document.EmptyElement(
            std::format(R"(rect class="gbva-legend-box" x="{}" y="{}" width="{}" height="{}" rx="{}")", Fmt(box.left),
                        Fmt(box.top), Fmt(box.width), Fmt(box.height), Fmt(legend_box_corner_radius)));
    }
    const TextStyle label_style{theme.label_font_size, "gbva-label gbva-text"};
    for (const LegendEntry& entry : layout.legend_entries)
    {
        WriteLegendSwatch(document, entry, theme);
        document.Text(entry.name, entry.swatch_left + swatch_width + swatch_gap,
                      entry.center_y + CenterOffset(font, theme.label_font_size), TextAnchor::Start, label_style);
    }
    document.CloseElement("g");
}
}

std::string WriteSvg(const ChartSpec& spec, const SvgOptions& options)
{
    const Theme& theme = GetTheme(options.theme);
    const FontMetrics& font = EmbeddedFontMetrics();
    const ChartLayout layout = ComputeLayout(spec, theme, font, options.width, options.height);
    const std::string id = MakeIdPrefix(spec);

    SvgDocument document(font, options.text_mode);
    WriteHeader(document, spec, options, id);
    WriteStyle(document, theme, options);
    WriteClipPath(document, layout, id);
    if (!options.transparent_background)
    {
        document.EmptyElement(std::format(R"(rect class="gbva-background" width="{}" height="{}")", Fmt(options.width),
                                          Fmt(options.height)));
    }
    WriteGrid(document, layout);
    WriteSeries(document, spec, layout, theme, id);
    WriteValueLabels(document, spec, layout, theme, font);
    if (options.includes_tooltips)
        WriteTooltips(document, spec, layout, theme, id);
    WriteAxisLines(document, layout);
    WriteTickLabels(document, layout, theme, font);
    WriteAxisTitles(document, layout, theme, font);
    WriteTitles(document, spec, layout, theme);
    WriteLegend(document, layout, theme, font);
    document.CloseElement("svg");
    return document.TakeOutput();
}

Expected<void, std::string> SaveSvg(const ChartSpec& spec, const SvgOptions& options,
                                    const std::filesystem::path& file_path)
{
    std::error_code error_code;
    if (file_path.has_parent_path())
        std::filesystem::create_directories(file_path.parent_path(), error_code);

    std::ofstream file_stream(file_path, std::ios::binary);
    file_stream << WriteSvg(spec, options);
    if (!file_stream)
        return Unexpected(std::format("cannot write {}", PathToUtf8(file_path)));
    return {};
}

std::string EscapeXml(std::string_view text)
{
    std::string escaped_text;
    for (const char character : text)
    {
        switch (character)
        {
            case '&':
                escaped_text += "&amp;";
                break;
            case '<':
                escaped_text += "&lt;";
                break;
            case '>':
                escaped_text += "&gt;";
                break;
            case '"':
                escaped_text += "&quot;";
                break;
            case '\'':
                escaped_text += "&apos;";
                break;
            default:
                escaped_text += character;
                break;
        }
    }
    return escaped_text;
}

std::optional<TextMode> ParseTextMode(std::string_view key)
{
    if (key == "text")
        return TextMode::Text;
    if (key == "paths")
        return TextMode::Paths;
    return std::nullopt;
}

std::string_view TextModeKey(TextMode mode)
{
    return mode == TextMode::Paths ? "paths" : "text";
}
}
