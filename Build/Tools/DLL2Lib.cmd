@echo off
REM Usage: DLL2Lib 32|64 [Path\]some-file.dll
REM Generates some-file.lib from some-file.dll, making an intermediate
REM some-file.def from the results of link /dump /exports some-file.dll.
REM The .def and .lib files are written next to the DLL.
REM Exports forwarded to other DLLs are included, exports without a name ([NONAME]) are skipped,
REM and the COM entry points (DllGetClassObject etc.) are marked PRIVATE without ordinal as the linker expects.
REM Note: a 32-bit import library made this way uses the undecorated names of the DLL.
REM       It fits cdecl functions; stdcall functions (_Name@n) need a .def file with decorated names.
REM Script inspired by http://stackoverflow.com/questions/9946322/how-to-generate-an-import-library-lib-file-from-a-dll

setlocal ENABLEEXTENSIONS DISABLEDELAYEDEXPANSION

if "%~1" == "32" (set "D2L_MACHINE=x86") else if "%~1" == "64" (set "D2L_MACHINE=x64") else goto :Usage
if "%~2" == "" goto :Usage
if not exist "%~2" (
  echo DLL2Lib error: "%~2" not found
  exit /b 1
)

call "%OBJASM_PATH%\Build\OA_SET.cmd"
if errorlevel 1 exit /b 1

set "D2L_DLL=%~f2"
set "D2L_NAME=%~n2"
set "D2L_EXP=%~dpn2-exports.txt"
set "D2L_DEF=%~dpn2.def"
set "D2L_LIB=%~dpn2.lib"

%Linker64% /dump /exports "%D2L_DLL%" > "%D2L_EXP%"
if errorlevel 1 (
  echo DLL2Lib error: the exports of "%D2L_DLL%" could not be read
  goto :Failed
)

REM The name column starts below "name" in the header line "ordinal hint RVA      name"
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$ErrorActionPreference = 'Stop'; $col = -1; $out = @(('LIBRARY ' + $env:D2L_NAME), 'EXPORTS'); $private = 'DllCanUnloadNow','DllGetClassObject','DllRegisterServer','DllUnregisterServer','DllInstall','DllGetActivationFactory'; foreach ($l in [IO.File]::ReadAllLines($env:D2L_EXP)) { if ($col -lt 0) { if ($l -match '^\s+ordinal\s+hint\s+RVA\s+name') { $col = $l.IndexOf('name') }; continue }; if ($l -match '^\s*Summary') { break }; if ($l -notmatch '^\s+(\d+)\s' -or $l.Length -le $col) { continue }; $ord = $matches[1]; $name = $l.Substring($col).Trim().Split(' ')[0]; if (-not $name -or $name.StartsWith('[')) { continue }; if ($private -contains $name) { $e = $name + ' PRIVATE' } else { $e = $name + ' @' + $ord }; $out += $e }; if ($col -lt 0) { Write-Host 'DLL2Lib error: no export table found'; exit 1 }; [IO.File]::WriteAllLines($env:D2L_DEF, $out); Write-Host ('  ' + ($out.Count - 2) + ' exports written to ' + $env:D2L_DEF)"
if errorlevel 1 goto :Failed

%LibraryCompiler% /nologo /def:"%D2L_DEF%" /out:"%D2L_LIB%" /machine:%D2L_MACHINE%
if errorlevel 1 goto :Failed

del "%D2L_EXP%"
exit /b 0

:Failed
if exist "%D2L_EXP%" del "%D2L_EXP%"
exit /b 1

:Usage
echo Usage: DLL2Lib 32^|64 [Path\]some-file.dll
exit /b 1
