@echo off
REM ================================================================================================
REM Title:    RunAllTests.cmd
REM Purpose:  Build and run all ADE unit test groups (64 bit, WIDE, like ADE itself).
REM Usage:    RunAllTests.cmd [LOG] [BUILDONLY] [NOPAUSE] [group names]
REM             LOG          Debug output to a log file (ADETEST_<Group>.dbg) instead of the
REM                          DebugCenter window.
REM             BUILDONLY    Build the groups, don't run them.
REM             NOPAUSE      Don't wait for a key at the end.
REM             group names  Only these groups, e.g. LineMarks. Default: every subfolder <Group>
REM                          that holds ADETest_<Group>.asm.
REM Example:  RunAllTests.cmd LOG NOPAUSE
REM Notes:    The exit code of each test program is the number of failed checks (0 = all passed).
REM           The exit code of RunAllTests.cmd is the number of failed builds plus the number of
REM           groups with failed checks.
REM ================================================================================================

setlocal ENABLEEXTENSIONS ENABLEDELAYEDEXPANSION

set SelGroups=
set DoRun=1
set DoPause=1
set ADE_TEST_LOG=
pushd "%~dp0"

for %%A in (%*) do (
  set Known=0
  if /i "%%A" == "LOG" set ADE_TEST_LOG=1& set Known=1
  if /i "%%A" == "BUILDONLY" set DoRun=0& set Known=1
  if /i "%%A" == "NOPAUSE" set DoPause=0& set Known=1
  if "!Known!" == "0" (
    if exist "%%A\ADETest_%%A.asm" (
      set SelGroups=!SelGroups! %%A
    ) else (
      echo Unknown argument or group: %%A
      popd
      exit /b 1
    )
  )
)
if not defined SelGroups (
  for /d %%G in (*) do if exist "%%G\ADETest_%%G.asm" set SelGroups=!SelGroups! %%G
)
if not defined SelGroups (
  echo No test groups found.
  popd
  exit /b 1
)

set BuildFailed=
set TestFailed=
set /a FailCount=0

for %%G in (%SelGroups%) do (
  pushd "%%G"
  if exist "ADETest_%%G.exe" del "ADETest_%%G.exe"
  if exist "ADETEST_%%G.dbg" del "ADETEST_%%G.dbg"
  call ".\Make.cmd" NOPAUSE > nul
  if not exist "ADETest_%%G.exe" (
    echo %%G: BUILD FAILED - see %%G\Make.log
    set BuildFailed=!BuildFailed! %%G
    set /a FailCount+=1
  ) else if "!DoRun!" == "0" (
    echo %%G: build OK
  ) else (
    start "" /wait ".\ADETest_%%G.exe"
    set Result=!errorlevel!
    if "!Result!" == "0" (
      echo %%G: all checks passed
    ) else (
      if defined ADE_TEST_LOG (
        echo %%G: !Result! failed checks - see %%G\ADETEST_%%G.dbg
      ) else (
        echo %%G: !Result! failed checks - see the DebugCenter window
      )
      set TestFailed=!TestFailed! %%G
      set /a FailCount+=1
    )
  )
  popd
)

echo.
if defined BuildFailed (echo Build failures:%BuildFailed%) else (echo All groups built.)
if "%DoRun%" == "1" (
  if defined TestFailed (echo Test failures:%TestFailed%) else if not defined BuildFailed echo All tests passed.
)
popd
if "%DoPause%" == "1" pause
exit /b %FailCount%
