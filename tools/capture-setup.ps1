param(
    [string]$OutDir = 'D:\Doubao-Temp\2026-12-05\RainMem',
    [string]$Theme = 'light'
)

Get-Process RainMemSetup,RainMem -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Milliseconds 400
$env:RAINMEM_SETUP_THEME = $Theme
Start-Process 'D:\Doubao-Temp\2026-12-05\RainMem\dist\RainMemSetup.exe'
Start-Sleep -Seconds 2

Add-Type -AssemblyName System.Drawing
Add-Type @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public class SetupWin {
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr p);
  public delegate bool EnumProc(IntPtr h, IntPtr p);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint flags);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L,T,R,B; }
  public static IntPtr W = IntPtr.Zero;
  public static bool Cb(IntPtr h, IntPtr p) {
    var sb = new StringBuilder(256);
    GetClassName(h, sb, 256);
    if (sb.ToString() == "RainMemSetupWindow") W = h;
    return true;
  }
}
'@

[SetupWin]::EnumWindows([SetupWin+EnumProc]{ param($h,$p) [SetupWin]::Cb($h,$p) }, [IntPtr]::Zero) | Out-Null
$hwnd = [SetupWin]::W
if ($hwnd -eq [IntPtr]::Zero) { throw 'setup window not found' }

# 置顶抓图，避免被其他窗口遮挡
[SetupWin]::SetWindowPos($hwnd, [IntPtr](-1), 120, 110, 0, 0, 0x0001 -bor 0x0004) | Out-Null
Start-Sleep -Milliseconds 800

function Shot([string]$path) {
    $r = New-Object SetupWin+RECT
    [SetupWin]::GetWindowRect($hwnd, [ref]$r) | Out-Null
    $w = $r.R - $r.L
    $h = $r.B - $r.T
    $bmp = New-Object System.Drawing.Bitmap $w, $h
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.CopyFromScreen($r.L, $r.T, 0, 0, $bmp.Size)
    $g.Dispose()
    $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
}

Shot (Join-Path $OutDir "setup-$Theme.png")

# 点击「安装」按钮（client px 504,395）
$lp = [IntPtr]((395 -shl 16) -bor 504)
[SetupWin]::PostMessage($hwnd, 0x0200, [IntPtr]0, $lp) | Out-Null
[SetupWin]::PostMessage($hwnd, 0x0201, [IntPtr]1, $lp) | Out-Null
[SetupWin]::PostMessage($hwnd, 0x0202, [IntPtr]0, $lp) | Out-Null

Start-Sleep -Milliseconds 560
Shot (Join-Path $OutDir "setup-$Theme-progress.png")
Start-Sleep -Milliseconds 1500
Shot (Join-Path $OutDir "setup-$Theme-done.png")

Get-ChildItem "$env:LOCALAPPDATA\Programs\RainMem" -ErrorAction SilentlyContinue |
    ForEach-Object { "$($_.Name) $($_.Length)" }
