# Put Lara (already in the right room) at a position in a given state and animation, for tests only:
# state, goal = State; anim = Anim at its first frame + FrameOffset; speed / fall speed 0, not airborne.
param([int]$X, [int]$Y, [int]$Z, [double]$Yaw, [int]$State, [int]$Anim, [int]$FrameOffset = 0)
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class RkSet {
  [DllImport("kernel32.dll")] public static extern IntPtr OpenProcess(uint a, bool i, int pid);
  [DllImport("kernel32.dll")] public static extern bool ReadProcessMemory(IntPtr h, IntPtr at, byte[] b, int n, out int r);
  [DllImport("kernel32.dll")] public static extern bool WriteProcessMemory(IntPtr h, IntPtr at, byte[] b, int n, out int r);
  [DllImport("ntdll.dll")] public static extern int NtSuspendProcess(IntPtr h);
  [DllImport("ntdll.dll")] public static extern int NtResumeProcess(IntPtr h);
}
"@
$p = Get-Process tomb123 -ErrorAction Stop
$m = $p.Modules | Where-Object { $_.ModuleName -ieq 'tomb1_orig.dll' } | Select-Object -First 1
$base = $m.BaseAddress.ToInt64()
$h = [RkSet]::OpenProcess(0x838, $false, $p.Id)
function Read-Bytes([long]$at, [int]$n) { $b = New-Object byte[] $n; $r = 0; [void][RkSet]::ReadProcessMemory($h, [IntPtr]$at, $b, $n, [ref]$r); return ,$b }
function Write-Bytes([long]$at, [byte[]]$b) { $r = 0; [void][RkSet]::WriteProcessMemory($h, [IntPtr]$at, $b, $b.Length, [ref]$r) }
[void][RkSet]::NtSuspendProcess($h)
try {
    $it = [BitConverter]::ToInt64((Read-Bytes ($base + 0x33EA90) 8), 0)
    $anims = [BitConverter]::ToInt64((Read-Bytes ($base + 0x420D80) 8), 0)
    $fb = [BitConverter]::ToInt16((Read-Bytes ($anims + $Anim * 0x28 + 0x14) 2), 0)
    Write-Bytes ($it + 0x58) ([BitConverter]::GetBytes([int32]$X))
    Write-Bytes ($it + 0x5C) ([BitConverter]::GetBytes([int32]$Y))
    Write-Bytes ($it + 0x60) ([BitConverter]::GetBytes([int32]$Z))
    Write-Bytes ($it + 0x66) ([BitConverter]::GetBytes([uint16]([math]::Round($Yaw * 65536 / 360) % 65536)))
    Write-Bytes ($it + 0x12) ([BitConverter]::GetBytes([int16]$State))
    Write-Bytes ($it + 0x14) ([BitConverter]::GetBytes([int16]$State))
    Write-Bytes ($it + 0x18) ([BitConverter]::GetBytes([int16]$Anim))
    Write-Bytes ($it + 0x1A) ([BitConverter]::GetBytes([int16]($fb + $FrameOffset)))
    Write-Bytes ($it + 0x22) ([BitConverter]::GetBytes([int16]0))
    Write-Bytes ($it + 0x24) ([BitConverter]::GetBytes([int16]0))
    $fl = [BitConverter]::ToUInt16((Read-Bytes ($it + 0x1E4) 2), 0)
    Write-Bytes ($it + 0x1E4) ([BitConverter]::GetBytes([uint16]($fl -band 0xFFF7)))
    "set: state $State anim $Anim frame $($fb + $FrameOffset) at $X $Y $Z yaw $Yaw"
} finally { [void][RkSet]::NtResumeProcess($h) }
