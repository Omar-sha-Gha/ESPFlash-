Add-Type -AssemblyName System.Drawing
$b=New-Object Drawing.Bitmap 64,64
$g=[Drawing.Graphics]::FromImage($b)
$g.SmoothingMode='AntiAlias'
$blue=[Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(23,93,205))
foreach($x in 0,40){foreach($y in 0,40){$g.FillEllipse($blue,$x,$y,24,24)}}
$g.FillRectangle($blue,0,12,64,40)
$g.FillRectangle($blue,12,0,40,64)
foreach($y in 16,29,42){$g.FillRectangle([Drawing.Brushes]::White,12,$y,40,6)}
$stream=[IO.MemoryStream]::new()
$b.Save($stream,[Drawing.Imaging.ImageFormat]::Png)
$w=[IO.BinaryWriter]::new([IO.File]::Create("$pwd/app.ico"))
$w.Write([byte[]](0,0,1,0,1,0,64,64,0,0,1,0,32,0))
$w.Write([int]$stream.Length);$w.Write([int]22);$w.Write($stream.ToArray());$w.Close()
$g.Dispose();$b.Dispose();$blue.Dispose()
