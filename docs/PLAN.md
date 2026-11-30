# Google Benchmark Visual Analyzer — Project Plan

Nov 26, 2026 · Lucas

## Goal and scope

GBVA is one C++ executable for Windows that loads Google Benchmark JSON output and draws it as charts. Its two front-ends share the same chart descriptions: an interactive desktop GUI, and a command line mode that writes website-ready SVG files with a transparent background, with PNG as a fallback.

- **Primary use case:** vector images for a website. One command regenerates every SVG from the JSON files, at a fixed size, theme and font, with a transparent background and no UI chrome.
- **Secondary use case:** interactive exploration. Open or drag in files, filter benchmarks, switch metrics, compare a baseline run with a new run, then export the current view as SVG or PNG.
- **Platform:** Windows with MSVC only for now. Keep the code portable (no Win32 calls outside one small platform file) so Linux and macOS can be added later without a rewrite.
- **Non-goals for v1:** running the benchmarks itself, a web (Emscripten) build, a history database.

## Tech stack and dependencies

C++20 with MSVC, CMake 3.24 or newer with Ninja, and every dependency pulled at configure time through CPM.cmake (a thin FetchContent wrapper), pinned to a release tag in one file, `cmake/Dependencies.cmake`. Nothing third-party is committed to the repository. The project is MIT-licensed, which is compatible with every library below.

| Library | Role | Notes |
| --- | --- | --- |
| Dear ImGui (docking branch) | UI, docking layout, tables | Has no CMakeLists: build it as a static target `imgui` from its sources plus the GLFW and OpenGL3 backends |
| ImPlot | Interactive charts in the GUI, and PNG export | Built into the same static target or its own `implot` target |
| GLFW | Window, GL context, drag and drop | A hidden window gives the GL context for PNG export |
| OpenGL 3.3 core | GUI rendering, offscreen framebuffer for PNG | The ImGui OpenGL3 backend ships its own loader, so no glad is needed |
| stb_truetype | Text measurement for SVG layout, optional glyph outlines | Same font file as the GUI, so labels are laid out with real metrics |
| stb_image_write | Write PNG files | Single header, one `.cpp` holds the implementation define |
| nlohmann/json | Parse benchmark JSON and the batch config | Header-only |
| CLI11 | Command line parsing | Header-only |
| nativefiledialog-extended | Native open/save dialogs | GUI only |
| GoogleTest | Unit tests and golden-file tests | Set `gtest_force_shared_crt ON` so it uses the same MSVC runtime as the project |
| Google Benchmark | Builds the sample benchmarks that generate test fixtures | Optional, behind `GBVA_BUILD_SAMPLES`; set `BENCHMARK_ENABLE_TESTING OFF` so it does not fetch its own GoogleTest copy |
| An OFL font (e.g. Inter) | Identical text in GUI, PNG and SVG | Loaded from `assets/fonts/`, its licence file next to it |

Use `std::format` instead of {fmt}; MSVC supports it in C++20 mode from Visual Studio 2022 onward. vcpkg in manifest mode is an acceptable alternative to CPM, but pick one and do not mix them.

## Repository layout and architecture

The code splits into five libraries so that parsing and chart layout never depend on a window: `gbva_core` (model, parsing, queries), `gbva_chart` (backend-neutral `ChartSpec`, layout, SVG writer; no ImGui, no OpenGL), `gbva_views` (draws a `ChartSpec` with ImPlot, plus the GUI-only table), `gbva_platform` (GLFW, GL, offscreen target, PNG) and the `gbva` executable that wires the GUI and CLI.

```mermaid
flowchart LR
    json["JSON files<br/>--benchmark_out, 1 or 2 files"] --> core["gbva_core<br/>parse, name parsing, units<br/>Query, Compare"]
    core --> chart["gbva_chart (ChartSpec)<br/>series, axes, ticks, layout<br/>no ImGui, no OpenGL"]
    chart --> svg["SVG writer (chart/)<br/>text as text or as paths<br/>no GPU, no window"]
    chart --> implot["ImPlot renderer (views/)<br/>same ChartSpec, same theme colours"]
    svg --> svgfiles["SVG files<br/>transparent, for the website"]
    implot --> png["PNG files<br/>offscreen FBO, fallback"]
    implot --> gui["GUI window<br/>interactive exploration"]
```

Arrows show data flow: each chart is described once as a `ChartSpec`, then either written as SVG with no GPU or window involved, or drawn by ImPlot into the GUI window or into an offscreen framebuffer for PNG. The GUI's export button uses the same SVG writer as the command line.

```text
google-benchmark-visual-analyzer/
├─ CMakeLists.txt              # top level: options, subdirectories
├─ CMakePresets.json           # msvc-debug / msvc-release
├─ cmake/
│  ├─ CPM.cmake
│  ├─ Dependencies.cmake       # every pinned dependency, one place
│  ├─ ImGuiTarget.cmake        # builds imgui + implot + backends
│  └─ CompilerWarnings.cmake
├─ .vscode/                    # settings, extensions, tasks, launch
├─ .clang-format  .clang-tidy  .gitignore  .editorconfig  LICENSE (MIT)
├─ assets/fonts/               # OFL font(s) + licence
├─ src/
│  ├─ core/                    # gbva_core: pure C++, unit tested
│  │  ├─ Model.hpp             # BenchmarkFile, BenchmarkRun, Context
│  │  ├─ JsonParser.hpp/.cpp
│  │  ├─ NameParser.hpp/.cpp   # "BM_Sort/1024/threads:4" -> family + args
│  │  ├─ Units.hpp/.cpp        # ns/us/ms/s, bytes/s, auto-scaling
│  │  ├─ Query.hpp/.cpp        # filter, group-by, metric selection
│  │  └─ Compare.hpp/.cpp      # baseline vs contender deltas
│  ├─ chart/                   # gbva_chart: pure C++, unit tested
│  │  ├─ ChartSpec.hpp         # axes, series, labels, legend, colours
│  │  ├─ Builders.hpp/.cpp     # Query -> ChartSpec: Bar, Scaling, Counter, Compare
│  │  ├─ Ticks.hpp/.cpp        # nice linear and log ticks
│  │  ├─ TextMetrics.hpp/.cpp  # stb_truetype measurement
│  │  ├─ Layout.hpp/.cpp       # plot area, legend, margins from text sizes
│  │  ├─ SvgWriter.hpp/.cpp
│  │  └─ Theme.hpp/.cpp        # dark, light, publication, auto
│  ├─ views/                   # gbva_views: ImPlot only
│  │  ├─ ImPlotRenderer.cpp    # ChartSpec -> ImPlot calls
│  │  └─ TableView.cpp         # GUI-only sortable table
│  ├─ platform/                # gbva_platform
│  │  ├─ Window.hpp/.cpp       # GLFW + GL context + ImGui init/shutdown
│  │  ├─ OffscreenTarget.hpp/.cpp  # FBO of W x H
│  │  └─ PngWriter.hpp/.cpp    # glReadPixels + flip + stb
│  ├─ app/                     # GUI shell: docking, panels, file watching
│  ├─ cli/                     # render + batch commands
│  └─ main.cpp                 # no args -> GUI, subcommand -> CLI
├─ samples/                    # Google Benchmark programs that make fixtures
├─ tests/
│  ├─ fixtures/*.json          # real outputs, generated in M1, committed
│  ├─ golden/*.svg             # expected SVG output, reviewed by hand
│  └─ *.cpp                    # GoogleTest
└─ docs/screenshots/           # images produced by the batch config
```

## Input format and data model

v1 reads only the JSON format, produced with `--benchmark_out=results.json --benchmark_out_format=json` (or `--benchmark_format=json` to stdout). CSV is deprecated upstream and console output is not machine-readable, so both stay out of scope.

**What the parser must handle** (confirmed against real fixtures, never from memory):

- `context`: date, host_name, executable, num_cpus, mhz_per_cpu, cpu_scaling_enabled, caches[], load_avg, library_build_type. Show a warning badge when the build type is `debug` or CPU scaling is enabled.
- `benchmarks[]`, one entry per run: name, run_name, family_index, per_family_instance_index, run_type (`iteration` or `aggregate`), repetitions, repetition_index, threads, iterations, real_time, cpu_time, time_unit.
- Aggregates: `aggregate_name` (mean, median, stddev, cv, or user-defined) and `aggregate_unit` (`time` or `percentage`).
- Complexity: the `_BigO` entry (coefficients plus a `big_o` string such as `N^2`) and the `_RMS` entry.
- Optional fields: bytes_per_second, items_per_second, label, and any user counter as an extra numeric key. Treat every unknown numeric key as a counter.
- Skipped runs: `error_occurred` + `error_message` in the JSON reporter; newer versions also distinguish a plain skip with a message. Handle both, and never let one broken run fail the whole file.

**Name parsing.** `run_name` holds the family and arguments: `BM_Sort/1024`, `BM_Copy/64/8`, `BM_Map/size:64/load:0.5`, `BM_Foo<int>/8`, plus suffixes such as `threads:4`, `real_time`, `min_time:…`, `repeats:…`. Split on `/` outside template angle brackets; each segment is a positional or named argument or a known modifier. This is what lets the scaling chart put any argument on the x axis.

**Model** (in `gbva_core`, no UI types):

```cpp
namespace gbva
{
enum class RunType
{
    Iteration,
    Aggregate
};

struct Argument
{
    std::string name;                         // empty for a positional argument
    double value = 0.0;
    std::string raw_text;
};

struct BenchmarkRun
{
    std::string name;
    std::string run_name;
    std::string family;                       // e.g. "BM_Sort"
    std::vector<Argument> arguments;
    int thread_count = 1;
    RunType run_type = RunType::Iteration;
    std::string aggregate_name;               // "mean", "median", "stddev", "cv", "BigO", "RMS"
    int repetition_index = 0;
    std::int64_t iteration_count = 0;
    double real_time_nanoseconds = 0.0;       // normalised to nanoseconds at parse time
    double cpu_time_nanoseconds = 0.0;
    std::optional<double> bytes_per_second;
    std::optional<double> items_per_second;
    std::map<std::string, double> counters;
    std::string label;
    std::string big_o_notation;
    bool skipped = false;
    std::string skip_message;
};

struct BenchmarkFile
{
    std::filesystem::path source_path;
    Context context;
    std::vector<BenchmarkRun> runs;
    std::vector<std::string> warnings;        // parse problems, shown in the UI
};

Expected<BenchmarkFile, ParseError> ParseJson(std::string_view json_text);
}
```

`Expected` is an alias because the project is C++20 and `std::expected` is C++23: declare `template<class Value, class Error> using Expected = tl::expected<Value, Error>;` in `gbva_core` (tl-expected is header-only, add it to the dependency file) and switch the alias to `std::expected` if the project moves to C++23.

## Features and views

Five views cover what people actually publish about benchmarks. The four chart views are built as a `ChartSpec` from a `Query` (which runs, which metric, how grouped) and `ViewOptions` (theme, size, labels), so the GUI, the SVG and the PNG show the same chart.

| View | What it shows | Typical screenshot |
| --- | --- | --- |
| Bar | One bar per benchmark instance, grouped by family or by an argument; horizontal or vertical; real or CPU time; error bars from stddev when repetitions exist | "std::sort vs pdqsort vs radix at N = 1M" |
| Scaling | Time against one chosen argument, one line per family, log2 x axis and log y axis optional; overlays the BigO fit curve when present | "How each container scales from 8 to 1M elements" |
| Throughput / counter | items/s, bytes/s or any user counter on the y axis, as bars or lines | "GB/s of memcpy variants by block size" |
| Compare | Two files, baseline vs contender, matched by run name; percent change bars coloured faster or slower, with a noise threshold (default 5%) | "Before and after the allocator change" |
| Table | Sortable, filterable ImGui table of every field; copy as Markdown or CSV | GUI only, no SVG; exports Markdown or CSV for a blog post or a PR |

**GUI shell around the views**

- Docking layout: file list, query panel, view tabs, context panel (machine info and warnings), log.
- Open files by dialog, by drag and drop onto the window, or from the command line; keep a recent-files list in an `.ini` beside ImGui's own.
- Query panel: regex filter on names, family checkboxes, group-by argument, x-axis argument, metric picker (real, cpu, throughput, counters), aggregate picker (raw repetitions, mean, median), time unit (auto or fixed).
- Hot reload: poll the file's modification time and re-parse on change, so re-running a benchmark refreshes the chart.
- Chart titles, axis labels and legend position are editable in the GUI and saved into the view's config, so an interactive tweak can become a reproducible CLI render.
- Themes: dark (default GUI), light, and a publication theme tuned for the website (larger fonts, thicker lines, colour-blind-safe palette, transparent background by default in SVG). An `auto` theme for SVG embeds a `prefers-color-scheme` style block, so one file follows the website's light or dark mode.

## SVG and PNG export

SVG is the primary output: plain C++ code lays the chart out and writes vector markup, with no GPU, window or screen capture involved, so files are small, sharp at any zoom, transparent by default and byte-identical between runs. PNG stays as a fallback, drawn by ImPlot into an offscreen framebuffer.

**Command line** (format taken from the output extension)

```powershell
gbva render results.json --view scaling --filter "BM_Sort.*" --x-arg 0 --metric cpu_time --aggregate median --size 800x450 --theme auto --title "Sorting 8 to 1M ints" --out docs\screenshots\sort.svg

# every image for the website, from one config
gbva batch site-charts.json
```

```json
{
  "defaults": { "size": [800, 450], "theme": "auto", "background": "transparent", "textAs": "text" },
  "charts": [
    { "input": "results/sort.json", "view": "scaling", "filter": "BM_Sort.*",
      "xArg": 0, "metric": "cpu_time", "out": "docs/screenshots/sort.svg" },
    { "input": ["results/before.json", "results/after.json"], "view": "compare",
      "out": "docs/screenshots/allocator.svg" },
    { "input": "results/memcpy.json", "view": "counter", "metric": "bytes_per_second",
      "out": "docs/screenshots/memcpy.png", "scale": 2 }
  ]
}
```

**ChartSpec** (in `gbva_chart`, the contract between builders and both renderers)

```cpp
namespace gbva::chart
{
enum class AxisScale
{
    Linear,
    Log2,
    Log10
};

struct Axis
{
    std::string title;
    std::string unit;                         // drives tick labels: ns/us/ms, K/M, GB/s
    AxisScale scale = AxisScale::Linear;
    std::vector<std::string> categories;      // non-empty means a categorical axis (bar charts)
    std::optional<double> minimum;
    std::optional<double> maximum;
};

struct Point
{
    double x = 0.0;
    double y = 0.0;
    std::optional<double> error_low;
    std::optional<double> error_high;
};

enum class SeriesKind
{
    Bars,
    Line,
    LineWithMarkers
};

struct Series
{
    std::string name;
    SeriesKind kind = SeriesKind::Line;
    std::vector<Point> points;
    int color_index = 0;
};

enum class LegendPosition
{
    None,
    TopRight,
    Right,
    Bottom
};

struct ChartSpec
{
    std::string title;
    std::string subtitle;                     // e.g. "Release, 16 CPUs, median of 10"
    Axis x_axis;
    Axis y_axis;
    std::vector<Series> series;
    bool horizontal_bars = false;
    LegendPosition legend_position = LegendPosition::TopRight;
};
}
```

**SVG writer steps**

1. Measure every label with stb_truetype, using the same font file and size as the output.
2. Lay out: margins from the widest tick label and the title, legend placement, then the plot rectangle.
3. Ticks: 1-2-5 "nice numbers" on linear axes, powers of 2 or 10 on log axes, labels formatted with the axis unit.
4. Write `<svg viewBox="0 0 W H" width height>` with `<title>` and `<desc>` for accessibility, a `<style>` block holding the colours as CSS custom properties (plus a `prefers-color-scheme: dark` override for the `auto` theme), then groups for grid, axes, series (`<rect>` bars, `<polyline>` lines, `<circle>` markers, `<path>` error bars), labels and legend. No background rectangle when transparent.
5. Text is `<text>` with `font-family="Inter, 'Segoe UI', sans-serif"` by default; `--text-as paths` converts glyphs to `<path>` from stb_truetype outlines, so the image looks identical even where the font is not installed.
6. Escape XML in every name (`BM_Foo<int>` contains `<`), print numbers with fixed precision through `std::format`, keep element order stable: the output diffs cleanly in git and works as a golden test file.

**PNG fallback.** A hidden GLFW window provides the GL context; an RGBA8 framebuffer of `size × scale` pixels; the font loaded at `size × scale`; one undecorated ImGui window running the ImPlot renderer for 2 or 3 frames so auto-fit settles; then `glReadPixels`, a vertical flip and `stbi_write_png` with alpha kept.

**From the GUI.** "Export view" opens a save dialog and writes SVG or PNG from the current view; "Save view to config" appends the view as an entry of the batch file; "Open in browser" previews the SVG with `ShellExecuteW`, the one Win32 call, kept in `platform/`.

## VS Code setup

The build is driven entirely by `CMakePresets.json`, so VS Code (CMake Tools), a Developer PowerShell and CI all build the same way; the `.vscode/` folder only adds editor comfort.

**Prerequisites:** Visual Studio 2022 or its Build Tools with the "Desktop development with C++" workload (it brings MSVC, CMake and Ninja), Git, and VS Code.

**`.vscode/extensions.json` recommendations**

- `ms-vscode.cmake-tools` — configure, build and test from presets; its test explorer lists each GoogleTest case found by `gtest_discover_tests`.
- `llvm-vs-code-extensions.vscode-clangd` — code intelligence and clang-tidy from `compile_commands.json` (it understands MSVC command lines).
- `ms-vscode.cpptools` — debugger only (`cppvsdbg`); set `"C_Cpp.intelliSenseEngine": "disabled"` so it does not fight clangd.

**Presets** (configure, build and test presets for each):

| Preset | Generator | Compiler | Use |
| --- | --- | --- | --- |
| `msvc-debug` | Ninja | MSVC `cl`, x64 | Daily work; AddressSanitizer through the `GBVA_ASAN` option |
| `msvc-release` | Ninja | MSVC `cl`, x64 | Images for the website, release builds |

Both presets use `"architecture": {"value": "x64", "strategy": "external"}` so CMake Tools loads the Visual Studio developer environment for Ninja by itself. They set `CMAKE_EXPORT_COMPILE_COMMANDS=ON`, `CMAKE_CXX_STANDARD=20`, the dynamic runtime (`MultiThreaded$<$<CONFIG:Debug>:Debug>DLL`, matching `gtest_force_shared_crt`), and a shared `CPM_SOURCE_CACHE` under `%LOCALAPPDATA%` so dependencies download once.

**`tasks.json`**: build (default), run tests (`ctest --preset msvc-debug --output-on-failure`), regenerate fixtures (build and run `samples/`), render website images (`gbva batch site-charts.json`).

**`launch.json`** (all `cppvsdbg`): "GUI with sample fixture" (`gbva tests/fixtures/scaling.json`), "CLI render" (`gbva render … --out build/tmp.svg`), "Unit tests" (the GoogleTest binary with `--gtest_break_on_failure`).

**Quality tools**: `.clang-format` with `BreakBeforeBraces: Allman`, 4-space indent and 120 columns. `.clang-tidy` with `bugprone-*`, `modernize-*`, `performance-*` and `readability-*` minus the noisy ones, configured to enforce the code style in `CLAUDE.md`: `readability-identifier-naming` (`FunctionCase`, `ClassCase`, `StructCase`: `CamelCase`; `VariableCase`, `ConstantCase`: `lower_case`), `readability-isolate-declaration`, `readability-magic-numbers` and `readability-function-size` with `LineThreshold: 50`. MSVC flags `/W4 /permissive- /utf-8 /Zc:__cplusplus`, plus `/WX` in CI, on project targets only, never on third-party targets. `/utf-8` matters: unit labels such as "µs" are in the source.

## Milestones

Nine milestones, done strictly in order, each ending with a building tree, passing tests and one commit; the first website-ready SVG arrives at M5, so the main goal is reached early and the rest is polish.

| # | Milestone | Deliverable | Done when |
| --- | --- | --- | --- |
| M0 | Scaffold | Repo layout, MIT `LICENSE`, CMake + MSVC presets, CPM dependencies, `.vscode/`, clang-format/tidy, README stub, one GoogleTest smoke test, an empty window showing the ImGui and ImPlot demo windows | Fresh clone configures and builds with `msvc-debug` and `msvc-release`; `ctest` passes; the window opens |
| M1 | Sample data | `samples/` Google Benchmark programs covering: plain, one range, two ranges, named args, threads, repetitions with aggregates, complexity (BigO/RMS), user counters, bytes/items per second, a skip with error; a task that writes their JSON into `tests/fixtures/` | Fixtures committed; each feature above appears in at least one file |
| M2 | Core | Model, JSON parser, name parser, unit normalisation, `Query` (filter, group, metric) | GoogleTest suite passes on every fixture; `gbva_core` links without ImGui or GL |
| M3 | GUI shell | Docking layout, open dialog, drag and drop, file list, Table view, context panel with warnings | Any fixture opens and its runs appear in the sortable table |
| M4 | Charts | `ChartSpec`, builders for Bar, Scaling (with BigO overlay) and Throughput/counter, ImPlot renderer, query panel wired to them | Every fixture can be shown in at least one chart; log axes and real/CPU toggle work |
| M5 | SVG export | Ticks, text metrics, layout, SVG writer, publication and `auto` themes, text as text or paths, "Export view" in the GUI | SVG opens correctly in Edge, Chrome and Firefox, background transparent, golden-file tests pass, two runs give byte-identical files |
| M6 | CLI and PNG | `gbva render` and `gbva batch` with the JSON config; "Save view to config"; offscreen PNG fallback | `gbva batch` regenerates every image; PNG has the exact requested pixel size with no window chrome |
| M7 | Compare | Two-file matching, percent change, threshold, Compare view in GUI, SVG and CLI | Before/after fixtures show the expected faster and slower entries |
| M8 | Polish and CI | Hot reload, recent files, dark/light GUI themes, README with generated SVGs, GitHub Actions on `windows-latest` running the tests and `gbva batch`, images uploaded as artifacts | CI green; README images come from `gbva batch` |

Later, outside v1: Linux and macOS presets, an Emscripten build for interactive charts embedded in the website, history of runs over commits; they are planned in "After v1" below.

## After v1

Three milestones take up the points left outside v1, in the order listed above, under the same rules: one at a time, each ending with every preset the machine can build, passing tests and one commit. Linux and macOS come first because the web build relies on the same portability work.

| # | Milestone | Deliverable | Done when |
| --- | --- | --- | --- |
| M9 | Linux and macOS | `linux-debug`/`linux-release` (GCC) and `macos-debug`/`macos-release` (AppleClang) presets; GCC and Clang flags in `CompilerWarnings.cmake`, AddressSanitizer for them; a POSIX `Shell` beside the Windows one in `src/platform/`; OpenGL context hints and GL calling conventions that work on every platform; CI jobs on Ubuntu and macOS; README build instructions per platform | Both Linux presets build with no warnings and pass every test, golden SVGs included; `gbva batch` writes README images byte-identical to the Windows ones; the GUI opens on Linux; the macOS CI job is green |
| M10 | Web build | `wasm-release` preset (Emscripten), the libraries built without GLFW-from-source, nfd or PNG export on the web; a `gbva_web` module that draws one chart with the same ImPlot renderer into a canvas; `web/gbva-embed.js`, which turns `<canvas data-gbva='{…}'>` into an interactive chart; a demo page; a CI job uploading the web files | `gbva_tests` passes under Node with the same golden SVGs; the demo page shows the README charts with hover details, zoom and pan, following the page's light or dark mode |
| M11 | History | Fixtures of one benchmark at four "commits"; `History` in `gbva_core`; a `history` view in the GUI, SVG and CLI that plots each benchmark across files in commit order | The history fixtures show the expected trend in the GUI, a golden SVG and a README image written by `gbva batch` |

**M9, Linux and macOS.** Only `src/platform/` changes behaviour per platform: `Shell.cpp` becomes `ShellWindows.cpp` and `ShellPosix.cpp`, picked by CMake. On Linux and macOS, settings live in `$XDG_CONFIG_HOME/gbva` (or `~/.config/gbva`) and `~/Library/Application Support/gbva`, a file opens with `xdg-open` or `open`, and the console needs no code page. The OpenGL 3.3 core hints move to one function, which adds the forward-compatible flag macOS requires. GLFW builds both its X11 and Wayland backends on Linux, and nfd uses GTK 3. Floating-point contraction is turned off (`-ffp-contract=off`) so that fused multiply-adds on ARM never change a coordinate of a golden SVG, and number parsing falls back to a classic-locale stream where the standard library has no floating-point `std::from_chars` (Apple's libc++). CI runs the tests under `xvfb-run` on Ubuntu, so the PNG test draws with Mesa instead of skipping, and runs `gbva batch` and the screenshot check on both new jobs.

**M10, Web build.** Emscripten builds `gbva_core`, `gbva_chart`, `gbva_views`, the config parsing of `gbva_cli` and Dear ImGui/ImPlot against Emscripten's own GLFW and WebGL 2; the desktop executable, nfd, the offscreen PNG path and the GLFW sources are not built. `gbva_web` is a modularised module, one instance per canvas: the page's script fetches the input files into the module's memory file system, then passes the chart as a JSON object with the batch config keys, so a chart from `site-charts.json` moves into a page by copying its entry. The chart fills the canvas at the device pixel ratio, with a transparent background, the theme of `prefers-color-scheme` (switching live), and the GUI's hover details, zoom, pan and double-click refit. Tests run under Node with direct file system access, so the golden SVGs prove the web build lays charts out exactly as the desktop.

**M11, History.** A history is a list of Google Benchmark files, one per commit, in commit order: the order given, or for a folder its files sorted by their `date` context. Each file is labelled by the `commit` entry of its context (`--benchmark_context=commit=$(git rev-parse --short HEAD)`), else by its file name. The chart has the labels on a categorical x axis and one line with markers per benchmark; the hover details add the commit, the date and the change from the previous commit, classified with the noise threshold of the Compare view. The GUI's History tab uses every open file in the Files panel order.

## Testing and acceptance criteria

All logic worth testing lives in `gbva_core` and `gbva_chart`, so it is covered by fast GoogleTest suites on real fixtures; because the SVG writer is plain C++ with deterministic output, even the final images are tested as text.

- **Setup:** one `gbva_tests` executable linking `GTest::gtest_main`, registered with `gtest_discover_tests` so CTest and the VS Code test explorer list every case. Fixture paths come from a compile definition (`GBVA_FIXTURE_DIR`), never from the working directory.
- **Parser tests:** a `TEST_P` over every fixture file, asserting counts of runs, aggregates, counters, the BigO string and the skipped run's message. Malformed and truncated JSON must return an error, never crash.
- **Name parser tests:** a `TEST_P` table with at least `BM_A`, `BM_A/8`, `BM_A/8/64`, `BM_A/size:8`, `BM_A<std::vector<int>>/8`, `BM_A/8/threads:4/real_time`, `BM_A/8/min_time:0.500`, `BM_A_BigO`, `BM_A_RMS`.
- **Units, ticks and compare tests:** every time unit to ns, auto-unit choice at the boundaries, nice tick values on linear and log axes, percent change sign and threshold.
- **Golden SVG tests:** render each chart kind from a fixture and compare with `tests/golden/*.svg`. A `GBVA_UPDATE_GOLDEN=1` environment variable rewrites them; any change to a golden file is reviewed in the diff before committing.
- **PNG smoke test:** `gbva render` to a `.png` in the build folder; passes when the file exists with the requested size.
- **AddressSanitizer:** the `msvc-debug` preset with `GBVA_ASAN=ON` runs the whole suite under `/fsanitize=address` at least once per milestone.

**v1 is done when** a fresh clone on Windows builds with one preset, all tests pass, `gbva batch site-charts.json` writes every website SVG, the GUI can open, explore, compare and export, and the README shows images produced by the tool itself.

**Decisions from your answers** (applied throughout this plan)

| Question | Your answer | Decision |
| --- | --- | --- |
| Development OS | Only Windows for now | MSVC presets only; no Win32 outside `src/platform/` |
| Website image style | SVG, transparent background | SVG is the primary output, transparent by default, `auto` theme follows the site's light or dark mode; PNG kept as a fallback |
| Licence | Any | MIT: short, and the same as Dear ImGui and ImPlot |
| Existing benchmark files | No, not yet | Fixtures come from the M1 sample programs; real files can be added later |
| Test framework | GoogleTest | GoogleTest replaces Catch2 everywhere |
