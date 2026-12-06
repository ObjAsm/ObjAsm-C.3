@echo off

setlocal ENABLEEXTENSIONS ENABLEDELAYEDEXPANSION
call "%OBJASM_PATH%\Build\OA_SET.cmd"

if not exist !LibraryCompiler! (
  echo [93;101mERROR: Library Compiler not found[0m
  call "%OBJASM_PATH%\Build\OA_ERROR.cmd"
) else (
  REM Install the include files only once when 32 & 64 bit builds run in parallel
  if not defined OBJMEM_INC_INSTALLED call "%OBJASM_PATH%\Code\ObjMem\InstallObjMemInc.cmd"

  echo [96mBuilding ObjMem!TARGET_BITNESS! library ...[0m
  echo.

  if [!TARGET_BITNESS!] == [] (
    echo [93;101mMissing targets...[0m
    call "%OBJASM_PATH%\Build\OA_ERROR.cmd"
  ) else (
    pushd "%OBJASM_PATH%\Code\ObjMem\!TARGET_BITNESS!"
    
    REM delete all leftover files that can disturb the build process
    if exist *.err del *.err
    if exist *.obj del *.obj
    if exist *.lib del *.lib
    if exist ~Job*.* del ~Job*.*
    if exist "%OBJASM_PATH%\Code\ObjMem\ObjMem!TARGET_BITNESS!.lib" del "%OBJASM_PATH%\Code\ObjMem\ObjMem!TARGET_BITNESS!.lib"

    REM Distribute the files to several jobs. Set OBJMEM_JOBS to change their number
    if not defined OBJMEM_JOBS set OBJMEM_JOBS=!NUMBER_OF_PROCESSORS!
    set /a JobIndex=0
    set /a FileCount=0
    for %%F in (*.asm) do (
      set /a FileCount+=1
      set /a JobIndex=JobIndex %% OBJMEM_JOBS + 1
      echo %%F>> ~Job!JobIndex!.lst
    )

    REM Start assembling all files in current directory and wait for all jobs
    echo Assembling files using !OBJMEM_JOBS! parallel jobs ...
    call "%OBJASM_PATH%\Code\ObjMem\AsmObjMemJob.cmd"
    call :WaitForJobs

    REM Show the messages of the assembler, one job after the other
    for %%L in (~Job*.log) do type "%%L"

    REM UASM only returns the result of the last file, but failed files have no .obj
    set /a FailedFiles=0
    for %%F in (*.asm) do if not exist "%%~nF.obj" (
      set /a FailedFiles+=1
      echo [93;101m --- Failed: %%F --- [0m
    )
    if exist ~Job*.* del ~Job*.*

    if !FailedFiles! gtr 0 (
      echo [93;101m --- Error compiling !FailedFiles! source file^(s^), library not built --- [0m
      echo [96m --- Press any key to close this window --- [0m
      pause > nul
      exit /b 1
    )

    REM Create the .lib file
    echo.
    echo Building library file ...
    call !LibraryCompiler! @"%OBJASM_PATH%\Build\Options\OPT_LIB_!TARGET_MODE!_!TARGET_BITNESS!.txt" *.obj /OUT:"%OBJASM_PATH%\Code\ObjMem\ObjMem!TARGET_BITNESS!.lib"
    if not exist "%OBJASM_PATH%\Code\ObjMem\ObjMem!TARGET_BITNESS!.lib" (
      echo [93;101m --- Error building the lib file --- [0m
      echo [96m --- Press any key to close this window --- [0m
      pause > nul
      exit /b 1
    )
    if exist *.obj del *.obj

    REM Install library
    echo.
    call "%OBJASM_PATH%\Code\ObjMem\InstallObjMemLib!TARGET_BITNESS!.cmd"
    if errorlevel 1 (
      echo [93;101m --- Error installing the lib file --- [0m
      echo [96m --- Press any key to close this window --- [0m
      pause > nul
      exit /b 1
    )
    echo Installation ready^^!
    echo.
    if not [%1] == [NOPAUSE] (
      echo [96m --- Press any key to close this window --- [0m
      pause > nul
    )
    popd
    exit /b 0
  )
)
exit /b 1

REM Shows the number of assembled files once per second until all jobs are done
:WaitForJobs
for /f %%A in ('copy /z "%~f0" nul') do set "CR=%%A"
:WaitLoop
set "Running="
for %%L in (~Job*.lst) do if not exist "%%~nL.end" set "Running=1"
set /a DoneCount=0
for /f %%C in ('dir /b /a-d *.obj 2^>nul ^| %SystemRoot%\System32\find.exe /c /v ""') do set /a DoneCount=%%C
set /a Percent=DoneCount*100/FileCount
if defined Running (
  <nul set /p "=Assembled !DoneCount! of !FileCount! files (!Percent!%%) !CR!"
  "%SystemRoot%\System32\ping.exe" -n 2 127.0.0.1 > nul
  goto :WaitLoop
)
echo Assembled !DoneCount! of !FileCount! files (!Percent!%%^)
exit /b 0
