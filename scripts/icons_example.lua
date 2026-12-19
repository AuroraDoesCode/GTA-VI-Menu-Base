
local function icon(name, fallback)
    return g_imgui.icon(name) or fallback
end
local star = icon("star", "*")
local horse = icon("horse", "Mount")
local info = icon("circle-info", "Info")
g_imgui.on_window("Font Awesome example", function()
    g_imgui.text(star .. " Aurora icons")
    if g_imgui.button(horse .. " Mount icon##mount_example") then
        g_imgui.notify("Icon button pressed")
    end
    g_imgui.text(info .. " " .. #g_imgui.icon_names() .. " supported icons")
end, 350, 160)
