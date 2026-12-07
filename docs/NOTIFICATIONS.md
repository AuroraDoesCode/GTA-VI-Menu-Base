# Custom notifications (0.4.14)

Adapted from the user's EnhancedDev `notifications.lua`: dark cards, severity accents, 4.2-second countdown, 180 ms fade-in and 350 ms fade-out, up to three cards, 500 ms duplicate suppression and a replaceable preview. The menu draws these cards within its own region, at the lower right. They are non-interactive ImGui foreground drawing, not new windows or input hooks. Notifications are not displayed while the in-game menu is hidden; their wall-clock lifetime continues. Long messages are limited to 140 UTF-8 bytes and clipped to the card. Settings has enable, animation, preview and clear controls (session-only).

```lua
ui.notify("Hello from Aurora", "info")
notifications.push("Example completed", "success")
ui.notify("Check the game state", "warning")
ui.notify("Something went wrong", "error")
```

Both functions return whether the message was queued (false if deduplicated). Tone defaults to `info`. Use only for actual events, not every draw frame. The API works in loaded scripts, scheduled tasks and UI callbacks. Script errors and load/unload events are automatically reported. Player and vehicle completion counts are observed from snapshots; native return is not proof of an effect. Stat read/write feedback follows the bridge's verified status. The notification layer does not invoke natives or modify the bridge.
