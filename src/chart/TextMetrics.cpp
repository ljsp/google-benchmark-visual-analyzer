#include "chart/TextMetrics.hpp"

#include "assets/EmbeddedFont.hpp"

// Static functions, so this copy never clashes with the one Dear ImGui compiles for its own use.
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

#include <array>
#include <format>
#include <utility>

namespace gbva::chart
{
namespace
{
constexpr char32_t replacement_character = 0xFFFD;
constexpr unsigned char continuation_mask = 0xC0;
constexpr unsigned char continuation_marker = 0x80;
constexpr unsigned char continuation_payload_mask = 0x3F;
constexpr int continuation_payload_bits = 6;

struct LeadByte
{
    unsigned char mask;
    unsigned char marker;
    std::size_t length;
};

constexpr std::array<LeadByte, 4> lead_bytes = {{{0x80, 0x00, 1}, {0xE0, 0xC0, 2}, {0xF0, 0xE0, 3}, {0xF8, 0xF0, 4}}};

// Decodes the sequence at the start of text; returns the code point and its length in bytes.
std::pair<char32_t, std::size_t> DecodeCodePoint(std::string_view text)
{
    const auto first_byte = static_cast<unsigned char>(text.front());
    for (const LeadByte& lead_byte : lead_bytes)
    {
        if ((first_byte & lead_byte.mask) != lead_byte.marker)
            continue;
        if (text.size() < lead_byte.length)
            return {replacement_character, 1};
        auto code_point = static_cast<char32_t>(first_byte & static_cast<unsigned char>(~lead_byte.mask));
        for (std::size_t i = 1; i < lead_byte.length; ++i)
        {
            const auto byte = static_cast<unsigned char>(text[i]);
            if ((byte & continuation_mask) != continuation_marker)
                return {replacement_character, 1};
            code_point = (code_point << continuation_payload_bits) | (byte & continuation_payload_mask);
        }
        return {code_point, lead_byte.length};
    }
    return {replacement_character, 1};
}

std::string FormatOutlineCommand(const stbtt_vertex& vertex, double x, double baseline_y, double scale)
{
    const auto to_x = [x, scale](short font_x) { return FormatCoordinate(x + font_x * scale); };
    const auto to_y = [baseline_y, scale](short font_y) { return FormatCoordinate(baseline_y - font_y * scale); };
    switch (vertex.type)
    {
        case STBTT_vmove:
            return std::format("M{} {}", to_x(vertex.x), to_y(vertex.y));
        case STBTT_vline:
            return std::format("L{} {}", to_x(vertex.x), to_y(vertex.y));
        case STBTT_vcurve:
            return std::format("Q{} {} {} {}", to_x(vertex.cx), to_y(vertex.cy), to_x(vertex.x), to_y(vertex.y));
        case STBTT_vcubic:
            return std::format("C{} {} {} {} {} {}", to_x(vertex.cx), to_y(vertex.cy), to_x(vertex.cx1),
                               to_y(vertex.cy1), to_x(vertex.x), to_y(vertex.y));
        default:
            return {};
    }
}
}

struct FontMetrics::FontState
{
    stbtt_fontinfo font_info{};
    bool is_valid = false;
    int ascent_units = 0;
    int descent_units = 0;

    double Scale(double font_size) const
    {
        return stbtt_ScaleForMappingEmToPixels(&font_info, static_cast<float>(font_size));
    }

    std::string GlyphPath(int glyph_index, double x, double baseline_y, double scale) const
    {
        stbtt_vertex* vertices = nullptr;
        const int vertex_count = stbtt_GetGlyphShape(&font_info, glyph_index, &vertices);
        std::string path;
        for (int i = 0; i < vertex_count; ++i)
        {
            if (vertices[i].type == STBTT_vmove && !path.empty())
                path += 'Z';
            path += FormatOutlineCommand(vertices[i], x, baseline_y, scale);
        }
        if (!path.empty())
            path += 'Z';
        stbtt_FreeShape(&font_info, vertices);
        return path;
    }
};

FontMetrics::FontMetrics(std::span<const unsigned char> font_data)
    : font_state(std::make_unique<FontState>())
{
    const int font_offset = stbtt_GetFontOffsetForIndex(font_data.data(), 0);
    font_state->is_valid =
        font_offset >= 0 && stbtt_InitFont(&font_state->font_info, font_data.data(), font_offset) != 0;
    if (!font_state->is_valid)
        return;
    int line_gap_units = 0;
    stbtt_GetFontVMetrics(&font_state->font_info, &font_state->ascent_units, &font_state->descent_units,
                          &line_gap_units);
}

FontMetrics::~FontMetrics() = default;
FontMetrics::FontMetrics(FontMetrics&&) noexcept = default;
FontMetrics& FontMetrics::operator=(FontMetrics&&) noexcept = default;

bool FontMetrics::IsValid() const
{
    return font_state->is_valid;
}

double FontMetrics::MeasureWidth(std::string_view utf8_text, double font_size) const
{
    if (!font_state->is_valid)
        return 0.0;
    int width_units = 0;
    int previous_glyph = 0;
    for (const char32_t code_point : DecodeUtf8(utf8_text))
    {
        const int glyph = stbtt_FindGlyphIndex(&font_state->font_info, static_cast<int>(code_point));
        int advance_units = 0;
        int left_bearing_units = 0;
        stbtt_GetGlyphHMetrics(&font_state->font_info, glyph, &advance_units, &left_bearing_units);
        if (previous_glyph != 0)
            width_units += stbtt_GetGlyphKernAdvance(&font_state->font_info, previous_glyph, glyph);
        width_units += advance_units;
        previous_glyph = glyph;
    }
    return width_units * font_state->Scale(font_size);
}

double FontMetrics::Ascent(double font_size) const
{
    return font_state->ascent_units * font_state->Scale(font_size);
}

double FontMetrics::Descent(double font_size) const
{
    return -font_state->descent_units * font_state->Scale(font_size);
}

std::string FontMetrics::OutlinePath(std::string_view utf8_text, double x, double baseline_y, double font_size) const
{
    if (!font_state->is_valid)
        return {};
    const double scale = font_state->Scale(font_size);
    std::string path;
    double pen_x = x;
    int previous_glyph = 0;
    for (const char32_t code_point : DecodeUtf8(utf8_text))
    {
        const int glyph = stbtt_FindGlyphIndex(&font_state->font_info, static_cast<int>(code_point));
        if (previous_glyph != 0)
            pen_x += stbtt_GetGlyphKernAdvance(&font_state->font_info, previous_glyph, glyph) * scale;
        path += font_state->GlyphPath(glyph, pen_x, baseline_y, scale);
        int advance_units = 0;
        int left_bearing_units = 0;
        stbtt_GetGlyphHMetrics(&font_state->font_info, glyph, &advance_units, &left_bearing_units);
        pen_x += advance_units * scale;
        previous_glyph = glyph;
    }
    return path;
}

const FontMetrics& EmbeddedFontMetrics()
{
    static const FontMetrics embedded_font_metrics(assets::InterRegularFont());
    return embedded_font_metrics;
}

std::u32string DecodeUtf8(std::string_view utf8_text)
{
    std::u32string code_points;
    while (!utf8_text.empty())
    {
        const auto [code_point, length] = DecodeCodePoint(utf8_text);
        code_points.push_back(code_point);
        utf8_text.remove_prefix(length);
    }
    return code_points;
}

std::string FormatCoordinate(double value)
{
    std::string text = std::format("{:.2f}", value);
    while (text.back() == '0')
        text.pop_back();
    if (text.back() == '.')
        text.pop_back();
    return text == "-0" ? "0" : text;
}
}
