#include "TestSupport.hpp"

#include "cli/BatchConfig.hpp"
#include "cli/RenderJob.hpp"
#include "core/Paths.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstdint>

namespace gbva::tests
{
namespace
{
constexpr std::string_view plan_example_config = R"({
  "defaults": { "size": [800, 450], "theme": "auto", "background": "transparent", "textAs": "text" },
  "charts": [
    { "input": "results/sort.json", "view": "scaling", "filter": "BM_Sort.*",
      "xArg": 0, "metric": "cpu_time", "out": "docs/screenshots/sort.svg" },
    { "input": ["results/before.json", "results/after.json"], "view": "compare",
      "out": "docs/screenshots/allocator.svg" },
    { "input": "results/memcpy.json", "view": "counter", "metric": "bytes_per_second",
      "out": "docs/screenshots/memcpy.png", "scale": 2 }
  ]
})";

std::filesystem::path OutputPath(std::string_view file_name)
{
    return std::filesystem::path(GBVA_TEST_OUTPUT_DIR) / file_name;
}

cli::ChartEntry MakeEntry(std::string_view fixture_file_name, std::string out)
{
    cli::ChartEntry entry;
    entry.inputs = {PathToUtf8(FixturePath(fixture_file_name))};
    entry.out = std::move(out);
    return entry;
}

// Width and height from the IHDR chunk, which always starts at byte 16 of a PNG file.
std::pair<std::uint32_t, std::uint32_t> ReadPngSize(const std::string& png_bytes)
{
    constexpr std::size_t width_offset = 16;
    constexpr std::size_t height_offset = 20;
    constexpr std::size_t bytes_per_value = 4;
    constexpr int bits_per_byte = 8;
    const auto read_big_endian = [&png_bytes](std::size_t offset)
    {
        std::uint32_t value = 0;
        for (std::size_t i = 0; i < bytes_per_value; ++i)
        {
            value = (value << bits_per_byte) | static_cast<unsigned char>(png_bytes[offset + i]);
        }
        return value;
    };
    return {read_big_endian(width_offset), read_big_endian(height_offset)};
}

TEST(ChartEntryTest, AppliesDefaultsAndResolvesPaths)
{
    cli::ChartEntry entry;
    entry.inputs = {"results/sort.json"};
    entry.out = "charts/sort.svg";
    const auto job = cli::MakeRenderJob(entry, "C:/site");
    ASSERT_TRUE(job.has_value()) << job.error();

    EXPECT_EQ(job->inputs.front(), std::filesystem::path("C:/site") / "results/sort.json");
    EXPECT_EQ(job->request.kind, chart::ChartKind::Bar);
    EXPECT_EQ(job->request.query.metric.kind, MetricKind::CpuTime);
    EXPECT_EQ(job->image_options.width, constants::default_image_width);
    EXPECT_EQ(job->image_options.theme, chart::ThemeKind::Auto);
    EXPECT_TRUE(job->image_options.transparent_background);
    EXPECT_FALSE(job->request.options.show_value_labels);
}

TEST(ChartEntryTest, RejectsInvalidOptions)
{
    const auto check_error = [](const cli::ChartEntry& entry, std::string_view expected_text)
    {
        const auto job = cli::MakeRenderJob(entry, ".");
        ASSERT_FALSE(job.has_value());
        EXPECT_NE(job.error().find(expected_text), std::string::npos) << job.error();
    };
    cli::ChartEntry entry = MakeEntry("scaling.json", "chart.svg");
    entry.view = "pie";
    check_error(entry, "invalid view");
    check_error(MakeEntry("scaling.json", "chart.bmp"), "unsupported output");
    entry = MakeEntry("scaling.json", "chart.svg");
    entry.view = "compare";
    check_error(entry, "needs 2 input files");
    entry = MakeEntry("scaling.json", "chart.svg");
    entry.width = 1;
    check_error(entry, "size must be");
    entry = MakeEntry("scaling.json", "chart.svg");
    entry.out.reset();
    check_error(entry, "no output file");
    entry = MakeEntry("scaling.json", "chart.svg");
    entry.order = "random";
    check_error(entry, "invalid order");
}

TEST(ChartEntryTest, MergesEntriesOverDefaults)
{
    constexpr int default_width = 1200;
    cli::ChartEntry defaults;
    defaults.theme = "publication";
    defaults.width = default_width;
    cli::ChartEntry entry;
    entry.theme = "dark";
    entry.out = "a.svg";

    const cli::ChartEntry merged = cli::MergeEntries(defaults, entry);
    EXPECT_EQ(merged.theme, "dark");
    EXPECT_EQ(merged.width, default_width);
    EXPECT_EQ(merged.out, "a.svg");

    defaults.order = "name";
    defaults.benchmark_order = {"BM_A"};
    entry.benchmark_order = {"BM_B"};
    const cli::ChartEntry merged_order = cli::MergeEntries(defaults, entry);
    EXPECT_EQ(merged_order.order, "name");
    EXPECT_EQ(merged_order.benchmark_order, std::vector<std::string>{"BM_B"});
}

TEST(ChartEntryTest, ParsesImageSizes)
{
    constexpr int expected_width = 1200;
    constexpr int expected_height = 630;
    const auto size = cli::ParseImageSize("1200x630");
    ASSERT_TRUE(size.has_value());
    EXPECT_EQ(size->first, expected_width);
    EXPECT_EQ(size->second, expected_height);
    EXPECT_FALSE(cli::ParseImageSize("1200").has_value());
}

TEST(BatchConfigTest, ReadsThePlanExample)
{
    const auto config = cli::ParseBatchConfig(plan_example_config);
    ASSERT_TRUE(config.has_value()) << config.error();
    ASSERT_EQ(config->charts.size(), 3U);

    EXPECT_EQ(config->defaults.width, 800);
    EXPECT_EQ(config->defaults.background, "transparent");
    EXPECT_EQ(config->charts[0].x_argument, 0);
    EXPECT_EQ(config->charts[1].inputs.size(), 2U);
    EXPECT_EQ(config->charts[2].scale, 2.0);
}

TEST(BatchConfigTest, ReportsUnknownKeysAndWrongTypes)
{
    const auto unknown_key = cli::ParseBatchConfig(R"({"charts": [{"input": "a.json", "colour": "red"}]})");
    const auto wrong_type = cli::ParseBatchConfig(R"({"charts": [{"input": "a.json", "xArg": "zero"}]})");
    const auto not_json = cli::ParseBatchConfig("{charts");

    ASSERT_FALSE(unknown_key.has_value());
    EXPECT_NE(unknown_key.error().find("charts[0]: unknown key \"colour\""), std::string::npos);
    ASSERT_FALSE(wrong_type.has_value());
    EXPECT_NE(wrong_type.error().find("whole number"), std::string::npos);
    EXPECT_FALSE(not_json.has_value());
}

TEST(BatchConfigTest, WritesWhatItReads)
{
    const auto config = cli::ParseBatchConfig(plan_example_config);
    ASSERT_TRUE(config.has_value());
    const auto reread = cli::ParseBatchConfig(cli::WriteBatchConfig(*config));
    ASSERT_TRUE(reread.has_value()) << reread.error();

    EXPECT_EQ(reread->defaults, config->defaults);
    EXPECT_EQ(reread->charts, config->charts);
}

TEST(BatchConfigTest, ReadsAndWritesValueLabels)
{
    const auto config =
        cli::ParseBatchConfig(R"({"charts": [{"input": "a.json", "out": "a.svg", "valueLabels": true}]})");
    ASSERT_TRUE(config.has_value()) << config.error();
    ASSERT_EQ(config->charts.size(), 1U);
    EXPECT_EQ(config->charts[0].value_labels, true);

    const auto reread = cli::ParseBatchConfig(cli::WriteBatchConfig(*config));
    ASSERT_TRUE(reread.has_value()) << reread.error();
    EXPECT_EQ(reread->charts, config->charts);
    const auto job = cli::MakeRenderJob(config->charts[0], ".");
    ASSERT_TRUE(job.has_value()) << job.error();
    EXPECT_TRUE(job->request.options.show_value_labels);
}

TEST(BatchConfigTest, ReadsAndWritesTooltips)
{
    const auto config =
        cli::ParseBatchConfig(R"({"defaults": {"tooltips": true}, "charts": [{"input": "a.json", "out": "a.svg"}]})");
    ASSERT_TRUE(config.has_value()) << config.error();
    EXPECT_EQ(config->defaults.tooltips, true);

    const auto reread = cli::ParseBatchConfig(cli::WriteBatchConfig(*config));
    ASSERT_TRUE(reread.has_value()) << reread.error();
    EXPECT_EQ(reread->defaults, config->defaults);
    const auto job = cli::MakeRenderJob(cli::MergeEntries(config->defaults, config->charts[0]), ".");
    ASSERT_TRUE(job.has_value()) << job.error();
    EXPECT_TRUE(job->image_options.includes_tooltips);
    const auto default_job = cli::MakeRenderJob(config->charts[0], ".");
    ASSERT_TRUE(default_job.has_value()) << default_job.error();
    EXPECT_FALSE(default_job->image_options.includes_tooltips);
}

TEST(BatchConfigTest, ReadsAndWritesTheBenchmarkOrder)
{
    const auto config = cli::ParseBatchConfig(R"({"charts": [{"input": "a.json", "out": "a.svg",
        "order": "value-descending", "benchmarkOrder": ["BM_B", "BM_A"]}]})");
    ASSERT_TRUE(config.has_value()) << config.error();
    ASSERT_EQ(config->charts.size(), 1U);
    EXPECT_EQ(config->charts[0].order, "value-descending");
    const std::vector<std::string> listed_benchmarks = {"BM_B", "BM_A"};
    EXPECT_EQ(config->charts[0].benchmark_order, listed_benchmarks);

    const auto reread = cli::ParseBatchConfig(cli::WriteBatchConfig(*config));
    ASSERT_TRUE(reread.has_value()) << reread.error();
    EXPECT_EQ(reread->charts, config->charts);
    const auto job = cli::MakeRenderJob(config->charts[0], ".");
    ASSERT_TRUE(job.has_value()) << job.error();
    EXPECT_EQ(job->request.options.benchmark_order, chart::BenchmarkOrder::ValueDescending);
    EXPECT_EQ(job->request.options.custom_benchmark_order, listed_benchmarks);

    const auto wrong_type = cli::ParseBatchConfig(R"({"charts": [{"input": "a.json", "benchmarkOrder": 3}]})");
    EXPECT_FALSE(wrong_type.has_value());
}

TEST(BatchConfigTest, AppendsChartsToANewOrExistingFile)
{
    const std::filesystem::path config_path = OutputPath("appended-config.json");
    std::filesystem::remove(config_path);
    cli::ChartEntry defaults;
    defaults.theme = "auto";

    ASSERT_TRUE(cli::AppendChartToConfig(config_path, MakeEntry("scaling.json", "a.svg"), defaults).has_value());
    ASSERT_TRUE(cli::AppendChartToConfig(config_path, MakeEntry("counters.json", "b.svg"), defaults).has_value());
    const auto config = cli::ParseBatchConfig(ReadTextFile(config_path));
    ASSERT_TRUE(config.has_value());
    ASSERT_EQ(config->charts.size(), 2U);
    EXPECT_EQ(config->charts[1].out, "b.svg");
    EXPECT_EQ(config->defaults.theme, "auto");
}

TEST(RenderJobTest, WritesAnSvgFile)
{
    cli::ChartEntry entry = MakeEntry("scaling.json", PathToUtf8(OutputPath("render-job.svg")));
    entry.view = "scaling";
    const auto job = cli::MakeRenderJob(entry, ".");
    ASSERT_TRUE(job.has_value()) << job.error();

    const auto written = cli::RunRenderJob(*job);
    ASSERT_TRUE(written.has_value()) << written.error();
    EXPECT_TRUE(ReadTextFile(*written).starts_with("<?xml"));
}

TEST(RenderJobTest, WritesAPngOfTheRequestedPixelSize)
{
    constexpr int image_width = 400;
    constexpr int image_height = 225;
    constexpr double pixel_scale = 2.0;
    cli::ChartEntry entry = MakeEntry("counters.json", PathToUtf8(OutputPath("render-job.png")));
    entry.view = "counter";
    entry.width = image_width;
    entry.height = image_height;
    entry.scale = pixel_scale;
    const auto job = cli::MakeRenderJob(entry, ".");
    ASSERT_TRUE(job.has_value()) << job.error();

    const auto written = cli::RunRenderJob(*job);
    if (!written && written.error().find("OpenGL") != std::string::npos)
        GTEST_SKIP() << written.error();
    ASSERT_TRUE(written.has_value()) << written.error();
    const std::string png_bytes = ReadTextFile(*written);
    ASSERT_GT(png_bytes.size(), 24U);
    EXPECT_EQ(png_bytes.substr(1, 3), "PNG");
    const auto [width, height] = ReadPngSize(png_bytes);
    EXPECT_EQ(width, static_cast<std::uint32_t>(image_width * pixel_scale));
    EXPECT_EQ(height, static_cast<std::uint32_t>(image_height * pixel_scale));
}
}
}
