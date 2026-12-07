# AuroraVI Foundation — Lua API 0.1

The standalone host embeds Lua 5.4.8 in normal builds. This is a new API, not binary or source compatible with the old Rust Menyoo API. Scripts are ordinary `.lua` text files in the executable's `scripts/` directory, loaded manually. UTF-8 is recommended. The script manager discovers files on each visible frame; no reload-folder command is necessary. Select a file to see its controls and use Load, Unload or Reload. The log is an in-memory list of the last 256 messages (Clear log resets it); no persistent log file is currently generated.

## Runtime

| Function | Meaning |
|---|---|
| `logger.info(message)` | Append a message, truncated to 1024 bytes, prefixed with script filename. |
| `script.spawn(function)` | Register a coroutine task while the script loads. Runs once each eligible host frame until the function returns or errors. |
| `script.wait(ms)` | Yield a spawned task for 0–3,600,000 ms. Zero waits until the next scheduler tick. Only callable from a yieldable spawned task. |
| `script.on_unload(function)` | Register the one unload callback at load time. Replaces any earlier callback. |
| `ui.on_draw(function)` | Register the one drawing callback at load time. Called only while its script is selected on Lua & scripts. |

Tasks keep running if the dashboard is hidden. Minimising the standalone window pauses host ticks. Waits use monotonic time; they resume on the first eligible host frame at or after their due time. Callbacks execute serially on the application thread. Do not busy-wait. There is no OS threading API. Callback errors appear in the log; a failing task is removed, a failing draw callback is disabled until reload. On unload the Lua state and its tasks are destroyed. Failed initial loads are discarded without invoking the unload callback.

## Widgets (only in `ui.on_draw`)

| Function | Returns |
|---|---|
| `ui.text(text)` | Nothing; displays literal text. |
| `ui.button(label)` | `true` on activation, otherwise `false`. |
| `ui.checkbox(label, current)` | The updated boolean value. |
| `ui.slider(label, current, min, max)` | The updated float value. Finite values, `min < max`. |
| `ui.image(relative_png, width, height)` | `true` when submitted; `false` on failure. Logical dimensions 1–1024 each. |

Always store returned state in a Lua local. Keep the order of interactive widgets consistent between frames, as the host uses call-order IDs in addition to labels. The host owns all ImGui Begin/End scopes; scripts cannot unbalance the stack. This version has no arbitrary windows, child panels, style stack manipulation, drag controls or raw draw-list functions exposed to Lua. Sprite UVs are used internally by the sidebar; the Lua image function currently displays a full PNG.

```lua
local enabled = false
local amount = 0.5
local ticks = 0
script.spawn(function()
    while true do
        ticks = ticks + 1
        script.wait(250)
    end
end)
ui.on_draw(function()
    ui.text("Ticks: " .. ticks)
    enabled = ui.checkbox("Enabled", enabled)
    amount = ui.slider("Amount", amount, 0, 1)
    if ui.button("Reset") then amount = 0.5 end
    ui.image("sidebar.png", 160, 128)
end)
script.on_unload(function() logger.info("Unloaded") end)
```

## Asset rules

Relative PNG paths are resolved inside `assets/`. Canonical paths outside that directory and absolute paths are rejected. File size <= 16 MiB, dimensions <= 2048x2048; max 32 cached images in a process including the sidebar. Windows Imaging Component converts images to RGBA. Textures are uploaded to real D3D12 GPU resources, cached until process exit and released after GPU work completes. Image loads may briefly stall the host on their first use. Do not load many large textures. Custom sprite-sheet crops are planned for a future Lua revision; no native pointers or descriptors are exposed.

## Limits and trust

Each Lua state has an 8 MiB allocator limit, up to 16 tasks and a 50,000 Lua instruction budget per load/callback/resume. Max eight scripts active, 256 KiB source each, 128 UI calls per draw. Budget resets on every coroutine resume. The runtime opens only base, table, string, math and UTF-8 libraries, excluding file loaders, dynamic loading, protected calls, metatable creation and garbage-collection controls; no `os`, `io`, `debug`, `package` or raw coroutine library. These are development guardrails, **not a hardened security sandbox**. Native library calls may not be interruptible by Lua instruction hooks. Run trusted scripts only.

## Not implemented

Game/player/vehicle/world APIs, native invocation, memory access, DLL injection, game input capture, in-game overlay, retained old `imgui.submit`, and an external plugin ABI are deliberately absent. The first stage is an independently testable UI and scripting foundation.

## Optional native discovery bridge (0.3.1)

`game.status()`, `game.native_count()` and `game.ambiguous_count()` return diagnostic snapshots. The earlier `game.ticks()`, `game.request_mission_hash()` and `game.mission_hash()` remain for source compatibility but the live bridge returns 0, false and nil respectively. No actual engine calls or arbitrary native invocation are exposed to Lua. See [GAME_API.md](GAME_API.md).

## Live composition-host player API (0.4.1)

The earlier limitations above describe the standalone preview. Composition mode now offers a live read-only snapshot and an opt-in typed player action API. See [PLAYER_API.md](PLAYER_API.md) for the complete list and setup. Scripts are still loaded manually; a successful action return means accepted into a queue, not completed.
