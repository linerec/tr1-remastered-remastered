# Small steps in the running game (Rough Rock tests), given as arguments:
#   key:<scan hex>:<ms>   hold a key (scancode: W 11, A 1E, S 1F, D 20, Space 39, Ctrl 1D, Enter 1C, Esc 01)
#   kx:<scan hex>:<ms>    hold an extended key (arrows: up 48, left 4B, right 4D, down 50)
#   vk:<vk hex>[:<ms>]    press a virtual key (F9 78, Esc 1B, Enter 0D)
#   svk:<vk hex>          Shift + virtual key
#   mouse:<dx>:<dy>       move the mouse (camera)
#   wait:<ms>
#   shot:<name>           screenshot to rock\shots\<name>.png
#   log:<n>               the last n "rock:" lines of trr.log
$gt = (Join-Path $PSScriptRoot "..\gametest")
. "$gt\GameInput.ps1"
$out = (Join-Path $PSScriptRoot "shots")
New-Item -ItemType Directory -Force $out | Out-Null
$logf = "D:\SteamLibrary\steamapps\common\Tomb Raider I-III Remastered\1\trr.log"
[void](Set-GameFocus)
Start-Sleep -Milliseconds 300
foreach ($a in $args) {
    $p = "$a".Split(':')
    switch ($p[0]) {
        'key'   { Set-GameKeys @([Convert]::ToUInt16($p[1], 16)) $true; Start-Sleep -Milliseconds ([int]$p[2]); Set-GameKeys @([Convert]::ToUInt16($p[1], 16)) $false; Start-Sleep -Milliseconds 150 }
        'kx'    { [TrrInput]::KeyExt([Convert]::ToUInt16($p[1], 16), $false); Start-Sleep -Milliseconds ([int]$p[2]); [TrrInput]::KeyExt([Convert]::ToUInt16($p[1], 16), $true); Start-Sleep -Milliseconds 150 }
        'vk'    { $ms = if ($p.Count -gt 2) { [int]$p[2] } else { 80 }; Send-GameVk ([Convert]::ToUInt16($p[1], 16)) $ms; Start-Sleep -Milliseconds 150 }
        'svk'   { Set-GameKeys @([uint16]0x2A) $true; Start-Sleep -Milliseconds 60; Send-GameVk ([Convert]::ToUInt16($p[1], 16)) 80; Start-Sleep -Milliseconds 60; Set-GameKeys @([uint16]0x2A) $false; Start-Sleep -Milliseconds 150 }
        'mouse' { Move-GameMouse ([int]$p[1]) ([int]$p[2]) 10 25; Start-Sleep -Milliseconds 150 }
        'wait'  { Start-Sleep -Milliseconds ([int]$p[1]) }
        'shot'  { [void](Save-GameShot "$out\$($p[1]).png") }
        'log'   { Select-String -Path $logf -Pattern 'rock:' | Select-Object -Last ([int]$p[1]) | ForEach-Object { $_.Line } }
    }
}
