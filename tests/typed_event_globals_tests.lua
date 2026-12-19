
for _, pair in ipairs({{'int',0},{'string',''},{'float',1.5},{'bool',false}}) do
    local kind, value=pair[1],pair[2]
    local key='event.'..kind
    assert(g_globals.supports(key) and not g_globals.exists(key))
    local absent,err=g_globals['read_'..kind](key)
    assert(absent==nil and err=='not-found')
    assert(g_globals['write_'..kind](key,value))
    assert(g_globals['read_'..kind](key)==value)
    assert(g_globals.type(key)==kind and g_globals.exists(key))
    assert(g_globals.reset(key) and not g_globals.exists(key))
end
assert(g_globals.write_int('event.test', 1))
local ok,err=g_globals.write_bool('event.test', true)
assert(not ok and err=='type-mismatch')
local value,err=g_globals.read_bool('event.test')
assert(value==nil and err=='type-mismatch')
assert(g_globals.read_int('event.test')==1)
assert(not g_globals.write_int('event.invalid', 2147483648))
assert(not g_globals.write_int('event.invalid', 1.5))
assert(not g_globals.write_float('event.invalid', math.huge))
assert(not g_globals.write_float('event.invalid', 0/0))
assert(not g_globals.write_bool('event.invalid', 1))
assert(not g_globals.write_string('event.invalid', string.rep('a',4097)))
assert(not g_globals.write_int(123,1))
assert(not g_globals.write_int('game.counter',1))
assert(g_globals.reset('event.test'))
for i=1,256 do assert(g_globals.write_int('event.k'..i,i)) end
assert(not g_globals.write_int('event.overflow',1))
assert(g_globals.reset('event.k1'))
assert(g_globals.write_int('event.overflow',1))
g_globals.clear()
assert(g_globals.read_int('event.overflow')==1)
game.edition=function() return 'development' end
assert(not g_globals.supports('event.k2'))
local ok,err=g_globals.write_bool('event.new',true)
assert(not ok and err=='unsupported-edition')
local value,err=g_globals.read_int('event.k2')
assert(value==nil and err=='unsupported-edition')
