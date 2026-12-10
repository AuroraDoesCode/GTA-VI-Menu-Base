# GTA V Legacy native invoker — connected provider

Aurora's GTA V Legacy target now connects the generated Legacy crossmap, typed native wrappers, handler resolver, guarded dispatcher and the shared GTA V gameplay backend. Native calls are enabled only by an explicit offline `game_mode.txt` setting and only while Aurora is executing inside a validated Legacy `main_persistent` ScriptVM callback.

## Runtime path

1. `crossmap.hpp` and `natives.hpp` provide the generated 6,593-entry Legacy native index/crossmap and typed wrappers.
2. `native_provider.cpp` validates the running `GTA5.exe` image and resolves the native registration table plus the game's handler lookup function from unique signatures.
3. A bounded worker resolves the full crossmap, checks executable handler addresses, and requires all 39 application allowlist entries in `native_map.hpp` to validate before publishing the table as ready.
4. The provider installs a guarded MinHook detour on the ScriptVM entry point. It opens a `NativeInvoker::Scope` only when the ScriptVM arguments identify `main_persistent`, the current-thread global points to the same `scrThread`, the inline Legacy thread context has a nonzero thread id, and its script hash matches the program's name hash.
5. `legacy::NativePort` translates Aurora's existing GTA V action/sample contract to the Legacy crossmap indices. The shared player and vehicle backend runs once per validated script callback, never on the renderer or Lua thread.

Legacy's thread-context layout is intentionally edition-specific: `scrThread::m_Context` is inline at `+0x08`, with the thread id and script hash at context offsets `+0x00` and `+0x04`. The provider does not use the newer Enhanced `scrThread` hash offset. See the Legacy RAGE layout references in the source comments and the FiveM / RAGE compatibility definitions linked there.

## What is callable

- The generated C++ wrappers cover the 6,593-entry Legacy crossmap. A wrapper call still requires a ready handler table and an active `NativeInvoker::Scope`; the invoker rejects calls outside the owning thread, nested calls, invalid indices, over-sized arguments and unsupported vector write-back.
- The regular Aurora gameplay backend currently exposes a deliberately narrow 39-native allowlist shared with the GTA V Enhanced action contract. It covers the player/vehicle/world reads needed for snapshots and the supported offline player controls, clock controls, and driver-only vehicle repair/wash/dirt controls.
- `g_natives` remains the metadata/reference browser. It is not an unrestricted Lua-to-native execution API. A native being listed in the dictionary does not mean Aurora exposes it as a gameplay action.

The allowlist and dispatch guard are separate from the generated wrapper catalogue: the table can contain thousands of handlers without making every native available through Aurora's normal UI or Lua game API.

## Enable and test

The Legacy backend defaults to `off`. With the game closed, create `AuroraVLegacy/game_mode.txt` beside the DLL and enter exactly one of:

| Value | Behaviour |
| --- | --- |
| `off` | Keep the UI/SDK active; do not install the native provider. |
| `native-readonly` | Validate the invoker and publish player/world snapshots; refuse gameplay writes. |
| `native-player` | Enable the currently supported offline player and clock actions. |
| `native-vehicle` | Enable player/clock actions plus supported driver-only vehicle controls. |

Start GTA V Legacy in local, offline Story Mode. First use `native-readonly` and wait for Overview to show a valid player sample. Only then test `native-player` or `native-vehicle`, one action at a time. Return to `off` if the log reports an image/signature mismatch, unresolved handler table, invalid script context, or native fault. Never use these modes in GTA Online or another network session.

The provider fails closed if signatures are absent or ambiguous, handler validation is incomplete, the script context does not match, or a guarded native faults. A native fault is sticky for the process lifetime; restart the game before trying again. The detour/trampoline are intentionally left resident until process exit, so do not unload Aurora from inside the game.

## Verification status

Portable tests cover the crossmap/invoker, handler table validation, explicit call scope and thread ownership, Legacy script-context matching, native-port allowlisting, and end-to-end sample/action flow through a mock provider. The portable CTest suite currently has one unrelated existing `aurora_enhanced` abort; all Legacy-specific tests pass. The Windows/MSVC build, signature matches and live GTA V Legacy behaviour still require validation on the target executable. A passing portable test does not prove that a particular GTA V build has the expected signatures or ABI.

## Licensing

The generated Legacy crossmap and native metadata retain the provenance and licensing notes in `THIRD_PARTY.md`. Review those notices before redistributing builds.
