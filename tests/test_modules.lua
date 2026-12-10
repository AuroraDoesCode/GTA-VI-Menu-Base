local v=require('modules.g_types')
local e=require('modules.g_enums')
local c=require('modules.native_compat')
local p=v.vec3(3,4,0)
assert(v.length(p)==5 and v.dot(p,p)==25)
assert(v.add(p,v.vec3(1,2,3)).z==3)
assert(v.sub(p,p).x==0)
assert(v.scale(p,2).y==8)
assert(v.cross(v.vec3(1,0,0),v.vec3(0,1,0)).z==1)
assert(v.distance(p,v.vec3(0,0,0))==5)
assert(math.abs(v.normalize(p).x-0.6)<1e-12)
assert(v.normalize(v.vec3(0,0,0))==nil)
assert(v.lerp(p,v.vec3(0,0,0),0.5).x==1.5)
assert(not pcall(v.vec3,0/0,0,0))
assert(not pcall(v.vec3,math.huge,0,0))
assert(#e.groups()==37)
local n=0
for _,g in ipairs(e.groups()) do for _ in pairs(e.list(g)) do n=n+1 end end
assert(n==1316)
assert(e.get('eControl','ControlJump')==22)
assert(e.get('eIntersectFlags','IntersectFlagsEverything')==-1)
assert(e.get('eWeapon','WeaponKnife')==0x99B507EA)
local copy=e.list('eControl'); copy.ControlJump=99
assert(e.get('eControl','ControlJump')==22)
assert(e.source().verified==false)
assert(e.get('missing','x')==nil and e.list('missing')==nil)
for _,ed in ipairs({'legacy','enhanced','development'}) do
    game={edition=function() return ed end,title=function() return ed=='development' and 'gta_vi' or 'gta_v' end}
    g_natives={find=function(n) if n=='ENTITY::GET_ENTITY_HEALTH' then return {namespace='ENTITY',name='GET_ENTITY_HEALTH'} end return nil,'not found' end,
      signature=function() return 'int ENTITY::GET_ENTITY_HEALTH(Entity)' end,
      binding=function() return {kind='snapshot'} end}
    local r=c.inspect('ENTITY::GET_ENTITY_HEALTH')
    assert(r.edition==ed and r.binding_kind=='snapshot' and not r.runtime_verified)
    assert(c.inspect('unknown')==nil)
    g_natives.binding=nil
    assert(c.inspect('ENTITY::GET_ENTITY_HEALTH').binding_kind=='unknown')
end
