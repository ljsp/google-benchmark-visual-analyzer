#include "app/Export.hpp"

#include "core/Paths.hpp"
#include "platform/FileDialog.hpp"
#include "platform/Shell.hpp"

#include <format>

namespace gbva::app
{
chart::SvgOptions MakeSvgOptions(const ExportSettings& settings)
{
    chart::SvgOptions options;
    options.width = settings.width;
    options.height = settings.height;
    options.theme = settings.theme;
    options.transparent_background = settings.is_transparent;
    options.text_mode = settings.text_mode;
    return options;
}

void ExportActiveChart(AppState& state)
{
    state.is_export_requested = false;
    const LoadedFile* file = SelectedFile(state);
    const ChartViewState* chart_view = ChartViewFor(state, state.active_view);
    if (file == nullptr || chart_view == nullptr)
    {
        Log(state, LogLevel::Warning, "Select a chart tab to export it.");
        return;
    }
    const auto spec = chart::BuildChart(file->data, chart_view->request);
    if (!spec)
    {
        Log(state, LogLevel::Error, spec.error());
        return;
    }

    const std::vector<platform::FileFilter> filters = {{"SVG image", "svg"}};
    const auto selected_path = platform::ShowSaveDialog(filters, "chart.svg");
    if (!selected_path)
    {
        Log(state, LogLevel::Error, selected_path.error());
        return;
    }
    if (!*selected_path)
        return;

    const std::filesystem::path& export_path = **selected_path;
    const auto saved = chart::SaveSvg(*spec, MakeSvgOptions(state.export_settings), export_path);
    if (!saved)
    {
        Log(state, LogLevel::Error, saved.error());
        return;
    }
    state.export_settings.last_export_path = export_path;
    Log(state, LogLevel::Info, std::format("Exported {}", PathToUtf8(export_path)));
}

void OpenLastExport(AppState& state)
{
    if (!state.export_settings.last_export_path)
        return;
    const auto opened = platform::OpenWithDefaultApplication(*state.export_settings.last_export_path);
    if (!opened)
        Log(state, LogLevel::Error, opened.error());
}
}
