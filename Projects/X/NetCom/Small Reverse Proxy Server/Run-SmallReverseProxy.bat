@echo off
setlocal

REM ===== Path to the PowerShell script (NO quotes here) =====
set SCRIPT_PATH=C:\Users\FRGE\OneDrive - V-ZUG AG\_MySoftware_\ObjAsm\Projects\X\NetCom\Small Reverse Proxy Server\OneFile.ps1

REM Detect PowerShell (prefer pwsh if available, otherwise powershell)
where pwsh >nul 2>&1
if %ERRORLEVEL% EQU 0 (
  set PS=pwsh
) else (
  set PS=powershell
)

REM If the file is marked as downloaded from the internet, unblock it (use -LiteralPath and proper quoting)
%PS% -NoLogo -NoProfile -Command "$p=[IO.Path]::GetFullPath('%SCRIPT_PATH%'); if (Test-Path -LiteralPath $p) { try { Unblock-File -LiteralPath $p -ErrorAction SilentlyContinue } catch {} }"

REM Run the script with ExecutionPolicy Bypass (quote the -File argument)
%PS% -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT_PATH%"

set EXITCODE=%ERRORLEVEL%

echo.
echo Script finished with exit code %EXITCODE%.
endlocal
exit /b %EXITCODE%
