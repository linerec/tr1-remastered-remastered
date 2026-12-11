import os
p = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'Teleport.ps1')
s = open(p, encoding='utf-8-sig').read()
s = s.replace('  [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);\n}',
 '  [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);\n'
 '  [DllImport("ntdll.dll")] public static extern int NtSuspendProcess(IntPtr h);\n'
 '  [DllImport("ntdll.dll")] public static extern int NtResumeProcess(IntPtr h);\n}', 1)
s = s.replace('$h = [RkTp]::OpenProcess(0x38, $false, $p.Id)   # VM_OPERATION | VM_READ | VM_WRITE',
 '$h = [RkTp]::OpenProcess(0x838, $false, $p.Id)   # VM_OPERATION | VM_READ | VM_WRITE | SUSPEND_RESUME\n'
 '# the game is frozen while Lara moves, so no frame sees half of the new position (she fell to her death once)\n'
 '[void][RkTp]::NtSuspendProcess($h)\n'
 'try {', 1)
s = s.replace('[void][RkTp]::CloseHandle($h)\n\'moved\'', '} finally { [void][RkTp]::NtResumeProcess($h) }\n[void][RkTp]::CloseHandle($h)\n\'moved\'')
s = s.replace("Write-Mem ($lara + 0x58) ([BitConverter]::GetBytes([int32]$X))\nWrite-Mem ($lara + 0x5C) ([BitConverter]::GetBytes([int32]$Y))\nWrite-Mem ($lara + 0x60) ([BitConverter]::GetBytes([int32]$Z))",
 "Write-Mem ($lara + 0x58) ([byte[]]([BitConverter]::GetBytes([int32]$X) + [BitConverter]::GetBytes([int32]$Y) + [BitConverter]::GetBytes([int32]$Z)))")
open(p, 'w', encoding='utf-8-sig').write(s)
print(s.count('NtSuspendProcess'), s.count('finally'), s.count('$Y)))'))
