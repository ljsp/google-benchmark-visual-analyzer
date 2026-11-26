#pragma once

struct ImFont;

namespace gbva::platform
{
namespace constants
{
constexpr float gui_font_size_pixels = 16.0F;
}

// Adds the embedded Inter font to the current ImGui context's atlas.
ImFont* AddInterFont(float size_pixels);
}
