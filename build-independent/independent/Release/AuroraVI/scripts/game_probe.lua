-- Read-only candidate discovery; no engine functions are executed.
ui.on_draw(function()
    ui.text("Native API: " .. game.status())
    ui.text("Unique candidates: " .. game.native_count())
    ui.text("Ambiguous identifiers: " .. game.ambiguous_count())
    ui.text("Live calls disabled until ABI / script context validated")
end)
