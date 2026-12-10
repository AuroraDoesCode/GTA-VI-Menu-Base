-- Game-independent UI/HUD example. No game actions or native calls.
local show_hud = true
local choice = 1
local size = 16
local red, green, blue = 0.7, 0.35, 1.0
local root = menu.my_root()
root:action("Show drawing window", function() g_imgui.set_window_visible(true) end)
root:action("Toggle example HUD", function() show_hud = not show_hud end)

g_imgui.on_window("Aurora drawing demo", function()
    g_imgui.text_colored("Custom drawing and widgets", 220, 180, 255)
    show_hud = g_imgui.checkbox("Display HUD", show_hud)
    choice = g_imgui.combo("Shape", choice, {"Circle", "Triangle"})
    size = g_imgui.slider_int("Text size", size, 10, 28)
    red, green, blue = g_imgui.color_edit3("Accent", red, green, blue)
    g_imgui.child("preview info", 0, 100, function()
        g_imgui.table("options", 2, function()
            g_imgui.table_next_column()
            g_imgui.text("Renderer")
            g_imgui.table_next_column()
            g_imgui.text("ImGui")
            g_imgui.table_next_column()
            g_imgui.text("HUD")
            g_imgui.table_next_column()
            g_imgui.text(show_hud and "Enabled" or "Disabled")
        end)
    end)
    if g_imgui.button("Close window") then g_imgui.set_window_visible(false) end
end, 420, 320)

g_draw.on_draw(function()
    if not show_hud then return end
    local w, h = g_draw.screen_size()
    if w < 300 or h < 150 then return end
    local r, g, b = math.floor(red*255), math.floor(green*255), math.floor(blue*255)
    g_draw.rect_filled(20, 20, 260, 74, 20, 16, 30, 225, 8)
    g_draw.rect(20, 20, 260, 74, r, g, b, 255, 8, 1.5)
    g_draw.text(36, 32, "Aurora HUD", 245, 235, 255, 255, size)
    g_draw.text(36, 61, "F7 toggles menu", 200, 190, 215, 255, 13)
    if choice == 1 then
        g_draw.circle_filled(253, 57, 10, r, g, b, 255)
    else
        g_draw.triangle_filled(243, 66, 263, 66, 253, 46, r, g, b, 255)
    end
end)
