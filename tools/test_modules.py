"""Execute the module tests using a local Lua 5.4 shared library."""
import ctypes as c, ctypes.util, json
from pathlib import Path
root=Path(__file__).resolve().parents[1]
lib=c.CDLL(ctypes.util.find_library('lua5.4') or 'liblua5.4.so.0')
lib.luaL_newstate.restype=c.c_void_p
lib.luaL_openlibs.argtypes=[c.c_void_p]
lib.luaL_loadstring.argtypes=[c.c_void_p,c.c_char_p]
lib.lua_pcallk.argtypes=[c.c_void_p,c.c_int,c.c_int,c.c_int,c.c_ssize_t,c.c_void_p]
lib.lua_tolstring.argtypes=[c.c_void_p,c.c_int,c.c_void_p];lib.lua_tolstring.restype=c.c_char_p
lib.lua_close.argtypes=[c.c_void_p]
s=lib.luaL_newstate(); assert s
lib.luaL_openlibs(s)
try:
    source='assert(_VERSION=="Lua 5.4"); package.path='+json.dumps(str(root/'scripts'/'?.lua'))+';\n'+(root/'tests/test_modules.lua').read_text()
    if lib.luaL_loadstring(s,source.encode()) or lib.lua_pcallk(s,0,0,0,0,None): raise RuntimeError(lib.lua_tolstring(s,-1,None).decode())
    print('PASS: vector operations, 37 enum groups/1316 constants, metadata inspection across 3 mocked editions.')
    for p in [root/'scripts/crossgame_sdk_example.lua',root/'sdk/crossgame_modules.lua']:
        if lib.luaL_loadstring(s,p.read_bytes()): raise RuntimeError(lib.lua_tolstring(s,-1,None).decode())
    print('PASS: demo and editor definitions parse.')
finally: lib.lua_close(s)
