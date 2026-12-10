# Enhanced feature modules — local preset management

This is a data-only feature addition to Aurora v0.6.1 Legacy interface and tests baseline. It keeps the existing UI and game backends unchanged. The category structure is inspired by the YimMenu V2 Enhanced source reference; these implementations are new portable C++20 code, not copied YimMenu source.

## Modules

| Category | Header | Implemented |
| --- | --- | --- |
| Player | `features/player/outfits.hpp` | Clothing and prop preset data, editable hair inclusion flag, saved outfit collections |
| Vehicle | `features/vehicle/saved_vehicles.hpp` | Vehicle appearance and modification preset data including colours, plate, wheels, extras, neon and tyres |
| Teleport | `features/teleport/saved_locations.hpp` | Named coordinate and orientation bookmarks |
| World | `features/world/world_presets.hpp` | Named time/weather presets |
| Common | `features/common/catalog.hpp` | Validated insert/update, lookup, category filtering, case-insensitive ASCII name search, rename, delete and stream save/load |

All headers are under `src/games/gta_v_common/`. The aggregate `features/features.hpp` exposes `PresetLibrary`. Catalog data is held by the owning caller. `put` inserts or updates; `find` returns a pointer valid until the relevant entry is changed or the catalog is reloaded. `save` and `load` use explicitly supplied C++ streams, e.g. file streams for local persistence. The new versioned text format is Aurora-specific, not YimMenu JSON-compatible. The catalog has a 1024-entry bound, a 16 KiB input record bound, and all-or-nothing in-memory loading. Use separate file-level handling if atomic disk updates are required. Slot limits in the data codec are format bounds, not game-model validation.

## Integration and scope

The feature code is header-only. The existing dashboard, Lua runtime, native provider, invocation implementation and gameplay backend are not modified. These modules do not read from or apply data to game entities; there are no new controls, native calls, hooks or online features. Other YimMenu gameplay features have not been ported. No claim of live gameplay functionality or YimMenu format compatibility is made.

The existing Aurora project can configure with the feature and test folders present or absent. To add just this pack to another compatible source tree, copy `src/` and `tests/` into the corresponding existing directories without replacing unrelated files. Inside the top-level `if(BUILD_TESTING)` block, add:

```cmake
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/features/CMakeLists.txt" AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/games/gta_v_common/features/features.hpp")
  add_subdirectory(tests/features)
endif()
```

The full updated archive already includes that change. Build the portable test target with:

```sh
cmake -S . -B build-features -DAURORA_BUILD_LUA_RUNTIME=OFF
cmake --build build-features --target aurora_feature_preset_tests
ctest --test-dir build-features -R '^aurora_feature_presets$' --output-on-failure
```

The 146 checks cover CRUD, case-insensitive lookup and search, category filtering, data round trips, malformed/oversized/duplicate records, rollback on failed load, and model ID parsing. Built with GCC C++20 including warnings-as-errors and via Aurora CMake. Windows DLL not built or tested.
