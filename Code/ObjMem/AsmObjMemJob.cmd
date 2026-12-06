@echo off
REM Called by BuildObjMem.cmd.
REM   Without argument: starts one job for each ~Job<n>.lst of the current directory.
REM   With argument n:  assembles the files listed in ~Job<n>.lst. The output goes to
REM                     ~Job<n>.log, ~Job<n>.end tells BuildObjMem.cmd that the job is done.
if not "%~1" == "" goto :Job
for /l %%N in (1,1,%OBJMEM_JOBS%) do if exist ~Job%%N.lst start "" /b cmd /c call "%~f0" %%N
exit /b 0

:Job
%Assembler% @"%OBJASM_PATH%\Build\Options\OPT_ASM_LIB_%TARGET_BITNESS%.txt" @~Job%1.lst > ~Job%1.log 2>&1
echo done> ~Job%1.end
exit /b 0
