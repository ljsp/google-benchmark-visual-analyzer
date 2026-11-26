#pragma once

#include <memory>
#include <span>
#include <string>
#include <string_view>

namespace gbva::chart
{
// Measures and outlines text with stb_truetype. Sizes are CSS pixels per em, as in an SVG font-size.
class FontMetrics
{
public:
    explicit FontMetrics(std::span<const unsigned char> font_data);
    ~FontMetrics();

    FontMetrics(const FontMetrics&) = delete;
    FontMetrics& operator=(const FontMetrics&) = delete;
    FontMetrics(FontMetrics&&) noexcept;
    FontMetrics& operator=(FontMetrics&&) noexcept;

    bool IsValid() const;
    double MeasureWidth(std::string_view utf8_text, double font_size) const; // advances plus kerning
    double Ascent(double font_size) const;                                   // above the baseline
    double Descent(double font_size) const;                                  // below the baseline, positive

    // SVG path data of the glyphs, starting at x on the given baseline.
    std::string OutlinePath(std::string_view utf8_text, double x, double baseline_y, double font_size) const;

private:
    struct FontState;
    std::unique_ptr<FontState> font_state;
};

// The embedded Inter font, loaded once.
const FontMetrics& EmbeddedFontMetrics();

// Invalid sequences become U+FFFD.
std::u32string DecodeUtf8(std::string_view utf8_text);

// Fixed precision, trailing zeros removed: identical output on every run.
std::string FormatCoordinate(double value);
}
