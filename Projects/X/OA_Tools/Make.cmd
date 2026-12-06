@echo off
setlocal
REM Usage:
REM   1. copy this file to the destination folder.
REM   2. execute it to start the build process.
REM   If the build fails, the build log is shown.

REM Optional: name the log file explicitly (relative to this folder),
REM e.g. set "LOG=MyApp.log". If left empty, the newest .log file below
REM this folder that was written during this build is shown.
set "LOG="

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
if "%RC%"=="0" exit /b 0

echo *** Build failed (error %RC%) ***
call :ShowLog
exit /b %RC%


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
