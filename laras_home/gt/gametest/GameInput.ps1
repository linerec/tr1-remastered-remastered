# Helpers for driving the game window in a test: SendInput keys / mouse, a screenshot of the game window.
# Dot-source it:  . .\GameInput.ps1
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public static class TrrInput {
    [StructLayout(LayoutKind.Sequential)] struct MOUSEINPUT { public int dx, dy; public uint data, flags, time; public IntPtr extra; }
    [StructLayout(LayoutKind.Sequential)] struct KEYBDINPUT { public ushort vk, scan; public uint flags, time; public IntPtr extra; }
    [StructLayout(LayoutKind.Explicit)] struct UNION { [FieldOffset(0)] public MOUSEINPUT mi; [FieldOffset(0)] public KEYBDINPUT ki; }
    [StructLayout(LayoutKind.Sequential)] struct INPUT { public uint type; public UNION u; }
    [DllImport("user32.dll")] static extern uint SendInput(uint n, INPUT[] inputs, int size);
    [DllImport("user32.dll")] public static extern IntPtr FindWindow(string cls, string title);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);
    [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int left, top, right, bottom; }
    [StructLayout(LayoutKind.Sequential)] public struct POINT { public int x, y; }
    static void Send(INPUT i) { SendInput(1, new INPUT[] { i }, Marshal.SizeOf(typeof(INPUT))); }
    public static void Key(ushort scan, bool up) {
        INPUT i = new INPUT(); i.type = 1; i.u.ki.scan = scan; i.u.ki.flags = 0x0008u | (up ? 0x0002u : 0u); Send(i);
    }
    public static void KeyExt(ushort scan, bool up) {   // arrows, Home, ...: scancode with the extended flag
        INPUT i = new INPUT(); i.type = 1; i.u.ki.scan = scan; i.u.ki.flags = 0x0008u | 0x0001u | (up ? 0x0002u : 0u); Send(i);
    }
    public static void Vk(ushort vk, bool up) {
        INPUT i = new INPUT(); i.type = 1; i.u.ki.vk = vk; i.u.ki.flags = up ? 0x0002u : 0u; Send(i);
    }
    public static void Mouse(int dx, int dy, uint flags) {
        INPUT i = new INPUT(); i.type = 0; i.u.mi.dx = dx; i.u.mi.dy = dy; i.u.mi.flags = flags; Send(i);
    }
    public static void Wheel(int delta) {
        INPUT i = new INPUT(); i.type = 0; i.u.mi.data = unchecked((uint)delta); i.u.mi.flags = 0x0800; Send(i);
    }
}
"@
[void][TrrInput]::SetProcessDPIAware()

function Get-GameWindow { [TrrInput]::FindWindow('TombWnd', [NullString]::Value) }

function Set-GameFocus {
    $h = Get-GameWindow
    if ($h -ne [IntPtr]::Zero) { [void][TrrInput]::SetForegroundWindow($h) }
    return $h
}

function Send-GameVk([uint16]$Vk, [int]$HoldMs = 80) {
    [TrrInput]::Vk($Vk, $false); Start-Sleep -Milliseconds $HoldMs; [TrrInput]::Vk($Vk, $true)
}

function Send-GameKey([uint16]$Scan, [int]$HoldMs = 80) {
    [TrrInput]::Key($Scan, $false); Start-Sleep -Milliseconds $HoldMs; [TrrInput]::Key($Scan, $true)
}

# Relative mouse movement in steps (so the game sees it over several polls).
function Move-GameMouse([int]$Dx, [int]$Dy, [int]$Steps = 10, [int]$StepMs = 30) {
    for ($i = 0; $i -lt $Steps; $i++) { [TrrInput]::Mouse([int]($Dx / $Steps), [int]($Dy / $Steps), 0x0001); Start-Sleep -Milliseconds $StepMs }
}

function Set-MiddleButton([bool]$Down) { [TrrInput]::Mouse(0, 0, $(if ($Down) { 0x0020 } else { 0x0040 })) }
function Set-RightButton([bool]$Down) { [TrrInput]::Mouse(0, 0, $(if ($Down) { 0x0008 } else { 0x0010 })) }
function Set-LeftButton([bool]$Down) { [TrrInput]::Mouse(0, 0, $(if ($Down) { 0x0002 } else { 0x0004 })) }

# Hold scancode keys down / let them go (several at once: W+A to run diagonally, ...).
function Set-GameKeys([uint16[]]$Scans, [bool]$Down) { foreach ($s in $Scans) { [TrrInput]::Key($s, -not $Down) } }

# The TRR menu (Home): move down `Down` rows from the current selection and toggle that entry.
function Switch-TrrMenuEntry([int]$Down) {
    Send-GameVk 0x24 100; Start-Sleep -Milliseconds 400
    for ($i = 0; $i -lt $Down; $i++) { Send-GameVk 0x32 60; Start-Sleep -Milliseconds 120 }
    Send-GameVk 0x36 80; Start-Sleep -Milliseconds 300
    Send-GameVk 0x24 100; Start-Sleep -Milliseconds 400
}

# A burst of screenshots (to catch a short moment such as a hit marker).
function Save-GameShotBurst([string]$Prefix, [int]$Count, [int]$GapMs) {
    for ($i = 0; $i -lt $Count; $i++) { [void](Save-GameShot ("{0}_{1:D2}.png" -f $Prefix, $i)); Start-Sleep -Milliseconds $GapMs }
}

function Save-GameShot([string]$Path) {
    $h = Get-GameWindow
    if ($h -eq [IntPtr]::Zero) { return $false }
    $r = New-Object TrrInput+RECT
    [void][TrrInput]::GetClientRect($h, [ref]$r)
    $p = New-Object TrrInput+POINT
    [void][TrrInput]::ClientToScreen($h, [ref]$p)
    $w = $r.right - $r.left; $hh = $r.bottom - $r.top
    if ($w -le 0 -or $hh -le 0) { return $false }
    $bmp = New-Object System.Drawing.Bitmap $w, $hh
    $gr = [System.Drawing.Graphics]::FromImage($bmp)
    $gr.CopyFromScreen($p.x, $p.y, 0, 0, $bmp.Size)
    $bmp.Save($Path, [System.Drawing.Imaging.ImageFormat]::Png)
    $gr.Dispose(); $bmp.Dispose()
    return $true
}
