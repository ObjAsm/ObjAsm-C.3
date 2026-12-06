param([string]$In, [string]$Out, [int]$Width = 200, [string]$Preview)
Add-Type -AssemblyName System.Drawing
$src = New-Object System.Drawing.Bitmap $In
$minX = $src.Width; $minY = $src.Height; $maxX = 0; $maxY = 0
$data = $src.LockBits((New-Object Drawing.Rectangle 0, 0, $src.Width, $src.Height), 'ReadOnly', 'Format32bppArgb')
$bytes = New-Object byte[] ($data.Stride * $src.Height)
[Runtime.InteropServices.Marshal]::Copy($data.Scan0, $bytes, 0, $bytes.Length)
$src.UnlockBits($data)
for ($y = 0; $y -lt $src.Height; $y++) {
  $row = $y * $data.Stride
  for ($x = 0; $x -lt $src.Width; $x++) {
    if ($bytes[$row + 4 * $x + 3] -gt 8) {
      if ($x -lt $minX) { $minX = $x }; if ($x -gt $maxX) { $maxX = $x }
      if ($y -lt $minY) { $minY = $y }; if ($y -gt $maxY) { $maxY = $y }
    }
  }
}
$cw = $maxX - $minX + 1; $ch = $maxY - $minY + 1
$h = [int][Math]::Round($Width * $ch / $cw)
$dst = New-Object System.Drawing.Bitmap $Width, $h, ([Drawing.Imaging.PixelFormat]::Format32bppArgb)
$g = [Drawing.Graphics]::FromImage($dst)
$g.InterpolationMode = 'HighQualityBicubic'; $g.PixelOffsetMode = 'HighQuality'; $g.CompositingQuality = 'HighQuality'
$g.Clear([Drawing.Color]::Transparent)
$g.DrawImage($src, (New-Object Drawing.Rectangle 0, 0, $Width, $h), $minX, $minY, $cw, $ch, 'Pixel')
$g.Dispose()
$dst.Save($Out, [Drawing.Imaging.ImageFormat]::Png)
if ($Preview) {
  $p = New-Object System.Drawing.Bitmap ($Width + 40), ($h + 40)
  $g = [Drawing.Graphics]::FromImage($p); $g.Clear([Drawing.Color]::White); $g.DrawImage($dst, 20, 20, $Width, $h); $g.Dispose()
  $p.Save($Preview)
}
"crop $minX,$minY ${cw}x$ch -> ${Width}x$h"
