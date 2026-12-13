"""Portable tests of the actual embedded Lua chunks, with mock UI and game identity.
Requires a local Lua 5.4 shared library; does not test the C++ host integration.
"""
import ctypes as c
import ctypes.util
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
lib = c.CDLL(ctypes.util.find_library('lua5.4') or 'liblua5.4.so.0')
lib.luaL_newstate.restype = c.c_void_p
lib.luaL_openlibs.argtypes = [c.c_void_p]
lib.luaL_loadstring.argtypes = [c.c_void_p, c.c_char_p]
lib.lua_pcallk.argtypes = [c.c_void_p, c.c_int, c.c_int, c.c_int, c.c_ssize_t, c.c_void_p]
lib.lua_tolstring.argtypes = [c.c_void_p, c.c_int, c.c_void_p]
lib.lua_tolstring.restype = c.c_char_p
lib.lua_close.argtypes = [c.c_void_p]
state = lib.luaL_newstate()
if not state:
    raise RuntimeError('Lua state allocation failed')
lib.luaL_openlibs(state)

def run(code):
    if lib.luaL_loadstring(state, code.encode()) or lib.lua_pcallk(state, 0, 0, 0, 0, None):
        raise RuntimeError(lib.lua_tolstring(state, -1, None).decode())

def chunk(name):
    return re.search(r'R"lua\((.*?)\)lua"', (root / 'src' / 'scripting' / name).read_text(), re.S).group(1)

try:
    run('''assert(_VERSION=='Lua 5.4'); game={edition=function() return 'enhanced' end}
    mock_seen={}; ui={text=function(t) mock_seen[t]=true end,button=function(t) return t:match('^remove###')~=nil end,
    checkbox=function(_,v) return v end,slider=function(_,v) return v end,input_int=function(_,v) return v end,
    input_text=function(_,v) return v end}; __aurora_menu_heading=function() end''')
    run(chunk('script_reference.hpp'))
    run('mock_render = (function()\n'+chunk('script_menu.hpp')+'\nend)()')
    run((root/'tests/reference_bootstrap_tests.lua').read_text())
    print('Offline reference and menu lifecycle bootstrap tests passed (Lua 5.4, mock UI).')
    run('''mock_ready=false; mock_edition='legacy'
    mock_player={health=100,max_health=200,heading=42,x=1,y=2,z=3}
    mock_clock={hour=12,minute=34}
    game.supports=function() return mock_ready end
    game.edition=function() return mock_edition end
    player={get=function() return mock_player end}
    vehicle={get=function() return {engine_health=900,body_health=800} end}
    world={clock=function() return mock_clock end}
    g_natives={find=function(name)
      if name=='GET_ENTITY_HEALTH' or name=='ENTITY::GET_ENTITY_HEALTH' then return {namespace='ENTITY',name='GET_ENTITY_HEALTH'} end
      if name=='ENTITY::DELETE_ENTITY' then return {namespace='ENTITY',name='DELETE_ENTITY'} end
      return nil,'not found'
    end}''')
    run(chunk('native_views.hpp'))
    run((root/'tests/native_views_bootstrap_tests.lua').read_text())
    print('Native-style snapshot views passed (Lua 5.4, mocked three-edition host).')
finally:
    lib.lua_close(state)
