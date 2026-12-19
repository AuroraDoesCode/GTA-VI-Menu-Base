#pragma once
namespace aurora::script_utility {
inline constexpr char bootstrap[] = R"lua(
local push, info = notifications.push, logger.info
function notifications.success(message) return push(message,'success') end
function notifications.info(message) return push(message,'info') end
function notifications.warning(message) return push(message,'warning') end
function notifications.warn(message) return push(message,'warning') end
function notifications.error(message) return push(message,'error') end
function logger.verbose(message) info('[verbose] '..tostring(message)) end
function logger.warn(message) info('[warn] '..tostring(message)) end
function logger.error(message) info('[error] '..tostring(message)) end
function logger.trace(message) info('[trace] '..tostring(message)) end
function util.time() return util.monotonic_ms() end
function util.get_game_version() return game.build() end
function script.require_game_build(build)
    assert(type(build)=='string', 'expected build string')
    assert(game.build()==build, 'game build mismatch')
    return true
end
function script.run_in_callback(fn) return script.spawn(fn) end
function script.yield(ms) return script.wait(ms) end
local function finite(x)
    assert(type(x)=='number' and x==x and math.abs(x)<math.huge,'expected finite number')
    return x
end
local function vec(x,y,z)
    local a,b,c=finite(x)+0.0,finite(y)+0.0,finite(z)+0.0
    local v={}
    function v:get_coords() return a,b,c end
    function v:get_x() return a end
    function v:get_y() return b end
    function v:get_z() return c end
    function v:set_x(x) a=finite(x)+0.0 end
    function v:set_y(y) b=finite(y)+0.0 end
    function v:set_z(z) c=finite(z)+0.0 end
    function v:is_zero() return a==0 and b==0 and c==0 end
    function v:magnitude() return math.sqrt(a*a+b*b+c*c) end
    function v:get_distance(other) local x,y,z=other:get_coords(); return vec(a-x,b-y,c-z):magnitude() end
    function v:normalized() local m=v:magnitude(); if m==0 then return vec(0,0,0) end; return vec(a/m,b/m,c/m) end
    function v:dot(other) local x,y,z=other:get_coords(); return a*x+b*y+c*z end
    function v:cross(other) local x,y,z=other:get_coords(); return vec(b*z-c*y,c*x-a*z,a*y-b*x) end
    function v:lerp(other,t) local x,y,z=other:get_coords(); t=finite(t); return vec(a+(x-a)*t,b+(y-b)*t,c+(z-c)*t) end
    return v
end
Vector3={new=vec}
g_math={vec3=vec}
function g_math.clamp(v,lo,hi) finite(v);finite(lo);finite(hi);assert(lo<=hi,'invalid range');return math.max(lo,math.min(hi,v)) end
function g_math.lerp(a,b,t) return finite(a)+(finite(b)-a)*finite(t) end
function g_math.distance(a,b) return a:get_distance(b) end
function g_math.heading_vector(degrees) local r=math.rad(finite(degrees));return vec(-math.sin(r),math.cos(r),0) end
local registry, count={},0
commandmgr={}
local function register(kind,name,desc,value,fn,low,high,items)
    assert(type(name)=='string' and #name<=64 and name:match('^[%w_.-]+$'),'invalid command name')
    assert(not registry[name] and count<64,'duplicate command or limit reached')
    assert(type(desc)=='string' and #desc<=256,'invalid description')
    assert(fn==nil or type(fn)=='function','invalid callback')
    local function checked(v)
        if kind=='bool' or kind=='loop' then assert(type(v)=='boolean','expected boolean')
        elseif kind=='int' or kind=='list' then assert(math.type(v)=='integer' and v>=low and v<=high,'integer out of range')
        elseif kind=='float' then finite(v); assert(v>=low and v<=high,'number out of range')
        else error('action has no value') end
        return v
    end
    if kind~='action' then value=checked(value) end
    local c={}
    function c:get_name() return name end
    function c:get_desc() return desc end
    function c:get_value() return value end
    function c:set_value(v)
        v=checked(v)
        if v==value then return false end
        value=v
        if fn and kind~='loop' then fn(value) end
        return true
    end
    function c:call()
        if kind=='loop' then error('loop command runs on scheduler') end
        if fn then if kind=='action' then return fn() else return fn(value) end end
    end
    function c:draw()
        local label=name..'###aurora_cmd_'..name
        if kind=='action' then if g_imgui.button(label) then c:call() end
        elseif kind=='bool' or kind=='loop' then c:set_value(g_imgui.checkbox(label,value))
        elseif kind=='int' then c:set_value(g_imgui.slider_int(label,value,low,high))
        elseif kind=='float' then c:set_value(g_imgui.slider_float(label,value,low,high))
        elseif kind=='list' then c:set_value(g_imgui.combo(label,value,items)) end
    end
    if kind=='loop' then scheduler.every(0,function() if value and fn then fn() end end) end
    registry[name]=c; count=count+1
    return c
end
function commandmgr.get_command(name) return registry[name] end
function commandmgr.add_command(name,desc,fn) return register('action',name,desc,nil,fn) end
function commandmgr.add_bool_command(name,desc,default,fn) return register('bool',name,desc,default,fn) end
function commandmgr.add_looped_command(name,desc,default,fn) return register('loop',name,desc,default,fn) end
local function numeric(kind,name,desc,low,high,default,fn)
    finite(low); finite(high); assert(low<high and low>=-1e9 and high<=1e9,'invalid range')
    if kind=='int' then assert(math.type(low)=='integer' and math.type(high)=='integer','expected integer bounds') end
    return register(kind,name,desc,default,fn,low,high)
end
function commandmgr.add_int_command(name,desc,low,high,default,fn) return numeric('int',name,desc,low,high,default,fn) end
function commandmgr.add_float_command(name,desc,low,high,default,fn) return numeric('float',name,desc,low,high,default,fn) end
function commandmgr.add_list_command(name,desc,items,default,fn)
    assert(type(items)=='table' and #items>=1 and #items<=64,'invalid list size')
    local copy={}; for j=1,#items do assert(type(items[j])=='string' and #items[j]<=96,'invalid item'); copy[j]=items[j] end
    return register('list',name,desc,default,fn,1,#copy,copy)
end
)lua";
}
