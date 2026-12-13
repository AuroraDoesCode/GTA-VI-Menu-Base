

game = {}


function game.title() end


function game.edition() end


function game.backend() end


function game.build() end


function game.supports(capability) end


function game.status() end


function game.capabilities() end


function game.native_count() end


function game.ambiguous_count() end


function game.ticks() end


function game.request_mission_hash() end


function game.mission_hash() end


function game.player() end


function game.heal() end


function game.set_ragdoll_allowed(allowed) end


function game.set_seatbelt(enabled) end


function game.set_heading(degrees) end


function game.clock() end


function game.set_clock(hour, minute) end


function game.pause_clock(paused) end


function game.set_weather(index) end


function game.reset_weather() end


function game.set_rain(intensity) end


function game.set_time_scale(scale) end


function game.restore_vitals() end


function game.freeze_player(enabled) end


function game.set_infinite_ammo(enabled) end


function game.refill_ammo() end


function game.scan_weapons() end


function game.give_weapon(hash32) end


function game.give_all_weapons() end


function game.set_health_percent(percent) end


function game.set_god_mode(enabled) end


function game.set_visible(visible) end


function game.clear_wanted() end


function game.set_never_wanted(enabled) end


function game.teleport(x, y, z) end


function game.action_status() end


function game.vehicle() end


function game.spawn_vehicle(model_key, warp, ground) end


function game.vehicle_repair() end


function game.vehicle_wash() end


function game.vehicle_dirt(level) end


function game.vehicle_door(index, open) end


function game.vehicle_restore_engine() end


function game.vehicle_take_ownership() end


function game.vehicle_auto_repair(enabled) end


function game.vehicle_max_performance() end


function game.vehicle_engine(enabled) end


function game.vehicle_protection(enabled) end


function game.vehicle_gravity(enabled) end


function game.vehicle_handbrake(enabled) end


function game.vehicle_neon_channels(left, right, front, back) end


function game.vehicle_neon_colour(red, green, blue) end


function game.vehicle_ground() end


function game.vehicle_close_doors() end


function game.vehicle_lights(mode) end


function game.vehicle_speed(mps) end


function game.vehicle_power(multiplier) end


function game.vehicle_top_speed(percent) end


function game.vehicle_action_status() end

player = {}


function player.get() end


function player.heal() end


function player.clean() end


function player.auto_heal(enabled) end


function player.undo_teleport() end


function player.restore_vitals() end


function player.set_god_mode(enabled) end


function player.set_visible(visible) end


function player.clear_wanted() end


function player.set_never_wanted(enabled) end


function player.teleport(x, y, z) end


function player.set_heading(degrees) end


function player.set_health_percent(percent) end


function player.freeze(enabled) end


function player.set_ragdoll_allowed(allowed) end


function player.set_seatbelt(enabled) end


function player.action_status() end

weapons = {}


function weapons.set_infinite_ammo(enabled) end


function weapons.refill_ammo() end


function weapons.scan() end


function weapons.give(hash32) end


function weapons.give_all() end

vehicle = {}


function vehicle.get() end


function vehicle.spawn(model_key, warp, ground) end


function vehicle.repair() end


function vehicle.set_locked(enabled) end


function vehicle.auto_protection(enabled) end


function vehicle.wash() end


function vehicle.set_dirt(level) end


function vehicle.set_door(index, open) end


function vehicle.restore_engine() end


function vehicle.take_ownership() end


function vehicle.auto_repair(enabled) end


function vehicle.max_performance() end


function vehicle.set_engine(enabled) end


function vehicle.set_protection(enabled) end


function vehicle.set_gravity(enabled) end


function vehicle.set_handbrake(enabled) end


function vehicle.set_neon_channels(left, right, front, back) end


function vehicle.set_neon_colour(red, green, blue) end


function vehicle.set_neon_channels(left, right, front, back) end


function vehicle.set_neon_colour(red, green, blue) end


function vehicle.ground() end


function vehicle.close_doors() end


function vehicle.set_lights(mode) end


function vehicle.set_speed(mps) end


function vehicle.set_power(multiplier) end


function vehicle.set_top_speed(percent) end


function vehicle.action_status() end

world = {}


function world.clock() end


function world.set_clock(hour, minute) end


function world.pause_clock(paused) end


function world.set_weather(index) end


function world.reset_weather() end


function world.set_rain(intensity) end


function world.set_time_scale(scale) end


function world.hold_weather(enabled, index) end


function world.hold_time_scale(enabled, scale) end

stats = {}


function stats.snapshot() end

scheduler = {}


function scheduler.spawn(fn) end


function scheduler.wait(ms) end


function scheduler.after(ms, fn) end


function scheduler.every(ms, fn) end


function scheduler.cancel(id) end


function scheduler.count() end

events = {}


function events.on(name, fn) end

script = {}


function script.info() end


function script.on_unload(fn) end


function script.spawn(fn) end


function script.wait(ms) end


function script.cancel(id) end

g_imgui = {}
ui = g_imgui


function g_imgui.on_draw(fn) end


function g_imgui.text(text) end


function g_imgui.button(label) end


function g_imgui.checkbox(label, current) end


function g_imgui.slider(label, current, min, max) end


function g_imgui.image(path, width, height) end


function g_imgui.separator() end


function g_imgui.same_line() end


function g_imgui.input_text(label, current) end


function g_imgui.input_int(label, current, min, max) end


function g_imgui.progress(fraction, label) end


function g_imgui.notify(message, tone) end


function g_imgui.on_window(title, fn, width, height) end


function g_imgui.set_window_visible(visible) end


function g_imgui.is_window_visible() end


function g_imgui.slider_float(label, current, min, max) end


function g_imgui.slider_int(label, current, min, max) end

function g_imgui.spacing() end


function g_imgui.dummy(width, height) end


function g_imgui.text_colored(text, r, g, b, a) end


function g_imgui.set_next_item_width(width) end


function g_imgui.selectable(label, selected) end


function g_imgui.combo(label, selected, items) end


function g_imgui.color_edit3(label, r, g, b) end


function g_imgui.child(label, width, height, fn) end


function g_imgui.table(label, columns, fn) end


function g_imgui.table_next_column() end

g_draw = {}


function g_draw.on_draw(fn) end


function g_draw.rect(x, y, w, h, r, g, b, a, rounding, thickness) end


function g_draw.rect_filled(x, y, w, h, r, g, b, a, rounding) end


function g_draw.rect_gradient(x, y, w, h, tl_r, tl_g, tl_b, tl_a, tr_r, tr_g, tr_b, tr_a, br_r, br_g, br_b, br_a, bl_r, bl_g, bl_b, bl_a) end


function g_draw.line(x, y, x2, y2, r, g, b, a, thickness) end


function g_draw.circle(x, y, radius, r, g, b, a, thickness) end


function g_draw.circle_filled(x, y, radius, r, g, b, a) end


function g_draw.triangle(x, y, x2, y2, x3, y3, r, g, b, a, thickness) end


function g_draw.triangle_filled(x, y, x2, y2, x3, y3, r, g, b, a) end


function g_draw.text(x, y, text, r, g, b, a, size) end


function g_draw.image(path, x, y, w, h, r, g, b, a) end


function g_draw.screen_size() end


function g_draw.text_size(text, size) end

notifications = {}


function notifications.push(message, tone) end

logger = {}


function logger.info(message) end

config = {}


function config.get(key, default) end


function config.set(key, value) end


function config.save() end

util = {}


function util.monotonic_ms() end


function util.api_version() end


function util.clamp(value, low, high) end


function util.lerp(a, b, t) end


function util.joaat(text) end


local MenuRef = {}


function MenuRef:list(title) end


function MenuRef:group(title) end


function MenuRef:label(title) end


function MenuRef:action(title, callback) end


function MenuRef:toggle(title, default, callback) end


function MenuRef:slider_int(title, min, max, default, callback) end


function MenuRef:slider_float(title, min, max, default, callback) end


function MenuRef:input_text(title, default, callback) end


function MenuRef:get() end


function MenuRef:set(value, notify) end


function MenuRef:set_label(title) end


function MenuRef:set_visible(visible) end


function MenuRef:set_enabled(enabled) end


function MenuRef:is_visible() end


function MenuRef:is_enabled() end


function MenuRef:trigger() end

menu = {}


function menu.my_root() end


g_natives = {}

function g_natives.count() end

function g_natives.source() end

function g_natives.namespaces() end


function g_natives.list(offset, limit, namespace) end


function g_natives.search(query, offset, limit) end


function g_natives.find(name) end


function g_natives.get(hash) end


function g_natives.exists(name) end


function g_natives.signature(name) end


function g_natives.is_supported(name) end


g_stats = {}

function g_stats.snapshot() end


g_globals = {}
g_locals = {}


function g_globals.load_reference(document) end
function g_globals.clear() end

function g_globals.source() end

function g_globals.count() end


function g_globals.list(offset, limit) end


function g_globals.search(query, offset, limit) end


function g_globals.find(name) end


function g_locals.load_reference(document) end
function g_locals.clear() end

function g_locals.source() end

function g_locals.count() end


function g_locals.list(offset, limit, script) end


function g_locals.search(query, offset, limit, script) end


function g_locals.find(name, script) end


function MenuRef:is_valid() end


function MenuRef:remove() end


g_native_views = {}

ENTITY = {}

VEHICLE = {}

CLOCK = {}


function g_natives.binding(name) end
