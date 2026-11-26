#include "platform/Fonts.hpp"

#include "assets/EmbeddedFont.hpp"

#include <imgui.h>

namespace gbva::platform
{
ImFont* AddInterFont(float size_pixels)
{
    const std::span<const unsigned char> font_data = assets::InterRegularFont();
    ImFontConfig font_config;
    font_config.FontDataOwnedByAtlas = false;

    // The API takes a mutable pointer because the atlas may own and free the data; it only reads it otherwise.
    void* font_bytes = const_cast<unsigned char*>(font_data.data());
    return ImGui::GetIO().Fonts->AddFontFromMemoryTTF(font_bytes, static_cast<int>(font_data.size()), size_pixels,
                                                      &font_config);
}
}
