param([string]$Dir)
$ErrorActionPreference = 'Stop'
$csv = Import-Csv (Join-Path $Dir 'results.csv')
[string]$png = Join-Path $Dir 'frame_times.png'
[string]$docx = Join-Path $Dir 'Fireworks_Benchmark.docx'    # plain string: Word hangs on a wrapped Join-Path result
[string]$pdf = Join-Path $Dir 'Fireworks_Benchmark.pdf'

$word = New-Object -ComObject Word.Application
$word.Visible = $false
$word.DisplayAlerts = 0
try {
$doc = $word.Documents.Add()
$doc.Content.LanguageID = 1033
$doc.Content.NoProofing = $true
$word.ScreenUpdating = $false
$doc.TrackRevisions = $false
$doc.PageSetup.TopMargin = 72; $doc.PageSetup.BottomMargin = 72
$doc.PageSetup.LeftMargin = 72; $doc.PageSetup.RightMargin = 72
$sel = $word.Selection

$normal = $doc.Styles.Item(-1)
$normal.Font.Name = 'Calibri'; $normal.Font.Size = 11
$normal.ParagraphFormat.SpaceAfter = 6
$normal.ParagraphFormat.LineSpacingRule = 0
foreach ($id in -2, -3) {
  $s = $doc.Styles.Item($id)
  $s.Font.Name = 'Calibri'; $s.Font.Bold = $true
  $s.Font.Color = 0x6B3A1F                               # BGR: dark blue
  $s.ParagraphFormat.KeepWithNext = $true
}
$doc.Styles.Item(-2).Font.Size = 15
$doc.Styles.Item(-2).ParagraphFormat.SpaceBefore = 18
$doc.Styles.Item(-2).ParagraphFormat.SpaceAfter = 6
$doc.Styles.Item(-3).Font.Size = 12
$doc.Styles.Item(-3).ParagraphFormat.SpaceBefore = 12
$doc.Styles.Item(-3).ParagraphFormat.SpaceAfter = 4
$title = $doc.Styles.Item(-63)
$title.Font.Name = 'Calibri Light'; $title.Font.Size = 24; $title.Font.Color = 0x6B3A1F

function P([string]$text, [int]$style = -1, [switch]$Italic, [switch]$Bold) {
  $sel.Style = $doc.Styles.Item($style)
  $sel.Font.Italic = [int][bool]$Italic
  $sel.Font.Bold = [int][bool]$Bold
  $sel.TypeText($text)
  $sel.TypeParagraph()
  $sel.Font.Italic = 0; $sel.Font.Bold = 0
}
function H1([string]$t) { Write-Host (Get-Date -f HH:mm:ss) $t; P $t -2 }
function H2([string]$t) { P $t -3 }
function B([string]$t) { P $t -49 }

function T($rows, [double[]]$widths, [int[]]$right = @()) {
  $sel.Style = $doc.Styles.Item(-1)
  $nr = $rows.Count; $nc = $rows[0].Count
  $t = $doc.Tables.Add($sel.Range, $nr, $nc)
  $t.Borders.Enable = $true
  $t.Borders.InsideColor = 0xBFBFBF; $t.Borders.OutsideColor = 0x808080
  $t.Range.ParagraphFormat.SpaceAfter = 0
  $t.Range.ParagraphFormat.SpaceBefore = 0
  $t.Range.Font.Size = 10
  $t.TopPadding = 2; $t.BottomPadding = 2
  for ($r = 0; $r -lt $nr; $r++) {
    for ($c = 0; $c -lt $nc; $c++) {
      $cell = $t.Cell($r + 1, $c + 1)
      $cell.Range.Text = [string]$rows[$r][$c]
      if ($right -contains $c) { $cell.Range.ParagraphFormat.Alignment = 2 }
    }
  }
  $t.Rows.Item(1).Range.Font.Bold = $true
  $t.Rows.Item(1).Shading.BackgroundPatternColor = 0xF2E6DA   # light blue
  $t.Rows.Item(1).HeadingFormat = $true
  for ($c = 0; $c -lt $nc; $c++) { $t.Columns.Item($c + 1).Width = $widths[$c] }
  $sel.EndKey(6) | Out-Null
  $sel.TypeParagraph()
  return $t
}

function Get-Row($ver, $win) { $csv | Where-Object { $_.version -eq $ver -and $_.window -eq $win } }
function Dash($v) { if ($v -eq '') { '-' } else { '{0:0.00}' -f [double]$v } }

# ---- Title ----------------------------------------------------------------------------------------
P 'Fireworks Speed Comparison' -63
P 'GDI, SSE2, AVX2 and GPU versions of the ObjAsm Fireworks demo' -1 -Italic
P 'ObjAsm\Projects\X\Fireworks' -1

# ---- Summary --------------------------------------------------------------------------------------
H1 '1  Summary'
P ('Four versions of the same fireworks demo were measured: the original 2006 code (GDI: MMX blur, ' +
   'x87 flash), an SSE2 version, an AVX2 + FMA3 version and a Direct3D 9 pixel shader version (GPU). ' +
   'All four share the same simulation; only the pixel work (blur, flash and copy to the screen) differs.')
B 'At 1280 x 720 a full frame takes 6.69 ms with the 2006 code, 5.73 ms with SSE2, 2.38 ms with AVX2 and 0.34 ms on the GPU.'
B 'Maximized (2560 x 1017), the 2006 code just misses the 60 fps budget (58 fps), SSE2 just reaches it, AVX2 needs about half of it and the GPU version about 3 %.'
B 'With AVX2 the blur and the flash are no longer the problem: the GDI copy to the screen (SetDIBitsToDevice) takes most of the frame.'
B 'The GPU version is 20 to 30 times faster than the 2006 code because the frame never leaves the graphics card.'

# ---- Versions ------------------------------------------------------------------------------------
H1 '2  The four versions'
P ('Common to all: 5 fire shells of 200 sparks, 16 motion substeps per frame, air drag and gravity, ' +
   'x87 physics, worker thread, 60 fps frame pacing. Controls: Esc quits, Space pauses, G switches gravity, ' +
   'E switches the effects, a left click explodes a shell at the mouse. The window can be resized and the ' +
   'caption shows the size, the frame rate and the modes.')
T @(
  @('Version', 'Folder', 'Blur and flash', 'Copy to the screen'),
  @('GDI', 'Fireworks - GDI', 'Original 2006 code: MMX blur, 12 bytes per step; flash one 2x2 block per step (x87 square root, MMX add)', 'GDI SetDIBitsToDevice'),
  @('SSE2', 'Fireworks - SSE2', 'SSE2 blur, 16 bytes per step; flash one 2x2 block per step (scalar SSE)', 'GDI SetDIBitsToDevice'),
  @('AVX2', 'Fireworks - AVX2', 'AVX2 blur, 32 bytes per step; flash 8 blocks (16 pixels) per step with FMA3, no branch', 'GDI SetDIBitsToDevice'),
  @('GPU', 'Fireworks - GPU', 'Direct3D 9 pixel shaders, flash per pixel', 'Present (vsync in the normal build)')
) @(45, 85, 235, 86) | Out-Null

# ---- Test system ---------------------------------------------------------------------------------
H1 '3  Test system'
T @(
  @('Component', 'Details'),
  @('CPU', 'Intel Core i7-4770K (Haswell), 3.5 GHz, 4 cores / 8 threads'),
  @('Graphics', 'NVIDIA GeForce GTX 660, driver 30.0.14.7506 (Intel HD Graphics 4600 present, not used)'),
  @('Memory', '16 GB DDR3-1600 (4 x 4 GB)'),
  @('Operating system', 'Windows 10 Home 22H2 (10.0.19045), 64-bit'),
  @('Screen', '2560 x 1080 at 59 Hz; maximized client area 2560 x 1017'),
  @('Build', '64-bit release builds, UASM 2.60, Visual Studio linker 14.44')
) @(110, 341) | Out-Null

# ---- Method --------------------------------------------------------------------------------------
H1 '4  Method'
P ('The normal versions are locked to 60 fps. The measurement therefore uses timing copies that run as fast ' +
   'as they can. Benchmark\run_bench.py makes the copies (bench_patch.py), builds them, runs each one and reads ' +
   'the caption once per second.')
B 'CPU versions (GDI, SSE2, AVX2): no frame pacing. The flash is forced at full strength (luminosity 3200, radius 1600 pixels at the center of the window, as right after an explosion), so it is computed every frame. Blur, flash, screen copy and the whole frame are timed with QueryPerformanceCounter.'
B 'GPU version: no vsync (immediate present) and exactly one simulation step per frame. The GPU passes cannot be timed one by one from the CPU, so only the whole frame (1000 / fps) is given.'
B 'Each version runs at 1280 x 720 and maximized. The first three one second averages are dropped (warm-up); the value given is the median of the next five.'
B 'All times are milliseconds per frame. "Rest of frame" is the whole frame minus blur, flash and copy (simulation and drawing of the sparks, under 0.1 ms).'

# ---- Results -------------------------------------------------------------------------------------
H1 '5  Results'
foreach ($w in @(@('1280 x 720', '1280 x 720'), @('maximized', '2560 x 1017 (maximized)'))) {
  H2 $w[1]
  $rows = @(, @('Version', 'Blur', 'Flash', 'Screen copy', 'Whole frame', 'Frames per second'))
  foreach ($v in 'GDI', 'SSE2', 'AVX2', 'GPU') {
    $r = Get-Row $v $w[0]
    $rows += , @($v, (Dash $r.blur_ms), (Dash $r.flash_ms), (Dash $r.copy_ms), (Dash $r.frame_ms), ('{0:N0}' -f [int]$r.fps).Replace(',', ' ').Replace('.', ' '))
  }
  T $rows @(70, 65, 65, 80, 80, 91) @(1, 2, 3, 4, 5) | Out-Null
}
P 'Times in ms per frame, median of five one second averages. The 60 fps budget is 16.7 ms.' -1 -Italic

$sel.Style = $doc.Styles.Item(-1)
$sel.ParagraphFormat.KeepWithNext = $true
$shape = $sel.InlineShapes.AddPicture($png)
$ratio = $shape.Height / $shape.Width
$shape.Width = 451; $shape.Height = 451 * $ratio
$sel.TypeParagraph()
P 'Figure 1: Frame time by part. Blur, flash and screen copy for the CPU versions; whole frame for the GPU version. The dashed line is the 60 fps budget.' -1 -Italic

H2 'Speed-up of the whole frame'
$rows = @(, @('Version', '1280 x 720', 'Maximized', 'Note'))
$g720 = [double](Get-Row 'GDI' '1280 x 720').frame_ms
$gmax = [double](Get-Row 'GDI' 'maximized').frame_ms
$notes = @{ GDI = 'Reference (2006 code)'; SSE2 = 'Flash nearly as slow as x87'; AVX2 = 'Limited by the GDI copy'; GPU = 'No copy to the screen' }
foreach ($v in 'GDI', 'SSE2', 'AVX2', 'GPU') {
  $a = $g720 / [double](Get-Row $v '1280 x 720').frame_ms
  $b = $gmax / [double](Get-Row $v 'maximized').frame_ms
  $rows += , @($v, ('{0:0.0} x' -f $a), ('{0:0.0} x' -f $b), $notes[$v])
}
T $rows @(70, 80, 80, 221) @(1, 2) | Out-Null

H2 'Speed-up of each part (ratio of the times)'
function Rt($a, $b) { '{0:0.0} x' -f ([double]$a / [double]$b) }
$G7 = Get-Row 'GDI' '1280 x 720'; $S7 = Get-Row 'SSE2' '1280 x 720'; $A7 = Get-Row 'AVX2' '1280 x 720'
$GM = Get-Row 'GDI' 'maximized'; $SM = Get-Row 'SSE2' 'maximized'; $AM = Get-Row 'AVX2' 'maximized'
T @(
  @('Part', 'SSE2 vs GDI (720p / max.)', 'AVX2 vs SSE2 (720p / max.)', 'AVX2 vs GDI (720p / max.)'),
  @('Blur', ((Rt $G7.blur_ms $S7.blur_ms) + ' / ' + (Rt $GM.blur_ms $SM.blur_ms)), ((Rt $S7.blur_ms $A7.blur_ms) + ' / ' + (Rt $SM.blur_ms $AM.blur_ms)), ((Rt $G7.blur_ms $A7.blur_ms) + ' / ' + (Rt $GM.blur_ms $AM.blur_ms))),
  @('Flash', ((Rt $G7.flash_ms $S7.flash_ms) + ' / ' + (Rt $GM.flash_ms $SM.flash_ms)), ((Rt $S7.flash_ms $A7.flash_ms) + ' / ' + (Rt $SM.flash_ms $AM.flash_ms)), ((Rt $G7.flash_ms $A7.flash_ms) + ' / ' + (Rt $GM.flash_ms $AM.flash_ms)))
) @(70, 127, 127, 127) @(1, 2, 3) | Out-Null

# ---- Findings ------------------------------------------------------------------------------------
H1 '6  What the numbers say'
B 'Blur: SSE2 is 2.2 times faster than the 2006 MMX code (16 bytes per step instead of 12, fewer instructions). AVX2 adds only 1.2 to 1.8 times more: the blur does little arithmetic per byte, so at the larger size it is limited by memory bandwidth, not by the vector width.'
B 'Flash: the scalar SSE flash is only 1.1 to 1.2 times faster than the x87 flash; both compute one square root per 2x2 block with a branch. AVX2 computes 8 blocks at once without a branch and is 7 to 12 times faster than both.'
B 'Screen copy: SetDIBitsToDevice takes 1.6 to 1.8 ms at 720p in all three CPU versions and 3.7 to 6.2 ms maximized. With AVX2 it is the largest part of the frame; no SIMD code can speed it up.'
B 'GPU: a whole frame takes 0.3 to 0.6 ms, 7 to 14 times less than AVX2 and 20 to 30 times less than the 2006 code.'
B 'Frame budget: maximized with a full flash, the 2006 code uses 103 % of the 16.7 ms budget, SSE2 100 %, AVX2 49 % and the GPU version 3 %.'

H1 '7  Limits of the measurement'
B 'One run per version and size on one machine. Most one second samples (appendix) lie within 5 to 10 % of the median; single outliers reach 20 % (GPU maximized, 1414 fps).'
B 'The screen copy time varies between runs and versions (3.7 to 6.2 ms maximized) although the code is the same; it depends on the desktop compositor.'
B 'SSE2 maximized gave exactly 16.68 ms / 60 fps, as in the earlier measurement (16.67 ms). Whether this is a coincidence or a limit of the copy to the screen was not examined.'
B 'The forced full flash is the worst case. In the normal demo the flash fades after each explosion and is then skipped, so typical frames are faster.'
B 'For the GPU version only the whole frame is known.'

H1 '8  How to repeat'
P 'Run from cmd or PowerShell (Python 3 and the ObjAsm build environment are needed):'
P 'python D:\ObjAsm\Projects\X\Fireworks\Benchmark\run_bench.py'
P ('The script writes the timing copies to %TEMP%\FireworksBench, builds them with .\Make.cmd NOPAUSE, ' +
   'opens each version on the screen for about 15 seconds (about two minutes in all) and saves ' +
   'results.csv and machine.txt in the Benchmark folder (the previous results are replaced).')

# ---- Appendix ------------------------------------------------------------------------------------
H1 'Appendix: raw samples'
P ('The five one second averages behind each median, as read from the caption of the timing copies. ' +
   'CPU versions: fps / blur / flash / copy / frame, times in ms. GPU: fps.')
$rows = @(, @('Version', 'Window', 'Samples'))
foreach ($r in $csv) {
  if ($r.version -eq 'GPU') {
    $txt = ($r.raw -split ';') -join ',  '
  } else {
    $txt = (($r.raw -split ';') | ForEach-Object {
      $p = $_ -split '/'
      '{0} / {1:0.00} / {2:0.00} / {3:0.00} / {4:0.00}' -f $p[0], ($p[1] / 10000), ($p[2] / 10000), ($p[3] / 10000), ($p[4] / 10000)
    }) -join [char]11
  }
  $rows += , @($r.version, $r.window, $txt)
}
$t = T $rows @(55, 80, 316)
$t.Range.Font.Size = 9

# ---- Footer --------------------------------------------------------------------------------------
$footer = $doc.Sections.Item(1).Footers.Item(1)
$footer.Range.Text = 'ObjAsm Fireworks speed comparison'
$footer.Range.Font.Size = 8
$footer.PageNumbers.Add(2, $true) | Out-Null

$doc.SaveAs2($docx, 16)
$doc.ExportAsFixedFormat($pdf, 17)
$doc.Close(0)
} finally {
  $word.Quit()
  [Runtime.InteropServices.Marshal]::ReleaseComObject($word) | Out-Null
}
Get-Item $docx, $pdf | Select-Object FullName, Length


