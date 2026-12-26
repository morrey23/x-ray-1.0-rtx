param([string]$code)
Add-Type -TypeDefinition @"
using System; using System.Runtime.InteropServices;
public static class Lua { const string D = @"F:\projects\x-ray rtx\engine\sdk\binaries\lua51.dll";
 [DllImport(D, CallingConvention=CallingConvention.Cdecl)] public static extern IntPtr luaL_newstate();
 [DllImport(D, CallingConvention=CallingConvention.Cdecl)] public static extern void luaL_openlibs(IntPtr L);
 [DllImport(D, CallingConvention=CallingConvention.Cdecl)] public static extern int luaL_loadstring(IntPtr L, string s);
 [DllImport(D, CallingConvention=CallingConvention.Cdecl)] public static extern int lua_pcall(IntPtr L, int a, int r, int e);
 [DllImport(D, CallingConvention=CallingConvention.Cdecl)] public static extern IntPtr lua_tolstring(IntPtr L, int i, IntPtr n);
 public static string Run(string s) { IntPtr L = luaL_newstate(); luaL_openlibs(L); if (luaL_loadstring(L, s) != 0 || lua_pcall(L, 0, 0, 0) != 0) return Marshal.PtrToStringAnsi(lua_tolstring(L, -1, IntPtr.Zero)); return "ok"; } }
"@
[Lua]::Run($code)
