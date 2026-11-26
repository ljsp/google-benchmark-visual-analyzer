#include "platform/Shell.hpp"

#include "core/Paths.hpp"

#include <format>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <shellapi.h>

namespace gbva::platform
{
namespace
{
// ShellExecuteW reports success with a value greater than 32.
constexpr INT_PTR shell_execute_error_limit = 32;
}

Expected<void, std::string> OpenWithDefaultApplication(const std::filesystem::path& file_path)
{
    const HINSTANCE result = ShellExecuteW(nullptr, L"open", file_path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(result) <= shell_execute_error_limit)
        return Unexpected(std::format("cannot open {}", PathToUtf8(file_path)));
    return {};
}

void UseUtf8ConsoleOutput()
{
    SetConsoleOutputCP(CP_UTF8);
}
}
