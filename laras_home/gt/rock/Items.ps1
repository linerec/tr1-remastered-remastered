# Dumps the first N items of the running level: object id, anim state, position (items array = Lara's item,
# item 0 in GYM). Finds the item stride from the second item's position given as -X2/-Z2.
param([int]$N = 4, [int]$Stride = 0, [int]$X2 = 44544, [int]$Z2 = 48640)
$p = Get-Process tomb123 -ErrorAction Stop
$m = $p.Modules | Where-Object { $_.ModuleName -ieq 'tomb1_orig.dll' } | Select-Object -First 1
$base = $m.BaseAddress.ToInt64()
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class RkIt {
  [DllImport("kernel32.dll")] public static extern IntPtr OpenProcess(uint a, bool i, int pid);
  [DllImport("kernel32.dll")] public static extern bool ReadProcessMemory(IntPtr h, IntPtr at, byte[] b, int n, out int r);
}
"@
$h = [RkIt]::OpenProcess(0x10, $false, $p.Id)
function Read-Mem([long]$at, [int]$n) { $b = New-Object byte[] $n; $r = 0; [void][RkIt]::ReadProcessMemory($h, [IntPtr]$at, $b, $n, [ref]$r); return ,$b }
$it = [BitConverter]::ToInt64((Read-Mem ($base + 0x33EA90) 8), 0)
$b = Read-Mem $it 0x4000
if ($Stride -eq 0) {
    for ($o = 0x58 + 4; $o -lt 0x3FF0; $o += 4) {
        if ([BitConverter]::ToInt32($b, $o) -eq $X2 -and [BitConverter]::ToInt32($b, $o + 8) -eq $Z2) { $Stride = $o - 0x58; break }
    }
    "stride $Stride"
}
for ($k = 0; $k -lt $N; $k++) {
    $o = $k * $Stride
    $w = for ($j = 0; $j -lt 16; $j++) { [BitConverter]::ToInt16($b, $o + 0x0C + 2 * $j) }
    "item $k  words@0C: $($w -join ' ')  pos $([BitConverter]::ToInt32($b, $o + 0x58)) $([BitConverter]::ToInt32($b, $o + 0x5C)) $([BitConverter]::ToInt32($b, $o + 0x60))"
}
