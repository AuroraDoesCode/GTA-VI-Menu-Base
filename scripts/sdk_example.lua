-- AuroraVI 0.5.0 SDK demonstration. No game changes unless a button is pressed.
local query = ""
local interval = 1000
local task = nil
local samples = 0
local latest_health = nil

local function stop_monitor()
    if task then
        scheduler.cancel(task)
        task = nil
    end
end

local function start_monitor()
    stop_monitor()
    task = scheduler.every(interval, function()
        local p = player.get()
        latest_health = p and p.health or nil
        samples = samples + 1
    end)
end

events.on("ready", function()
    logger.info("Player snapshot available")
end)
events.on("vehicle_entered", function()
    local v = vehicle.get()
    if v then logger.info("Vehicle model: " .. v.model) end
end)
events.on("unready", stop_monitor)
script.on_unload(stop_monitor)

ui.on_draw(function()
    local info = script.info()
    ui.text("Lua SDK " .. info.api_version)
    ui.text("Tasks: " .. scheduler.count())
    ui.separator()
    query = ui.input_text("Label", query)
    interval = ui.input_int("Interval (ms)", interval, 100, 5000)
    if ui.button("Start monitor") then start_monitor() end
    ui.same_line()
    if ui.button("Stop monitor") then stop_monitor() end
    ui.text(query .. " Samples: " .. samples)
    ui.text("Latest health: " .. tostring(latest_health or "unavailable"))
    local p = player.get()
    if p and p.max_health and p.max_health > 0 then
        ui.progress(p.health / p.max_health, "Health")
    end
    if ui.button("Restore health") then
        if player.heal() then
            ui.notify("Health request queued", "info")
        else
            ui.notify("Health request unavailable", "warning")
        end
    end
end)
