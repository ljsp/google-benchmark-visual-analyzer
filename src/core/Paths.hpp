#pragma once

#include "core/Expected.hpp"

#include <filesystem>
#include <string>
#include <string_view>

namespace gbva
{
// Every std::string in the project holds UTF-8. path::string() would use the ANSI code page on Windows
// and throw for characters it cannot represent, so paths are converted through these two functions.
std::string PathToUtf8(const std::filesystem::path& path);
std::filesystem::path PathFromUtf8(std::string_view utf8_text);

// Forward slashes, for paths written into config files.
std::string PathToGenericUtf8(const std::filesystem::path& path);

// Whole files as bytes; writing creates the parent directories.
Expected<std::string, std::string> ReadFileText(const std::filesystem::path& file_path);
Expected<void, std::string> WriteFileText(const std::filesystem::path& file_path, std::string_view text);
}
