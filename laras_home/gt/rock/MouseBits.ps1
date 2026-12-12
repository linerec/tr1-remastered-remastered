# Hold a mouse button (left/right/middle) for a moment and print the game's input word while it is held.
param([string]$Button = 'left', [int]$Ms = 300)
$gt = (Join-Path $PSScriptRoot "..\gametest")
. "$gt\GameInput.ps1"
[void](Set-GameFocus); Start-Sleep -Milliseconds 300
$f = @{ left = { param($d) Set-LeftButton $d }; right = { param($d) Set-RightButton $d }; middle = { param($d) Set-MiddleButton $d } }[$Button]
& $f $true
Start-Sleep -Milliseconds ($Ms / 2)
& (Join-Path $PSScriptRoot "Iface.ps1")
Start-Sleep -Milliseconds ($Ms / 2)
& $f $false
