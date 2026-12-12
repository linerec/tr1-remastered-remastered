# Lara's position, yaw (degrees: 0 = +z north, 90 = +x east), room and water status, read from the running game.
param([double]$ToX = [double]::NaN, [double]$ToZ = [double]::NaN)
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class RkMem2 {
  [DllImport("kernel32.dll")] public static extern IntPtr OpenProcess(uint a, bool i, int pid);
  [DllImport("kernel32.dll")] public static extern bool ReadProcessMemory(IntPtr h, IntPtr at, byte[] b, int n, out int r);
  [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
}
"@
$p = Get-Process tomb123 -ErrorAction Stop
$m = $p.Modules | Where-Object { $_.ModuleName -ieq 'tomb1_orig.dll' } | Select-Object -First 1
$base = $m.BaseAddress.ToInt64()
$h = [RkMem2]::OpenProcess(0x10, $false, $p.Id)
function Read-Bytes([long]$at, [int]$n) { $b = New-Object byte[] $n; $r = 0; [void][RkMem2]::ReadProcessMemory($h, [IntPtr]$at, $b, $n, [ref]$r); return ,$b }
$it = [BitConverter]::ToInt64((Read-Bytes ($base + 0x33EA90) 8), 0)
$b = Read-Bytes $it 0x70
$x = [BitConverter]::ToInt32($b, 0x58); $y = [BitConverter]::ToInt32($b, 0x5C); $z = [BitConverter]::ToInt32($b, 0x60)
$yaw = [BitConverter]::ToUInt16($b, 0x66) * 360.0 / 65536
$room = [BitConverter]::ToInt16($b, 0x1C)
$ws = [BitConverter]::ToInt16((Read-Bytes ($base + 0x33E8E0 + 0x0C) 2), 0)
$lvl = [BitConverter]::ToInt32((Read-Bytes ($base + 0x105AB8) 4), 0)
"level $lvl  lara $x $y $z  yaw {0:N0}  room $room  water $ws" -f $yaw
if (-not [double]::IsNaN($ToX)) {
    $dx = $ToX - $x; $dz = $ToZ - $z
    $want = [math]::Atan2($dx, $dz) * 180 / [math]::PI
    "to ($ToX, $ToZ): distance {0:N0}, heading {1:N0} (turn {2:N0})" -f [math]::Sqrt($dx * $dx + $dz * $dz), $want, ((($want - $yaw + 540) % 360) - 180)
}
[void][RkMem2]::CloseHandle($h)
