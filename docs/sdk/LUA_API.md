# Aurora Lua API reference

**API version:** 0.6.1 · **Runtime:** Lua 5.4.8 (statically linked)

[Back to README](../../README.md) · [Installation](../guides/INSTALLATION.md) · [Gameplay features](../guides/FEATURES.md)

## Quick start

Create a trusted UTF-8 text file named `my_script.lua` in the edition-specific `scripts/` folder beside the DLL (`AuroraVI/scripts/`, `AuroraVLegacy/scripts/`, or `AuroraVEnhanced/scripts/`). Open F7 → Lua → Library, select the file and click Load. Select the running script to display its controls. Use Unload or Reload to manage its lifecycle. No scripts start automatically. The included `sdk_example.lua`, `player_tools.lua` and `vehicle_tools.lua` provide additional examples.

```lua
local enabled = false
local last_health = 0

scheduler.every(1000, function()
    local p = player.get()
    if p then last_health = p.health end
end)

g_imgui.on_draw(function()
    g_imgui.text("Health: " .. last_health)
    enabled = g_imgui.checkbox("Enable notifications", enabled)
    if g_imgui.button("Restore health") then
        if player.heal() and enabled then
            g_imgui.notify("Heal request queued", "info")
        end
    end
end)

script.on_unload(function()
    logger.info("Script unloaded")
end)
```

### Conventions

- `boolean` means `true` or `false`; `integer` is a whole number; `number` is a finite numeric value for gameplay controls; `string` is text; `function` is a Lua callback. `?` marks an optional argument, with default shown where relevant. `nil` indicates unavailable data, not zero.
- Gameplay setters return **`boolean` queue acceptance**. `true` does not mean the native ran or the effect succeeded. `false` can mean invalid range, unavailable capability, invalid player/vehicle state or a full queue. Wrong argument types may raise a Lua error. Read fresh snapshots and action status after execution.
- All gameplay requests are for offline story mode. Scripts share the same backend and action status as menu controls. Calls execute on the validated game script callback; Lua does not execute native handlers directly. Avoid submitting requests every draw frame.
- Snapshot tables are copies, not live references. Fields marked optional are absent (`nil`) when their corresponding read is unavailable. Do not modify a snapshot expecting it to change the game.
- Namespace functions use dot calls; menu references use colon calls. Legacy lifecycle and event callbacks receive no arguments. Menu change callbacks receive the new value. Register immediate-mode drawing and lifecycle callbacks during initial script loading.

## Namespace index

| Namespace | Purpose |
| --- | --- |
| [`game`](#game) | Bridge diagnostics, capabilities and backwards-compatible gameplay calls |
| [`player`](#player) | Player snapshot and actions |
| [`weapons`](#weapons) | Ammunition and weapon collections |
| [`vehicle`](#vehicle) | Current vehicle, spawner and modifiers |
| [`world`](#world) | Clock, weather and time scale |
| [`stats`](#stats) | Read-only editor snapshot |
| [`scheduler`](#scheduler) | Cooperative task scheduling and cancellation |
| [`events`](#events) | Sampled state transition callbacks |
| [`script`](#script) | Script lifecycle and diagnostics |
| [`g_imgui`](#g_imgui) | ImGui widgets and notifications (`ui` remains an alias) |
| [`g_draw`](#g_draw) | Display-only HUD primitives and measurement |
| [`g_natives`](#g_natives) | Read-only edition-specific reference metadata |
| [`menu`](#menu) | Persistent, automatically rendered script controls |
| [`notifications`](#notifications) | Custom notifications |
| [`logger`](#logger) | Script console output |
| [`config`](#config) | Persistent per-script settings |
| [`util`](#util) | Hashing, interpolation and timing |
| [`require`](#module-imports-require) | Restricted module imports |

## game

Bridge status and compatibility entry points. For new scripts prefer the typed namespaces below. The complete compatibility alias list follows this table.

| Function | Arguments | Returns | Behaviour |
| --- | --- | --- | --- |
| `game.title()` | None | `string` | `gta_v`, `gta_vi`, or `unknown`. |
| `game.edition()` | None | `string` | `legacy`, `enhanced`, `development`, or `unknown`. |
| `game.backend()` | None | `string` | `preview`, `native`, or `unavailable`; implementation type, not proof of live readiness. |
| `game.build()` | None | `string` or `nil` | Verified build identifier if supplied by the backend. Currently `nil` on all shipped targets. |
| `game.supports(capability)` | Capability string | `boolean` | Current readiness; unrecognised keys return false. |
| `game.status()` | None | `string` | Current bridge status. |
| `game.capabilities()` | None | `table` | Sampled capability flags; see fields below. |
| `game.native_count()` | None | `integer` | Unique discovered native handlers. |
| `game.ambiguous_count()` | None | `integer` | Ambiguous identifiers found by discovery. |
| `game.ticks()` | None | `integer` | Number of sampled bridge ticks; not elapsed milliseconds. |
| `game.request_mission_hash()` | None | `boolean` | Legacy placeholder; live bridge returns false. |
| `game.mission_hash()` | None | `integer` or `nil` | Legacy result, currently unavailable in the live bridge. |

### Cross-game readiness

`game.supports()` accepts `ui`, `menu`, `scheduler`, `config` (shared SDK availability), `player.read`, `player.health`, `player.write`, `vehicle.read`, `vehicle.write`, `vehicle.spawn`, `vehicle.ownership`, `world.clock`, and `stats.editor` (sampled backend readiness). Shared SDK availability does not remove callback-context restrictions. A true result is not a completion receipt. All gameplay capability keys are false on Legacy and on Enhanced when the experimental provider is disabled or not ready. Enhanced exposes only a limited subset of typed actions; unsupported actions return false. See [Enhanced backend](../architecture/ENHANCED.md) for the exact allowlist. Existing namespace functions and aliases remain available on all targets.

### `game.capabilities()` fields

| Field | Type | Meaning |
| --- | --- | --- |
| `player` | boolean | Valid player sample |
| `writes` | boolean | Native writes enabled |
| `vehicle` | boolean | Valid current vehicle sample |
| `vehicle_controls` | boolean | Vehicle control backend available |
| `spawn` | boolean | Spawn backend available |
| `spawn_busy` | boolean | Spawn request/task pending |
| `clock` | boolean | Valid clock readback |
| `ownership` | boolean | Ownership handlers available |
| `sample_age_ms` | integer | Age of last sample in milliseconds; zero can also indicate no sample |

```lua
local caps = game.capabilities()
if caps.player and caps.writes then
    logger.info("Player actions available")
end
```

## player

Local-player requests. Optional anchors can be unavailable. Except for explicitly maintained features, actions are one-shot. Undo changes before leaving the character or unloading.

| Function | Arguments | Returns | Behaviour |
| --- | --- | --- | --- |
| `player.get()` | None | `table` or `nil` | Latest player snapshot. |
| `player.heal()` | None | `boolean` | Restore health to validated maximum. |
| `player.clean()` | None | `boolean` | Clear blood damage and wetness; requires both optional handlers. |
| `player.auto_heal(enabled)` | `enabled: boolean` | `boolean` | Restore health when injured, at most once per second; stops on death or character change. |
| `player.undo_teleport()` | None | `boolean` | Return to the last pre-teleport position for the same character, on foot. Consumes the bookmark when the native returns. |
| `player.restore_vitals()` | None | `boolean` | Restore health and available vitals to read maxima; individual vital identities are not guaranteed. |
| `player.set_god_mode(enabled)` | `enabled: boolean` | `boolean` | Request invincibility. Requested state is not damage-immunity readback. |
| `player.set_visible(visible)` | `visible: boolean` | `boolean` | True shows the player; false hides. |
| `player.clear_wanted()` | None | `boolean` | Clear stars/score and optionally cancel police reports; not regional heat removal. |
| `player.set_never_wanted(enabled)` | `enabled: boolean` | `boolean` | Acquire or restore the preventive global wanted cap. |
| `player.teleport(x, y, z)` | `x, y: number` −20000..20000; `z: number` −3000..3000 | `boolean` | On foot only; no collision or ground checks. |
| `player.set_heading(degrees)` | `degrees: number` 0..360 | `boolean` | Set heading on foot. |
| `player.set_health_percent(percent)` | `percent: number` 1..100 | `boolean` | Set health as percentage of validated maximum. |
| `player.freeze(enabled)` | `enabled: boolean` | `boolean` | Freeze or unfreeze on-foot player. |
| `player.set_ragdoll_allowed(allowed)` | `allowed: boolean` | `boolean` | True allows ragdoll; false prevents it. |
| `player.set_seatbelt(enabled)` | `enabled: boolean` | `boolean` | Request or reset seatbelt protection. |
| `player.action_status()` | None | `string, integer, integer` | Status, global completed count, global failed count. |

### Player snapshot (`player.get()`)

| Field(s) | Type | Meaning |
| --- | --- | --- |
| `x`, `y`, `z` | number | World coordinates |
| `heading` | number | Heading in degrees |
| `health` | integer | Current health |
| `model` | integer | Player model identifier |
| `frame`, `timer_ms` | integer | Game frame counter and timer in milliseconds |
| `in_vehicle`, `writes_enabled` | boolean | Vehicle membership and write permission |
| `max_health`, `wanted` | integer, optional | Maximum health and wanted stars |
| `visible` | boolean, optional | Visibility readback |
| `wanted_cap_available` | boolean | Wanted-cap native availability |
| `wanted_cap` | integer, optional | Current maximum wanted level |
| `wanted_score` | integer, optional | Underlying wanted score |
| `police_reports_available` | boolean | Report-cancellation handler available |
| `player_extra_mask` | integer | Optional capability bitmask |
| `ragdoll_available` | boolean | Ragdoll handler available (not current state) |
| `god_requested`, `infinite_ammo_requested` | boolean | Requested state, not verified effect |
| `never_wanted` | boolean | Aurora's current wanted-cap control state |
| `auto_heal` | boolean | Automatic health restoration requested |
| `undo_teleport` | boolean | Session return location available |

Optional action-mask bits (zero-based): 0 seatbelt, 1 heading, 2 infinite clip, 3 refill ammo, 4 weapon collections, 5 set clock, 6 pause clock, 7 set weather, 8 reset weather, 9 rain, 10 time scale, 11 restore vitals, 13 freeze player, 16 blood cleanup, 17 wetness cleanup (both needed). Unlisted bits are internal/reserved. A set bit indicates availability, not successful execution.

```lua
local p = player.get()
if p and p.max_health then
    logger.info(string.format("Health %d / %d", p.health, p.max_health))
end
local status, completed, failed = player.action_status()
```

Never Wanted owns a global cap only if it was originally positive. Disable it explicitly to restore the saved cap; forced shutdown or a fault may prevent restoration. Readback is available through `wanted_cap`. Individual crime reports, regional bounty and vehicle heat are not guaranteed to be cleared.

## weapons

Weapon controls share the player action queue. Infinite clip does not guarantee unlimited reserve ammunition. Collections may replace inventory; coverage of all weapons is not established.

| Function | Arguments | Returns | Behaviour |
| --- | --- | --- | --- |
| `weapons.set_infinite_ammo(enabled)` | `enabled: boolean` | `boolean` | Maintain infinite clip/no reload for the current character, at most twice per second. |
| `weapons.refill_ammo()` | None | `boolean` | Refill the current weapon. |
| `weapons.give_set(index)` | `index: integer` 0..3 | `boolean` | Request the selected collection. |
| `weapons.give_all()` | None | `boolean` | Request all four collections in order, stopping on failure. |

### Weapon collection indices

| Index | Collection |
| --- | --- |
| 0 | Basic |
| 1 | Gunslinger |
| 2 | Heavy |
| 3 | Stealth |

Use `player.action_status()` for request results. Explicitly disable infinite ammo before changing characters or unloading.

## vehicle

Except for spawning, actions require a valid current vehicle. Requests are bound to the sampled player and vehicle. Use hexadecimal strings for model keys to preserve all 64 bits.

| Function | Arguments | Returns | Behaviour |
| --- | --- | --- | --- |
| `vehicle.get()` | None | `table` or `nil` | Latest current-vehicle snapshot. |
| `vehicle.spawn(model_key, warp?, ground?)` | `model_key: string` 1–16 hex digits, optional `0x`; `warp: boolean = false`; `ground: boolean = true` | `boolean` | Queue async spawn of nonzero 64-bit model key; player on foot. Optional seating and ground placement. |
| `vehicle.repair()` | None | `boolean` | Repair current vehicle. |
| `vehicle.set_locked(enabled)` | `enabled: boolean` | `boolean` | Set current vehicle lock status (2 locked / 1 unlocked). |
| `vehicle.auto_protection(enabled)` | `enabled: boolean` | `boolean` | Refresh protection for the same current vehicle once per second. Disabling sends the normal protection-off setters. Stops refreshing on exit; flags can remain applied until reset. |
| `vehicle.wash()` | None | `boolean` | Set dirt to zero. |
| `vehicle.set_dirt(level)` | `level: number` 0..1 | `boolean` | Request normalized dirt level. |
| `vehicle.set_door(index, open)` | `index: integer` 0..5; `open: boolean` | `boolean` | Open or close the indexed door. |
| `vehicle.restore_engine()` | None | `boolean` | Request engine health 1000 native units. |
| `vehicle.take_ownership()` | None | `boolean` | Set player-owned and clear stolen flags; sale eligibility not guaranteed. |
| `vehicle.auto_repair(enabled)` | `enabled: boolean` | `boolean` | Repair roughly once per second while same vehicle/player remains valid. |
| `vehicle.max_performance()` | None | `boolean` | Repair, power 5x, top speed +40%, protection on. |
| `vehicle.set_engine(enabled)` | `enabled: boolean` | `boolean` | Engine on/off. |
| `vehicle.set_protection(enabled)` | `enabled: boolean` | `boolean` | Invincibility, strength, tyre and damage flags. |
| `vehicle.set_gravity(enabled)` | `enabled: boolean` | `boolean` | Enable or disable gravity. |
| `vehicle.set_handbrake(enabled)` | `enabled: boolean` | `boolean` | Apply or release handbrake. |
| `vehicle.ground()` | None | `boolean` | Request ground placement of current vehicle. |
| `vehicle.close_doors()` | None | `boolean` | Close all doors. |
| `vehicle.set_lights(mode)` | `mode: integer` 0..3 | `boolean` | 0 normal, 1 off, 2 on, 3 alternate native mode. |
| `vehicle.set_speed(mps)` | `mps: number` 0..80 | `boolean` | Set forward speed in metres per second; 0 requests stop. |
| `vehicle.set_power(multiplier)` | `multiplier: number` 1..5 | `boolean` | Request engine power multiplier; 1 resets. |
| `vehicle.set_top_speed(percent)` | `percent: number` 0..100 | `boolean` | Request top speed increase; 0 resets. |
| `vehicle.action_status()` | None | `string, boolean, integer, integer` | Status, spawn busy, global completed count, global failed count. |

### Vehicle snapshot (`vehicle.get()`)

| Field | Type | Meaning |
| --- | --- | --- |
| `model` | string | 16-digit hexadecimal model key |
| `speed` | number | Metres per second; multiply by 3.6 for km/h or 2.236936 for mph |
| `engine_health`, `body_health` | number | Raw native health units |
| `doors_available` | boolean | Optional door handlers matched |
| `engine_restore_available` | boolean | Optional engine health setter matched |
| `ownership_available` | boolean | Optional ownership setters matched |
| `lock_available` | boolean | Optional door lock setter matched |
| `auto_protection` | boolean | Current vehicle automatic protection requested |

Spawn requests attempt ownership once after successful entity/model validation, then optional ground placement and seating. Disable ground placement for boats, aircraft and trains. A timeout is not proof that no entity was created. Do not immediately requeue a failed spawn. No collision clearance is implemented.

```lua
local v = vehicle.get()
if v then
    logger.info(string.format("Speed: %.1f km/h", v.speed * 3.6))
end
-- '95 Bison 900, from the included catalog. Spawn on foot in open space.
local accepted = vehicle.spawn("6034E585C058FD02", false, true)
local status, busy, completed, failed = vehicle.action_status()
```

For Max Performance, reset with `vehicle.set_power(1)`, `vehicle.set_top_speed(0)` and `vehicle.set_protection(false)` when appropriate. Exact original flags are not captured. Cosmetic customization is not exposed.

## world

World actions use the player action queue; availability depends on optional native anchors. Ordinary weather, rain and time-scale requests are one-shot. Optional hold functions refresh weather and speed once per second.

| Function | Arguments | Returns | Behaviour |
| --- | --- | --- | --- |
| `world.clock()` | None | `table` or `nil` | Returns `{hour, minute}` (integers) when the sampled clock is valid. |
| `world.set_clock(hour, minute)` | `hour: integer` 0..23; `minute: integer` 0..59 | `boolean` | Set time of day. |
| `world.pause_clock(paused)` | `paused: boolean` | `boolean` | Freeze or resume clock. |
| `world.set_weather(index)` | `index: integer` 0..10 | `boolean` | Request weather preset. |
| `world.reset_weather()` | None | `boolean` | Clear persistent weather override. |
| `world.set_rain(intensity)` | `intensity: number` 0..1 | `boolean` | Request rain intensity; 0 means no rain. |
| `world.set_time_scale(scale)` | `scale: number` 0.1..1.0 | `boolean` | One-shot game speed request; 1.0 normal. |
| `world.hold_weather(enabled, index?)` | `enabled: boolean`; `index: integer` 0..10 required if true | `boolean` | Apply and maintain preset; false returns weather control to game. |
| `world.hold_time_scale(enabled, scale?)` | `enabled: boolean`; `scale: number` 0.1..1.0 required if true | `boolean` | Maintain game speed; false requests 1.0. |

Hold requests are experimental, not per-frame overrides. Disable before missions or unloading; original world state is not captured. Refresh stops on a character change or death, but a game-set value may remain until reset.

### Weather indices

| Index | Weather |
| --- | --- |
| 0 | Sunny |
| 1 | Clear |
| 2 | High pressure |
| 3 | Mixed |
| 4 | Fog |
| 5 | Heavy fog |
| 6 | Heavy rain |
| 7 | Thunderstorm |
| 8 | Lightning |
| 9 | Tropical storm |
| 10 | Hurricane |

```lua
world.set_clock(19, 0)
-- Check queued action status before issuing additional requests.
local hour_minute = world.clock()
if hour_minute then
    logger.info(string.format("%02d:%02d", hour_minute.hour, hour_minute.minute))
end
```

## stats

Read-only access to the global Stats editor result. No direct stat lookup, read request or write request is exposed to Lua.

| Function | Arguments | Returns | Behaviour |
| --- | --- | --- | --- |
| `stats.snapshot()` | None | `table` | Latest editor status/result, not a fresh stat native call. |

| Field | Type | Meaning |
| --- | --- | --- |
| `available` | boolean | Stat backend available |
| `busy` | boolean | Editor request pending |
| `valid` | boolean | Current result valid |
| `status` | string | Editor status |
| `base`, `permission`, `prefix` | integer, optional | Three-part stat ID, present when valid |
| `value` | integer, number or boolean, optional | Result value in the selected editor type |

```lua
local s = stats.snapshot()
if s.valid then logger.info(tostring(s.value)) end
```

## scheduler

Cooperative scheduling, not background OS threads. All tasks belong to their script instance. Callbacks take no arguments.

| Function | Arguments | Returns | Behaviour |
| --- | --- | --- | --- |
| `scheduler.spawn(fn)` | `fn: function` | `integer` task ID | Register coroutine. Allowed during load, events, UI and other tasks; not unload. |
| `scheduler.wait(ms?)` | `ms: integer = 0` 0..3600000 | No value | Yield from a spawned task. Zero resumes no earlier than next eligible tick. |
| `scheduler.after(ms, fn)` | `ms: integer` 0..3600000; `fn: function` | `integer` task ID | Run once after delay; delay begins on first scheduled resume. |
| `scheduler.every(ms, fn)` | `ms: integer` 0..3600000; `fn: function` | `integer` task ID | Run immediately on first eligible resume, then wait after each invocation. |
| `scheduler.cancel(id)` | `id: integer` | `boolean` | True if a live task was marked cancelled; false for unknown/already cancelled ID. |
| `scheduler.count()` | None | `integer` | Number of non-cancelled tasks. |

Tasks created during tick dispatch run no earlier than the next tick. Self-cancellation takes effect when the current resume returns or yields. Delays use monotonic time; no catch-up bursts. Task IDs are instance-local and invalid after reload. Host inactivity pauses ticks; overdue tasks run once when ticking resumes. Do not busy-wait or call `wait` from drawing, event, initial load or unload callbacks.

```lua
local id = scheduler.every(1000, function()
    local p = player.get()
    if p then logger.info("Health: " .. p.health) end
end)
scheduler.after(5000, function() scheduler.cancel(id) end)
```

## events

Register one callback per event during initial load; registration replaces a previous callback for the same event. Events are derived from snapshots, not engine event hooks. A failing event callback is logged and disabled.

| Function | Arguments | Returns | Behaviour |
| --- | --- | --- | --- |
| `events.on(name, fn)` | `name: string` from list below; `fn: function` | No value | Register callback (no arguments). Unknown event or late registration raises an error. |

| Event | Trigger |
| --- | --- |
| `ready` | First valid player sample, or invalid-to-valid transition |
| `unready` | Valid-to-invalid player sample |
| `player_changed` | Different valid sampled player identity |
| `vehicle_entered` | First valid current vehicle sample or changed vehicle |
| `vehicle_exited` | Vehicle sample becomes invalid or changes (before entered) |
| `wanted_changed` | Changed wanted level, same valid player and valid extras |
| `tick` | Each eligible host tick, after transitions and before task resumes |

Rapid transitions between samples may be missed. `ready` does not imply writes enabled; check `game.capabilities().writes`.

```lua
events.on("vehicle_entered", function()
    notifications.push("Vehicle entered", "success")
end)
```

## script

Script instance lifecycle and legacy coroutine aliases.

| Function | Arguments | Returns | Behaviour |
| --- | --- | --- | --- |
| `script.info()` | None | `table` | Returns `name` (string filename), `api_version` (string), `memory_bytes` (integer Lua allocator usage), `tasks` (integer). |
| `script.on_unload(fn)` | `fn: function` | No value | Register one unload callback at load time; replaces earlier callback. |
| `script.spawn(fn)` | `fn: function` | `integer` task ID | Alias of `scheduler.spawn`. |
| `script.wait(ms?)` | `ms: integer = 0` 0..3600000 | No value | Alias of `scheduler.wait`. |
| `script.cancel(id)` | `id: integer` | `boolean` | Alias of `scheduler.cancel`. |

Unload destroys the script state, registered callbacks and tasks. Failed initial loads are discarded without an unload callback. Unload cannot yield or spawn. It does **not** undo gameplay settings or cancel already accepted native requests. Disable persistent gameplay effects deliberately while their original entity is still valid; an unload callback can only request cleanup, not guarantee it completed.

## g_imgui

`ui` remains an alias of the same table. Existing widget signatures are unchanged.

Register the draw callback during initial load. Widgets are valid in the selected script panel (`g_imgui.on_draw`) or an independent script window (`g_imgui.on_window`). Registration is load-time only; notification and window visibility functions can also run outside draw callbacks. The host owns ImGui scopes. Store returned values in locals and keep widget order and labels stable.

| Function | Arguments | Returns | Behaviour |
| --- | --- | --- | --- |
| `g_imgui.on_draw(fn)` | `fn: function` | No value | Register one drawing callback; replacement allowed during load only. |
| `g_imgui.text(text)` | `text: string` | No value | Draw literal text. |
| `g_imgui.button(label)` | `label: string` | `boolean` | True on activation. |
| `g_imgui.checkbox(label, current)` | `label: string`; `current: boolean` | `boolean` | Updated checked value. |
| `g_imgui.slider(label, current, min, max)` | `label: string`; `current, min, max: number`; min strictly below max | `number` | Updated clamped float value. |
| `g_imgui.image(path, width, height)` | `path: string` relative PNG; `width, height: number` >0 and ≤1024 | `boolean` | True if image submitted; see asset rules. |
| `g_imgui.separator()` | None | No value | Draw divider. |
| `g_imgui.same_line()` | None | No value | Place next widget on same line. |
| `g_imgui.input_text(label, current)` | `label: string`; `current: string` max 1023 bytes, no NUL | `string` | Updated text. |
| `g_imgui.input_int(label, current, min, max)` | `label: string`; `current, min, max: integer`; bounds −1000000000..1000000000; min ≤ max | `integer` | Updated clamped integer slider. |
| `g_imgui.progress(fraction, label?)` | `fraction: number`; `label: string = ""` | No value | Progress bar; fraction clamped to 0..1. |
| `g_imgui.notify(message, tone?)` | `message: string`; `tone: string = "info"` | `boolean` | Alias of `notifications.push`; callable outside drawing. |

### Advanced widgets and independent windows (v0.5.9)

| Function | Arguments | Returns / behaviour |
| --- | --- | --- |
| `g_imgui.on_window(title, fn, width?, height?)` | Title ≤96 bytes, function, width 100..1200 (default 400), height 80..740 (default 300) | Registers one independent window per script at load time. |
| `g_imgui.set_window_visible(visible)` | boolean | Changes the requested visibility. |
| `g_imgui.is_window_visible()` | None | boolean; requested visibility, not an actual on-screen test. |
| `g_imgui.slider_float(label, value, min, max)` | As `slider` | number |
| `g_imgui.slider_int(label, value, min, max)` | Integers, min < max, bounds ±1e9 | integer |
| `g_imgui.text_colored(text, r, g, b, a?)` | Literal text, RGBA 0..255 | No value |
| `g_imgui.spacing()` | None | No value |
| `g_imgui.dummy(w,h)` | Numbers 0..2048 | No value |
| `g_imgui.set_next_item_width(width)` | Number -2048..2048 | No value |
| `g_imgui.selectable(label, selected)` | String, boolean | true on activation; caller updates selection |
| `g_imgui.combo(label, selected, items)` | 1-based index, dense array of 1..64 strings (≤256 bytes each) | Updated 1-based index |
| `g_imgui.color_edit3(label,r,g,b)` | RGB floats 0..1 | Updated r,g,b |
| `g_imgui.child(label,w,h,fn)` | Dimensions 0..2048; callback | boolean; whether callback ran |
| `g_imgui.table(label,columns,fn)` | 1..8 columns; callback | boolean; whether callback ran |
| `g_imgui.table_next_column()` | Inside innermost table callback | boolean; ImGui column visibility |

The host closes each child, table and window even if its Lua callback errors. Nesting is limited to eight scopes. Raw Begin/End and mutable style stacks are deliberately not exposed. Window callbacks are independent of the selected script panel but only execute when the main dashboard is open. Windows are fixed-size, centered within the existing interactive region, not freely draggable or resizable in this revision. Multiple script windows can overlap; close with X or set visibility false, then reopen from the script panel or reload the script. A failing window callback is disabled until reload without disabling the HUD or panel callback.

### Assets

PNG paths resolve under the selected edition’s `assets/` directory. Absolute paths and canonical paths escaping the root are rejected. Files are limited to 16 MiB, source dimensions to 2048×2048 and the cache to 32 images including the sidebar. First use can briefly stall while the GPU texture is created. There is no raw draw-list pointer, sprite-crop or external texture-pointer API. See `g_draw` for display-only shapes and images.

```lua
local label = "Monitor"
local interval = 1000
local enabled = false
g_imgui.on_draw(function()
    label = g_imgui.input_text("Label", label)
    interval = g_imgui.input_int("Interval (ms)", interval, 100, 5000)
    enabled = g_imgui.checkbox("Enabled", enabled)
    g_imgui.separator()
    local p = player.get()
    if p and p.max_health and p.max_health > 0 then
        g_imgui.progress(p.health / p.max_health, "Health")
    end
end)
```

## g_draw

Display-only foreground drawing through the existing ImGui renderer, independent of the selected panel and main-menu visibility. Register a single callback during script load using `g_draw.on_draw(fn)`. Drawing and measurement calls are valid only inside that callback; use the existing 128-call and 50,000-instruction limits. Callbacks stop on error and are destroyed when unloaded. Inactive game/host frames do not render. Coordinates are client-local pixels (origin top-left). Colors are integer RGBA 0..255; alpha defaults to 255 except supply all 16 channels explicitly for gradient rectangles. No engine coordinates, native calls, raw pointers or input capture are exposed by this API.

| Function | Arguments / return |
| --- | --- |
| `g_draw.on_draw(fn)` | Register at load time; no value |
| `g_draw.rect(x,y,w,h,r,g,b,a?,rounding?,thickness?)` | Outline rectangle |
| `g_draw.rect_filled(x,y,w,h,r,g,b,a?,rounding?)` | Filled rectangle |
| `g_draw.rect_gradient(x,y,w,h,tl_r,tl_g,tl_b,tl_a,tr_r,tr_g,tr_b,tr_a,br_r,br_g,br_b,br_a,bl_r,bl_g,bl_b,bl_a)` | Gradient, clockwise RGBA corners from top-left |
| `g_draw.line(x1,y1,x2,y2,r,g,b,a?,thickness?)` | Line |
| `g_draw.circle(x,y,radius,r,g,b,a?,thickness?)` | Circle outline |
| `g_draw.circle_filled(x,y,radius,r,g,b,a?)` | Filled circle |
| `g_draw.triangle(x1,y1,x2,y2,x3,y3,r,g,b,a?,thickness?)` | Triangle outline |
| `g_draw.triangle_filled(x1,y1,x2,y2,x3,y3,r,g,b,a?)` | Filled triangle |
| `g_draw.text(x,y,text,r,g,b,a?,size?)` | Literal text |
| `g_draw.image(path,x,y,w,h,r?,g?,b?,a?)` | Relative PNG, optional complete tint RGB(A); boolean success |
| `g_draw.screen_size()` | width, height |
| `g_draw.text_size(text,size?)` | width, height |

Shapes return no value. Positions must be finite and within ±32768; rectangle dimensions 0..8192, radius 0..4096, rounding 0..256, thickness 0.5..32 (default 1), font size 6..128 (default 16), text ≤1024 bytes. Images use the same restricted asset directory/cache as `g_imgui.image` and dimensions 1..1024. The composition host expands its clipping region only to the client-clipped bounding rectangle of submitted HUD primitives; when the dashboard is closed the existing noninteractive behavior is retained. Windows input transparency and visual clipping require live validation.

See `scripts/draw_example.lua` for a complete UI-only example.

## notifications

Custom toast queue. Use for actual events rather than every frame.

| Function | Arguments | Returns | Behaviour |
| --- | --- | --- | --- |
| `notifications.push(message, tone?)` | `message: string`; `tone: string = "info"` | `boolean` | True if queued; false if duplicate suppressed. Unknown tone raises error. |

Tones: `info`, `success`, `warning`, `error` (case-sensitive). Messages are sanitized and limited to 140 UTF-8 bytes. Cards last 4.2 seconds, up to three at once, with duplicate suppression within 500 ms. Closed-menu notifications are available when enabled in Settings; expiry continues while hidden. `g_imgui.notify` is equivalent.

## logger

Script output appears in the Lua Console, prefixed with the script filename. The console retains the most recent 256 messages.

| Function | Arguments | Returns | Behaviour |
| --- | --- | --- | --- |
| `logger.info(message)` | `message: string` | No value | Append text, truncated to 1024 bytes. |

## menu

The stateful menu API builds a persistent tree of controls for the current Lua script. Open Lua → Library, select a running script, and its menu appears under Script controls. You do not need to register `g_imgui.on_draw` to render these controls. If both APIs are used, the persistent tree renders first and the existing immediate-mode callback renders afterwards. Each script state owns its own tree, and unloading or reloading the script discards it. Use `config` for values that should survive a reload.

```lua
local root = menu.my_root()
local general = root:list("General")
local controls = general:group("Controls")
local enabled = controls:toggle("Monitor", false, function(value)
    logger.info("Monitor: " .. tostring(value))
end)
local speed = controls:slider_float("Speed", 0.1, 1.0, 1.0, function(value)
    world.set_time_scale(value)
end)
controls:action("Reset settings", function()
    enabled:set(false)
    speed:set(1.0, true)
end)
```

### Creating controls

`menu.my_root() -> MenuRef` returns the same root reference on each call. The following creation methods use colon syntax and return a new `MenuRef`. Only root, list and group references can contain children. Creation is allowed during load or later callbacks/tasks. Each container supports dynamic children; children appended during its draw are shown in a later pass.

| Method | Arguments | Behaviour |
| --- | --- | --- |
| `ref:list(title)` | `title: string` | Expandable submenu, initially open. |
| `ref:group(title)` | `title: string` | Themed section header and nested controls. |
| `ref:label(title)` | `title: string` | Non-interactive text. |
| `ref:action(title, callback?)` | `callback: function()` or nil | Button; invokes the callback when clicked. |
| `ref:toggle(title, default, callback?)` | `default: boolean`; `callback: function(value: boolean)` or nil | Stateful switch. |
| `ref:slider_int(title, min, max, default, callback?)` | `min`, `max`, `default`: integer; `callback: function(value: integer)` or nil | Integer slider. Bounds must be in −1,000,000,000..1,000,000,000. |
| `ref:slider_float(title, min, max, default, callback?)` | `min`, `max`, `default`: number; `callback: function(value: number)` or nil | Floating-point slider; finite values in −1e9..1e9, rounded to 32-bit float precision. |
| `ref:input_text(title, default, callback?)` | `default: string`; `callback: function(value: string)` or nil | Editable text, up to 1023 bytes without NUL. |

All titles are nonempty strings of at most 96 bytes, without embedded NUL or `##`. Slider bounds must be strictly increasing and default values must lie within the range. Invalid arguments raise Lua errors. The tree supports up to 64 non-root controls and eight levels beneath the root. Controls can be removed with `ref:remove()` (including descendants); hiding controls does not free their slots. Reparenting is not supported. A default value never invokes its callback on creation.

### Control references

| Method | Arguments | Returns | Behaviour |
| --- | --- | --- | --- |
| `ref:get()` | None | `boolean`, `integer`, `number`, `string` or `nil` | Current editable value; nil for actions, containers and labels. |
| `ref:set(value, notify?)` | Matching value type and range; `notify: boolean = false` | `boolean` | True if changed. When notify is true, invokes the change callback only if effectively enabled and visible. Silent updates are the default. |
| `ref:set_label(title)` | `title: string` | None | Rename a reference without changing its control ID. |
| `ref:set_visible(visible)` | `visible: boolean` | None | Hide/show a control or its subtree. |
| `ref:set_enabled(enabled)` | `enabled: boolean` | None | Disable/enable a control. Disabled items render as non-interactive text; disabled containers hide their children. |
| `ref:is_visible()` | None | `boolean` | Local visibility flag, not inherited visibility. |
| `ref:is_enabled()` | None | `boolean` | Local enabled flag, not inherited enabled state. |
| `ref:trigger()` | None | `boolean` | Action only. Invokes its callback if the action and ancestors are enabled and visible; false if unavailable. |

Change callbacks fire only when a value changes. User interaction invokes callbacks in the script UI draw path; `set(..., true)` and `trigger()` invoke them synchronously in the caller's context. They do not bypass the gameplay request queue. Callbacks must follow the same instruction budget and UI context constraints as other Lua code; only a coroutine task may yield. A menu draw error is logged and disables the persistent menu renderer for that script until reload; the independent `g_imgui.on_draw` callback and scheduler remain available. Each draw path has its own 128-widget limit. Control IDs are stable across renaming and hiding within one loaded script. The stateful menu API does not create standalone windows; use `g_imgui.on_window`. Raw ImGui scopes are not exposed.

See `scripts/menu_example.lua` for a full working example with dynamic labels and mixed immediate-mode controls.

## config

Per-script scalar settings, persisted only when explicitly saved. Files live in the selected edition’s `script_data/` directory using an encoded script filename. Each script instance loads its own values lazily. Renaming a script changes its configuration identity. Settings are not encrypted; do not store secrets.

| Function | Arguments | Returns | Behaviour |
| --- | --- | --- | --- |
| `config.get(key, default?)` | `key: string`; `default: any = nil` | `any` | Return saved value, or supplied default when absent. |
| `config.set(key, value)` | `key: string`; `value: boolean, integer, number, string or nil` | `boolean` | Set a value in memory; nil deletes it. Invalid input raises an error. |
| `config.save()` | None | `boolean` or `nil, string` | Explicitly save; on I/O failure returns nil and an error message. |

Keys contain 1–64 ASCII letters, digits or underscores. Maximum 128 keys per script, 1024 bytes per string. Numbers must be finite. Integers preserve 64-bit precision; floating-point values round-trip as numbers. Tables and functions are unsupported. Saves are synchronous and not transactional; save on explicit changes, not every frame. External filesystem edits during execution are unsupported.

```lua
local enabled = config.get("monitor", false)
config.set("monitor", true)
local ok, err = config.save()
if not ok then logger.info(err) end
```

## util

| Function | Arguments | Returns | Behaviour |
| --- | --- | --- | --- |
| `util.monotonic_ms()` | None | `integer` | Monotonic milliseconds; use differences for elapsed time. |
| `util.api_version()` | None | `string` | SDK version. |
| `util.clamp(value, low, high)` | `value, low, high: number` | `number` | Clamp to the supplied range; low must not exceed high. |
| `util.lerp(a, b, t)` | `a, b, t: number` | `number` | Linear interpolation; t is not clamped. |
| `util.joaat(text)` | `text: string` up to 4096 bytes | `integer` | ASCII-case-insensitive 32-bit Jenkins one-at-a-time hash. Not a 64-bit model or native key generator. |

## Module imports (`require`)

`require(name: string) -> any` loads a text-only Lua module from `scripts/modules/`. For example, `require("modules.helpers")` resolves `scripts/modules/helpers.lua`. Nested dot-separated identifiers resolve subdirectories. Absolute paths, traversal, binary chunks, external modules and linked paths are not supported. Module source is limited to 256 KiB, names to 200 bytes and segments to 64 ASCII letters, digits or underscores. A module runs once per script state and its result is cached, including false; nil becomes true. Modules share their calling script's globals and budgets, not another script's state. Cycles or previous failed imports raise an error. Reload the parent script to clear its cache. Modules are not standalone entries in the script library. Do not use modules for unrestricted filesystem access.

```lua
local helpers = require("modules.helpers")
logger.info(tostring(helpers.percent(170, 200)))
```

## Compatibility aliases (`game.*`)

All functions below take exactly the same arguments, defaults and return values as the typed equivalent. The linked namespace tables are the canonical specification; old scripts can keep their existing `game.*` calls.

| Compatibility function | Typed equivalent |
| --- | --- |
| `game.player` | [`player.get`](#player) |
| `game.heal` | [`player.heal`](#player) |
| `game.set_ragdoll_allowed` | [`player.set_ragdoll_allowed`](#player) |
| `game.set_seatbelt` | [`player.set_seatbelt`](#player) |
| `game.set_heading` | [`player.set_heading`](#player) |
| `game.clock` | [`world.clock`](#world) |
| `game.set_clock` | [`world.set_clock`](#world) |
| `game.pause_clock` | [`world.pause_clock`](#world) |
| `game.set_weather` | [`world.set_weather`](#world) |
| `game.reset_weather` | [`world.reset_weather`](#world) |
| `game.set_rain` | [`world.set_rain`](#world) |
| `game.set_time_scale` | [`world.set_time_scale`](#world) |
| `game.restore_vitals` | [`player.restore_vitals`](#player) |
| `game.freeze_player` | [`player.freeze`](#player) |
| `game.set_infinite_ammo` | [`weapons.set_infinite_ammo`](#weapons) |
| `game.refill_ammo` | [`weapons.refill_ammo`](#weapons) |
| `game.give_weapon_set` | [`weapons.give_set`](#weapons) |
| `game.give_all_weapons` | [`weapons.give_all`](#weapons) |
| `game.set_health_percent` | [`player.set_health_percent`](#player) |
| `game.set_god_mode` | [`player.set_god_mode`](#player) |
| `game.set_visible` | [`player.set_visible`](#player) |
| `game.clear_wanted` | [`player.clear_wanted`](#player) |
| `game.set_never_wanted` | [`player.set_never_wanted`](#player) |
| `game.teleport` | [`player.teleport`](#player) |
| `game.action_status` | [`player.action_status`](#player) |
| `game.vehicle` | [`vehicle.get`](#vehicle) |
| `game.spawn_vehicle` | [`vehicle.spawn`](#vehicle) |
| `game.vehicle_repair` | [`vehicle.repair`](#vehicle) |
| `game.vehicle_wash` | [`vehicle.wash`](#vehicle) |
| `game.vehicle_dirt` | [`vehicle.set_dirt`](#vehicle) |
| `game.vehicle_door` | [`vehicle.set_door`](#vehicle) |
| `game.vehicle_restore_engine` | [`vehicle.restore_engine`](#vehicle) |
| `game.vehicle_take_ownership` | [`vehicle.take_ownership`](#vehicle) |
| `game.vehicle_auto_repair` | [`vehicle.auto_repair`](#vehicle) |
| `game.vehicle_max_performance` | [`vehicle.max_performance`](#vehicle) |
| `game.vehicle_engine` | [`vehicle.set_engine`](#vehicle) |
| `game.vehicle_protection` | [`vehicle.set_protection`](#vehicle) |
| `game.vehicle_gravity` | [`vehicle.set_gravity`](#vehicle) |
| `game.vehicle_handbrake` | [`vehicle.set_handbrake`](#vehicle) |
| `game.vehicle_ground` | [`vehicle.ground`](#vehicle) |
| `game.vehicle_close_doors` | [`vehicle.close_doors`](#vehicle) |
| `game.vehicle_lights` | [`vehicle.set_lights`](#vehicle) |
| `game.vehicle_speed` | [`vehicle.set_speed`](#vehicle) |
| `game.vehicle_power` | [`vehicle.set_power`](#vehicle) |
| `game.vehicle_top_speed` | [`vehicle.set_top_speed`](#vehicle) |
| `game.vehicle_action_status` | [`vehicle.action_status`](#vehicle) |

## Runtime limits and troubleshooting

| Limit | Value |
| --- | --- |
| Active scripts | 8 |
| Source size | 256 KiB per script, text only |
| Lua allocator memory | 8 MiB per state |
| Registered tasks | 16 per script instance (cancelled slots reclaimed after dispatch) |
| Instruction budget | 50,000 per load, callback or coroutine resume |
| Widgets / HUD calls | 128 each per draw path |
| Standalone windows | One per script; menu must be open |
| Child/table nesting | 8 scopes |
| Console | Last 256 messages |

The runtime opens base, table, string, math and UTF-8 libraries, with `dofile`, `loadfile`, `load`, `collectgarbage`, `pcall`, `xpcall`, `print` and `setmetatable` removed. No `os`, `io`, `package`, `debug`, raw coroutine library, arbitrary filesystem access or unrestricted native dispatch. These are development guardrails, **not a hardened security sandbox**; run trusted scripts only. C/native work is not necessarily interruptible by Lua instruction limits.

A failing task is removed; a failing draw or event callback is disabled until reload. Errors appear in the console and notification queue. If no player data is returned, check the bridge status and capabilities before issuing actions. If a script stops updating when the host is inactive, wait until it resumes rather than adding a busy loop.

The API does not expose memory addresses, direct native hashes, stat writes or unrestricted external modules (restricted modules and per-script settings are supported). ScriptHook VI is a native-development reference; the API described here is AuroraVI's own scripting interface. See [source architecture](../architecture/CODE_LAYOUT.md) for native validation and implementation details.


## g_natives

See [Native dictionary](NATIVE_DICTIONARY.md) for complete signatures, examples, counts and provenance. The dictionary is read-only reference metadata and does not expose native execution or runtime addresses. `game.supports("g_natives")` indicates an edition is selected; `game.supports("g_imgui")` and `game.supports("g_draw")` indicate shared rendering APIs exist.

### Reference SDK and menu lifecycle (v0.6.0)

`g_globals` and `g_locals` expose offline symbolic reference documents, not live script memory. `g_stats.snapshot()` is the existing `stats.snapshot()` under its new primary namespace. `MenuRef:remove()` and `MenuRef:is_valid()` support individual control removal and reuse of active slots. See [Reference SDK](REFERENCE_SDK.md) for signatures, limits and examples.

### Native-style snapshot views (v0.6.1)

See [Native views](NATIVE_VIEWS.md).
