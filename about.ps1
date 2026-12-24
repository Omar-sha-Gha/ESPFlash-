Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public class Ui {
[DllImport("user32.dll")]public static extern bool PostMessage(IntPtr h,int m,int w,int l);
[DllImport("user32.dll")]public static extern IntPtr SetThreadDpiAwarenessContext(IntPtr dpi);
[DllImport("user32.dll")]public static extern bool ShowWindow(IntPtr h,int show);
[DllImport("user32.dll",EntryPoint="SendMessageW")]public static extern IntPtr Print(IntPtr h,int m,IntPtr dc,int f);
[DllImport("user32.dll")]public static extern IntPtr FindWindow(string cls,string name);
[DllImport("user32.dll")]public static extern IntPtr SendMessage(IntPtr h,int m,int w,int l);
[DllImport("user32.dll")]public static extern IntPtr GetDlgItem(IntPtr h,int i);
[DllImport("user32.dll")]public static extern bool PrintWindow(IntPtr h,IntPtr dc,int f);
[DllImport("user32.dll")]public static extern bool GetWindowRect(IntPtr h,out System.Drawing.Rectangle rect);
}
"@
[Ui]::SetThreadDpiAwarenessContext(-4)
$p=Start-Process work/build/ESPFlash.exe -WindowStyle Hidden -PassThru
Start-Sleep -Milliseconds 900
$h=[Ui]::FindWindow('ESPFlashWindow','ESPFlash')
if(!$h.ToInt64()){throw "Startup failure $($p.ExitCode)"}
try {
[Ui]::SendMessage([Ui]::GetDlgItem($h,10),326,0,0)

[Ui]::ShowWindow($h,4);Start-Sleep -Milliseconds 350
$r=New-Object Drawing.Rectangle
[Ui]::GetWindowRect($h,[ref]$r)
$b=New-Object Drawing.Bitmap ($r.Width-$r.X),($r.Height-$r.Y)
$g=[Drawing.Graphics]::FromImage($b)
$d=$g.GetHdc()
[Ui]::PrintWindow($h,$d,2)
$g.ReleaseHdc($d);$g.Dispose()
$b.Save("$pwd/work/check.png");$b.Dispose()
[Ui]::PostMessage($h,273,21,0)
Start-Sleep -Milliseconds 400
$dlg=[Ui]::FindWindow("#32770","About ESPFlash")
$length=[Ui]::SendMessage([Ui]::GetDlgItem($dlg,200),14,0,0)
"About characters $length"
[Ui]::SendMessage($dlg,273,1,0)
} finally {[Ui]::SendMessage($h,16,0,0)}
$p.WaitForExit(3000)
$p.ExitCode

