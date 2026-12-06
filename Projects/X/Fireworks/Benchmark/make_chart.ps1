param([string]$Csv, [string]$Out)
Add-Type -AssemblyName System.Drawing
$rows = Import-Csv $Csv
$W = 1800; $H = 1000
$bmp = New-Object Drawing.Bitmap $W, $H
$bmp.SetResolution(200, 200)
$g = [Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode = 'AntiAlias'; $g.TextRenderingHint = 'AntiAliasGridFit'
$g.Clear([Drawing.Color]::White)
$fT = New-Object Drawing.Font 'Segoe UI', 9, ([Drawing.FontStyle]::Bold)
$f = New-Object Drawing.Font 'Segoe UI', 7
$fS = New-Object Drawing.Font 'Segoe UI', 6
$ink = [Drawing.Brushes]::Black
$grey = New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(90, 90, 90))
$cols = @{
  Blur  = [Drawing.Color]::FromArgb(0x2E, 0x6F, 0xB7)
  Flash = [Drawing.Color]::FromArgb(0xE0, 0x8A, 0x1E)
  Copy  = [Drawing.Color]::FromArgb(0x5B, 0xA8, 0x5B)
  Other = [Drawing.Color]::FromArgb(0xB0, 0xB0, 0xB0)
  GPU   = [Drawing.Color]::FromArgb(0x8E, 0x4F, 0xB5)
}
$pen = New-Object Drawing.Pen ([Drawing.Color]::FromArgb(220, 220, 220)), 1
$penB = New-Object Drawing.Pen ([Drawing.Color]::FromArgb(150, 150, 150)), 1
$max = 20.0
$left = 170; $right = $W - 60; $scale = ($right - $left) / $max
$panels = @(@{Name = '1280 x 720'; Top = 70}, @{Name = '2560 x 1017 (maximized)'; Top = 470})
foreach ($p in $panels) {
  $sel = $rows | Where-Object { $_.window -eq ($(if ($p.Name -like '1280*') { '1280 x 720' } else { 'maximized' })) }
  $top = $p.Top
  $g.DrawString($p.Name, $fT, $ink, 20, $top - 50)
  $bh = 56; $gap = 22
  $axisY = $top + 4 * ($bh + $gap)
  for ($t = 0; $t -le $max; $t += 2) {
    $x = $left + $t * $scale
    $g.DrawLine($pen, [float]$x, [float]($top - 8), [float]$x, [float]$axisY)
    $s = "$t"; $sz = $g.MeasureString($s, $fS)
    $g.DrawString($s, $fS, $grey, [float]($x - $sz.Width / 2), [float]($axisY + 4))
  }
  # 60 fps budget line
  $xb = $left + 16.67 * $scale
  $dash = New-Object Drawing.Pen ([Drawing.Color]::FromArgb(200, 40, 40)), 2
  $dash.DashStyle = 'Dash'
  $g.DrawLine($dash, [float]$xb, [float]($top - 8), [float]$xb, [float]$axisY)
  $i = 0
  foreach ($r in $sel) {
    $y = $top + $i * ($bh + $gap)
    $g.DrawString($r.version, $f, $ink, 20, [float]($y + 14))
    $x = $left
    if ($r.version -eq 'GPU') {
      $parts = ,@('GPU', [double]$r.frame_ms)
    } else {
      $other = [double]$r.frame_ms - [double]$r.blur_ms - [double]$r.flash_ms - [double]$r.copy_ms
      if ($other -lt 0) { $other = 0 }
      $parts = @(@('Blur', [double]$r.blur_ms), @('Flash', [double]$r.flash_ms), @('Copy', [double]$r.copy_ms), @('Other', $other))
    }
    foreach ($pt in $parts) {
      $wd = [Math]::Max(1.5, $pt[1] * $scale)
      $b = New-Object Drawing.SolidBrush $cols[$pt[0]]
      $g.FillRectangle($b, [float]$x, [float]$y, [float]$wd, [float]$bh)
      $x += $wd
    }
    $lbl = ('{0:0.00} ms  ({1} fps)' -f [double]$r.frame_ms, $r.fps)
    $g.DrawString($lbl, $f, $ink, [float]($x + 10), [float]($y + 14))
    $i++
  }
  $g.DrawLine($penB, [float]$left, [float]$axisY, [float]$right, [float]$axisY)
}
# legend
$lx = 170; $ly = $H - 70
foreach ($k in @(@('Blur', 'Blur'), @('Flash', 'Flash'), @('Copy', 'Screen copy'), @('Other', 'Rest of frame'), @('GPU', 'GPU whole frame'))) {
  $b = New-Object Drawing.SolidBrush $cols[$k[0]]
  $g.FillRectangle($b, $lx, $ly + 6, 36, 36)
  $g.DrawString($k[1], $f, $ink, $lx + 44, $ly + 4)
  $lx += 44 + $g.MeasureString($k[1], $f).Width + 50
}
$g.DrawLine($dash, [float]$lx, [float]($ly + 24), [float]($lx + 50), [float]($ly + 24))
$g.DrawString('60 fps budget (16.7 ms)', $f, $ink, $lx + 58, $ly + 4)
$g.DrawString('ms per frame', $fS, $grey, [float]($right - 120), [float]($H - 120))
$bmp.Save($Out, [Drawing.Imaging.ImageFormat]::Png)

