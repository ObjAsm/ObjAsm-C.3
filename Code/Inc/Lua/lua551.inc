;Include file for Lua 5.5.1, based on lua547.inc (h2inc+ version C.2.0)
;(C) G. Friedrich December 2026
;Source file: lua.h, Lua 5.5.1, 24/07/2026
; Changes to 5.4:
;   - lua_newstate has a third argument (seed), see luaL_makeseed.
;   - lua_resetthread and luaL_openlibs are no longer functions. They are macros here:
;     write "luaL_openlibs pState" instead of "invoke luaL_openlibs, pState".
;   - lua_setcstacklimit, LUA_GCSETPAUSE and LUA_GCSETSTEPMUL are gone (use LUA_GCPARAM).
;   - LUA_GCISRUNNING, LUA_GCGEN, LUA_GCINC, LUA_RIDX_MAINTHREAD, LUA_REGISTRYINDEX and
;     lua_Debug have new values or a new layout: do not mix this file with a 5.4 library.


LUA_VERSION_MAJOR_N equ 5
LUA_VERSION_MINOR_N equ 5
LUA_VERSION_RELEASE_N equ 1
LUA_VERSION_NUM equ (LUA_VERSION_MAJOR_N * 100 + LUA_VERSION_MINOR_N)
LUA_VERSION_RELEASE_NUM equ (LUA_VERSION_NUM * 100 + LUA_VERSION_RELEASE_N)
LUA_VERSION_MAJOR equ <"5">
LUA_VERSION_MINOR equ <"5">
LUA_VERSION_RELEASE equ <"1">
LUA_VERSION equ <"Lua 5.5">
LUA_RELEASE equ <"Lua 5.5.1">
LUA_COPYRIGHT equ <"Lua 5.5.1  Copyright (C) 1994-2026 Lua.org, PUC-Rio">
LUA_AUTHORS equ <"R. Ierusalimschy, L. H. de Figueiredo, W. Celes">
LUA_SIGNATURE equ <1bh,"Lua">
LUA_MULTRET equ -1
LUA_REGISTRYINDEX equ (-(7FFFFFFFh / 2 + 1000))            ;-(INT_MAX/2 + 1000)
lua_upvalueindex macro i
  exitm <(LUA_REGISTRYINDEX - (i))>
endm
LUA_OK equ 0
LUA_YIELD equ 1
LUA_ERRRUN equ 2
LUA_ERRSYNTAX equ 3
LUA_ERRMEM equ 4
LUA_ERRERR equ 5

lua_State struct
lua_State ends
Plua_State typedef ptr lua_State

LUA_TNONE equ -1
LUA_TNIL equ 0
LUA_TBOOLEAN equ 1
LUA_TLIGHTUSERDATA equ 2
LUA_TNUMBER equ 3
LUA_TSTRING equ 4
LUA_TTABLE equ 5
LUA_TFUNCTION equ 6
LUA_TUSERDATA equ 7
LUA_TTHREAD equ 8
LUA_NUMTYPES equ 9
LUA_MINSTACK equ 20
LUA_RIDX_GLOBALS equ 2
LUA_RIDX_MAINTHREAD equ 3
LUA_RIDX_LAST equ 3

LUA_NUMBER typedef REAL8
lua_Number typedef LUA_NUMBER
lua_Integer typedef LUA_INTEGER
lua_Unsigned typedef LUA_UNSIGNED
lua_KContext typedef ptr
lua_CFunction typedef proto :ptr
plua_CFunction typedef ptr lua_CFunction
lua_KFunction typedef proto :ptr, :SDWORD, :lua_KContext
lua_Reader typedef proto :ptr, :ptr, :ptr size_t
lua_Writer typedef proto :ptr, :ptr, :size_t, :ptr
lua_Alloc typedef proto :ptr, :ptr, :size_t, :size_t
lua_WarnFunction typedef proto :ptr, :ptr SBYTE, :SDWORD
lua_Hook typedef proto :ptr lua_State, :ptr lua_Debug

externdef lua_ident:SBYTE
@DefProto LUA_IMPORT_ATTR, lua_newstate, WIN_STD_CALL_CONV,, <:ptr lua_Alloc, :ptr, :DWORD>, 12
@DefProto LUA_IMPORT_ATTR, lua_close, WIN_STD_CALL_CONV,, <:ptr lua_State>, 4
@DefProto LUA_IMPORT_ATTR, lua_newthread, WIN_STD_CALL_CONV,, <:ptr lua_State>, 4
@DefProto LUA_IMPORT_ATTR, lua_closethread, WIN_STD_CALL_CONV,, <:ptr lua_State, :ptr lua_State>, 8
@DefProto LUA_IMPORT_ATTR, lua_atpanic, WIN_STD_CALL_CONV,, <:ptr lua_State, :ptr lua_CFunction>, 8
@DefProto LUA_IMPORT_ATTR, lua_version, WIN_STD_CALL_CONV,, <:ptr lua_State>, 4
@DefProto LUA_IMPORT_ATTR, lua_absindex, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_gettop, WIN_STD_CALL_CONV,, <:ptr lua_State>, 4
@DefProto LUA_IMPORT_ATTR, lua_settop, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_pushvalue, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_rotate, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :SDWORD>, 12
@DefProto LUA_IMPORT_ATTR, lua_copy, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :SDWORD>, 12
@DefProto LUA_IMPORT_ATTR, lua_checkstack, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_xmove, WIN_STD_CALL_CONV,, <:ptr lua_State, :ptr lua_State, :SDWORD>, 12
@DefProto LUA_IMPORT_ATTR, lua_isnumber, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_isstring, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_iscfunction, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_isinteger, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_isuserdata, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_type, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_typename, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_tonumberx, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :ptr SDWORD>, 12
@DefProto LUA_IMPORT_ATTR, lua_tointegerx, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :ptr SDWORD>, 12
@DefProto LUA_IMPORT_ATTR, lua_toboolean, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_tolstring, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :ptr size_t>, 12
@DefProto LUA_IMPORT_ATTR, lua_rawlen, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_tocfunction, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_touserdata, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_tothread, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_topointer, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8

LUA_OPADD equ 0
LUA_OPSUB equ 1
LUA_OPMUL equ 2
LUA_OPMOD equ 3
LUA_OPPOW equ 4
LUA_OPDIV equ 5
LUA_OPIDIV equ 6
LUA_OPBAND equ 7
LUA_OPBOR equ 8
LUA_OPBXOR equ 9
LUA_OPSHL equ 10
LUA_OPSHR equ 11
LUA_OPUNM equ 12
LUA_OPBNOT equ 13

@DefProto LUA_IMPORT_ATTR, lua_arith, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8

LUA_OPEQ equ 0
LUA_OPLT equ 1
LUA_OPLE equ 2

@DefProto LUA_IMPORT_ATTR, lua_rawequal, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :SDWORD>, 12
@DefProto LUA_IMPORT_ATTR, lua_compare, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :SDWORD, :SDWORD>, 16
@DefProto LUA_IMPORT_ATTR, lua_pushnil, WIN_STD_CALL_CONV,, <:ptr lua_State>, 4
@DefProto LUA_IMPORT_ATTR, lua_pushnumber, WIN_STD_CALL_CONV,, <:ptr lua_State, :lua_Number>, %(4 + sizeof(lua_Number))
@DefProto LUA_IMPORT_ATTR, lua_pushinteger, WIN_STD_CALL_CONV,, <:ptr lua_State, :lua_Integer>, %(4 + sizeof(lua_Integer))
@DefProto LUA_IMPORT_ATTR, lua_pushlstring, WIN_STD_CALL_CONV,, <:ptr lua_State, :ptr SBYTE, :size_t>, 12
@DefProto LUA_IMPORT_ATTR, lua_pushexternalstring, WIN_STD_CALL_CONV,, <:ptr lua_State, :ptr SBYTE, :size_t, :ptr lua_Alloc, :ptr>, 20
@DefProto LUA_IMPORT_ATTR, lua_pushstring, WIN_STD_CALL_CONV,, <:ptr lua_State, :ptr SBYTE>, 8
@DefProto LUA_IMPORT_ATTR, lua_pushvfstring, WIN_STD_CALL_CONV,, <:ptr lua_State, :ptr SBYTE, :va_list>, 12
@DefProto LUA_IMPORT_ATTR, lua_pushfstring, C,, <:ptr lua_State, :ptr SBYTE, :vararg>
@DefProto LUA_IMPORT_ATTR, lua_pushcclosure, WIN_STD_CALL_CONV,, <:ptr lua_State, :ptr lua_CFunction, :SDWORD>, 12
@DefProto LUA_IMPORT_ATTR, lua_pushboolean, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_pushlightuserdata, WIN_STD_CALL_CONV,, <:ptr lua_State, :ptr>, 8
@DefProto LUA_IMPORT_ATTR, lua_pushthread, WIN_STD_CALL_CONV,, <:ptr lua_State>, 4
@DefProto LUA_IMPORT_ATTR, lua_getglobal, WIN_STD_CALL_CONV,, <:ptr lua_State, :ptr SBYTE>, 8
@DefProto LUA_IMPORT_ATTR, lua_gettable, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_getfield, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :ptr SBYTE>, 12
@DefProto LUA_IMPORT_ATTR, lua_geti, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :lua_Integer>, %(8 + sizeof(lua_Integer))
@DefProto LUA_IMPORT_ATTR, lua_rawget, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_rawgeti, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :lua_Integer>, %(8 + sizeof(lua_Integer))
@DefProto LUA_IMPORT_ATTR, lua_rawgetp, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :ptr>, 12
@DefProto LUA_IMPORT_ATTR, lua_createtable, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :SDWORD>, 12
@DefProto LUA_IMPORT_ATTR, lua_newuserdatauv, WIN_STD_CALL_CONV,, <:ptr lua_State, :size_t, :SDWORD>, 12
@DefProto LUA_IMPORT_ATTR, lua_getmetatable, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_getiuservalue, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :SDWORD>, 12
@DefProto LUA_IMPORT_ATTR, lua_setglobal, WIN_STD_CALL_CONV,, <:ptr lua_State, :ptr SBYTE>, 8
@DefProto LUA_IMPORT_ATTR, lua_settable, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_setfield, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :ptr SBYTE>, 12
@DefProto LUA_IMPORT_ATTR, lua_seti, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :lua_Integer>, %(8 + sizeof(lua_Integer))
@DefProto LUA_IMPORT_ATTR, lua_rawset, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_rawseti, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :lua_Integer>, %(8 + sizeof(lua_Integer))
@DefProto LUA_IMPORT_ATTR, lua_rawsetp, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :ptr>, 12
@DefProto LUA_IMPORT_ATTR, lua_setmetatable, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_setiuservalue, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :SDWORD>, 12
@DefProto LUA_IMPORT_ATTR, lua_callk, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :SDWORD, :lua_KContext, :ptr lua_KFunction>, 20
@DefProto LUA_IMPORT_ATTR, lua_pcallk, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :SDWORD, :SDWORD, :lua_KContext, :ptr lua_KFunction>, 24
@DefProto LUA_IMPORT_ATTR, lua_load, WIN_STD_CALL_CONV,, <:ptr lua_State, :ptr lua_Reader, :ptr, :ptr SBYTE, :ptr SBYTE>, 20
@DefProto LUA_IMPORT_ATTR, lua_dump, WIN_STD_CALL_CONV,, <:ptr lua_State, :ptr lua_Writer, :ptr, :SDWORD>, 16
@DefProto LUA_IMPORT_ATTR, lua_yieldk, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :lua_KContext, :ptr lua_KFunction>, 16
@DefProto LUA_IMPORT_ATTR, lua_resume, WIN_STD_CALL_CONV,, <:ptr lua_State, :ptr lua_State, :SDWORD, :ptr SDWORD>, 16
@DefProto LUA_IMPORT_ATTR, lua_status, WIN_STD_CALL_CONV,, <:ptr lua_State>, 4
@DefProto LUA_IMPORT_ATTR, lua_isyieldable, WIN_STD_CALL_CONV,, <:ptr lua_State>, 4
@DefProto LUA_IMPORT_ATTR, lua_setwarnf, WIN_STD_CALL_CONV,, <:ptr lua_State, :ptr lua_WarnFunction, :ptr>, 12
@DefProto LUA_IMPORT_ATTR, lua_warning, WIN_STD_CALL_CONV,, <:ptr lua_State, :ptr SBYTE, :SDWORD>, 12

LUA_GCSTOP equ 0
LUA_GCRESTART equ 1
LUA_GCCOLLECT equ 2
LUA_GCCOUNT equ 3
LUA_GCCOUNTB equ 4
LUA_GCSTEP equ 5
LUA_GCISRUNNING equ 6
LUA_GCGEN equ 7
LUA_GCINC equ 8
LUA_GCPARAM equ 9

LUA_GCPMINORMUL equ 0
LUA_GCPMAJORMINOR equ 1
LUA_GCPMINORMAJOR equ 2
LUA_GCPPAUSE equ 3
LUA_GCPSTEPMUL equ 4
LUA_GCPSTEPSIZE equ 5
LUA_GCPN equ 6

@DefProto LUA_IMPORT_ATTR, lua_gc, C,, <:ptr lua_State, :SDWORD, :vararg>
@DefProto LUA_IMPORT_ATTR, lua_error, WIN_STD_CALL_CONV,, <:ptr lua_State>, 4
@DefProto LUA_IMPORT_ATTR, lua_next, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_concat, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_len, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8

LUA_N2SBUFFSZ equ 64
@DefProto LUA_IMPORT_ATTR, lua_numbertocstring, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :ptr SBYTE>, 12
@DefProto LUA_IMPORT_ATTR, lua_stringtonumber, WIN_STD_CALL_CONV,, <:ptr lua_State, :ptr SBYTE>, 8
@DefProto LUA_IMPORT_ATTR, lua_getallocf, WIN_STD_CALL_CONV,, <:ptr lua_State, :ptr ptr>, 8
@DefProto LUA_IMPORT_ATTR, lua_setallocf, WIN_STD_CALL_CONV,, <:ptr lua_State, :ptr lua_Alloc, :ptr>, 12
@DefProto LUA_IMPORT_ATTR, lua_toclose, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8
@DefProto LUA_IMPORT_ATTR, lua_closeslot, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD>, 8

lua_resetthread macro pState:req
  invoke lua_closethread, pState, NULL
endm

LUA_HOOKCALL equ 0
LUA_HOOKRET equ 1
LUA_HOOKLINE equ 2
LUA_HOOKCOUNT equ 3
LUA_HOOKTAILCALL equ 4
LUA_MASKCALL equ (1 shl LUA_HOOKCALL)
LUA_MASKRET equ (1 shl LUA_HOOKRET)
LUA_MASKLINE equ (1 shl LUA_HOOKLINE)
LUA_MASKCOUNT equ (1 shl LUA_HOOKCOUNT)

@DefProto LUA_IMPORT_ATTR, lua_getstack, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :ptr lua_Debug>, 12
@DefProto LUA_IMPORT_ATTR, lua_getinfo, WIN_STD_CALL_CONV,, <:ptr lua_State, :ptr SBYTE, :ptr lua_Debug>, 12
@DefProto LUA_IMPORT_ATTR, lua_getlocal, WIN_STD_CALL_CONV,, <:ptr lua_State, :ptr lua_Debug, :SDWORD>, 12
@DefProto LUA_IMPORT_ATTR, lua_setlocal, WIN_STD_CALL_CONV,, <:ptr lua_State, :ptr lua_Debug, :SDWORD>, 12
@DefProto LUA_IMPORT_ATTR, lua_getupvalue, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :SDWORD>, 12
@DefProto LUA_IMPORT_ATTR, lua_setupvalue, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :SDWORD>, 12
@DefProto LUA_IMPORT_ATTR, lua_upvalueid, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :SDWORD>, 12
@DefProto LUA_IMPORT_ATTR, lua_upvaluejoin, WIN_STD_CALL_CONV,, <:ptr lua_State, :SDWORD, :SDWORD, :SDWORD, :SDWORD>, 20
@DefProto LUA_IMPORT_ATTR, lua_sethook, WIN_STD_CALL_CONV,, <:ptr lua_State, :ptr lua_Hook, :SDWORD, :SDWORD>, 16
@DefProto LUA_IMPORT_ATTR, lua_gethook, WIN_STD_CALL_CONV,, <:ptr lua_State>, 4
@DefProto LUA_IMPORT_ATTR, lua_gethookmask, WIN_STD_CALL_CONV,, <:ptr lua_State>, 4
@DefProto LUA_IMPORT_ATTR, lua_gethookcount, WIN_STD_CALL_CONV,, <:ptr lua_State>, 4

lua_Debug struct
  event_ SDWORD ?
  name_ POINTER ?
  namewhat POINTER ?
  what POINTER ?
  source POINTER ?
  srclen size_t ?
  currentline SDWORD ?
  linedefined SDWORD ?
  lastlinedefined SDWORD ?
  nups BYTE ?
  nparams BYTE ?
  isvararg SBYTE ?
  extraargs BYTE ?
  istailcall SBYTE ?
  BYTE 3 dup (?)                                        ;Explicit padding, 32 bit code is built without -Zp8
  ftransfer SDWORD ?
  ntransfer SDWORD ?
  short_src SBYTE LUA_IDSIZE dup (?)
  i_ci POINTER ?
lua_Debug ends
