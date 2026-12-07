# AuroraVI 0.3.1 — Native invoker discovery preview

**Current startup (0.4.4):** see [AUTOMATIC_STARTUP.md](AUTOMATIC_STARTUP.md). The mode instructions below describe the original preview; missing mode files now select composition and `native-vehicle` in the independent DLL. Use an explicit `game_mode.txt` containing `off` to disable native calls.

This revision replaces the untested v0.3.0 fixed-RVA game detour with an opt-in, read-only discovery stage. Keep the successful v0.2.5 graphics build separately. No new hooks are installed by the game API. No engine functions are executed, and no raw-address API is exposed. The C++ invoker and queue are tested with a mock backend; a validated live script execution backend is not yet provided.

## Windows test (authorised offline environment)

Build using a fresh directory:

```powershell
cmake -S . -B build-native -G "Visual Studio 17 2022" -A x64
cmake --build build-native --config Release
ctest --test-dir build-native -C Release --output-on-failure
```

Back up the working DLL, close the application, and copy the new `build-native/game/Release/dxgi.dll` and updated `AuroraVI/scripts/game_probe.lua` from that output directory. Preserve custom assets and scripts. From the game directory:

```powershell
Set-Content AuroraVI\graphics_mode.txt -Value "overlay" -Encoding ascii
Set-Content AuroraVI\game_mode.txt -Value "discover" -Encoding ascii
```

The configuration is read once by the existing independent window-probe worker after Americas is detected. Present never waits for discovery. Use `off` or delete `game_mode.txt` to disable this stage; old `validate`, `tick` and `calls` modes are intentionally retired. The standalone preview reports unavailable. Load `game_probe.lua` manually in Lua & scripts. It reports status, unique candidate count and ambiguous identifier count. Collect the lines beginning `Native discovery:` and `Native candidate:` from `AuroraVI/aurora_graphics.log`.

Since v0.4.10, the scanner selects a unique enumerated x64 PE image with the supported build timestamp and image size of at least 64 MiB, irrespective of filename. Large candidates are logged; no matching or multiple matching images disable the native bridge. No main-module fallback is used. Images not present in the Windows module list are not covered. It validates the loaded x64 PE headers, executable `.text` section, and exception-directory bounds. It copies the section and unwind records with bounded reads on the worker and inspects function ranges for the observed negative-argument-count identification branch. It rejects conflicting identifiers and bounds all reads. No address is called, no pages are patched by this scanner. If a section cannot be read, the module isn't recognized, or the pattern changes, discovery may fail or undercount. The maximum section sizes are 512 MiB `.text` and 64 MiB exception data; the one-shot copy can cause temporary memory and CPU overhead. Module selection is heuristic, not a full fingerprint; the anchor matches are diagnostic only. The candidate map is local to the discovery pass, discarded after logging. It is not yet an executable dispatch table.

## C++ interface

`src/natives/context.hpp` defines the observed 24-byte context layout and typed 8-byte slots (32 maximum), 16-byte GUID/vector representations and separate result storage. The final context word is explicit because Native Database and GTAVI Master initialise it to zero, while ViceHook commonly uses four. Its actual engine semantics are unresolved. The mock test uses four only as a test value, not as an assertion of compatibility. Raw pointers and doubles are intentionally unsupported. Verify signed-value and vector ABI semantics per native before binding a real backend.

`src/natives/invoker.hpp` exposes the familiar `invoker.invoke<Return>(hash, args...)` syntax with an explicit status/result. No backend defaults to disabled; the calling thread must own the invoker, recursive dispatch is refused, and argument overflow cannot silently truncate. A bounded C++ job queue accepts at most 64 pending tasks and drains at most four per owner tick by default. Callers manage their own completion state. It is not yet linked to the engine or Lua scheduler. See `tests/native_tests.cpp` for complete mock examples.

`src/natives/resolver.hpp` implements a portable, bounded heuristic and candidate hash-to-RVA mapping. A genuine native map, ABI and verified script fiber must be established before wiring a live backend. Do not infer compatibility just from the number of candidates. No entire generated native catalogue or generic Lua invoke is included at this stage.

## References

- GTAVI Native Database: `include/Invoker/NativeInvoker.hpp`, `include/Invoker/scrNativeCallContext.hpp`, `src/NativeInvoker.cpp`, `include/Natives.hpp` — context, lookup model, three diagnostic anchor identifiers.
- ViceHook: `src/core.cpp` — mapped game-image names, branch identification observations, ambiguous handler rejection and script fiber restrictions.
- GTAVI Master: `src/native_invoker.hpp` — argument validation and context layout.
- Their MIT notices are under `licenses/`. No additional external runtime dependency is required for the new invoker. MinHook is no longer fetched or linked.

## Verification

Portable native tests passed with GCC C++20, strict warnings, address sanitizer and undefined-behaviour sanitizer. Tests cover context layout, GUID and float packing, zero result, overflow, missing native, wrong thread, reentrant calls, queue bounds and synthetic branch patterns including duplicate IDs and malformed ranges. Current Windows build and runtime discovery have not been tested; no real game image was provided for offline validation. Current Lua regression tests require Lua development headers and were not rerun here. Actual native execution remains a subsequent milestone after a successful discovery log and verification of the ABI and script context.
