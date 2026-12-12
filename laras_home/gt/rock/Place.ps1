# Puts the running game's window at 1600x1000 on the primary monitor, focuses it and screenshots it (game started by Steam).
$gt = (Join-Path $PSScriptRoot "..\gametest")
. "$gt\GameInput.ps1"
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class RkPl {
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint f);
}
"@
$out = (Join-Path $PSScriptRoot "shots")
$h = Get-GameWindow
if ($h -eq [IntPtr]::Zero) { 'no game window'; exit 1 }
[void][RkPl]::SetWindowPos($h, [IntPtr]::Zero, 1120, 580, 1600, 1000, 0x0004 -bor 0x0040)
Start-Sleep -Seconds 2
[void](Set-GameFocus)
Start-Sleep -Milliseconds 500
[void](Save-GameShot "$out\launch.png")
'ready'
