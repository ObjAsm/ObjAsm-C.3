REM @echo off

@echo Project: ResGuard 32 bit

copy ResGuard.inc "%OBJASM_PATH%\Code\Inc\ObjAsm\ResGuard.inc"
copy ResGuard32.lib "%OBJASM_PATH%\Code\Lib\32\ObjAsm\ResGuard32.lib"
REM On a 64-bit Windows, 32-bit DLLs belong to SysWOW64
set "DllDir=%windir%\System32"
if exist "%windir%\SysWOW64" set "DllDir=%windir%\SysWOW64"
copy ResGuard32.dll "%DllDir%\ResGuard32.dll"
if errorlevel 1 echo Warning: ResGuard32.dll was not copied to %DllDir% (administrator rights needed?)

rem copy ResGuard32.dll "%OBJASM_PATH%\Projects\X\ResGuard\LeakTest1\ResGuard32.dll"
