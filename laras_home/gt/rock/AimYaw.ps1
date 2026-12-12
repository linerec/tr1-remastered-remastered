# Modern Controls: turn the camera until "forward" means $Yaw degrees (0 = +z, 90 = +x). Reads the yaw the engine
# turns the stick by (tomb1_orig+0x420CC4) and moves the mouse; Lara herself is not moved.
param([double]$Yaw = 180, [double]$Tolerance = 2, [int]$Tries = 8)
$gt = (Join-Path $PSScriptRoot "..\gametest")
. "$gt\GameInput.ps1"
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class RkMem5 {
  [DllImport("kernel32.dll")] public static extern IntPtr OpenProcess(uint a, bool i, int pid);
  [DllImport("kernel32.dll")] public static extern bool ReadProcessMemory(IntPtr h, IntPtr at, byte[] b, int n, out int r);
}
"@
$p = Get-Process tomb123 -ErrorAction Stop
$m = $p.Modules | Where-Object { $_.ModuleName -ieq 'tomb1_orig.dll' } | Select-Object -First 1
$base = $m.BaseAddress.ToInt64()
$h = [RkMem5]::OpenProcess(0x10, $false, $p.Id)
function Get-CamYaw { $b = New-Object byte[] 2; $r = 0; [void][RkMem5]::ReadProcessMemory($h, [IntPtr]($base + 0x420CC4), $b, 2, [ref]$r); return [BitConverter]::ToUInt16($b, 0) * 360.0 / 65536 }
$k = 4.0
[void](Set-GameFocus); Start-Sleep -Milliseconds 300
for ($i = 0; $i -lt $Tries; $i++) {
    $y = Get-CamYaw
    $d = ((($Yaw - $y) + 540) % 360) - 180
    "try $i : camera yaw {0:N1} (off {1:N1})" -f $y, $d
    if ([math]::Abs($d) -le $Tolerance) { exit 0 }
    if ($i -gt 0 -and [math]::Abs($prev) -gt 1 -and [math]::Abs($prevd - $d) -gt 0.5) {
        $k = [math]::Min(15, [math]::Max(1, [math]::Abs($prev) / [math]::Abs($prevd - $d)))
    }
    $dx = [int]($d * $k)
    if ($dx -eq 0) { $dx = [math]::Sign($d) }
    Move-GameMouse $dx 0 10 25
    Start-Sleep -Milliseconds 500
    $prev = $dx; $prevd = $d
}
exit 1
