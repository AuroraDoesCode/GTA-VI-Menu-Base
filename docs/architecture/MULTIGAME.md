# Aurora 0.6.1 — universal DLL

## Status

The same independent `Aurora.dll` now contains all three target adapters, with a single UI and Lua runtime. The maintainer confirmed v0.5.5 universal DLL loading in all three targets. v0.5.6 added an experimental Enhanced backend, opt-in only; v0.5.7 adds bounded readiness retries and explicit fault diagnostics. The Legacy backend now has an opt-in native provider using its own crossmap/invoker and a guarded ScriptVM callback; Windows and live validation of this revision are pending. VI retains the previous gameplay implementation, subject to its existing validation. Use authorised offline story-mode installations only.

## Build one DLL

Visual Studio 2022 x64 C++ workload, Windows SDK, CMake 3.24+, dependency fetch access. Configure a fresh directory.

```powershell
cmake -S . -B build-universal -G "Visual Studio 17 2022" -A x64 -DAURORA_BUILD_UNIVERSAL=ON -DAURORA_BUILD_INDEPENDENT=OFF -DAURORA_BUILD_V_LEGACY=OFF -DAURORA_BUILD_V_ENHANCED=OFF -DAURORA_BUILD_GAME_PROXY=OFF -DAURORA_BUILD_PREVIEW=OFF -DBUILD_TESTING=OFF
cmake --build build-universal --config Release --target aurora_universal
```

Output:

```text
build-universal/universal/Release/
  Aurora.dll
  AuroraVI/assets/ + scripts/
  AuroraVLegacy/assets/ + scripts/
  AuroraVEnhanced/assets/ + scripts/
```

Deploy the same DLL with the matching data directory, or all three data directories, through your supported offline loader. Do not load it alongside a fixed Aurora DLL. Preserve custom scripts and settings; existing directories are intentionally not renamed. F7 opens the dashboard. The main masthead now reads Aurora.

## Runtime selection

The worker waits for a visible, non-minimised, process-owned window. The exact host rules are preserved from v0.5.4:

| Executable | Window title | Backend |
|---|---|---|
| GTA5.exe | Grand Theft Auto V or Grand Theft Auto V Legacy | Experimental Legacy native backend (explicit offline opt-in) |
| GTA5_Enhanced.exe | Grand Theft Auto V or Grand Theft Auto V Enhanced | Enhanced experimental |
| Other nonempty name | Contains Americas \| | VI candidate |

Matching is ASCII case-insensitive. Known V processes cannot fall back to the VI backend even if their window title contains the VI marker. Unknown or mismatched hosts wait without starting graphics or native discovery. The VI title marker is not proof of a supported build; its existing independent image/anchor checks still apply. Once selected, the backend is fixed for the lifetime of the loaded DLL. An additional window check before renderer startup protects against stale window handles. No game is selected in DllMain. Waiting logs may appear under `AuroraStandalone/aurora_independent.log`; after selection logs and settings use the edition directory. V hosts allow only composition/observe; VI's existing modes are unchanged.

`src/games/universal_bridge.cpp` owns selection and dispatch. The VI engine implementation is unchanged except for its named entry points and version log. Fixed VI and optional DXGI proxy use a small compatibility wrapper. V targets cannot call VI init/stop/access functions. Enhanced has independent init/stop/access entry points. All existing Lua namespaces and edition/capability queries are retained. API version is now 0.6.1. Autoload still waits for a valid player sample and does not start until a valid sample is available. Load `multigame_example.lua` manually to verify the selected identity.

## Optional fixed targets

To build the previous three separately named hosts, configure a different fresh directory:

```powershell
cmake -S . -B build-fixed -G "Visual Studio 17 2022" -A x64 -DAURORA_BUILD_UNIVERSAL=OFF -DAURORA_BUILD_INDEPENDENT=ON -DAURORA_BUILD_V_LEGACY=ON -DAURORA_BUILD_V_ENHANCED=ON -DAURORA_BUILD_GAME_PROXY=OFF -DAURORA_BUILD_PREVIEW=OFF -DBUILD_TESTING=OFF
cmake --build build-fixed --config Release
```

| Target | Output relative to build-fixed |
|---|---|
| aurora_independent | independent/Release/AuroraVI.dll |
| aurora_v_legacy | gta-v-legacy/Release/AuroraVLegacy.dll |
| aurora_v_enhanced | gta-v-enhanced/Release/AuroraVEnhanced.dll |

Both universal and fixed targets preserve `Aurora_Status`, `Aurora_Stop`, `AuroraVI_Status`, and `AuroraVI_Stop` exports. These do not unload the pinned module; restart the game before changing DLLs. The standalone preview and optional VI DXGI proxy are separate development targets, not required for normal universal deployment.

## Verification

23/23 portable CTest cases passed, including dispatcher tests (one process per target, mock backends) and an Enhanced simulated-native test covering read-only mode, offline guards, queue dispatch, readbacks and identity checks. They do not test Windows window enumeration or rendering. Five Lua suites are configured but not rerun due to missing Lua source/headers. Windows build and live tests remain outstanding.

```sh
cmake -S . -B build-portable -DAURORA_BUILD_LUA_RUNTIME=OFF -DAURORA_BUILD_UNIVERSAL=OFF -DAURORA_BUILD_INDEPENDENT=OFF -DAURORA_BUILD_GAME_PROXY=OFF -DAURORA_BUILD_PREVIEW=OFF -DCMAKE_BUILD_TYPE=Debug
cmake --build build-portable
ctest --test-dir build-portable --output-on-failure
```

Live smoke test: run each supported offline game separately with the same DLL, confirm Overview identity, F7, mouse, wheel, Lua Library and multigame example. Confirm Legacy and Enhanced gameplay remain disabled without explicit configuration. In offline Legacy Story Mode, follow the [Legacy native provider procedure](LEGACY.md): validate the read-only sample first, then test one supported player or driver action at a time. Follow the [Enhanced probe procedure](ENHANCED.md) separately. Verify VI existing read-only/native behaviour against the previous working build. If anything fails, return to the fixed target and keep the complete log.

Next: validate the Legacy and Enhanced providers against their target Windows executables, then expand their supported gameplay surfaces. The unified binary does not make native identifiers, ABI, structures or catalogs interchangeable.
