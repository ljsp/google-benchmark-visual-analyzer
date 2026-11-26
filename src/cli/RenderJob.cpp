#include "cli/RenderJob.hpp"

#include "cli/PngRenderer.hpp"
#include "core/JsonParser.hpp"
#include "core/Paths.hpp"

#include <format>

namespace gbva::cli
{
namespace
{
Expected<std::vector<BenchmarkFile>, std::string> LoadInputs(const RenderJob& job)
{
    std::vector<BenchmarkFile> files;
    for (const std::filesystem::path& input : job.inputs)
    {
        Expected<BenchmarkFile, ParseError> file = LoadBenchmarkFile(input);
        if (!file)
            return Unexpected(std::format("{}: {}", PathToUtf8(input), file.error().message));
        files.push_back(std::move(*file));
    }
    return files;
}

Expected<chart::ChartSpec, std::string> BuildJobChart(const std::vector<BenchmarkFile>& files, const RenderJob& job)
{
    if (job.request.kind == chart::ChartKind::Compare)
        return Unexpected(std::string("the compare view is not available yet"));
    return chart::BuildChart(files.front(), job.request);
}

bool IsPngOutput(const std::filesystem::path& output_path)
{
    std::string extension = PathToUtf8(output_path.extension());
    return extension == ".png" || extension == ".PNG";
}
}

Expected<std::filesystem::path, std::string> RunRenderJob(const RenderJob& job)
{
    const auto files = LoadInputs(job);
    if (!files)
        return Unexpected(files.error());
    const auto spec = BuildJobChart(*files, job);
    if (!spec)
        return Unexpected(spec.error());

    if (IsPngOutput(job.output_path))
    {
        const PngOptions png_options{static_cast<int>(job.image_options.width),
                                     static_cast<int>(job.image_options.height), job.pixel_scale,
                                     job.image_options.theme, job.image_options.transparent_background};
        const auto rendered = RenderPng(*spec, png_options, job.output_path);
        if (!rendered)
            return Unexpected(rendered.error());
        return job.output_path;
    }
    const auto saved = chart::SaveSvg(*spec, job.image_options, job.output_path);
    if (!saved)
        return Unexpected(saved.error());
    return job.output_path;
}
}
