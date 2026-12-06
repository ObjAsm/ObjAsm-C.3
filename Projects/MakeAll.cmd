@echo off

setlocal ENABLEDELAYEDEXPANSION

REM Reset compilation counter
set OkCount=0
set BadCount=0

set BaseDir=%CD%
if exist ~List~.txt del ~List~.txt
for /d %%a in ("%OBJASM_PATH%\Projects\32\*") do echo %%~fa>> ~List~.txt
for /d %%a in ("%OBJASM_PATH%\Projects\64\*") do echo %%~fa>> ~List~.txt
for /d %%a in ("%OBJASM_PATH%\Projects\x\*") do echo %%~fa>> ~List~.txt

for /F "delims=¬" %%a in (~List~.txt) do (
  if exist "%%a\Make.cmd" (
    pushd "%%a"
    call Make.cmd NOPAUSE
    if errorlevel 1 (
      set /a BadCount+=1
      set "Failed_!BadCount!=%%a"
    ) else (
      set /a OkCount+=1
    )
    popd
    echo.
  ) else (
    echo "%%a" has no Make.cmd
  )
)

cd /d "%BaseDir%"
if exist ~List~.txt del ~List~.txt

echo.
echo ============================== Summary ==============================
echo !OkCount! project(s^) compiled successfully.
echo !BadCount! project(s^) failed.
for /l %%n in (1,1,!BadCount!) do echo   !Failed_%%n!
echo =====================================================================

if /i not "%~1" == "NOPAUSE" (
  echo.
  echo [96m --- Press any key to close this window --- [0m
  pause > nul
)
if !BadCount! gtr 0 exit /b 1
exit /b 0
