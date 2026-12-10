-- Portable Lua mathematics; no native memory layout or pointer representation.
local M = {}
local function finite(x)
    assert(type(x) == 'number' and x == x and math.abs(x) < math.huge, 'finite number required')
    return x + 0.0
end
function M.vec3(x,y,z)
    return {x=finite(x),y=finite(y),z=finite(z)}
end
local function unpack3(v)
    assert(type(v)=='table', 'vec3 table required')
    return finite(v.x), finite(v.y), finite(v.z)
end
function M.add(a,b)
    local x,y,z=unpack3(a); local u,v,w=unpack3(b)
    return M.vec3(x+u,y+v,z+w)
end
function M.sub(a,b)
    local x,y,z=unpack3(a); local u,v,w=unpack3(b)
    return M.vec3(x-u,y-v,z-w)
end
function M.scale(a,s)
    local x,y,z=unpack3(a); s=finite(s)
    return M.vec3(x*s,y*s,z*s)
end
function M.dot(a,b)
    local x,y,z=unpack3(a); local u,v,w=unpack3(b)
    return finite(x*u+y*v+z*w)
end
function M.cross(a,b)
    local x,y,z=unpack3(a); local u,v,w=unpack3(b)
    return M.vec3(y*w-z*v,z*u-x*w,x*v-y*u)
end
function M.length(a)
    local x,y,z=unpack3(a)
    local m=math.max(math.abs(x),math.abs(y),math.abs(z))
    if m==0 then return 0 end
    return finite(m*math.sqrt((x/m)^2+(y/m)^2+(z/m)^2))
end
function M.distance(a,b) return M.length(M.sub(a,b)) end
function M.normalize(a)
    local l=M.length(a)
    if l==0 then return nil, 'zero vector' end
    local x,y,z=unpack3(a)
    return M.vec3(x/l,y/l,z/l)
end
function M.lerp(a,b,t)
    t=finite(t)
    return M.add(M.scale(a,1-t),M.scale(b,t))
end
return M
