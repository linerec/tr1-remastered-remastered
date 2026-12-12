# Restart the game into Lara's Home and put Lara at (X, Y, Z) in Room facing Yaw, then screenshot.
# Steam's "동기화 불가" dialog, if it shows, is answered with its blue button (the user OK'd this on 12-08).
param([int]$X = 56832, [int]$Y = 2560, [int]$Z = 40448, [int]$Room = 11, [double]$Yaw = 90, [string]$Shot = 'home0')
$scr = $PSScriptRoot
$g = "D:\SteamLibrary\steamapps\common\Tomb Raider I-III Remastered"
$logf = "$g\1\trr.log"
Stop-Process -Name tomb123 -ErrorAction SilentlyContinue
Start-Sleep 4
$t0 = Get-Date
Start-Process -FilePath "$g\tomb123.exe" -WorkingDirectory $g
$up = $false
for ($i = 0; $i -lt 40; $i++) {
    Start-Sleep 2
    if (Get-Process tomb123 -ErrorAction SilentlyContinue | Where-Object { $_.MainWindowHandle -ne 0 }) { $up = $true; break }
    if ($i % 3 -eq 2) {
        $o = & "$scr\rock\SteamClick.ps1" -Click
        if ($o -match 'clicked') { 'steam dialog answered' }
    }
}
if (-not $up) { 'game did not start'; exit 1 }
# wait for a trr.log written after this launch
for ($i = 0; $i -lt 40; $i++) {
    if ((Test-Path $logf) -and (Get-Item $logf).LastWriteTime -gt $t0 -and (Select-String -Path $logf -Pattern 'start screen opened' -Quiet)) { break }
    Start-Sleep 1
}
Start-Sleep 2
& "$scr\rock\Place.ps1" | Out-Null
Start-Sleep 1
& "$scr\keys.ps1" -Keys Return -GapMs 1200 | Out-Null
for ($i = 0; $i -lt 20; $i++) {
    Start-Sleep 3
    if (-not (Get-Process tomb123 -ErrorAction SilentlyContinue)) { 'game exited'; exit 1 }
    if (Select-String -Path $logf -Pattern '\+0x8DBB \(a level\)' -Quiet) { break }
    & "$scr\keys.ps1" -Keys Return -GapMs 1200 | Out-Null
}
Start-Sleep 5
& "$scr\rock\LaraPos.ps1"
if ($Room -ge 0) {
    & "$scr\rock\Teleport.ps1" -X $X -Y $Y -Z $Z -Room $Room -Yaw $Yaw
    Start-Sleep 3
}
& "$scr\rock\Step.ps1" "shot:$Shot"
Select-String -Path $logf -Pattern 'GL error|failed|error' | Select-Object -Last 8 | ForEach-Object { $_.Line }
