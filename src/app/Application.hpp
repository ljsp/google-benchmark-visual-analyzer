#pragma once

#include <filesystem>
#include <span>

namespace gbva::app
{
// Opens the GUI window with the given files loaded and runs it until it closes; returns the exit code.
int RunGui(std::span<const std::filesystem::path> initial_files);
}
