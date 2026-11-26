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
