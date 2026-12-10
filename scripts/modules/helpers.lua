local helpers = {}

function helpers.percent(value, maximum)
    if maximum <= 0 then return 0 end
    return util.clamp(value / maximum, 0, 1)
end

return helpers
