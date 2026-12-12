# Captures Steam's main window to rock\shots\steam.png and finds the bright blue dialog button
# ("무시하고 계속 플레이") in the middle of it. Prints the user's idle time.
# With -Click: brings Steam to the front and clicks that button (the user OK'd this on 12-08).
param([switch]$Click)
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class StC {
  [StructLayout(LayoutKind.Sequential)] public struct R { public int l, t, r, b; }
  [StructLayout(LayoutKind.Sequential)] public struct LII { public uint cb; public uint t; }
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out R r);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll")] public static extern bool GetLastInputInfo(ref LII i);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, int x, int y, uint d, UIntPtr e);
  [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte sc, uint f, UIntPtr e);
}
"@
[void][StC]::SetProcessDPIAware()
$lii = New-Object StC+LII; $lii.cb = 8
[void][StC]::GetLastInputInfo([ref]$lii)
"idle {0:N0} s" -f (([Environment]::TickCount - $lii.t) / 1000.0)
$p = Get-Process steamwebhelper, steam -ErrorAction SilentlyContinue | Where-Object { $_.MainWindowTitle -eq 'Steam' } | Select-Object -First 1
if (-not $p) { 'no Steam window'; exit 1 }
$hw = $p.MainWindowHandle
$r = New-Object StC+R
[void][StC]::GetWindowRect($hw, [ref]$r)
$w = $r.r - $r.l; $hh = $r.b - $r.t
"steam window at $($r.l),$($r.t) size $w x $hh"
$bmp = New-Object System.Drawing.Bitmap $w, $hh
$gfx = [System.Drawing.Graphics]::FromImage($bmp)
$dc = $gfx.GetHdc()
[void][StC]::PrintWindow($hw, $dc, 2)
$gfx.ReleaseHdc($dc)
$bmp.Save((Join-Path $PSScriptRoot "shots\steam.png"))
# bright blue button pixels in the middle band of the window
$sx = 0; $sy = 0; $n = 0
for ($y = [int]($hh * 0.45); $y -lt [int]($hh * 0.75); $y += 2) {
  for ($x = [int]($w * 0.35); $x -lt [int]($w * 0.75); $x += 2) {
    $c = $bmp.GetPixel($x, $y)
    if ($c.B -gt 220 -and $c.R -lt 80 -and $c.G -gt 110 -and $c.G -lt 190) { $sx += $x; $sy += $y; $n++ }
  }
}
$bmp.Dispose()
if ($n -lt 40) { "no blue dialog button ($n px)"; exit 0 }
$bx = [int]($sx / $n); $by = [int]($sy / $n)
"blue button at window $bx,$by ($n px)"
if ($Click) {
  [void][StC]::ShowWindow($hw, 9)
  [void][StC]::SetForegroundWindow($hw)
  Start-Sleep -Milliseconds 400
  [void][StC]::SetCursorPos($r.l + $bx, $r.t + $by)
  Start-Sleep -Milliseconds 150
  [StC]::mouse_event(0x2, 0, 0, 0, [UIntPtr]::Zero)
  Start-Sleep -Milliseconds 60
  [StC]::mouse_event(0x4, 0, 0, 0, [UIntPtr]::Zero)
  'clicked'
}
