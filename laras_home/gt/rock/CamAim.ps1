# Turns the (modern-controls) camera with small mouse moves until it looks along compass heading $Deg
# (0 = +z north, 90 = +x east), read back from the camera struct each step. Then waits and stops.
param([double]$Deg, [double]$Tol = 8, [int]$Max = 40, [double]$PxPerDeg = 3.6)
$gt = (Join-Path $PSScriptRoot "..\gametest")
. "$gt\GameInput.ps1"
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class RkAim {
  [DllImport("kernel32.dll")] public static extern IntPtr OpenProcess(uint a, bool i, int pid);
  [DllImport("kernel32.dll")] public static extern bool ReadProcessMemory(IntPtr h, IntPtr at, byte[] b, int n, out int r);
  [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
}
"@
$p = Get-Process tomb123 -ErrorAction Stop
$m = $p.Modules | Where-Object { $_.ModuleName -ieq 'tomb1_orig.dll' } | Select-Object -First 1
$base = $m.BaseAddress.ToInt64()
$h = [RkAim]::OpenProcess(0x10, $false, $p.Id)
function Get-Heading {
    $b = New-Object byte[] 0x20; $r = 0; [void][RkAim]::ReadProcessMemory($h, [IntPtr]($base + 0x420C40), $b, 0x20, [ref]$r)
    $fx = [BitConverter]::ToInt32($b, 16) - [BitConverter]::ToInt32($b, 0)
    $fz = [BitConverter]::ToInt32($b, 24) - [BitConverter]::ToInt32($b, 8)
    return [math]::Atan2($fx, $fz) * 180 / [math]::PI
}
[void](Set-GameFocus)
Start-Sleep -Milliseconds 300
$sign = 1.0
$prev = $null
for ($i = 0; $i -lt $Max; $i++) {
    $hd = Get-Heading
    $err = $Deg - $hd
    while ($err -gt 180) { $err -= 360 }
    while ($err -lt -180) { $err += 360 }
    if ([math]::Abs($err) -lt $Tol) { break }
    $step = [math]::Max(-90, [math]::Min(90, $err))
    $dx = [int]($sign * $step * $PxPerDeg)
    Move-GameMouse $dx 0 4 15
    Start-Sleep -Milliseconds 250
    $now = Get-Heading
    $moved = $now - $hd
    while ($moved -gt 180) { $moved -= 360 }
    while ($moved -lt -180) { $moved += 360 }
    # learn the direction: if the camera turned away from the goal, flip the sign
    if ([math]::Abs($moved) -gt 1 -and [math]::Sign($moved) -ne [math]::Sign($step)) { $sign = -$sign }
}
"heading {0:N0} (wanted {1:N0}) after {2} moves" -f (Get-Heading), $Deg, $i
[void][RkAim]::CloseHandle($h)
