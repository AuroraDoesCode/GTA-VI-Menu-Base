# AuroraVI — C++ Foundation 0.3.1 (native invoker discovery preview)

An independent, blank C++20 / DirectX 12 / Dear ImGui / Lua 5.4 development preview.
The existing Rust/Menyoo-derived project is deliberately not part of this build. Keep it archived separately as a reference. No inherited gameplay features or game DLLs are included. The standalone preview and optional DXGI host are separate targets. The new optional game bridge discovers native handler candidates by identifier from the loaded image. No fixed game RVA map, simulation detour or live native calls are included; the previous 0.3.0 build remains a separate reference.

## Build on Windows

Install Visual Studio 2022 (Desktop development with C++ workload, Windows 10/11 SDK), CMake 3.24 or newer, and an internet connection for the first configure. Open Developer PowerShell in this directory:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
.\build\Release\AuroraVI.exe
```

The first configuration downloads pinned Dear ImGui v1.91.9b and Lua 5.4.8 from their official repositories. Lua's source archive is SHA-256 verified. No Rust or Cargo is used. For an offline build, download and extract those exact sources separately and configure with `-DFETCHCONTENT_SOURCE_DIR_DEAR_IMGUI=C:/path/to/imgui -DFETCHCONTENT_SOURCE_DIR_LUA54=C:/path/to/lua-5.4.8` (the latter folder must contain `src/lua.h`).

The build copies `assets/sidebar.png` and `scripts/example.lua` beside the executable. Custom files are read relative to the executable, not the working directory. Keep backups of customized bundled assets/example scripts before rebuilding because those bundled filenames are copied again on a relink.

## First run

- A right-aligned 1240 x 760 (or smaller to fit) dashboard with the purple accent, left rail, and 2x2 cards inspired by our original Lua prototype.
- F7 hides/shows the dashboard; the top-right X hides it without closing the application. The Windows close button exits the application.
- Player, Vehicles and World are blank workspaces, not simulated game functions.
- Open Lua & scripts, select `example.lua`, click Load. Test the button, checkbox, slider and sprite sheet image. Reload or Unload as required. Nothing autoloads.
- Settings toggles purple/cyan and displays the icon atlas. Replace `assets/sidebar.png` with your own 320x256 PNG (5 columns x 4 rows of 64px sprites). Restart to see the changed atlas. Missing/invalid images leave text navigation available.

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

## Validation / scope

Portable C++ runtime smoke tests passed against the container's system Lua 5.4 shared library using temporary ABI declarations, because Lua development headers and network access were unavailable. The included CMake tests use the official downloaded headers in a normal build. The Windows/DX12 application, CMake dependency download, mouse interactions and visual layout are not compiled or live-tested here. Do not replace your game's `dxgi.dll` with this executable. The game host and game bridge have their own staged validation instructions below.

See `docs/LUA_API.md`, `docs/REFERENCE.md`, and `THIRD_PARTY.md`.

## Experimental in-game host (0.2.0)

See [GAME_HOST.md](docs/GAME_HOST.md) for the optional Windows DXGI DLL build, installation, limitations and recovery instructions. The original standalone target is still available. The v0.2.5 host was confirmed by the user to render the menu and load example.lua in-game; the new v0.3.1 discovery bridge is unverified on Windows. No trainer code or RVAs were included in the 0.2.0 host.

## Game host v0.2.4

Start with the validated Present-only path and follow [staged rendering diagnostics](docs/STARTUP_DIAGNOSTICS.md). The standalone preview remains available.

## Game host v0.2.5

Capture no longer checks the window title. Later render stages use an independent process-lifetime title probe; Present never waits for it. Re-test capture first. See staged diagnostics.

## Native API 0.3.1 (discovery preview)

See [GAME_API.md](docs/GAME_API.md) for opt-in discovery and typed mock-backend tests. Default is off. Keep the v0.2.5 archive intact. The new portable C++ native tests were compiled and passed under GCC with address/undefined-behaviour sanitizers; Windows discovery, current Lua runtime regression tests and actual engine execution were not tested in this revision.

## Independent DLL v0.3.2 (preview)

See [INDEPENDENT_DLL.md](docs/INDEPENDENT_DLL.md) for the new non-proxy `AuroraVI.dll`, supported loader workflow, staged diagnostics and limitations. The old `dxgi.dll` target remains optional; do not load both together. No Windows live tests were performed for this revision.

## Independent DLL v0.3.3 (queue association preview)

See [INDEPENDENT_DLL.md](docs/INDEPENDENT_DLL.md). Same-device submissions are diagnostic only. Rendering now waits for a verified queue from a game-owned swapchain creation or ResizeBuffers1 event. Already-created swapchains may never emit either event; no forced resize or arbitrary fallback selection is used.

## Independent DLL v0.3.4 (backbuffer evidence preview)

See [INDEPENDENT_DLL.md](docs/INDEPENDENT_DLL.md). Capture mode now collects legacy backbuffer transition evidence across submitted command lists without requiring a swapchain recreation. Inferred rendering is disabled by default; explicit DXGI association remains preferred. Portable evidence tests pass; Windows integration is unverified.
