# Moves Lara in the running game to (X, Y, Z) in room Room, facing Yaw degrees (0 = +z), relinking her
# from her old room's item list to the new one's (what ItemNewRoom does). For tests only; no save is touched.
param([int]$X, [int]$Y, [int]$Z, [int]$Room, [double]$Yaw = 0)
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class RkTp {
  [DllImport("kernel32.dll")] public static extern IntPtr OpenProcess(uint a, bool i, int pid);
  [DllImport("kernel32.dll")] public static extern bool ReadProcessMemory(IntPtr h, IntPtr at, byte[] b, int n, out int r);
  [DllImport("kernel32.dll")] public static extern bool WriteProcessMemory(IntPtr h, IntPtr at, byte[] b, int n, out int r);
  [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
  [DllImport("ntdll.dll")] public static extern int NtSuspendProcess(IntPtr h);
  [DllImport("ntdll.dll")] public static extern int NtResumeProcess(IntPtr h);
}
"@
$p = Get-Process tomb123 -ErrorAction Stop
$m = $p.Modules | Where-Object { $_.ModuleName -ieq 'tomb1_orig.dll' } | Select-Object -First 1
$base = $m.BaseAddress.ToInt64()
$h = [RkTp]::OpenProcess(0x838, $false, $p.Id)   # VM_OPERATION | VM_READ | VM_WRITE | SUSPEND_RESUME
# the game is frozen while Lara moves, so no frame sees half of the new position (she fell to her death once)
[void][RkTp]::NtSuspendProcess($h)
try {
function Read-Mem([long]$at, [int]$n) { $b = New-Object byte[] $n; $r = 0; [void][RkTp]::ReadProcessMemory($h, [IntPtr]$at, $b, $n, [ref]$r); return ,$b }
function Write-Mem([long]$at, [byte[]]$b) { $r = 0; if (-not [RkTp]::WriteProcessMemory($h, [IntPtr]$at, $b, $b.Length, [ref]$r)) { throw "write failed at $at" } }
function I16([long]$at) { [BitConverter]::ToInt16((Read-Mem $at 2), 0) }
$lara  = [BitConverter]::ToInt64((Read-Mem ($base + 0x33EA90) 8), 0)
$items = [BitConverter]::ToInt64((Read-Mem ($base + 0x420D78) 8), 0)
$rooms = [BitConverter]::ToInt64((Read-Mem ($base + 0x420D68) 8), 0)
$idx = [int](($lara - $items) / 0xE50)
$old = I16 ($lara + 0x1C)
$count = I16 ($base + 0x420C30)
if ($Room -lt 0 -or $Room -ge $count) { throw "no room $Room here (0..$($count - 1)): nothing moved" }
"lara item $idx, room $old -> $Room"
# unlink from the old room's list
$head = $rooms + $old * 0xA8 + 0x60
$myNext = I16 ($lara + 0x1E)
$n = I16 $head
if ($n -eq $idx) { Write-Mem $head ([BitConverter]::GetBytes([int16]$myNext)) }
else {
  $guard = 0
  while ($n -ge 0 -and $guard -lt 2048) {
    $it = $items + $n * 0xE50
    $nx = I16 ($it + 0x1E)
    if ($nx -eq $idx) { Write-Mem ($it + 0x1E) ([BitConverter]::GetBytes([int16]$myNext)); break }
    $n = $nx; $guard++
  }
}
# position, yaw, room, then link at the head of the new room's list
Write-Mem ($lara + 0x58) ([byte[]]([BitConverter]::GetBytes([int32]$X) + [BitConverter]::GetBytes([int32]$Y) + [BitConverter]::GetBytes([int32]$Z)))
Write-Mem ($lara + 0x66) ([BitConverter]::GetBytes([uint16]([math]::Round($Yaw * 65536 / 360) % 65536)))
Write-Mem ($lara + 0x1C) ([BitConverter]::GetBytes([int16]$Room))
$nhead = $rooms + $Room * 0xA8 + 0x60
Write-Mem ($lara + 0x1E) ([BitConverter]::GetBytes([int16](I16 $nhead)))
Write-Mem $nhead ([BitConverter]::GetBytes([int16]$idx))
# the camera (GAME_VECTOR x,y,z,room at +0x420C40, target at +0x420C50) goes just above her, in her room,
# so it does not keep drawing from the room it was in before the jump
Write-Mem ($base + 0x420C40) ([byte[]]([BitConverter]::GetBytes([int32]$X) + [BitConverter]::GetBytes([int32]($Y - 700)) + [BitConverter]::GetBytes([int32]$Z) + [BitConverter]::GetBytes([int16]$Room)))
Write-Mem ($base + 0x420C50) ([byte[]]([BitConverter]::GetBytes([int32]$X) + [BitConverter]::GetBytes([int32]($Y - 500)) + [BitConverter]::GetBytes([int32]$Z) + [BitConverter]::GetBytes([int16]$Room)))
} finally { [void][RkTp]::NtResumeProcess($h) }
[void][RkTp]::CloseHandle($h)
'moved'
