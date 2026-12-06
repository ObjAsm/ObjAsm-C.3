@echo off
setlocal
REM Usage:
REM   1. copy this file to the destination folder.
REM   2. execute it to build the project and run it if the build succeeds.
REM      If the build fails, the build log is shown.

REM Optional: name the executable explicitly (relative to this folder),
REM e.g. set "EXE=X64\RLS\MyApp.exe". If left empty, the newest .exe
REM below this folder is started.
set "EXE="

REM Optional: name the log file explicitly (relative to this folder),
REM e.g. set "LOG=MyApp.log". If left empty, the newest .log file below
REM this folder that was written during this build is shown.
set "LOG="

cd /d "%~dp0"
set "HERE=%~dp0"
set "NP="
if /i "%~1"=="NOPAUSE" set "NP=1"

if not exist "%OBJASM_PATH%" (
  echo Wrong path to ObjAsm. Check your OBJASM_PATH environment variable.
  if not defined NP pause
  exit /b 1
)

REM Remember the build start time to identify the log written by this build
set "T0=0"
for /f %%T in ('powershell -NoProfile -Command "(Get-Date).ToFileTimeUtc()"') do set "T0=%%T"

REM ---- Make ----
call "%OBJASM_PATH%\Build\OA_BUILD.cmd" %*
set "RC=%ERRORLEVEL%"
if not "%RC%"=="0" (
  echo *** Build failed - not running ***
  call :ShowLog
  if not defined NP pause
  exit /b 1
)

REM ---- Run ----
if not defined EXE (
  for /f "delims=" %%F in ('powershell -NoProfile -Command "(Get-ChildItem -Path '%~dp0' -Filter *.exe -Recurse | Sort-Object LastWriteTime -Descending | Select-Object -First 1).FullName"') do set "EXE=%%F"
)
if not defined EXE (
  echo No executable found.
  if not defined NP pause
  exit /b 1
)

for %%E in ("%EXE%") do (
  echo Starting %%~nxE ...
  start "" /d "%%~dpE" "%%~fE"
)
exit /b 0


REM ---- Show the build log ----
REM NOPAUSE: log is printed to the console, otherwise it is opened in Notepad.
:ShowLog
pushd "%HERE%"
if defined LOG goto :ShowLogFile
for /f "delims=" %%L in ('powershell -NoProfile -Command "$t=%T0%-20000000; Get-ChildItem -Path . -Filter *.log -Recurse -File -ErrorAction SilentlyContinue | Where-Object { $_.LastWriteTimeUtc.ToFileTimeUtc() -ge $t } | Sort-Object LastWriteTime -Descending | Select-Object -First 1 -ExpandProperty FullName"') do set "LOG=%%L"
:ShowLogFile
if not defined LOG goto :NoLog
if not exist "%LOG%" goto :NoLog
for %%L in ("%LOG%") do echo Log file: %%~fL
if defined NP (
  type "%LOG%"
) else (
  start "" notepad.exe "%LOG%"
)
popd
goto :eof
:NoLog
echo No build log found.
popd
goto :eof
