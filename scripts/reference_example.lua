-- Synthetic offline reference data, not actual game globals or locals.
local edition = game.edition() == 'legacy' and 'legacy' or 'enhanced'
g_globals.load_reference({edition=edition, build='example-only', source='Synthetic SDK example', entries={
    {name='example_counter',type='integer',description='Illustrative counter'},
    {name='example_enabled',type='boolean',description='Illustrative flag'},
}})
g_locals.load_reference({edition=edition, build='example-only', source='Synthetic SDK example', entries={
    {script='example_script',name='example_stage',type='integer',description='Illustrative stage'},
}})
g_imgui.on_draw(function()
    g_imgui.text('Offline reference example (synthetic)')
    local source=g_globals.source()
    g_imgui.text(source.edition .. ' / ' .. source.build)
    for _,row in ipairs(g_globals.list()) do g_imgui.text(row.name .. ': ' .. row.type) end
    for _,row in ipairs(g_locals.list()) do g_imgui.text(row.script .. ' / ' .. row.name .. ': ' .. row.type) end
    local status=g_stats.snapshot()
    g_imgui.text('Stats editor available: ' .. tostring(status.available))
end)
