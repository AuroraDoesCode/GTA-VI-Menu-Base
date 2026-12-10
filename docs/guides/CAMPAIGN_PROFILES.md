# Enhanced campaign profiles (local data)

These optional modules extend the existing Enhanced preset library. They are local settings and serialization utilities, not game actions. They do not register runtime callbacks, apply profiles to the game, or alter the dashboard, native bridge or Lua API.

- `player/campaign_profile.hpp`: preferences for health percentage, god mode, visibility, ragdoll, jump, oxygen and cleanliness.
- `player/wanted_profile.hpp`: default, none, or fixed scenario star count (0–5).
- `weapons/loadout_profile.hpp`: description, ammo/clip/refill preferences, damage and melee percentages (0–1000).

All profiles start with neutral defaults. Preset loading is explicit and transactional through the existing catalog. Profile files are separate from application runtime preferences. The ranges are local editor constraints, not verified game limits.

Run the portable tests with `ctest -R 'aurora_(feature_presets|feature_editors|campaign_profiles)' --output-on-failure` after building those test targets. No Windows DLL or live game validation is performed by these tests.
