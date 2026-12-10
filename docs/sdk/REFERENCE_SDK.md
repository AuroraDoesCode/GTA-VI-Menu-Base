# Offline reference SDK — 0.6.0

`g_globals` and `g_locals` browse **user-supplied symbolic reference documents**. They do not read or write live game memory, resolve script offsets, or provide engine access. No current-build game global/local database is bundled. The example uses invented entries. `g_stats` is the primary name for the existing typed stats editor snapshot, and `stats` remains an alias.

Each script owns independent global and local catalogs. Load a document with `edition` (`legacy` or `enhanced`), `build`, `source`, and `entries` (up to 256). Each entry has `name`, `type`, optional `description`, and, for locals, a required `script`. Duplicate symbolic names within a scope are rejected. A failed load preserves the prior catalog. Data is copied, not retained by reference. The build is a document label, not verified compatibility.

| Function | Behaviour |
|---|---|
| `load_reference(document)` | Replace the catalog and return its size |
| `source()` | Provenance, edition match, and `live=false` |
| `count()` | Entry count |
| `list(offset?, limit?)` | Return copied rows and total count; offset zero-based, default limit 32, max 64 |
| `search(query, offset?, limit?)` | Case-insensitive literal name/description search; returns rows and matching count |
| `find(name)` | Exact symbolic lookup, or nil |
| `clear()` | Empty the current catalog |

Local `list` and `search` accept an optional trailing script-name filter; local `find(name, script)` requires the script name. Global calls do not take a script filter. See `scripts/reference_example.lua` for synthetic data and a UI example. Neither catalog depends on the native backend.

`MenuRef:remove()` removes a non-root control and its descendants; removed references become invalid, and the active-control slots are reusable. Calling remove twice returns false. `MenuRef:is_valid()` tests whether the reference remains active. Stable widget IDs are never recycled during a script's lifetime. Rendering takes a child snapshot so removal in callbacks does not skip siblings.
