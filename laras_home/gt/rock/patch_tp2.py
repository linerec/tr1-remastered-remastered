import os
p = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'Teleport.ps1')
s = open(p, encoding='utf-8-sig').read()
anchor = "Write-Mem $nhead ([BitConverter]::GetBytes([int16]$idx))\n"
assert anchor in s
s = s.replace(anchor, anchor +
"# the camera (GAME_VECTOR x,y,z,room at +0x420C40, target at +0x420C50) goes just above her, in her room,\n"
"# so it does not keep drawing from the room it was in before the jump\n"
"Write-Mem ($base + 0x420C40) ([byte[]]([BitConverter]::GetBytes([int32]$X) + [BitConverter]::GetBytes([int32]($Y - 700)) + [BitConverter]::GetBytes([int32]$Z) + [BitConverter]::GetBytes([int16]$Room)))\n"
"Write-Mem ($base + 0x420C50) ([byte[]]([BitConverter]::GetBytes([int32]$X) + [BitConverter]::GetBytes([int32]($Y - 500)) + [BitConverter]::GetBytes([int32]$Z) + [BitConverter]::GetBytes([int16]$Room)))\n", 1)
open(p, 'w', encoding='utf-8-sig').write(s)
print('ok')
