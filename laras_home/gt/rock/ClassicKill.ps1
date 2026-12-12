# Test only: collapses a room's classic quads and triangles in the running game (vertex indices -> 0), so its
# classic geometry draws nothing. Room data at room+0x00: int16 nverts, nverts * 4 int16, nquads, 5 int16 each,
# ntris, 4 int16 each. Prints the counts so they can be checked against the PHD first.
param([int]$Room, [switch]$Apply)
$p = Get-Process tomb123 -ErrorAction Stop
$m = $p.Modules | Where-Object { $_.ModuleName -ieq 'tomb1_orig.dll' } | Select-Object -First 1
$base = $m.BaseAddress.ToInt64()
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class RkCk {
  [DllImport("kernel32.dll")] public static extern IntPtr OpenProcess(uint a, bool i, int pid);
  [DllImport("kernel32.dll")] public static extern bool ReadProcessMemory(IntPtr h, IntPtr at, byte[] b, int n, out int r);
  [DllImport("kernel32.dll")] public static extern bool WriteProcessMemory(IntPtr h, IntPtr at, byte[] b, int n, out int r);
  [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
}
"@
$h = [RkCk]::OpenProcess(0x38, $false, $p.Id)
function Read-Mem([long]$at, [int]$n) { $b = New-Object byte[] $n; $r = 0; [void][RkCk]::ReadProcessMemory($h, [IntPtr]$at, $b, $n, [ref]$r); return ,$b }
$rooms = [BitConverter]::ToInt64((Read-Mem ($base + 0x420D68) 8), 0)
$rs = Read-Mem ($rooms + 0xA8 * $Room) 0xA8
$data = [BitConverter]::ToInt64($rs, 0)
$dump = Read-Mem $data 80
"raw: " + ((0..39 | ForEach-Object { [BitConverter]::ToInt16($dump, 2 * $_) }) -join ' ')
$nv = [BitConverter]::ToInt16((Read-Mem $data 2), 0)
$v0 = Read-Mem ($data + 4) 8
$qa = $data + 4 + 16 * $nv
$qd = Read-Mem $qa 48
"quad raw: " + ((0..23 | ForEach-Object { [BitConverter]::ToInt16($qd, 2 * $_) }) -join ' ')
$nq = [BitConverter]::ToInt16((Read-Mem $qa 2), 0)
$q0 = Read-Mem ($qa + 2) 10
$ta = $qa + 2 + 10 * $nq
$nt = [BitConverter]::ToInt16((Read-Mem $ta 2), 0)
"room $Room verts $nv first $([BitConverter]::ToInt16($v0,0)) $([BitConverter]::ToInt16($v0,2)) $([BitConverter]::ToInt16($v0,4))  quads $nq first $([BitConverter]::ToInt16($q0,0)) $([BitConverter]::ToInt16($q0,2)) .. tex $([BitConverter]::ToInt16($q0,8))  tris $nt"
if ($Apply) {
    $w = 0
    $zq = New-Object byte[] (10 * $nq)
    for ($i = 0; $i -lt $nq; $i++) { $old = Read-Mem ($qa + 2 + 10 * $i + 8) 2; $old.CopyTo($zq, 10 * $i + 8) }
    [void][RkCk]::WriteProcessMemory($h, [IntPtr]($qa + 2), $zq, $zq.Length, [ref]$w)
    $zt = New-Object byte[] (8 * $nt)
    for ($i = 0; $i -lt $nt; $i++) { $old = Read-Mem ($ta + 2 + 8 * $i + 6) 2; $old.CopyTo($zt, 8 * $i + 6) }
    [void][RkCk]::WriteProcessMemory($h, [IntPtr]($ta + 2), $zt, $zt.Length, [ref]$w)
    "collapsed $nq quads and $nt triangles"
}
[void][RkCk]::CloseHandle($h)
