for _, edition in ipairs({'legacy','enhanced','vi'}) do
    mock_edition = edition
    mock_ready = false
    local p = g_native_views.local_player()
    local v = g_native_views.current_vehicle()
    assert(ENTITY == g_native_views.ENTITY and VEHICLE == g_native_views.VEHICLE)
    assert(ENTITY.GET_ENTITY_HEALTH(p) == nil)
    assert(CLOCK.GET_CLOCK_HOURS() == nil)
    mock_ready = true
    assert(ENTITY.GET_ENTITY_HEALTH(p) == 100)
    assert(ENTITY.GET_ENTITY_MAX_HEALTH(p) == 200)
    assert(ENTITY.GET_ENTITY_HEADING(p) == 42)
    assert(ENTITY.GET_ENTITY_COORDS(p).z == 3)
    assert(ENTITY.GET_ENTITY_HEALTH(v) == nil)
    assert(ENTITY.GET_ENTITY_HEALTH(123) == nil)
    assert(VEHICLE.GET_VEHICLE_ENGINE_HEALTH(v) == 900)
    assert(VEHICLE.GET_VEHICLE_BODY_HEALTH(v) == 800)
    assert(CLOCK.GET_CLOCK_HOURS() == 12 and CLOCK.GET_CLOCK_MINUTES() == 34)
    assert(g_natives.binding('GET_ENTITY_HEALTH').kind == 'snapshot')
    assert(g_natives.binding('ENTITY::GET_ENTITY_HEALTH').listed)
    assert(g_natives.binding('ENTITY::DELETE_ENTITY').kind == 'none')
    assert(ENTITY.DELETE_ENTITY == nil)
    mock_player.health = 0/0
    assert(ENTITY.GET_ENTITY_HEALTH(p) == nil)
    mock_player.health = 100
    mock_player.z = math.huge
    assert(ENTITY.GET_ENTITY_COORDS(p) == nil)
    mock_player.z = 3
    mock_clock.hour = 24
    assert(CLOCK.GET_CLOCK_HOURS() == nil)
    mock_clock.hour = 12
end
