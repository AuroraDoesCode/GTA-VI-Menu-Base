# v0.4.0 — Native read-only preview

**Current startup (0.4.4):** see [AUTOMATIC_STARTUP.md](AUTOMATIC_STARTUP.md). The mode instructions below describe the original preview; missing mode files now select composition and `native-vehicle` in the independent DLL. Use an explicit `game_mode.txt` containing `off` to disable native calls.

Scope: authorised offline story-mode modding only. No online functionality, protection bypass, game binary, raw-address Lua API or gameplay setters are included. This is an experimental native-call implementation, not a claim of live validation. The v0.3.5 composition renderer is retained unchanged in its rendering path.

## Build and install

```powershell
cmake -S . -B build-independent -G "Visual Studio 17 2022" -A x64 -DAURORA_BUILD_GAME_PROXY=OFF
cmake --build build-independent --config Release
ctest --test-dir build-independent -C Release --output-on-failure
```

Close Darner, replace the DLL in its existing mods directory with `build-independent/independent/Release/AuroraVI.dll`, and copy the updated `AuroraVI/scripts/game_probe.lua` if desired. Preserve your assets and other scripts. Set these files in the AuroraVI folder next to the DLL:

```
dll_mode.txt: composition
game_mode.txt: native-readonly
```

The configuration is read once, on startup. `discover` only scans; `off` disables native integration. Neither disables the composition renderer or Lua. If a crash occurs, exit and return to `off`. The fallback v0.3.5 remains independent of this archive. No inference flag is needed in composition mode.

## Native flow

1. Wait for Americas, locate the loaded image, validate PE and unwind bounds, then run the existing negative-argc branch scanner.
2. Require PE timestamp 1794606036, image size at least 64 MiB, and exact matching discovered RVAs for all nine required native anchors. No fallback to fixed RVA dispatch. The tenth `PLAYER_ID` anchor is diagnostic only because its result type is not sufficiently established.
3. Install a single optional `PLAYER_PED_ID` callback detour. It always forwards the original call and samples the original result after return; it does not change the game's result. The sampler validates a nonzero two-slot ped and a positive game script thread ID. It runs on the calling game thread, never the renderer or Lua thread. It serializes sampling, limits it to one attempt per 250 ms, and skips duplicate frame counts. The first two distinct frame probes read only the script thread, frame and timer before entity reads begin. Context tails (1 for frame/thread, 4 for other SDK calls) are based on reference implementations, not a verified ABI on the user's machine.
4. Use the typed invoker to read coordinates, health, heading, model and vehicle membership. The callback does not offer generic invocation or setters. It publishes a coherent read-only snapshot under a short SRW lock; samples older than two seconds are hidden. Any additional native SEH fault or invalid result latches the sampler off. This cannot guarantee recovery from all engine faults or prevent all crashes; the original game call is not intercepted by SEH. Stopping disables additional calls, leaving the forwarding hook installed until process exit.
5. The UI displays player data, vehicle membership, and world timer/frame/thread. Lua `game.player()` returns nil until a current sample exists; otherwise a table with `x`, `y`, `z`, `heading`, `health`, `model`, `frame`, `timer_ms`, and `in_vehicle`. Lua is local and opt-in via the script list; it never calls game handlers directly. `game.status()`, `game.native_count()`, and `game.ambiguous_count()` remain available.

## Logs

Look for `Native discovery:`, `Native candidate:`, `Native read-only probe armed`, two `Native clock probe` lines, and `Native first sample:` in `AuroraVI/aurora_independent.log`. A mismatch, unavailable module, fault or invalid result leaves calls disabled. The current scanner copies entire bounded sections; this can cause startup overhead and fail on unreadable pages. The build gate uses a timestamp and anchor match, not a complete image hash. `PLAYER_ID`, additional natives, setters and a general scripting native dispatch are deferred until live values are validated.

## Sources and verification

Supplied ViceHook `src/core.cpp`, `sdk/inc/types.h`, `sdk/inc/natives.h`; GTA6Master `analysis/native-handlers-scarlett-1.0.2.1.tsv`, `analysis/native-analysis-scarlett-1.0.2.1.md`; GTAVI Native Database `include/Natives.hpp`. Reference metadata includes uncertain names/types; no live engine execution has been tested here. Portable C++ tests exercise typed slots, mock read-only calls, invalid result rejection, candidate scanning, and existing queue/backbuffer/layout regressions. Windows compilation and Lua regression were not run in this environment. No compiled DLL is included.
