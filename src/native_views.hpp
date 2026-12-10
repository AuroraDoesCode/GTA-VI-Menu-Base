#pragma once
namespace aurora::native_views {
inline constexpr auto bootstrap = R"lua(
-- Read-only snapshot facade. Not a native invoker.
local supports, player_get, vehicle_get, world_clock = game.supports, player.get, vehicle.get, world.clock
local M = {ENTITY = {}, VEHICLE = {}, CLOCK = {}}
local local_player, current_vehicle = {}, {}

function M.local_player() return local_player end
function M.current_vehicle() return current_vehicle end

local function snapshot(subject, expected, getter, capability)
    if not rawequal(subject, expected) then return nil, "unsupported subject" end
    if not supports(capability) then return nil, "capability unavailable" end
    local value = getter()
    if type(value) ~= "table" then return nil, "snapshot unavailable" end
    return value
end

local function number_field(subject, expected, getter, capability, field)
    local data, reason = snapshot(subject, expected, getter, capability)
    if not data then return nil, reason end
    local value = data[field]
    if type(value) ~= "number" or value ~= value or math.abs(value) == math.huge then
        return nil, "field unavailable"
    end
    return value
end

function M.ENTITY.GET_ENTITY_HEALTH(subject)
    return number_field(subject, local_player, player_get, "player.health", "health")
end
function M.ENTITY.GET_ENTITY_MAX_HEALTH(subject)
    return number_field(subject, local_player, player_get, "player.health", "max_health")
end
function M.ENTITY.GET_ENTITY_HEADING(subject)
    return number_field(subject, local_player, player_get, "player.read", "heading")
end
function M.ENTITY.GET_ENTITY_COORDS(subject)
    local p, reason = snapshot(subject, local_player, player_get, "player.read")
    if not p then return nil, reason end
    for _, key in ipairs({"x", "y", "z"}) do
        local n = p[key]
        if type(n) ~= "number" or n ~= n or math.abs(n) == math.huge then
            return nil, "coordinates unavailable"
        end
    end
    return {x = p.x, y = p.y, z = p.z}
end
function M.VEHICLE.GET_VEHICLE_ENGINE_HEALTH(subject)
    return number_field(subject, current_vehicle, vehicle_get, "vehicle.read", "engine_health")
end
function M.VEHICLE.GET_VEHICLE_BODY_HEALTH(subject)
    return number_field(subject, current_vehicle, vehicle_get, "vehicle.read", "body_health")
end
local function clock_field(field)
    if not supports("world.clock") then return nil, "capability unavailable" end
    local t = world_clock()
    local n = type(t) == "table" and t[field]
    local max = field == "hour" and 23 or 59
    if type(n) ~= "number" or n % 1 ~= 0 or n < 0 or n > max then
        return nil, "clock unavailable"
    end
    return n
end
function M.CLOCK.GET_CLOCK_HOURS() return clock_field("hour") end
function M.CLOCK.GET_CLOCK_MINUTES() return clock_field("minute") end
-- Explicit registry of implemented snapshot views, independent of dictionary presence.
local views = {}
for _, ns in ipairs({"ENTITY", "VEHICLE", "CLOCK"}) do
    for name, fn in pairs(M[ns]) do views[ns .. "::" .. name] = fn end
end
local find = g_natives.find
function g_natives.binding(name)
    assert(type(name) == "string" and #name <= 128, "expected reference name")
    local entry, reason = find(name)
    local key = entry and (entry.namespace .. "::" .. entry.name) or name
    return { listed = entry ~= nil, kind = views[key] and "snapshot" or "none",
             reference = entry, reason = reason }
end
-- The native-style names expose only the snapshot views above.
g_native_views = M
ENTITY, VEHICLE, CLOCK = M.ENTITY, M.VEHICLE, M.CLOCK
)lua";
}
