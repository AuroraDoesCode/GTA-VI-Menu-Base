---@meta
-- Aurora Lua API 0.6.1. Editor definitions only; do not load as a game script.

game = {}

---Selected game family (not proof of native compatibility).
---@return "gta_v"|"gta_vi"|"unknown"
function game.title() end

---Selected game edition.
---@return "legacy"|"enhanced"|"development"|"unknown"
function game.edition() end

---Backend implementation type, not runtime readiness.
---@return "preview"|"native"|"unavailable"
function game.backend() end

---Verified game build, or nil if unknown.
---@return string|nil
function game.build() end

---Query current capability readiness. Unknown keys return false.
---@param capability string
---@return boolean
function game.supports(capability) end

---Current bridge status.
---@return string
function game.status() end

---Sampled capability flags; see fields below.
---@return table
function game.capabilities() end

---Unique discovered native handlers.
---@return integer
function game.native_count() end

---Ambiguous identifiers found by discovery.
---@return integer
function game.ambiguous_count() end

---Number of sampled bridge ticks; not elapsed milliseconds.
---@return integer
function game.ticks() end

---Legacy placeholder; live bridge returns false.
---@return boolean
function game.request_mission_hash() end

---Legacy result, currently unavailable in the live bridge.
---@return integer|nil
function game.mission_hash() end

---Latest player snapshot.
---@return table|nil
function game.player() end

---Restore health to validated maximum.
---@return boolean
function game.heal() end

---True allows ragdoll; false prevents it.
---@param allowed boolean
---@return boolean
function game.set_ragdoll_allowed(allowed) end

---Request or reset seatbelt protection.
---@param enabled boolean
---@return boolean
function game.set_seatbelt(enabled) end

---Set heading on foot.
---@param degrees number
---@return boolean
function game.set_heading(degrees) end

---Returns {hour, minute} (integers) when the sampled clock is valid.
---@return table|nil
function game.clock() end

---Set time of day.
---@param hour integer
---@param minute integer
---@return boolean
function game.set_clock(hour, minute) end

---Freeze or resume clock.
---@param paused boolean
---@return boolean
function game.pause_clock(paused) end

---Request weather preset.
---@param index integer
---@return boolean
function game.set_weather(index) end

---Clear persistent weather override.
---@return boolean
function game.reset_weather() end

---Request rain intensity; 0 means no rain.
---@param intensity number
---@return boolean
function game.set_rain(intensity) end

---One-shot game speed request; 1.0 normal.
---@param scale number
---@return boolean
function game.set_time_scale(scale) end

---Restore health and available vitals to read maxima; individual vital identities are not guaranteed.
---@return boolean
function game.restore_vitals() end

---Freeze or unfreeze on-foot player.
---@param enabled boolean
---@return boolean
function game.freeze_player(enabled) end

---Maintain infinite clip/no reload for the current character, at most twice per second.
---@param enabled boolean
---@return boolean
function game.set_infinite_ammo(enabled) end

---Refill the current weapon.
---@return boolean
function game.refill_ammo() end

---Request the selected collection.
---@param index integer
---@return boolean
function game.give_weapon_set(index) end

---Request all four collections in order, stopping on failure.
---@return boolean
function game.give_all_weapons() end

---Set health as percentage of validated maximum.
---@param percent number
---@return boolean
function game.set_health_percent(percent) end

---Request invincibility. Requested state is not damage-immunity readback.
---@param enabled boolean
---@return boolean
function game.set_god_mode(enabled) end

---True shows the player; false hides.
---@param visible boolean
---@return boolean
function game.set_visible(visible) end

---Clear stars/score and optionally cancel police reports; not regional heat removal.
---@return boolean
function game.clear_wanted() end

---Acquire or restore the preventive global wanted cap.
---@param enabled boolean
---@return boolean
function game.set_never_wanted(enabled) end

---On foot only; no collision or ground checks.
---@param x number
---@param y number
---@param z number
---@return boolean
function game.teleport(x, y, z) end

---Status, global completed count, global failed count.
---@return string
---@return integer
---@return integer
function game.action_status() end

---Latest current-vehicle snapshot.
---@return table|nil
function game.vehicle() end

---Queue async spawn of nonzero 64-bit model key; player on foot. Optional seating and ground placement.
---@param model_key string
---@param warp? boolean
---@param ground? boolean
---@return boolean
function game.spawn_vehicle(model_key, warp, ground) end

---Repair current vehicle.
---@return boolean
function game.vehicle_repair() end

---Set dirt to zero.
---@return boolean
function game.vehicle_wash() end

---Request normalized dirt level.
---@param level number
---@return boolean
function game.vehicle_dirt(level) end

---Open or close the indexed door.
---@param index integer
---@param open boolean
---@return boolean
function game.vehicle_door(index, open) end

---Request engine health 1000 native units.
---@return boolean
function game.vehicle_restore_engine() end

---Set player-owned and clear stolen flags; sale eligibility not guaranteed.
---@return boolean
function game.vehicle_take_ownership() end

---Repair roughly once per second while same vehicle/player remains valid.
---@param enabled boolean
---@return boolean
function game.vehicle_auto_repair(enabled) end

---Repair, power 5x, top speed +40%, protection on.
---@return boolean
function game.vehicle_max_performance() end

---Engine on/off.
---@param enabled boolean
---@return boolean
function game.vehicle_engine(enabled) end

---Invincibility, strength, tyre and damage flags.
---@param enabled boolean
---@return boolean
function game.vehicle_protection(enabled) end

---Enable or disable gravity.
---@param enabled boolean
---@return boolean
function game.vehicle_gravity(enabled) end

---Apply or release handbrake.
---@param enabled boolean
---@return boolean
function game.vehicle_handbrake(enabled) end

---Request ground placement of current vehicle.
---@return boolean
function game.vehicle_ground() end

---Close all doors.
---@return boolean
function game.vehicle_close_doors() end

---0 normal, 1 off, 2 on, 3 alternate native mode.
---@param mode integer
---@return boolean
function game.vehicle_lights(mode) end

---Set forward speed in metres per second; 0 requests stop.
---@param mps number
---@return boolean
function game.vehicle_speed(mps) end

---Request engine power multiplier; 1 resets.
---@param multiplier number
---@return boolean
function game.vehicle_power(multiplier) end

---Request top speed increase; 0 resets.
---@param percent number
---@return boolean
function game.vehicle_top_speed(percent) end

---Status, spawn busy, global completed count, global failed count.
---@return string
---@return boolean
---@return integer
---@return integer
function game.vehicle_action_status() end

player = {}

---Latest player snapshot.
---@return table|nil
function player.get() end

---Restore health to validated maximum.
---@return boolean
function player.heal() end

---Clear blood damage and wetness; requires both optional handlers.
---@return boolean
function player.clean() end

---Restore health when injured, at most once per second; stops on death or character change.
---@param enabled boolean
---@return boolean
function player.auto_heal(enabled) end

---Return to the last pre-teleport position for the same character, on foot. Consumes the bookmark when the native returns.
---@return boolean
function player.undo_teleport() end

---Restore health and available vitals to read maxima; individual vital identities are not guaranteed.
---@return boolean
function player.restore_vitals() end

---Request invincibility. Requested state is not damage-immunity readback.
---@param enabled boolean
---@return boolean
function player.set_god_mode(enabled) end

---True shows the player; false hides.
---@param visible boolean
---@return boolean
function player.set_visible(visible) end

---Clear stars/score and optionally cancel police reports; not regional heat removal.
---@return boolean
function player.clear_wanted() end

---Acquire or restore the preventive global wanted cap.
---@param enabled boolean
---@return boolean
function player.set_never_wanted(enabled) end

---On foot only; no collision or ground checks.
---@param x number
---@param y number
---@param z number
---@return boolean
function player.teleport(x, y, z) end

---Set heading on foot.
---@param degrees number
---@return boolean
function player.set_heading(degrees) end

---Set health as percentage of validated maximum.
---@param percent number
---@return boolean
function player.set_health_percent(percent) end

---Freeze or unfreeze on-foot player.
---@param enabled boolean
---@return boolean
function player.freeze(enabled) end

---True allows ragdoll; false prevents it.
---@param allowed boolean
---@return boolean
function player.set_ragdoll_allowed(allowed) end

---Request or reset seatbelt protection.
---@param enabled boolean
---@return boolean
function player.set_seatbelt(enabled) end

---Status, global completed count, global failed count.
---@return string
---@return integer
---@return integer
function player.action_status() end

weapons = {}

---Maintain infinite clip/no reload for the current character, at most twice per second.
---@param enabled boolean
---@return boolean
function weapons.set_infinite_ammo(enabled) end

---Refill the current weapon.
---@return boolean
function weapons.refill_ammo() end

---Request the selected collection.
---@param index integer
---@return boolean
function weapons.give_set(index) end

---Request all four collections in order, stopping on failure.
---@return boolean
function weapons.give_all() end

vehicle = {}

---Latest current-vehicle snapshot.
---@return table|nil
function vehicle.get() end

---Queue async spawn of nonzero 64-bit model key; player on foot. Optional seating and ground placement.
---@param model_key string
---@param warp? boolean
---@param ground? boolean
---@return boolean
function vehicle.spawn(model_key, warp, ground) end

---Repair current vehicle.
---@return boolean
function vehicle.repair() end

---Set current vehicle lock status (2 locked / 1 unlocked).
---@param enabled boolean
---@return boolean
function vehicle.set_locked(enabled) end

---Refresh protection for the same current vehicle once per second. Disabling sends the normal protection-off setters. Stops refreshing on exit; flags can remain applied until reset.
---@param enabled boolean
---@return boolean
function vehicle.auto_protection(enabled) end

---Set dirt to zero.
---@return boolean
function vehicle.wash() end

---Request normalized dirt level.
---@param level number
---@return boolean
function vehicle.set_dirt(level) end

---Open or close the indexed door.
---@param index integer
---@param open boolean
---@return boolean
function vehicle.set_door(index, open) end

---Request engine health 1000 native units.
---@return boolean
function vehicle.restore_engine() end

---Set player-owned and clear stolen flags; sale eligibility not guaranteed.
---@return boolean
function vehicle.take_ownership() end

---Repair roughly once per second while same vehicle/player remains valid.
---@param enabled boolean
---@return boolean
function vehicle.auto_repair(enabled) end

---Repair, power 5x, top speed +40%, protection on.
---@return boolean
function vehicle.max_performance() end

---Engine on/off.
---@param enabled boolean
---@return boolean
function vehicle.set_engine(enabled) end

---Invincibility, strength, tyre and damage flags.
---@param enabled boolean
---@return boolean
function vehicle.set_protection(enabled) end

---Enable or disable gravity.
---@param enabled boolean
---@return boolean
function vehicle.set_gravity(enabled) end

---Apply or release handbrake.
---@param enabled boolean
---@return boolean
function vehicle.set_handbrake(enabled) end

---Request ground placement of current vehicle.
---@return boolean
function vehicle.ground() end

---Close all doors.
---@return boolean
function vehicle.close_doors() end

---0 normal, 1 off, 2 on, 3 alternate native mode.
---@param mode integer
---@return boolean
function vehicle.set_lights(mode) end

---Set forward speed in metres per second; 0 requests stop.
---@param mps number
---@return boolean
function vehicle.set_speed(mps) end

---Request engine power multiplier; 1 resets.
---@param multiplier number
---@return boolean
function vehicle.set_power(multiplier) end

---Request top speed increase; 0 resets.
---@param percent number
---@return boolean
function vehicle.set_top_speed(percent) end

---Status, spawn busy, global completed count, global failed count.
---@return string
---@return boolean
---@return integer
---@return integer
function vehicle.action_status() end

world = {}

---Returns {hour, minute} (integers) when the sampled clock is valid.
---@return table|nil
function world.clock() end

---Set time of day.
---@param hour integer
---@param minute integer
---@return boolean
function world.set_clock(hour, minute) end

---Freeze or resume clock.
---@param paused boolean
---@return boolean
function world.pause_clock(paused) end

---Request weather preset.
---@param index integer
---@return boolean
function world.set_weather(index) end

---Clear persistent weather override.
---@return boolean
function world.reset_weather() end

---Request rain intensity; 0 means no rain.
---@param intensity number
---@return boolean
function world.set_rain(intensity) end

---One-shot game speed request; 1.0 normal.
---@param scale number
---@return boolean
function world.set_time_scale(scale) end

---Apply and maintain preset; false returns weather control to game.
---@param enabled boolean
---@param index? integer
---@return boolean
function world.hold_weather(enabled, index) end

---Maintain game speed; false requests 1.0.
---@param enabled boolean
---@param scale? number
---@return boolean
function world.hold_time_scale(enabled, scale) end

stats = {}

---Latest editor status/result, not a fresh stat native call.
---@return table
function stats.snapshot() end

scheduler = {}

---Register coroutine. Allowed during load, events, UI and other tasks; not unload.
---@param fn function
---@return integer
function scheduler.spawn(fn) end

---Yield from a spawned task. Zero resumes no earlier than next eligible tick.
---@param ms? integer
function scheduler.wait(ms) end

---Run once after delay; delay begins on first scheduled resume.
---@param ms integer
---@param fn function
---@return integer
function scheduler.after(ms, fn) end

---Run immediately on first eligible resume, then wait after each invocation.
---@param ms integer
---@param fn function
---@return integer
function scheduler.every(ms, fn) end

---True if a live task was marked cancelled; false for unknown/already cancelled ID.
---@param id integer
---@return boolean
function scheduler.cancel(id) end

---Number of non-cancelled tasks.
---@return integer
function scheduler.count() end

events = {}

---Register callback (no arguments). Unknown event or late registration raises an error.
---@param name string
---@param fn function
function events.on(name, fn) end

script = {}

---Returns name (string filename), api_version (string), memory_bytes (integer Lua allocator usage), tasks (integer).
---@return table
function script.info() end

---Register one unload callback at load time; replaces earlier callback.
---@param fn function
function script.on_unload(fn) end

---Alias of scheduler.spawn.
---@param fn function
---@return integer
function script.spawn(fn) end

---Alias of scheduler.wait.
---@param ms? integer
function script.wait(ms) end

---Alias of scheduler.cancel.
---@param id integer
---@return boolean
function script.cancel(id) end

g_imgui = {}
ui = g_imgui

---Register one drawing callback; replacement allowed during load only.
---@param fn function
function g_imgui.on_draw(fn) end

---Draw literal text.
---@param text string
function g_imgui.text(text) end

---True on activation.
---@param label string
---@return boolean
function g_imgui.button(label) end

---Updated checked value.
---@param label string
---@param current boolean
---@return boolean
function g_imgui.checkbox(label, current) end

---Updated clamped float value.
---@param label string
---@param current number
---@param min number
---@param max number
---@return number
function g_imgui.slider(label, current, min, max) end

---True if image submitted; see asset rules.
---@param path string
---@param width number
---@param height number
---@return boolean
function g_imgui.image(path, width, height) end

---Draw divider.
function g_imgui.separator() end

---Place next widget on same line.
function g_imgui.same_line() end

---Updated text.
---@param label string
---@param current string
---@return string
function g_imgui.input_text(label, current) end

---Updated clamped integer slider.
---@param label string
---@param current integer
---@param min integer
---@param max integer
---@return integer
function g_imgui.input_int(label, current, min, max) end

---Progress bar; fraction clamped to 0..1.
---@param fraction number
---@param label? string
function g_imgui.progress(fraction, label) end

---Alias of notifications.push; callable outside drawing.
---@param message string
---@param tone? string
---@return boolean
function g_imgui.notify(message, tone) end

---Register a host-managed script window at load time.
---@param title string
---@param fn function
---@param width? number
---@param height? number
function g_imgui.on_window(title, fn, width, height) end

---@param visible boolean
function g_imgui.set_window_visible(visible) end

---@return boolean
function g_imgui.is_window_visible() end

---@param label string
---@param current number
---@param min number
---@param max number
---@return number
function g_imgui.slider_float(label, current, min, max) end

---@param label string
---@param current integer
---@param min integer
---@param max integer
---@return integer
function g_imgui.slider_int(label, current, min, max) end

function g_imgui.spacing() end

---@param width number
---@param height number
function g_imgui.dummy(width, height) end

---@param text string
---@param r integer
---@param g integer
---@param b integer
---@param a? integer
function g_imgui.text_colored(text, r, g, b, a) end

---@param width number
function g_imgui.set_next_item_width(width) end

---@param label string
---@param selected boolean
---@return boolean
function g_imgui.selectable(label, selected) end

---@param label string
---@param selected integer
---@param items string[]
---@return integer
function g_imgui.combo(label, selected, items) end

---@param label string
---@param r number
---@param g number
---@param b number
---@return number
---@return number
---@return number
function g_imgui.color_edit3(label, r, g, b) end

---@param label string
---@param width number
---@param height number
---@param fn function
---@return boolean
function g_imgui.child(label, width, height, fn) end

---@param label string
---@param columns integer
---@param fn function
---@return boolean
function g_imgui.table(label, columns, fn) end

---@return boolean
function g_imgui.table_next_column() end

g_draw = {}

---Register independent display-only HUD callback at load time.
---@param fn function
function g_draw.on_draw(fn) end

---@param x number
---@param y number
---@param w number
---@param h number
---@param r integer
---@param g integer
---@param b integer
---@param a? integer
---@param rounding? number
---@param thickness? number
function g_draw.rect(x, y, w, h, r, g, b, a, rounding, thickness) end

---@param x number
---@param y number
---@param w number
---@param h number
---@param r integer
---@param g integer
---@param b integer
---@param a? integer
---@param rounding? number
function g_draw.rect_filled(x, y, w, h, r, g, b, a, rounding) end

---@param x number
---@param y number
---@param w number
---@param h number
---@param tl_r integer
---@param tl_g integer
---@param tl_b integer
---@param tl_a integer
---@param tr_r integer
---@param tr_g integer
---@param tr_b integer
---@param tr_a integer
---@param br_r integer
---@param br_g integer
---@param br_b integer
---@param br_a integer
---@param bl_r integer
---@param bl_g integer
---@param bl_b integer
---@param bl_a integer
function g_draw.rect_gradient(x, y, w, h, tl_r, tl_g, tl_b, tl_a, tr_r, tr_g, tr_b, tr_a, br_r, br_g, br_b, br_a, bl_r, bl_g, bl_b, bl_a) end

---@param x number
---@param y number
---@param x2 number
---@param y2 number
---@param r integer
---@param g integer
---@param b integer
---@param a? integer
---@param thickness? number
function g_draw.line(x, y, x2, y2, r, g, b, a, thickness) end

---@param x number
---@param y number
---@param radius number
---@param r integer
---@param g integer
---@param b integer
---@param a? integer
---@param thickness? number
function g_draw.circle(x, y, radius, r, g, b, a, thickness) end

---@param x number
---@param y number
---@param radius number
---@param r integer
---@param g integer
---@param b integer
---@param a? integer
function g_draw.circle_filled(x, y, radius, r, g, b, a) end

---@param x number
---@param y number
---@param x2 number
---@param y2 number
---@param x3 number
---@param y3 number
---@param r integer
---@param g integer
---@param b integer
---@param a? integer
---@param thickness? number
function g_draw.triangle(x, y, x2, y2, x3, y3, r, g, b, a, thickness) end

---@param x number
---@param y number
---@param x2 number
---@param y2 number
---@param x3 number
---@param y3 number
---@param r integer
---@param g integer
---@param b integer
---@param a? integer
function g_draw.triangle_filled(x, y, x2, y2, x3, y3, r, g, b, a) end

---@param x number
---@param y number
---@param text string
---@param r integer
---@param g integer
---@param b integer
---@param a? integer
---@param size? number
function g_draw.text(x, y, text, r, g, b, a, size) end

---@param path string
---@param x number
---@param y number
---@param w number
---@param h number
---@param r? integer
---@param g? integer
---@param b? integer
---@param a? integer
---@return boolean
function g_draw.image(path, x, y, w, h, r, g, b, a) end

---@return number
---@return number
function g_draw.screen_size() end

---@param text string
---@param size? number
---@return number
---@return number
function g_draw.text_size(text, size) end

notifications = {}

---True if queued; false if duplicate suppressed. Unknown tone raises error.
---@param message string
---@param tone? string
---@return boolean
function notifications.push(message, tone) end

logger = {}

---Append text, truncated to 1024 bytes.
---@param message string
function logger.info(message) end

config = {}

---Return saved value, or supplied default when absent.
---@param key string
---@param default? any
---@return any
function config.get(key, default) end

---Set a value in memory; nil deletes it. Invalid input raises an error.
---@param key string
---@param value boolean|integer|number|string|nil
---@return boolean
function config.set(key, value) end

---Explicitly save; on I/O failure returns nil and an error message.
---@return boolean|nil
---@return string? error_message
function config.save() end

util = {}

---Monotonic milliseconds; use differences for elapsed time.
---@return integer
function util.monotonic_ms() end

---SDK version.
---@return string
function util.api_version() end

---Clamp to the supplied range; low must not exceed high.
---@param value number
---@param low number
---@param high number
---@return number
function util.clamp(value, low, high) end

---Linear interpolation; t is not clamped.
---@param a number
---@param b number
---@param t number
---@return number
function util.lerp(a, b, t) end

---ASCII-case-insensitive 32-bit hash.
---@param text string
---@return integer
function util.joaat(text) end

---Persistent control reference. Use colon syntax. Only root, list and group can create children.
---@class MenuRef
local MenuRef = {}

---Expandable submenu (initially open).
---@param title string
---@return MenuRef
function MenuRef:list(title) end

---Themed group heading and container.
---@param title string
---@return MenuRef
function MenuRef:group(title) end

---Non-interactive text label.
---@param title string
---@return MenuRef
function MenuRef:label(title) end

---Action button.
---@param title string
---@param callback? fun()
---@return MenuRef
function MenuRef:action(title, callback) end

---Persistent boolean switch.
---@param title string
---@param default boolean
---@param callback? fun(value: boolean)
---@return MenuRef
function MenuRef:toggle(title, default, callback) end

---Integer slider (strictly increasing bounds, ±1e9).
---@param title string
---@param min integer
---@param max integer
---@param default integer
---@param callback? fun(value: integer)
---@return MenuRef
function MenuRef:slider_int(title, min, max, default, callback) end

---Finite float slider (strictly increasing bounds, ±1e9, float32 precision).
---@param title string
---@param min number
---@param max number
---@param default number
---@param callback? fun(value: number)
---@return MenuRef
function MenuRef:slider_float(title, min, max, default, callback) end

---Editable text (1023 bytes maximum, no NUL).
---@param title string
---@param default string
---@param callback? fun(value: string)
---@return MenuRef
function MenuRef:input_text(title, default, callback) end

---Current value, or nil for a non-editable reference.
---@return boolean|number|string|nil
function MenuRef:get() end

---Change value; optionally invoke callback if visible/enabled and changed.
---@param value boolean|number|string
---@param notify? boolean
---@return boolean changed
function MenuRef:set(value, notify) end

---Rename without changing the stable control ID.
---@param title string
function MenuRef:set_label(title) end

---@param visible boolean
function MenuRef:set_visible(visible) end

---@param enabled boolean
function MenuRef:set_enabled(enabled) end

---Local visibility flag.
---@return boolean
function MenuRef:is_visible() end

---Local enabled flag.
---@return boolean
function MenuRef:is_enabled() end

---Invoke an action if available.
---@return boolean invoked
function MenuRef:trigger() end

menu = {}

---Get this script's persistent menu root.
---@return MenuRef
function menu.my_root() end


---@class AuroraNativeParameter
---@field type string
---@field name string

---@class AuroraNativeEntry
---@field namespace string
---@field name string
---@field hash string|nil Hexadecimal reference identifier, not a handler address.
---@field return_type string
---@field params AuroraNativeParameter[]
---@field wrapper_of string|nil

g_natives = {}
---@return integer
function g_natives.count() end
---@return string
function g_natives.source() end
---@return string[]
function g_natives.namespaces() end
---@param offset? integer Zero-based offset
---@param limit? integer 1..64, default 32
---@param namespace? string
---@return AuroraNativeEntry[], integer, integer|nil
function g_natives.list(offset, limit, namespace) end
---@param query string
---@param offset? integer
---@param limit? integer
---@return AuroraNativeEntry[], integer, integer|nil
function g_natives.search(query, offset, limit) end
---@param name string Plain or namespace-qualified name
---@return AuroraNativeEntry|nil, string|nil
function g_natives.find(name) end
---@param hash string Hexadecimal identifier
---@return AuroraNativeEntry|nil, string|nil
function g_natives.get(hash) end
---@param name string
---@return boolean
function g_natives.exists(name) end
---@param name string
---@return string|nil, string|nil
function g_natives.signature(name) end
---@param name string
---@return boolean|nil, string|nil False if absent; nil if present but not individually verified.
function g_natives.is_supported(name) end

---Primary stats namespace; `stats` is the same runtime table.
g_stats = {}
---@return table
function g_stats.snapshot() end

---@class AuroraReferenceEntry
---@field name string Symbolic reference name.
---@field type string Type label supplied by the offline document.
---@field script? string Required for local references.
---@field description? string

---@class AuroraReferenceDocument
---@field edition 'legacy'|'enhanced'
---@field build string Reference build label, not runtime verification.
---@field source string Provenance label.
---@field entries AuroraReferenceEntry[]

g_globals = {}
g_locals = {}

---Offline symbolic reference data; does not access game memory.
---@param document AuroraReferenceDocument
---@return integer
function g_globals.load_reference(document) end
function g_globals.clear() end
---@return table
function g_globals.source() end
---@return integer
function g_globals.count() end
---@param offset? integer Zero-based.
---@param limit? integer 1 to 64.

---@return AuroraReferenceEntry[], integer
function g_globals.list(offset, limit) end
---@param query string
---@param offset? integer
---@param limit? integer

---@return AuroraReferenceEntry[], integer
function g_globals.search(query, offset, limit) end
---@param name string

---@return AuroraReferenceEntry|nil
function g_globals.find(name) end


---Offline symbolic reference data; does not access game memory.
---@param document AuroraReferenceDocument
---@return integer
function g_locals.load_reference(document) end
function g_locals.clear() end
---@return table
function g_locals.source() end
---@return integer
function g_locals.count() end
---@param offset? integer Zero-based.
---@param limit? integer 1 to 64.
---@param script? string
---@return AuroraReferenceEntry[], integer
function g_locals.list(offset, limit, script) end
---@param query string
---@param offset? integer
---@param limit? integer
---@param script? string
---@return AuroraReferenceEntry[], integer
function g_locals.search(query, offset, limit, script) end
---@param name string
---@param script string
---@return AuroraReferenceEntry|nil
function g_locals.find(name, script) end

---Whether this reference still belongs to the menu tree.
---@return boolean
function MenuRef:is_valid() end
---Remove a control and its descendants; root cannot be removed.
---@return boolean
function MenuRef:remove() end

---@meta
---@class AuroraSnapshotSubject
---@class AuroraNativeEntityViews
---@field GET_ENTITY_HEALTH fun(subject:AuroraSnapshotSubject):number?, string?
---@field GET_ENTITY_MAX_HEALTH fun(subject:AuroraSnapshotSubject):number?, string?
---@field GET_ENTITY_HEADING fun(subject:AuroraSnapshotSubject):number?, string?
---@field GET_ENTITY_COORDS fun(subject:AuroraSnapshotSubject):{x:number,y:number,z:number}?, string?
---@class AuroraNativeVehicleViews
---@field GET_VEHICLE_ENGINE_HEALTH fun(subject:AuroraSnapshotSubject):number?, string?
---@field GET_VEHICLE_BODY_HEALTH fun(subject:AuroraSnapshotSubject):number?, string?
---@class AuroraNativeClockViews
---@field GET_CLOCK_HOURS fun():integer?, string?
---@field GET_CLOCK_MINUTES fun():integer?, string?
---@class AuroraNativeViews
---@field ENTITY AuroraNativeEntityViews
---@field VEHICLE AuroraNativeVehicleViews
---@field CLOCK AuroraNativeClockViews
---@field local_player fun():AuroraSnapshotSubject
---@field current_vehicle fun():AuroraSnapshotSubject
---@type AuroraNativeViews
g_native_views = {}
---@type AuroraNativeEntityViews
ENTITY = {}
---@type AuroraNativeVehicleViews
VEHICLE = {}
---@type AuroraNativeClockViews
CLOCK = {}
---@class AuroraNativeBindingInfo
---@field listed boolean
---@field kind 'snapshot'|'none'
---@field reference AuroraNativeEntry|nil
---@field reason string|nil
---@param name string
---@return AuroraNativeBindingInfo
function g_natives.binding(name) end
