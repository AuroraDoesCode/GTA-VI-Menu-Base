# Editor support

`auroravi.lua` contains Lua Language Server definitions, not executable runtime code. In your script project's `.luarc.json`, set `runtime.version` to `Lua 5.4` and add the absolute path to this `sdk` directory to `workspace.library`. The sample `.luarc.json` is intended for this directory only; adjust paths when copying it elsewhere. Do not copy `auroravi.lua` into the live scripts folder. See `docs/sdk/LUA_API.md` for exact limits, return values and native request semantics. Snapshot returns are currently annotated as generic tables.
