# AuroraVI 0.4.3 — vehicle preview

Offline story mode only. Preserve a save and the known-working 0.4.2 DLL. No game assets are included. Requires the already-validated Scarlett 1.0.2.1 mapped image (PE timestamp 1794606036). The renderer and the existing player API are unchanged.

## Setup

In 0.4.4 and newer, composition and `native-vehicle` are built-in defaults; the configuration files described below are optional overrides. See [AUTOMATIC_STARTUP.md](AUTOMATIC_STARTUP.md).

Build the independent target with `cmake --build build-independent --config Release`. If building from a fresh extraction configure first with `cmake -S . -B build-independent -G "Visual Studio 17 2022" -A x64 -DAURORA_BUILD_GAME_PROXY=OFF`. Replace the DLL and keep the configuration in the `AuroraVI` folder beside it. `dll_mode.txt`: `composition`; `game_mode.txt`: `native-vehicle`. `native-player` remains available as the previous mode. Restart the game rather than unloading a live DLL.

## Vehicle modifier

Sit in a vehicle and open Vehicles. The current 128-bit entity reference is captured when you request an action and compared again on the script callback. Model keys are 64-bit. Engine/body health are displayed in raw native units because the reference projects disagree on normalization. Speed readout is m/s converted to km/h in the UI. Repair, wash, set on wheels, engine on/off, door closing, lights, protection (invincible/strong/tyres/visible damage), gravity, handbrake, forward speed, one-shot engine power and one-shot top-speed changes are implemented. No permanent holding loops. Return protection, gravity, handbrake and performance settings to normal before exiting the vehicle or entering missions. A successful native return does not prove that the requested effect took place. Some functions may require the player to be the driver; power may need repeated calls in a later version. No guarantee of exact original flag restoration.

## Spawner (experimental)

Stand on foot in a large empty area, away from traffic, water and mission scenes. Select a model from the 327 names in the supplied names.json or paste a full 64-bit hexadecimal key. Catalog labels are reference data, not proof that every model is available. You can copy the current vehicle key from the modifier. Choose whether to request seating after spawn. Start with an ordinary car and seating disabled.

The request is serialized with a separate bounded action queue and model validity is checked using IS_MODEL_A_VEHICLE. The callback requests model streaming; polls loaded state; obtains the actual player's forward vector; and requests a spawn about 8 m ahead, 0.5 m above the player's Z. No collision clearance query yet, so manually choose a safe spot. In 0.4.6 the default land-vehicle placement option unfreezes the verified entity and calls SET_VEHICLE_ON_GROUND_PROPERLY on subsequent callbacks (up to four attempts within two seconds). Automatic seating waits until accepted; a false return is not treated as confirmed ground contact. Disable this option for boats, aircraft and trains. No deletion of existing vehicles, automatic cleanup, or retry after a fault. The task token is resolved by type hash from the calling program's current type ranges, not by hardcoding 2810. The 96-byte descriptor and two trailing cells are packed as 14 64-bit cells. The returned task is pinned with the reference-derived build-specific helper; polling resolves the strong slot again rather than retaining a moving GC pointer. Only status 5 releases a pin. The task result must be non-error, have a live entity and match the requested full model key. Optional driver seat request is made only if the same player remains on foot. Seating itself is not verified by that return. The streaming request is released on completion or a pre-creation timeout. A running, unresolved or quarantined task remains pinned rather than freeing it early; restart the game if it cannot finish. The helpers have image/executable-page checks, not byte-signature or independent live validation. Script-context selection uses validated vtable/function addresses and the current script program/heap. Some programs lack the vehicle task type; the spawn will be rejected rather than choosing a different script or forcing the type. The task lifetime adapter has not been exercised against live Darner yet.

## Typed Lua API

All calls enqueue a request and return true if accepted, not whether the game operation succeeded. `game.vehicle()` returns nil if no fresh current vehicle exists or a table with `model` (16 hex digits), `speed` (m/s), `engine_health`, `body_health`. Use a string for the key; do not convert a 64-bit key into a floating-point Lua number.

```lua
local v = game.vehicle()
if v then
    game.vehicle_repair()
    game.vehicle_wash()
end
-- From a button, on foot in an open area, using a known full model key:
-- game.spawn_vehicle("<16 hex digits>", false)
local message, busy, completed, failed = game.vehicle_action_status()
```

`game.vehicle_engine(bool)`, `game.vehicle_protection(bool)`, `game.vehicle_gravity(bool)`, `game.vehicle_handbrake(bool)`, `game.vehicle_ground()`, `game.vehicle_close_doors()`, `game.vehicle_lights(0..3)`, `game.vehicle_speed(0..80)`, `game.vehicle_power(1..5)`, `game.vehicle_top_speed(0..100)`. `game.spawn_vehicle(hex_string, optional_warp_bool, optional_ground_bool_default_true)`. See `scripts/vehicle_tools.lua`. No unrestricted hash dispatch.

## Reference comparison and decisions

- Menyoo DX12 `src/hook.rs` (`start_vehicle_spawn_ex`, `step_pending_vehicle_spawn`, `scan_vehicle_lsc_mods`, `apply_vehicle_lsc_item`), `src/menu.rs` and `src/names.rs`: searchable model names, async model streaming, optional warp, live category/item scanning and engine-specific customization. Its cheat-vehicle spawner and direct entity/item calls are different from this native backend. The new implementation takes the UI and lifecycle ideas, not the Rust hooks or offsets.
- ViceHook `docs/SPAWNING.md`, `src/spawn.cpp`, `sdk/inc/natives.h`: confirmed moving task, runtime per-program task token, pin/unpin helpers, 14-cell vehicle creation and typed vehicle functions. Its research reports heap corruption when tasks are released before completion. Aurora uses a separately written polling state machine rather than waiting on a fiber.
- ScriptHook VI `docs/NATIVEDB.md`, `samples/trainer/trainer.hpp`, `sdk/include/shvi/natives_full.hpp`: independently documents full 64-bit model keys, async creation wrapper, typed vehicle controls. GPL source is not bundled or copied; only documented ABI facts used.
- Kerosene `src/vehicles.cpp`, `src/game.cpp`: model loading before creation, clear-space and current model capture, power/repair/boost; explicitly reports custom paint and parts unavailable outside the shop in this build. Aurora does not reuse its larger collision/cleanup path yet.
- GTA6Master `analysis/native-handlers-scarlett-1.0.2.1.tsv`, `src/trainer_features.cpp`: handler RVAs for all 26 added anchors, reference for damage and item-based parts. Some guessed names differ, so compare by exact 64-bit hash; e.g. ViceHook/SHVI agree on the two-GUID-cell GET_VEHICLE_PED_IS_USING and seat native hash.
- GTAVI Native Database `natives.txt`, GHST Trainer `crates/ghst-trainer/src/game_actions/nat.rs` and `more.rs`: independent signature/name and modifier coverage checks; engine/body health scaling is not assumed.
- GTA6 Mod SDK `src/game/vehicles.cpp`, GTA6 Cheat Menu `src/mod.cpp`: model descriptor approach is marked disabled in the supplied SDK and its menu hides spawning. Not adopted.
- GTA6 Modding SDK `examples/python/vehicle_spawner.py`: useful API layout, mock-world example only, model is explicitly a placeholder. Not treated as live proof.
- User-supplied `names.json`, `vehicles` section: 327 model-key/display-name entries; sorted and represented as a compact catalog. Names are not individually live-validated.

Paint, wheels, spoilers, liveries, engine/brake/suspension parts and dynamic LSC item discovery are a separate future integration. Menyoo uses underlying MetaVehicle category/item functions with entity IDs and engine-owned arrays, not generic GTA V SET_VEHICLE_MOD or RGB colour setters. GTA6Master has targeted item-based operations, but no general verified catalog/readback flow in Aurora. No fabricated upgrade slots or ineffective Max Out button.

## Test order

1. Verify all `Vehicle anchor: ... match` lines. Confirm `Vehicle modifier anchors matched` and `Vehicle async spawner armed`.
2. Enter an ordinary car, confirm model and speed, use Repair and Wash. Test other modifiers separately. Check logs after each.
3. Exit the car, copy/choose a known model, stand in open space, request one spawn without warp. Expected messages: `requesting vehicle model`, `creation task pinned; waiting for result`, `vehicle spawned; model verified; settling onto ground`, then `vehicle spawned; ground placement accepted`. With placement disabled, the old completion messages remain. If unavailable type, model reject, timeout, or fault, send the complete latest log. Do not spam or retry blocked tasks.
4. Verify optional seating and Lua functions only after the baseline spawn is working.

Portable tests cover descriptor ABI, modifier packing, vehicle snapshot/key parser, input limits and terminal-status predicate. Windows compilation, actual task creation, TLS/GC adapter and real vehicle effect/Lua integration remain unverified. No test of live frame generation is claimed for this revision.

### 0.4.7 additions
`game.vehicle_dirt(level)` accepts 0–1 (conservative normalized range; native scale not yet verified); `game.vehicle_door(index, open)` accepts integer 0–5 and boolean; `game.vehicle_restore_engine()` requests 1000 engine-health units. Optional `game.vehicle().doors_available` and `.engine_restore_available` indicate matched handlers, not physical effects. All require the same current vehicle; unavailable requests return false. Door labels and dirt bounds are reference-derived and live-unverified.
