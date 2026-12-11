# Prints the HD texture id list the game built for the current level (tomb1_orig.dll +0x314340, count u16 at +0x2E1044).
$p = Get-Process tomb123 -ErrorAction Stop
$m = $p.Modules | Where-Object { $_.ModuleName -ieq 'tomb1_orig.dll' } | Select-Object -First 1
$base = $m.BaseAddress.ToInt64()
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class RkTl {
  [DllImport("kernel32.dll")] public static extern IntPtr OpenProcess(uint a, bool i, int pid);
  [DllImport("kernel32.dll")] public static extern bool ReadProcessMemory(IntPtr h, IntPtr at, byte[] b, int n, out int r);
  [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
}
"@
$h = [RkTl]::OpenProcess(0x10, $false, $p.Id)
$b = New-Object byte[] 2; $r = 0
[void][RkTl]::ReadProcessMemory($h, [IntPtr]($base + 0x2E1044), $b, 2, [ref]$r)
$n = [BitConverter]::ToUInt16($b, 0)
$l = New-Object byte[] (2 * 400)
[void][RkTl]::ReadProcessMemory($h, [IntPtr]($base + 0x314340), $l, $l.Length, [ref]$r)
$ids = for ($i = 0; $i -lt [math]::Min($n + 4, 400); $i++) { [BitConverter]::ToUInt16($l, 2 * $i) }
"count $n"
($ids -join ' ')
[void][RkTl]::CloseHandle($h)
