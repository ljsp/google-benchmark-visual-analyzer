#pragma once

#include <span>
#include <string_view>

namespace gbva::assets
{
// Inter Regular (SIL Open Font License, assets/fonts/Inter-OFL.txt), compiled into the executable so the GUI,
// the PNG export and the SVG text layout use the same font file wherever the program runs.
std::span<const unsigned char> InterRegularFont();

constexpr std::string_view font_family_name = "Inter";
}
