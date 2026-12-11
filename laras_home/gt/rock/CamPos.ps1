# Camera position / room / target and Lara's position, read from the running game.
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class RkCam {
  [DllImport("kernel32.dll")] public static extern IntPtr OpenProcess(uint a, bool i, int pid);
  [DllImport("kernel32.dll")] public static extern bool ReadProcessMemory(IntPtr h, IntPtr at, byte[] b, int n, out int r);
  [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
}
"@
$p = Get-Process tomb123 -ErrorAction Stop
$m = $p.Modules | Where-Object { $_.ModuleName -ieq 'tomb1_orig.dll' } | Select-Object -First 1
$base = $m.BaseAddress.ToInt64()
$h = [RkCam]::OpenProcess(0x10, $false, $p.Id)
$b = New-Object byte[] 0x40; $r = 0; [void][RkCam]::ReadProcessMemory($h, [IntPtr]($base + 0x420C40), $b, 0x40, [ref]$r)
"camera {0} {1} {2} room {3}  target {4} {5} {6} room {7}  type {8}" -f [BitConverter]::ToInt32($b,0), [BitConverter]::ToInt32($b,4), [BitConverter]::ToInt32($b,8), [BitConverter]::ToInt16($b,12), [BitConverter]::ToInt32($b,16), [BitConverter]::ToInt32($b,20), [BitConverter]::ToInt32($b,24), [BitConverter]::ToInt16($b,28), [BitConverter]::ToInt32($b,32)
[void][RkCam]::CloseHandle($h)
