# AuroraVI — C++ Foundation 0.1.0

An independent, blank C++20 / DirectX 12 / Dear ImGui / Lua 5.4 development base for GTA VI

## Build on Windows

Install Visual Studio 2022 (Desktop development with C++ workload, Windows 10/11 SDK), CMake 3.24 or newer, and an internet connection for the first configure. Open Developer PowerShell in this directory:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
.\build\Release\AuroraVI.exe
```

The first configuration downloads pinned Dear ImGui v1.91.9b and Lua 5.4.8 from their official repositories. Lua's source archive is SHA-256 verified. For an offline build, download and extract those exact sources separately and configure with `-DFETCHCONTENT_SOURCE_DIR_DEAR_IMGUI=C:/path/to/imgui -DFETCHCONTENT_SOURCE_DIR_LUA54=C:/path/to/lua-5.4.8` (the latter folder must contain `src/lua.h`).

The build copies `assets/sidebar.png` and `scripts/example.lua` beside the executable. Custom files are read relative to the executable, not the working directory. Keep backups of customized bundled assets/example scripts before rebuilding because those bundled filenames are copied again on a relink.

## Architecture

```text
src/main.cpp       Win32 window, message loop and app lifecycle
src/dx12.*         Device, swapchain, command queue, fences, textures, ImGui backends
src/dashboard.*    Original dashboard, navigation, blank workspaces and script UI
src/scripts.*      Independent per-script Lua states, callbacks, scheduler and limits
assets/            Editable transparent sidebar icon atlas
scripts/           Opt-in sample script
 tests/            Portable Lua runtime regression tests
 docs/             API, development notes, reference archive identity
```

The GPU renderer uses unmodified upstream Win32 and DX12 ImGui backends. It owns its own swapchain and command queue, single ImGui context and one frame submission owner. The initial implementation deliberately waits for GPU work before allocator reuse. This is conservative rather than optimised for a game overlay. Assets are cached until exit and the existing font is taken from Windows (Segoe UI), with the ImGui default font as fallback. No system font files are distributed.

## Experimental in-game host (0.2.0)

## Game host v0.2.4

Start with the validated Present-only path and follow [staged rendering diagnostics](docs/STARTUP_DIAGNOSTICS.md). The standalone preview remains available.

## Game host v0.2.5

Capture no longer checks the window title. Later render stages use an independent process-lifetime title probe; Present never waits for it. Re-test capture first. See staged diagnostics.
