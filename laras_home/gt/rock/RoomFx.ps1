# Test only: per-room pass-2 ranges (engine-built buffer) and flags. Room struct stride 0xA8 at [base+0x420D68]:
# +0x66 flags, +0x90 / +0x9C triplets {start, count, param} (index [base+0x420D64]).
# -Zero "r r r" sets those counts to 0 (both triplets) in memory.
param([string]$Zero = '', [switch]$All, [string]$Count = '', [string]$OrFlag = '')
$p = Get-Process tomb123 -ErrorAction Stop
$m = $p.Modules | Where-Object { $_.ModuleName -ieq 'tomb1_orig.dll' } | Select-Object -First 1
$base = $m.BaseAddress.ToInt64()
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class RkFx {
  [DllImport("kernel32.dll")] public static extern IntPtr OpenProcess(uint a, bool i, int pid);
  [DllImport("kernel32.dll")] public static extern bool ReadProcessMemory(IntPtr h, IntPtr at, byte[] b, int n, out int r);
  [DllImport("kernel32.dll")] public static extern bool WriteProcessMemory(IntPtr h, IntPtr at, byte[] b, int n, out int r);
  [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
}
"@
$h = [RkFx]::OpenProcess(0x38, $false, $p.Id)
function Read-Mem([long]$at, [int]$n) { $b = New-Object byte[] $n; $r = 0; [void][RkFx]::ReadProcessMemory($h, [IntPtr]$at, $b, $n, [ref]$r); return ,$b }
function Write-Mem([long]$at, [byte[]]$b) { $w = 0; [void][RkFx]::WriteProcessMemory($h, [IntPtr]$at, $b, $b.Length, [ref]$w) }
$rooms = [BitConverter]::ToInt64((Read-Mem ($base + 0x420D68) 8), 0)
$nrooms = [BitConverter]::ToInt16((Read-Mem ($base + 0x420D60) 2), 0)
$d64 = [BitConverter]::ToInt32((Read-Mem ($base + 0x420D64) 4), 0)
$cnt = [BitConverter]::ToInt32((Read-Mem ($base + 0x420C34) 4), 0)
$dl = Read-Mem ($base + 0x420AA0) (2 * $cnt)
$list = 0..($cnt - 1) | ForEach-Object { [BitConverter]::ToInt16($dl, 2 * $_) }
"rooms(0x420D60 as i16) $nrooms  d64 $d64  drawlist: $($list -join ' ')"
$zs = @($Zero.Split(' ', [StringSplitOptions]::RemoveEmptyEntries) | ForEach-Object { [int]$_ })
for ($r = 0; $r -lt 80; $r++) {
    $rs = Read-Mem ($rooms + 0xA8 * $r) 0xA8
    $fl = [BitConverter]::ToUInt16($rs, 0x66)
    $t0 = 0..2 | ForEach-Object { [BitConverter]::ToInt32($rs, 0x90 + 4 * $_) }
    $t1 = 0..2 | ForEach-Object { [BitConverter]::ToInt32($rs, 0x9C + 4 * $_) }
    $clip = 0x50, 0x52, 0x54, 0x56 | ForEach-Object { [BitConverter]::ToInt16($rs, $_) }
    if ($All -or $t0[1] -or $t1[1] -or ($list -contains $r)) {
        "room {0,2} flags {1:X4}  fx0 {2}+{3} p{4}  fx1 {5}+{6} p{7}  clip {8}{9}" -f $r, $fl, $t0[0], $t0[1], $t0[2], $t1[0], $t1[1], $t1[2], ($clip -join ','), $(if ($list -contains $r) { '  [drawn]' } else { '' })
    }
    if ($zs -contains $r) {
        Write-Mem ($rooms + 0xA8 * $r + 0x94) ([BitConverter]::GetBytes([int]0))
        Write-Mem ($rooms + 0xA8 * $r + 0xA0) ([BitConverter]::GetBytes([int]0))
        "  room $r fx counts zeroed"
    }
}
foreach ($t in $Count.Split(' ', [StringSplitOptions]::RemoveEmptyEntries)) {   # "room:count"
    $r, $c = $t.Split(':') | ForEach-Object { [int]$_ }
    Write-Mem ($rooms + 0xA8 * $r + 0x94) ([BitConverter]::GetBytes([int]$c)); Write-Mem ($rooms + 0xA8 * $r + 0xA0) ([BitConverter]::GetBytes([int]$c))
    "  room $r fx count -> $c"
}
foreach ($t in $OrFlag.Split(' ', [StringSplitOptions]::RemoveEmptyEntries)) {  # "room:hex"
    $r, $f = $t.Split(':'); $r = [int]$r; $f = [Convert]::ToUInt16($f, 16)
    $old = [BitConverter]::ToUInt16((Read-Mem ($rooms + 0xA8 * $r + 0x66) 2), 0)
    Write-Mem ($rooms + 0xA8 * $r + 0x66) ([BitConverter]::GetBytes([uint16]($old -bor $f)))
    "  room $r flags {0:X4} -> {1:X4}" -f $old, ($old -bor $f)
}
[void][RkFx]::CloseHandle($h)
