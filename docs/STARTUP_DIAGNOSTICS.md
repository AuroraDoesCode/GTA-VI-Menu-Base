# v0.2.5 — nonblocking window-probe diagnostics

User testing of v0.2.3 confirmed creation-only observation and initial Present pass-through, followed by game loading. Full gameplay stability is still to be checked. The exact previous fault is not confirmed.

Build x64 MSVC with the existing static CRT settings. Use only a local authorized test environment. Close the host between mode changes. In the game directory:

```powershell
Set-Content AuroraVI\graphics_mode.txt -Value "capture" -Encoding ascii
```

| Mode | Test / expected result |
| --- | --- |
| forward | DXGI forwarding only |
| observe | Factory and swapchain creation observations only |
| present | Tested v0.2.3 pass-through, no retained queue |
| capture | Retain a direct D3D12 queue; verify the matching live swapchain device once, without a title query or ImGui |
| attach | Create private ImGui context and DX12 backend/resources; no frame submission |
| label | Draw purple AuroraVI Connected label, no menu, textures or Lua |
| menu | Full blank dashboard, F7 toggles; script manager disabled |
| overlay | Full blank dashboard and explicitly loaded local Lua scripts |

Missing or unrecognized mode defaults to present. Start in capture, progress to attach, label, menu, overlay only when each previous stage is stable. No rebuilding is needed to change modes. The initial menu is hidden. Restart for each change. Capture mode deliberately does not check window titles. For attach and later, an independent worker confirms the exact Americas title while the Present thread continues without waiting. The worker holds no graphics lock and is pinned to the process lifetime until it confirms a title; no automatic migration or revalidation of the title after confirmation. Visibility and process ownership are checked before rendering.

Log: AuroraVI/aurora_graphics.log. Expected markers:
- Direct queue captured; no Release hook installed
- Capture verification: querying swapchain3 / swapchain device / queue device
- Visible process-owned Americas swapchain window detected (attach and later)
- Direct queue and live swapchain device match; no renderer attached (capture)
- Capture Present forwarding returned 0x00000000 (capture; or Present1)
- ImGui/DX12 attachment entered / completed (attach and later)
- First Aurora label frame completed (label)
- Dashboard ready; F7 opens AuroraVI (menu and overlay)

Release interception is removed in every mode. The proxy retains a bounded collection of queues, not swapchain references, and checks the current HWND and matching DX12 device before drawing. No automatic migration after attachment; restart if swapchain recreation occurs. Raw swapchain alias reuse is a remaining limitation without lifetime notifications. Rendering still uses the existing conservative GPU fence waits. SDR RGBA8/BGRA8 only; no HDR, frame generation or wrapped queue compatibility established. Keep frame generation disabled for testing. No game memory features or trainer code. If a stage crashes, revert to the preceding working mode and collect the new log and Event Viewer details. Missing log markers are not a crash stack.

Native Windows build and live rendering unverified here. Archive and source diff checks are not runtime validation.

The v0.2.4 user log established queue acquisition and entry to Present, followed by a Windows application hang. The subsequent GetWindowTextW call was a suspected synchronous-message deadlock, not a confirmed stack trace. This revision removes that query from the render path. A separate title worker can itself wait on an unresponsive window, but graphics code never waits for it.
