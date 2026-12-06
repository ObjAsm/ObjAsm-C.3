@echo off
REM ================================================================================================
REM Title:    BUILD_PRE.cmd
REM Purpose:  Called by OA_BUILD.cmd before the build (Make.cmd and ADE "Build all").
REM           Refreshes ADE_Extract.inc from the current ADE sources (block list: Blocks.psd1).
REM ================================================================================================

powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0..\Common\ExtractAdeCode.ps1" -BlockFile "%~dp0Blocks.psd1" -OutFile "%~dp0ADE_Extract.inc"
if errorlevel 1 (
  echo ExtractAdeCode.ps1 could not extract the ADE code under test.
  echo ExtractAdeCode.ps1 could not extract the ADE code under test.>> Make.log
  exit /b 1
)
exit /b 0
