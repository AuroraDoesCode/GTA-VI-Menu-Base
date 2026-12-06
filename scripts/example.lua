-- Local UI example. Never changes a game or accesses game memory.
local clicks, enabled, amount, ticks = 0, false, 0.5, 0
script.spawn(function()
    while true do
        ticks = ticks + 1
        script.wait(250)
    end
end)
ui.on_draw(function()
    ui.text("AuroraVI / Lua example")
    ui.text("Scheduler ticks: " .. ticks)
    if ui.button("Click me") then
        clicks = clicks + 1
        logger.info("Clicked " .. clicks .. " times")
    end
    enabled = ui.checkbox("Example switch", enabled)
    amount = ui.slider("Example amount", amount, 0.0, 1.0)
    ui.text(string.format("Clicks: %d | Amount: %.2f", clicks, amount))
    ui.image("sidebar.png", 160, 128)
end)
script.on_unload(function() logger.info("Example unloaded") end)
logger.info("Example loaded")
