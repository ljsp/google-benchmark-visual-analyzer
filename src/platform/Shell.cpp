#include "platform/Shell.hpp"

#include "core/Paths.hpp"

#include <format>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <knownfolders.h>
#include <shellapi.h>
#include <shlobj.h>

#include <system_error>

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

Expected<std::filesystem::path, std::string> SettingsDirectory()
{
    PWSTR local_app_data = nullptr;
    const HRESULT result = SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &local_app_data);
    if (FAILED(result))
    {
        CoTaskMemFree(local_app_data);
        return Unexpected(std::string("the local application data folder is unknown"));
    }
    std::filesystem::path settings_directory = std::filesystem::path(local_app_data) / "gbva";
    CoTaskMemFree(local_app_data);

    std::error_code error_code;
    std::filesystem::create_directories(settings_directory, error_code);
    if (error_code)
        return Unexpected(std::format("cannot create {}", PathToUtf8(settings_directory)));
    return settings_directory;
}
}
