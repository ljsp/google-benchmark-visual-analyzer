#pragma once

#include "chart/ChartSpec.hpp"
#include "chart/Theme.hpp"
#include "core/Expected.hpp"

#include <filesystem>
#include <string>

namespace gbva::cli
{
struct PngOptions
{
    int width = 0; // in SVG pixels; the file has width * pixel_scale pixels
    int height = 0;
    double pixel_scale = 1.0;
    chart::ThemeKind theme = chart::ThemeKind::Publication;
    bool transparent_background = true;
};

// Draws the chart with ImPlot into an offscreen framebuffer and writes it as a PNG: the fallback for
// places that cannot show SVG. Uses the current OpenGL context, or a hidden window when there is none.
Expected<void, std::string> RenderPng(const chart::ChartSpec& spec, const PngOptions& options,
                                      const std::filesystem::path& file_path);
}
