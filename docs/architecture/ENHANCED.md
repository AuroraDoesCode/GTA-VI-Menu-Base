# Enhanced experimental offline backend — 0.5.7

The universal DLL now dispatches to an Enhanced-only native provider. No Script Hook V or separate trainer DLL is required. The source is an experimental implementation, not a live-verified port. The current exact executable build is unknown; the resolver requires unique signature matches and function-entry unwind validation but these checks do not prove ABI compatibility. A mismatch leaves the interface in preview or waiting mode. No anti-cheat bypasses, multiplayer actions, script patching, freemode context substitution, or arbitrary native invocation from Lua are implemented.

## First test

1. Build the universal target in a fresh CMake directory as described in the README. Keep the known-good v0.5.5 DLL and backup saves. Run only an offline story-mode installation.
2. First launch without `AuroraVEnhanced/game_mode.txt` (or with `off`) to confirm that the UI remains working. F7 opens the interface. The VI and Legacy defaults have not changed.
3. Close the game. Create the text file `AuroraVEnhanced/game_mode.txt` adjacent to the DLL, containing exactly `native-readonly`. Relaunch offline into story mode. Check Overview, Player and Diagnostics and the edition log `AuroraVEnhanced/aurora_independent.log`. A successful sample must show plausible health, position, wanted level and clock. No writes are accepted in this mode.
4. Only after a successful read-only test, restart with `native-player` for the limited player and clock controls or `native-vehicle` for the additional driver-only vehicle controls. Test one action at a time; verify its action status and actual game effect. If the probe fails, return to `off` and preserve the complete log.

Do not unload the DLL in-process; restart the game. `Aurora_Stop` stops dispatch but leaves the native detour trampoline resident until process exit. Changes made to the game (including invincibility and visibility) are not automatically restored on stop; restore them manually before stopping. Do not enter online mode with this DLL loaded.

## Readiness retries in 0.5.7

The provider waits for validated `main_persistent` callbacks, which may become available after loading or a mission transition. Invalid player samples are retried on eligible callbacks at most once per second; valid samples continue at the normal cadence. If native table initialization returns normally but any allowlisted handler is unresolved or duplicated, it retries at one-second intervals for at most five total attempts. A native exception, unsupported vector result, or exhausted table retry budget is terminal until process restart. Missing/ambiguous signatures or hook installation failures are not retried: a different compatible build or provider fix may be necessary. No writes are enabled by a retry. Explicit offline mode configuration is still required.

The log distinguishes configuration disabled, image/signature/hook failure, first VM callback, first validated story context, handler validation, offline sample status and terminal faults. The UI retains terminal fault reasons rather than displaying a generic stop. If free roam still does not produce a sample, send the full edition log, including the startup mode and all Enhanced lines.

## Native invoker and generated table

The Enhanced provider now follows the reference invoker design instead of a private 39-slot table. `tools/generate_enhanced_natives.py YimMenuV2-enhanced.zip` reads the reference `natives_gen9.json` and `crossmap.txt` and writes two generated headers under `src/games/gta_v_enhanced/`: `crossmap.hpp` (6720 translated hashes in native-index order plus a sorted original-hash lookup) and `natives.hpp` (the `NativeIndex` enum and typed wrappers in `aurora::enhanced::natives`). Regenerate rather than edit them.

At the first validated `main_persistent` callback the provider seeds a full-size table from the crossmap and runs the game's native table initializer once, as the reference does. Entries are then classified individually: an entry is usable only if it is an executable address inside the validated `.text` section. Many natives legitimately share an implementation, so shared handlers are reported but not rejected. The log line `Enhanced: native table: total=… usable=… rejected=… shared=…` is diagnostic. The all-or-nothing rule is unchanged for the 39 allowlisted natives: each must resolve to a unique executable handler or the table is treated as unresolved (bounded retry, then terminal).

Calls go through `NativeInvoker` (`native_invoker.hpp`). It refuses a call, without dispatching, when no call window is open, when called from another thread, when called from inside a running native, when the handler entry is unusable, or when arguments overflow the 40-slot frame. A handler exception or an unexpected vector reference sets a sticky fault flag and the provider treats it as terminal for the process, as before. Vector results are written back only to `Vector3*` arguments the caller supplied (at most four), never to a target reported by the handler alone. Raw doubles and aggregates are rejected at compile time. The call window is opened only around the validated script callback; no raw handler pointer is exposed.

The backend's `NativePort` is unchanged and still restricted to the 39-entry allowlist in `native_map.hpp`; a compile-time check confirms that each allowlisted translation equals the generated crossmap. The typed wrappers are available to C++ code running inside the provider callback. They are not exposed to Lua, the dashboard or the SDK, and no Lua native bindings are generated. Nothing here enables additional gameplay features: the mode gate and the action allowlist still decide what runs.

`tests/native_invoker_tests.cpp` covers crossmap integrity, lookup, slot packing, typed dispatch against mock handlers, vector write-back and hostile targets, the call window, thread and reentrancy gates, fault stickiness and raw-cell calls. It does not validate the Windows compiler, the hook runtime, handler ABI on a real build, or live behaviour of any native other than through mocks. Whether the game's initializer resolves the whole 6720-entry table on the current Enhanced build has not been verified; send the `native table:` log line from a first test.

## Coverage

| Category | Implemented experimental subset |
| --- | --- |
| Player snapshot | Health/max health, position, heading, model, visible, invincible, wanted, in vehicle, frame/timer |
| Player actions | Heal, health percentage, invincibility, visibility, clear wanted, heading on foot |
| Vehicle snapshot | Current model/handle, speed, engine health, body health |
| Vehicle actions | Repair, wash, dirt level; local driver only |
| World | Read clock and set hour/minute |
| Lua | Existing shared namespaces and capability queries; only the above actions are accepted |
| Unavailable | Weapons, spawn, ownership, tuning, teleport, stats, arbitrary native invocation from Lua or the UI, weather, persistent holds |

The Enhanced dashboard only presents a subset of the allowlist, not the VI catalog. Health percentage, heading, and dirt level are accepted at the typed GamePort boundary; existing Lua wrappers may impose further gating. A queued request is not a completed action. The backend rechecks the offline session, sampled identity and driver status before execution, and compares readback for each implemented action. Only one queued request executes per eligible VM callback. Pending requests are bounded to 32 and expire after 500 ms. Missing network-state results block all game actions. Native exceptions permanently stop the provider for that process; catching an exception cannot guarantee game state recovery. No engine pointers are exposed to scripts.

## Source and testing

The supplied Enhanced reference archive defines the translated native hashes, native call context, script program layout and native table initialization approach. Aurora uses a narrow allowlist, active story-script context checks without TLS modification, and independent backend isolation. Relevant source links are in the implementation. README contains project attribution.

23 portable CTest cases passed, including mock Enhanced native dispatch and universal isolation. This does not validate the Windows compiler, native signatures, hook runtime, exact build compatibility or live gameplay. The five Lua suites are configured but were not rerun because the Lua source dependencies were unavailable. The Windows DLL must be built and tested separately. The known-good v0.5.5 source remains unchanged.
