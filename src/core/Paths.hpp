#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace gbva
{
// Every std::string in the project holds UTF-8. path::string() would use the ANSI code page on Windows
// and throw for characters it cannot represent, so paths are converted through these two functions.
std::string PathToUtf8(const std::filesystem::path& path);
std::filesystem::path PathFromUtf8(std::string_view utf8_text);
}
