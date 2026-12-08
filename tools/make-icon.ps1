<#
  RainMem 图标生成器（RainDock 风格：液态玻璃底座 + 进度环）
  用法：
    pwsh tools\make-icon.ps1 -Out res\app.ico
    pwsh tools\make-icon.ps1 -Variant A -Size 256 -Out preview\a256.png
#>
param(
  [ValidateSet('A','B','C')][string]$Variant = 'A',
  [int]$Size = 0,
  [string]$Out = ''
)

Add-Type -AssemblyName System.Drawing
$ErrorActionPreference = 'Stop'

$script:Accent      = [System.Drawing.Color]::FromArgb(10,132,255)
$script:AccentLight = [System.Drawing.Color]::FromArgb(96,186,255)
$script:AccentDeep  = [System.Drawing.Color]::FromArgb(0,92,235)

function New-RoundPath([System.Drawing.RectangleF]$r, [float]$rad) {
  $d = $rad * 2
  $p = New-Object System.Drawing.Drawing2D.GraphicsPath
  $p.AddArc($r.X, $r.Y, $d, $d, 180, 90)
  $p.AddArc($r.Right - $d, $r.Y, $d, $d, 270, 90)
  $p.AddArc($r.Right - $d, $r.Bottom - $d, $d, $d, 0, 90)
  $p.AddArc($r.X, $r.Bottom - $d, $d, $d, 90, 90)
  $p.CloseFigure()
  return $p
}

function WithAlpha([System.Drawing.Color]$c, [int]$a) {
  return [System.Drawing.Color]::FromArgb($a, $c.R, $c.G, $c.B)
}

function Draw-Arc($g, [System.Drawing.RectangleF]$box, [float]$start, [float]$sweep,
                  [System.Drawing.Color]$col, [float]$w) {
  $pen = New-Object System.Drawing.Pen $col, $w
  $pen.StartCap = [System.Drawing.Drawing2D.LineCap]::Round
  $pen.EndCap   = [System.Drawing.Drawing2D.LineCap]::Round
  $g.DrawArc($pen, $box, $start, $sweep)
  $pen.Dispose()
}

function Draw-ArcGrad($g, [System.Drawing.RectangleF]$box, [float]$start, [float]$sweep,
                      [System.Drawing.Color]$from, [System.Drawing.Color]$to, [float]$w) {
  $gr = New-Object System.Drawing.RectangleF ($box.X + $box.Width*0.12), ($box.Y - $box.Height*0.15), ($box.Width*0.95), ($box.Height*1.3)
  $br = New-Object System.Drawing.Drawing2D.LinearGradientBrush $gr, $from, $to, 60.0
  $pen = New-Object System.Drawing.Pen $br, $w
  $pen.StartCap = [System.Drawing.Drawing2D.LineCap]::Round
  $pen.EndCap   = [System.Drawing.Drawing2D.LineCap]::Round
  $g.DrawArc($pen, $box, $start, $sweep)
  $pen.Dispose(); $br.Dispose()
}

function Get-PointOnCircle([double]$cx, [double]$cy, [double]$r, [double]$deg) {
  $a = $deg * [Math]::PI / 180.0
  return New-Object System.Drawing.PointF ([float]($cx + [Math]::Cos($a)*$r)), ([float]($cy + [Math]::Sin($a)*$r))
}

function Render-Icon([int]$size, [string]$variant) {
  $S = $size * 8
  $canvas = New-Object System.Drawing.Bitmap $S, $S, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
  $g = [System.Drawing.Graphics]::FromImage($canvas)
  $g.SmoothingMode      = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
  $g.PixelOffsetMode    = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
  $g.CompositingQuality = [System.Drawing.Drawing2D.CompositingQuality]::HighQuality
  $g.Clear([System.Drawing.Color]::Transparent)

  $orb  = ($variant -eq 'C')
  $pad  = $S * 0.085
  if ($orb) { $plate = New-Object System.Drawing.RectangleF ($S*0.10), ($S*0.10), ($S*0.80), ($S*0.80) }
  else      { $plate = New-Object System.Drawing.RectangleF $pad, $pad, ($S - $pad*2), ($S - $pad*2) }
  $rad  = if ($orb) { $plate.Width * 0.5 } else { $plate.Width * 0.2237 }
  $path = New-RoundPath $plate $rad

  # ---- 底座 ----
  if (-not $orb) {
    if ($variant -eq 'B') {
      $top = [System.Drawing.Color]::FromArgb(56,132,252)
      $mid = [System.Drawing.Color]::FromArgb(15,82,220)
      $bot = [System.Drawing.Color]::FromArgb(6,50,160)
    } else {
      $top = [System.Drawing.Color]::FromArgb(62,98,156)
      $mid = [System.Drawing.Color]::FromArgb(19,37,70)
      $bot = [System.Drawing.Color]::FromArgb(8,16,32)
    }
    $br = New-Object System.Drawing.Drawing2D.LinearGradientBrush $plate, $top, $bot, 100.0
    $blend = New-Object System.Drawing.Drawing2D.ColorBlend
    $blend.Colors = [System.Drawing.Color[]]@($top, $mid, $bot)
    $blend.Positions = [single[]]@(0.0, 0.55, 1.0)
    $br.InterpolationColors = $blend
    $g.FillPath($br, $path)
    $br.Dispose()

    # 环后方蓝色内发光
    $cx = $plate.X + $plate.Width/2
    $cy = $plate.Y + $plate.Height*0.50
    $gr = $plate.Width*0.42
    $ep = New-Object System.Drawing.Drawing2D.GraphicsPath
    $ep.AddEllipse($cx-$gr, $cy-$gr, $gr*2, $gr*2)
    $pgb = New-Object System.Drawing.Drawing2D.PathGradientBrush $ep
    $pgb.CenterColor = [System.Drawing.Color]::FromArgb($(if($variant -eq 'B'){95}else{72}), $script:Accent.R, $script:Accent.G, $script:Accent.B)
    $pgb.SurroundColors = [System.Drawing.Color[]]@((WithAlpha $script:Accent 0))
    $old = $g.Clip.Clone()
    $g.SetClip($path, [System.Drawing.Drawing2D.CombineMode]::Intersect)
    $g.FillPath($pgb, $ep)
    $g.Clip = $old
    $pgb.Dispose(); $ep.Dispose()
  } else {
    $cx = $plate.X + $plate.Width/2
    $cy = $plate.Y + $plate.Height*0.46
    $gr = $plate.Width*0.5
    $ep = New-Object System.Drawing.Drawing2D.GraphicsPath
    $ep.AddEllipse($cx-$gr, $cy-$gr, $gr*2, $gr*2)
    $pgb = New-Object System.Drawing.Drawing2D.PathGradientBrush $ep
    $pgb.CenterPoint = (New-Object System.Drawing.PointF $cx, ($cy - $gr*0.30))
    $pgb.CenterColor = [System.Drawing.Color]::FromArgb(255, 96,176,255)
    $pgb.SurroundColors = [System.Drawing.Color[]]@([System.Drawing.Color]::FromArgb(255, 6,58,170))
    $g.FillPath($pgb, $ep)
    $pgb.Dispose(); $ep.Dispose()
  }

  # ---- 反光 + 底部体积 ----
  $specTop = if ($variant -eq 'A') { 0 } else { 62 }
  $spec = New-Object System.Drawing.RectangleF $plate.X, ($plate.Y - $plate.Height*0.02), $plate.Width, ($plate.Height*0.40)
  $sb = New-Object System.Drawing.Drawing2D.LinearGradientBrush $spec, ([System.Drawing.Color]::FromArgb($specTop,255,255,255)), ([System.Drawing.Color]::FromArgb(0,255,255,255)), 90.0
  $shade = New-Object System.Drawing.RectangleF $plate.X, ($plate.Bottom - $plate.Height*0.42), $plate.Width, ($plate.Height*0.42)
  $shb = New-Object System.Drawing.Drawing2D.LinearGradientBrush $shade, ([System.Drawing.Color]::FromArgb(0,0,0,0)), ([System.Drawing.Color]::FromArgb(70,4,8,22)), 90.0
  $old = $g.Clip.Clone()
  $g.SetClip($path, [System.Drawing.Drawing2D.CombineMode]::Intersect)
  $g.FillRectangle($sb, $spec)
  $g.Clip = $old
  $sb.Dispose(); $shb.Dispose()

  # ---- 进度环 ----
  # 环和辉光一律裁进底座，避免溢出成"毛边"
  $keep = $g.Clip.Clone()
  $g.SetClip($path, [System.Drawing.Drawing2D.CombineMode]::Intersect)
  $cx = $plate.X + $plate.Width/2
  $cy = $plate.Y + $plate.Height*0.50
  $small = $size -le 24
  $ringR = $plate.Width * $(if ($small) { 0.268 } else { 0.250 })
  $stroke = $plate.Width * $(if ($small) { 0.150 } else { 0.112 })
  $box = New-Object System.Drawing.RectangleF ($cx-$ringR-$stroke/2), ($cy-$ringR-$stroke/2), (($ringR+$stroke/2)*2), (($ringR+$stroke/2)*2)

  $whiteRing = ($variant -ne 'A')
  $trackA = if ($whiteRing) { 62 } else { 30 }
  Draw-Arc $g $box 0 359.9 ([System.Drawing.Color]::FromArgb($trackA,255,255,255)) ($stroke*0.55)

  $startDeg = -90.0
  $sweep    = 268.0 * 0.78
  $glowCol  = if ($whiteRing) { $script:AccentLight } else { $script:Accent }
  Draw-Arc $g $box $startDeg $sweep (WithAlpha $glowCol 34) ($stroke*1.5)
  Draw-Arc $g $box $startDeg $sweep (WithAlpha $glowCol 52) ($stroke*1.15)
  if ($whiteRing) {
    Draw-ArcGrad $g $box $startDeg $sweep ([System.Drawing.Color]::FromArgb(255,252,254,255)) ([System.Drawing.Color]::FromArgb(232,206,232,255)) $stroke
  } else {
    Draw-ArcGrad $g $box $startDeg $sweep ([System.Drawing.Color]::FromArgb(255,126,202,255)) ([System.Drawing.Color]::FromArgb(255,0,132,255)) $stroke
  }

  # ---- 弧首亮点 ----
  $tip  = Get-PointOnCircle $cx $cy $ringR ($startDeg + $sweep)
  $dotR = $stroke * 0.38
  for ($i = 0; $i -ge 1; $i--) {
    $rr = $dotR * (1 + $i*0.85)
    $gb = New-Object System.Drawing.SolidBrush (WithAlpha ([System.Drawing.Color]::White) ([int](30/$i)))
    $g.FillEllipse($gb, ($tip.X-$rr), ($tip.Y-$rr), $rr*2, $rr*2)
    $gb.Dispose()
  }
  $wb = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::White)
  $g.FillEllipse($wb, ($tip.X-$dotR), ($tip.Y-$dotR), $dotR*2, $dotR*2)
  $wb.Dispose()

  # ---- 描边 rim light ----
  $rimW = [Math]::Max($S*0.011, $stroke*0.10)
  $rimTopA = if ($variant -eq 'A') { 100 } else { 150 }
  $rimBotA = if ($variant -eq 'A') { 40 }  else { 62 }
  $rbr = New-Object System.Drawing.Drawing2D.LinearGradientBrush $plate, ([System.Drawing.Color]::FromArgb($rimTopA,255,255,255)), ([System.Drawing.Color]::FromArgb($rimBotA,255,255,255)), 90.0
  $rpen = New-Object System.Drawing.Pen $rbr, ($rimW*2)
  $rpen.LineJoin = [System.Drawing.Drawing2D.LineJoin]::Round
  $old = $g.Clip.Clone()
  $g.SetClip($path, [System.Drawing.Drawing2D.CombineMode]::Intersect)
  $g.DrawPath($rpen, $path)
  $g.Clip = $old
  $g.Clip = $keep
  $rpen.Dispose(); $rbr.Dispose()
  $path.Dispose()

  # ---- 下采样 ----
  $out = New-Object System.Drawing.Bitmap $size, $size, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
  $g2 = [System.Drawing.Graphics]::FromImage($out)
  $g2.InterpolationMode  = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
  $g2.PixelOffsetMode    = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
  $g2.CompositingQuality = [System.Drawing.Drawing2D.CompositingQuality]::HighQuality
  $g2.CompositingMode    = [System.Drawing.Drawing2D.CompositingMode]::SourceCopy
  $rect = New-Object System.Drawing.Rectangle 0,0,$size,$size
  $g2.DrawImage($canvas, $rect)
  $g2.Dispose(); $g.Dispose(); $canvas.Dispose()
  return $out
}

function Write-Ico([string]$path, [string]$variant, [int[]]$sizes) {
  $frames = @(); $metas = @()
  foreach ($s in $sizes) {
    $bmp = Render-Icon $s $variant
    $ms = New-Object System.IO.MemoryStream
    $bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
    $frames += ,$ms.ToArray(); $metas += $s
    $ms.Dispose(); $bmp.Dispose()
  }
  $fs = [System.IO.File]::Create($path)
  $w  = New-Object System.IO.BinaryWriter $fs
  $w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]$frames.Count)
  $offset = 6 + 16*$frames.Count
  for ($i = 0; $i -lt $frames.Count; $i++) {
    $s = $metas[$i]
    $w.Write([byte]$(if($s -ge 256){0}else{$s}))
    $w.Write([byte]$(if($s -ge 256){0}else{$s}))
    $w.Write([byte]0); $w.Write([byte]0)
    $w.Write([uint16]1); $w.Write([uint16]32)
    $w.Write([uint32]$frames[$i].Length)
    $w.Write([uint32]$offset)
    $offset += $frames[$i].Length
  }
  foreach ($f in $frames) { $w.Write($f) }
  $w.Dispose(); $fs.Dispose()
}

if ($Out -eq '') { throw 'need -Out' }
if ($Size -gt 0) {
  $bmp = Render-Icon $Size $Variant
  $bmp.Save($Out, [System.Drawing.Imaging.ImageFormat]::Png)
  $bmp.Dispose()
} else {
  Write-Ico $Out $Variant @(16,20,24,32,40,48,64,128,256)
}
"wrote $Out"