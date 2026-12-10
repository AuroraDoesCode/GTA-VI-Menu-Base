# Native dictionary — v0.5.8

`g_natives` exposes static metadata for the selected edition. It does not require a valid player snapshot or any native backend readiness. No invocation, memory addresses, handler lookup, translated runtime mappings, or arbitrary game access is exposed. The underlying dictionaries are immutable; Lua receives independent copies. A dictionary entry is not evidence that a native is supported on the installed game build.

| Edition | Entries | Provenance |
|---|---:|---|
| GTA V Legacy | 6,568 | Supplied `Stand-OSS-senpai/Stand/natives.hpp`, generated 2023-12-19 from alloc8or NativeDB. Older snapshot, not current build verification. |
| GTA V Enhanced | 6,720 | Supplied `YimMenuV2-enhanced/src/game/gta/invoker/natives_gen9.json`, archive timestamp 2026-11-26. Reference identifiers, not translated current runtime hashes. |
| GTA VI | 6,844 | Supplied `GTAVI-Native-Database-main/natives.json`, archive timestamp 2026-12-06. Includes three hashless wrappers and duplicate reference hashes. |

All source entries are retained, including duplicates and hashless wrappers. Metadata is limited to namespace, name, reference hash, return type, parameter names/types and wrapper target when present. Source comments, implementation code, parameter defaults and old-name aliases are not imported. Hash strings are normalized to 16 hexadecimal digits with `0x` prefix, preserving all 64 bits. Missing hashes are `nil`. The dictionary is sorted by namespace, name and hash. There is no automatic fallback to another edition's data.

## API

| Function | Returns | Notes |
|---|---|---|
| `g_natives.count()` | integer | Total reference entries, not validated handlers. |
| `g_natives.source()` | string | Source snapshot description. |
| `g_natives.namespaces()` | string array | Sorted unique namespace names. |
| `g_natives.list(offset?, limit?, namespace?)` | rows, total, next_offset | Offset zero-based, default 0. Limit 1–64, default 32. Optional exact namespace filter. |
| `g_natives.search(query, offset?, limit?)` | rows, total, next_offset | Case-insensitive substring in name, namespace or hash; exact qualified name also works. |
| `g_natives.find(name)` | row or nil, reason? | Case-insensitive exact name or `NAMESPACE::NAME`. Ambiguous results return nil and a reason. |
| `g_natives.get(hash)` | row or nil, reason? | Hex string, optional 0x prefix. Duplicates return nil and a reason. |
| `g_natives.exists(name)` | boolean | Whether at least one matching name exists. |
| `g_natives.signature(name)` | string or nil, reason? | Human-readable signature, not executable Lua. |
| `g_natives.is_supported(name)` | false or nil, reason? | False if absent, nil if present but runtime support not individually established. Use `game.supports()` for typed capability checks. |

Queries are limited to 128 bytes without embedded NUL. `next_offset` is nil on the final page. An unknown target has an empty dictionary. Namespace and name matching are ASCII case-insensitive.

```lua
local entry, reason = g_natives.find("ENTITY::GET_ENTITY_HEALTH")
if entry then
    logger.info(g_natives.signature("ENTITY::GET_ENTITY_HEALTH"))
    logger.info(entry.hash or "no reference hash")
    for _, p in ipairs(entry.params) do
        logger.info(p.type .. " " .. p.name)
    end
else
    logger.info(reason)
end
local rows, total, next_offset = g_natives.search("HEALTH", 0, 16)
```

## Native Explorer

Load `native_explorer.lua` from Lua → Library. Select the running script to open the search UI. Results are paginated, and selecting a result displays its signature fields. This is a Lua workspace tool, not a new built-in tab. The existing main-menu drawing context and widget budget apply.

## Build and regeneration

`src/native_dictionary_data.inc` is embedded into the common C++ runtime. No additional runtime file or dependency is needed. `tools/generate_native_dictionary.py` regenerates the metadata from the three supplied ZIP archives in Legacy, Enhanced, VI order. The source snapshots and identifiers above should be retained in credits. The embedded metadata does not update automatically after game updates.

The `g_imgui` namespace is the preferred name for the existing immediate-mode widget API; `ui` remains the same table. `g_draw` and advanced ImGui windows were added in v0.5.9. Offline symbolic globals/locals reference catalogs were added in v0.6.0; see [Reference SDK](REFERENCE_SDK.md).
