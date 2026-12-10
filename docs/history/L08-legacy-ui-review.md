# L08 — Legacy GUI and SDK compatibility

Baseline: Aurora-v0.6.1-enhanced-vehicle-profiles.zip.

## Change
The earlier Legacy presentation patch had been lost from the consolidated baseline. Restored only its edition-specific Player, Vehicles, World and Stats read-only panels in `src/dashboard.cpp`, leaving Enhanced and GTA VI dashboard branches unchanged. The UI shows actual snapshot data only when the corresponding validity flag is set; otherwise it displays unavailable placeholders. No new gameplay controls, game calls, handler resolution or execution are introduced. The Lua SDK and production backend are unchanged.

## Verification
Fresh Debug CMake configuration with AURORA_BUILD_LUA_RUNTIME=OFF. Six selected existing portable suites passed: aurora_dashboard_catalog, aurora_composition_layout, aurora_preferences, aurora_notifications, aurora_script_draw, aurora_multigame. These verify shared presentation helpers and preview capability contracts, not the Windows ImGui dashboard itself. The earlier patch passed git apply --check against this exact baseline and was applied; reverse patch check also passed. Windows compilation, Lua runtime tests and live GUI rendering of the restored pages were not performed. L07 live native execution remains incomplete. Worker shutdown and DLL unload remain unverified.
