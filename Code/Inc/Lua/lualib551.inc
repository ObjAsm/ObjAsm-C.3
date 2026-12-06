;Include file for Lua 5.5.1, based on lualib547.inc (h2inc+ version C.2.0)
;(C) G. Friedrich December 2026
;Source file: lualib.h, Lua 5.5.1, 24/07/2026


LUA_VERSUFFIX equ <"_5_5">

LUA_GLIBK equ 1
@DefProto LUA_IMPORT_ATTR, luaopen_base, WIN_STD_CALL_CONV,, <:ptr lua_State>, 4

LUA_LOADLIBNAME equ <"package">
LUA_LOADLIBK equ (LUA_GLIBK shl 1)
@DefProto LUA_IMPORT_ATTR, luaopen_package, WIN_STD_CALL_CONV,, <:ptr lua_State>, 4

LUA_COLIBNAME equ <"coroutine">
LUA_COLIBK equ (LUA_LOADLIBK shl 1)
@DefProto LUA_IMPORT_ATTR, luaopen_coroutine, WIN_STD_CALL_CONV,, <:ptr lua_State>, 4

LUA_DBLIBNAME equ <"debug">
LUA_DBLIBK equ (LUA_COLIBK shl 1)
@DefProto LUA_IMPORT_ATTR, luaopen_debug, WIN_STD_CALL_CONV,, <:ptr lua_State>, 4

LUA_IOLIBNAME equ <"io">
LUA_IOLIBK equ (LUA_DBLIBK shl 1)
@DefProto LUA_IMPORT_ATTR, luaopen_io, WIN_STD_CALL_CONV,, <:ptr lua_State>, 4

LUA_MATHLIBNAME equ <"math">
LUA_MATHLIBK equ (LUA_IOLIBK shl 1)
@DefProto LUA_IMPORT_ATTR, luaopen_math, WIN_STD_CALL_CONV,, <:ptr lua_State>, 4

LUA_OSLIBNAME equ <"os">
LUA_OSLIBK equ (LUA_MATHLIBK shl 1)
@DefProto LUA_IMPORT_ATTR, luaopen_os, WIN_STD_CALL_CONV,, <:ptr lua_State>, 4

LUA_STRLIBNAME equ <"string">
LUA_STRLIBK equ (LUA_OSLIBK shl 1)
@DefProto LUA_IMPORT_ATTR, luaopen_string, WIN_STD_CALL_CONV,, <:ptr lua_State>, 4

LUA_TABLIBNAME equ <"table">
LUA_TABLIBK equ (LUA_STRLIBK shl 1)
@DefProto LUA_IMPORT_ATTR, luaopen_table, WIN_STD_CALL_CONV,, <:ptr lua_State>, 4

LUA_UTF8LIBNAME equ <"utf8">
LUA_UTF8LIBK equ (LUA_TABLIBK shl 1)
@DefProto LUA_IMPORT_ATTR, luaopen_utf8, WIN_STD_CALL_CONV,, <:ptr lua_State>, 4

@DefProto LUA_IMPORT_ATTR, luaL_openselectedlibs, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :SDWORD>, 12

luaL_openlibs macro pState:req                          ;Function in 5.4, macro since 5.5
  invoke luaL_openselectedlibs, pState, -1, 0
endm
