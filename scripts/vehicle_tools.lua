-- AuroraVI offline vehicle API example. Load explicitly from Lua & scripts.
ui.on_draw(function()
    local v = game.vehicle()
    if v then
        ui.text("Model: " .. v.model)
        ui.text(string.format("Speed: %.1f km/h", v.speed * 3.6))
        ui.text(string.format("Engine %.2f | Body %.2f", v.engine_health, v.body_health))
        if ui.button("Repair") then game.vehicle_repair() end
        if ui.button("Wash") then game.vehicle_wash() end
        if ui.button("Stop") then game.vehicle_speed(0) end
        if ui.button("Enable protection") then game.vehicle_protection(true) end
        if ui.button("Disable protection") then game.vehicle_protection(false) end
    else
        ui.text("Enter a vehicle to use the modifier.")
    end
    local status, busy, done, failed = game.vehicle_action_status()
    ui.text(status .. " | busy=" .. tostring(busy))
    ui.text("Completed " .. done .. " / failed " .. failed)
    -- From a deliberate user action on foot in an open area:
    -- game.spawn_vehicle("<16-digit model key from Vehicles>", false)
end)
