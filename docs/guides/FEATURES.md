# Gameplay and interface features

[Back to README](../../README.md) · [Lua API](../sdk/LUA_API.md)

Use offline story mode only; there is no independently validated multiplayer detection. Back up saves. Most actions are one-shot native requests; accepted and completed requests do not necessarily prove physical effects. Restore settings before changing characters, vehicles, unloading or starting missions. Faults and forced shutdowns can prevent restoration.

## Player and weapons

Restore health uses the sampled maximum. Restore vitals reads available maxima and attempts to restore health and six vitals; specific armour/vital identities are not guaranteed. God mode, visibility, ragdoll, seatbelt, freeze and heading are typed controls. Heading, teleport and freeze require an on-foot player. Teleport coordinates are bounded but are not ground/collision checked. One saved location persists in preferences; Undo Last Teleport uses a separate session-local pre-teleport position from the same character. Clean player clears blood and wetness via two optional handlers. Auto heal refreshes injured living characters at most once per second; it stops on character change or death.

Clear Wanted attempts to clear stars and residual score, including optional police-report cancellation. The latter is not proof of persistent crime-record removal. Never Wanted saves the previous positive maximum wanted level, sets the cap to zero and verifies it. It attempts cleanup on activation; disabling restores the saved cap if still owned. If another system changes the cap to nonzero, Aurora relinquishes control. A cap already at zero is not claimed. Regional bounty, vehicle heat and witness suppression are not implemented. Disable Never Wanted before missions or exit.

Unlimited ammo uses the infinite-clip native, refreshed at most twice per second for the selected character; it is not verified infinite reserve ammunition. Refill ammo is separate. Give All requests four weapon collections, not a verified exhaustive inventory. Collections may replace existing inventory.

## Vehicles

The 327-model catalog has 24 reference-derived classes; class labels are not live native queries. Search by class/name/hash. Favourites persist in preferences. Recent verified spawns (up to 24 distinct models) and respawn-last selection are session-local. Manual 64-bit keys are supported.

Spawning requires the player on foot, an available backend and no pending spawn. Model streaming and creation are asynchronous. Aurora validates the returned entity/model, attempts player-owned and not-stolen flags once, then optionally settles the vehicle on the ground and enters the driver's seat. Ground placement tries at most four times within two seconds. Disable it for watercraft, aircraft and trains. No collision clearance is implemented. Ownership flags alone do not prove permanent registration or sale eligibility.

Current Vehicle and Tuning offer repair, wash, dirt, doors, lock/unlock, lights, engine, protection, gravity, handbrake, forward speed, engine power and top speed. Auto protection refreshes once per second on the current vehicle; disable it before exit, since applied protection flags can remain after the refresh stops. Engine and body health are raw native units. Auto repair runs roughly once per second for the exact current vehicle and stops on a change or invalid sample/fault. Max Performance requests repair, power 5x, top speed +40% and protection; restore power to 1, top speed to 0 and disable protection to undo the requested changes. Original engine settings are not captured. Cosmetic part/paint editing is not implemented.

## World

Clock readback, hour/minute setting, time presets, clock freeze/resume, 11 weather choices, weather reset, rain intensity and game speed are available where their anchors validate. Weather, rain and game speed are one-shot requests. Optional maintained weather and speed requests refresh once per second; disabling returns weather to game control or requests speed 1.0. These are not exact original-state restoration. Reset weather returns control to the game; rain 0 requests no rain, not necessarily the original setting.

## UI and notifications

The independent composition renderer supports F7, keyboard focus, mouse-wheel scrolling and frame-generation-compatible presentation. Notifications appear in the top-right of the game client when the menu is visible, with 24 px margins, up to three cards, 4.2 seconds lifetime and optional fades. Expiry continues while hidden. Settings controls enable, animation, preview, clear, optional closed-menu notifications and a bottom-left speedometer. Appearance preferences, favourites, one saved location and explicitly selected script autoload entries persist in preferences.cfg. The file is generated on change; no gameplay toggles are persisted. Notifications and speedometer are display-only. Cross-thread click-through is not guaranteed on Windows.

Stats editing is documented in [its own guide](STATS_EDITOR.md). See [Lua API](../sdk/LUA_API.md) for every supported script function and its accepted parameters.
