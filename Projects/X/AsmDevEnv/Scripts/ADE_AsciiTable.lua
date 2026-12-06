-- Title: ADE_AsciiTable.lua
-- Purpose: Shows a window with the character table 00h..FFh (ASCII + ANSI Windows-1252).
--          Hover a cell to see Dec/Hex/Oct/Bin/Unicode, left click copies the character,
--          right click copies the hex value (e.g. 0A0h). Esc closes the window.
--          ADE has no window binding for Lua, so the window is a small PowerShell/WinForms
--          script written to %TEMP% and started detached. ADE is not blocked while it is open.
-- Author: G. Friedrich
-- Version 1.0, November 2026

local PS = [==[
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
[System.Windows.Forms.Application]::EnableVisualStyles()

$enc = [System.Text.Encoding]::GetEncoding(1252)
$ctl = 'NUL','SOH','STX','ETX','EOT','ENQ','ACK','BEL','BS','TAB','LF','VT','FF','CR','SO','SI',
       'DLE','DC1','DC2','DC3','DC4','NAK','SYN','ETB','CAN','EM','SUB','ESC','FS','GS','RS','US'
$undef = 129,141,143,144,157                       # Not defined in Windows-1252

function Get-Label([int]$n) {
  if ($n -lt 32)        { return $ctl[$n] }
  if ($n -eq 32)        { return 'SPC' }
  if ($n -eq 127)       { return 'DEL' }
  if ($n -eq 160)       { return 'NBSP' }
  if ($n -eq 173)       { return 'SHY' }
  if ($undef -contains $n) { return '--' }
  return $enc.GetString([byte[]]@($n))
}

function Get-Hex([int]$n) {
  $t = '{0:X2}h' -f $n
  if ($t[0] -match '[A-F]') { $t = '0' + $t }      # MASM notation
  return $t
}

function Get-Info([int]$n) {
  $u = [int][char]($enc.GetString([byte[]]@($n)))
  $t = 'Dec {0}   Hex {1}   Oct {2}   Bin {3}' -f $n, (Get-Hex $n), [Convert]::ToString($n, 8),
       [Convert]::ToString($n, 2).PadLeft(8, '0')
  if ($undef -contains $n) { return $t + "`nnot defined in Windows-1252" }
  return $t + ("`nU+{0:X4}   {1}" -f $u, $labels[$n])
}

$labels = foreach ($i in 0..255) { Get-Label $i }

# Geometry (scaled to the screen DPI)
$gfx = [System.Drawing.Graphics]::FromHwnd([IntPtr]::Zero)
$s = $gfx.DpiX / 96
$gfx.Dispose()
$hw  = [int](44 * $s)                              # Header column width
$hh  = [int](44 * $s)                              # Header row height
$cw  = [int](44 * $s)                              # Cell width
$chh = [int](36 * $s)                              # Cell height

# Colors, fonts
$brCorner = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(200, 245, 200))
$brHead   = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(192, 232, 232))
$brOrange = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255, 200, 0))
$brGreen  = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(200, 245, 200))
$brText   = [System.Drawing.Brushes]::Black
$brGray   = [System.Drawing.Brushes]::Gray
$penGrid  = New-Object System.Drawing.Pen ([System.Drawing.Color]::Black), 1
$penHot   = New-Object System.Drawing.Pen ([System.Drawing.Color]::FromArgb(0, 90, 200)), ([Math]::Max(2, [int](3 * $s)))
$bold     = [System.Drawing.FontStyle]::Bold
$px       = [System.Drawing.GraphicsUnit]::Pixel
$fHead    = New-Object System.Drawing.Font 'Courier New', ([single](26 * $s)), $bold, $px
$fChar    = New-Object System.Drawing.Font 'Courier New', ([single](20 * $s)), $bold, $px
$fName    = New-Object System.Drawing.Font 'Courier New', ([single](12 * $s)), $bold, $px
$sf = New-Object System.Drawing.StringFormat
$sf.Alignment     = [System.Drawing.StringAlignment]::Center
$sf.LineAlignment = [System.Drawing.StringAlignment]::Center

$script:hot = -1
$title = 'ASCII / ANSI 1252   -   Esc to exit'

# Form
$form = New-Object System.Windows.Forms.Form
$form.Text            = $title
$form.ClientSize      = New-Object System.Drawing.Size(($hw + 16 * $cw + 1), ($hh + 16 * $chh + 1))
$form.FormBorderStyle = [System.Windows.Forms.FormBorderStyle]::FixedSingle
$form.MaximizeBox     = $false
$form.StartPosition   = [System.Windows.Forms.FormStartPosition]::CenterScreen
$form.KeyPreview      = $true
$form.BackColor       = [System.Drawing.Color]::White
$form.GetType().GetProperty('DoubleBuffered', [Reflection.BindingFlags]'NonPublic,Instance').SetValue($form, $true, $null)

$tip = New-Object System.Windows.Forms.ToolTip
$tip.InitialDelay = 300
$tip.AutoPopDelay = 10000

function Get-Cell([int]$x, [int]$y) {
  if ($x -lt $hw -or $y -lt $hh) { return -1 }
  $c = [Math]::Floor(($x - $hw) / $cw)
  $r = [Math]::Floor(($y - $hh) / $chh)
  if ($c -gt 15 -or $r -gt 15) { return -1 }
  return [int]($r * 16 + $c)
}

$form.add_Paint({
  param($sender, $e)
  $g = $e.Graphics
  $g.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::ClearTypeGridFit
  $g.FillRectangle($brCorner, 0, 0, $hw, $hh)
  for ($i = 0; $i -lt 16; $i++) {
    $d = '{0:X}' -f $i
    $x = $hw + $i * $cw
    $g.FillRectangle($brHead, $x, 0, $cw, $hh)
    $g.DrawString($d, $fHead, $brText, (New-Object System.Drawing.RectangleF($x, 0, $cw, $hh)), $sf)
    $y = $hh + $i * $chh
    $g.FillRectangle($brHead, 0, $y, $hw, $chh)
    $g.DrawString($d, $fHead, $brText, (New-Object System.Drawing.RectangleF(0, $y, $hw, $chh)), $sf)
  }
  for ($r = 0; $r -lt 16; $r++) {
    for ($c = 0; $c -lt 16; $c++) {
      $n = $r * 16 + $c
      $x = $hw + $c * $cw
      $y = $hh + $r * $chh
      if ($c % 2 -eq 0) { $br = $brOrange } else { $br = $brGreen }
      $g.FillRectangle($br, $x, $y, $cw, $chh)
      $t = $labels[$n]
      if ($t.Length -gt 1) { $f = $fName } else { $f = $fChar }
      if ($t -eq '--') { $tb = $brGray } else { $tb = $brText }
      $g.DrawString($t, $f, $tb, (New-Object System.Drawing.RectangleF($x, $y, $cw, $chh)), $sf)
    }
  }
  for ($i = 0; $i -le 16; $i++) {
    $x = $hw + $i * $cw
    $y = $hh + $i * $chh
    $g.DrawLine($penGrid, $x, 0, $x, $hh + 16 * $chh)
    $g.DrawLine($penGrid, 0, $y, $hw + 16 * $cw, $y)
  }
  $g.DrawLine($penGrid, 0, 0, 0, $hh + 16 * $chh)
  $g.DrawLine($penGrid, 0, 0, $hw + 16 * $cw, 0)
  if ($script:hot -ge 0) {
    $x = $hw + ($script:hot % 16) * $cw
    $y = $hh + [Math]::Floor($script:hot / 16) * $chh
    $g.DrawRectangle($penHot, $x + 1, $y + 1, $cw - 2, $chh - 2)
  }
})

$form.add_MouseMove({
  param($sender, $e)
  $n = Get-Cell $e.X $e.Y
  if ($n -ne $script:hot) {
    $script:hot = $n
    $form.Invalidate()
    if ($n -ge 0) { $tip.SetToolTip($form, (Get-Info $n)) } else { $tip.SetToolTip($form, '') }
  }
})

$form.add_MouseLeave({
  $script:hot = -1
  $form.Invalidate()
})

$form.add_MouseClick({
  param($sender, $e)
  $n = Get-Cell $e.X $e.Y
  if ($n -lt 0) { return }
  if ($e.Button -eq [System.Windows.Forms.MouseButtons]::Right -or $n -le 32 -or $n -eq 127 -or $undef -contains $n) {
    $t = Get-Hex $n
  } else {
    $t = $enc.GetString([byte[]]@($n))
  }
  [System.Windows.Forms.Clipboard]::SetText($t)
  $form.Text = 'Copied: ' + $t + '   -   Esc to exit'
})

$form.add_KeyDown({
  param($sender, $e)
  if ($e.KeyCode -eq [System.Windows.Forms.Keys]::Escape) { $form.Close() }
})

[System.Windows.Forms.Application]::Run($form)
]==]

local sTemp = os.getenv("TEMP") or os.getenv("TMP") or "."
local sFile = sTemp .. "\\ADE_AsciiTable.ps1"

local hFile = io.open(sFile, "wb")
if hFile == nil then
  Application.MsgBox("Can not write " .. sFile, "ASCII table", 16)
  return
end
hFile:write((PS:gsub("\r?\n", "\r\n")))
hFile:close()

-- "start /B" returns at once, so the window runs independently of ADE. /B: no new console window
-- (PowerShell uses the hidden console of RunCommand), so no black window flashes up
local dExit, sOutput = Application.RunCommand('start "" /B powershell.exe -NoProfile -STA -ExecutionPolicy Bypass -WindowStyle Hidden -File "' .. sFile .. '" >nul 2>&1')
if dExit ~= 0 then
  Application.MsgBox("PowerShell could not be started.\r\n" .. (sOutput or ""), "ASCII table", 16)
end
