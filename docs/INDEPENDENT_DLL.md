# AuroraVI 0.3.5 — independent composition preview (includes 0.3.4 native path)

Historical notes for 0.3.5: see [AUTOMATIC_STARTUP.md](AUTOMATIC_STARTUP.md) for the current 0.4.4 default composition/native startup.

An opt-in local/offline mod for a game installation you are authorised to modify. The new `AuroraVI.dll` does not masquerade as DXGI, export DXGI entry points or need a replacement `dxgi.dll`. The v0.3.1 proxy target remains a separate fallback. Do not use both at once. No injector, protection bypass or game files are supplied.

## Build

From the extracted source directory with Visual Studio 2022 x64 and Windows SDK:

```powershell
cmake -S . -B build-independent -G "Visual Studio 17 2022" -A x64 -DAURORA_BUILD_GAME_PROXY=OFF
cmake --build build-independent --config Release
ctest --test-dir build-independent -C Release --output-on-failure
```

`build-independent/independent/Release/AuroraVI.dll` and the `AuroraVI/` data folder next to it are the new outputs. ImGui, Lua and MinHook are fetched by CMake. Static MSVC CRT remains mandatory; the old game-local MSVCP140.dll must not be replaced. `AURORA_BUILD_INDEPENDENT=OFF` disables this target. The standalone preview remains available.

## Loading

The supplied GTA6 Mod SDK README describes a native mods directory in Darner versions supporting it (the README lists VIctory v2026.11.29.01 or later). For an installation with that supported native loader, copy `AuroraVI.dll` and its adjacent `AuroraVI/` folder to `%LOCALAPPDATA%/darner/mods/`. The older VIctory directory may be `%LOCALAPPDATA%/victory/mods/`. This is a top-level native DLL, not a `victory_mod_query` child plugin for the SDK. The SDK is not required. Alternatively the DLL may be loaded by an authorised in-process loader which retains its module handle for the life of the process. No manual remote loader is provided. We have not verified this particular loader version or its actual loading of AuroraVI. Remove the previous *Aurora* local DXGI proxy before testing; never remove or replace system DXGI or unrelated game dependencies. Do not combine with other graphics hook frameworks for the first test.

As of v0.4.9 the worker starts automatically on process attach, regardless of executable filename, then waits for a visible, non-minimized process-owned window whose title contains `Americas |` (case-insensitive). Title polling is bounded and performed away from Present. No graphics work is done in DllMain. Modes are read once from `AuroraVI/dll_mode.txt` **beside the DLL**, not beside darner.exe unless that is where the DLL lives. The current default is `composition`; the example below explicitly opts into `observe`.

```powershell
$root = "$env:LOCALAPPDATA\darner\mods\AuroraVI"
New-Item -ItemType Directory -Force $root | Out-Null
Set-Content "$root\dll_mode.txt" -Value "observe" -Encoding ascii
```

Restart Darner for each stage. Log: `AuroraVI/aurora_independent.log` beside the DLL.

| Mode | Expected behaviour |
|---|---|
| observe | DLL worker starts, finds Americas; no graphics hooks installed |
| present | Present/Present1 diagnostic forwarding, no queue capture or UI |
| capture | Observe legacy backbuffer barriers and submissions; prefer explicit presentation-queue association; no rendering |
| attach | Experimental ImGui/DX12 attachment; no menu submission |
| label | Experimental label `AuroraVI Independent DLL` |
| menu | Experimental F7 dashboard without Lua |
| overlay | Experimental F7 dashboard with Lua; native discovery remains optional and read-only |

Use SDR and disable frame generation for initial tests. Confirm observe and present still work; then set `capture`. This revision never chooses a queue merely because it shares a device, is first/last, or submits on the Present thread. The independent host watches successful `CreateSwapChainForHwnd` and `ResizeBuffers1` calls made by the game after loading. It requires the target HWND, a direct queue, matching device COM identity, and for ResizeBuffers1 a positive buffer count and the same queue identity for every buffer. The association is attached to the DXGI swapchain using a private interface tag. A resize with missing/differing queue data invalidates the tag. Only after `Verified explicit presentation queue; candidate guessing disabled` should you try `attach`, `label`, then `menu` using an explicit binding. A mode change requires a process restart and the association must be established again in each run.

**Existing swapchain limitation:** These callbacks may never be reached in a late-loaded game. Changing display mode or resolution using the game's normal settings may cause recreation or ResizeBuffers1; the ordinary ResizeBuffers method alone does not expose the queue. No resize is forced by Aurora. If no explicit association is observed, v0.3.4 can collect observational backbuffer evidence (see below). Wrapped implementations may not use the probed method addresses. No automated migration or multi-queue rendering is implemented. The inherited renderer retains an attached swapchain and queue; restart is required if it changes. No changes to game files or dependencies are needed.

References: Microsoft Learn, [CreateSwapChainForHwnd](https://learn.microsoft.com/windows/win32/api/dxgi1_2/nf-dxgi1_2-idxgifactory2-createswapchainforhwnd), [ResizeBuffers1](https://learn.microsoft.com/windows/win32/api/dxgi1_4/nf-dxgi1_4-idxgiswapchain3-resizebuffers1), [SetPrivateDataInterface](https://learn.microsoft.com/windows/win32/api/dxgi/nf-dxgi-idxgiobject-setprivatedatainterface), [GetPrivateData](https://learn.microsoft.com/windows/win32/api/dxgi/nf-dxgi-idxgiobject-getprivatedata). The supplied Mod SDK selects the first same-device queue; we do not use that selection strategy. ScriptHook VI observes creation and ResizeBuffers1 in its overlay architecture; no GPL source was copied.

`game_mode.txt` beside the DLL's data folder continues to support `off` (default) and `discover` from v0.3.1. Native calls remain disabled. The independent host uses the existing renderer and Lua runtime; it is not a new native-call implementation.

## Backbuffer activity diagnostics (0.3.4)

Start in `capture` with `game_mode.txt` set to `off`. Do not create `allow_inferred_queue.txt` for this first test. Aurora snapshots the swapchain buffers, marks observed legacy ResourceBarrier transitions on command lists, and associates submitted lists with observed direct queues. It requires transitions out of PRESENT, evidence of a writable state, transitions back to PRESENT, the same queue over 12 consecutive qualifying Present callbacks, and coverage of all backbuffers. Missing frames reset the streak. Conflicting queues and unsupported barriers block inference. Explicit DXGI binding always takes precedence. Markers are object-owned and generation-scoped; buffer references are not retained between frames by the observer.

Expected diagnostic messages:

```text
Backbuffer observation hooks prepared (legacy ResourceBarrier / Reset / ExecuteCommandLists)
Backbuffer observation started: ... buffers; waiting for submitted legacy barriers
Consistent backbuffer evidence: queue=... priority=... streak=12 seen_mask=...; inferred, not DXGI-confirmed
Backbuffer capture ready; inferred association only
```

Progress summaries appear after 30, 300 and 1800 eligible callbacks. Send those if no association is found. A writable-state transition is not proof that a draw occurred, nor is it proof of presentation ownership or cross-queue synchronisation. Enhanced barriers, unobserved method implementations, reused or pre-recorded lists, and multi-queue rendering can prevent reliable identification. The observational path is not a GPU safety guarantee. The default is therefore diagnostics only for inferred queues. An explicitly experimental opt-in, `allow_inferred_queue.txt` containing `yes` beside `dll_mode.txt`, permits attempts to attach and render on a consistently inferred queue. Leave absent for initial testing. Stop if any instability occurs; prefer explicit association or the known-good proxy for rendering. No changes to the Lua runtime or engine bridge.

## Lifetime

Exports: `AuroraVI_Status()` returns diagnostic phase (0 loading, 1 waiting, 2 observation or hook setup, 3 candidate captured, 4 attached, 5 frame completed, 6 failure, 7 stopped); `AuroraVI_Stop()` requests stop. Stop is one-way; when a subsequent Present runs on the graphics owner it releases UI, script and renderer resources. It is not synchronous and does not remove hooks, release all retained candidate queues, or unload the DLL. The module is pinned during startup to prevent callbacks from executing unmapped code; the loader must not unload it during startup. Fully restart the process for clean removal. No hot unloading or hot reloading is supported. There is no new Release hook. At process termination, no GPU cleanup occurs under the loader lock.

## Verification

The portable backbuffer evidence tests, 12 queue checks and native-invoker regression suite passed with GCC C++20. Windows hook execution and GPU inference were not tested. Windows COM integration and live queue association were not exercised. The renderer, Lua runtime, native discovery implementation and proxy source are unchanged. The independent host changes require Windows compilation and live testing. The late attachment method is a preview, not a verified replacement for the working proxy. No executable binaries are distributed.

## 0.3.5: alternative composition path for frame generation

Darner v2026.12.04.01 logs an NVIDIA Streamline 2.14.16 proxy swapchain, an upgraded direct queue and asynchronous submissions. The observed v0.3.4 native menu disappears in active gameplay with frame generation and returns when frame generation is disabled. This is consistent with a changed present path but does not prove which stage loses the UI. NVIDIA's [Streamline programming guide §5.2–5.3](https://github.com/NVIDIA-RTX/Streamline/blob/main/docs/ProgrammingGuide.md#52-sl-and-third-party-overlays) warns about multiple queues and asynchronous presents; [DLSS-G resource tagging](https://github.com/NVIDIA-RTX/Streamline/blob/main/docs/ProgrammingGuideDLSS_G.md) describes engine-owned UI/HUDless resources. Aurora does not have a verified engine composition callback or its frame tokens and resource lifetimes, so it does not replace tags or hook undocumented Streamline internals.

New opt-in mode `composition` instead uses Windows DirectComposition and an Aurora-owned D3D12 device, direct queue, premultiplied-alpha swapchain, and non-activating topmost window. This is still the independent AuroraVI DLL, but the UI is composed by Windows above the windowed game, **not drawn into its backbuffer**. It installs no MinHook graphics hooks and does not modify Streamline or game-owned graphics resources. It uses the same dashboard and icons, with Lua and the native bridge disabled. It tracks the target client rectangle, hides if the game loses foreground/minimizes or the menu closes, and clips the window to the menu region so it does not intercept clicks elsewhere. Input is polled; the game can still receive raw input. F7 toggles the menu, including when hidden; initial state is hidden. No `allow_inferred_queue.txt` is required in this mode.

Build using the existing independent CMake configuration. Set `dll_mode.txt` to `composition`, `game_mode.txt` to `off`, restart and load the DLL. Enable frame generation and test in windowed/borderless gameplay. Expected messages:

```
AuroraVI 0.3.5 composition preview; static CRT; no DXGI proxy
composition
Visible Americas window confirmed by worker
Independent DirectComposition host ready; no game hooks or shared GPU resources; F7 opens AuroraVI
First independent composition frame presented
```

Test F7, navigation, pause/unpause, FG on/off, move/resize, minimize, alt-tab and close. No guarantee of exclusive fullscreen, independent flip, screenshot capture or frame pacing; desktop composition may affect performance/latency. It can fail on some GPU/runtime/Windows configurations. If it fails, return to `menu` with FG off and the previous inference opt-in, or the untouched v0.3.4 archive. This is a compatibility workaround, not a verified fix to Streamline's native composition pipeline.

The existing native modes remain available. With `menu` selected, diagnostic summaries every five seconds of eligible callbacks show callback and render-path call counts and the latest reason (e.g. owner thread mismatch, waiting for queue evidence, not foreground, unsupported format, render path completed). A render-path completion can include an empty/hidden menu; it is not proof that a frame is displayed. No summaries if no eligible callback runs. Send logs from before and after FG toggling for native investigation. No automatic queue selection changes were made.

Validation: portable layout, queue, backbuffer and native invoker tests only. Windows compilation and live composition behavior require local testing.
