@echo off
REM Wait for all builds. Returns 1 if one of them failed
call "%OBJASM_PATH%\Build\Tools\RunParallel.cmd" "%OBJASM_PATH%\Code\Objects\Build\MakeObjects32A.cmd" "%OBJASM_PATH%\Code\Objects\Build\MakeObjects32W.cmd" "%OBJASM_PATH%\Code\Objects\Build\MakeObjects64A.cmd" "%OBJASM_PATH%\Code\Objects\Build\MakeObjects64W.cmd"
