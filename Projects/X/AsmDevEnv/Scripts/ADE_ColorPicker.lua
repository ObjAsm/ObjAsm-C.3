-- Title: ADE_ColorPicker.lua
-- Purpose: Professional color selection tool.
--          - Saturation/value field with a hue bar, R G B and H S V fields, hex input
--          - Screen color picker with a live magnifier: drag "Pick" over the screen and release,
--            or press F2 anywhere while the tool has the focus. Esc cancels the pick.
--          - New/old preview (click "Old" to go back), 16 standard and 16 recent colors
--          - Copy formats: #RRGGBB, RGB(r, g, b), COLORREF and RGBQUAD in MASM notation,
--            ADE.ini (RRR:GGG:BBB), HSL and floats. Double click a format or use its button.
--          If a color is selected in the active editor, it is the start color. Recognized:
--            #1E90FF, 1E90FF, 0FF901Eh (COLORREF), 0x00FF901E, 030:144:255, RGB(30,144,255), 30,144,255
--          ADE has no window binding for Lua, so the tool is a PowerShell/WinForms script written to
--          %TEMP% and started detached. ADE is not blocked while it is open. Recent colors are kept in
--          %APPDATA%\ADE_ColorPicker.txt.
-- Author: G. Friedrich
-- Version 1.0, November 2026

local PS = [==[
param([int]$R = -1, [int]$G = -1, [int]$B = -1)

Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type -TypeDefinition 'using System.Runtime.InteropServices; public static class AdeCpDpi { [DllImport("user32.dll")] public static extern bool SetProcessDPIAware(); }'
[void][AdeCpDpi]::SetProcessDPIAware()                 # Real screen pixels for the picker
[System.Windows.Forms.Application]::EnableVisualStyles()

$gfx = [System.Drawing.Graphics]::FromHwnd([IntPtr]::Zero)
$k = $gfx.DpiX / 96
$gfx.Dispose()
function S([double]$v) { [int][Math]::Round($v * $k) }
$inv = [Globalization.CultureInfo]::InvariantCulture

# ---------------------------------------------------------------------------------------------------
# Color math
function HsvToRgb([double]$h, [double]$s, [double]$v) {
  $h = (($h % 360) + 360) % 360
  $c = $v * $s
  $x = $c * (1 - [Math]::Abs((($h / 60) % 2) - 1))
  $m = $v - $c
  switch ([int][Math]::Floor($h / 60)) {
    0       { $r = $c; $g = $x; $b = 0 }
    1       { $r = $x; $g = $c; $b = 0 }
    2       { $r = 0;  $g = $c; $b = $x }
    3       { $r = 0;  $g = $x; $b = $c }
    4       { $r = $x; $g = 0;  $b = $c }
    default { $r = $c; $g = 0;  $b = $x }
  }
  return ,@([int][Math]::Round(($r + $m) * 255), [int][Math]::Round(($g + $m) * 255), [int][Math]::Round(($b + $m) * 255))
}

function RgbToHsv([int]$r, [int]$g, [int]$b) {
  $rf = $r / 255; $gf = $g / 255; $bf = $b / 255
  $max = [Math]::Max($rf, [Math]::Max($gf, $bf))
  $min = [Math]::Min($rf, [Math]::Min($gf, $bf))
  $d = $max - $min
  $h = 0.0
  if ($d -gt 0) {
    if ($max -eq $rf)     { $h = 60 * ((($gf - $bf) / $d) % 6) }
    elseif ($max -eq $gf) { $h = 60 * ((($bf - $rf) / $d) + 2) }
    else                  { $h = 60 * ((($rf - $gf) / $d) + 4) }
  }
  if ($h -lt 0) { $h += 360 }
  if ($max -gt 0) { $s = $d / $max } else { $s = 0.0 }
  return ,@($h, $s, $max)
}

function RgbToHsl([int]$r, [int]$g, [int]$b) {
  $rf = $r / 255; $gf = $g / 255; $bf = $b / 255
  $max = [Math]::Max($rf, [Math]::Max($gf, $bf))
  $min = [Math]::Min($rf, [Math]::Min($gf, $bf))
  $l = ($max + $min) / 2
  $d = $max - $min
  if ($d -eq 0) { $s = 0.0 } else { $s = $d / (1 - [Math]::Abs(2 * $l - 1)) }
  $hsv = RgbToHsv $r $g $b
  return ,@($hsv[0], $s, $l)
}

function MasmHex([int]$v) {                             # 0FF901Eh: leading digit for MASM
  $t = '{0:X6}h' -f $v
  if ($t[0] -match '[A-F]') { $t = '0' + $t }
  return $t
}

# ---------------------------------------------------------------------------------------------------
# State
$script:H = 0.0; $script:Sat = 0.0; $script:Val = 0.0
$script:Rv = 0; $script:Gv = 0; $script:Bv = 0
$script:busy = $false
$script:picking = $false
$script:prePick = $null
$script:hover = [System.Drawing.Color]::Black
$recentFile = Join-Path $env:APPDATA 'ADE_ColorPicker.txt'
$script:recent = New-Object System.Collections.ArrayList
if (Test-Path $recentFile) {
  foreach ($l in Get-Content $recentFile) {
    if ($l -match '^[0-9A-Fa-f]{6}$' -and $script:recent.Count -lt 16) { [void]$script:recent.Add($l.ToUpper()) }
  }
}

# ---------------------------------------------------------------------------------------------------
# Form
$form = New-Object System.Windows.Forms.Form
$form.Text = 'ADE Color Picker   -   F2 picks the color under the mouse, Esc closes'
$form.Font = New-Object System.Drawing.Font('Segoe UI', 9)
$form.AutoScaleMode = [System.Windows.Forms.AutoScaleMode]::None
$form.ClientSize = New-Object System.Drawing.Size((S 592), (S 532))
$form.FormBorderStyle = [System.Windows.Forms.FormBorderStyle]::FixedSingle
$form.MaximizeBox = $false
$form.StartPosition = [System.Windows.Forms.FormStartPosition]::CenterScreen
$form.KeyPreview = $true
$form.TopMost = $true

$tip = New-Object System.Windows.Forms.ToolTip

function DB($c) {
  $c.GetType().GetProperty('DoubleBuffered', [Reflection.BindingFlags]'NonPublic,Instance').SetValue($c, $true, $null)
}
function Ctl([string]$type, $x, $y, $w, $h, [string]$text) {
  $c = New-Object "System.Windows.Forms.$type"
  $c.Location = New-Object System.Drawing.Point((S $x), (S $y))
  $c.Size = New-Object System.Drawing.Size((S $w), (S $h))
  if ($text) { $c.Text = $text }
  $form.Controls.Add($c)
  return $c
}

# Saturation/value field and hue bar
$sv = Ctl 'Panel' 12 12 256 256
$sv.Cursor = [System.Windows.Forms.Cursors]::Cross
DB $sv
$hue = Ctl 'Panel' 276 12 24 256
$hue.Cursor = [System.Windows.Forms.Cursors]::Hand
DB $hue

# Preview: new (left) / old (right)
$preview = Ctl 'Panel' 316 12 150 60
DB $preview
$tip.SetToolTip($preview, 'Left: new color, right: old color (click to restore it)')

# Picker and magnifier
$pick = Ctl 'Button' 474 12 106 26 'Pick'
$tip.SetToolTip($pick, 'Press, drag over the screen and release to pick a color (Esc cancels). Or press F2.')
$mag = Ctl 'Panel' 478 42 99 99
DB $mag
$hoverLbl = Ctl 'Label' 470 144 118 18 ''
$hoverLbl.TextAlign = [System.Drawing.ContentAlignment]::MiddleCenter
$magBmp = New-Object System.Drawing.Bitmap 11, 11
$magG = [System.Drawing.Graphics]::FromImage($magBmp)
$magSize = New-Object System.Drawing.Size 11, 11

# R G B / H S V
function Nud($lbl, $x, $y, $max) {
  [void](Ctl 'Label' $x ($y + 3) 16 18 $lbl)
  $n = Ctl 'NumericUpDown' ($x + 16) $y 58 22
  $n.Maximum = $max
  $n.TextAlign = [System.Windows.Forms.HorizontalAlignment]::Right
  return $n
}
$nR = Nud 'R' 316 84 255
$nG = Nud 'G' 316 110 255
$nB = Nud 'B' 316 136 255
$nH = Nud 'H' 396 84 359
$nS = Nud 'S' 396 110 100
$nV = Nud 'V' 396 136 100
$tip.SetToolTip($nH, 'Hue in degrees'); $tip.SetToolTip($nS, 'Saturation in %'); $tip.SetToolTip($nV, 'Value (brightness) in %')
[void](Ctl 'Label' 316 169 32 18 'Hex')
$hex = Ctl 'TextBox' 348 166 74 22
$hex.CharacterCasing = [System.Windows.Forms.CharacterCasing]::Upper
$tip.SetToolTip($hex, 'RRGGBB, Enter applies')

# Standard and recent colors
$std = 'FFFFFF','C0C0C0','808080','000000','FF0000','800000','FFFF00','808000',
       '00FF00','008000','00FFFF','008080','0000FF','000080','FF00FF','800080'
[void](Ctl 'Label' 316 192 200 16 'Standard colors')
[void](Ctl 'Label' 316 230 200 16 'Recent colors')
$stdSw = @(); $recSw = @()
for ($i = 0; $i -lt 16; $i++) {
  $p = Ctl 'Panel' (316 + $i * 16) 208 16 16
  $p.BorderStyle = [System.Windows.Forms.BorderStyle]::FixedSingle
  $p.BackColor = [System.Drawing.ColorTranslator]::FromHtml('#' + $std[$i])
  $p.Cursor = [System.Windows.Forms.Cursors]::Hand
  $tip.SetToolTip($p, '#' + $std[$i])
  $stdSw += $p
  $p = Ctl 'Panel' (316 + $i * 16) 246 16 16
  $p.BorderStyle = [System.Windows.Forms.BorderStyle]::FixedSingle
  $p.Cursor = [System.Windows.Forms.Cursors]::Hand
  $recSw += $p
}

# Formats
$fmtNames = '#RRGGBB', 'RGB()', 'COLORREF (MASM)', 'RGBQUAD (MASM)', 'ADE.ini', 'HSL', 'Float'
$fmtTips = 'HTML/CSS', 'RGB macro', '00BBGGRRh - GDI color (RGB macro value)', '00RRGGBBh - RGBQUAD/DIB pixel',
           'RRR:GGG:BBB as used in ADE.ini', 'Hue, saturation, lightness', 'Red, green, blue in 0..1'
[void](Ctl 'Label' 12 280 200 18 'Copy as')
$fmtBox = @()
for ($i = 0; $i -lt $fmtNames.Count; $i++) {
  $y = 300 + $i * 26
  [void](Ctl 'Label' 12 ($y + 3) 140 18 $fmtNames[$i])
  $t = Ctl 'TextBox' 156 $y 340 22
  $t.ReadOnly = $true
  $t.BackColor = [System.Drawing.SystemColors]::Window
  $tip.SetToolTip($t, $fmtTips[$i] + ' - double click copies')
  $btn = Ctl 'Button' 502 ($y - 1) 78 24 'Copy'
  $btn.Tag = $t
  $t.Tag = $t
  $fmtBox += $t
}
$close = Ctl 'Button' 502 (300 + 7 * 26 + 8) 78 26 'Close'
$status = Ctl 'Label' 12 (300 + 7 * 26 + 12) 480 18 ''
$status.ForeColor = [System.Drawing.Color]::DarkGreen

# ---------------------------------------------------------------------------------------------------
# Update logic
function CurColor { [System.Drawing.Color]::FromArgb($script:Rv, $script:Gv, $script:Bv) }
function CurHex { '{0:X2}{1:X2}{2:X2}' -f $script:Rv, $script:Gv, $script:Bv }

function UpdateAll {
  $script:busy = $true
  $nR.Value = $script:Rv; $nG.Value = $script:Gv; $nB.Value = $script:Bv
  $nH.Value = [Math]::Min(359, [int][Math]::Round($script:H))
  $nS.Value = [int][Math]::Round($script:Sat * 100)
  $nV.Value = [int][Math]::Round($script:Val * 100)
  if (-not $hex.Focused) { $hex.Text = CurHex }
  $r = $script:Rv; $g = $script:Gv; $b = $script:Bv
  $hsl = RgbToHsl $r $g $b
  $fmtBox[0].Text = '#' + (CurHex)
  $fmtBox[1].Text = 'RGB({0}, {1}, {2})' -f $r, $g, $b
  $fmtBox[2].Text = MasmHex (($b -shl 16) -bor ($g -shl 8) -bor $r)
  $fmtBox[3].Text = MasmHex (($r -shl 16) -bor ($g -shl 8) -bor $b)
  $fmtBox[4].Text = '{0:D3}:{1:D3}:{2:D3}' -f $r, $g, $b
  $fmtBox[5].Text = 'hsl({0}, {1}%, {2}%)' -f [int][Math]::Round($hsl[0]), [int][Math]::Round($hsl[1] * 100), [int][Math]::Round($hsl[2] * 100)
  $fmtBox[6].Text = [string]::Format($inv, '{0:0.000}, {1:0.000}, {2:0.000}', $r / 255, $g / 255, $b / 255)
  $sv.Invalidate(); $hue.Invalidate(); $preview.Invalidate()
  $script:busy = $false
}

function SetRgb([int]$r, [int]$g, [int]$b) {
  $script:Rv = [Math]::Max(0, [Math]::Min(255, $r))
  $script:Gv = [Math]::Max(0, [Math]::Min(255, $g))
  $script:Bv = [Math]::Max(0, [Math]::Min(255, $b))
  $hsv = RgbToHsv $script:Rv $script:Gv $script:Bv
  if ($hsv[2] -gt 0) {                                  # Black/gray keep hue (and saturation)
    if ($hsv[1] -gt 0) { $script:H = $hsv[0] }
    $script:Sat = $hsv[1]
  }
  $script:Val = $hsv[2]
  UpdateAll
}

function SetHsv([double]$h, [double]$s, [double]$v) {
  $script:H = [Math]::Max(0, [Math]::Min(360, $h))
  $script:Sat = [Math]::Max(0, [Math]::Min(1, $s))
  $script:Val = [Math]::Max(0, [Math]::Min(1, $v))
  $rgb = HsvToRgb $script:H $script:Sat $script:Val
  $script:Rv = $rgb[0]; $script:Gv = $rgb[1]; $script:Bv = $rgb[2]
  UpdateAll
}

function SetHex([string]$t) {
  $t = $t.Trim().TrimStart('#')
  if ($t -match '^[0-9A-Fa-f]{6}$') {
    SetRgb ([Convert]::ToInt32($t.Substring(0, 2), 16)) ([Convert]::ToInt32($t.Substring(2, 2), 16)) ([Convert]::ToInt32($t.Substring(4, 2), 16))
  } else {
    $hex.Text = CurHex
  }
}

function UpdateRecent {
  for ($i = 0; $i -lt 16; $i++) {
    if ($i -lt $script:recent.Count) {
      $recSw[$i].BackColor = [System.Drawing.ColorTranslator]::FromHtml('#' + $script:recent[$i])
      $recSw[$i].Tag = $script:recent[$i]
      $tip.SetToolTip($recSw[$i], '#' + $script:recent[$i])
    } else {
      $recSw[$i].BackColor = [System.Drawing.SystemColors]::Control
      $recSw[$i].Tag = $null
      $tip.SetToolTip($recSw[$i], '')
    }
  }
}

function AddRecent {
  $h = CurHex
  $script:recent.Remove($h)
  $script:recent.Insert(0, $h)
  while ($script:recent.Count -gt 16) { $script:recent.RemoveAt(16) }
  try { Set-Content -Path $recentFile -Value $script:recent } catch {}
  UpdateRecent
}

function CopyText([string]$t) {
  if (-not $t) { return }
  [System.Windows.Forms.Clipboard]::SetText($t)
  $status.Text = 'Copied: ' + $t
  AddRecent
}

function PickHover {
  $c = $script:hover
  SetRgb $c.R $c.G $c.B
  AddRecent
}

# ---------------------------------------------------------------------------------------------------
# Painting
$sv.add_Paint({
  param($sender, $e)
  $g = $e.Graphics
  $w = $sv.ClientSize.Width; $h = $sv.ClientSize.Height
  $rect = New-Object System.Drawing.Rectangle 0, 0, $w, $h
  $brushRect = New-Object System.Drawing.Rectangle -1, -1, ($w + 2), ($h + 2)
  $pure = HsvToRgb $script:H 1 1
  $b1 = New-Object System.Drawing.Drawing2D.LinearGradientBrush($brushRect, [System.Drawing.Color]::White,
          [System.Drawing.Color]::FromArgb($pure[0], $pure[1], $pure[2]), [single]0)
  $g.FillRectangle($b1, $rect)
  $b2 = New-Object System.Drawing.Drawing2D.LinearGradientBrush($brushRect, [System.Drawing.Color]::FromArgb(0, 0, 0, 0),
          [System.Drawing.Color]::Black, [single]90)
  $g.FillRectangle($b2, $rect)
  $b1.Dispose(); $b2.Dispose()
  $x = $script:Sat * ($w - 1); $y = (1 - $script:Val) * ($h - 1)
  $rr = S 6
  $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
  $g.DrawEllipse([System.Drawing.Pens]::Black, [single]($x - $rr - 1), [single]($y - $rr - 1), [single](2 * $rr + 2), [single](2 * $rr + 2))
  $g.DrawEllipse([System.Drawing.Pens]::White, [single]($x - $rr), [single]($y - $rr), [single](2 * $rr), [single](2 * $rr))
})

$hue.add_Paint({
  param($sender, $e)
  $g = $e.Graphics
  $w = $hue.ClientSize.Width; $h = $hue.ClientSize.Height
  $rect = New-Object System.Drawing.Rectangle 0, 0, $w, $h
  $brushRect = New-Object System.Drawing.Rectangle 0, -1, $w, ($h + 2)
  $lb = New-Object System.Drawing.Drawing2D.LinearGradientBrush($brushRect, [System.Drawing.Color]::Red, [System.Drawing.Color]::Red, [single]90)
  $blend = New-Object System.Drawing.Drawing2D.ColorBlend 7
  $blend.Colors = [System.Drawing.Color[]]@([System.Drawing.Color]::FromArgb(255, 0, 0), [System.Drawing.Color]::FromArgb(255, 255, 0),
                    [System.Drawing.Color]::FromArgb(0, 255, 0), [System.Drawing.Color]::FromArgb(0, 255, 255),
                    [System.Drawing.Color]::FromArgb(0, 0, 255), [System.Drawing.Color]::FromArgb(255, 0, 255),
                    [System.Drawing.Color]::FromArgb(255, 0, 0))
  $blend.Positions = [single[]]@(0, (1/6), (2/6), (3/6), (4/6), (5/6), 1)
  $lb.InterpolationColors = $blend
  $g.FillRectangle($lb, $rect)
  $lb.Dispose()
  $y = [int]($script:H / 360 * ($h - 1))
  $g.FillRectangle([System.Drawing.Brushes]::Black, 0, ($y - 2), $w, 5)
  $g.FillRectangle([System.Drawing.Brushes]::White, 1, ($y - 1), ($w - 2), 3)
})

$preview.add_Paint({
  param($sender, $e)
  $g = $e.Graphics
  $w = $preview.ClientSize.Width; $h = $preview.ClientSize.Height; $half = [int]($w / 2)
  $bn = New-Object System.Drawing.SolidBrush (CurColor)
  $bo = New-Object System.Drawing.SolidBrush $script:old
  $g.FillRectangle($bn, 0, 0, $half, $h)
  $g.FillRectangle($bo, $half, 0, ($w - $half), $h)
  $g.DrawRectangle([System.Drawing.Pens]::Gray, 0, 0, ($w - 1), ($h - 1))
  $bn.Dispose(); $bo.Dispose()
  $f = New-Object System.Drawing.Font('Segoe UI', 7.5)
  foreach ($p in @(@('New', 0, (CurColor)), @('Old', $half, $script:old))) {
    $c = $p[2]
    if (($c.R * 299 + $c.G * 587 + $c.B * 114) / 1000 -gt 140) { $tb = [System.Drawing.Brushes]::Black } else { $tb = [System.Drawing.Brushes]::White }
    $g.DrawString($p[0], $f, $tb, [single]($p[1] + (S 3)), [single](S 2))
  }
  $f.Dispose()
})

$mag.add_Paint({
  param($sender, $e)
  $g = $e.Graphics
  $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::NearestNeighbor
  $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::Half
  $w = $mag.ClientSize.Width
  $g.DrawImage($magBmp, (New-Object System.Drawing.Rectangle 0, 0, $w, $w))
  $cell = $w / 11
  $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::Default
  $g.DrawRectangle([System.Drawing.Pens]::Black, [single](5 * $cell - 1), [single](5 * $cell - 1), [single]($cell + 1), [single]($cell + 1))
  $g.DrawRectangle([System.Drawing.Pens]::White, [single](5 * $cell), [single](5 * $cell), [single]($cell - 1), [single]($cell - 1))
  $g.DrawRectangle([System.Drawing.Pens]::Gray, 0, 0, ($w - 1), ($w - 1))
})

# ---------------------------------------------------------------------------------------------------
# Mouse and keyboard
$svMouse = {
  param($sender, $e)
  if ($e.Button -ne [System.Windows.Forms.MouseButtons]::Left) { return }
  $w = $sv.ClientSize.Width - 1; $h = $sv.ClientSize.Height - 1
  SetHsv $script:H ($e.X / $w) (1 - $e.Y / $h)
}
$sv.add_MouseDown($svMouse); $sv.add_MouseMove($svMouse)
$sv.add_MouseUp({ AddRecent })

$hueMouse = {
  param($sender, $e)
  if ($e.Button -ne [System.Windows.Forms.MouseButtons]::Left) { return }
  $h = $hue.ClientSize.Height - 1
  SetHsv ([Math]::Max(0, [Math]::Min(359.9, $e.Y / $h * 360))) $script:Sat $script:Val
}
$hue.add_MouseDown($hueMouse); $hue.add_MouseMove($hueMouse)

foreach ($n in @($nR, $nG, $nB)) {
  $n.add_ValueChanged({ if (-not $script:busy) { SetRgb ([int]$nR.Value) ([int]$nG.Value) ([int]$nB.Value) } })
}
foreach ($n in @($nH, $nS, $nV)) {
  $n.add_ValueChanged({ if (-not $script:busy) { SetHsv ([double]$nH.Value) ([double]$nS.Value / 100) ([double]$nV.Value / 100) } })
}
$hex.add_KeyDown({
  param($sender, $e)
  if ($e.KeyCode -eq [System.Windows.Forms.Keys]::Enter) { SetHex $hex.Text; $e.SuppressKeyPress = $true }
})
$hex.add_Leave({ SetHex $hex.Text })

$preview.add_MouseClick({
  param($sender, $e)
  if ($e.X -ge $preview.ClientSize.Width / 2) { SetRgb $script:old.R $script:old.G $script:old.B }
})

foreach ($p in $stdSw) { $p.add_Click({ param($sender, $e) $c = $sender.BackColor; SetRgb $c.R $c.G $c.B }) }
foreach ($p in $recSw) { $p.add_Click({ param($sender, $e) if ($sender.Tag) { SetHex $sender.Tag } }) }

foreach ($c in $form.Controls) {
  if ($c -is [System.Windows.Forms.Button] -and $c.Tag -is [System.Windows.Forms.TextBox]) {
    $c.add_Click({ param($sender, $e) CopyText $sender.Tag.Text })
  }
  if ($c -is [System.Windows.Forms.TextBox] -and $c.ReadOnly) {
    $c.add_DoubleClick({ param($sender, $e) CopyText $sender.Text })
  }
}
$close.add_Click({ $form.Close() })

# Screen picker: the button keeps the mouse capture while it is pressed
$pick.add_MouseDown({
  param($sender, $e)
  if ($e.Button -ne [System.Windows.Forms.MouseButtons]::Left) { return }
  $script:prePick = CurColor
  $script:picking = $true
  $pick.Cursor = [System.Windows.Forms.Cursors]::Cross
  $status.Text = 'Release the mouse button over the color to pick, Esc cancels'
})
$pick.add_MouseUp({
  param($sender, $e)
  if (-not $script:picking) { return }
  $script:picking = $false
  $pick.Cursor = [System.Windows.Forms.Cursors]::Default
  $r = $pick.RectangleToScreen($pick.ClientRectangle)
  if ($r.Contains([System.Windows.Forms.Cursor]::Position)) {
    $c = $script:prePick; SetRgb $c.R $c.G $c.B          # Not dragged => nothing picked
    $status.Text = 'Drag the button over the screen to pick a color'
  } else {
    PickHover
    $status.Text = 'Picked #' + (CurHex)
  }
})

$form.add_KeyDown({
  param($sender, $e)
  if ($e.KeyCode -eq [System.Windows.Forms.Keys]::Escape -and $script:picking) {
    $script:picking = $false
    $pick.Capture = $false
    $pick.Cursor = [System.Windows.Forms.Cursors]::Default
    $c = $script:prePick; SetRgb $c.R $c.G $c.B
    $status.Text = 'Pick canceled'
    $e.Handled = $true; $e.SuppressKeyPress = $true
  } elseif ($e.KeyCode -eq [System.Windows.Forms.Keys]::Escape) {
    $form.Close()                                       # Not a CancelButton: Esc must cancel a pick first
  } elseif ($e.KeyCode -eq [System.Windows.Forms.Keys]::F2) {
    PickHover
    $status.Text = 'Picked #' + (CurHex)
    $e.Handled = $true
  }
})

# Magnifier: follows the mouse everywhere
$timer = New-Object System.Windows.Forms.Timer
$timer.Interval = 50
$timer.add_Tick({
  $pt = [System.Windows.Forms.Cursor]::Position
  try { $magG.CopyFromScreen(($pt.X - 5), ($pt.Y - 5), 0, 0, $magSize) } catch { return }
  $script:hover = $magBmp.GetPixel(5, 5)
  $c = $script:hover
  $hoverLbl.Text = '#{0:X2}{1:X2}{2:X2}  ({3}, {4})' -f $c.R, $c.G, $c.B, $pt.X, $pt.Y
  $mag.Invalidate()
  if ($script:picking) { SetRgb $c.R $c.G $c.B }
})
$form.add_Shown({ $timer.Start() })
$form.add_FormClosed({ $timer.Stop() })

# ---------------------------------------------------------------------------------------------------
# Start color: argument, else the most recent one, else dodger blue
if ($R -ge 0 -and $G -ge 0 -and $B -ge 0) {
  SetRgb $R $G $B
} elseif ($script:recent.Count -gt 0) {
  SetHex $script:recent[0]
} else {
  SetRgb 30 144 255
}
$script:old = CurColor
UpdateRecent
UpdateAll
[System.Windows.Forms.Application]::Run($form)
]==]

-- Start color from the selection of the active editor
local function ParseColor(s)
  s = s:gsub("^%s+", ""):gsub("%s+$", "")
  local function ok(r, g, b)
    r, g, b = tonumber(r), tonumber(g), tonumber(b)
    if r and g and b and r <= 255 and g <= 255 and b <= 255 then return r, g, b end
  end
  local function colorref(v)                            -- 00BBGGRR
    v = tonumber(v, 16)
    if v and v <= 0xFFFFFF then return v & 0xFF, (v >> 8) & 0xFF, (v >> 16) & 0xFF end
  end
  local a, b, c = s:match("^(%d+)%s*:%s*(%d+)%s*:%s*(%d+)$")                       -- 030:144:255
  if a then return ok(a, b, c) end
  a, b, c = s:match("^[Rr][Gg][Bb]%s*%(%s*(%d+)%s*,%s*(%d+)%s*,%s*(%d+)%s*%)$")      -- RGB(30,144,255)
  if a then return ok(a, b, c) end
  a, b, c = s:match("^(%d+)%s*,%s*(%d+)%s*,%s*(%d+)$")                             -- 30,144,255
  if a then return ok(a, b, c) end
  local x = s:match("^#?(%x%x%x%x%x%x)$")                                           -- #1E90FF
  if x then return tonumber(x:sub(1, 2), 16), tonumber(x:sub(3, 4), 16), tonumber(x:sub(5, 6), 16) end
  x = s:match("^0[xX](%x+)$")                                                       -- 0x00FF901E
  if x then return colorref(x) end
  x = s:match("^(%x+)[hH]$")                                                        -- 0FF901Eh
  if x then return colorref(x) end
end

local sArgs = ""
local hEdit = Application.GetActiveEditor()
if hEdit ~= nil then
  local sSel = Editor.GetSelText(hEdit)
  if sSel ~= nil and #sSel > 0 and #sSel < 64 then
    local r, g, b = ParseColor(sSel)
    if r then sArgs = string.format(" -R %d -G %d -B %d", r, g, b) end
  end
end

local sTemp = os.getenv("TEMP") or os.getenv("TMP") or "."
local sFile = sTemp .. "\\ADE_ColorPicker.ps1"
local hFile = io.open(sFile, "wb")
if hFile == nil then
  Application.MsgBox("Can not write " .. sFile, "Color Picker", 16)
  return
end
hFile:write((PS:gsub("\r?\n", "\r\n")))
hFile:close()

-- "start /B" returns at once, so the tool runs independently of ADE. /B: no new console window
-- (PowerShell uses the hidden console of RunCommand), so no black window flashes up
local dExit, sOutput = Application.RunCommand('start "" /B powershell.exe -NoProfile -STA -ExecutionPolicy Bypass -WindowStyle Hidden -File "' .. sFile .. '"' .. sArgs .. ' >nul 2>&1')
if dExit ~= 0 then
  Application.MsgBox("PowerShell could not be started.\r\n" .. (sOutput or ""), "Color Picker", 16)
end
