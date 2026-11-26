#pragma once

#include "core/Expected.hpp"

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace gbva::platform
{
struct FileFilter
{
    std::string name;       // "SVG image"
    std::string extensions; // "svg" or "json,txt"
};

// Native dialogs. An empty result means the user cancelled.
Expected<std::vector<std::filesystem::path>, std::string> ShowOpenDialog(std::span<const FileFilter> filters);
Expected<std::optional<std::filesystem::path>, std::string> ShowSaveDialog(std::span<const FileFilter> filters,
                                                                           std::string_view default_name);
}
