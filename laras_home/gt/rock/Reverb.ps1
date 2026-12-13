# The engine's reverb now: its type, its amount (table 0, 4096, 6144, 16384, 32767) and the camera's room.
# -At "name,x,y,z,room;..." moves Lara to each place first (tests only, see Teleport.ps1).
param([string]$At = '', [int]$WaitMs = 1500)
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class RvMem {
  [DllImport("kernel32.dll")] public static extern IntPtr OpenProcess(uint a, bool i, int pid);
  [DllImport("kernel32.dll")] public static extern bool ReadProcessMemory(IntPtr h, IntPtr at, byte[] b, int n, out int r);
}
"@
$p = Get-Process tomb123 -ErrorAction Stop
$exe = $p.MainModule.BaseAddress.ToInt64()
$dll = ($p.Modules | Where-Object { $_.ModuleName -ieq 'tomb1_orig.dll' } | Select-Object -First 1).BaseAddress.ToInt64()
$h = [RvMem]::OpenProcess(0x10, $false, $p.Id)
function Get-Mem([long]$a, [int]$n) { $b = New-Object byte[] $n; $r = 0; [void][RvMem]::ReadProcessMemory($h, [IntPtr]$a, $b, $n, [ref]$r); return ,$b }
function Show-Reverb([string]$name) {
    $type = [BitConverter]::ToInt16((Get-Mem ($exe + 0xF0AF0) 2), 0)
    $amount = [BitConverter]::ToInt32((Get-Mem ($exe + 0x395F20) 4), 0)
    $room = [BitConverter]::ToInt16((Get-Mem ($dll + 0x420C4C) 2), 0)
    $rooms = [BitConverter]::ToInt64((Get-Mem ($dll + 0x420D68) 8), 0)
    $flags = [BitConverter]::ToUInt16((Get-Mem ($rooms + 0xA8 * $room + 0x66) 2), 0)
    "{0,-14} camera room {1,3} flags 0x{2:X4}  reverb type {3} amount {4}" -f $name, $room, $flags, $type, $amount
}
if (-not $At) { Show-Reverb 'now'; return }
foreach ($s in $At.Split(';')) {
    $f = $s.Split(',')
    & "$PSScriptRoot\Teleport.ps1" -X ([int]$f[1]) -Y ([int]$f[2]) -Z ([int]$f[3]) -Room ([int]$f[4]) -Yaw 0 | Out-Null
    Start-Sleep -Milliseconds $WaitMs
    Show-Reverb $f[0]
}
