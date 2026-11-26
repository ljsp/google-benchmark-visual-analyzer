#include "chart/Theme.hpp"

#include <format>

namespace gbva::chart
{
namespace
{
constexpr Color Rgb(std::uint32_t rgb)
{
    constexpr std::uint32_t byte_mask = 0xFF;
    constexpr int red_shift = 16;
    constexpr int green_shift = 8;
    return {static_cast<std::uint8_t>((rgb >> red_shift) & byte_mask),
            static_cast<std::uint8_t>((rgb >> green_shift) & byte_mask), static_cast<std::uint8_t>(rgb & byte_mask)};
}

namespace palette
{
// Okabe-Ito colours, distinguishable with the common forms of colour blindness.
constexpr Color blue = Rgb(0x0072B2);
constexpr Color orange = Rgb(0xE69F00);
constexpr Color bluish_green = Rgb(0x009E73);
constexpr Color vermillion = Rgb(0xD55E00);
constexpr Color sky_blue = Rgb(0x56B4E9);
constexpr Color reddish_purple = Rgb(0xCC79A7);
constexpr Color yellow = Rgb(0xF0E442);
constexpr Color dark_yellow = Rgb(0xB8A400);
constexpr Color grey = Rgb(0x999999);
// Lighter variants for dark backgrounds.
constexpr Color light_bluish_green = Rgb(0x2EC4A0);
constexpr Color light_vermillion = Rgb(0xFF7A33);
constexpr Color light_blue = Rgb(0x4D9FE0);
constexpr Color light_grey = Rgb(0xBBBBBB);

constexpr Color dark_background = Rgb(0x1E1F22);
constexpr Color dark_text = Rgb(0xE6E6E6);
constexpr Color dark_muted_text = Rgb(0xA0A4AB);
constexpr Color dark_grid = Rgb(0x3A3D42);
constexpr Color dark_axis = Rgb(0x8A8F98);
constexpr Color light_background = Rgb(0xFFFFFF);
constexpr Color light_text = Rgb(0x1F2328);
constexpr Color light_muted_text = Rgb(0x59636E);
constexpr Color light_grid = Rgb(0xE1E4E8);
constexpr Color light_axis = Rgb(0x6E7781);
}

namespace screen_sizes
{
constexpr float title = 18.0F;
constexpr float subtitle = 13.0F;
constexpr float label = 13.0F;
constexpr float tick = 12.0F;
constexpr float line_width = 2.0F;
constexpr float marker_radius = 3.5F;
}

namespace publication_sizes
{
constexpr float title = 22.0F;
constexpr float subtitle = 15.0F;
constexpr float label = 15.0F;
constexpr float tick = 14.0F;
constexpr float line_width = 2.5F;
constexpr float marker_radius = 4.0F;
}

void ApplyDarkColors(Theme& theme)
{
    theme.background = palette::dark_background;
    theme.text = palette::dark_text;
    theme.muted_text = palette::dark_muted_text;
    theme.grid = palette::dark_grid;
    theme.axis = palette::dark_axis;
    theme.series_colors = {palette::sky_blue,         palette::orange,         palette::light_bluish_green,
                           palette::light_vermillion, palette::reddish_purple, palette::yellow,
                           palette::light_blue,       palette::light_grey};
    theme.faster = palette::sky_blue;
    theme.slower = palette::light_vermillion;
    theme.unchanged = palette::dark_axis;
}

void ApplyLightColors(Theme& theme)
{
    theme.background = palette::light_background;
    theme.text = palette::light_text;
    theme.muted_text = palette::light_muted_text;
    theme.grid = palette::light_grid;
    theme.axis = palette::light_axis;
    theme.series_colors = {palette::blue,     palette::orange,         palette::bluish_green, palette::vermillion,
                           palette::sky_blue, palette::reddish_purple, palette::grey,         palette::dark_yellow};
    theme.faster = palette::blue;
    theme.slower = palette::vermillion;
    theme.unchanged = palette::grey;
}

void ApplyScreenSizes(Theme& theme)
{
    theme.title_font_size = screen_sizes::title;
    theme.subtitle_font_size = screen_sizes::subtitle;
    theme.label_font_size = screen_sizes::label;
    theme.tick_font_size = screen_sizes::tick;
    theme.line_width = screen_sizes::line_width;
    theme.marker_radius = screen_sizes::marker_radius;
}

// Larger text and thicker lines, for charts read at a glance on a web page.
void ApplyPublicationSizes(Theme& theme)
{
    theme.title_font_size = publication_sizes::title;
    theme.subtitle_font_size = publication_sizes::subtitle;
    theme.label_font_size = publication_sizes::label;
    theme.tick_font_size = publication_sizes::tick;
    theme.line_width = publication_sizes::line_width;
    theme.marker_radius = publication_sizes::marker_radius;
}

Theme MakeTheme(ThemeKind kind, bool is_dark, bool is_publication)
{
    Theme theme;
    theme.kind = kind;
    if (is_dark)
    {
        ApplyDarkColors(theme);
    }
    else
    {
        ApplyLightColors(theme);
    }
    if (is_publication)
    {
        ApplyPublicationSizes(theme);
    }
    else
    {
        ApplyScreenSizes(theme);
    }
    return theme;
}
}

const Theme& GetTheme(ThemeKind kind)
{
    static const Theme dark_theme = MakeTheme(ThemeKind::Dark, true, false);
    static const Theme light_theme = MakeTheme(ThemeKind::Light, false, false);
    static const Theme publication_theme = MakeTheme(ThemeKind::Publication, false, true);
    static const Theme auto_theme = MakeTheme(ThemeKind::Auto, false, true);
    switch (kind)
    {
        case ThemeKind::Dark:
            return dark_theme;
        case ThemeKind::Light:
            return light_theme;
        case ThemeKind::Publication:
            return publication_theme;
        case ThemeKind::Auto:
            return auto_theme;
    }
    return dark_theme;
}

const Theme& DarkVariant(const Theme& theme)
{
    static const Theme dark_publication_theme = MakeTheme(ThemeKind::Auto, true, true);
    if (theme.kind == ThemeKind::Auto || theme.kind == ThemeKind::Publication)
        return dark_publication_theme;
    return GetTheme(ThemeKind::Dark);
}

Color SeriesColor(const Theme& theme, int color_index)
{
    if (theme.series_colors.empty())
        return theme.text;
    const auto palette_size = static_cast<int>(theme.series_colors.size());
    const int wrapped_index = ((color_index % palette_size) + palette_size) % palette_size;
    return theme.series_colors[static_cast<std::size_t>(wrapped_index)];
}

Color ResolveSeriesColor(const Theme& theme, int color_index, ColorRole color_role)
{
    switch (color_role)
    {
        case ColorRole::Palette:
            return SeriesColor(theme, color_index);
        case ColorRole::Faster:
            return theme.faster;
        case ColorRole::Slower:
            return theme.slower;
        case ColorRole::Unchanged:
            return theme.unchanged;
    }
    return SeriesColor(theme, color_index);
}

std::string ToHex(Color color)
{
    return std::format("#{:02x}{:02x}{:02x}", color.red, color.green, color.blue);
}

std::optional<ThemeKind> ParseThemeKind(std::string_view theme_key)
{
    if (theme_key == "dark")
        return ThemeKind::Dark;
    if (theme_key == "light")
        return ThemeKind::Light;
    if (theme_key == "publication")
        return ThemeKind::Publication;
    if (theme_key == "auto")
        return ThemeKind::Auto;
    return std::nullopt;
}

std::string_view ThemeKindKey(ThemeKind kind)
{
    switch (kind)
    {
        case ThemeKind::Dark:
            return "dark";
        case ThemeKind::Light:
            return "light";
        case ThemeKind::Publication:
            return "publication";
        case ThemeKind::Auto:
            return "auto";
    }
    return "dark";
}
}
