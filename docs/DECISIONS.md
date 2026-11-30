# Decisions

Choices not covered by [PLAN.md](PLAN.md), one line of reasoning each.

## M0

- **CLAUDE.md stays in `docs/`, imported by a root `CLAUDE.md`** (`@docs/CLAUDE.md`): Claude Code reads the root file for the whole repository, and the rules keep a single copy.
- **`cmake/CPM.cmake` is a bootstrapper**, not the CPM source: it downloads the pinned CPM release (checked by SHA256) into the source cache, so no third-party code is committed.
- **Every planned dependency is pinned at M0** but declared `EXCLUDE_FROM_ALL`, so only the libraries a target links are compiled; Google Benchmark is fetched only with `GBVA_BUILD_SAMPLES=ON`.
- **stb is pinned to a commit** through a hashed archive URL, because it publishes no release tags.
- **One static `imgui` target** holds Dear ImGui, ImPlot, both backends and both demo files; the plan allows this and one target is simpler.
- **GoogleTest without GoogleMock** (`BUILD_GMOCK OFF`): nothing needs mocks yet; switch it on when a test does.
- **Executables go to `build/<preset>/bin/`**, so launch configurations and tasks use fixed paths.
- **`.gitattributes` forces LF line endings**, so golden SVG files compare byte for byte on every machine.
- **`gbva.exe` uses the console subsystem**: the same executable is the CLI, which must print to the terminal.
- **`GBVA_ASAN` removes `/RTC1`** from the Debug flags and applies `/fsanitize=address` to every target, because MSVC rejects `/RTC` with ASan and mixing sanitized and unsanitized STL code.
- **`GBVA_WARNINGS_AS_ERRORS` adds `/WX`** to project targets only; CI turns it on in M8.
- **Teardown in `main.cpp` uses a small `ScopeGuard`** per initialisation step, plus a `unique_ptr` for the window; the reusable RAII `Window` class arrives with `src/platform/` in M3.
- **The window is 1280 x 800 pixels on every monitor**; ImGui styles and fonts are scaled by the monitor's content scale so text stays readable on high-DPI screens.
- **The "regenerate fixtures" VS Code task is deferred to M1**, where the plan makes it a deliverable together with the sample programs.

## M1

- **Five sample programs, one fixture each** (`arguments`, `scaling`, `repetitions`, `counters`, `edge_cases`): one file per topic keeps each fixture small and its purpose obvious.
- **A third preset, `msvc-fixtures`** (release, `GBVA_BUILD_SAMPLES=ON`), whose build preset targets `gbva_fixtures`: the samples never slow down the daily presets.
- **Fixtures are generated from Release builds** with `--benchmark_min_time=0.1s`, so `library_build_type` is `release` and a full regeneration takes about 30 seconds.
- **`host_name` becomes `fixture-host` and `executable` keeps only the file name** before a fixture is written: the files are committed and should not expose the machine name or the local user path.
- **The compiler is added as custom context** (`--benchmark_context=compiler=...`), because real files often carry custom string keys in `context`.
- **`edge_cases.json` deliberately contains a bare `Infinity`** (an inverted rate counter of zero): Google Benchmark writes non-finite values this way, which is not valid JSON, so the M2 parser must handle it.
- **Sample functions keep the `BM_` prefix**, allowed by `samples/.clang-tidy`, so fixture names look like real-world output.
- **`FixtureCoverageTest` searches the raw fixture text** for each feature, since the files are not always valid JSON.

### Google Benchmark v1.10.0 format, as seen in the fixtures (differs from or adds to PLAN.md)

- Run-name order is `args / min_time / min_warmup_time / iterations / repeats / process_time / manual_time|real_time / threads`: the real name is `BM_A/8/real_time/threads:4`, not `BM_A/8/threads:4/real_time` as in the plan's name parser list.
- Run names can contain non-numeric segments from `BENCHMARK_CAPTURE` (`BM_StringEquals/short_text`).
- `name` is `run_name` plus `_<aggregate_name>` for aggregates (`..._mean`, `BM_StdSort_BigO`); BigO and RMS entries drop the arguments from `run_name`.
- Aggregate entries have no `repetition_index`, and their `iterations` is the repetition count; in `cv` entries times and counters are fractions, not times or rates.
- BigO entries have `cpu_coefficient`, `real_coefficient`, `big_o` (`N`, `NlgN`, `N^2`, `lgN`, `f(N)` for a lambda) and `time_unit`, but no `iterations` or times; RMS entries have only `rms` and no `time_unit`.
- A plain skip is `skipped` + `skip_message`; an error is `error_occurred` + `error_message`; both still have `iterations: 0` and zero times.
- On Windows the context omits `cpu_scaling_enabled` and `aslr_enabled`, and `load_avg` is an empty array; it adds `library_version` and `json_schema_version`.
- Numbers are written in scientific notation (`9.31e+01`); counters appear in alphabetical order.

## M2

- **The model extends the plan's sketch** with what the fixtures showed: `real_time_ratio`/`cpu_time_ratio` for percentage aggregates (cv), BigO coefficients, `rms_ratio`, `error_occurred` next to `skipped`, name modifiers, and custom context entries.
- **`Argument::value` is optional**: a `BENCHMARK_CAPTURE` segment such as `short_text` is an argument without a number.
- **Bare `NaN`/`Infinity` tokens are quoted before parsing** and read back as non-finite doubles, so one such counter never rejects the file; queries leave non-finite values out of charts.
- **Two exception boundaries**: `ParseJson` catches nlohmann/json exceptions, and the name filter catches `std::regex_error`, because `std::regex` has no non-throwing way to report an invalid pattern.
- **A run with no name or an unknown time unit is skipped with a warning**; only text that is not a Google Benchmark JSON object at all is an error.
- **Mean and Median fall back to the iteration run** when an instance has no aggregates, so every file shows something with the default query; skipped runs, BigO/RMS entries and other aggregates are never selected.
- **Byte rates use binary prefixes (KiB/s, MiB/s, GiB/s)**, matching Google Benchmark, which counts `bytes_per_second` in base 1024.
- **Paths are converted to and from UTF-8 explicitly** (`core/Paths.hpp`), because `path::string()` throws on Windows for characters outside the ANSI code page.
- **`bugprone-exception-escape` and `performance-enum-size` are disabled** in `.clang-tidy`: they flag every plain struct holding a `std::string` and every small enum.

## M3

- **Inter 4.1 Regular is committed in `assets/fonts/` with its OFL licence**, as the plan's layout shows, and compiled into the executable at build time (`cmake/EmbedFile.cmake`): the GUI, PNG and SVG use the same bytes and no font file is needed at runtime. It is the only third-party file in the repository, and it is an asset, not code.
- **The run table is built in `gbva_core` (`RunTable`)** and only drawn by `gbva_views`, so its columns, sorting, Markdown and CSV are unit tested. Markdown copies the displayed values; CSV copies raw numbers, with times in nanoseconds.
- **The table filter is a plain string with comma-separated include and `-exclude` terms** instead of `ImGuiTextFilter`, which ImGui 1.93 makes impossible to copy or move (its item type is only forward-declared).
- **`imgui_stdlib` is part of the `imgui` target**, so text fields bind to `std::string`.
- **`GlfwSession` is reference counted**, so the GUI window and the offscreen PNG renderer (M6) can both use GLFW.
- **CLI11 parses the command line from M3 on** (positional files open in the GUI); `ensure_utf8` gives UTF-8 arguments on Windows, and `CLI11_PARSE` catches CLI11's parse exceptions, a third exception boundary.
- **Native file dialogs run between frames**, since they block.

## M4

- **`ChartSpec` keeps x as the category or independent axis and y as the value axis**; `horizontal_bars` only swaps how they are drawn, so builders never special-case orientation.
- **Values are divided into their display unit by the builder** (µs, GiB/s, M items/s), chosen from the largest selected value; axes carry the unit, and both renderers print plain numbers.
- **Grouped bars share one layout function** (`ComputeBarSlot`), used by the ImPlot renderer and later the SVG writer.
- **Series are keyed by the run name without the plotted argument**, so runs that differ only in that argument form one line or one bar group; categories of argument-grouped bars sort numerically.
- **BigO fit curves are evaluated from Google Benchmark's own coefficient** with its log base 2 (`lgN`, `NlgN`), drawn dashed in the series colour; a `f(N)` lambda cannot be evaluated and gets no curve.
- **Error bars come from the `stddev` aggregate** of the same instance when the mean or median is shown.
- **A single series hides the legend**; the subtitle is generated from the context ("Release build, 20 CPUs, mean of 5 repetitions").
- **ImPlot has no log2 scale**: log2 axes use a custom transform with ticks at powers of two from `chart/Ticks`, written in M4 instead of M5 for that reason.
- **Each chart tab keeps its own request** (Bar, Scaling, Counter), edited by the Query panel; the axes refit when the built chart changes.
- **Colours are Okabe-Ito**, colour-blind-safe, reordered and lightened for the dark theme.

## M5

- **Text is measured with stb_truetype in CSS pixels per em** (`ScaleForMappingEmToPixels`), with kerning, so the layout matches how browsers size `font-size`; the same font supplies glyph outlines for `--text-as paths`.
- **SVG colours live in CSS classes, not custom properties**: `fill="var(...)"` attributes are not supported everywhere, and classes let the `auto` theme override every colour in one `prefers-color-scheme: dark` block.
- **Every class is prefixed `gbva-` and ids carry a hash of the chart**, so several charts inlined in one page neither restyle the page nor share clip-path ids.
- **Coordinates are printed with two decimals, trailing zeros removed**, and elements are always written in the same order: output is byte-identical between runs and builds (the golden tests pass in Debug and Release).
- **Linear value axes always include zero**; log axes widen to the enclosing powers; long category labels rotate by 45 degrees when they do not fit their slot.
- **A series colour role (palette, faster, slower, unchanged)** was added to `ChartSpec` now so the compare chart of M7 needs no format change.
- **"Open last export" uses `ShellExecuteW`** in `src/platform/Shell.cpp`; Win32 calls stay in `src/platform/`.
- **Verified in Chrome (headless) in light and dark mode.** Edge is not installed on the development machine, and headless Firefox hung on the test page, so neither could be checked automatically.
- **The GUI's native save dialog needs a manual check**: during automated runs driven by synthetic input (SendKeys and mouse_event on a French keyboard layout) its file name field filled with stray `/` characters; the cause was not established.

## M6

- **One `ChartEntry` structure for the command line and the batch config**: `gbva render` flags and each JSON entry fill the same optional fields, and `MakeRenderJob` validates both the same way; batch `defaults` merge under each entry.
- **Unknown or mistyped config keys are errors** naming the chart (`charts[2]: unknown key "colour"`), so a typo never silently falls back to a default.
- **Paths in a batch config are relative to the config file**, not to the working directory.
- **The config is read and written with `nlohmann::ordered_json`**, so "Save view to config" keeps the user's key order; it writes the view's input relative to the config and an `out` of `images/<file>-<view>.svg` to edit.
- **PNG rendering uses its own Dear ImGui and ImPlot contexts** on the current OpenGL context (the GUI's) or on a hidden GLFW window (command line), so exporting never disturbs the GUI; the framebuffer is `size × scale` pixels and the PNG has exactly that size.
- **Framebuffer functions are loaded with `glfwGetProcAddress`** in `src/platform/OffscreenTarget.cpp`, because ImGui's bundled loader has no framebuffer objects and opengl32.dll exports only OpenGL 1.1; still no glad.
- **Transparent PNGs are un-premultiplied** before encoding, since OpenGL blending into a transparent target premultiplies colours.
- **The `auto` theme renders PNGs with the publication theme**: an image file cannot follow the page's colour scheme.
- **PNGs are encoded in memory (`stbi_write_png_to_func`) and written with `std::ofstream`**, so non-ASCII paths work without stb's own Windows path handling.
- **The PNG test skips, rather than fails, when no OpenGL 3.3 context exists**, as on CI runners without a GPU.
- **`gbva.exe` sets the console output code page to UTF-8** (`src/platform/Shell.cpp`) so messages with µs or non-ASCII paths print correctly.
- **`site-charts.json` at the repository root** renders the README images from the fixtures into `docs/screenshots/`.

## M7

- **Before/after fixtures come from one sample compiled twice** (`GBVA_SAMPLE_VARIANT=0/1`) with known differences: half the work (faster), twice the work (slower), the same work (unchanged), three quarters of the work for a family, and one benchmark in each file only. They were generated without regenerating the other fixtures, so the reviewed golden SVGs stay valid.
- **Runs are matched by name**, aggregate suffix included, so a mean is compared with a mean; runs found in only one file are listed in the subtitle rather than dropped silently.
- **Percent change is (contender − baseline) / baseline**; times are better when lower, throughput and counters when higher; a change within the threshold (default 5%) is "unchanged".
- **The compare chart is horizontal bars sharing one slot per benchmark** (`bars_share_slot`), coloured by the faster, slower and unchanged roles of the theme; the command line and the GUI default to horizontal bars and a bottom legend.
- **Tests compare CPU time**: in the fixtures, the real time of the unchanged benchmark moved by 5.8%, an example of why CPU time is the default metric.
- **The GUI compares the files marked B (baseline) and C (contender)** in the Files panel, the first two files by default.

## M8

- **Hot reload polls modification times twice a second** for every open file; a file that changed but cannot be parsed (a benchmark still writing it) keeps its old data until the next change. The table filter survives a reload.
- **Settings live in `%LOCALAPPDATA%\gbva`**: `imgui.ini` (layout) and `gbva.ini` (recent files, GUI theme), so they no longer depend on the folder gbva starts from. `gbva.ini` is a small INI parsed in `gbva_core` (unit tested); unknown lines are ignored.
- **The GUI theme (View menu) switches Dear ImGui, ImPlot and the chart palette together**, dark or light; exported files keep their own theme setting.
- **`site-charts.json` lists SVG charts only**: hosted CI runners have no OpenGL 3.3 driver, so a PNG entry would fail `gbva batch` there. The PNG path stays covered by its test, which skips without OpenGL.
- **CI checks that `docs/screenshots` is exactly what `gbva batch` writes** (`git diff --exit-code`), so the README cannot show stale images. The output was verified byte-identical between a VS 2026 Debug build and a VS 2022 Release build.
- **CI builds the `msvc-release` preset with `/WX`** on `windows-latest` with the MSVC environment from `ilammy/msvc-dev-cmd`, caching `%LOCALAPPDATA%\CPM`; actions are pinned to their latest major versions (checkout v7, cache v6, upload-artifact v7). The workflow has not run yet: the repository has no remote.

## After v1: bar details and value labels

- **Pointing at a bar shows its benchmark in a tooltip** (GUI only): the run name, the charted metric with its standard deviation, the other times, throughput and counters, the iterations or the aggregate and its repetition count, threads and label. A compare bar shows the baseline and contender values, the change and the result. The builders write these details into each `Point`, so `gbva_views` needs no access to the runs.
- **A bar is hovered anywhere in its slot**, along the whole value axis, so short bars are as easy to point at as long ones; a faint band marks the slot. Category charts hide ImPlot's pointer coordinates, which mean nothing on a category axis.
- **SVG files have no tooltips**: a `<title>` per bar would grow every file for a feature most pages never show. Superseded: they became an option, off by default (see "tooltips in SVG files" below).
- **Value labels are off by default** (`valueLabels`, `--value-labels`, a "Value labels" checkbox) for bar, counter-bar and compare charts, so existing charts and golden files are unchanged. Line charts have none.
- **A label is the number in the axis unit, without the unit** ("12.3" under an axis in µs), to stay short beside narrow bars; compare labels are signed ("+12.3", "-4.56"). It is placed past the error bar when there is one, beyond the end of a negative bar.
- **Both renderers make room for the labels on the value axis** with one function, `AddValueLabelRoom`: the SVG layout computes it from the measured plot size (a second pass), and the ImPlot renderer sets the value axis on the two fitted frames after a change, using the plot length measured on the frame before.
- **Labels are not thinned when they overlap**: a dense chart (dozens of narrow bars) shows overlapping labels; horizontal bars, a filter or a family selection make them readable.
- **Markers of Scaling and Counter lines show the same tooltip**: the marker nearest to the pointer, within 0.8 font size in pixels, gets a ring and its run's details; distances are measured in pixels, so log axes behave like linear ones. Fitted complexity curves have no markers and no tooltip. Line charts keep ImPlot's pointer coordinates, which read values off a continuous axis.

## M9

- **Four new presets, `linux-debug`/`linux-release` (`gcc`/`g++`) and `macos-debug`/`macos-release` (`clang`/`clang++`, Apple Clang)**, sharing a hidden `unix-base` with Ninja and a CPM cache in `~/.cache/CPM`; each appears only on its own host system, like the MSVC ones.
- **The macOS presets target macOS 13.3**: Apple's libc++ formats floating-point numbers with `std::format` only from that version.
- **GCC and Clang get `-Wall -Wextra -Wpedantic -Wshadow`**, the counterpart of `/W4`, which also warns about shadowed names; `GBVA_WARNINGS_AS_ERRORS` adds `-Werror`, and `GBVA_ASAN` adds `-fsanitize=address`.
- **`-ffp-contract=off` on project targets**: Clang fuses multiplications and additions on ARM by default, which rounds differently from MSVC and would move coordinates in the golden SVGs.
- **`ParseNumber` checks a plain decimal syntax before converting**, then uses `std::from_chars` where the library has it (`__cpp_lib_to_chars`) and a stream in the classic locale elsewhere (Apple's libc++); `std::strtod` would follow a locale that the GTK file dialog can switch to a decimal comma. Both paths are tested on every platform. As a result, a captured argument such as `nan` or `inf` is text, no longer a non-finite number.
- **`Shell.cpp` became `ShellWindows.cpp` and `ShellPosix.cpp`**, chosen by CMake. On Linux and macOS, settings go to `$XDG_CONFIG_HOME/gbva` (or `~/.config/gbva`) and `~/Library/Application Support/gbva`; "Open last export" starts `xdg-open` or `open` with `posix_spawnp`, never through a shell, and a detached thread waits for it, since `xdg-open` can last as long as the program it opens.
- **OpenGL 3.3 core hints live in `HintOpenGl33CoreContext`** (GlfwSession), used by the window and the offscreen context; it adds the forward-compatible flag that macOS requires for a core profile. `GL_SILENCE_DEPRECATION` is defined on macOS for every target that includes OpenGL, as macOS marks every GL function deprecated.
- **`APIENTRY` falls back to nothing** in `OffscreenTarget.cpp` when gl.h does not define it: OpenGL functions use the default calling convention outside Windows.
- **The offscreen context's error says "no OpenGL context" when GLFW cannot start at all**, as on a machine without a display, so the PNG test skips there as it does on Windows runners.
- **LeakSanitizer ignores two stacks inside the GL driver** (`tests/lsan.supp`, passed through `LSAN_OPTIONS` to every test when `GBVA_ASAN` is on outside MSVC): Mesa keeps a few allocations after GLFW terminates, and the driver is unloaded by then, so only GLFW's and Dear ImGui's calling functions can be named.
- **Verified on Linux in WSL (Ubuntu 24.04, GCC 14.2)**: both presets, release with `-Werror`, the whole suite with the same golden SVGs, the PNG test drawing through WSLg, AddressSanitizer and LeakSanitizer, the GUI opening with its settings in `~/.config/gbva`, and `gbva batch` writing README images byte-identical to the Windows ones.
- **macOS could not be built on the development machine**: every source was compiled with Clang 21 and libc++ (Emscripten's, `-fsyntax-only`, the project's warning flags), which found a shadowed member GCC missed; the build, tests and image check run in the `macos-15` CI job.
- **CI runs three jobs**: Windows as before, `ubuntu-24.04` with GCC 14 and the tests under `xvfb-run` (so the PNG test draws with Mesa), and `macos-15` (ARM) with Ninja from Homebrew; the two new jobs also check that `gbva batch` writes exactly the committed images. Runner images are pinned rather than `-latest`, so a new image never changes the compiler silently.
- **Fixtures are still generated on Windows only** (`msvc-fixtures`): the tests read the committed files, so no other platform needs to write them.
- **VS Code's CMake tasks keep their MSVC presets**, since VS Code cannot vary a contributed task's settings per platform; "run tests" has Linux and macOS commands, two `cppdbg` launch configurations use gdb or lldb, and the README gives the batch command for Linux and macOS.

## After v1: benchmark order in bar charts

- **The benchmarks of a bar chart are its categories, or its series when bars are grouped by argument**: grouped by argument, the categories stay the argument values in numeric order, and reordering moves each benchmark's bars inside every group and its legend entry.
- **A sort and a custom order work together**: `order` sorts the benchmarks (`file`, the default, so existing charts and golden files do not change; `name`; `value-ascending`; `value-descending`), and `benchmarkOrder` lists benchmarks that come first, in that order. A sort follows the data when a file is reloaded or `gbva batch` runs again; listed names absent from the chart are ignored.
- **A benchmark with several bars ranks by their mean value**, so it has one place whatever the grouping; ties keep the file order.
- **Names sort with their numbers compared by value** (`BM_A/64` before `BM_A/256`), because run names end in arguments and text order would put 1024 before 64.
- **Colours stay with the benchmarks**: a series keeps the palette colour of its file order wherever it moves.
- **In the GUI, the Query panel lists the chart's benchmarks in drawing order; dragging one writes the whole list as the custom order.** Choosing a sort, or another grouping, clears the custom order so the change shows at once; **Reset** clears it too. "Save view to config" writes both keys.
- **A dragged benchmark moves towards the pointer's position, compared with its own row**, not by the drag distance as in the Dear ImGui demo: with the distance, a list that moves under the pointer (as it did when a line appeared above it) kept the benchmark moving to the end. The move is applied after the list is drawn, so no name appears twice in one frame.
- **The Compare view keeps its own order** (the baseline's, then benchmarks only in the contender); this change covers the Bar view and the Counter view drawn as bars, which share the bar builder.
- **Verified in the Linux GUI (WSLg)**: dragging `BM_StdSort` two rows down moved it two rows in the list and the chart, and choosing "Value, descending" cleared the custom order and sorted the families.

## After v1: tooltips in SVG files

- **Tooltips are an option, off by default** (`tooltips`, `--tooltips`, "Tooltips (SVG)" in the export settings, written into a new config's defaults by "Save view to config"), so files stay as small as before unless asked, and the existing golden files and README images are unchanged. PNG files ignore it.
- **A tooltip is the browser's own: a `<title>` inside a transparent shape**, which needs no script, works wherever SVG is interactive (inlined, `<object>`, opened directly), and names the shape for screen readers. Through `<img>`, browsers show no tooltip at all, as for any interaction.
- **The text is the GUI's**: the benchmark name, then one `name: value` line per detail. Line breaks are written as `&#10;`, so each element stays on one line of the file and diffs cleanly.
- **The shapes follow the GUI's hovering**: one rectangle over each bar's whole slot along the value axis (short bars are as easy to point at as long ones), and one disk of 0.8 label font size around each marker; fitted complexity curves get none. The GUI's hover opacity and marker distance moved to `chart/Theme.hpp`, so both use the same values.
- **A CSS `:hover` rule shades the hovered area** with the text colour at the GUI's opacity, so the pointed bar is marked as in the GUI; with the `auto` theme, the colour follows the page's light or dark mode.
- **The areas are drawn above the bars, lines and value labels, and below the axes and the legend**, clipped to the plot, so the legend stays readable and never shows a tooltip.
- **Verified in Chrome (headless, through the DevTools protocol)**: pointing 600 pixels away from the shortest bar, inside its slot, hit that bar's area; its title held the details on separate lines; hovering set the area's opacity to 0.12 and shaded the slot in the screenshot. The native tooltip box itself cannot be captured in a screenshot.
