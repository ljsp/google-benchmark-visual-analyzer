# Google Benchmark Visual Analyzer (gbva)

Loads [Google Benchmark](https://github.com/google/benchmark) JSON output and draws it as charts: an interactive
desktop GUI for exploration, and a command line that writes website-ready SVG files (transparent background) with PNG
as a fallback. See [docs/PLAN.md](docs/PLAN.md) for the full plan.

**Status:** milestone M0 (project scaffold). The executable opens a window with the Dear ImGui and ImPlot demos.

## Prerequisites

- Windows with Visual Studio 2022 or 2026 (or its Build Tools), workload "Desktop development with C++",
  which brings MSVC, CMake and Ninja
- Git
- VS Code with the recommended extensions (CMake Tools, clangd, C/C++ for the debugger), optional

## Build, test and run

From a **Developer PowerShell for Visual Studio** (the presets use the developer environment instead of loading it):

```powershell
cmake --preset msvc-debug              # configure; dependencies download once into %LOCALAPPDATA%\CPM
cmake --build --preset msvc-debug      # build
ctest --preset msvc-debug              # run the tests
.\build\msvc-debug\bin\gbva.exe        # run
```

Use `msvc-release` instead of `msvc-debug` for a release build. Add `-DGBVA_ASAN=ON` to the configure command
(with a separate `-B build\msvc-debug-asan` folder) to build with AddressSanitizer.

In VS Code, CMake Tools picks up the presets and loads the developer environment itself: select a preset, then
build with `Ctrl+Shift+B` and debug with the configurations in `.vscode/launch.json`.

## Dependencies

All fetched at configure time through [CPM.cmake](https://github.com/cpm-cmake/CPM.cmake), pinned in
[cmake/Dependencies.cmake](cmake/Dependencies.cmake). Nothing third-party is committed.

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

## License

[MIT](LICENSE).
