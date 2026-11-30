#pragma once

#include "chart/ChartSpec.hpp"
#include "chart/Theme.hpp"
#include "core/Expected.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace gbva::constants
{
constexpr int default_image_width = 800;
constexpr int default_image_height = 450;
}

namespace gbva::chart
{
// Text as <text> elements in the page's fonts, or as glyph outlines that look identical without the font.
enum class TextMode
{
    Text,
    Paths
};

struct SvgOptions
{
    double width = constants::default_image_width;
    double height = constants::default_image_height;
    ThemeKind theme = ThemeKind::Auto;
    bool transparent_background = true;
    TextMode text_mode = TextMode::Text;
    // A <title> over each bar's slot and around each marker, which browsers show as a tooltip when the SVG is inlined
    // in a page or opened directly (not through <img>).
    bool includes_tooltips = false;
};

// Deterministic: the same chart and options always give the same bytes.
std::string WriteSvg(const ChartSpec& spec, const SvgOptions& options);
Expected<void, std::string> SaveSvg(const ChartSpec& spec, const SvgOptions& options,
                                    const std::filesystem::path& file_path);

std::string EscapeXml(std::string_view text);
std::optional<TextMode> ParseTextMode(std::string_view key);
std::string_view TextModeKey(TextMode mode);
}
