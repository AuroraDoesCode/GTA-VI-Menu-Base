-- Offline story-mode example. No changes until a button is clicked.
ui.on_draw(function()
    local p = game.player()
    if not p then ui.text('Waiting for player sample'); return end
    ui.text(string.format('Health: %d / %s', p.health, tostring(p.max_health)))
    if not p.writes_enabled then ui.text('native-player mode is not ready'); return end
    if ui.button('Heal player') then logger.info('Heal queued: ' .. tostring(game.heal())) end
    if ui.button('Clear wanted') then game.clear_wanted() end
    local god=ui.checkbox('God mode (requested)',p.god_requested)
    if god~=p.god_requested then game.set_god_mode(god) end
    local vis=ui.checkbox('Visible',p.visible)
    if vis~=p.visible then game.set_visible(vis) end
    if p.wanted_cap_available then
        ui.text('Wanted cap: ' .. tostring(p.wanted_cap))
        local never=ui.checkbox('Never wanted (preventive cap)',p.never_wanted)
        if never~=p.never_wanted then game.set_never_wanted(never) end
    end
    local status, done, failed=game.action_status()
    ui.text(status .. ' | ' .. done .. ' completed | ' .. failed .. ' rejected')
end)
