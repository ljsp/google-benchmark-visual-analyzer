#include "core/Paths.hpp"

#include <format>
#include <fstream>
#include <sstream>
#include <system_error>

namespace gbva
{
std::string PathToUtf8(const std::filesystem::path& path)
{
    const std::u8string utf8_path = path.u8string();
    return {utf8_path.begin(), utf8_path.end()};
}

std::filesystem::path PathFromUtf8(std::string_view utf8_text)
{
    return {std::u8string(utf8_text.begin(), utf8_text.end())};
}

std::string PathToGenericUtf8(const std::filesystem::path& path)
{
    const std::u8string utf8_path = path.generic_u8string();
    return {utf8_path.begin(), utf8_path.end()};
}

Expected<std::string, std::string> ReadFileText(const std::filesystem::path& file_path)
{
    const std::ifstream file_stream(file_path, std::ios::binary);
    if (!file_stream)
        return Unexpected(std::format("cannot open {}", PathToUtf8(file_path)));
    std::ostringstream file_text;
    file_text << file_stream.rdbuf();
    return file_text.str();
}

Expected<void, std::string> WriteFileText(const std::filesystem::path& file_path, std::string_view text)
{
    std::error_code error_code;
    if (file_path.has_parent_path())
        std::filesystem::create_directories(file_path.parent_path(), error_code);
    std::ofstream file_stream(file_path, std::ios::binary);
    file_stream.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!file_stream)
        return Unexpected(std::format("cannot write {}", PathToUtf8(file_path)));
    return {};
}
}
