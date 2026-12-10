-- Read-only native reference browser. No runtime native execution.
local query, offset = "", 0
local page_size = 8
local selected
local rows, total, next_offset = {}, 0, nil
local function refresh()
    rows, total, next_offset = g_natives.search(query, offset, page_size)
    selected = nil
end
refresh()
g_imgui.on_draw(function()
    g_imgui.text(game.title() .. " / " .. game.edition())
    g_imgui.text(g_natives.source())
    g_imgui.text("Reference entries: " .. g_natives.count())
    local updated = g_imgui.input_text("Search", query):sub(1, 128)
    if updated ~= query then query, offset = updated, 0; refresh() end
    g_imgui.text("Matches: " .. total)
    if offset > 0 and g_imgui.button("Previous") then offset = math.max(0, offset - page_size); refresh() end
    if next_offset and g_imgui.button("Next") then offset = next_offset; refresh() end
    for i, row in ipairs(rows) do
        if g_imgui.button(row.namespace .. "::" .. row.name .. "##native" .. i) then selected = row end
    end
    if selected then
        g_imgui.separator()
        g_imgui.text(selected.namespace .. "::" .. selected.name)
        g_imgui.text("Reference hash: " .. (selected.hash or "none (wrapper)"))
        g_imgui.text("Returns: " .. selected.return_type)
        if selected.wrapper_of then g_imgui.text("Wrapper of: " .. selected.wrapper_of) end
        for _, p in ipairs(selected.params) do g_imgui.text(p.type .. " " .. p.name) end
        g_imgui.text("Runtime support not established by this dictionary.")
    end
end)
