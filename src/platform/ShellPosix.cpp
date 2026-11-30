#include "platform/Shell.hpp"

#include "core/Paths.hpp"

#include <spawn.h>
#include <sys/types.h>
#include <sys/wait.h>

#include <array>
#include <cstdlib>
#include <format>
#include <optional>
#include <system_error>
#include <thread>

// The environment of the current process, passed on to the programs it starts.
extern char** environ;

namespace gbva::platform
{
namespace
{
#if defined(__APPLE__)
constexpr const char* open_program = "open";
#else
constexpr const char* open_program = "xdg-open";
#endif

std::optional<std::filesystem::path> EnvironmentPath(const char* variable_name)
{
    const char* value = std::getenv(variable_name);
    if (value == nullptr)
        return std::nullopt;
    // The XDG specification says relative paths are invalid and must be ignored; so is an empty HOME.
    std::filesystem::path path = PathFromUtf8(value);
    if (!path.is_absolute())
        return std::nullopt;
    return path;
}

std::optional<std::filesystem::path> SettingsBaseDirectory()
{
#if defined(__APPLE__)
    const std::optional<std::filesystem::path> home_directory = EnvironmentPath("HOME");
    if (!home_directory)
        return std::nullopt;
    return *home_directory / "Library" / "Application Support";
#else
    const std::optional<std::filesystem::path> config_directory = EnvironmentPath("XDG_CONFIG_HOME");
    if (config_directory)
        return config_directory;
    const std::optional<std::filesystem::path> home_directory = EnvironmentPath("HOME");
    if (!home_directory)
        return std::nullopt;
    return *home_directory / ".config";
#endif
}
}

Expected<void, std::string> OpenWithDefaultApplication(const std::filesystem::path& file_path)
{
    std::string program = open_program;
    std::string path_text = PathToUtf8(file_path);
    const std::array<char*, 3> arguments = {program.data(), path_text.data(), nullptr};
    pid_t process_id = 0;
    if (posix_spawnp(&process_id, program.c_str(), nullptr, nullptr, arguments.data(), environ) != 0)
        return Unexpected(std::format("cannot open {}: {} could not be started", path_text, program));

    // xdg-open may only return when the program it starts closes, so the GUI does not wait: a detached
    // thread collects the exit status, which keeps the finished process from lingering as a zombie.
    std::thread(
        [process_id]
        {
            int exit_status = 0;
            waitpid(process_id, &exit_status, 0);
        })
        .detach();
    return {};
}

void UseUtf8ConsoleOutput()
{
    // POSIX terminals show the bytes as they are written, and they expect UTF-8.
}

Expected<std::filesystem::path, std::string> SettingsDirectory()
{
    const std::optional<std::filesystem::path> base_directory = SettingsBaseDirectory();
    if (!base_directory)
        return Unexpected(std::string("the home folder is unknown (HOME is not set)"));
    std::filesystem::path settings_directory = *base_directory / "gbva";

    std::error_code error_code;
    std::filesystem::create_directories(settings_directory, error_code);
    if (error_code)
        return Unexpected(std::format("cannot create {}", PathToUtf8(settings_directory)));
    return settings_directory;
}
}
