#pragma once

namespace aurora::script_menu {


inline constexpr char bootstrap[] = R"lua(
local text, button, checkbox = ui.text, ui.button, ui.checkbox
local slider, integer, input = ui.slider, ui.input_int, ui.input_text
local heading = __aurora_menu_heading
__aurora_menu_heading = nil
local nodes, next_id, active = {}, 0, 0
local methods = {}
local function node(ref)
    local n = nodes[ref]
    assert(n, 'invalid menu reference')
    return n
end
local function label(value)
    assert(type(value) == 'string' and #value > 0 and #value <= 96
        and not value:find('\0', 1, true) and not value:find('##', 1, true), 'invalid menu label')
    return value
end
local function boolean(value)
    assert(type(value) == 'boolean', 'expected boolean')
    return value
end
local function callback(fn)
    assert(fn == nil or type(fn) == 'function', 'expected callback or nil')
    return fn
end
local function f32(value)
    assert(type(value) == 'number' and value == value and value >= -1e9 and value <= 1e9, 'invalid float')
    return (string.unpack('f', string.pack('f', value)))
end
local function whole(value)
    assert(math.type(value) == 'integer' and value >= -1000000000 and value <= 1000000000, 'invalid integer')
    return value
end
local function string_value(value)
    assert(type(value) == 'string' and #value <= 1023 and not value:find('\0', 1, true), 'invalid text value')
    return value
end
local function container(n)
    return n.kind == 'root' or n.kind == 'list' or n.kind == 'group'
end
local function new_node(parent, kind, title, value, fn, low, high)
    local p = parent and node(parent)
    assert(not p or container(p), 'controls cannot contain children')
    assert(active < 65 and next_id < math.maxinteger and (not p or p.depth < 8), 'menu size or depth limit reached')
    next_id = next_id + 1
    active = active + 1
    local ref = {}
    for k, v in pairs(methods) do ref[k] = v end
    local n = {id=next_id, kind=kind, title=title, value=value, fn=fn, low=low, high=high,
        visible=true, enabled=true, open=true, parent=p, depth=p and p.depth+1 or 0, children={}}
    n.ref = ref
    nodes[ref] = n
    if p then p.children[#p.children+1] = n end
    return ref
end
local function effective(n)
    while n do
        if not n.enabled or not n.visible then return false end
        n = n.parent
    end
    return true
end
local function validate(n, value)
    if n.kind == 'toggle' then return boolean(value) end
    if n.kind == 'input_text' then return string_value(value) end
    assert(n.kind == 'slider_int' or n.kind == 'slider_float', 'control has no editable value')
    value = n.kind == 'slider_int' and whole(value) or f32(value)
    assert(value >= n.low and value <= n.high, 'value outside menu range')
    return value
end
local function change(n, value, notify)
    value = validate(n, value)
    if value == n.value then return false end
    n.value = value
    if notify and n.fn and effective(n) then n.fn(value) end
    return true
end
function methods:list(title) return new_node(self, 'list', label(title)) end
function methods:group(title) return new_node(self, 'group', label(title)) end
function methods:label(title) return new_node(self, 'label', label(title)) end
function methods:action(title, fn) return new_node(self, 'action', label(title), nil, callback(fn)) end
function methods:toggle(title, default, fn)
    return new_node(self, 'toggle', label(title), boolean(default), callback(fn))
end
local function range(ref, kind, title, low, high, default, fn, convert)
    low, high, default = convert(low), convert(high), convert(default)
    assert(low < high and default >= low and default <= high, 'invalid menu range or default')
    return new_node(ref, kind, label(title), default, callback(fn), low, high)
end
function methods:slider_int(title, low, high, default, fn)
    return range(self, 'slider_int', title, low, high, default, fn, whole)
end
function methods:slider_float(title, low, high, default, fn)
    return range(self, 'slider_float', title, low, high, default, fn, f32)
end
function methods:input_text(title, default, fn)
    return new_node(self, 'input_text', label(title), string_value(default), callback(fn))
end
function methods:get() return node(self).value end
function methods:set(value, notify)
    assert(notify == nil or type(notify) == 'boolean', 'expected optional boolean')
    return change(node(self), value, notify == true)
end
function methods:set_label(value) node(self).title = label(value) end
function methods:set_visible(value) node(self).visible = boolean(value) end
function methods:set_enabled(value) node(self).enabled = boolean(value) end
function methods:is_visible() return node(self).visible end
function methods:is_enabled() return node(self).enabled end
local function discard(n)
    for _,child in ipairs(n.children) do discard(child) end
    nodes[n.ref] = nil
    n.removed, n.children, n.fn = true, {}, nil
    active = active - 1
end
function methods:is_valid() return nodes[self] ~= nil end
function methods:remove()
    local n=nodes[self]
    if not n then return false end
    assert(n.parent, 'cannot remove menu root')
    local siblings=n.parent.children
    for i,child in ipairs(siblings) do
        if child==n then table.remove(siblings,i); break end
    end
    discard(n)
    return true
end
function methods:trigger()
    local n = node(self)
    assert(n.kind == 'action', 'trigger requires an action')
    if not effective(n) or not n.fn then return false end
    n.fn()
    return true
end
function methods:get_menu_name() return node(self).title end
function methods:set_menu_name(title) self:set_label(title) end
function methods:add_category(title) return self:list(title) end
function methods:add_group(title) return self:group(title) end
function methods:add_collapsing_header(title) return self:list(title) end
function methods:find_submenu(title)
    for _,child in ipairs(node(self).children) do
        if container(child) and child.title==title then return child.ref end
    end
end
function methods:find_group(title)
    for _,child in ipairs(node(self).children) do
        if child.kind=='group' and child.title==title then return child.ref end
    end
end
function methods:find_category(title)
    for _,child in ipairs(node(self).children) do
        if child.kind=='list' and child.title==title then return child.ref end
    end
end
function methods:get_submenu(title) return self:find_submenu(title) end
local root = new_node(nil, 'root', 'Script menu')
menu = {my_root = function() return root end}

local function render(n)
    if n.removed or not n.visible then return end
    if not n.enabled then
        if n.kind ~= 'root' then text(n.title .. ' (disabled)') end
        return
    end

    local id = n.title .. '###aurora_menu_' .. n.id
    if container(n) then
        if n.kind == 'list' then
            if button((n.open and '- ' or '+ ') .. id) then n.open = not n.open end
            if not n.open then return end
        elseif n.kind == 'group' then
            heading(n.title)
        end

        local children = {table.unpack(n.children)}
        for _,child in ipairs(children) do render(child) end
    elseif n.kind == 'label' then text(n.title)
    elseif n.kind == 'action' then
        if button(id) and n.fn then n.fn() end
    elseif n.kind == 'toggle' then change(n, checkbox(id, n.value), true)
    elseif n.kind == 'slider_int' then change(n, integer(id, n.value, n.low, n.high), true)
    elseif n.kind == 'slider_float' then change(n, slider(id, n.value, n.low, n.high), true)
    elseif n.kind == 'input_text' then change(n, input(id, n.value), true)
    end
end
return function() render(node(root)) end
)lua";
}
