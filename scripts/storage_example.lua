local helpers = require("modules.helpers")
local monitor = config.get("monitor", false)

ui.on_draw(function()
    local previous = monitor
    monitor = ui.checkbox("Monitor health", monitor)
    if monitor ~= previous then
        config.set("monitor", monitor)
        local ok, err = config.save()
        if not ok then ui.notify(err, "error") end
    end
    local p = player.get()
    if monitor and p and p.max_health then
        ui.progress(helpers.percent(p.health, p.max_health), "Health")
    end
end)
