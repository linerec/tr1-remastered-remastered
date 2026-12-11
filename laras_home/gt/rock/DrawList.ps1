# Prints the rooms the game drew last frame (tomb1_orig.dll: short list at +0x420AA0, count int at +0x420C34).
$p = Get-Process tomb123 -ErrorAction Stop
$m = $p.Modules | Where-Object { $_.ModuleName -ieq 'tomb1_orig.dll' } | Select-Object -First 1
$base = $m.BaseAddress.ToInt64()
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class RkDl {
  [DllImport("kernel32.dll")] public static extern IntPtr OpenProcess(uint a, bool i, int pid);
  [DllImport("kernel32.dll")] public static extern bool ReadProcessMemory(IntPtr h, IntPtr at, byte[] b, int n, out int r);
  [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
}
"@
$h = [RkDl]::OpenProcess(0x10, $false, $p.Id)
$b = New-Object byte[] 4; $r = 0
[void][RkDl]::ReadProcessMemory($h, [IntPtr]($base + 0x420C34), $b, 4, [ref]$r)
$n = [BitConverter]::ToInt32($b, 0)
$l = New-Object byte[] 512
[void][RkDl]::ReadProcessMemory($h, [IntPtr]($base + 0x420AA0), $l, 512, [ref]$r)
$rooms = for ($i = 0; $i -lt [math]::Min($n, 200); $i++) { [BitConverter]::ToInt16($l, 2 * $i) }
"drawn $n : " + ($rooms -join ' ')
[void][RkDl]::CloseHandle($h)
