@echo off
REM Usage: RunParallel Script1.cmd Script2.cmd ...
REM Runs each script in its own window with the argument NOPAUSE and waits until
REM all of them are finished. Returns 1 if at least one script failed.
REM The scripts are started with "call", so that the error level they leave behind
REM is returned even when they do not end with "exit /b".

setlocal ENABLEEXTENSIONS DISABLEDELAYEDEXPANSION
set "RUN_LIST="

:NextScript
if "%~1" == "" goto :Run
set "RUN_LIST=%RUN_LIST%%~f1|"
shift
goto :NextScript

:Run
if not defined RUN_LIST (
  echo RunParallel error: no script given
  exit /b 1
)
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$q = [string][char]34; $p = @($env:RUN_LIST.Split('|') | Where-Object { $_ } | ForEach-Object { $x = Start-Process cmd.exe -PassThru -ArgumentList ('/c ' + $q + 'title ' + [IO.Path]::GetFileNameWithoutExtension($_) + [char]38 + 'call ' + $q + $_ + $q + ' NOPAUSE' + $q); $null = $x.Handle; $x }); $p | Wait-Process; if ($p | Where-Object { $_.ExitCode -ne 0 }) { exit 1 }"
if errorlevel 1 exit /b 1
exit /b 0
