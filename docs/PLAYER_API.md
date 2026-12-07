# AuroraVI 0.4.2 — player actions and Lua

**Current startup (0.4.4):** see [AUTOMATIC_STARTUP.md](AUTOMATIC_STARTUP.md). The mode instructions below describe the original preview; missing mode files now select composition and `native-vehicle` in the independent DLL. Use an explicit `game_mode.txt` containing `off` to disable native calls.

For authorised offline story-mode modding only. This is a source preview; v0.4.0 was user-confirmed for live read-only samples. New setters have not been live-tested by us. No online state detection is implemented, so use only in offline story mode. Composition mode is unchanged in its GPU rendering path.

## Setup

Build using the existing Visual Studio x64 configuration (`cmake --build build-independent --config Release`). Stop Darner, replace `mods/AuroraVI.dll` with `build-independent/independent/Release/AuroraVI.dll`. Copy `scripts/player_tools.lua` to `mods/AuroraVI/scripts/` (optional). Keep your assets and scripts. In `mods/AuroraVI/`, set `dll_mode.txt` to `composition`, and `game_mode.txt` to `native-player`. The latter is read at startup and now logged. `native-readonly` retains the original read-only path; `off` disables game calls while preserving the UI and Lua runtime.

## Player actions

Additional anchors must match the supplied Scarlett 1.0.2.1 TSV and pass the existing build gate. Three additional getters validate max health, visibility and wanted level. Requests use a bounded 16-entry FIFO, expire after two seconds, are tied to the sampled ped identity and execute at most one per 250-ms sampling interval in the observed script callback, serialized across OS threads. The first positive script ID for the write-enabled clock probes is pinned for subsequent action samples. Dead peds and stale samples are rejected. SEH faults disable writes; original game behaviour is forwarded. A successful request only means queued; a completed action means the native returned, not that its effect was verified. Read the next snapshot to verify observable values.

* Restore health uses current max health, not a hardcoded amount.
* God mode requests SET_ENTITY_INVINCIBLE; the UI reports requested state, not verified damage immunity. Visibility uses SET_ENTITY_VISIBLE and the visibility getter.
* Clear wanted calls the ped-targeted native. Never wanted saves the positive current maximum wanted level, sets the global cap to 0, verifies the readback, and clears any already positive wanted level once. On disabling, it restores the saved cap if the current cap is still zero. If a mission or another mod changes the cap to a nonzero value, Aurora relinquishes ownership rather than fighting it. If the cap was already zero, Aurora refuses to claim ownership. This prevents wanted-level escalation but does not prove individual crime reports are suppressed. No nearby NPC flags are modified.
* Teleport uses SET_ENTITY_COORDS with the reference trainer's flags, only on foot. No ground/collision validation; use known safe coordinates nearby. Finite coordinates bounded to +/-20000 XY and +/-3000 Z.
* Armour is not implemented: the reference trainer notes missing vital components in free roam and the armour setter/index has not been established.

God/visibility are one-shot entity setters, not continuous maintenance. Turn god mode off and restore visibility before changing character, unloading or leaving the game. Automatic restoration on a fault, character swap or shutdown is not guaranteed. The wanted cap is global and survives character changes until disabled. Disable Never Wanted and verify the cap is restored before unloading or leaving gameplay. A fault or forced shutdown can leave the cap set until a full game restart; do not use during missions that require wanted levels. Scripts and UI share action state and queue; unloading a Lua script does not automatically revert actions or cancel already queued requests. No arbitrary hash invocation or raw pointers are exposed.

## Lua API

Load `player_tools.lua` in Lua & scripts. The runtime is available in composition mode and scripts are loaded explicitly, not automatically. Existing UI/scheduler/logger APIs remain. The following `game` functions are typed:

| Function | Return |
|---|---|
| `game.player()` | Snapshot table or nil; includes health, max_health (if extra getters valid), x/y/z, heading, model, frame, timer_ms, in_vehicle, visible, wanted, writes_enabled, god_requested, never_wanted, wanted_cap_available, wanted_cap (when available) |
| `game.heal()` | boolean queued |
| `game.set_god_mode(on)` | boolean queued |
| `game.set_visible(on)` | boolean queued |
| `game.clear_wanted()` | boolean queued |
| `game.set_never_wanted(on)` | boolean queued |
| `game.teleport(x,y,z)` | boolean queued |
| `game.action_status()` | status string, total completed, total rejected |

Use boolean arguments, and only request actions in offline gameplay. Existing `game.status()`, `game.native_count()`, `game.ambiguous_count()`, `game.ticks()` are unchanged. Generic native dispatch is deferred until more signatures and result types are verified.

## References

Supplied ScriptHook VI `samples/trainer/trainer.hpp` (player heal, invincibility, visibility, wanted, teleport flags and vital limitations); ViceHook `sdk/inc/natives.h`; GTA6 Modding SDK `include/gta6mod/natives.hpp`; GTA6Master `analysis/native-handlers-scarlett-1.0.2.1.tsv` (hash/RVA checks). Reference agreement is not a substitute for runtime validation.

### 0.4.7 additions
`game.set_ragdoll_allowed(bool)` requests a one-shot change (true allows ragdoll); `game.set_health_percent(1..100)` requests a percentage of validated maximum health. `game.player().ragdoll_available` indicates the optional native is available, not its current state. Both return whether the request was queued, not whether the effect succeeded.

## 0.4.11 additions
See [Player extras](PLAYER_EXTRAS.md) for weapon collections, infinite clip, refill, seatbelt, heading and typed Lua functions.
