# Hold key combinations in the running game, given as arguments:
#   <scan hex>+<scan hex>...:<ms>   hold those keys together (W 11, S 1F, A 1E, D 20, Space 39 jump, Ctrl 1D roll/drop,
#                                   E 12 interact; L = left mouse button = Modern Controls grab)
#   s<scan hex>+...:<ms>            the same, printing Lara's state every 100 ms while held
#   wait:<ms>  shot:<name>  pos (Lara's position and state)
$gt = (Join-Path $PSScriptRoot "..\gametest")
. "$gt\GameInput.ps1"
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class RkMem3 {
  [DllImport("kernel32.dll")] public static extern IntPtr OpenProcess(uint a, bool i, int pid);
  [DllImport("kernel32.dll")] public static extern bool ReadProcessMemory(IntPtr h, IntPtr at, byte[] b, int n, out int r);
}
"@
$proc = Get-Process tomb123 -ErrorAction Stop
$mod = $proc.Modules | Where-Object { $_.ModuleName -ieq 'tomb1_orig.dll' } | Select-Object -First 1
$base = $mod.BaseAddress.ToInt64()
$hp = [RkMem3]::OpenProcess(0x10, $false, $proc.Id)
function Read-Bytes([long]$at, [int]$n) { $b = New-Object byte[] $n; $r = 0; [void][RkMem3]::ReadProcessMemory($hp, [IntPtr]$at, $b, $n, [ref]$r); return ,$b }
function Get-Lara {
    $it = [BitConverter]::ToInt64((Read-Bytes ($base + 0x33EA90) 8), 0)
    $b = Read-Bytes $it 0x70
    $in = [BitConverter]::ToUInt32((Read-Bytes ($base + 0x420A74) 4), 0)
    $gun = [BitConverter]::ToInt16((Read-Bytes ($base + 0x33E8E2) 2), 0)
    $stk = Read-Bytes ($base + 0x420CC0) 6
    "st {0} goal {1} anim {2} fr {3}  pos {4} {5} {6} yaw {7:N0} room {8}  in 0x{9:X} gun {10} stick {11} {12} cam {13:N0}" -f `
        [BitConverter]::ToInt16($b, 0x12), [BitConverter]::ToInt16($b, 0x14), [BitConverter]::ToInt16($b, 0x18),
        [BitConverter]::ToInt16($b, 0x1A), [BitConverter]::ToInt32($b, 0x58), [BitConverter]::ToInt32($b, 0x5C),
        [BitConverter]::ToInt32($b, 0x60), ([BitConverter]::ToUInt16($b, 0x66) * 360.0 / 65536),
        [BitConverter]::ToInt16($b, 0x1C), $in, $gun, [BitConverter]::ToInt16($stk, 0), [BitConverter]::ToInt16($stk, 2),
        ([BitConverter]::ToUInt16($stk, 4) * 360.0 / 65536)
}
$out = (Join-Path $PSScriptRoot "shots")
[void](Set-GameFocus)
Start-Sleep -Milliseconds 300
foreach ($a in $args) {
    $p = "$a".Split(':')
    switch -regex ($p[0]) {
        '^wait$'  { Start-Sleep -Milliseconds ([int]$p[1]) }
        '^shot$'  { [void](Save-GameShot "$out\$($p[1]).png") }
        '^pos$'   { Get-Lara }
        default {
            $sample = $p[0].StartsWith('s')
            $keys = if ($sample) { $p[0].Substring(1) } else { $p[0] }
            $lmb = ($keys.Split('+') -contains 'L')
            $scans = @($keys.Split('+') | Where-Object { $_ -ne 'L' } | ForEach-Object { [Convert]::ToUInt16($_, 16) })
            [void](Set-GameFocus); Start-Sleep -Milliseconds 150
            if ($lmb) { Set-LeftButton $true }
            Set-GameKeys $scans $true
            if ($sample) {
                $end = (Get-Date).AddMilliseconds([int]$p[1])
                while ((Get-Date) -lt $end) { Get-Lara; Start-Sleep -Milliseconds 100 }
            } else {
                Start-Sleep -Milliseconds ([int]$p[1])
            }
            Set-GameKeys $scans $false
            if ($lmb) { Set-LeftButton $false }
            Start-Sleep -Milliseconds 120
        }
    }
}
