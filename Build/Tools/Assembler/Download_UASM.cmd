@echo off
REM ============================================================================
REM Download_UASM.cmd - Automatic UASM Assembler Download and Installation
REM ============================================================================
REM
REM This script downloads the newest UASM binaries (32-bit and 64-bit) and
REM installs them as UASM32.exe and UASM64.exe.
REM
REM The available versions are collected at run time and shown as a list:
REM   1. https://www.terraspace.co.uk/uasm.html is scanned for
REM      uasm<ver>_x86.zip / uasm<ver>_x64.zip package pairs.
REM   2. GitHub releases of Terraspace/UASM that have x86 and x64 .zip
REM      packages are added to the list.
REM   The newest version is listed first; pressing Enter selects it.
REM   If no list can be downloaded, you are asked to type a version number
REM   (default: UASM_FALLBACK_VERSION below).
REM
REM It uses PowerShell (available on Windows 7+) for downloading and extracting.
REM
REM Usage:
REM   Run this script from anywhere; it installs into its own folder.
REM     Download_UASM.cmd          choose a version from a list
REM     Download_UASM.cmd 257      download version 2.57 without asking
REM   UASM32.exe and UASM64.exe are installed into the folder that holds
REM   this script, together with versioned
REM   copies such as uasm32_2.60.exe and uasm64_2.60.exe
REM
REM Package URL pattern on terraspace.co.uk:
REM   https://www.terraspace.co.uk/uasm<ver>_x86.zip
REM   https://www.terraspace.co.uk/uasm<ver>_x64.zip
REM
REM ============================================================================

setlocal EnableExtensions

set "UASM_FALLBACK_VERSION=260"
set "UASM_BASE_URL=https://www.terraspace.co.uk"
set "UASM_GITHUB_REPO=Terraspace/UASM"
set "UASM_REQUESTED=%~1"
set "TARGET_DIR=%~dp0"
if "%TARGET_DIR:~-1%"=="\" set "TARGET_DIR=%TARGET_DIR:~0,-1%"
set "TEMP_DIR=%TARGET_DIR%\_uasm_temp"
set "UASM_INFO=%TEMP_DIR%\uasm_info.txt"
set "UASM_SELF=%~f0"
set "UASM_X86_ZIP=uasm_x86.zip"
set "UASM_X64_ZIP=uasm_x64.zip"

echo ============================================================================
echo  UASM Assembler Downloader
echo  Source:  %UASM_BASE_URL% / github.com/%UASM_GITHUB_REPO%
echo  Target:  %TARGET_DIR%
echo ============================================================================
echo.

REM --- Check if PowerShell is available ---
where powershell >nul 2>&1
if errorlevel 1 (
  echo ERROR: PowerShell is required but not found on this system.
  exit /b 1
)

REM --- Create temp directory ---
if exist "%TEMP_DIR%" rmdir /s /q "%TEMP_DIR%"
mkdir "%TEMP_DIR%"

REM --- Choose the version (PowerShell code at the end of this file) ---
if defined UASM_REQUESTED (
  echo Requested version: %UASM_REQUESTED%
) else (
  echo Looking for available UASM versions...
)
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$t = [IO.File]::ReadAllText($env:UASM_SELF); $i = $t.LastIndexOf('#UASM_PS_' + 'BEGIN'); Invoke-Expression $t.Substring($i)"

set "UASM_VERSION="
set "UASM_X86_URL="
set "UASM_X64_URL="
set "UASM_SOURCE="
if exist "%UASM_INFO%" (
  for /f "usebackq tokens=1,* delims==" %%a in ("%UASM_INFO%") do set "%%a=%%b"
)
if not defined UASM_VERSION (
  echo No version selected. Nothing was changed.
  goto :cleanup_error
)
set "UASM_DOTVER=%UASM_VERSION:~0,1%.%UASM_VERSION:~1%"
echo   Version %UASM_DOTVER% (%UASM_SOURCE%)
echo.

REM --- Download 32-bit package ---
echo Downloading %UASM_X86_URL%...
call :download "%UASM_X86_URL%" "%TEMP_DIR%\%UASM_X86_ZIP%"
if errorlevel 1 goto :cleanup_error

REM --- Download 64-bit package ---
echo Downloading %UASM_X64_URL%...
call :download "%UASM_X64_URL%" "%TEMP_DIR%\%UASM_X64_ZIP%"
if errorlevel 1 goto :cleanup_error

REM --- Extract 32-bit package ---
echo Extracting %UASM_X86_ZIP%...
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "Expand-Archive -Path '%TEMP_DIR%\%UASM_X86_ZIP%' -DestinationPath '%TEMP_DIR%\x86' -Force"
if errorlevel 1 (
  echo ERROR: Failed to extract %UASM_X86_ZIP%
  goto :cleanup_error
)

REM --- Extract 64-bit package ---
echo Extracting %UASM_X64_ZIP%...
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "Expand-Archive -Path '%TEMP_DIR%\%UASM_X64_ZIP%' -DestinationPath '%TEMP_DIR%\x64' -Force"
if errorlevel 1 (
  echo ERROR: Failed to extract %UASM_X64_ZIP%
  goto :cleanup_error
)

REM --- Find and copy UASM executables ---
echo.
echo Installing UASM binaries to: %TARGET_DIR%

REM Search for UASM32.exe (might be in a subfolder or named differently).
REM "for /r" with plain names yields a path for every folder, so each
REM candidate is checked with "if exist" before it is copied.
set "FOUND_32="
for /r "%TEMP_DIR%\x86" %%f in (UASM32.exe UASM.exe) do (
  if not defined FOUND_32 if exist "%%f" (
    copy /y "%%f" "%TARGET_DIR%\UASM32.exe" >nul && (
      set "FOUND_32=1"
      echo   UASM32.exe installed from %%f
    )
  )
)
if not defined FOUND_32 (
  echo WARNING: Could not find UASM32.exe in the x86 package.
  echo          You may need to manually copy it from: %TEMP_DIR%\x86
)

REM Search for UASM64.exe
set "FOUND_64="
for /r "%TEMP_DIR%\x64" %%f in (UASM64.exe UASM.exe) do (
  if not defined FOUND_64 if exist "%%f" (
    copy /y "%%f" "%TARGET_DIR%\UASM64.exe" >nul && (
      set "FOUND_64=1"
      echo   UASM64.exe installed from %%f
    )
  )
)
if not defined FOUND_64 (
  echo WARNING: Could not find UASM64.exe in the x64 package.
  echo          You may need to manually copy it from: %TEMP_DIR%\x64
)

REM --- Keep versioned copies, e.g. uasm32_2.60.exe and uasm64_2.60.exe ---
if defined FOUND_32 (
  copy /y "%TARGET_DIR%\UASM32.exe" "%TARGET_DIR%\uasm32_%UASM_DOTVER%.exe" >nul && echo   uasm32_%UASM_DOTVER%.exe saved
)
if defined FOUND_64 (
  copy /y "%TARGET_DIR%\UASM64.exe" "%TARGET_DIR%\uasm64_%UASM_DOTVER%.exe" >nul && echo   uasm64_%UASM_DOTVER%.exe saved
)

if not defined FOUND_32 goto :incomplete
if not defined FOUND_64 goto :incomplete

REM --- Cleanup ---
echo.
echo Cleaning up temporary files...
rmdir /s /q "%TEMP_DIR%"

echo.
echo ============================================================================
echo  SUCCESS: UASM %UASM_DOTVER% installed successfully.
echo  Location: %TARGET_DIR%
echo ============================================================================
exit /b 0

:incomplete
echo.
echo WARNING: Not all binaries were installed. Check the output above.
echo          The downloaded files were kept in: %TEMP_DIR%
exit /b 1

:cleanup_error
echo.
echo Cleaning up after error...
if exist "%TEMP_DIR%" rmdir /s /q "%TEMP_DIR%"
exit /b 1

REM --- :download <url> <file> -------------------------------------------------
:download
if exist "%~2" del /q "%~2"
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$ProgressPreference = 'SilentlyContinue'; [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12; try { Invoke-WebRequest -UseBasicParsing -Uri '%~1' -OutFile '%~2' } catch { Write-Host ('  ' + $_.Exception.Message); exit 1 }"
if errorlevel 1 goto :download_failed
if not exist "%~2" goto :download_failed
echo   OK.
exit /b 0
:download_failed
echo ERROR: Failed to download %~1
exit /b 1

REM ============================================================================
REM Everything below the marker is PowerShell code. It is never run by cmd.exe;
REM the version step above reads it from this file and runs it.
REM It writes UASM_VERSION, UASM_X86_URL, UASM_X64_URL and UASM_SOURCE to
REM %UASM_INFO%.
REM ============================================================================
#UASM_PS_BEGIN
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$base = $env:UASM_BASE_URL.TrimEnd('/')
$page = "$base/uasm.html"

function Find-Href([string]$html, [string]$file) {
  $m = [regex]::Match($html, '(?i)href\s*=\s*["'']?([^"''\s>]*' + [regex]::Escape($file) + ')')
  if ($m.Success) { return (New-Object Uri ([Uri]$page), $m.Groups[1].Value).AbsoluteUri }
  return "$base/$file"
}

function Save-Choice($c) {
  [IO.File]::WriteAllLines($env:UASM_INFO, @(
    "UASM_VERSION=$($c.Ver)", "UASM_X86_URL=$($c.X86)", "UASM_X64_URL=$($c.X64)", "UASM_SOURCE=$($c.Src)"))
}

function Site-Entry([string]$v, [string]$src) {
  [pscustomobject]@{ Ver = $v; X86 = "$base/uasm${v}_x86.zip"; X64 = "$base/uasm${v}_x64.zip"; Src = $src }
}

# A version given on the command line skips the menu
if ($env:UASM_REQUESTED) {
  Save-Choice (Site-Entry ($env:UASM_REQUESTED -replace '[^\d]', '') 'requested')
  exit 0
}

# Collect the available versions; key = version number without the dot (e.g. 260)
$list = @{}

# 1. terraspace.co.uk download page
try {
  $html = (Invoke-WebRequest -UseBasicParsing -Uri $page).Content
  $vers = [regex]::Matches($html, '(?i)uasm(\d{3,4})_x64\.zip') |
          ForEach-Object { $_.Groups[1].Value } | Sort-Object -Unique
  foreach ($v in $vers) {
    if ($html -match "(?i)uasm${v}_x86\.zip") {
      $list[$v] = [pscustomobject]@{ Ver = $v; Src = 'terraspace.co.uk'
        X86 = Find-Href $html "uasm${v}_x86.zip"; X64 = Find-Href $html "uasm${v}_x64.zip" }
    }
  }
} catch { Write-Host "  terraspace.co.uk check failed: $($_.Exception.Message)" }

# 2. GitHub releases that have both an x86 and an x64 .zip package
try {
  $rels = Invoke-RestMethod -Uri "https://api.github.com/repos/$($env:UASM_GITHUB_REPO)/releases?per_page=30" -Headers @{ 'User-Agent' = 'Download_UASM'; 'Accept' = 'application/vnd.github+json' }
  foreach ($rel in $rels) {
    if ($rel.draft) { continue }
    $m = [regex]::Match($rel.tag_name, '(\d+)\.(\d+)')
    if (-not $m.Success) { continue }
    $v = $m.Groups[1].Value + $m.Groups[2].Value.PadRight(2, '0')
    if ($list.ContainsKey($v)) { continue }
    $zips = @($rel.assets | Where-Object { $_.name -match '(?i)\.zip$' })
    $g64 = $zips | Where-Object { $_.name -match '(?i)(x64|win64|amd64)' } | Select-Object -First 1
    $g86 = $zips | Where-Object { $_.name -match '(?i)(x86|win32|i386)' } | Select-Object -First 1
    if ($g64 -and $g86) {
      $src = "GitHub release $($rel.tag_name)"; if ($rel.prerelease) { $src += ', pre-release' }
      $list[$v] = [pscustomobject]@{ Ver = $v; X86 = $g86.browser_download_url; X64 = $g64.browser_download_url; Src = $src }
    }
  }
} catch { Write-Host "  GitHub release check failed: $($_.Exception.Message)" }

$items = @($list.Values | Sort-Object { [int]$_.Ver } -Descending)

if ($items.Count -eq 0) {
  Write-Host ''
  Write-Host '  No version list could be downloaded.'
  $v = Read-Host "  Type a version number to try, e.g. $($env:UASM_FALLBACK_VERSION) for $($env:UASM_FALLBACK_VERSION.Substring(0,1)).$($env:UASM_FALLBACK_VERSION.Substring(1)) (Enter = $($env:UASM_FALLBACK_VERSION), Q = quit)"
  if ($v -match '^\s*[qQ]') { exit 1 }
  $v = $v -replace '[^\d]', ''
  if (-not $v) { $v = $env:UASM_FALLBACK_VERSION }
  Save-Choice (Site-Entry $v 'typed in')
  exit 0
}

Write-Host ''
Write-Host '  Available UASM versions:'
for ($i = 0; $i -lt $items.Count; $i++) {
  $it = $items[$i]
  $tag = if ($i -eq 0) { '  (newest)' } else { '' }
  Write-Host ('   {0,2}) {1}.{2}   [{3}]{4}' -f ($i + 1), $it.Ver.Substring(0, 1), $it.Ver.Substring(1), $it.Src, $tag)
}
Write-Host ''
while ($true) {
  $a = Read-Host "  Choose 1-$($items.Count) (Enter = 1, Q = quit)"
  if ($a -match '^\s*[qQ]') { exit 1 }
  if (-not $a.Trim()) { $n = 1 } elseif ($a.Trim() -match '^\d+$') { $n = [int]$a.Trim() } else { $n = 0 }
  if ($n -ge 1 -and $n -le $items.Count) { break }
  Write-Host '  Invalid choice.'
}
Save-Choice $items[$n - 1]
exit 0
