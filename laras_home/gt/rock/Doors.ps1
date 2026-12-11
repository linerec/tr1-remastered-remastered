# Lists a room's portals in the running game (room struct stride 0xA8 at tomb1_orig +0x420D68; +0x08 = door
# list: int16 count, then 16 int16 per door: room, normal x y z, 4 vertices x y z, room-relative).
# With -Door/-Axis/-From/-To it rewrites every vertex coordinate of that door equal to From (room-relative) to To.
param([int]$Room, [int]$Door = -1, [string]$Axis = 'x', [int]$From = 0, [int]$To = 0)
$p = Get-Process tomb123 -ErrorAction Stop
$m = $p.Modules | Where-Object { $_.ModuleName -ieq 'tomb1_orig.dll' } | Select-Object -First 1
$base = $m.BaseAddress.ToInt64()
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class RkDr {
  [DllImport("kernel32.dll")] public static extern IntPtr OpenProcess(uint a, bool i, int pid);
  [DllImport("kernel32.dll")] public static extern bool ReadProcessMemory(IntPtr h, IntPtr at, byte[] b, int n, out int r);
  [DllImport("kernel32.dll")] public static extern bool WriteProcessMemory(IntPtr h, IntPtr at, byte[] b, int n, out int r);
  [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
}
"@
$h = [RkDr]::OpenProcess(0x38, $false, $p.Id)
function Read-Mem([long]$at, [int]$n) { $b = New-Object byte[] $n; $r = 0; [void][RkDr]::ReadProcessMemory($h, [IntPtr]$at, $b, $n, [ref]$r); return ,$b }
$rooms = [BitConverter]::ToInt64((Read-Mem ($base + 0x420D68) 8), 0)
$rs = Read-Mem ($rooms + 0xA8 * $Room) 0xA8
$doors = [BitConverter]::ToInt64($rs, 8)
$rx = [BitConverter]::ToInt32($rs, 0x28); $rz = [BitConverter]::ToInt32($rs, 0x30)
if ($doors -eq 0) { "room $Room has no portals"; return }
$n = [BitConverter]::ToInt16((Read-Mem $doors 2), 0)
"room $Room at $rx,$rz : $n portals"
for ($d = 0; $d -lt $n; $d++) {
    $at = $doors + 2 + 32 * $d
    $b = Read-Mem $at 32
    $s = for ($k = 0; $k -lt 16; $k++) { [BitConverter]::ToInt16($b, 2 * $k) }
    "  [$d] -> $($s[0])  n $($s[1]) $($s[2]) $($s[3])  v " + (($s[4..15]) -join ' ')
    if ($d -eq $Door) {
        $ai = @{ x = 0; y = 1; z = 2 }[$Axis]
        for ($v = 0; $v -lt 4; $v++) {
            $k = 4 + 3 * $v + $ai
            if ($s[$k] -eq $From) { $s[$k] = [int16]$To }
        }
        $nb = New-Object byte[] 32
        for ($k = 0; $k -lt 16; $k++) { [BitConverter]::GetBytes([int16]$s[$k]).CopyTo($nb, 2 * $k) }
        $w = 0; [void][RkDr]::WriteProcessMemory($h, [IntPtr]$at, $nb, 32, [ref]$w)
        "  [$d] now v " + (($s[4..15]) -join ' ')
    }
}
[void][RkDr]::CloseHandle($h)
