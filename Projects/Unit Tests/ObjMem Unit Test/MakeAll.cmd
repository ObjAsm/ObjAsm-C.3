@echo off
REM ================================================================================================
REM Title:    MakeAll.cmd
REM Purpose:  Build (and optionally run) all ObjMem group test projects in all configurations.
REM Usage:    MakeAll.cmd [LOG] [RUN] [NOBUILD] [NOPAUSE] [32A] [32W] [64A] [64W] [group names]
REM             LOG          Debug output to a log file (*.dbg) instead of the DebugCenter window.
REM             RUN          Run each test after the build and show the results.
REM             NOBUILD      Don't build: run the existing test programs (implies RUN). Where the
REM                          output goes was decided when they were built (LOG or not).
REM             NOPAUSE      Don't wait for a key at the end.
REM             32A .. 64W   Configurations: bitness + string type (A = ANSI, W = WIDE).
REM                          Default: all four configurations.
REM             group names  Build only these groups, e.g. String BStr. Default: all groups.
REM Example:  MakeAll.cmd LOG RUN            Build and test everything.
REM           MakeAll.cmd LOG RUN 32A GUI    Build and test the GUI group in 32 bit ANSI.
REM Notes:    The exit code of each test program is the number of failed checks (0 = all passed).
REM           Files per configuration: ObjMemTest_xxx_32A.exe, Make_32A.log, OBJMEMTEST_xxx_32A.dbg.
REM           The exit code of MakeAll.cmd is the number of failed builds and test programs.
REM ================================================================================================

setlocal ENABLEEXTENSIONS ENABLEDELAYEDEXPANSION

set ALLGROUPS=Memory String Charset BStr MStr NumConv BigInt MathStat Encode DateTime GuidCom Error File System GUI OOP Debug Net
set ALLCONFIGS=32A 32W 64A 64W
set SelGroups=
set SelConfigs=
set DoRun=0
set DoBuild=1
set DoPause=1
set OBJMEM_TEST_LOG=
for %%A in (%*) do (
  set Known=0
  if /i "%%A" == "LOG" set OBJMEM_TEST_LOG=1& set Known=1
  if /i "%%A" == "RUN" set DoRun=1& set Known=1
  if /i "%%A" == "NOBUILD" set DoBuild=0& set DoRun=1& set Known=1
  if /i "%%A" == "NOPAUSE" set DoPause=0& set Known=1
  for %%C in (%ALLCONFIGS%) do if /i "%%A" == "%%C" set SelConfigs=!SelConfigs! %%C& set Known=1
  for %%G in (%ALLGROUPS%) do if /i "%%A" == "%%G" set SelGroups=!SelGroups! %%G& set Known=1
  if "!Known!" == "0" (
    echo Unknown argument: %%A
    exit /b 1
  )
)
if not defined SelGroups set SelGroups=%ALLGROUPS%
if not defined SelConfigs set SelConfigs=%ALLCONFIGS%

set BuildFailed=
set TestFailed=
set /a FailCount=0
pushd "%~dp0"

for %%C in (%SelConfigs%) do (
  echo.
  echo ======== Configuration %%C ========
  set OBJMEM_TEST_CFG=%%C
  for %%G in (%SelGroups%) do (
    pushd "%%G"
    if exist "OBJMEMTEST_%%G_%%C.dbg" del "OBJMEMTEST_%%G_%%C.dbg"
    if "!DoBuild!" == "1" (
      if exist "ObjMemTest_%%G_%%C.exe" del "ObjMemTest_%%G_%%C.exe"
      call ".\Make.cmd" NOPAUSE > nul
      if exist Make.log move /y Make.log "Make_%%C.log" > nul
    )
    if not exist "ObjMemTest_%%G_%%C.exe" (
      if "!DoBuild!" == "1" (
        echo %%G %%C: BUILD FAILED - see %%G\Make_%%C.log
      ) else (
        echo %%G %%C: NOT BUILT - ObjMemTest_%%G_%%C.exe not found
      )
      set BuildFailed=!BuildFailed! %%G_%%C
      set /a FailCount+=1
    ) else if "%DoRun%" == "0" (
      echo %%G %%C: build OK
    ) else (
      if exist "OBJMEMTEST_%%G.dbg" del "OBJMEMTEST_%%G.dbg"
      start "" /wait ".\ObjMemTest_%%G_%%C.exe"
      set Result=!errorlevel!
      if exist "OBJMEMTEST_%%G.dbg" move /y "OBJMEMTEST_%%G.dbg" "OBJMEMTEST_%%G_%%C.dbg" > nul
      if "!Result!" == "0" (
        echo %%G %%C: all checks passed
      ) else (
        echo %%G %%C: !Result! failed checks - see %%G\OBJMEMTEST_%%G_%%C.dbg
        set TestFailed=!TestFailed! %%G_%%C
        set /a FailCount+=1
      )
    )
    popd
  )
)

echo.
if "%DoBuild%" == "0" (
  if defined BuildFailed echo Not built:%BuildFailed%
) else if defined BuildFailed (echo Build failures:%BuildFailed%) else (echo All projects built.)
if "%DoRun%" == "1" (
  if defined TestFailed (echo Test failures:%TestFailed%) else if not defined BuildFailed echo All tests passed.
)
popd
if "%DoPause%" == "1" pause
exit /b %FailCount%
