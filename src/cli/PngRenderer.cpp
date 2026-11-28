#include "cli/PngRenderer.hpp"

#include "platform/Fonts.hpp"
#include "platform/OffscreenTarget.hpp"
#include "views/ChartView.hpp"

#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <implot.h>

#include <cmath>

namespace gbva::cli
{
namespace
{
// ImPlot fits its axes over the first frames, so the picture is read after a few.
constexpr int settle_frame_count = 3;
constexpr float frames_per_second = 60.0F;
constexpr const char* glsl_version = "#version 330 core";
constexpr float color_channel_maximum = 255.0F;
constexpr float legend_background_alpha = 0.85F;

// A separate Dear ImGui and ImPlot context, so rendering never disturbs the GUI's own.
class ImGuiContextScope
{
public:
    ImGuiContextScope()
        : previous_imgui_context(ImGui::GetCurrentContext())
        , previous_implot_context(ImPlot::GetCurrentContext())
        , imgui_context(ImGui::CreateContext())
        , implot_context(ImPlot::CreateContext())
    {
        ImGui::SetCurrentContext(imgui_context);
        ImPlot::SetCurrentContext(implot_context);
    }

    ~ImGuiContextScope()
    {
        ImPlot::DestroyContext(implot_context);
        ImGui::DestroyContext(imgui_context);
        ImGui::SetCurrentContext(previous_imgui_context);
        ImPlot::SetCurrentContext(previous_implot_context);
    }

    ImGuiContextScope(const ImGuiContextScope&) = delete;
    ImGuiContextScope& operator=(const ImGuiContextScope&) = delete;
    ImGuiContextScope(ImGuiContextScope&&) = delete;
    ImGuiContextScope& operator=(ImGuiContextScope&&) = delete;

private:
    ImGuiContext* previous_imgui_context;
    ImPlotContext* previous_implot_context;
    ImGuiContext* imgui_context;
    ImPlotContext* implot_context;
};

class OpenGl3BackendScope
{
public:
    OpenGl3BackendScope()
        : is_initialized(ImGui_ImplOpenGL3_Init(glsl_version))
    {
    }

    ~OpenGl3BackendScope()
    {
        if (is_initialized)
            ImGui_ImplOpenGL3_Shutdown();
    }

    OpenGl3BackendScope(const OpenGl3BackendScope&) = delete;
    OpenGl3BackendScope& operator=(const OpenGl3BackendScope&) = delete;
    OpenGl3BackendScope(OpenGl3BackendScope&&) = delete;
    OpenGl3BackendScope& operator=(OpenGl3BackendScope&&) = delete;

    bool IsInitialized() const
    {
        return is_initialized;
    }

private:
    bool is_initialized;
};

ImVec4 ToImVec4(chart::Color color, float alpha = 1.0F)
{
    return {static_cast<float>(color.red) / color_channel_maximum,
            static_cast<float>(color.green) / color_channel_maximum,
            static_cast<float>(color.blue) / color_channel_maximum, alpha};
}

void ApplyImPlotColors(const chart::Theme& theme, const ImVec4& background)
{
    ImPlotStyle& plot_style = ImPlot::GetStyle();
    plot_style.Colors[ImPlotCol_FrameBg] = background;
    plot_style.Colors[ImPlotCol_PlotBg] = background;
    plot_style.Colors[ImPlotCol_PlotBorder] = ToImVec4(theme.axis);
    plot_style.Colors[ImPlotCol_LegendBg] = ToImVec4(theme.background, legend_background_alpha);
    plot_style.Colors[ImPlotCol_LegendBorder] = ToImVec4(theme.grid);
    plot_style.Colors[ImPlotCol_LegendText] = ToImVec4(theme.text);
    plot_style.Colors[ImPlotCol_TitleText] = ToImVec4(theme.text);
    plot_style.Colors[ImPlotCol_InlayText] = ToImVec4(theme.text);
    plot_style.Colors[ImPlotCol_AxisText] = ToImVec4(theme.muted_text);
    plot_style.Colors[ImPlotCol_AxisGrid] = ToImVec4(theme.grid);
    plot_style.Colors[ImPlotCol_AxisTick] = ToImVec4(theme.axis);
}

void ApplyImPlotSizes(float scale)
{
    ImPlotStyle& plot_style = ImPlot::GetStyle();
    for (ImVec2* padding :
         {&plot_style.PlotPadding, &plot_style.LabelPadding, &plot_style.LegendPadding, &plot_style.LegendInnerPadding,
          &plot_style.LegendSpacing, &plot_style.MajorTickLen, &plot_style.MinorTickLen})
    {
        padding->x *= scale;
        padding->y *= scale;
    }
}

void ApplyStyle(const chart::Theme& theme, float scale, bool is_transparent)
{
    const ImVec4 background = is_transparent ? ImVec4(0.0F, 0.0F, 0.0F, 0.0F) : ToImVec4(theme.background);
    ImGuiStyle& style = ImGui::GetStyle();
    ImGui::StyleColorsLight(&style);
    style.ScaleAllSizes(scale);
    style.WindowPadding = ImVec2(0.0F, 0.0F);
    style.WindowBorderSize = 0.0F;
    style.Colors[ImGuiCol_Text] = ToImVec4(theme.text);
    style.Colors[ImGuiCol_TextDisabled] = ToImVec4(theme.muted_text);
    style.Colors[ImGuiCol_WindowBg] = background;
    ApplyImPlotColors(theme, background);
    ApplyImPlotSizes(scale);

    const float font_size = theme.label_font_size * scale;
    style.FontSizeBase = font_size;
    platform::AddInterFont(font_size);
}

// Line widths and markers in pixels of the output image.
chart::Theme ScaleTheme(const chart::Theme& theme, float scale)
{
    chart::Theme scaled_theme = theme;
    scaled_theme.line_width *= scale;
    scaled_theme.marker_radius *= scale;
    return scaled_theme;
}

void DrawChartFrame(const chart::ChartSpec& spec, const chart::Theme& theme, bool fit_axes)
{
    ImGui_ImplOpenGL3_NewFrame();
    ImGui::NewFrame();
    ImGui::SetNextWindowPos(ImVec2(0.0F, 0.0F));
    ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
    constexpr ImGuiWindowFlags window_flags =
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove;
    ImGui::Begin("png_chart", nullptr, window_flags);
    views::DrawChart(spec, theme, ImVec2(-1.0F, -1.0F), fit_axes);
    ImGui::End();
    ImGui::Render();
}
}

Expected<void, std::string> RenderPng(const chart::ChartSpec& spec, const PngOptions& options,
                                      const std::filesystem::path& file_path)
{
    const auto pixel_width = static_cast<int>(std::lround(options.width * options.pixel_scale));
    const auto pixel_height = static_cast<int>(std::lround(options.height * options.pixel_scale));
    const auto opengl_context = platform::OffscreenContext::Acquire();
    if (!opengl_context)
        return Unexpected(opengl_context.error());

    const ImGuiContextScope imgui_scope;
    ImGuiIO& imgui_io = ImGui::GetIO();
    imgui_io.IniFilename = nullptr;
    imgui_io.DisplaySize = ImVec2(static_cast<float>(pixel_width), static_cast<float>(pixel_height));
    imgui_io.DeltaTime = 1.0F / frames_per_second;
    // A PNG cannot follow the page's colour scheme: the auto theme renders as its light variant.
    const chart::ThemeKind theme_kind =
        options.theme == chart::ThemeKind::Auto ? chart::ThemeKind::Publication : options.theme;
    const chart::Theme& theme = chart::GetTheme(theme_kind);
    const auto scale = static_cast<float>(options.pixel_scale);
    ApplyStyle(theme, scale, options.transparent_background);

    const OpenGl3BackendScope backend;
    if (!backend.IsInitialized())
        return Unexpected(std::string("the Dear ImGui OpenGL 3 backend could not be initialised"));
    const auto target = platform::OffscreenTarget::Create(pixel_width, pixel_height);
    if (!target)
        return Unexpected(target.error());

    const chart::Theme scaled_theme = ScaleTheme(theme, scale);
    const float background_alpha = options.transparent_background ? 0.0F : 1.0F;
    const ImVec4 clear_color = ToImVec4(theme.background, background_alpha);
    for (int frame = 0; frame < settle_frame_count; ++frame)
    {
        DrawChartFrame(spec, scaled_theme, frame < constants::chart_fit_frame_count);
        (*target)->Clear(clear_color.x, clear_color.y, clear_color.z, clear_color.w);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    }
    return platform::WritePng((*target)->ReadPixels(), pixel_width, pixel_height, options.transparent_background,
                              file_path);
}
}
