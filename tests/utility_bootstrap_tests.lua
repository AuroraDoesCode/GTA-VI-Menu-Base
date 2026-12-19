local function bootstrap(file)
    local f=assert(io.open(file)); local s=f:read('*a');f:close(); return assert(load(s:match('R"lua%((.*)%)lua";')))()
end
local logs,notices,tasks={}, {}, {}
logger={info=function(s) logs[#logs+1]=s end}
notifications={push=function(s,t) notices[#notices+1]={s,t};return true end}
util={monotonic_ms=function() return 42 end}; game={build=function() return 'test' end}
script={spawn=function(fn) return 3 end,wait=function(ms) return ms end}
scheduler={every=function(ms,fn) tasks[#tasks+1]=fn end}
ui={text=function()end,button=function()return false end,checkbox=function(_,v)return v end,slider=function(_,v)return v end,input_int=function(_,v)return v end,input_text=function(_,v)return v end}
g_imgui={button=ui.button,checkbox=ui.checkbox,slider_int=ui.slider,slider_float=ui.slider,combo=function(_,v)return v end}
__aurora_menu_heading=function()end
local render=bootstrap('src/scripting/script_menu.hpp')
bootstrap('src/scripting/script_utility.hpp')
assert(notifications.success('ok') and notices[1][2]=='success'); notifications.warn('w');assert(notices[2][2]=='warning')
logger.trace('hi');assert(logs[1]=='[trace] hi');assert(util.time()==42 and util.get_game_version()=='test');assert(script.require_game_build('test'));assert(not pcall(script.require_game_build,'bad'))
local v=Vector3.new(3,4,0);assert(v:magnitude()==5 and v:get_distance(Vector3.new(0,0,0))==5);assert(math.abs(v:normalized():magnitude()-1)<1e-9);assert(v:dot(Vector3.new(1,0,0))==3);assert(v:cross(Vector3.new(0,0,1)):get_x()==4);assert(v:lerp(Vector3.new(0,0,0),0.5):get_x()==1.5);assert(not pcall(Vector3.new,math.huge,0,0));assert(Vector3.new(0,0,0):normalized():is_zero())
local changed=0;local c=commandmgr.add_bool_command('bool','desc',false,function(v) changed=changed+1 end);assert(c:get_value()==false and c:set_value(true));assert(not c:set_value(true) and changed==1);assert(commandmgr.get_command('bool')==c);assert(not pcall(c.set_value,c,1));assert(not pcall(commandmgr.add_bool_command,'bool','duplicate',false));c:draw()
local i=commandmgr.add_int_command('int','desc',0,10,2);assert(i:set_value(4) and not pcall(i.set_value,i,11));i:draw()
local f=commandmgr.add_float_command('float','desc',0,1,.5);assert(f:set_value(.25));f:draw()
local l=commandmgr.add_list_command('list','desc',{'a'},1);l:draw();assert(not pcall(l.set_value,l,2))
local calls=0;local a=commandmgr.add_command('action','desc',function()calls=calls+1 end);a:call();assert(calls==1);a:draw()
local loop=commandmgr.add_looped_command('loop','desc',false,function()calls=calls+1 end);tasks[1]();assert(calls==1);loop:set_value(true);tasks[1]();assert(calls==2)
local r=menu.my_root();local p=r:add_category('Page');local g=p:add_group('Group');assert(r:find_category('Page')==p and p:find_group('Group')==g);g:set_menu_name('New');assert(g:get_menu_name()=='New' and p:find_group('New')==g);render();assert(g:remove() and p:find_group('New')==nil)
print('R31 bootstrap tests passed')

assert(g_math.clamp(5,0,3)==3 and g_math.lerp(2,6,.5)==4)
assert(g_math.distance(g_math.vec3(3,4,0),g_math.vec3(0,0,0))==5)
assert(math.abs(g_math.heading_vector(90):get_x()+1)<1e-9)
assert(not pcall(g_math.clamp,1,2,0))
print('R51 g_math tests passed')
