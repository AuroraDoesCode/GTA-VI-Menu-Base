# AuroraVI 0.2.4 — experimental local game graphics host

The independent C++ foundation now has two host targets. The existing standalone preview is retained. The optional Windows x64 DXGI proxy renders the same dashboard using the game's D3D12 graphics queue, with no game memory access, trainer functionality, RVAs, or original Rust menu code. Use only in an authorized offline/local game environment. No anti-cheat or protection bypass is provided.

## Build

From an x64 Visual Studio 2022 C++ environment (MSVC, Windows SDK, MASM, CMake):

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Outputs: `build/Release/AuroraVI.exe` (preview), `build/game/Release/dxgi.dll` and `build/game/Release/AuroraVI/` (local game host assets/scripts). You can turn off the proxy with `-DAURORA_BUILD_GAME_PROXY=OFF`.

Close the game completely. Back up an existing local dxgi.dll and any existing AuroraVI data first; don't overwrite the system DXGI DLL. Copy the new local DLL and AuroraVI directory beside darner.exe. Don't combine this build with the old proxy or other local DXGI wrappers. Start the game in a compatible SDR graphics mode, with frame generation disabled for initial tests. F7 toggles the menu. The menu starts hidden. Click widgets using the software cursor. Game input is not intercepted, and wheel events are not captured by this first host; scrollbar dragging is available. Game cursor recentering may interfere with clicks. Use the standalone executable for the full normal Win32 input experience. The new host's log is `AuroraVI/aurora_graphics.log`.

## What the code does

- Forwards factory exports to system DXGI loaded by an absolute system path, and forwards the other known reference DXGI export names using x64 ABI-preserving assembly thunks. Missing optional exports return E_NOTIMPL; export ordinals and unusual Windows builds have not been validated.
- Enables the optional renderer only for darner.exe. Observes factory swapchain creation and captures a direct D3D12 queue for HWND-backed swapchains. The reference archive's loader was consulted for interface method slot and export names, not copied. Other executables are forwarded without overlay hooks.
- Tracks known swapchain aliases; one active swapchain identity and one Present owner update the UI. Secondary calls are forwarded. The initial host requires foreground HWND and SDR RGBA8/BGRA8 UNORM swapchains. Non-HWND, unsupported formats and test/nonblocking presents are skipped.
- Renders directly on the current backbuffer without a clear, using the game's own queue. A conservative fence wait ensures command allocator reuse and releases backbuffer references before the real Present. This first host can introduce considerable CPU/GPU stalls. There is no dynamic detachment, HDR support, frame-generation interop, arbitrary swapchain wrapper support, or guaranteed support for swapchain migration. Restart for recovery.
- Retains the same blank workspaces, Lua runtime, local PNG loader and sidebar atlas. No existing scripts are auto-loaded. No previous trainer feature catalogue or RVA map is used.

## Validation and recovery

Portable Lua runtime tests passed under Linux with the installed Lua 5.4 shared library and temporary API declarations. Native Windows C++/MASM/DX12 compilation and in-game behavior have not been tested in this environment. The new integration is experimental; real game compatibility is not established. If the overlay does not appear, inspect the log for factory detection, swapchain registration, attachment, or unsupported format errors. If the game fails to start or performance is poor, close it and remove the new local dxgi.dll, restoring your backup. Keep the working standalone build and previous reference separate. If no log is generated, the game may not have loaded this proxy at all.

## 0.2.2 runtime compatibility hotfix

Observation and overlay mode crashed after factory detection with an access violation in Darner's bundled MSVCP140.dll 14.29.30157.0. A newer compiler's mutex ABI interacting with that older library is a suspected cause, not a confirmed crash-stack diagnosis. The build now selects the static MSVC runtime for every Aurora target, and the proxy uses a recursive Windows CRITICAL_SECTION instead of std::recursive_mutex. The lock remains recursive because registration can call patch while already holding it. Thread notifications are retained as required by the static CRT. No game DLLs should be replaced except the local Aurora dxgi.dll.

Configure a fresh build directory to avoid mixing old /MD and new /MT object files:

```powershell
cmake -S . -B build-crtfix -G "Visual Studio 17 2022" -A x64
cmake --build build-crtfix --config Release
```

In Developer PowerShell, check direct imports using `dumpbin /dependents .\build-crtfix\game\Release\dxgi.dll`. The proxy should not directly import MSVCP140.dll, VCRUNTIME140.dll or VCRUNTIME140_1.dll. System libraries may independently depend on a runtime. Copy the freshly built DLL after closing Darner. Preserve the existing assets/scripts. Start in observe mode using `Set-Content AuroraVI\graphics_mode.txt -Value "observe" -Encoding ascii` from the game directory. Look for `AuroraVI 0.2.2: static CRT; native recursive lock` and `Factory registration returned` in the log. If observation is stable, restart in overlay mode. If it still crashes, retain forwarding mode and collect the new crash entry. Windows build, import inspection and game startup are not verified here.

## 0.2.4 rendering stages

See [STARTUP_DIAGNOSTICS.md](STARTUP_DIAGNOSTICS.md) for the current mode sequence and limitations; it supersedes earlier suggestions to switch straight to overlay. The default is now present-only, and no mode installs a Release hook.
