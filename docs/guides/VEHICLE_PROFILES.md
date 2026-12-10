# Enhanced vehicle profiles and spawner presets

This optional feature pack extends the local preset library without changing the dashboard, game bridge or invoker. It does not execute game actions or spawn vehicles.

- `features/vehicle/campaign_profile.hpp`: local preferences for vehicle durability, repair, cleaning, seatbelt, tyres, boost, stance and hats, plus percentage settings for dirt and health.
- `features/vehicle/spawn_presets.hpp`: model selection from the existing 935-name static catalogue, saved placement labels and local entry/replacement preferences. The catalogue is not proof of availability in a particular campaign build. No runtime spawn request is issued.
- `features/vehicle/vehicle_editor.hpp`: validated edits to saved plate text, modifications, paint, neon and extras. Model-specific modification counts must be supplied by the caller; the editor does not discover them.

The shared `PresetLibrary` now contains `campaign_vehicles` and `spawn_presets`. They use the existing versioned local catalogue format. All preferences are inert data, not enabled game controls.

Run `ctest -R aurora_vehicle_profiles --output-on-failure` from a configured portable build directory after building the test target.
