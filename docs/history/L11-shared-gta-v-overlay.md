# L11 — Shared GTA V gameplay overlay

Baseline: `Aurora-v0.6.1-shared-gta-v-features.zip`. Project version retained at 0.6.1.

## Why
The previous dashboard displayed a separate read-only Legacy view, despite the user's Legacy backend integration exposing the existing application-facing requests. Maintaining two views caused interface drift.

## Changes
- `src/dashboard.cpp`: Both GTA V editions now render the existing Enhanced Player, Vehicles and World panels. Edition-specific headings and missing-data placeholders remain. Player: restore health, clear wanted level, invincibility, visibility. Vehicles: repair and wash. World: hour/minute and apply time. Existing GamePort request callbacks, capability checks and queued/rejected status text are reused unchanged. Legacy Stats remains unavailable; GTA VI catalogues are not exposed in either GTA V edition.
- `src/dashboard_layout.hpp`: Added a pure workspace routing predicate, covering only GTA V pages 1–3.
- `tests/dashboard_catalog_tests.cpp`: Asserted routing for both GTA V editions, GTA VI and unknown, across page numbers -1 to 8.

## Verification
CMake configured with Lua runtime disabled and Debug assertions enabled. Built and ran `aurora_dashboard_catalog`, `aurora_multigame`, `aurora_composition_layout`, `aurora_preferences` and `aurora_notifications`: all five passed. Tests cover routing and portable UI infrastructure, not actual ImGui rendering or game actions. No Windows DLL build or live test was performed.

## Scope
No native providers, invokers, game backends, SDK, feature logic, CMake targets or external dependencies changed. Existing capability gating and backend validation remain in place. No new gameplay operations were implemented. In-game functionality depends on the existing Legacy backend. Never Wanted, weapon grants and spawning are outside this UI parity revision.
