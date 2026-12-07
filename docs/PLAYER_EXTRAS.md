# Player extras (0.4.11)
Offline story mode only. Same automatic startup and supported build as 0.4.10. Back up saves; new native calls are experimental.

Player / Weapons: unlimited ammo/no reload uses SET_PED_INFINITE_AMMO_CLIP, not a verified reserve-ammo setter. Refreshes at most twice per second on the same sampled ped while requested. Turn off before switching characters/unloading. Refill current weapon is separate. Give all weapon sets requests Basic, Gunslinger, Heavy and Stealth in order, stopping on failure. The reference does not prove whether these add or replace inventory, or cover all weapons. No inventory readback is implemented. Try one collection first.

Player / Abilities: seatbelt apply/reset and heading 0–360 on foot. These are one-shot actions with explicit reset; original seatbelt mode is not read. Restore before missions. Police/NPC ignore and stamina are intentionally deferred due to conflicting reference names/semantics.

Lua typed requests (boolean return means queued, not confirmed):
```lua
game.set_infinite_ammo(true)
game.set_infinite_ammo(false)
game.refill_ammo()
game.give_weapon_set(0) -- 0 Basic, 1 Gunslinger, 2 Heavy, 3 Stealth
game.give_all_weapons() -- all four collections, not all inventory items
game.set_seatbelt(true)
game.set_seatbelt(false)
game.set_heading(180)
game.action_status()
```
`game.player().player_extra_mask` uses bits 0 seatbelt, 1 heading, 2 infinite clip, 3 refill, 4 collections. `infinite_ammo_requested` describes the requested state, not engine readback. All native calls remain on the validated script callback. No automatic grants. Optional missing/mismatched anchors disable their specific actions, as do caught faults.

References: ViceHook menu and SDK, Menyoo weapon controls, ScriptHook VI native table and loadout TSV, GTA6Master handler TSV. Five hash/RVA pairs cross-checked; semantic claims are still reference-derived. Portable tests exercise packing, validation and collection dispatch; Windows compilation and live gameplay are not verified.
