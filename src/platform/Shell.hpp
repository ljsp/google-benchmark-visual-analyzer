#pragma once

#include "core/Expected.hpp"

#include <filesystem>
#include <string>

namespace gbva::platform
{
// Opens a file with the program the operating system associates with it, e.g. an SVG in the browser.
Expected<void, std::string> OpenWithDefaultApplication(const std::filesystem::path& file_path);

// Makes the console show the UTF-8 text the command line prints (µs, non-ASCII paths).
void UseUtf8ConsoleOutput();

// The per-user folder for settings (%LOCALAPPDATA%\gbva on Windows), created when missing.
Expected<std::filesystem::path, std::string> SettingsDirectory();
}
