# GTA V shared local feature modules

Baseline: Aurora-v0.6.1-Legacy-Native-Integration.zip. Project version retained as 0.6.1.

## Changes and rationale

Moved the 16 existing data-only feature headers from `src/games/gta_v_enhanced/features/` into `src/games/gta_v_common/features/`. Both editions now reference the same C++ types and implementation. Category folders are retained: player, weapons, vehicle, teleport, world, common. Existing Enhanced include paths and namespace remain source compatible via forwarding headers and a namespace alias. Legacy has matching forwarding headers and its own namespace alias. The canonical namespace is `aurora::gta_v_common::features`. No library instance or preset storage is implicitly shared: callers own their instances. Existing serialized data formats and algorithms are unchanged. The vehicle catalogue originated from an Enhanced reference; availability of its entries on Legacy is not verified.

The four previous feature tests now use the canonical common headers. A fifth test verifies the two edition namespaces expose the same types, independent libraries, identical serialized outfit round trips and one shared reference catalogue. CMake checks for the common directory before enabling the optional feature tests. Configuration without that directory succeeds. Documentation guides now point to the canonical location.

## Scope and validation

Five selected portable CTest suites passed (four existing local feature suites and the new edition-sharing suite). Lua runtime disabled. These are local editing, preset, and catalogue modules only: no new game actions, native calls, UI controls, runtime dispatch or gameplay effects. Existing native providers, gameplay bridges, GUI and SDK are unchanged. No Windows DLL compilation or live game test was performed. Full regression suite not run.
