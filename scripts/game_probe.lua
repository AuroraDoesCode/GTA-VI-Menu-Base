-- Snapshot-only: runs on the Lua/UI thread, never invokes engine handlers.
ui.on_draw(function()
    ui.text("Native API: " .. game.status())
    ui.text("Unique candidates: " .. game.native_count())
    ui.text("Ambiguous identifiers: " .. game.ambiguous_count())
    local p = game.player()
    if not p then ui.text("No current player sample"); return end
    ui.text(string.format("Position: %.2f, %.2f, %.2f", p.x, p.y, p.z))
    ui.text(string.format("Health: %d | Heading: %.2f | Model: %08X", p.health, p.heading, p.model))
    ui.text("In vehicle: " .. tostring(p.in_vehicle))
    ui.text("Game frame: " .. p.frame .. " | Game timer: " .. p.timer_ms)
end)
