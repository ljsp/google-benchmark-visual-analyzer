## Code style

### Braces
- Use the Allman style. Every opening brace `{` goes on its own line, directly under the function declaration, class, namespace or control statement, at the same indentation level. The closing brace `}` also goes on its own line at that same level.
- An `if` whose body is a single one-line statement may leave out the braces.

```cpp
void LoadBenchmarkFile(const std::filesystem::path& file_path)
{
    if (!std::filesystem::exists(file_path))
        return;

    for (const auto& benchmark_run : benchmark_runs)
    {
        ProcessRun(benchmark_run);
    }
}
```

### Naming
- Functions and member functions use PascalCase: `LoadBenchmarkFile`, `ComputePercentChange`.
- Classes and structs use PascalCase: `BenchmarkRun`, `ChartSpec`.
- Variables use snake_case: `benchmark_count`, `file_path`.
- Constants follow the same snake_case rule as variables, but are always defined inside a namespace, never at global scope or as `#define`:

```cpp
namespace gbva::constants
{
constexpr double noise_threshold_percent = 5.0;
constexpr int default_image_width = 800;
}
```

### Variable names
- Give every variable an explicit name that says what it holds. The name must match how the variable is actually used; a name that suggests a different meaning is a bug to fix.
- Do not abbreviate, even when the name gets long: `benchmark_count`, not `bm_cnt`; `real_time_nanoseconds`, not `rt_ns`. The only exceptions are common names such as `i`, `j`, `k` for loop indices.
- Declare one variable per line. Never write `int width = 0, height = 0;`.

### No magic numbers
- Do not use unexplained literal values such as `1e30`, `-1e30` or `0.05`.
- For sentinel or extreme values, use `std::numeric_limits` (for example `std::numeric_limits<double>::max()`, `lowest()` or `infinity()`; note that `min()` is the smallest positive value, not the most negative).
- Give any other meaningful value a named constant, defined in a namespace as described above.

### Comments
- Prefer explicit code and variable names to comments.
- Add a comment only when it is necessary or really useful: to explain why something is done, a non-obvious constraint, a workaround, or a detail of the Google Benchmark format. Do not comment what the code already says.

### Simplicity and function size
- Keep the code simple. When a problem is too big, break it into smaller functions with clear names.
- Keep functions under 50 lines as a general rule; a longer function is a signal to split it.

## Rules

- Work one milestone at a time, in order. At the end of each: build both presets (debug and release) of every platform the machine can build, run tests, commit, then stop and report what was done and what is next. Do not start the next milestone without approval.
- Never commit third-party code or build folders; every dependency goes through `cmake/Dependencies.cmake` with a pinned tag. Pin each to its latest release at the time of M0 and write the versions in the README.
- `gbva_core` and `gbva_chart` must not include ImGui, ImPlot, GLFW, GL or Windows headers; CMake enforces it through target dependencies.
- Windows (MSVC), Linux (GCC) and macOS (Apple Clang) since M9; no operating-system API (Win32, POSIX, Cocoa) outside `src/platform/`, so other platforms can be added later.
- Tests use GoogleTest only, one test executable discovered by CTest; every bug fixed gets a test first.
- Modern C++20: RAII wrappers for GLFW, GL objects and ImGui contexts; no raw `new`/`delete`; `std::filesystem`, `std::span`, `std::string_view`; `namespace gbva`; errors returned as `Expected`, exceptions only at the parse boundary of nlohmann/json and caught there.
- Every format detail of Google Benchmark JSON is checked against the fixtures from M1, not assumed.
- When a decision is not covered here, choose the simplest option, write it in `docs/DECISIONS.md` with one line of reasoning, and mention it in the milestone report.
