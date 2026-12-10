# L09 — Legacy application backend interface

Baseline: Aurora-v0.6.1-L08-legacy-interface.zip. Project version remains 0.6.1.

## Changes and rationale

- `src/games/gta_v_legacy/backend.hpp`: owns a mutex-protected public diagnostic snapshot, analogous to Enhanced's application-facing state. All GamePort methods are explicit, including stats status, and a diagnostic count is never mistaken for gameplay readiness. A null diagnostic message has a safe static fallback. The backend's stop operation is idempotent, clears the diagnostic count, and ignores late diagnostic publications.
- `src/games/gta_v_legacy/native_provider.cpp`: only one new call, to publish the stopped state when the host requests shutdown. No changes to the provider's discovery, retry, cache, execution or worker implementation.
- `tests/legacy_backend_tests.cpp`: exercises the real Legacy backend through GamePort, all request families, unavailable capabilities, diagnostic publication, shutdown and concurrent publication.
- `tests/universal_bridge_tests.cpp`: tests universal dispatch with the actual Legacy application backend rather than the generic preview instance. Host entry functions remain test stubs.
- `CMakeLists.txt`: registers the new portable test target.

## Verification

Clean Linux CMake configuration with AURORA_BUILD_LUA_RUNTIME=OFF. Eight selected CTest suites passed: archived Legacy reference, multigame, universal Legacy/Enhanced/VI, Legacy invoker, Legacy backend and dashboard catalogue.

No GUI layout changes, new gameplay mods, invoker changes or native execution connections. Player, vehicle, world, mission and stats gameplay operations remain unavailable. Native dictionary access remains the existing shared metadata capability. No simulated gameplay values are published. The Windows DLL, Lua runtime, real game and worker shutdown/unload safety were not tested; the detached-worker caveat remains. L07 is not completed by this revision.
