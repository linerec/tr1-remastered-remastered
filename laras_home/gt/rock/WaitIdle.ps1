# Waits until nobody has touched this PC's mouse or keyboard for $Seconds (or $MaxMinutes pass); prints the outcome.
param([int]$Seconds = 180, [int]$MaxMinutes = 28)
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class WiIdle {
  [StructLayout(LayoutKind.Sequential)] public struct LII { public uint cb; public uint t; }
  [DllImport("user32.dll")] public static extern bool GetLastInputInfo(ref LII i);
}
"@
$end = (Get-Date).AddMinutes($MaxMinutes)
while ((Get-Date) -lt $end) {
    $l = New-Object WiIdle+LII; $l.cb = 8
    [void][WiIdle]::GetLastInputInfo([ref]$l)
    $idle = ([Environment]::TickCount - $l.t) / 1000.0
    if ($idle -ge $Seconds) { "idle {0:N0} s: free" -f $idle; exit 0 }
    Start-Sleep 15
}
"still in use after $MaxMinutes min"
exit 1
