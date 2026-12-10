# Native-style snapshot views (0.6.1)

Aurora exposes a small native-style facade as global `ENTITY`, `VEHICLE`, and `CLOCK` tables. It uses the existing typed sampled-data APIs, not a new engine invoker. It is shared by Legacy, Enhanced and VI, with availability determined by the active backend. No new gameplay capabilities are enabled by this revision.

```lua
local p = g_native_views.local_player()
local hp, reason = ENTITY.GET_ENTITY_HEALTH(p)
logger.info(hp ~= nil and tostring(hp) or reason)
```

## Supported views

| Function | Arguments | Result |
|---|---|---|
| `g_native_views.local_player()` | none | opaque current-player subject token |
| `g_native_views.current_vehicle()` | none | opaque current-vehicle subject token |
| `ENTITY.GET_ENTITY_HEALTH(subject)` | local-player token | number or nil, reason |
| `ENTITY.GET_ENTITY_MAX_HEALTH(subject)` | local-player token | number or nil, reason |
| `ENTITY.GET_ENTITY_HEADING(subject)` | local-player token | number or nil, reason |
| `ENTITY.GET_ENTITY_COORDS(subject)` | local-player token | x/y/z table or nil, reason |
| `VEHICLE.GET_VEHICLE_ENGINE_HEALTH(subject)` | current-vehicle token | number or nil, reason |
| `VEHICLE.GET_VEHICLE_BODY_HEALTH(subject)` | current-vehicle token | number or nil, reason |
| `CLOCK.GET_CLOCK_HOURS()` | none | integer or nil, reason |
| `CLOCK.GET_CLOCK_MINUTES()` | none | integer or nil, reason |
| `g_natives.binding(name)` | dictionary name, preferably namespace-qualified | table with `listed`, `kind`, optional `reference`, optional `reason` |

`kind` is `snapshot` or `none`; it does not guarantee current availability or a synchronous engine call. Tokens are not engine handles, and they refer to the current sampled subject rather than a persistent entity identity. Snapshot semantics and argument lists deliberately differ from actual native signatures. The dictionary retains original reference signatures for inspection. Arbitrary engine calls, live entity deletion, and direct memory access are not implemented by this SDK.

## Reference design comparison

The supplied Legacy reference groups generated C++ Lua bindings in namespace-specific files under `src/lua/natives/`. The Enhanced reference provides generated namespace definitions in `docs/natives.lua`. Aurora borrows the organization, not either project's dispatch code. Existing edition-specific game backends are unchanged. No additional runtime dependency is required.

## Verification

`python3 tools/test_bootstraps.py` exercises the embedded reference, menu, and native-view Lua chunks against mocked host APIs with a local Lua 5.4 library. This does not test the Windows host or live native execution.
