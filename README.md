# AuroraVI — C++ Foundation 0.4.14

Independent C++20 / DirectX 12 / Dear ImGui / Lua 5.4 offline mod. Drop the built `AuroraVI.dll` into the supported loader’s mods folder. The defaults enable the composition renderer and validated native bridge automatically; no mode files are required. Native execution still requires a supported image and validated script callback.

## v0.4.14 — custom notifications

R107-inspired notification cards, Lua notification API and action-result feedback. See `docs/NOTIFICATIONS.md`.

## v0.4.13 — keyboard focus and visual polish

- Click Aurora to focus it and type in search, stat and coordinate fields. F7 or Close hides the menu and returns focus to the game if Aurora owns it. Alt-Tab does not take focus back.
- Normal Win32 keyboard and text messages are forwarded to ImGui; mouse and wheel routing remain unchanged except for accepting focus on either the game or Aurora.
- Aligned masthead, breadcrumb and footer edges; inset rounded border; subtle glow on logo and navigation icons.
- Native ABI and Lua features unchanged. Windows input routing requires live validation.

## v0.4.12 — R107-inspired dashboard and mouse wheel

The dashboard now uses a compact icon rail, centered AuroraVI branding, purple gradient background, two-level Player and Vehicles navigation, side-by-side panels on wider windows, numeric steppers, a dedicated Diagnostics page, and alphabetic vehicle catalog filters. Existing gameplay operations and Lua APIs are preserved. The mouse wheel is forwarded to ImGui in composition mode only when the menu is visible, the game is foreground, and the cursor is over the menu. The non-activating overlay keeps game focus; the wheel hook is removed when the menu is hidden.

Source cleanup: page drawing is split into named methods, hand-written C++ sources and headers use consistent formatting, and `.clang-format` defines the project style. Generated catalogs and license files are preserved. See [code layout](docs/CODE_LAYOUT.md).

Validation: 13 portable C++ suites passed after formatting. A headless Dear ImGui 1.91.9b harness rendered 180 frames across eight pages, sub-tabs, three window sizes and ready/unavailable states, without submitting native requests. A simulated wheel event scrolled the vehicle catalog 195 pixels. The harness used stub graphics and game services; Windows compilation, real mouse-hook delivery, visual fidelity and live gameplay/Lua regression tests remain unverified.

## v0.4.11 — Player and weapons preview

Player / Weapons adds a requested infinite-clip (no reload) toggle, refill current weapon, individual Basic/Gunslinger/Heavy/Stealth collections and a button requesting all four. This is not an exhaustive weapon grant: collection overlap, replacement behaviour and actual inventory are unverified. Clip setting is refreshed at most twice per second for the sampled local character only; disable it before changing characters or unloading. Player / Abilities adds seatbelt apply/reset and heading adjustment on foot. All five new anchors are individually validated against the supported build and optional faults disable their related controls. Lua receives typed equivalents. The gradient and border changes are inspired by earlier AuroraUI Lua previews, not an exact recreation of the latest source. Police/NPC ignore and stamina were deferred because reference semantics conflict. Windows build, Lua integration, UI visuals and live native behaviour are untested. See [Player extras](docs/PLAYER_EXTRAS.md).

## v0.4.10 — Filename-independent module discovery

The native bridge now enumerates loaded modules and selects a unique x64 PE image with the supported build timestamp and at least 64 MiB of image size, regardless of filename. Logs large candidate images, sizes and timestamps. Missing or ambiguous matches disable natives, not the UI. Existing anchor validation and callback checks remain unchanged. Manually mapped images absent from the loader module list are not supported by this change; new game builds require separate validation.

## v0.4.9 — Flexible host detection

The independent DLL no longer requires the process executable to be called `darner.exe`. It waits for a visible, non-minimized window owned by its own process whose title contains `Americas |` (case-insensitive). Native discovery still prefers recognized mapped game modules and uses the current process main module as its fallback, irrespective of filename. PE validation, build timestamp, reference RVA and script-context checks are unchanged. Unsupported native builds remain disabled. The optional legacy DXGI proxy is unchanged. No new gameplay or UI features; the v0.4.8 Stats page and automatic defaults are retained.

## v0.4.8 — Story stats preview

New Stats navigation page, searchable reference stat names, live three-part scope lookup, explicit integer/float/bool editing, compare-before-write and readback. Experimental; offline story mode only. See [Stats editor](docs/STATS_EDITOR.md). Existing player, vehicle, Lua and renderer behaviour is unchanged.

## v0.4.7 — Player and vehicle utility

New Player Abilities tab: one-shot ragdoll permission, health percentage and session-only position bookmark in Teleport. Vehicles: new Utility tab with selected door controls (indices 0–5), engine-only health restoration (1000 native units), dirt level and existing engine/lights. Performance offers explicit power/top-speed reset requests. Spawner action is above the model catalog and manual key input is collapsible. UI includes compact bordered controls, purple panels and pink/white/blue branding inspired by AuroraUI Lua; UI branding now reads VI / IMGUI RENDER; the underlying DirectComposition host is unchanged. All new native calls are reference-derived, queued on the existing script callback, and unverified in live Darner. Optional handler matches/faults disable only the related controls. Ragdoll and vehicle changes are one-shot, not automatically restored; use the opposite action before leaving the entity or starting a mission. Session bookmark is not persisted. See API docs for typed Lua additions.

## v0.4.6 — Spawn ground placement

Newly created vehicles now default to a post-creation ground placement phase. After task completion and model verification, the streaming request and strong task handle are released. On the next eligible script callback, the vehicle is revalidated, unfrozen with `FREEZE_ENTITY_POSITION(false)`, and passed to `SET_VEHICLE_ON_GROUND_PROPERLY`. False returns retry at most four times within two seconds. Automatic seating waits for an accepted ground placement; a timeout does not create another vehicle. Disable the new land-vehicle checkbox for watercraft, aircraft, trains or other special models. Lua accepts an optional third boolean (default true) for ground placement. Existing settings and UI refresh are preserved. Native return acceptance is not a physical contact readback. Windows build and in-game behaviour remain untested.

## v0.4.5 — Dashboard refresh

Player now has Controls, Teleport and Diagnostics sub-tabs, with health and wanted-level cards. Vehicles has Spawner, Maintenance and Performance sub-tabs, with live speed/model cards, model search and separate action feedback. Existing native requests and Lua API are unchanged. Custom player switches display the reported/requested state rather than inventing vehicle toggle readback. The existing fixed dashboard size, composition input region, F7 hotkey and automatic startup are unchanged. Long sections remain scrollable.

Verification: dashboard compiled and rendered in a headless Dear ImGui 1.91.9b harness with stub graphics/runtime and a fake GamePort, across 1920x1080, 1280x720 and 640x360, ready and unavailable states, all main pages and sub-tabs. Eight portable C++ regression suites passed. Windows build and live interaction remain untested.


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

## Independent DLL v0.3.5 (frame-generation compatibility preview)

The `composition` mode is an opt-in, menu-only Windows DirectComposition path, using an independent DX12 queue, swapchain and transparent non-activating window. It avoids rendering into Streamline's generated frames, preserves the native modes, and does not install graphics hooks. Set `AuroraVI/dll_mode.txt` to `composition` and `game_mode.txt` to `off`, restart the host and press F7 while its window is active. See [INDEPENDENT_DLL.md](docs/INDEPENDENT_DLL.md) for scope and limitations. Native `menu` mode now emits periodic callback/render-path diagnostics. Windows build and live frame-generation compatibility are unverified.

## v0.4.0 — Native read-only preview

The independently loaded composition host is retained from v0.3.5 (user-confirmed visible with frame generation on). Composition mode now provides local Lua and an optional read-only game callback. For offline story-mode testing only, use `dll_mode.txt = composition` and `game_mode.txt = native-readonly`. Use `discover` for scan-only diagnostics and `off` for no native calls. See [NATIVE_PREVIEW.md](docs/NATIVE_PREVIEW.md). No game binaries are included.

## v0.4.1 — Player and Lua preview

See [PLAYER_API.md](docs/PLAYER_API.md) for the opt-in `native-player` mode, new Player page, Lua functions and caveats. Existing `native-readonly` mode remains available. The v0.4.0 section above describes the prior baseline.

## v0.4.2 — Preventive Never Wanted

Never Wanted uses the validated wanted-cap getter/setter rather than repeating clear calls. See [PLAYER_API.md](docs/PLAYER_API.md) for ownership, restoration and live-test limitations. Menyoo Never Wanted clears positive stars; its separate Heat Shield changes witness flags. ViceHook uses a zero wanted cap. Aurora does not patch crime-report handlers or NPC flags.

## v0.4.3 — Vehicle spawner and modifier preview

Set `game_mode.txt` to `native-vehicle` with `dll_mode.txt` still `composition`. Includes 327 searchable reference model keys, live vehicle diagnostics, repair/handling/protection controls, typed Lua API, and experimental asynchronous creation with a pinned task. Read [VEHICLE_API.md](docs/VEHICLE_API.md) for setup, source comparison, test sequence and caveats. This is a source-only preview; Windows build and live vehicle execution are not yet verified. The known-working player modes remain available.

## v0.4.4 — Automatic startup

Copy `AuroraVI.dll` and its optional `AuroraVI/assets` and `AuroraVI/scripts` data to the supported Darner mods folder. Remove old `dll_mode.txt`, `game_mode.txt` and `allow_inferred_queue.txt` overrides for the normal defaults. Composition and `native-vehicle` now start automatically; actions still require user requests and valid script-context samples. Optional diagnostic overrides remain supported. Read [AUTOMATIC_STARTUP.md](docs/AUTOMATIC_STARTUP.md). Portable startup configuration and seven existing C++ regression suites passed; Windows build and live startup are untested for this revision.
