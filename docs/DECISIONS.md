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
