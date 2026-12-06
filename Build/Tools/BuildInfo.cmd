@echo off
REM Usage: BuildInfo InfoFile Token=Value ...
REM Increments, decrements, sets or replaces a token value declared in the InfoFile.
REM Tokens that are not found in the info file are added to the end of the file.
REM Declarations have to follow this syntax:
REM   Token textequ <Value>
REM   Token equ     Value
REM   Token =       Value
REM Values:
REM   +          increments the value (a new token starts with 0)
REM   -          decrements the value (a new token starts with 0)
REM   "Text"     sets a textequ value to <Text>
REM   Value      sets the value
REM A trailing comment of a changed declaration is kept.
REM The file is processed byte for byte by the PowerShell code at the end of this file
REM and replaced only when it was processed completely.

setlocal ENABLEEXTENSIONS DISABLEDELAYEDEXPANSION

echo BuildInfo is processing %1 ...
if defined LogFile echo BuildInfo is processing %1 ...>> "%LogFile%"

if not "%~1" == "" goto :HaveFile
echo BuildInfo error: missing file argument
exit /b 1

:HaveFile
set "BI_SRC=%~f1"
set "BI_SELF=%~f0"
set BI_COUNT=0
shift /1

REM Each Token=Value pair arrives as two arguments, because cmd splits at "=".
:NextArg
if "%~1" == "" goto :Process
set BI_T%BI_COUNT%=%~1
set BI_V%BI_COUNT%=%2
set /a BI_COUNT+=1
shift /1
shift /1
goto :NextArg

:Process
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$t = [IO.File]::ReadAllText($env:BI_SELF); $i = $t.LastIndexOf('#BI_PS_' + 'BEGIN'); Invoke-Expression $t.Substring($i)"
if not errorlevel 1 exit /b 0
echo BuildInfo failed processing "%BI_SRC%" ...
if defined LogFile echo BuildInfo failed processing "%BI_SRC%" ...>> "%LogFile%"
exit /b 1

REM ============================================================================
REM Everything below the marker is PowerShell code. It is never run by cmd.exe.
REM ============================================================================
#BI_PS_BEGIN
$ErrorActionPreference = 'Stop'
try {
  $enc = [Text.Encoding]::GetEncoding(28591)                    #Byte for byte, keeps any code page
  $src = $env:BI_SRC
  if (-not [IO.File]::Exists($src)) { Write-Host "  File not found: $src"; exit 1 }
  $text = [IO.File]::ReadAllText($src, $enc)
  if ($text.Length -eq 0) { Write-Host "  File is empty: $src"; exit 1 }
  $lines = [regex]::Split($text, '\r\n|\n')
  if ($lines[-1] -eq '') { $lines = $lines[0..($lines.Count - 2)] }

  #Token -> Value; a token is removed when its first declaration is found
  $todo = [Collections.Generic.Dictionary[string, string]]::new()                 #Case sensitive
  $order = [Collections.Generic.List[string]]::new()
  for ($k = 0; $k -lt [int]$env:BI_COUNT; $k++) {
    $tok = [Environment]::GetEnvironmentVariable("BI_T$k")
    if (-not $todo.ContainsKey($tok)) { $order.Add($tok) }
    $todo[$tok] = [string][Environment]::GetEnvironmentVariable("BI_V$k")
  }

  function Format-Decl([string]$name, [string]$type, [string]$value) {
    #Name in column 1, type in column 31, value in column 41; at least one space between them
    if ($name.Length -lt 30) { $s = $name.PadRight(30) } else { $s = $name + ' ' }
    $s = $s + $type
    if ($s.Length -lt 40) { $s = $s.PadRight(40) } else { $s = $s + ' ' }
    return $s + $value
  }

  function Get-Text([string]$arg) {
    #"Text" -> <Text>
    if ($arg.Length -ge 2 -and $arg.EndsWith('"')) { return '<' + $arg.Substring(1, $arg.Length - 2) + '>' }
    return '<' + $arg.Substring(1) + '>'
  }

  function Split-Comment([string]$s) {
    #Splits at the first ';' that is not inside <...>, "..." or '...'
    $close = $null
    for ($p = 0; $p -lt $s.Length; $p++) {
      $c = $s[$p]
      if ($close) { if ($c -eq $close) { $close = $null } }
      elseif ($c -eq ';') { return @($s.Substring(0, $p).TrimEnd(), $s.Substring($p)) }
      elseif ($c -eq '<') { $close = '>' }
      elseif ($c -eq '"' -or $c -eq "'") { $close = $c }
    }
    return @($s.TrimEnd(), '')
  }

  function Get-NewValue([string]$old, [string]$arg) {
    $parts = Split-Comment $old
    $val = $parts[0]; $comment = $parts[1]
    if ($arg -eq '+' -or $arg -eq '-') {
      $n = 0
      if (-not [int64]::TryParse($val, [ref]$n)) { throw "'$val' is not a number" }
      if ($arg -eq '+') { $n++ } else { $n-- }
      $val = [string]$n
    } elseif ($arg.StartsWith('"')) {
      $val = Get-Text $arg
    } else {
      $val = $arg
    }
    if ($comment) { $val = $val + ' ' + $comment }
    return $val
  }

  $out = [System.Collections.Generic.List[string]]::new()
  $rx = [regex]::new('^\s*([^;\s]\S*)\s+(equ|textequ|=)(?:\s+(.*))?$')
  foreach ($line in $lines) {
    $m = $rx.Match($line)
    if (-not $m.Success) { $out.Add($line); continue }
    $name = $m.Groups[1].Value; $type = $m.Groups[2].Value; $value = $m.Groups[3].Value
    if ($todo.ContainsKey($name)) { $value = Get-NewValue $value $todo[$name]; [void]$todo.Remove($name) }
    #Inline version of Format-Decl, which is too slow to be called for every line
    if ($name.Length -lt 30) { $s = $name.PadRight(30) } else { $s = $name + ' ' }
    $s = $s + $type
    if ($s.Length -lt 40) { $s = $s.PadRight(40) } else { $s = $s + ' ' }
    $out.Add($s + $value)
  }

  if ($todo.Count -gt 0) {
    $out.Add('')
    foreach ($tok in $order) {
      if (-not $todo.ContainsKey($tok)) { continue }
      $v = $todo[$tok]
      if ($v.StartsWith('"')) { $out.Add((Format-Decl $tok 'textequ' (Get-Text $v))) }
      elseif ($v -eq '+' -or $v -eq '-') { $out.Add((Format-Decl $tok 'equ' '0')) }
      else { $out.Add((Format-Decl $tok 'equ' $v)) }
    }
  }

  #Write a temporary file next to the source, then replace the source in one step
  $tmp = $src + '.~bi'
  [IO.File]::WriteAllText($tmp, (($out -join "`r`n") + "`r`n"), $enc)
  [IO.File]::Replace($tmp, $src, [NullString]::Value)
  exit 0
} catch {
  Write-Host "  $($_.Exception.Message)"
  if ($tmp -and [IO.File]::Exists($tmp)) { [IO.File]::Delete($tmp) }
  exit 1
}
