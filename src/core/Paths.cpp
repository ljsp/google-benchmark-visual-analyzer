#include "core/Paths.hpp"

namespace gbva
{
std::string PathToUtf8(const std::filesystem::path& path)
{
    const std::u8string utf8_path = path.u8string();
    return {utf8_path.begin(), utf8_path.end()};
}

std::filesystem::path PathFromUtf8(std::string_view utf8_text)
{
    return {std::u8string(utf8_text.begin(), utf8_text.end())};
}
}
