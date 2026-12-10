# Story-mode stats editor

[Back to README](../../README.md) · [Lua API](../sdk/LUA_API.md#stats)

Back up your save before editing. Use only in offline story mode. There is no automatic save request; normal game saves/autosaves may persist changes.

1. Open Stats in the navigation rail. Filter the 214-name catalog by category, search for a name or hash, or enter a hexadecimal base hash manually.
2. Select **Find live scopes**. Choose an actual permission/prefix combination returned by the live lookup. P0–P4 are prefix slots, not verified character names. The bounded search can return partial results (up to 64 matches, 4096 groups, approximately 25 ms).
3. Select the known value type: integer, float or boolean. A name does not establish its type, and successful native return does not prove the selected type is correct.
4. Read the current value. Edit the new value and explicitly confirm **Apply & verify**. Reset Edit restores the displayed value without writing. Changing the edit clears confirmation.
5. The callback rechecks identity, scope membership, type and read token, compares the old value, calls the setter and reads back. A stale or changed value is rejected. A failed readback does not guarantee that no write occurred.

There is no bulk write, raw-memory edit or script-based stat mutation. Lua's `stats.snapshot()` only observes the latest editor result. A native fault disables the stat backend. Re-read and restore manually, or recover your save backup if necessary.
