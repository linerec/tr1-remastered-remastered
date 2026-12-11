# Screenshot tour of the running game: each stop "name,x,y,z,room,heading" teleports Lara, nudges her so the
# room renders (a teleport alone does not refresh it), turns the camera to the compass heading and screenshots.
param([string]$Stops)
$r = $PSScriptRoot
foreach ($s in $Stops.Split(";")) {
    $f = $s.Split(',')
    & "$r\Teleport.ps1" -X ([int]$f[1]) -Y ([int]$f[2]) -Z ([int]$f[3]) -Room ([int]$f[4]) -Yaw 0 | Out-Null
    Start-Sleep -Milliseconds 600
    & "$r\Step.ps1" key:11:120 wait:700 | Out-Null
    & "$r\CamAim.ps1" -Deg ([double]$f[5]) -Tol 5
    & "$r\Step.ps1" wait:900 "shot:$($f[0])" | Out-Null
    "$($f[0]) done"
}
