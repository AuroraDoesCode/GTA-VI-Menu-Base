# Aurora cross-game SDK (integrated in v0.6.1)

A shared, offline reference and mathematics SDK for GTA V Legacy, Enhanced and the VI development target. No DLL rebuild, native dispatcher, game hook or raw memory interface is included. This add-on does not upgrade the version displayed in Aurora itself.

## Install

The universal and edition-specific host builds already stage the modules and examples. The manual steps below are useful for existing deployments.

1. Copy the contents of `scripts/` into the existing `scripts/` directory under the appropriate Aurora edition data directory (`AuroraVLegacy`, `AuroraVEnhanced` or `AuroraVI`). Preserve the `modules/` subdirectory. Repeat for each edition you use.
2. Load `crossgame_sdk_example.lua` in the Aurora Lua library. Its controls demonstrate vector mathematics, historical enum lookup and active native reference inspection.
3. Copy `sdk/crossgame_modules.lua` into the project's editor SDK directory if desired. It is annotation-only; do not load it as a game script.

## API

```lua
local g_types = require('modules.g_types')
local g_enums = require('modules.g_enums')
local compat = require('modules.native_compat')

local a = g_types.vec3(3, 4, 0)
logger.info(tostring(g_types.length(a))) -- 5
logger.info(tostring(g_enums.get('eControl', 'ControlJump'))) -- historical value 22
local ref, reason = compat.inspect('ENTITY::GET_ENTITY_HEALTH')
if ref then logger.info(ref.signature or 'Signature unavailable') end
```

The module names are local aliases, not automatically registered globals. `g_types` uses ordinary Lua tables, not the engine's native vector ABI. Vector components are finite floating point numbers. Operations return new vectors; zero-vector normalization returns nil and a reason. `g_enums` contains historical constants, not verified active-build values. Its group listing returns a copy. `compat.inspect` returns active edition metadata and the v0.6.1 binding classification when present, not an engine call or proof of runtime availability. On v0.6.0 the binding classification is `unknown`.

## Cross-edition audit

`docs/reports/signature_comparison.csv` contains qualified names and reference signature text from the uploaded 2016 SDK and the three embedded Aurora dictionaries. `docs/reports/comparison_summary.json` contains counts. The comparison is deliberately conservative: exact qualified names and unique exact return/parameter type spellings after removing whitespace, ignoring argument names. It does not reconcile aliases or infer ABI compatibility. A missing name may have been renamed, rather than removed. A matching signature is not a validated native binding. No runtime mappings or executable wrappers are generated.

## Sources and attribution

- Uploaded Script Hook V SDK headers, Alexander Blade, 2015–2016, http://dev-c.com — `enums.h` historical constants, `natives.h` signatures, `types.h` reference data types. The two uploaded native headers are identical. The imported SDK interface in `main.h` and `nativeCaller.h` are reference only; their invocation implementation is not copied.
- Aurora v0.6.1 embedded native dictionary, with its existing provenance: Stand/alloc8or Legacy snapshot (2023-12-19), supplied YimMenuV2 Enhanced metadata (archive timestamp 2026-11-26), supplied GTA VI Native Database (archive timestamp 2026-12-06). Retain upstream notices from the original archives and Aurora's THIRD_PARTY.md and licenses directory. This add-on does not redistribute those source archives.

## Validation

`python tools/test_modules.py` passed using the installed Lua 5.4 shared library. It exercises vector calculations, invalid numbers, zero vectors, the enum catalog and mocked three-edition metadata interfaces. The example and annotation file parse successfully. These tests are not full Aurora integration, Windows or live-game tests. The add-on deliberately leaves the Enhanced readiness issue, Legacy backend and existing VI implementation unchanged.
