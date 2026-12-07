# Working on AuroraVI

## Main source files

- `src/dashboard.cpp` and `dashboard.hpp`: visual theme, shared widgets, navigation shell and individual page methods (`draw_player`, `draw_vehicles`, `draw_stats`, etc.). UI reads snapshots and submits explicit typed requests; it must not call the engine directly.
- `src/independent.cpp`: independent DLL startup, window matching, composition lifecycle, wheel routing and optional legacy graphics capture. Composition mode owns its input and rendering thread.
- `src/wheel_input.hpp`: portable wheel-delta accumulator, normalization and menu hit testing. The Win32 callback supplies only the delta; ImGui receives the event before `NewFrame`.
- `src/dx12.cpp`: DirectX 12 resources, swapchain, ImGui frame and rendering.
- `src/game_bridge.cpp`: image discovery, native validation and script-callback integration. Preserve native ABI and build checks when refactoring.
- `src/natives/`: typed argument packing, validation and native action helpers.
- `src/scripts.cpp`: Lua runtime and typed game API.
- `src/vehicle_catalog.hpp`, `src/stat_catalog.hpp`: reference-derived data.
- `tests/`: portable tests, including `wheel_tests.cpp`.

## Style

Use the checked-in `.clang-format` (four spaces, 110-column limit, attached braces, named functions, no include reordering). Keep UI helpers rendering-only. Use comments to explain ownership, ABI, thread and state invariants rather than narrating obvious statements. Avoid changing native signatures or callback behavior during formatting-only work.

## Build

```powershell
cmake -S . -B build-independent -G "Visual Studio 17 2022" -A x64 -DAURORA_BUILD_GAME_PROXY=OFF
cmake --build build-independent --config Release
```

The DLL is in `build-independent/independent/Release/`. Use the copied optional AuroraVI assets and scripts beside the DLL.

## Live smoke test

Open F7 in game, scroll the vehicle catalog and a long page using the wheel, drag scrollbars, hide the menu and confirm normal game scrolling, Alt-Tab and reopen. Check Player, Vehicles, Stats and Lua pages with validated native samples. Existing settings and actions should behave as in 0.4.11.
