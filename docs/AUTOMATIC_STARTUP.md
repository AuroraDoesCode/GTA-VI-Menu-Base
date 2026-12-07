# AuroraVI 0.4.4 — Automatic startup

For offline story mode on an authorised local installation. Use the independent DLL, not the optional DXGI proxy. Keep the previous working DLL as a fallback. The code does not auto-enable gameplay toggles, spawn vehicles or load user scripts.

## Build and install

```powershell
cmake -S . -B build-independent -G "Visual Studio 17 2022" -A x64 -DAURORA_BUILD_GAME_PROXY=OFF
cmake --build build-independent --config Release
ctest --test-dir build-independent -C Release --output-on-failure
```

With Darner stopped, copy `build-independent/independent/Release/AuroraVI.dll` to the supported mods folder. The adjacent `AuroraVI/assets` and `AuroraVI/scripts` folders are optional for built-in controls, but keep them for icons and sample/custom Lua scripts. Do not overwrite custom scripts. Remove old `dll_mode.txt`, `game_mode.txt` and `allow_inferred_queue.txt` from the adjacent `AuroraVI` folder if you want the new built-in defaults; the new version still respects explicit overrides. No configuration files are generated. The runtime creates its data directories and appends to `aurora_independent.log`. Restart Darner and press F7.

## Defaults

Since v0.4.9 the independent host accepts any executable filename and waits for its own visible, non-minimized window containing `Americas |` (case-insensitive). Native build validation remains mandatory.

- Renderer: DirectComposition, independent queue/window, unchanged frame-generation-compatible path.
- Game API: `native-vehicle`, including existing read-only, player and vehicle controls plus the typed Lua API. Native activation remains subject to the existing image timestamp, handler RVA, script callback and sample gates. Vehicle spawning remains experimental and requires an explicit action.
- Lua runtime: available in the composition host; scripts load only when explicitly requested.
- Previous diagnostic graphics modes and the separate DXGI proxy retain their prior behaviour except for the independent DLL's missing-file default. No inferred game-queue rendering is enabled by default.

## Expected log

```text
AuroraVI 0.4.4 automatic startup; static CRT; no DXGI proxy
Renderer: composition (built-in default (no file))
composition
Visible Americas window confirmed by worker
Game API: native-vehicle (built-in default (no file))
Native API 0.4.4: discovery and validated script callback
```

Native anchor diagnostics, script probe and composition status follow. Discovery can refuse the engine bridge on an unsupported or mismatched build; the composition renderer can still start. No changes to native ABI or graphics internals were made in 0.4.4.

## Optional overrides and recovery

Files are relative to the DLL (`AuroraVI/` beside it), read once at startup. If present, they override the defaults. Plain ASCII/UTF-8 single-token files are supported (including UTF-8 BOM and surrounding whitespace). Empty, invalid or unreadable files fail to `observe` for rendering or `off` for the game API; the log reports the fallback. Missing files use the defaults.

- `game_mode.txt`: `off` for UI/Lua without engine calls; `discover` for scan only; `native-readonly`, `native-player`, or `native-vehicle` for progressively enabled calls in composition mode. To recover from an engine issue, set `off` explicitly before restarting. Deleting it now enables native discovery, not disables it.
- `dll_mode.txt`: `observe`, `present`, `capture`, `attach`, `label`, `menu`, `overlay`, or `composition`. The older modes are graphics diagnostics; live native calls require composition. `observe` disables the UI and graphics hooks.
- `allow_inferred_queue.txt`: optional experimental `yes` only for the old native backbuffer diagnostic renderer; not read in composition mode.

Portable startup tests cover absent files, all valid overrides, invalid/empty files, UTF-8 BOM, whitespace, multiple tokens and directory paths. Existing native, player, vehicle, queue, backbuffer, read-only and composition tests pass. Windows compile and live startup are not verified in this environment.
