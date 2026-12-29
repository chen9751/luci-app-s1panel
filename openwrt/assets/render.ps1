using namespace System.Windows.Media
using namespace System.Windows.Media.Imaging
using namespace System.Windows
$ErrorActionPreference='Stop'
Add-Type -AssemblyName PresentationCore
# Offline renderer for the pinned Meteocons subset only.
function Draw-Elements($node) {
 foreach($e in $node.ChildNodes) {
  if($e.LocalName -eq 'use'){
   $xy=if($e.transform){$e.transform.TrimStart('translate(').TrimEnd(')').Split(' ')}else{0,0}
   $ctx.PushTransform([TranslateTransform]::new($xy[0],$xy[1]))
   Draw-Elements $defs[$e.href.TrimStart('#')]
   $ctx.Pop()
  } elseif($e.LocalName -in 'circle','path'){
   $brush=$null
   if($e.fill -match 'url\(#(\w+)\)'){
    $g=$defs[$Matches[1]]
    $brush=[LinearGradientBrush]::new()
    $brush.MappingMode='Absolute'
    $brush.StartPoint=[Point]::new($g.x1,$g.y1)
    $brush.EndPoint=[Point]::new($g.x2,$g.y2)
    if($g.gradientTransform){
     $rot=$g.gradientTransform.TrimStart('rotate(').TrimEnd(')').Split(' ')
     $brush.Transform=[RotateTransform]::new($rot[0],$rot[1],$rot[2])
    }
    if($g.href){$g=$defs[$g.href.TrimStart('#')]}
    foreach($s in $g.stop){
     $brush.GradientStops.Add([GradientStop]::new([ColorConverter]::ConvertFromString($s.'stop-color'),[double]$s.offset))
    }
   } elseif($e.fill -and $e.fill -ne 'none'){$brush=[Brush]$e.fill}
   $pen=$null
   if($e.stroke){
    $width=1
    if($e.'stroke-width'){$width=[double]$e.'stroke-width'}
    $color=$e.stroke
    if($color -match 'url\(#(\w+)\)'){$color='#b8cde2'}
    $pen=[Pen]::new([Brush]$color,$width)
    if($e.'stroke-linecap' -eq 'round'){$pen.StartLineCap='Round';$pen.EndLineCap='Round'}
    $pen.LineJoin='Round'
   }
   if($e.LocalName -eq 'circle'){
    $ctx.DrawEllipse($brush,$pen,[Point]::new($e.cx,$e.cy),$e.r,$e.r)
   }else{$ctx.DrawGeometry($brush,$pen,[Geometry]::Parse('F1 '+$e.d))}
  }
 }
}
$visual=[DrawingVisual]::new()
$ctx=$visual.RenderOpen()
$ctx.DrawRectangle([Brushes]::Black,$null,[Rect]::new(0,0,2560,2560))
$i=0
foreach($file in Get-ChildItem "$PSScriptRoot/icons/*.svg" | Sort-Object BaseName){
 [xml]$doc=Get-Content -LiteralPath $file.FullName -Raw
 $defs=@{}
 foreach($item in $doc.svg.defs.ChildNodes){$defs[$item.id]=$item}
 $ctx.PushTransform([TranslateTransform]::new(($i%5)*512,[math]::Floor($i/5)*512))
 Draw-Elements $doc.svg
 $ctx.Pop()
 $i++
}
$ctx.Close()
$bitmap=[RenderTargetBitmap]::new(2560,2560,96,96,[PixelFormats]::Pbgra32)
$bitmap.Render($visual)
$encoder=[PngBitmapEncoder]::new()
$encoder.Frames.Add([BitmapFrame]::Create($bitmap))
$stream=[IO.File]::Create("$PSScriptRoot/atlas.png")
try{$encoder.Save($stream)}finally{$stream.Dispose()}
