# Story mode Stats editor (0.4.8)

Use in solo story mode only; this preview has no independently validated multiplayer detection. Back up the save first. The game may persist changes through normal saves/autosaves. Aurora does not call an explicit save native.

1. Open Stats in navigation (between Player and Vehicles).
2. Search the 214 base names from the supplied `names.json`, or enter a hexadecimal base hash.
3. Find live scopes. The game callback searches the live map for the base hash. Select the exact permission/prefix combination. P0–P4 correspond to the reference layout's active prefix slots, not verified character names. The scan is bounded (64 results, 4096 groups, approximately 25 ms) and can report partial results. No guessed prefix or permission keys are synthesized.
4. Select the independently known type (integer, float or boolean). Names do not establish the type, and native success does not prove the selected type is correct.
5. Read current value. Edit, check the explicit confirmation and apply. The request is tied to the selected ID, type, read token and player identity. On the game script callback it rechecks map membership, validates the ID, rereads the old value, refuses changed values, calls the typed setter and reads back. No batch writes, raw memory writes, automatic stat changes or Lua stat functions are added.

The map address and layout derive from the supplied Menyoo RVA table and trainer source. The 12-byte CStatId structure and pointer/return ABI are reference-derived, not yet tested in Darner. Seven handler anchors match GTA6Master's Scarlett TSV and ViceHook's hash/RVA table; the Modding SDK's cross-title hash aliases are not used in discovery. A native fault disables only the stat backend. A failed readback does not guarantee no write occurred. Re-read and restore manually or recover your backup if needed.

Keep 0.4.7 as fallback. Build normally (`cmake --build build-independent --config Release`). Native modes and startup overrides are unchanged. `game_mode.txt` containing `off` disables the native bridge for troubleshooting. No configuration file required for normal startup.
