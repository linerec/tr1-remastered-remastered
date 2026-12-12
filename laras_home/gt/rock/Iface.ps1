# The game's control-scheme fields (IFACE at tomb1_orig+0x420D70): +0x854 flags (bit 2 = Modern Controls), +0x344 scheme,
# +0x6D0 pad scheme; and the input word.
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class RkMem4 {
  [DllImport("kernel32.dll")] public static extern IntPtr OpenProcess(uint a, bool i, int pid);
  [DllImport("kernel32.dll")] public static extern bool ReadProcessMemory(IntPtr h, IntPtr at, byte[] b, int n, out int r);
}
"@
$p = Get-Process tomb123 -ErrorAction Stop
$m = $p.Modules | Where-Object { $_.ModuleName -ieq 'tomb1_orig.dll' } | Select-Object -First 1
$base = $m.BaseAddress.ToInt64()
$h = [RkMem4]::OpenProcess(0x10, $false, $p.Id)
function Read-Bytes([long]$at, [int]$n) { $b = New-Object byte[] $n; $r = 0; [void][RkMem4]::ReadProcessMemory($h, [IntPtr]$at, $b, $n, [ref]$r); return ,$b }
$if = [BitConverter]::ToInt64((Read-Bytes ($base + 0x420D70) 8), 0)
"iface {0:X}  +854 0x{1:X}  +344 {2}  +6D0 {3}  input 0x{4:X}" -f $if, (Read-Bytes ($if + 0x854) 1)[0],
    [BitConverter]::ToInt32((Read-Bytes ($if + 0x344) 4), 0), [BitConverter]::ToInt32((Read-Bytes ($if + 0x6D0) 4), 0),
    [BitConverter]::ToUInt32((Read-Bytes ($base + 0x420A74) 4), 0)
