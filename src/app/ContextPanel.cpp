#include "app/Panels.hpp"

#include "core/JsonParser.hpp"
#include "core/Paths.hpp"
#include "core/Units.hpp"

#include <format>

namespace gbva::app
{
namespace
{
constexpr double bytes_per_kibibyte = 1024.0;
constexpr ImGuiTableFlags key_value_table_flags = ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp;

void DrawKeyValue(const char* key, const std::string& value)
{
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::TextDisabled("%s", key);
    ImGui::TableNextColumn();
    ImGui::TextWrapped("%s", value.c_str());
}

std::string DescribeOptionalFlag(const std::optional<bool>& flag)
{
    if (!flag)
        return "unknown";
    return *flag ? "yes" : "no";
}

std::string FormatCacheSize(std::int64_t size_bytes)
{
    const double size_kibibytes = static_cast<double>(size_bytes) / bytes_per_kibibyte;
    if (size_kibibytes < bytes_per_kibibyte)
        return FormatNumber(size_kibibytes) + " KiB";
    return FormatNumber(size_kibibytes / bytes_per_kibibyte) + " MiB";
}

void DrawWarnings(const LoadedFile& file)
{
    std::vector<std::string> warnings = DescribeContextWarnings(file.data.context);
    warnings.insert(warnings.end(), file.data.warnings.begin(), file.data.warnings.end());
    ImGui::PushStyleColor(ImGuiCol_Text, colors::warning_text);
    for (const std::string& warning : warnings)
    {
        ImGui::TextWrapped("Warning: %s", warning.c_str());
    }
    ImGui::PopStyleColor();
    if (!warnings.empty())
        ImGui::Separator();
}

void DrawMachineTable(const BenchmarkFile& file)
{
    const Context& context = file.context;
    if (!ImGui::BeginTable("machine", 2, key_value_table_flags))
        return;
    DrawKeyValue("File", PathToUtf8(file.source_path));
    DrawKeyValue("Date", context.date);
    DrawKeyValue("Host", context.host_name);
    DrawKeyValue("Executable", context.executable);
    DrawKeyValue("CPUs", std::format("{} at {} MHz", context.cpu_count, context.cpu_frequency_mhz));
    DrawKeyValue("CPU scaling", DescribeOptionalFlag(context.cpu_scaling_enabled));
    DrawKeyValue("ASLR", DescribeOptionalFlag(context.aslr_enabled));
    DrawKeyValue("Library", std::format("{} ({})", context.library_version, context.library_build_type));
    for (const CacheInfo& cache : context.caches)
    {
        const std::string cache_name = std::format("L{} {}", cache.level, cache.type);
        DrawKeyValue(cache_name.c_str(),
                     std::format("{}, shared by {}", FormatCacheSize(cache.size_bytes), cache.sharing_cpu_count));
    }
    for (const auto& [key, value] : context.custom_entries)
    {
        DrawKeyValue(key.c_str(), value);
    }
    ImGui::EndTable();
}
}

void DrawContextPanel(AppState& state)
{
    if (ImGui::Begin(window_names::context))
    {
        const LoadedFile* file = SelectedFile(state);
        if (file == nullptr)
        {
            ImGui::TextDisabled("No file selected.");
        }
        else
        {
            DrawWarnings(*file);
            DrawMachineTable(file->data);
        }
    }
    ImGui::End();
}
}
