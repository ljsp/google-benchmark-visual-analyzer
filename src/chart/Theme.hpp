#pragma once

#include "chart/ChartSpec.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace gbva::chart
{
constexpr std::uint8_t opaque_alpha = 255;

// Shared by the GUI and the tooltips of SVG files: the opacity of the text colour over a hovered bar's slot, and how
// near the pointer must be to a marker, in font sizes.
constexpr float hover_band_alpha = 0.12F;
constexpr float marker_hover_distance_font_sizes = 0.8F;

struct Color
{
    std::uint8_t red = 0;
    std::uint8_t green = 0;
    std::uint8_t blue = 0;
    std::uint8_t alpha = opaque_alpha;

    bool operator==(const Color&) const = default;
};

// Dark is the default GUI theme; Publication is tuned for the website; Auto writes an SVG that follows
// the page's light or dark mode through prefers-color-scheme.
enum class ThemeKind
{
    Dark,
    Light,
    Publication,
    Auto
};

struct Theme
{
    ThemeKind kind = ThemeKind::Dark;
    Color background;
    Color text;
    Color muted_text;
    Color grid;
    Color axis;
    std::vector<Color> series_colors; // colour-blind-safe (Okabe-Ito)
    Color faster;
    Color slower;
    Color unchanged;
    float title_font_size = 0.0F; // pixels, for SVG and PNG
    float subtitle_font_size = 0.0F;
    float label_font_size = 0.0F;
    float tick_font_size = 0.0F;
    float line_width = 0.0F;
    float marker_radius = 0.0F;
};

// For Auto, the light variant; DarkVariant gives the colours of its dark-mode override.
const Theme& GetTheme(ThemeKind kind);
const Theme& DarkVariant(const Theme& theme);

Color SeriesColor(const Theme& theme, int color_index);
Color ResolveSeriesColor(const Theme& theme, int color_index, ColorRole color_role);
std::string ToHex(Color color);

std::optional<ThemeKind> ParseThemeKind(std::string_view theme_key);
std::string_view ThemeKindKey(ThemeKind kind);
}
