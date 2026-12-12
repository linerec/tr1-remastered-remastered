param([string[]]$Keys = @('Return'), [int]$HoldMs = 80, [int]$GapMs = 400)
# Sends key presses (scan codes, SendInput) to the Tomb Raider window after bringing it to the front.
Add-Type @"
using System; using System.Text; using System.Runtime.InteropServices;
public class KK {
  [StructLayout(LayoutKind.Sequential)] public struct KI { public ushort vk, scan; public uint flags, time; public IntPtr extra; }
  [StructLayout(LayoutKind.Explicit, Size=40)] public struct IN { [FieldOffset(0)] public uint type; [FieldOffset(8)] public KI ki; }
  public delegate bool CB(IntPtr h, IntPtr p);
  [DllImport("user32.dll")] public static extern bool EnumWindows(CB cb, IntPtr p);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern uint SendInput(uint n, IN[] i, int size);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint code, uint type);
  public static IntPtr Find(string cls) {
    IntPtr found = IntPtr.Zero;
    EnumWindows((h, p) => { var s = new StringBuilder(256); GetClassName(h, s, 256);
      if (s.ToString() == cls && IsWindowVisible(h)) { found = h; return false; } return true; }, IntPtr.Zero);
    return found;
  }
  public static void Key(ushort vk, bool up, bool ext) {
    var i = new IN[1]; i[0].type = 1; i[0].ki.vk = vk; i[0].ki.scan = (ushort)MapVirtualKey(vk, 0);
    i[0].ki.flags = 8u | (up ? 2u : 0u) | (ext ? 1u : 0u); SendInput(1, i, 40);
  }
}
"@
$h = [KK]::Find("TombWnd")
if ($h -eq [IntPtr]::Zero) { "game window not found"; exit 1 }
[KK]::SetForegroundWindow($h) | Out-Null
Start-Sleep -Milliseconds 300
$map = @{ Add = 0x6B; Subtract = 0x6D; Num5 = 0x65; Return = 0x0D; Escape = 0x1B; Up = 0x26; Down = 0x28; Left = 0x25; Right = 0x27; Space = 0x20; Home = 0x24; Ctrl = 0x11; Alt = 0x12 }
foreach ($k in $Keys) {
  $vk = if ($map.ContainsKey($k)) { $map[$k] } else { [int][char]$k.ToUpper() }
  $ext = @('Up','Down','Left','Right','Home') -contains $k
  [KK]::Key([uint16]$vk, $false, $ext); Start-Sleep -Milliseconds $HoldMs; [KK]::Key([uint16]$vk, $true, $ext)
  Start-Sleep -Milliseconds $GapMs
}
"sent: $($Keys -join ',')"
