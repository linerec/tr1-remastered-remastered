# Close the game, optionally install a proxy DLL, start the game and go into Lara's Home (level 0).
param([string]$Dll = "")
$game = "D:\SteamLibrary\steamapps\common\Tomb Raider I-III Remastered"
$p = Get-Process tomb123 -ErrorAction SilentlyContinue
if ($p) { [void]$p.CloseMainWindow(); [void]$p.WaitForExit(15000) }
$p = Get-Process tomb123 -ErrorAction SilentlyContinue
if ($p) { Stop-Process -Id $p.Id -Force; Start-Sleep 2 }
if ($Dll) { Copy-Item $Dll "$game\1\tomb1.dll" -Force; "installed " + (Get-FileHash "$game\1\tomb1.dll").Hash.Substring(0, 8) }
& (Join-Path $PSScriptRoot "Launch.ps1") | Out-Null
Start-Sleep 8
$gt = (Join-Path $PSScriptRoot "..\gametest")
. "$gt\GameInput.ps1"
for ($i = 0; $i -lt 6; $i++) {
    [void](Set-GameFocus); Start-Sleep -Milliseconds 300
    Send-GameKey 0x1C 120
    Start-Sleep -Seconds 6
    $s = & (Join-Path $PSScriptRoot "LaraPos.ps1")
    if ($s -match '^level 0 ' -and $s -notmatch 'lara 0 0 0') { "in Lara's Home after $($i + 1) Enter(s): $s"; exit 0 }
}
"not in Lara's Home: $s"
exit 1
