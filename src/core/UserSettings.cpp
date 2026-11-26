#include "core/UserSettings.hpp"

#include <algorithm>

namespace gbva
{
namespace
{
constexpr std::string_view recent_files_section = "[RecentFiles]";
constexpr std::string_view settings_section = "[Settings]";
constexpr std::string_view file_key = "File=";
constexpr std::string_view theme_key = "Theme=";

std::string_view TrimLineEnd(std::string_view line)
{
    while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
        line.remove_suffix(1);
    return line;
}

void ApplyLine(std::string_view section, std::string_view line, UserSettings& settings)
{
    if (section == recent_files_section && line.starts_with(file_key))
    {
        const std::string_view file_path = line.substr(file_key.size());
        if (!file_path.empty() && settings.recent_files.size() < constants::recent_file_limit)
            settings.recent_files.emplace_back(file_path);
    }
    else if (section == settings_section && line.starts_with(theme_key))
    {
        settings.gui_theme = std::string(line.substr(theme_key.size()));
    }
}
}

UserSettings ParseUserSettings(std::string_view ini_text)
{
    UserSettings settings;
    std::string_view section;
    while (!ini_text.empty())
    {
        const std::size_t line_end = ini_text.find('\n');
        const std::string_view line = TrimLineEnd(ini_text.substr(0, line_end));
        ini_text.remove_prefix(line_end == std::string_view::npos ? ini_text.size() : line_end + 1);
        if (line.starts_with('['))
        {
            section = line;
        }
        else
        {
            ApplyLine(section, line, settings);
        }
    }
    return settings;
}

std::string FormatUserSettings(const UserSettings& settings)
{
    std::string ini_text = std::string(settings_section) + "\n";
    ini_text += std::string(theme_key) + settings.gui_theme + "\n\n";
    ini_text += std::string(recent_files_section) + "\n";
    for (const std::string& file_path : settings.recent_files)
    {
        ini_text += std::string(file_key) + file_path + "\n";
    }
    return ini_text;
}

void AddRecentFile(std::vector<std::string>& recent_files, const std::string& file_path)
{
    std::erase(recent_files, file_path);
    recent_files.insert(recent_files.begin(), file_path);
    if (recent_files.size() > constants::recent_file_limit)
        recent_files.resize(constants::recent_file_limit);
}
}
