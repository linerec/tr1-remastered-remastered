# Builds build\tomb1.dll (the proxy DLL) with the MSVC x64 tools: Visual Studio 2022 or its Build Tools, with the
# "Desktop development with C++" workload. Run from any folder:
#   powershell -ExecutionPolicy Bypass -File build.ps1          # the DLL only
#   powershell -ExecutionPolicy Bypass -File build.ps1 -Test    # the DLL, then every offline test
# -Test builds and runs the logic tests (no game needed). When the game is installed it also runs the pre-flight
# harness: it loads the new DLL against a scratch copy of the game's original tomb1.dll. The game folder itself is
# never changed. -Game picks the game folder; by default it is found through Steam (or the TR123_GAME variable).
param([switch]$Test,
      [string]$Game = '')
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
New-Item -ItemType Directory -Force "$root\build" | Out-Null

function Find-VcVars {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $p = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if ($p) {
            $f = Join-Path ($p | Select-Object -First 1) 'VC\Auxiliary\Build\vcvars64.bat'
            if (Test-Path $f) { return $f }
        }
    }
    $f = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
    if (Test-Path $f) { return $f }
    throw 'MSVC x64 tools not found: install Visual Studio 2022 (or its Build Tools) with "Desktop development with C++"'
}
$vc = Find-VcVars

function Invoke-Vc([string]$line) {
    $f = "$root\build\_vc.cmd"
    # vcvars64 prints a harmless 'vswhere.exe not recognized' warning to stderr; swallow it in cmd
    Set-Content -Encoding ascii $f "@echo off`r`ncall `"$vc`" >nul 2>&1`r`n$line"
    $prev = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
    & cmd /c $f 2>&1 | ForEach-Object { "$_" }
    $rc = $LASTEXITCODE
    $ErrorActionPreference = $prev
    if ($rc -ne 0) { throw "command failed (exit $rc): $line" }
}

# Offline logic tests: each one links the mod sources it covers against a fake game in memory.
$tests = @(
    @('facing_logic_test', 'src\facing.cpp'),
    @('grab_aim_logic_test', 'src\grab.cpp src\aim.cpp'),
    @('aimfire_test', 'src\aimfire.cpp'),
    @('air_fire_test', 'src\featherfall.cpp src\jump.cpp src\fireproof.cpp'),
    @('kofont_test', 'src\kofont.cpp'),
    @('camera_test', 'src\camera.cpp'),
    @('noslide_hitfx_test', 'src\noslide.cpp src\hitfx.cpp src\god.cpp src\headshot.cpp'),
    @('headshot_test', 'src\hitfx.cpp src\headshot.cpp'),
    @('weapons_test', 'src\giveall.cpp src\superweapon.cpp')
)

Push-Location $root
try {
    Invoke-Vc 'ml64 /nologo /c /Cp /Fo build\stubs.obj src\stubs.asm'
    Invoke-Vc 'cl /nologo /O2 /MT /LD /W4 /EHsc /Fobuild\ /Fe:build\tomb1.dll src\proxy.cpp src\menu.cpp src\fly.cpp src\god.cpp src\air.cpp src\dash.cpp src\weapon.cpp src\jump.cpp src\camera.cpp src\facing.cpp src\grab.cpp src\aim.cpp src\kofont.cpp src\featherfall.cpp src\fireproof.cpp src\aimfire.cpp src\noslide.cpp src\hitfx.cpp src\sfx.cpp src\superweapon.cpp src\fxdraw.cpp src\giveall.cpp src\wmodel.cpp src\headshot.cpp src\autopilot.cpp build\stubs.obj /link /DEF:tomb1.def user32.lib gdi32.lib winmm.lib'
    Write-Host "built: $root\build\tomb1.dll"
    if (-not $Test) { return }

    $failed = @()
    foreach ($t in $tests) {
        $name = $t[0]
        Invoke-Vc "cl /nologo /MT /EHsc /W4 /Fobuild\ /Fe:build\$name.exe test\$name.cpp $($t[1]) /link user32.lib >build\cl.out || (type build\cl.out & exit /b 1)"
        $prev = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
        & cmd /c "build\$name.exe > build\$name.out 2>&1"
        $rc = $LASTEXITCODE
        $ErrorActionPreference = $prev
        $result = (Select-String -Path "build\$name.out" -Pattern 'RESULT|ALL PASS|FAIL' | Select-Object -Last 1).Line
        Write-Host ("test {0,-22} exit {1}  {2}" -f $name, $rc, $result)
        if ($rc -ne 0) { $failed += $name; Get-Content "build\$name.out" -Tail 20 }
    }
    if ($failed) { throw "tests failed: $($failed -join ', ')" }

    if (-not $Game) { $Game = $env:TR123_GAME }
    if (-not $Game) { . "$root\release\files\common.ps1"; $Game = Find-GameDir $root }
    $orig = $null
    if ($Game) {
        # The original may already be renamed to tomb1_orig.dll in the game folder.
        $orig = "$Game\1\tomb1_orig.dll"; if (-not (Test-Path $orig)) { $orig = "$Game\1\tomb1.dll" }
        if (-not (Test-Path $orig)) { $orig = $null }
    }
    if (-not $orig) { Write-Host 'harness skipped: the game was not found (pass -Game <folder> to run it)'; return }
    Invoke-Vc 'cl /nologo /MT /EHsc /W4 /Fobuild\ /Fe:build\harness.exe test\harness.cpp /link user32.lib psapi.lib'
    $t = "$root\build\scratch\1"
    Remove-Item -Recurse -Force "$root\build\scratch" -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force $t | Out-Null
    Copy-Item $orig "$t\tomb1_orig.dll"
    Copy-Item "$root\build\tomb1.dll" "$t\tomb1.dll"
    Copy-Item "$root\trmod.ini" "$t\trmod.ini"
    & "$root\build\harness.exe" $t
    $rc = $LASTEXITCODE
    Write-Host "--- trmod.log from harness run ---"
    Get-Content "$t\trmod.log"
    if ($rc -ne 0) { throw "harness failed" }
} finally { Pop-Location }
