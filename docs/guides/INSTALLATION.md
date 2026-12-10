# Installation and troubleshooting

[Back to README](../../README.md)

For the universal DLL, follow [multi-game builds](../architecture/MULTIGAME.md). The instructions below are for the optional fixed VI fallback target.

## Build

Requirements: x64 MSVC (Visual Studio 2022 Desktop development with C++), Windows SDK, CMake 3.24+ and network access for the first dependency fetch. Use a fresh build directory; do not copy a CMake cache between machines or source paths.

```powershell
cmake -S . -B build-independent -G "Visual Studio 17 2022" -A x64 -DAURORA_BUILD_UNIVERSAL=OFF -DAURORA_BUILD_INDEPENDENT=ON -DAURORA_BUILD_GAME_PROXY=OFF -DAURORA_BUILD_PREVIEW=OFF -DBUILD_TESTING=OFF
cmake --build build-independent --config Release
```

For subsequent builds, the second command is sufficient. To build the developer tests, configure with `-DBUILD_TESTING=ON` and include the entire `tests/` directory, then build and run `ctest --test-dir build-independent -C Release --output-on-failure`.

## Install

Stop the game. Copy the built DLL and optional adjacent data directory to a loader-supported mods directory. Do not overwrite custom scripts. Do not load a second copy of the DLL.

```text
mods/
├── AuroraVI.dll
└── AuroraVI/
    ├── assets/
    │   └── sidebar.png
    ├── scripts/
    │   ├── example.lua
    │   └── sdk_example.lua
    └── aurora_independent.log  (created at runtime)
```

F7 opens and closes the menu. Click inside the menu to enter text. Use Lua / Library to explicitly load, reload or unload trusted scripts; the Console tab provides log copy, clear and follow-output options.

## Automatic startup and optional overrides

The independent DLL waits for a visible, non-minimized window owned by the current process whose title contains `Americas |` (case-insensitive). No specific VI executable or game-module filename is required; known GTA V executable names are rejected by the independent VI host. The native bridge must still identify a supported x64 image and pass native validation. DirectComposition uses its own graphics resources rather than the game's backbuffers.

Configuration files, if present, are read once from the adjacent `AuroraVI/` directory. Missing files use the built-in defaults. Malformed explicit files fall back to safe modes; restart after editing. Files contain a single token.

| File | Default | Supported values |
| --- | --- | --- |
| `dll_mode.txt` | `composition` | `composition`, `observe`, `present`, `capture`, `attach`, `label`, `menu`, `overlay` |
| `game_mode.txt` | `native-vehicle` | `off`, `discover`, `native-readonly`, `native-player`, `native-vehicle` |
| `allow_inferred_queue.txt` | Not enabled | `yes` opts in to the experimental legacy inferred-queue renderer only |

Use composition for normal operation. The older renderer modes are diagnostics and do not provide the same live game API. VI defaults to its supported native paths subject to validation. GTA V Legacy and Enhanced default to `off` and require explicit offline opt-in; Legacy uses its own `AuroraVLegacy/game_mode.txt` and guarded ScriptVM provider (see [Legacy backend](../architecture/LEGACY.md)), while Enhanced uses its own provider (see [Enhanced backend](../architecture/ENHANCED.md)). `native-readonly` permits sampling but no gameplay writes; `native-player` enables supported player-side actions; `native-vehicle` also enables supported driver-only vehicle controls. `off` disables engine calls while retaining UI and Lua. Deleting an override restores the edition defaults (Legacy off, Enhanced off, VI native-vehicle).

## Troubleshooting

| Symptom | Check |
| --- | --- |
| Build directory missing | Run the configure command before building. |
| CMake cache points at another path | Remove the generated build directory and configure again. |
| Menu does not show | Check the DLL version, F7, window ownership/title and renderer mode. |
| Native handlers missing | Read `aurora_independent.log`; image or anchor mismatch disables native execution. |
| Waiting for script callback | Enter normal story-mode gameplay and wait for a valid sample. |
| Native failure or crash | Restart with `game_mode.txt` set to `off`; keep a working DLL and save backup. |
| Script absent | Place a text `.lua` file directly in `AuroraVI/scripts/` and select it in the library. |

The optional `preferences.cfg` file is generated when UI preferences change. It stores appearance, HUD choices, favourites, one saved location and opted-in startup scripts. Delete it with the game closed to restore defaults and remove autoload selections. Only mark scripts you trust for autoload. Closed-menu HUD input transparency needs live Windows validation.

The log records startup selection, native discovery, probe and action status. Keep the latest complete log when reporting a problem. The standalone preview and optional DXGI proxy are separate development paths, not required for ordinary installation.
