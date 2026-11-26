#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace gbva
{
namespace constants
{
constexpr std::size_t recent_file_limit = 10;
}

// What the GUI remembers between sessions, saved as gbva.ini next to Dear ImGui's imgui.ini.
struct UserSettings
{
    std::vector<std::string> recent_files; // UTF-8 paths, most recent first
    std::string gui_theme = "dark";

    bool operator==(const UserSettings&) const = default;
};

// Unknown sections and keys are ignored, so older or newer versions can share the file.
UserSettings ParseUserSettings(std::string_view ini_text);
std::string FormatUserSettings(const UserSettings& settings);

// Moves the path to the front, without duplicates, keeping at most recent_file_limit entries.
void AddRecentFile(std::vector<std::string>& recent_files, const std::string& file_path);
}
