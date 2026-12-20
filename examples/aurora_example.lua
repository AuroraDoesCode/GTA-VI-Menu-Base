-- Copy into GTA IV/AuroraIV.scripts/ and start from Aurora's Lua page.
-- Read-only example: logs actual game telemetry every five seconds.
aurora.log("Aurora Lua " .. _VERSION .. " initialized")
aurora.on_tick(function(dt)
    local state = aurora.snapshot()
    if state then
        aurora.log(string.format("Health %d | Armour %d | Wanted %d | Speed %.1f km/h",
            state.health, state.armour, state.wanted, math.abs(state.speed_mps) * 3.6))
    end
end, 5000)
