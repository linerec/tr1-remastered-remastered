# Start the game and put its window at 1600x1000 on the primary monitor; screenshot after it settles.
$gt = (Join-Path $PSScriptRoot "..\gametest")
. "$gt\GameInput.ps1"
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class RkWin {
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint f);
}
"@
$out = (Join-Path $PSScriptRoot "shots")
$game = "D:\SteamLibrary\steamapps\common\Tomb Raider I-III Remastered"
Start-Process -FilePath "$game\tomb123.exe" -WorkingDirectory $game
$h = [IntPtr]::Zero
for ($i = 0; $i -lt 60 -and $h -eq [IntPtr]::Zero; $i++) { Start-Sleep -Seconds 1; $h = Get-GameWindow }
if ($h -eq [IntPtr]::Zero) { 'no game window'; exit 1 }
Start-Sleep -Seconds 10
[void][RkWin]::SetWindowPos($h, [IntPtr]::Zero, 1120, 580, 1600, 1000, 0x0004 -bor 0x0040)
Start-Sleep -Seconds 2
[void](Set-GameFocus)
Start-Sleep -Milliseconds 500
[void](Save-GameShot "$out\launch.png")
'ready'
