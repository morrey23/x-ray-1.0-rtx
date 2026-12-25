# py lua.py <lua51.dll> <file.lua> [arguments] : runs a file on the LuaJIT of the engine, there is no lua.exe on the machine
import ctypes, os, sys
P, S, I = ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int
lua = ctypes.CDLL(os.path.abspath(sys.argv[1]))
def f(name, result, *arguments):
    r = getattr(lua, name); r.restype, r.argtypes = result, arguments; return r
L = f('luaL_newstate', P)()
f('luaL_openlibs', None, P)(L)
f('lua_createtable', None, P, I, I)(L, 0, 0)
for i, a in enumerate(sys.argv[2:]):
    f('lua_pushstring', None, P, S)(L, a.encode('utf8'))
    f('lua_rawseti', None, P, I, I)(L, -2, i)
f('lua_setfield', None, P, I, S)(L, -10002, b'arg')
if f('luaL_loadstring', I, P, S)(L, b'return xpcall(function() return dofile(arg[0]) end, function(e) io.stdout:write(debug.traceback(tostring(e), 2), "\\n") os.exit(1) end)') or f('lua_pcall', I, P, I, I, I)(L, 0, 0, 0):
    sys.exit(f('lua_tolstring', S, P, I, P)(L, -1, None).decode('latin1'))
