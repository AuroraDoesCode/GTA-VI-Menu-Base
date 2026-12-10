# Enhanced local feature editors

The second feature batch builds on the category-based preset library. These are C++20 header-only local editing and lookup utilities. They do not execute game commands, query game memory or register new GUI pages. The existing preset file formats are unchanged.

| Category | Header (relative to `src/games/gta_v_common/features/`) | Local operations |
| --- | --- | --- |
| Player | `player/outfit_editor.hpp` | Clothing and prop slot names, bounds-checked edits using caller-supplied local limits, merge same-model outfits while retaining hair if requested |
| Vehicle | `vehicle/model_catalog.hpp` | Search or test membership of 935 unique model names from the supplied source snapshot |
| Vehicle | `vehicle/style_catalog.hpp` | Select and validate 13 plate styles, 13 wheel styles and seven window tints in saved presets |
| World | `world/weather_catalog.hpp` | Look up 17 weather choices by label or identifier, update a local preset |

Include `games/gta_v_common/features/features.hpp` to access the modules. They use the existing `Outfit`, `VehiclePreset` and `WorldPreset` structures. Editing functions return false without modifying the preset if validation fails. Outfit editing clamps drawable and texture selections to the caller's supplied bounds; bounds are not queried or guaranteed to describe an installed game build. The saved model list is not a guarantee of availability in story mode. Style selection supports the listed choices only; previously stored numeric preset values remain loadable according to the original codec rules. Weather selection stores the display label for consistency with the current preset format.

## Tests

Configure a portable build with `cmake -S . -B build-local -DAURORA_BUILD_LUA_RUNTIME=OFF`, then build `aurora_feature_editor_tests` and `aurora_feature_preset_tests`. Run `ctest --test-dir build-local -R aurora_feature_ --output-on-failure`.

The tests cover lookup, input bounds, rejection without mutation, outfit merging, and existing preset persistence. The source folder remains optional in CMake. No gameplay runtime or Windows DLL test is performed by these tests.

## Reference provenance

The supplied YimMenuV2 Enhanced archive provides model names (`src/game/gta/data/Vehicles.hpp`), style labels (`src/game/gta/data/ModNames.hpp`, `VehicleValues.hpp`), outfit slot labels and bounds-editing ideas (`src/game/backend/Outfit.hpp`, `Outfit.cpp`), and weather choices (`src/game/features/world/Weather.cpp`). The local editor code is newly written; gameplay implementation is not copied. See `THIRD_PARTY.md` and `licenses/YimMenuV2-GPL-2.0.txt`.
