# Dependencies and licence notices

| Dependency | Version | Licence / upstream |
| --- | --- | --- |
| Dear ImGui | 1.91.9b | MIT — [source](https://github.com/ocornut/imgui/tree/v1.91.9b), [licence](https://github.com/ocornut/imgui/blob/v1.91.9b/LICENSE.txt) |
| Lua | 5.4.8 | MIT — [source](https://www.lua.org/ftp/lua-5.4.8.tar.gz), [licence](https://www.lua.org/license.html) |
| MinHook | 1.3.4 | [source](https://github.com/TsudaKageyu/minhook/tree/v1.3.4), [licence](https://github.com/TsudaKageyu/minhook/blob/v1.3.4/LICENSE.txt) |

Dependencies are fetched by CMake; Lua is linked statically. MinHook is used by the independent host. The default sidebar artwork is supplied with AuroraVI.

Existing third-party copyright and licence notices are retained unchanged in [`licenses/`](licenses/). Preserve those notices when distributing the project and review the provenance and distribution terms of reference-derived catalogs, assets and code. The dedicated project credits are maintained separately in the README; this file does not replace required attribution or assert a licence for the application itself.

### Enhanced local feature reference

YimMenuV2 Enhanced: [upstream enhanced branch](https://github.com/YimMenu/YimMenuV2/tree/enhanced). Static vehicle names, vehicle style labels, outfit slot labels and weather labels/identifiers are adapted from the supplied archive. The local editing and searching code is newly written. See `licenses/YimMenuV2-GPL-2.0.txt` for the supplied upstream license; this is not a determination of the licensing obligations of the combined project.

### GTA VI live weapon inventory reference

The GTA VI live armory's 1.0.2.1 inventory-function RVAs, function prologues, item-registry layout and grant-request field offsets follow the publicly documented values in [code review PR #3234](https://git.gtahub.st/github/ubiquitarianism--leonida/pulls/3234/files), which identifies its underlying reference sources as `kylepelham/El1xr` (GPL-3.0) and the VIper 1.0.2.1 map (LGPL-2.1). Aurora's C++ bridge, bounds checks, queue and UI are independently implemented; this attribution is not a legal determination of the combined project's licensing obligations. The PR is closed, and the support gate is deliberately limited to the listed 1.0.2.1 signatures.

The user-supplied Menyoo-DX12 source was consulted for its live-armory and queued-grant feature design. No Menyoo Rust source files are bundled into Aurora. The supplied archive's root `LICENSE` says MIT while its `Cargo.toml` metadata says GPL-3.0-or-later; treat that as an upstream packaging discrepancy rather than assuming either notice supersedes the other.

### GTA VI vehicle physics and preset controls

The grip/downforce and vehicle-jump behaviour, factory-preset cycling flow and known bodyless-preset exclusions are adapted from the user-supplied Kerosene 0.11.0-alpha source, Copyright (c) 2026 ACDevkit and the Kerosene contributors, under the MIT License. The upstream notice is retained at `licenses/Kerosene-MIT.txt`. Aurora's frame scheduler, native discovery gates, typed invocation and action queue are independently implemented. The optional jump climb top-up and Kerosene's internal vehicle-part restoration path are not included.

The explicit pointer-argument and `double` marshalling extension was designed after reviewing ViceHook's typed native caller. The five GTA VI 1.0.2.1 physics native hash/RVA pairs are sourced from ViceHook's `data/natives-1794606036.json` dataset and are cross-checked against Aurora's own unique-hash resolver before use. No ViceHook invocation source is copied; the reference project's own MIT notice is retained at `licenses/ViceHook-MIT.txt`. The dataset itself labels four of these five native entries `corroborated` and the upright-value entry `verified-medium`; these are source confidence labels, not five independently behaviour-verified signatures.

### GTA VI vehicle tracker preset catalogue

The tracker and clean preset hash catalogue is adapted from Kerosene, Copyright (c) 2026 ACDevkit and the Kerosene contributors, under the MIT License. The catalogue was generated from GTA VI 1.0.2.1 vehicle metadata by the upstream `research/vehicles/tracker_presets.py` utility. The upstream license is retained at `licenses/Kerosene-MIT.txt`. Aurora independently implements the runtime component reader, native calls, selection policy and verification jobs.

### GTA VI weapon display-name reference

Display labels adapted from the user-supplied ScriptHook VI archive, `nativedb/db/1794606036/names/weapons.tsv` (database CC BY 4.0; upstream notice retained in `licenses/ScriptHookVI-native-db-CC-BY-4.0.txt`). Only non-empty weapon kit/spec names, excluding description rows, are copied and sorted by existing identifiers. Names are reference labels, not verified runtime names. No upstream invocation code is included in this change.

### GTA VI reference catalogue labels (R1)

Display-only labels and category descriptions adapted from the supplied Kerosene archive: `data/locations.txt`, `data/peds.txt`, `src/animations_data.inc`, and `src/wardrobe_catalog.inc`. Kerosene copyright (c) 2026 ACDevkit and the Kerosene contributors, MIT; see `licenses/Kerosene-MIT.txt` and https://github.com/ACDevkit/Kerosene. Location labels originate from GTA VI Landmarks Data, gtadb.org and contributors, https://map.gtadb.org, CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/); only text labels, categories, districts and status flags retained, with fields combined for display. The source labels are approximate and not verified in Aurora. Wardrobe and scenario labels are derived by upstream from game data; these remain subject to applicable third-party rights. This change contains no upstream hook or invocation implementations. Display data is transformed into a static C++ text catalogue; no hashes, live identifiers or position values are imported.

### GTA VI HexM reference names

Native display names adapted from user-supplied HexM NativeDB exports for build 1.0.2.1 (https://hexm.net/gta6-nativedb/). These names are reference metadata, not independently verified runtime signatures. Original export files are not redistributed.

### GTA VI location map positions (R3)

Approximate map X/Y values adapted from Kerosene `data/locations.txt`, originally GTA VI Landmarks Data by gtadb.org and contributors (https://map.gtadb.org), CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/). Converted to static C++ float pairs in the existing catalogue row order. All upstream Z values are placeholders and have not been imported as verified heights. No Kerosene teleport implementation is included.

## YimMenu (legacy script-thread mechanism)

`src/games/gta_v_legacy/script_hook.hpp` and the Legacy provider's gameplay hook follow YimMenu (GPL-2.0, https://github.com/YimMenu/YimMenu): the `ST` signature and derived addresses (`src/pointers.cpp`), the `run_script_threads` hook and `execute_as_script`, plus rage structure layouts from GTAV-Classes (`a8c08f1`). Only the script-thread mechanism is used. Review GPL-2.0 compatibility before distributing a build.

### R25 GTA V vehicle display metadata

Names, manufacturer labels and class numbers are derived from the supplied `EnhancedDev.zip` vehicle catalogue; update labels are derived from the first user-supplied vehicle enum list (Legacy). R26 separates the Legacy enum reference and the second user-supplied Enhanced hash catalogue (namespace YimMenu). The two references are retained as normalized model identifiers; no source implementation is copied. These are reference metadata only, not verified edition or story-mode availability. Original upstream provenance of the pasted enum list is not established. No invocation implementation is imported.

### Black hole sandbox settings (R36)

The setting ranges, inward/swirl concept and placement/collapse workflow are informed by Kerosene 0.12.0-alpha, `src/sandbox.cpp` (Gamen0ut, PR #174), Copyright (c) 2026 ACDevkit and the Kerosene contributors, MIT; see `licenses/Kerosene-MIT.txt` and https://github.com/ACDevkit/Kerosene/pull/174. Aurora's bounded steering mathematics, GTA V adapter and lifecycle are independently implemented. The upstream managed-array reader, particle effects, entity deletion and explosion routines are not incorporated.


### Black hole gameplay and effects expansion (R37)

R37 additionally follows the public Kerosene Sandbox implementation and documented GTA VI native contracts (`src/sandbox.cpp`, `src/game.cpp`, `research/sandbox/NOTES.md`, Gamen0ut and Kerosene contributors). See https://github.com/ACDevkit/Kerosene and the existing `licenses/Kerosene-MIT.txt`. The typed camera placement, bounded managed-array reader, independently implemented emitter orbits, velocity field, and normal-stop cleanup use Aurora's own backends; no ViceHook code or dependency is imported.

### RDR2 native invoker (Terminus)

`src/games/rdr2/typed_natives/` ports the native-invoker design of Terminus (https://github.com/YimMenu/HorseMenu lineage; namespace `YimMenu`): the index-to-hash crossmap, handler caching through the engine's own hash lookup, the call-context layout and the generated typed wrappers. `crossmap.hpp` and `natives.hpp` are generated by `tools/generate_rdr2_typed_natives.py` from Terminus's `natives.json` (an alloc8or RDR3 native-database export, builds 1207-1491). The invoker, call frame, thread/fault policy and tests are Aurora's own. The Terminus archive supplied for this port contains no LICENSE file; it identifies itself as a fork of YimMenu/HorseMenu, which follows YimMenu's GPL-2.0 terms (see `licenses/YimMenuV2-GPL-2.0.txt` for the YimMenu text already retained). Confirm the upstream licence and the native database's terms before distributing a build; this is not a determination of the combined project's licensing obligations. None of Terminus's menu, network, protection or spawner code is included.

### RDR2 live provider signatures (R53)
The five byte signatures and the rip-relative address derivations in `src/games/rdr2/live/locate.hpp` (GetNativeHandler, FixVectors, ScriptThreads/RunScriptThreads, CurrentScriptThread, IsSessionStarted) and the `RunAsScript` mechanism follow Terminus `src/game/pointers/Pointers.cpp` and `src/game/rdr/Scripts.cpp`; structure offsets follow RDR-Classes (`atArray`, `scrThread`, `scrThreadContext`, `tlsContext`). The scanner, hook lifecycle, fail-closed checks and tests are Aurora's. The same licensing caveats as the RDR2 native invoker entry apply.

### Retired RDR2 ScriptHook SDK reference (R54 cleanup)
The retired `src/games/rdr2/natives/` wrapper and type header were part of the RDR 2 Script Hook SDK, Copyright (c) Alexander Blade 2019, http://dev-c.com. Its generated native definitions referenced https://alloc8or.re/rdr3/nativedb/ (16 December 2020). These unused reference files and the unused SDK import declarations in `entry.cpp` are removed from R54; the original R53 archive retains them. Existing Terminus and live-provider attribution above is unchanged.

### Font Awesome Free

Font Awesome Free 6.7.2 by Fonticons, Inc. — [upstream](https://github.com/FortAwesome/Font-Awesome/tree/6.7.2). The unmodified solid font is under SIL OFL 1.1; the upstream notice also covers icon and code licensing. See `licenses/FontAwesome-Free.txt`. CMake fetches the pinned font and embeds it in the compiled host; the source archive does not bundle a standalone font. Preserve the licence notice when distributing built hosts.

R60 Auto Drive is an independent controller informed by Kerosene's Auto Drive documentation and PR #94 (akarakalp and Kerosene contributors), https://kerosene.gg/research/vehicles/auto-drive/ and https://github.com/ACDevkit/Kerosene. Kerosene is MIT-licensed; existing notice retained in `licenses/Kerosene-MIT.txt`. No upstream loader or hook code is imported.

### R72 offline reference index

The optional local index reads user-supplied ViceHook native reference data and Pleb Masters / DurtyFree GTA VI data dumps (`https://github.com/DurtyFree/gta-vi-data-dumps`). Source archives and generated SQLite databases are not redistributed here. Preserve upstream notices and review their terms before distributing derived datasets. RDR2 static dictionary metadata is projected from the already bundled Terminus generated definitions; the existing Terminus attribution and licensing caveats remain applicable.

### Menyoo DX12 4.3.1 MetaPed appearance interchange (R73 continuation)

The user-supplied Menyoo 4.3.1 `src/trainer.rs` SavedOutfit schema and save/load functions are used as a file-format reference, not as runtime implementation. Copyright (c) 2026 joeplenty, MIT; the root Cargo manifest in this newer snapshot specifies `license-file = "LICENSE"`. See `licenses/Menyoo-DX12-MIT.txt`. The new C++ profile codec and Python converter are independently implemented. No Rust runtime, offsets, hook, multiplayer or server code is included.

### R73 live GTA VI wardrobe

The single-piece MetaPed key, asset streaming and equip sequence, internal function signatures and component layout are adapted from the supplied Kerosene 0.11.0-alpha `src/metaped.cpp` and `research/wardrobe/NOTES.md` (Copyright (c) 2026 ACDevkit and contributors, MIT; `licenses/Kerosene-MIT.txt`). The upstream notes credit nvianin for the single-piece stream/equip approach. The Menyoo DX12 source and user-supplied populated RVA configuration corroborate the key builder, request and residency routine addresses; the equip native's unique reference hash/RVA and five-cell contract are cross-checked against ViceHook's build 1794606036 metadata. Aurora's bounded controller, current-character binding, dashboard and tests are independently implemented. No external loader, network component or Rust dependency is included. Existing Menyoo and ViceHook licence notices remain in `licenses/`.


## Consolidated historical source references (R74 naming cleanup)

The following original attribution excerpts are retained here for traceability. Paths identify the pre-cleanup revision; some have been renamed. External source names are intentionally kept in this attribution document and the original licence notices. The internal code, menus and data folders use neutral Aurora names.

### `CONSOLIDATED-R2.md`

- Line 6: - HexM diagnostic error labels and standalone audit materials (original audit results in docs/hexm_audit.json).
- Line 7: - HexM native names metadata patch (259 names; no hash, signature or invocation changes).

### `README.md`

- Line 3: Aurora is a C++20, DirectX 12 and Dear ImGui modification framework for local, offline story-mode play. It shares an embedded Lua 5.4 SDK and independent UI across edition-specific backends. The existing AuroraVI native backend and deployment layout are retained. GTA V Legacy is a UI/SDK preview with an opt-in native handler-table probe; its gameplay backend (ported from Enhanced) uses YimMenu's script-thread mechanism ([details](docs/guides/LEGACY_SCRIPT_HOOK.md)) once a native game mode is set. Enhanced has an experimental, standalone offline native backend (explicit opt-in).
- Line 66: See [R12 native and vehicle reference port](docs/reports/R12-NATIVE-VEHICLE-REFERENCE-PORT.md) for the ViceHook, Kerosene, Menyoo and M0 audit, native additions and portability decisions.
- Line 90: | [Legacy invoker](docs/architecture/LEGACY.md) | Ported YimMenu invoker, handler-table provider, gameplay backend, limits and licensing |
- Line 91: | [Legacy script hook](docs/guides/LEGACY_SCRIPT_HOOK.md) | YimMenu-derived script-thread hook, checks and first test |
- Line 103: Enhanced native ABI, native table resolution, invoker design, typed wrapper generation and translated native metadata reference: [YimMenuV2 Enhanced](https://github.com/YimMenu/YimMenuV2/tree/enhanced). Adapted with permission reported by the Aurora maintainer; individual source-file links are in the provider and mapping files.
- Line 105: Native dictionary metadata sources (names, reference hashes and signatures only): [alloc8or GTA V NativeDB](https://alloc8or.re/gta5/nativedb/) via the supplied `Stand-OSS-senpai/Stand/natives.hpp` snapshot; [Enhanced reference JSON](https://github.com/YimMenu/YimMenuV2/blob/enhanced/src/game/gta/invoker/natives_gen9.json) from the supplied archive; supplied `GTAVI-Native-Database-main/natives.json` (archive commit `1dd077842a0d169133ee51f91a26628f393de177`). See the dictionary guide and existing licence notices. No native invocation code is generated by the dictionary importer.

### `docs/architecture/CODE_LAYOUT.md`

- Line 34: ScriptHook VI is retained as a development reference for native signatures, call context and available names. Relevant paths in the reference archive include `sdk/include/shvi/natives_full.hpp`, `sdk/include/shvi/natives_vi.hpp`, `src/core/native_context.h`, `nativedb/` and `samples/trainer/trainer.hpp`. AuroraVI does not require a separate ScriptHook VI installation to load its independent DLL. Reference signatures must still be validated against the running build.

### `docs/architecture/ENHANCED.md`

- Line 22: The Enhanced provider now follows the reference invoker design instead of a private 39-slot table. `tools/generate_enhanced_natives.py YimMenuV2-enhanced.zip` reads the reference `natives_gen9.json` and `crossmap.txt` and writes two generated headers under `src/games/gta_v_enhanced/`: `crossmap.hpp` (6720 translated hashes in native-index order plus a sorted original-hash lookup) and `natives.hpp` (the `NativeIndex` enum and typed wrappers in `aurora::enhanced::natives`). Regenerate rather than edit them.
- Line 36: Payload definitions are kept in `src/games/gta_v_enhanced/story_patches.{hpp,cpp}` (see [Story-mode script patches](../guides/STORY_PATCHES.md)); the table ships empty. No YimMenu Online feature patches or anti-cheat/telemetry patches are registered. The manager is an integration foundation only; no gameplay patch payloads or Lua-facing arbitrary bytecode write API are enabled. A future C++ feature can register a patch with `manager().add(script_hash, name, signature, offset, replacement)` and enable the returned ID with `manager().set_enabled(id, true)`. The signature must resolve exactly once against the original bytecode, and the replacement length must fit within the program. Registration alone does not make a patch active. The manager is reached only through the existing opt-in Enhanced provider after native-table validation and a positive offline-session check. Its runtime behaviour has not been verified against a live GTA V Enhanced build.

### `docs/architecture/LEGACY.md`

- Line 3: Legacy has a port of the YimMenu (legacy) native invoker: generated crossmap and typed wrappers, a portable call frame and dispatcher, and a Windows provider that resolves and validates the game's native handlers.
- Line 5: **Gameplay backend (new).** The Enhanced backend's sampling, bounded action queue and readback-verified actions are ported to Legacy (`backend.hpp`) and connected to the Legacy invoker through a `NativePort` in `native_provider.cpp`. It runs the same 39 natives as Enhanced (original hashes are shared between editions; Legacy resolves them through its own crossmap). The script context comes from YimMenu's own Legacy mechanism (built in, no configuration file); see [Legacy script hook](../guides/LEGACY_SCRIPT_HOOK.md). It stays off unless a gameplay `game_mode.txt` mode is set and the checks below pass.
- Line 9: | YimMenu (legacy) | Aurora Legacy |
- Line 33: 2. For `native-readonly`, `native-player` or `native-vehicle`, the provider scans for YimMenu's `ST` signature (`45 33 F6 8B E9 85 C9 B8`). Exactly one match whose `match-0x1F` is an executable, unwind-registered function start is accepted; `match-0x1F` is `run_script_threads(uint32_t)` and the rip-relative operand before the match gives the `atArray<GtaThread*>` (`target-8`). Zero or several matches, or an array outside the image, leave Legacy passive.
- Line 34: 3. A MinHook detour on `run_script_threads` runs once per frame on the game's main thread. Before forwarding to the original it, only once the table is ready, finds the live `main_persistent` thread (never `freemode`; it needs a thread id and a script handler), makes it the TLS script thread exactly as YimMenu's `execute_as_script` does (`tlsContext` +0x2A48 thread, +0x2A50 active flag), opens a `NativeInvoker::Scope`, calls `Backend::tick`, and restores the TLS values. It refuses to run if a script thread is already active.
- Line 41: - **Build compatibility is unproven.** The signature and layouts are YimMenu's (GTAV-Classes `a8c08f1`) for the build it targets. A different build fails closed at the signature or table checks, but a unique match on a changed build could still have shifted offsets. Run `native-readonly` first.
- Line 42: - **Nothing from YimMenu's Online features is used.** Only the script-thread mechanism; no event, protection, spoofing or session code.
- Line 53: YimMenu is GPL-2.0 (see its `LICENSE`); Aurora's notices list MIT components. The crossmap data derives from YimMenu's `crossmap.txt` and the alloc8or `natives.json`, and the signature, TLS swap and structure layouts follow YimMenu. The script-hook code is therefore derived from GPL-2.0 work: review licence compatibility before distributing a build.

### `docs/guides/ENHANCED_LOCAL_EDITORS.md`

- Line 22: The supplied YimMenuV2 Enhanced archive provides model names (`src/game/gta/data/Vehicles.hpp`), style labels (`src/game/gta/data/ModNames.hpp`, `VehicleValues.hpp`), outfit slot labels and bounds-editing ideas (`src/game/backend/Outfit.hpp`, `Outfit.cpp`), and weather choices (`src/game/features/world/Weather.cpp`). The local editor code is newly written; gameplay implementation is not copied. See `THIRD_PARTY.md` and `licenses/YimMenuV2-GPL-2.0.txt`.

### `docs/guides/LEGACY_SCRIPT_HOOK.md`

- Line 3: Legacy gameplay controls run natives on the game's own `main_persistent` script thread, using the same mechanism as YimMenu (legacy). There is **no configuration file**: the signature and structure layouts are built in (`src/games/gta_v_legacy/script_hook.hpp`).
- Line 26: If your build differs from the one YimMenu targets, expect a signature failure (safe) or, rarely, wrong offsets: a nonsense sample in `native-readonly` means stop.

### `docs/guides/LOCAL_PRESETS.md`

- Line 3: This is a data-only feature addition to Aurora v0.6.1 Legacy interface and tests baseline. It keeps the existing UI and game backends unchanged. The category structure is inspired by the YimMenu V2 Enhanced source reference; these implementations are new portable C++20 code, not copied YimMenu source.
- Line 15: All headers are under `src/games/gta_v_enhanced/`. The aggregate `features/features.hpp` exposes `PresetLibrary`. Catalog data is held by the owning caller. `put` inserts or updates; `find` returns a pointer valid until the relevant entry is changed or the catalog is reloaded. `save` and `load` use explicitly supplied C++ streams, e.g. file streams for local persistence. The new versioned text format is Aurora-specific, not YimMenu JSON-compatible. The catalog has a 1024-entry bound, a 16 KiB input record bound, and all-or-nothing in-memory loading. Use separate file-level handling if atomic disk updates are required. Slot limits in the data codec are format bounds, not game-model validation.
- Line 19: The feature code is header-only. The existing dashboard, Lua runtime, native provider, invocation implementation and gameplay backend are not modified. These modules do not read from or apply data to game entities; there are no new controls, native calls, hooks or online features. Other YimMenu gameplay features have not been ported. No claim of live gameplay functionality or YimMenu format compatibility is made.

### `docs/hexm-reference-audit.md`

- Line 1: # Aurora — HexM reference audit and diagnostic labels
- Line 3: Baseline: Aurora-v0.6.1-story-patch-scaffold.zip (supplied archive, not locally renamed sources). Source: HexM, https://hexm.net/gta6-nativedb/, user-supplied build 1.0.2.1 exports. The export files are not redistributed.
- Line 16: `python tools/audit_hexm_exports.py path/to/Aurora-v0.6.1-story-patch-scaffold.zip path/to/hexm-exports`

### `docs/history/L11-gta-vi-tracker-verification-and-fallback.md`

- Line 9: The preset catalogue contains 584 tracker presets and 2,701 clean presets derived from GTA VI 1.0.2.1 vehicle metadata. The catalogue is adapted from Kerosene under MIT; the upstream license is retained in `licenses/Kerosene-MIT.txt` and attribution is in `THIRD_PARTY.md`.

### `docs/history/R12-MAINTENANCE-ACTIONS.md`

- Line 5: M0's combined recovery action was a feature reference only; no Rust implementation was copied. No native declarations, runtime hooks, invokers, or backend files were modified. New movement, character, appearance, vehicle cosmetic, and other sandbox bindings are not included.

### `docs/history/R31-lua-utility-expansion.md`

- Line 3: Baseline: R30. Added per-script command registration, six command kinds, handle operations, Vector3 mathematics, menu name/search/container helpers, notification severity helpers, log prefixes, build checks and scheduler aliases. SDK now includes five existing vehicle bindings and removes duplicate neon declarations. No gameplay backends or native provider changes. Command values are session-local; persistence via existing config. Logging trace is a prefix, not a stack trace. Menu containers are aliases of existing list/group nodes. Signatures are Aurora-specific, not guaranteed YimMenu drop-in compatible.

### `docs/history/R36-black-hole.md`

- Line 11: - Unlike Kerosene, this initial port has no swallow/delete behaviour, world particles or screen-space world projection. It does not include a GTA VI managed-array adapter or new VI handler mappings. Only the settings and engine-independent mathematics are shared there.
- Line 12: - Reference: Kerosene v0.12.0-alpha `src/sandbox.cpp` and PR #174. GTA V nearby-array layout is based on the documented ScriptHookV-style integer buffer convention, not verified live in this build. Kerosene's VI reference uses a different managed-array convention and entity representation; do not reuse the GTA V buffer there.

### `docs/history/VI-balanced-loadout-review.md`

- Line 3: Baseline: Aurora v0.6.1 L09. Reference: Menyoo DX12, `src/trainer.rs` (`select_balanced_loadout`), `src/menu.rs` (balanced tactical loadout menu). Menyoo's menu requests up to 12 entries and its selection spans six classes by rotating through the classes, with additional inventory-specific filtering and fallback behavior. The new Aurora helper implements only the display-label balancing concept. It intentionally has no game identifiers, no inventory queries, no weapon-grant execution and no live catalogue. It is not a drop-in replacement for Menyoo's full feature. The existing weapon buttons are renamed Request, and unverified generic player-action completion notifications use Warning tone. No native invoker, provider or gameplay calls have changed. The menu describes the balanced-wheel reference but does not offer a grant action. The helper is tested on synthetic display labels; it is not wired to game operations. Menyoo MIT notice retained in licenses. Windows GUI compilation and live execution not tested.

### `docs/history/VI-balanced-wheel-overlay.md`

- Line 3: Baseline: VI-balanced-wheel-planner. Menyoo DX12 `src/trainer.rs` documents six weapon display categories. The existing round-robin display selection helper is now accessible under GTA VI > Player > Weapons > Weapon collections > Balanced wheel planner. Enter local display names (one per line) in each category. The preview selects up to 12 distinct names. Entries are transient and are not an inventory catalogue. No game identifiers, grant calls, native invocation, or inventory readback added. Existing weapon actions and unlimited ammo unchanged. Other editions do not show the planner. The portable tests cover the parser and selection; Windows dashboard compilation and live overlay testing are not verified.

### `docs/history/VI-weapon-reference-browser.md`

- Line 3: Baseline: VI-balanced-wheel-overlay. Menyoo DX12's browser and balanced wheel are design references. Kerosene `data/weapons.txt` provides display names (MIT notice included); only clearly categorisable labels were retained, with case-insensitive duplicate removal. Category assignment is a local lexical inference, not a verified game property. No identifiers or inventory routines are imported.
- Line 7: The Menyoo DX12 archive supplied for this port contains feature documentation and the MIT plugin SDK, but not its proprietary trainer core. Its `LICENSE` reserves the core source and compiled trainer to the author; the archive does not include that implementation. Therefore this is a VI-native implementation of a supported feature subset, not a source-code transplant. Explosive/fire ammo, explosive melee, recoil patches, fun guns, aimbot/triggerbot and dismemberment are not enabled: the current VI native snapshot does not establish equivalent callable implementations for those features.

### `docs/reports/R12-NATIVE-VEHICLE-REFERENCE-PORT.md`

- Line 5: The audit compared the uploaded Aurora R12 source with `m0-mod-menu-main`, `vicehook-main`, Menyoo DX12 3.1.8 and Kerosene 0.11.0-alpha. The live additions in this change target Aurora's GTA VI backend for build 1.0.2.1. GTA V Legacy remains a preview backend; no new GTA V native execution path is claimed.
- Line 21: These are optional physics anchors. The hash/RVA pairs come from ViceHook's `natives-1794606036.json` dataset. Aurora accepts each handler only when its local executable resolver finds that hash at the same expected RVA, inside the supported 1.0.2.1 image. A missing, ambiguous or mismatched result leaves grip and jump unavailable while unrelated vehicle actions continue to work. In the reference dataset, four entries are marked `corroborated` and the upright-value entry `verified-medium`; the labels are not all behavioural verification.
- Line 33: The optional Kerosene 250 ms climb top-up is deliberately omitted. The supplied GTA VI dictionary describes `GET_ENTITY_SPEED_VECTOR` with an argument shape that does not match the way the reference calls it. Aurora does not depend on that unverified signature to make the initial jump.
- Line 37: Next/previous preset actions reuse Aurora's existing validated `_GET_POSSIBLE_PRESETS_FOR_VEHICLE` and `_APPLY_VEHICLE_PRESET_BY_HASH` natives. Aurora remembers the last preset it applied per vehicle so it can cycle in either direction. The three presets Kerosene identified as bodyless are filtered out. The separate internal mod-component routine Kerosene uses to restore a body after applying those presets is not ported.
- Line 51: - **ViceHook:** its compact typed invocation wrapper helped identify the need for explicit pointer and floating-point argument support. Aurora's implementation is separate and keeps raw pointers opt-in.
- Line 52: - **Kerosene:** grip, vehicle jump and preset traversal are portable through GTA VI natives and Aurora's existing model catalogue, managed-array reader and exact-build native resolver. Fuel/no-key/tracker handling was already present in R12 and was not duplicated.
- Line 53: - **Menyoo DX12:** its saved custom-vehicle editor, paint, neon, drift and grip controls depend on internal vehicle component structures and build-specific RVAs. Its supplied example configuration leaves the neon/channel/RGB RVAs at zero, but its source contains the same private component-call family used by the neon reference. No Menyoo source code is copied. Its upstream license files also disagree (`LICENSE` says MIT while Cargo metadata says GPL-3.0-or-later).
- Line 54: - **M0:** its vehicle preview module is a Rust resource decoder for GTA VI texture/asset containers, not a native vehicle-control feature. Its supplied `assets/trainer/rvas.json` includes populated 1.0.2.1 neon function RVAs and related offsets; Aurora's separate experimental neon implementation uses those reference values and the call shapes corroborated by the supplied M0/Menyoo source. No M0 source code is copied. The M0 archive is GPL-3.0-or-later; only the numeric RVA/offset reference and ABI facts were consulted, not its implementation text. This is a source/provenance disclosure, not a legal determination.
- Line 55: - **Kerosene police siren and custom part/paint routines:** these use internal component/catalog access and add-part routines rather than a clean, validated native-only path. They remain excluded.
- Line 62: The supplied GTA VI native dictionary does not provide the usual hashed neon RGB/channel setters. This path instead uses the private reference functions `get_script_handle_for_entity`, `get_veh_engine_comp`, `get_veh_shader_effect`, `veh_set_neon_channels` and `veh_set_primary_rgb_native`. Their RVAs are taken from the supplied M0 `assets/trainer/rvas.json`; the calling convention and argument shapes were cross-checked against the supplied M0 and Menyoo source. Aurora's implementation is independently authored and does not write raw component-state bytes.

### `docs/reports/R12-NEON-PORT.md`

- Line 3: Aurora exposes vehicle neon controls for the exact GTA VI 1.0.2.1 image reference. The supplied native dictionary does not contain the usual hashed setters for neon RGB or the four underglow channels. The port therefore adapts the component path in the supplied M0 reference project.
- Line 13: The supplied M0 `assets/trainer/rvas.json` names the following GTA VI 1.0.2.1 RVAs: `get_script_handle_for_entity` `0x02A6520`, `get_veh_engine_comp` `0x4DB7A10`, `get_veh_shader_effect` `0x4F56F90`, `veh_set_neon_channels` `0x4A9E430`, and `veh_set_primary_rgb_native` `0x4AA19C0`. Its source uses a 16-byte aligned two-qword script handle and a mode value of 2 for the entity-to-script-handle conversion.
- Line 21: These are reference-derived private engine RVAs and ABIs, not hashed public native anchors. The image timestamp/size gate is inherited from Aurora's GTA VI 1.0.2.1 target reference. Executable-page checks do not prove that an RVA still has the expected function signature. The supplied M0/Menyoo sources describe the setter ABI as verified, but Aurora has not independently disassembled or runtime-verified the target build. Therefore the controls are marked experimental and must be tested in-game on GTA VI 1.0.2.1 before being treated as stable. Unsupported vehicles and unavailable components fail closed. No raw vehicle component bytes are written by this neon path. The M0 reference archive is GPL-3.0-or-later; Aurora contains an independent implementation and does not copy M0 source text or code.

### `docs/reports/R37_BLACK_HOLE_EXPANSION.md`

- Line 3: Baseline: `Aurora-v0.6.1-R36-Black-Hole-World.zip`. Scope is Kerosene's Black Hole feature, not the entire Kerosene menu.
- Line 12: ## Differences from Kerosene
- Line 14: This is an expanded port, not proven 1:1 parity. Aurora intentionally does not override entity gravity, ragdoll/force state, or pull occupied vehicles, mission entities, or grouped/seated peds. It relies on velocity steering; standing peds may resist motion and a core with Swallow off may not hold entities exactly. Native effect assets and camera-unit selection need live confirmation. GTA VI uses a bounded native-owned nearby list, not the original multi-hop nearby scan. GTA V's blast has no damage, and VI uses a particle blast. Screen drawing is Aurora's projected core/ring rather than Kerosene's precise world-projected particle placement. Core radius is capped at reach. Setting changes are submitted with Apply settings. No changes to native providers' existing game/session gates, no online features, no new third-party runtime dependency.

### `docs/reports/R38_R41_FOLLOWUP.md`

- Line 3: Baseline: `Aurora-v0.6.1-R38-R41-Development-Snapshot.zip`. This is a partial expansion, not complete Kerosene parity or a live-tested release.
- Line 22: Kerosene sandbox and release notes: https://github.com/ACDevkit/Kerosene (independent adaptation using Aurora's existing adapters). GTA V native hashes checked against the bundled edition-specific crossmaps. External model-list reference: https://github.com/DurtyFree/gta-v-data-dumps (not bundled in full).

### `docs/reports/R38_R41_SANDBOX_TUNING_SPAWNER.md`

- Line 6: - World > Sandbox extends the existing Black Hole controller with seven modes: Tornado, fixed-target Telekinesis, Gravity Inverter, Force Field, one-shot Shockwave, Earthquake and Low-Gravity Cars. Each uses bounded velocity steering rather than engine gravity flags. These are approximations, not a line-for-line Kerosene port; the existing visual presentation is shared.
- Line 8: - Vehicle Gun, Car Rain, Ped Rain, Meteor Shower, Zombie Mode and the remaining Kerosene sandbox features are not implemented. No full 24-feature parity.
- Line 21: - Full searchable ped/animal/object catalogues, weapon spawning additions, non-road vehicles, GTA VI ped/object adapter, and full Kerosene type-aware spawner parity remain outstanding.
- Line 24: Kerosene README and release notes: https://github.com/ACDevkit/Kerosene ; MIT notice retained under licenses/Kerosene-MIT.txt. New field equations and integration are Aurora implementations, inspired by the feature descriptions rather than a direct source-code port.

### `docs/reports/R52_RDR2_NATIVE_MERGE.md`

- Line 4: Base: Aurora-v0.6.1-R42-R51-Partial-Expansion.zip. Imported only the new Terminus-derived RDR2 invoker files, generator, report, attribution and tests from Aurora-v0.6.1-rdr2-natives.zip. The uploaded archive predates the R42–R51 scene draft/placement, GTA V clock controls, Lua aliases/spawner/scenarios/vector math, and layout-test correction; those changes are retained from the baseline. No unrelated GTA gameplay or scripting code was replaced. The baseline itself is a partial expansion, not complete Kerosene parity.
- Line 12: Fault latch now blocks further calls until explicit reset, and vector fixup runs with the reentrancy flag held. Supplied vector scratch layout/count assumptions are not established by a live ABI test; no live resolver or callback supplied. Resolver and vector fixup fault handling are not verified; the 48-cell capacity is not proof of a safe count for every engine layout. The previous ScriptHook SDK wrappers are preserved, not used by this adapter. Third-party attribution and licensing caveats are retained.

### `docs/reports/R53_RDR2_LIVE_PROVIDER.md`

- Line 9: 1. `live/locate.hpp` (portable): scans the **executable sections** of RDR2.exe for five Terminus signatures and derives `GetNativeHandler`, `FixVectors`, `RunScriptThreads`, the script-thread array, the active-script-thread global and the session-started flag. Each signature must match **exactly once**; code targets must lie in code sections and data targets fully inside data sections.
- Line 10: 2. `live/host.cpp` (Windows): hooks `RunScriptThreads` with MinHook (module pinned). On the game thread, each frame it finds the `startup` script thread, makes it the active script thread and sets the TLS "running script" flag (Terminus `RunAsScript`, always restored), then:
- Line 21: - **Signatures** come from Terminus and have not been checked against your RDR2 build. Short ones (`FixVectors`, 7 bytes) may be ambiguous; that fails closed (provider off), it does not guess.
- Line 23: - **"main" as the story script** is taken from Terminus's single-player script list and is a heuristic, not a verified Story indicator.

### `docs/reports/R54_RDR2_CLEANUP.md`

- Line 10: - Unused ScriptHook SDK imports, types and helper declarations in `src/games/rdr2/entry.cpp`, including their Windows-only include block.

### `docs/reports/R55_RDR2_NATIVE_PLAYER_REVIEW.md`

- Line 1: # R55 — RDR2 native-player review against Terminus, and load validation
- Line 13: ## Review against Terminus
- Line 14: | Aspect | Terminus | Aurora | Result |
- Line 21: | Story gating | none (menu works online) | flag clear **and** `main` thread **and** all `NETWORK_*` natives false | Aurora-only; `main` is a heuristic from Terminus's SP script list |
- Line 28: - Nothing was run against RDR2.exe. The Terminus signatures, RDR-Classes offsets, the `startup`/`main` thread assumptions and the TLS read are unverified on any real build; a mismatch fails closed (provider stays off, with a log line naming the missing item).

### `docs/reports/R60_SANDBOX_AUTO_DRIVE.md`

- Line 15: - Kerosene-inspired implementation based on https://kerosene.gg/research/vehicles/auto-drive/ (Kerosene #94, akarakalp). Does not port experimental boat/aircraft driving, blind reverse recovery or the complete named-destination catalogue. Saved locations use Aurora's own bookmarks. Driver task effects require in-game testing; successful dispatch is not a readback guarantee.

### `docs/reports/R61_R71_INVENTORY_LOCATION_CONTINUATION.md`

- Line 12: All changes use current backend interfaces and existing Story Mode validation; no changes to native providers, invokers, hook code or crossmaps. GTA VI gameplay unchanged. Source signatures in both GTA V dictionaries and the RDR2 Terminus dictionary used to implement argument order. GTA V weapon native hashes verified in both crossmaps. RDR2 weapon argument order corroborated by https://www.rdr2mods.com/nativedb/index/_namespace83/ .

### `docs/reports/R61_R71_TATTOO_LOADOUT_RDR2_CONTINUATION.md`

- Line 14: Existing Aurora tattoo catalogue, GTA V edition native crossmaps, supplied Yari native definitions and RDR2 native dictionary. Reviewed Kerosene 0.11.0-alpha camera/wardrobe/body-shape references. No import of build-specific memory layouts. GTA VI character customization, broader body morphology, freecam/cinematic tools (persistent camera ownership and shutdown cleanup require further work), wider inventory/statistics editing, and other superpowers remain outstanding. Lua exposure of these new operations is not implemented in this pass.

### `docs/reports/R72_REFERENCE_CONSOLIDATION.md`

- Line 7: - RDR2 now participates in the shared read-only native dictionary with 7,130 entries, projected from the archived Terminus wrapper declarations and matching crossmap indices. These are wrapper spellings, including transformed parameter names/types, not recovered original database signatures. The generator validates unique hashes and full index coverage. The existing `g_natives` interface automatically selects these entries when RDR2 is selected. No invocation provider, gameplay code or crossmap was changed.
- Line 8: - Added a standard-library-only offline reference index (`tools/vi_reference_index.py`) for the user-supplied GTA VI data dumps and ViceHook reference snapshot. All 18 datasets (285,693 records) are indexed locally in SQLite. Search supports case-insensitive names, reference hashes, category filtering and pagination. Data includes descriptions/attributes in JSON. Native metadata is keyed by full reference hash, keeping both sources side by side with source confidence and discrepancy flags. No runtime addresses are exported.
- Line 17: python tools/vi_reference_index.py build "vicehook-main(1).zip" "gta-vi-data-dumps-main.zip" reference/vi.sqlite
- Line 25: The builder expects the exact ViceHook `natives-1794606036.json` filename and the 18 known dump files. Later archive schemas require review rather than silently importing them. `search` is an offline CLI, not a built-in ImGui catalogue browser. For detailed records the local SQLite `catalogue.detail` column contains original JSON records, where applicable. Generated databases should not be distributed without reviewing the source terms.
- Line 29: See `R72_REFERENCE_AUDIT.json` for the machine-readable result against the supplied snapshots. Both native sources contain 6,829 identical reference hashes. Aurora preserves 464 names missing from ViceHook; 11 namespaces differ. There are no mutually named parameter-count differences; the ViceHook `args` field describes VM cells, not the number of logical parameters (1,280 of the mutually named entries differ on this distinction). There are 1,359 parameter spelling differences after lowercasing and removing whitespace; 55 return-type spelling differences remain after limited aliases are normalized. These are review flags, not proof that signatures or calling conventions changed. No names or types were overwritten.

### `docs/reports/R73_CHARACTER_MODELS.md`

- Line 10: - Model keys are calculated with standard lowercase-name MurmurHash3 x64_128 (seed zero, low 64 bits). The provided ViceHook research documents this scheme and four known key vectors. Catalogue candidates are not evidence of live model availability; unknown or ambiguous sampled keys are shown as unknown.
- Line 16: - User-supplied ViceHook 14 December archive, `docs/research/player-model.md`, `docs/SPAWNING.md`, and `tools/spawnlist.py` (known key vectors). These document the full-width model key and character change limitations. No ViceHook runtime implementation is included.

### `docs/reports/R73_LIVE_WARDROBE.md`

- Line 9: - Kerosene 0.11.0-alpha `src/metaped.cpp` / `src/wardrobe.cpp`, `research/wardrobe/NOTES.md`: inventory-only equip did not reliably alter the visible look; newer code builds a body-compatible item key, requests streaming, polls residency, and invokes equip on the current ped. The engine is not asked to retain a ped pointer in an asynchronous delegate. Existing clothing may layer; Kerosene has additional category-removal and restoration logic not ported here.
- Line 10: - Menyoo DX12 4.3.1 `src/hook.rs`: same key/stream/residency stages; its populated `rvas.json` agrees with Kerosene on the three underlying functions. Menyoo additionally computes a suitable LOD mask for NPC items and supports variations and direct composer operations. This initial pass follows Kerosene's all-LOD policy for ordinary default-pack catalogue items. Items with fewer LODs may time out. Variation hashes are not assumed interchangeable with pack IDs.
- Line 11: - ViceHook 14 December build 1794606036 native data: equip native hash and reference RVA match the selected contract; four logical parameters occupy five VM cells. The discovery result must match the reference RVA. Five internal prologues and the image size must also match before enabling the UI. No arbitrary addresses are loaded from JSON.

### `docs/reports/R73_MENYOO_APPEARANCE_CONTINUATION.md`

- Line 7: - `src/games/gta_vi/features/player/appearance_profiles.hpp`: independent C++20 data model and versioned codec (`AURORA_PRESET VI_METAPED 1`). Preserves both 64-bit model and donor keys, seed, base outfit hash, MetaPed type, ordered item/variation pairs, fat, muscle, height, scale, ordered granular expression values and primary/secondary hair hashes. Zero keys retain Menyoo's sentinel semantics in the data model; no runtime behavior is implied. Bounds are conservative local validation, not game availability checks. Maximum 128 clothing entries and 128 morphs per profile, with duplicate checks; 1024 profiles and 4 MiB library limit.
- Line 9: - `tools/import_vi_outfits.py`: convert one or more Menyoo wardrobe JSON files into Aurora's local format. Preserves standard SavedOutfit fields. Rejects invalid values rather than clipping them; unknown extra fields, including optional donor-specific extensions outside SavedOutfit, are not imported. Does not perform Menyoo's legacy height migration. Requires Python 3 only for conversion; no Rust or Python runtime dependency for Aurora. Output file must not exist.
- Line 21: User-supplied `menyoo-dx12-main.zip`, SHA-256 `6a300a34bff4422ba865b066ec28e50425f73de516d911f23c9dc647faa56a2c`, version 4.3.1, changelog 2026-12-15. `src/trainer.rs` SavedOutfit (around line 216), `save_outfit`/`load_outfit` (around 14747/14817) document the schema and ranges used for interchange. `src/hook.rs` contains `apply_set_permanent_skin`, `should_restore_orig_protag_in_place`, `should_use_player_swap_mgr`, `snapshot_orig_protag_appearance_before_swap`, `restore_orig_protag_appearance_after_swap`, `apply_saved_outfit_full_for_ped_ex`, and pocket cash/weapon snapshot/restore logic. The reference distinguishes identity restoration from merely replacing the model key, and different swap paths for animals and composed outfits.
- Line 27: Menyoo DX12, Copyright (c) 2026 joeplenty, MIT; see `licenses/Menyoo-DX12-MIT.txt`. This archive's root Cargo.toml uses `license-file = "LICENSE"`. The independently written C++/Python code uses the documented file format; it does not copy Rust runtime code.
- Line 31: Fresh portable Debug CMake build with `AURORA_BUILD_LUA_RUNTIME=OFF`. Five selected CTest checks passed: VI appearance profiles, Menyoo outfit import, VI character models, VI reference index, UI/SDK consistency. Includes high-bit 64-bit roundtrip, disk save/replacement, malformed input rejection, duplicate and range checks and no-overwrite converter behavior. Windows DLL/ImGui compilation, Lua runtime, and live gameplay were not tested. No full suite run.

### `docs/reports/R73_POPULATED_REFERENCE_CONTINUATION.md`

- Line 1: # R73 continuation — populated Menyoo reference catalogue
- Line 3: Baseline: R73 Menyoo Appearance Continuation. This remains a partial R73; no live character-switching or appearance application is implemented by this revision.
- Line 7: - Preserves the supplied schema-6 `names.json` in `docs/reference/menyoo/` for reproducibility (43,755 entries in 13 categories). The source describes its provenance as an MIT hash database; the supplied Menyoo source licence remains in `licenses/`. The catalogue is user-supplied reference data, not independently validated in-game.
- Line 14: The supplied `rvas.json` and Menyoo 4.3.1 `config/rvas.example.json` have schema 59 and identical key sets in globals, offsets, hooks and functions (1,706 keys total). `R73_POPULATED_REFERENCE_AUDIT.json` records counts, zero/nonzero counts and SHA-256 fingerprints of inputs. The populated map resolves the absent-reference-data issue, but does not establish compatibility with an executable, callable signatures, object lifetime, streaming, or restoration semantics. No runtime offset map, hooks, direct memory writes or external runtime dependency were added. The raw RVA map is not bundled or loaded by Aurora. No live apply button was introduced.

### `docs/reports/R74_CATALOGUE_NAVIGATION.md`

- Line 7: - Add reference-only object (210,647 drawable/fragment lines), animation dictionary (70,119), item (241) and mission (145) browsers. Files are lazily loaded from assets/catalogues and lists clipped. Search is case-insensitive substring matching; selecting copies text, not a gameplay request. Data from supplied gta-vi-data-dumps-main.zip (commit d8c6bc8dfaa7c1456336f5fdaf74aca85a457e13) and docs/reference/menyoo/names.json. Drawable/fragment names are not guaranteed spawnable.

### `docs/reports/RDR2_TERMINUS_INVOKER_PORT.md`

- Line 1: # RDR2 native invoker: Terminus review and port
- Line 8: `src/games/rdr2/terminus_natives/` (separate from the pre-existing `src/games/rdr2/natives/`, which is an unreferenced ScriptHookRDR2-SDK-style wrapper set):
- Line 12: | `native_types.hpp` | `ScrVector` and handle/value aliases (`Ped`, `Hash`, `BOOL`, ...) in `aurora::rdr2::terminus::natives` |
- Line 17: Regenerate with `python tools/generate_rdr2_terminus_natives.py <Terminus zip or directory>`. Tests: `tests/rdr2_terminus_natives_tests.cpp` (`aurora_rdr2_terminus_natives`).
- Line 19: Usage sketch (game script thread only): supply the engine's `GetNativeHandler(hash)` and `FixVectors(ctx)` in a `Resolver`, call `NativeTable::bind()` once `registration_complete()` is true, hold a `NativeInvoker::Scope` on the script thread, then call `natives::PED::...`. Terminus finds both engine functions by pattern (`E8 ? ? ? ? 42 8B 9C FE` for GetNativeHandler, a relative call; `8B 41 18 4C 8B C1 85` for FixVectors). Aurora does **not** ship a scanner or these signatures as live code: they are build-specific and could not be verified here.
- Line 21: ## Review of the Terminus invoker
- Line 35: 9. **Minor:** 2118 of 7130 names begin with `_` followed by an uppercase letter or are `_NAMESPACE4`, which are reserved identifiers in C++. They compile on MSVC/GCC/Clang and are kept so names match Terminus and the native database; `-Wreserved-identifier` (clang) will warn.
- Line 37: Not changed: `Any` is `int32` (same as Aurora Enhanced and YimMenu), so a float passed positionally to an `Any` parameter is numerically converted, not bit-cast; use `std::bit_cast` yourself or call `call_cells` for such natives.
- Line 43: - `last_registered_probe` (`0xCCB4635A071FB62D`) is copied from Terminus's readiness check and is only as valid as that build.
- Line 49: Only the invoker and its generated tables were ported. Terminus is primarily a Red Dead Online menu; its network, session, protection, spawner and UI code were not touched and the port adds no online functionality. Aurora's documented policy (local, offline story-mode play) is unchanged.

### `docs/sdk/CROSSGAME_SDK.md`

- Line 36: - Aurora v0.6.1 embedded native dictionary, with its existing provenance: Stand/alloc8or Legacy snapshot (2023-12-19), supplied YimMenuV2 Enhanced metadata (archive timestamp 2026-11-26), supplied GTA VI Native Database (archive timestamp 2026-12-06). Retain upstream notices from the original archives and Aurora's THIRD_PARTY.md and licenses directory. This add-on does not redistribute those source archives.

### `docs/sdk/LUA_API.md`

- Line 712: The API does not expose memory addresses, direct native hashes, stat writes or unrestricted external modules (restricted modules and per-script settings are supported). ScriptHook VI is a native-development reference; the API described here is AuroraVI's own scripting interface. See [source architecture](../architecture/CODE_LAYOUT.md) for native validation and implementation details.
- Line 734: These helpers are Aurora-specific interfaces, not a drop-in YimMenu runtime. All values, callbacks and commands belong to the current script. No game backend is added or changed.

### `docs/sdk/NATIVE_DICTIONARY.md`

- Line 7: | GTA V Legacy | 6,568 | Supplied `Stand-OSS-senpai/Stand/natives.hpp`, generated 2023-12-19 from alloc8or NativeDB. Older snapshot, not current build verification. |
- Line 8: | GTA V Enhanced | 6,720 | Supplied `YimMenuV2-enhanced/src/game/gta/invoker/natives_gen9.json`, archive timestamp 2026-11-26. Reference identifiers, not translated current runtime hashes. |
- Line 9: | RDR2 | 7,130 | Archived Terminus generated wrapper declarations and crossmap (alloc8or RDR3 snapshot, builds 1207–1491); wrapper spellings, not independently verified signatures. |

### `docs/vehicle-reference-ports-r12.md`

- Line 3: This pass keeps hashed GTA VI actions on Aurora's typed native invoker and exact-build native discovery. The separate neon addition is an experimental, exact-build private-engine RVA path derived from the supplied M0/Menyoo reference behaviour; it is isolated from the hashed native layer and does not write raw vehicle-component bytes.
- Line 15: - Kerosene 0.11.0: source for flip-upright, tyre repair, speed boost and Cruise Around behaviours. Kerosene documents Cruise Around as car-only and uses the game's Wander task; its Auto Drive feature has broader target/waypoint logic that is not copied here.
- Line 16: - Menyoo DX12 3.1.8 and M0: feature cross-check for flip/recovery and vehicle actions. Their supplied source shows the private component-call pattern used by neon; Aurora implements a narrow guarded version separately and does not copy their source files.
- Line 17: - ViceHook GTA VI 1.0.2.1 native data: source for exact native hashes and RVAs used by the new GTA VI action gates.
- Line 21: - `GET_ENTITY_ROTATION`: ViceHook labels the native `verified-medium`.
- Line 30: - Waypoint Auto Drive: the reference reads `_GET_WAYPOINT_COORDS`, which ViceHook marks as guide-confidence, and its full arrival/reverse/retarget state machine is not present in Aurora. A future port should use a separately verified waypoint-coordinate source.
- Line 31: - Police siren: Kerosene's implementation scans the process image for item definitions and uses private component catalogue state. Aurora does not import that memory scan.
- Line 32: - Neon: the supplied M0 reference provides populated GTA VI 1.0.2.1 RGB and four-channel underglow RVAs, and Menyoo contains the same component-call family. Aurora now includes an independently written, narrowly gated experimental implementation for RGB and left/right/front/back channels. It is not a hashed native route and is not live-verified; see `docs/reports/R12-NEON-PORT.md`. Paint editors, arbitrary part editing and tire-smoke customisation remain excluded.
- Line 33: - Delete spawned vehicle / spawn queue actions: no dependable matching delete native is present in the supplied ViceHook dataset, so no destructive delete action was added.

### `src/core/auto_drive.hpp`

- Line 9: // Story-mode driver task controller. Inspired by Kerosene's Auto Drive (#94).

### `src/core/black_hole.hpp`

- Line 10: // Kerosene 0.12.0 Sandbox (Gamen0ut, PR #174, MIT); see THIRD_PARTY.md.

### `src/games/common/gta_v_black_hole.hpp`

- Line 108: // ScriptHookV-style GTA V integer array: capacity in slot 0, handles at 2,4,...

### `src/games/gta_v_legacy/native_provider.cpp`

- Line 60: // Gameplay path (see script_hook.hpp, from YimMenu). Natives run only on main_persistent, in story mode.

### `src/games/gta_v_legacy/script_hook.hpp`

- Line 8: // Legacy script-context support, taken from YimMenu (legacy, GPL-2.0; see THIRD_PARTY.md):
- Line 16: // Layouts and the signature are for the build YimMenu targeted. A different build can fail the unique-match or

### `src/games/gta_vi/catalogues/reference_labels.inc`

- Line 1: // Display-only labels adapted from Kerosene; see THIRD_PARTY.md.

### `src/games/gta_vi/features/weapons/display_names.hpp`

- Line 8: // Display text only, adapted from ScriptHook VI's CC BY 4.0 weapon names TSV.

### `src/games/gta_vi/natives/black_hole.hpp`

- Line 8: // GTA VI 1.0.2.1 native contracts: Kerosene game.cpp and sandbox.cpp (MIT).

### `src/games/gta_vi/natives/live_wardrobe_win.hpp`

- Line 7: // Reference: Kerosene 0.11.0-alpha src/metaped.cpp (MIT), see docs/reports/R73_LIVE_WARDROBE.md.

### `src/games/gta_vi/natives/vehicle_actions.hpp`

- Line 113: // Kerosene #94: these optional contracts use unique discovery on the already validated build.

### `src/games/rdr2/live/host.cpp`

- Line 59: // Equivalent of Terminus Scripts::RunAsScript: make `thread` the active script thread (and mark the TLS context as

### `src/games/rdr2/live/locate.hpp`

- Line 5: // Signatures and the arithmetic that turns a match into an address are taken from Terminus
- Line 21: // ---- signatures (Terminus) --------------------------------------------------------------------------------
- Line 198: // non-zero (Terminus FindScriptThread). The array is capped at max_threads and every read is checked.
- Line 215: // false. The "main" assumption comes from Terminus's script-name data and is not verified on a live build.

### `src/games/rdr2/terminus_natives/call_context.hpp`

- Line 4: // Ported from Terminus (YimMenu/HorseMenu lineage) `CustomCallContext`, with these deliberate differences:
- Line 6: //     (Terminus wrote only sizeof(T) bytes, leaving stale high bytes in the 64-bit cell);

### `src/games/rdr2/terminus_natives/crossmap.hpp`

- Line 6: // Source: Terminus src/game/rdr/invoker/natives.json (alloc8or RDR3 native database).

### `src/games/rdr2/terminus_natives/invoker.hpp`

- Line 2: // RDR2 native invoker, ported from Terminus `NativeInvoker` (src/game/rdr/invoker/Invoker.hpp).
- Line 8: // Differences from Terminus, each of which fixes a defect found in review (see docs/reports/RDR2_TERMINUS_INVOKER_PORT.md):
- Line 10: //     would be called (Terminus: null function-pointer call);
- Line 35: // The two engine functions Terminus resolves by pattern scan (Pointers.GetNativeHandler / Pointers.FixVectors).
- Line 41: // Terminus treats "the last native registered" as the readiness signal before caching handlers.
- Line 73: // True once the engine has registered its natives (Terminus' CacheHandlers precondition).
- Line 181: // Terminus NativeInvoker::GetNativeHandler(index): the cached original handler, for hooking.
- Line 184: // `FixVectors` is kept for source parity with Terminus' generated wrappers; the runtime vector check

### `src/games/rdr2/terminus_natives/native_types.hpp`

- Line 2: // Script-level value types for the Terminus-derived RDR2 native wrappers.
- Line 4: // Kept in their own namespace so they cannot collide with the global ScriptHook-SDK aliases in ../natives/.

### `tests/legacy_gameplay_tests.cpp`

- Line 317: // 4. Built-in script hook layout (from YimMenu).

### `tests/rdr2_terminus_natives_tests.cpp`

- Line 1: // Portable tests for the Terminus-derived RDR2 native invoker. No game is involved: handlers are fakes.
- Line 128: // --- natives the build does not register: Terminus stored nullptr and called it

### `tools/generate_enhanced_natives.py`

- Line 1: """Generate the GTA V Enhanced crossmap and typed native wrappers from the YimMenuV2 enhanced reference.
- Line 6: Method follows https://github.com/YimMenu/YimMenuV2/blob/enhanced/src/game/gta/invoker/GenerateNatives.py
- Line 93: f.write('// Source: https://github.com/YimMenu/YimMenuV2/tree/enhanced/src/game/gta/invoker '

### `tools/generate_legacy_natives.py`

- Line 1: """Generate the GTA V Legacy crossmap and typed native wrappers from the YimMenu reference.
- Line 7: Index allocation follows https://github.com/YimMenu/YimMenu/blob/master/scripts/generate_natives.py
- Line 119: f.write('// Source: https://github.com/YimMenu/YimMenu/tree/master/scripts (natives.json, crossmap.txt)\n')

### `tools/generate_rdr2_terminus_natives.py`

- Line 1: """Generate the RDR2 crossmap and typed native wrappers from Terminus's natives.json.

### `tools/import_vi_outfits.py`

- Line 2: """Convert Menyoo 4.3.1 Wardrobe JSON files into Aurora local profile records.

### Player-stat reference

- ScriptHookVDotNet Player.cs for the Story Mode SP0/SP1/SP2_TOTAL_CASH convention: https://github.com/scripthookvdotnet/scripthookvdotnet/blob/main/source/scripting_v3/GTA/Player.cs

## Teleport architecture review (R74 cleanup)

Compared the supplied Kerosene 0.11.0-alpha `src/teleport.cpp`, `src/game.cpp` and the Menyoo DX12 4.3.1 `src/hook.rs` (teleport functions and settle handling). These were reviewed for the recommendation in `docs/reports/R74_TELEPORT_REVIEW.md`; no implementation from either source has been added in this revision.

### R75 GTA VI teleport landing

The staged teleport design (low-altitude streaming sweep, ground settling, exact destination handling, water probing and bounded post-landing recovery) is adapted from the supplied Kerosene 0.11.0-alpha `src/teleport.cpp` and `src/game.cpp`, Copyright (c) 2026 ACDevkit and the Kerosene contributors, MIT; see `licenses/Kerosene-MIT.txt`. Aurora uses its own C++20 state machine and existing validated script callback, not the upstream job/fiber system. Native metadata cross-checked against the supplied ViceHook build 1794606036 reference; original licence retained. No external runtime or loader added.

### GTA VI R76 underglow and named parts

The underglow sequence, engine lighting buffer layout and flags-setter RVA are informed by the user-supplied Menyoo-DX12 4.3.1 `src/hook.rs` (`apply_vehicle_neon_on`, `read_vehicle_neon_state`) and populated `rvas.json`. The generated vehicle part display labels derive from its supplied `names.json` (schema 6). See the existing upstream licence discrepancy note above. Aurora uses its own guarded C++ controller, payload, mockable sequence and UI; no upstream Rust code is bundled. These build-specific contracts are reference-derived, not independently live verified.

### R77 — Ped creation
The ped task type, async creation argument contract and visibility activation sequence were checked against the supplied Kerosene 0.11.0-alpha `src/spawn.cpp` and `src/game.cpp` (MIT; original notice in `licenses/Kerosene-MIT.txt`), and its SDK native definitions. The existing Aurora vehicle task controller is extended to use the ped-specific creation contract. Menyoo DX12 `src/hook.rs` was reviewed for creation and lifecycle alternatives; its direct factory and player swap paths were not imported. No new external runtime dependency is required.

## R81 — GTA VI story banking

The currency getter, wallet payment and bank-deposit engine contracts are adapted from the supplied **Kerosene-main.zip** (December 17, 2026), `src/wallet.cpp`, MIT, Copyright (c) 2026 ACDevkit and the Kerosene contributors; see `licenses/Kerosene-MIT.txt`. The reference credits worldsmith and woxa99 (#20) for the payment method/addresses, and realKarasu (#98) and Storm (#125) for the bank slot transaction contract. Aurora uses its own bounded C++ controller and existing script callback; no upstream fiber, raw balance-write path, or additional external runtime is included. The original Kerosene license is retained.


## R82 — Sandbox effects review

Tornado funnel geometry, world-coordinate particle use, and the optional ped impulse
contract are informed by the supplied Kerosene-main.zip (Dec 17, 2026),
`src/sandbox.cpp` and `research/sandbox/NOTES.md`, MIT, Copyright (c) 2026 ACDevkit
and the Kerosene contributors; original notice in `licenses/Kerosene-MIT.txt`.
Aurora implements its own bounded fixed-size controllers and particle layout,
retains its native dictionary and game-specific ABI, and adds no upstream runtime.


## R83 — Earthquake

The Earthquake impulse and camera jolt contracts were cross-checked against the
user-supplied Kerosene-main.zip (December 17, 2026), `src/sandbox.cpp` and
`research/sandbox/NOTES.md` (MIT, Copyright (c) 2026 ACDevkit and the Kerosene
contributors; original notice in `licenses/Kerosene-MIT.txt`).
Aurora implements its own paced shared schedule, distance falloff, bounded
identity cooldowns, and V/VI adapters. The upstream player-vehicle option,
persistent ped permissions, and runtime are not imported.


## R84 — GTA VI ownership and tracker verification

The existing tracker-part removal and empty-slot readback contracts were reviewed
against the supplied Kerosene-main.zip (December 17, 2026),
`src/trackers.cpp` and `research/vehicles/NOTES.md` (MIT, Copyright (c)
2026 ACDevkit and the Kerosene contributors; original notice in
`licenses/Kerosene-MIT.txt`). Aurora's current native dictionary and
build-specific anchors are unchanged. The bounded observation/retry controller,
queue identity handling and combined UI action are Aurora implementations.


## R85 — GTA VI Mod Shop and cosmetic follow

Both supplied Kerosene-main archives (December 17 and December 18, 2026)
were reviewed: `src/vehshop.cpp`, `src/vehmods.cpp`, `src/vehcustom.cpp`,
`src/vehpresets.cpp`, `src/vehsaved.cpp`, `research/vehicles/NOTES.md`,
`research/paint/NOTES.md` and catalogue data. These tuning files are identical
in both supplied snapshots. The live slot-list/part-list and fit/paint native
contracts derive from Kerosene's reference research (MIT, ACDevkit and
contributors; original notice in `licenses/Kerosene-MIT.txt`), including
Gamen0ut's PR #133, fraustiz's issue #128, Marek-Codex's PR #23, and the
credited VISE research by letilav0 (MIT). Slot categories/names and additional
part labels are derived from its `data/vehicle_parts.txt` and merged with
Aurora's existing catalogue, which takes precedence on collisions. Aurora's
existing native dictionary is unchanged. The current-car controller, bounded
transaction/readback, ranked-upgrade and cosmetic-follow logic and ImGui
menu are Aurora implementations. The reference's unrestricted item-add
routine and global catalogue memory scan are not imported.
