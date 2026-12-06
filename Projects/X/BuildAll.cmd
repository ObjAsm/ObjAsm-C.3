@echo off
REM Title:   BuildAll.cmd
REM Purpose: Build all ObjAsm projects of the X folder, in the order of the solution file X.adesln.
REM Usage:   BuildAll.cmd [NOPAUSE]
REM Notes:   - Each project is built with the Make.cmd of its folder, called with NOPAUSE so that a
REM            failed build does not wait for a key. A folder holding several projects is built once.
REM          - The result of each project and a summary are written to BuildAll.log in this folder.
REM            The log of a failed build stays in its project folder (Make.log).
REM          - The exit code is 1 if a project failed, otherwise 0.

setlocal ENABLEEXTENSIONS DISABLEDELAYEDEXPANSION

set "BaseDir=%~dp0"
set "SlnFile=%~dp0X.adesln"
set "AllLog=%~dp0BuildAll.log"
set "LastDir="
set SuccCount=0
set FailCount=0
set SkipCount=0

if not exist "%OBJASM_PATH%" goto NoObjAsm
if not exist "%SlnFile%" goto NoSolution

echo Building all projects of %SlnFile%
echo Build all projects of X.adesln - %DATE% %TIME%> "%AllLog%"
echo.>> "%AllLog%"

REM Project lines look like:   "FileName":".\\Folder\\Name.adeprj",
for /f tokens^=4^ delims^=^" %%P in ('findstr /c:".adeprj" "%SlnFile%"') do call :BuildProject "%%P"

echo.
echo %SuccCount% project(s) built successfully, %FailCount% failed, %SkipCount% skipped.
echo.>> "%AllLog%"
echo %SuccCount% project(s) built successfully, %FailCount% failed, %SkipCount% skipped.>> "%AllLog%"
echo Finished %DATE% %TIME%>> "%AllLog%"
if %FailCount% gtr 0 (
  echo.
  echo [97;101m Failed: [0m
  findstr /b /c:"FAILED" "%AllLog%"
)
echo.
echo Log file: %AllLog%
if /i not "%~1"=="NOPAUSE" pause
if %FailCount% gtr 0 exit /b 1
exit /b 0

:NoObjAsm
echo Wrong path to ObjAsm. Check your OBJASM_PATH environment variable.
if /i not "%~1"=="NOPAUSE" pause
exit /b 1

:NoSolution
echo Solution file not found: %SlnFile%
if /i not "%~1"=="NOPAUSE" pause
exit /b 1


REM --------------------------------------------------------------------------------------------------
REM Subroutine: BuildProject
REM Purpose:    Build the project folder of a project file name taken from the solution file.
REM Arguments:  %1 = Project file name as stored in the solution (relative or $(ObjAsmDir)\...).

:BuildProject
set "PrjFile=%~1"
set "PrjFile=%PrjFile:\\=\%"
call set "PrjFile=%%PrjFile:$(ObjAsmDir)=%OBJASM_PATH%%%"
if not "%PrjFile:~1,1%"==":" set "PrjFile=%BaseDir%%PrjFile%"
for %%F in ("%PrjFile%") do set "PrjDir=%%~dpF"
if /i "%PrjDir%"=="%LastDir%" goto :EOF
set "LastDir=%PrjDir%"
call set "RelDir=%%PrjDir:%BaseDir%=%%"
if "%RelDir%"=="" set "RelDir=%PrjDir%"

echo.
echo [97;44m %RelDir% [0m
if not exist "%PrjDir%Make.cmd" goto NoMake

pushd "%PrjDir%"
ver > nul
call Make.cmd NOPAUSE
if errorlevel 1 goto BuildFailed
popd
set /a SuccCount+=1
echo OK       %RelDir%>> "%AllLog%"
goto :EOF

:BuildFailed
popd
set /a FailCount+=1
echo FAILED   %RelDir%   (see Make.log in that folder)>> "%AllLog%"
goto :EOF

:NoMake
set /a SkipCount+=1
echo [93mNo Make.cmd, skipped.[0m
echo SKIPPED  %RelDir%   (no Make.cmd)>> "%AllLog%"
goto :EOF
