@echo off
setlocal
REM Install the shared include files once, before both builds start
call "%OBJASM_PATH%\Code\ObjMem\InstallObjMemInc.cmd"
set OBJMEM_INC_INSTALLED=1
REM Both builds share the processors
if not defined OBJMEM_JOBS set /a OBJMEM_JOBS=(NUMBER_OF_PROCESSORS+1)/2
REM Wait for both builds. Returns 1 if one of them failed
call "%OBJASM_PATH%\Build\Tools\RunParallel.cmd" "%OBJASM_PATH%\Code\ObjMem\MakeObjMem32.cmd" "%OBJASM_PATH%\Code\ObjMem\MakeObjMem64.cmd"
