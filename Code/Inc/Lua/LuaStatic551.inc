; ==================================================================================================
; Title:      LuaStatic551.inc
; Author:     G. Friedrich
; Version:    C.1.0
; Purpose:    Link the static Lua 5.5.1 library into an application without C runtime startup code.
; Notes:      Version C.1.0, December 2026
;               - Initial release.
;             - Include this file once, after luaconf551.inc, lua551.inc, lualib551.inc and
;               lauxlib551.inc.
;             - LUA_DLL_IMPORT must not be defined, otherwise the Lua API is called through __imp_
;               pointers that only an import library provides.
;             - Lua551s.lib has no default libraries. It uses ucrt.lib (part of Windows 10/11) and
;               msvcrt.dll for setjmp, longjmp and the memory functions.
; ==================================================================================================


ifdef LUA_DLL_IMPORT
  .err <LUA_DLL_IMPORT must not be defined when Lua is linked statically>
endif

% includelib &LibPath&Lua\Release\Lua551s.lib
% includelib &LibPath&Windows\ucrt.lib                  ;Must precede msvcrt.lib
% includelib &LibPath&Windows\msvcrt.lib

.data
;Expected from the C runtime. It tells the linker that floating point is used.
public _fltused
_fltused            DWORD   9875h

if TARGET_BITNESS eq 64

;msvcrt.lib does not provide _setjmp for 64 bit. It is forwarded to msvcrt.dll, the same DLL that
;  provides longjmp, so both use one jmp_buf layout. 32 bit uses _setjmp3 of msvcrt.lib.
LuaStatic_pSetJmp   POINTER NULL

.const
LuaStatic_szMsvcrt  CHRA    "msvcrt.dll", 0
LuaStatic_szSetJmp  CHRA    "_setjmp", 0

.code
; --------------------------------------------------------------------------------------------------
; Procedure:  _setjmp
; Purpose:    Forward the _setjmp calls of the static Lua library to msvcrt.dll.
;             The jump keeps the caller's return address and stack, as setjmp requires.
; Arguments:  Arg1: -> jmp_buf.
;             Arg2: Frame pointer (set by the C compiler).
; Return:     eax = 0 when called, the longjmp value when returning from longjmp.
; Note:       msvcrt.dll is always loaded, because longjmp is imported from it.

OPTION PROLOGUE:NONE
OPTION EPILOGUE:NONE

_setjmp proc public
  mov rax, LuaStatic_pSetJmp
  test rax, rax
  jnz @@Forward
  push rcx                                              ;First call: get the address
  push rdx
  sub rsp, 28h                                          ;Shadow space, keeps the stack aligned
  lea rcx, LuaStatic_szMsvcrt
  call GetModuleHandleA
  mov rcx, rax
  lea rdx, LuaStatic_szSetJmp
  call GetProcAddress
  mov LuaStatic_pSetJmp, rax
  add rsp, 28h
  pop rdx
  pop rcx
@@Forward:
  jmp rax
_setjmp endp

OPTION PROLOGUE:PrologueDef
OPTION EPILOGUE:EpilogueDef

endif

.code
