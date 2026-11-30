# Google Benchmark Visual Analyzer (gbva)

Charts for [Google Benchmark](https://github.com/google/benchmark) results. `gbva` reads the JSON that
`--benchmark_out=results.json --benchmark_out_format=json` writes and draws it two ways:

- **an interactive desktop GUI** to explore runs: filter, switch metrics, compare a baseline with a new run, export;
- **a command line** that writes website-ready **SVG** files (transparent background, light and dark mode from one
  file) and PNG as a fallback, so one command regenerates every chart of a page.

It builds on Windows (MSVC), Linux (GCC) and macOS (Apple Clang), and writes the same SVG bytes on all three.

Every image below was written by `gbva batch site-charts.json` from the test fixtures in this repository.

| Scaling with a complexity fit | Before and after |
| --- | --- |
| ![CPU time of three sorting algorithms from 64 to 65536 elements, with dashed O(N log N) and O(N²) fits](docs/screenshots/scaling.svg) | ![Percent change in CPU time per benchmark between two runs](docs/screenshots/compare.svg) |
| **Throughput by block size** | **One size, horizontal bars** |
| ![Copy throughput in GiB/s of memcpy, memmove and std::copy by block size](docs/screenshots/throughput.svg) | ![CPU time of six algorithms on 4096 integers](docs/screenshots/bar.svg) |

The SVG files use the `auto` theme: they follow the reader's light or dark mode through `prefers-color-scheme`.

## Features

- **Five views.** Bar (grouped by family, by an argument or per run, with standard-deviation error bars), Scaling (time
  against an argument on log axes, with Google Benchmark's own BigO fit), Throughput/counter (bytes/s, items/s or any
  user counter), Compare (percent change per benchmark, faster, slower or within a noise threshold) and a sortable
  Table that copies as Markdown or CSV.
- **Every Google Benchmark feature** found in the fixtures: ranges, named and captured arguments, templated families,
  threads, repetitions and aggregates, complexity (BigO/RMS), counters with every flag, labels, errors and skips, and
  the bare `NaN`/`Infinity` values Google Benchmark writes.
- **Deterministic SVG**: text measured with the same font as the GUI (Inter, embedded), numbers with fixed precision,
  stable element order. Two runs write identical bytes, so charts diff cleanly in git.
- **Benchmark details and value labels**: point at a bar or at a marker of a Scaling or Counter line in the GUI to see
  its benchmark (times, throughput, counters, iterations or repetitions; baseline, contender and change in Compare),
  and write each value past its bar in the GUI, SVG and PNG (`--value-labels`, `valueLabels`). SVG files can carry the
  same details as tooltips (`--tooltips`, `tooltips`, or "Tooltips (SVG)" in the GUI's export settings); browsers show
  them when the SVG is inlined in the page, embedded with `<object>` or opened directly, but not through `<img>`.
- **Benchmark order in bar charts**: file order, by name, or by value (ascending or descending), and any benchmark
  dragged into place in the GUI's Query panel; the order is saved with the view (`--order`, `order`,
  `--benchmark-order`, `benchmarkOrder`).
- **GUI comforts**: docking layout, drag and drop, recent files, hot reload when a benchmark rewrites its JSON, dark and
  light themes, "Export view" (SVG or PNG) and "Save view to config" to turn an interactive tweak into a batch entry.

## Command line

```powershell
gbva                                   # opens the GUI
gbva results.json other.json           # opens the GUI with these files
gbva render results.json --view scaling --filter "BM_Sort.*" --x-arg 0 --metric cpu_time --aggregate median `
     --size 800x450 --theme auto --title "Sorting 8 to 1M ints" --out docs/screenshots/sort.svg
gbva render before.json after.json --view compare --threshold 3 --out charts/allocator.svg
gbva batch site-charts.json            # every chart listed in a config
```

`gbva render --help` lists every option. The output extension chooses the format: `.svg` or `.png` (`--scale 2`
for a 2× image).

### Batch config

```json
{
  "defaults": { "size": [800, 450], "theme": "auto", "background": "transparent", "textAs": "text" },
  "charts": [
    { "input": "results/sort.json", "view": "scaling", "filter": "BM_Sort.*", "xArg": 0,
      "metric": "cpu_time", "out": "docs/screenshots/sort.svg" },
    { "input": ["results/before.json", "results/after.json"], "view": "compare",
      "out": "docs/screenshots/allocator.svg" },
    { "input": "results/memcpy.json", "view": "counter", "metric": "bytes_per_second",
      "out": "docs/screenshots/memcpy.png", "scale": 2 }
  ]
}
```

Paths are relative to the config file. Each chart may set any key; `defaults` apply to every chart that does not.
An unknown key is an error, so a typo never falls back to a default silently.

| Key | Values (default first) |
| --- | --- |
| `input` | one file, or `[baseline, contender]` for `compare` |
| `out` | output file, `.svg` or `.png` |
| `view` | `bar`, `scaling`, `counter`, `compare` |
| `filter` | regular expression searched in run names |
| `metric` | `cpu_time`, `real_time`, `bytes_per_second`, `items_per_second`, or a counter name (`counter` view: `bytes_per_second`) |
| `aggregate` | `mean`, `median`, `repetitions` |
| `xArg` | argument index on the x axis, or grouping the bars (`0`) |
| `groupBy` | bars: `family`, `argument`, `none` |
| `xScale`, `yScale` | `log2` (x) / `linear` (y), `log10` |
| `style` | `counter` view: `lines`, `bars` |
| `horizontal`, `bigO`, `errorBars` | `true` or `false` |
| `valueLabels` | bars: `false`, `true` (each value written past its bar, in the axis unit) |
| `order` | bars: `file`, `name`, `value-ascending`, `value-descending` (a benchmark with several bars ranks by their mean) |
| `benchmarkOrder` | bars: list of benchmarks to put first, in this order; the others follow `order` |
| `threshold` | `compare` view: noise threshold in percent (`5`) |
| `hiddenFamilies` | list of families to leave out |
| `title`, `subtitle`, `xTitle`, `yTitle` | text; generated when absent |
| `legend` | `top-right`, `right`, `bottom`, `none` |
| `size` | `[width, height]` in pixels (`[800, 450]`) |
| `theme` | `auto`, `publication`, `light`, `dark` |
| `background` | `transparent`, `opaque` |
| `textAs` | `text`, `paths` (glyph outlines: identical without the font installed) |
| `tooltips` | SVG: `false`, `true` (the details of each bar and marker when pointed at; not through `<img>`) |
| `scale` | PNG pixels per SVG pixel (`1`) |

## GUI

Open files with **File > Open** (Ctrl+O), by dropping them on the window, or from the command line. The Query panel
edits the chart of the active tab; pointing at a bar or a marker shows the details of its benchmark. For bars, the
**Order** choice sorts the benchmarks, and the list below it shows them in chart order: drag one to move it, and
**Reset** returns to the sort. The Context panel
shows the machine and warns about debug builds of Google Benchmark and CPU scaling. For **Compare**, mark a baseline
(**B**) and a contender (**C**) in the Files panel; the first two files are used otherwise. **File > Export view** (Ctrl+E) writes the chart as SVG or PNG with the settings
at the bottom of the Query panel. Settings, recent files and the window layout are kept in `%LOCALAPPDATA%\gbva` on
Windows, `$XDG_CONFIG_HOME/gbva` (by default `~/.config/gbva`) on Linux and `~/Library/Application Support/gbva` on
macOS.

## Build, test and run

Every platform builds from `CMakePresets.json`; the dependencies download once, at the first configure, into a shared
CPM cache. VS Code with the recommended extensions (CMake Tools, clangd, C/C++ for the debugger) is optional on all
three: CMake Tools lists the presets of the current platform.

### Windows

Prerequisites: Visual Studio 2022 or 2026 (or its Build Tools) and the workload "Desktop development with C++", which
brings MSVC, CMake and Ninja; Git.

From a **Developer PowerShell for Visual Studio** (the presets use its environment instead of loading one):

```powershell
cmake --preset msvc-debug              # configure; dependencies download once into %LOCALAPPDATA%\CPM
cmake --build --preset msvc-debug      # build
ctest --preset msvc-debug              # run the tests
.\build\msvc-debug\bin\gbva.exe        # run
```

Use `msvc-release` for release builds. Add `-DGBVA_ASAN=ON -B build\msvc-debug-asan` to the configure command for
AddressSanitizer, `-DGBVA_WARNINGS_AS_ERRORS=ON` for `/WX` as in CI. In VS Code, CMake Tools picks up the presets and
loads the developer environment itself: build with Ctrl+Shift+B, debug with the configurations in
`.vscode/launch.json`, and run the tasks "run tests", "regenerate fixtures" and "render website images".

### Linux

Prerequisites: GCC 14 (GCC 13 may work but is not tested), CMake 3.24 or newer, Ninja, Git, and the headers GLFW
(X11 and Wayland) and the GTK 3 file dialog build against. On Ubuntu 24.04:

```sh
sudo apt install g++-14 cmake ninja-build git pkg-config libgtk-3-dev libx11-dev libxrandr-dev libxinerama-dev \
    libxcursor-dev libxi-dev libwayland-dev libxkbcommon-dev wayland-protocols libgl1-mesa-dev
cmake --preset linux-debug             # dependencies download once into ~/.cache/CPM
cmake --build --preset linux-debug
ctest --preset linux-debug
./build/linux-debug/bin/gbva
```

Add `-DCMAKE_CXX_COMPILER=g++-14 -DCMAKE_C_COMPILER=gcc-14` to the configure command when `g++` is an older version.
`linux-release` is the release preset; `-DGBVA_ASAN=ON` adds AddressSanitizer and LeakSanitizer, and
`-DGBVA_WARNINGS_AS_ERRORS=ON` adds `-Werror`. Without a display, the PNG test skips itself; CI runs the tests under
`xvfb-run` so that it draws with Mesa.

### macOS

Prerequisites: macOS 13.3 or newer with the Xcode command line tools (Apple Clang), CMake 3.24 or newer and Ninja,
for example from Homebrew (`brew install cmake ninja`).

```sh
cmake --preset macos-debug             # dependencies download once into ~/.cache/CPM
cmake --build --preset macos-debug
ctest --preset macos-debug
./build/macos-debug/bin/gbva
```

`macos-release` is the release preset. The build targets macOS 13.3, the first version whose C++ library can format
floating-point numbers with `std::format`.

On Linux and macOS, the "render website images" task is `./build/linux-release/bin/gbva batch site-charts.json` (or
`macos-release`) after a release build, and the debug configurations of `.vscode/launch.json` ending in "(gdb, lldb)"
use the debugger of the platform.

### Golden files

Golden SVG tests compare charts with `tests/golden/*.svg` byte for byte. After an intended change, set
`GBVA_UPDATE_GOLDEN=1`, run the tests, and review the diff of the golden files before committing.

## Test fixtures

`tests/fixtures/*.json` are real Google Benchmark outputs, committed so the tests never depend on timing. Each comes
from a program in [samples/](samples/); together they cover every feature of the JSON format the parser handles, and
`compare_before.json`/`compare_after.json` differ in known ways for the Compare view. They are generated on Windows;
to regenerate them (about 30 seconds), run the VS Code task "regenerate fixtures", or:

```powershell
cmake --preset msvc-fixtures
cmake --build --preset msvc-fixtures   # builds samples/ and rewrites tests/fixtures/*.json
```

The host name and the local path of the executable are replaced before the files are written. Regenerated fixtures
change the timings, so regenerate the golden SVGs and the README images (`gbva batch site-charts.json`) afterwards.

## Project layout

| Folder | Contents |
| --- | --- |
| `src/core` | `gbva_core`: model, JSON and run-name parsing, units, queries, comparisons; no UI |
| `src/chart` | `gbva_chart`: `ChartSpec`, builders, ticks, layout, text metrics, SVG writer; no ImGui or OpenGL |
| `src/views` | `gbva_views`: the ImPlot renderer and the run table |
| `src/platform` | `gbva_platform`: window, OpenGL, offscreen framebuffer, PNG, dialogs; the only operating-system code (Win32 and POSIX) |
| `src/cli` | `gbva_cli`: render jobs, batch config, PNG rendering |
| `src/app` | the GUI shell |
| `samples`, `tests` | fixture programs; GoogleTest suite, fixtures and golden SVGs |

The plan is in [docs/PLAN.md](docs/PLAN.md) and every choice it left open is in [docs/DECISIONS.md](docs/DECISIONS.md).

## Dependencies

All fetched at configure time through [CPM.cmake](https://github.com/cpm-cmake/CPM.cmake), pinned in
[cmake/Dependencies.cmake](cmake/Dependencies.cmake). The only third-party file in the repository is the Inter font,
in `assets/fonts/` with its licence.

| Library | Version |
| --- | --- |
| CPM.cmake | 0.43.2 |
| Dear ImGui (docking branch) | 1.93.0-docking |
| ImPlot | 1.1 |
| GLFW | 3.5.1 |
| GoogleTest | 1.18.0 |
| nlohmann/json | 3.12.0 |
| CLI11 | 2.7.2 |
| nativefiledialog-extended | 1.4.1 |
| tl-expected | 1.3.1 |
| stb (no releases) | commit `6b5799b` (2026-11-19) |
| Google Benchmark (only with `GBVA_BUILD_SAMPLES`) | 1.10.0 |
| Inter font (SIL Open Font License 1.1) | 4.1 |

## License

[MIT](LICENSE).
