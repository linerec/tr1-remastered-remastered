# Walks Lara to (ToX, ToZ) with the modern (camera-relative) controls: each step reads the camera's facing and
# holds the one of W/A/S/D that points closest to the goal. Stops within $Near units or after $Max steps.
param([int]$ToX, [int]$ToZ, [int]$Near = 350, [int]$Max = 40, [int]$StepMs = 450)
$gt = (Join-Path $PSScriptRoot "..\gametest")
. "$gt\GameInput.ps1"
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class RkGo {
  [DllImport("kernel32.dll")] public static extern IntPtr OpenProcess(uint a, bool i, int pid);
  [DllImport("kernel32.dll")] public static extern bool ReadProcessMemory(IntPtr h, IntPtr at, byte[] b, int n, out int r);
  [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
}
"@
$p = Get-Process tomb123 -ErrorAction Stop
$m = $p.Modules | Where-Object { $_.ModuleName -ieq 'tomb1_orig.dll' } | Select-Object -First 1
$base = $m.BaseAddress.ToInt64()
$h = [RkGo]::OpenProcess(0x10, $false, $p.Id)
function Read-Bytes([long]$at, [int]$n) { $b = New-Object byte[] $n; $r = 0; [void][RkGo]::ReadProcessMemory($h, [IntPtr]$at, $b, $n, [ref]$r); return ,$b }
[void](Set-GameFocus)
Start-Sleep -Milliseconds 300
$keys = @{ W = [uint16]0x11; S = [uint16]0x1F; A = [uint16]0x1E; D = [uint16]0x20 }
for ($i = 0; $i -lt $Max; $i++) {
    $it = [BitConverter]::ToInt64((Read-Bytes ($base + 0x33EA90) 8), 0)
    $lb = Read-Bytes $it 0x70
    $lx = [BitConverter]::ToInt32($lb, 0x58); $lz = [BitConverter]::ToInt32($lb, 0x60)
    $cb = Read-Bytes ($base + 0x420C40) 0x20
    $fx = [BitConverter]::ToInt32($cb, 16) - [BitConverter]::ToInt32($cb, 0)
    $fz = [BitConverter]::ToInt32($cb, 24) - [BitConverter]::ToInt32($cb, 8)
    $dx = $ToX - $lx; $dz = $ToZ - $lz
    $dist = [math]::Sqrt($dx * $dx + $dz * $dz)
    if ($dist -lt $Near) { break }
    $fl = [math]::Sqrt($fx * $fx + $fz * $fz); if ($fl -lt 1) { $fl = 1 }
    $fw = ($fx * $dx + $fz * $dz) / ($fl * $dist)           # cos to the camera's forward
    $rt = ($fz * $dx - $fx * $dz) / ($fl * $dist)           # cos to the camera's right
    $k = if ([math]::Abs($fw) -ge [math]::Abs($rt)) { if ($fw -gt 0) { 'W' } else { 'S' } } else { if ($rt -gt 0) { 'D' } else { 'A' } }
    Set-GameKeys @($keys[$k]) $true; Start-Sleep -Milliseconds $StepMs; Set-GameKeys @($keys[$k]) $false
}
"at $lx $lz, {0:N0} from the goal after $i steps" -f $dist
[void][RkGo]::CloseHandle($h)
