# GTA VI weapon reference browser

Baseline: VI-balanced-wheel-overlay. Menyoo DX12's browser and balanced wheel are design references. Kerosene `data/weapons.txt` provides display names (MIT notice included); only clearly categorisable labels were retained, with case-insensitive duplicate removal. Category assignment is a local lexical inference, not a verified game property. No identifiers or inventory routines are imported.

The planner now starts with 150 reference labels, provides category/search filtering, supports manual extra labels, and optionally balances only visible results. Existing weapon actions and invoker are unchanged. This does not grant weapons or query a live game catalogue. Windows UI and in-game behaviour remain untested.

Files changed: `src/dashboard.cpp`, `src/dashboard.hpp`, `tests/vi_balanced_loadout_tests.cpp`; added `src/games/gta_vi/features/weapons/reference_catalogue.hpp`, `licenses/Kerosene-MIT.txt`, and these notes.
