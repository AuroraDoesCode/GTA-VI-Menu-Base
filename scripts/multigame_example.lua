local root = menu.my_root()
root:label("Game: " .. game.title() .. " / " .. game.edition())
root:label("Backend: " .. game.backend())
root:action("Check character", function()
    if game.supports("player.health") then
        local state = player.get()
        if state then logger.info("Health: " .. tostring(state.health)) end
    else
        logger.info("Character capability unavailable in this backend")
    end
end)
root:action("Test notification", function()
    notifications.push("Shared Aurora Lua SDK", "info")
end)
