# Test only: edits HD draw records of rooms in the running game. Room struct (stride 0xA8 at [base+0x420D68]):
# +0x78 int record count, +0x80 record pointer, 0x2C per record: type, 4 floats, then (start, count) for passes 0..2.
# -List "r,k r,k ..." picks records (room -1 = the TRG sky room). -Op show | zero0 (hide pass 0) | move01 (pass 0 -> pass 1) | type:N (set type).
param([string]$List, [string]$Op = 'show')
$p = Get-Process tomb123 -ErrorAction Stop
$m = $p.Modules | Where-Object { $_.ModuleName -ieq 'tomb1_orig.dll' } | Select-Object -First 1
$base = $m.BaseAddress.ToInt64()
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class RkHd {
  [DllImport("kernel32.dll")] public static extern IntPtr OpenProcess(uint a, bool i, int pid);
  [DllImport("kernel32.dll")] public static extern bool ReadProcessMemory(IntPtr h, IntPtr at, byte[] b, int n, out int r);
  [DllImport("kernel32.dll")] public static extern bool WriteProcessMemory(IntPtr h, IntPtr at, byte[] b, int n, out int r);
  [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
}
"@
$h = [RkHd]::OpenProcess(0x38, $false, $p.Id)
function Read-Mem([long]$at, [int]$n) { $b = New-Object byte[] $n; $r = 0; [void][RkHd]::ReadProcessMemory($h, [IntPtr]$at, $b, $n, [ref]$r); return ,$b }
function Write-Mem([long]$at, [byte[]]$b) { $w = 0; [void][RkHd]::WriteProcessMemory($h, [IntPtr]$at, $b, $b.Length, [ref]$w) }
$rooms = [BitConverter]::ToInt64((Read-Mem ($base + 0x420D68) 8), 0)
foreach ($pair in $List.Split(' ', [StringSplitOptions]::RemoveEmptyEntries)) {
    $r, $k = $pair.Split(',') | ForEach-Object { [int]$_ }
    if ($r -lt 0) { $rs = Read-Mem ([BitConverter]::ToInt64((Read-Mem ($base + 0x2FFEA8) 8), 0)) 0xA8 }   # -1 = TRG sky room
    else { $rs = Read-Mem ($rooms + 0xA8 * $r) 0xA8 }
    $n = [BitConverter]::ToInt32($rs, 0x78); $ptr = [BitConverter]::ToInt64($rs, 0x80)
    if ($k -ge $n) { "room $r has $n records, no $k"; continue }
    $at = $ptr + 0x2C * $k
    $rec = Read-Mem $at 0x2C
    $v = 0..10 | ForEach-Object { [BitConverter]::ToInt32($rec, 4 * $_) }
    $before = "type $($v[0]) p0 $($v[5])+$($v[6]) p1 $($v[7])+$($v[8]) p2 $($v[9])+$($v[10])"
    switch -Regex ($Op) {
        '^zero0$' { $v[6] = 0 }
        '^move01$' { if ($v[8] -eq 0) { $v[7] = $v[5]; $v[8] = $v[6]; $v[6] = 0 } }
        '^type:(\d+)$' { $v[0] = [int]$Matches[1] }
        '^zeroall$' { $v[6] = 0; $v[8] = 0; $v[10] = 0 }
        '^triple$' { $v[7] = $v[5]; $v[8] = $v[6]; $v[9] = $v[5]; $v[10] = $v[6] }       # draw pass-0 range in all 3 passes
        '^range:(\d+),(\d+)$' { $v[5] = [int]$Matches[1]; $v[6] = [int]$Matches[2] }          # pass-0 start,count
        '^single$' { $v[7] = $v[5] + $v[6]; $v[8] = 0; $v[9] = $v[5] + $v[6]; $v[10] = 0 }
        '^set:(\d+),(\d+),(\d+)$' { $v[6] = [int]$Matches[1]; $v[8] = [int]$Matches[2]; $v[10] = [int]$Matches[3] }
    }
    if ($Op -ne 'show') {
        $nb = New-Object byte[] 0x2C; [Array]::Copy($rec, $nb, 0x2C)
        foreach ($i in 0, 5, 6, 7, 8, 9, 10) { [BitConverter]::GetBytes([int]$v[$i]).CopyTo($nb, 4 * $i) }
        Write-Mem $at $nb
    }
    "room $r rec $k/$n  $before  ->  type $($v[0]) p0 $($v[5])+$($v[6]) p1 $($v[7])+$($v[8]) p2 $($v[9])+$($v[10])"
}
[void][RkHd]::CloseHandle($h)
