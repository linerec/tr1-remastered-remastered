# Builds build\tomb1.dll (the TRR proxy DLL) with the MSVC x64 tools: Visual Studio 2022 or its Build Tools, with the
# "Desktop development with C++" workload. Run from any folder:
#   powershell -ExecutionPolicy Bypass -File build.ps1          # the DLL only
#   powershell -ExecutionPolicy Bypass -File build.ps1 -Test    # the DLL, then every offline test
# -Test builds and runs the logic tests (no game needed). When the game is installed it also runs the pre-flight
# harness: it loads the new DLL against a scratch copy of the game's original tomb1.dll (and against a deliberately
# wrong one, which it must refuse). The game folder itself is never changed. -Game picks the game folder; by default
# it is found through Steam (or the TR123_GAME variable).
param([switch]$Test,
      [string]$Game = '')
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
New-Item -ItemType Directory -Force "$root\build" | Out-Null

& "$root\laras_home\world\catalog.ps1" -OutputDir "$root\build"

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

# The game folder (it has tomb123.exe and a '1' folder) in a Steam library, for the harness.
function Find-GameDir {
    $steam = $null
    foreach ($k in 'HKCU:\Software\Valve\Steam', 'HKLM:\SOFTWARE\WOW6432Node\Valve\Steam', 'HKLM:\SOFTWARE\Valve\Steam') {
        try {
            $v = Get-ItemProperty -Path $k -ErrorAction Stop
            if ($v.SteamPath) { $steam = $v.SteamPath } elseif ($v.InstallPath) { $steam = $v.InstallPath }
        } catch {}
        if ($steam) { break }
    }
    if (-not $steam) { return $null }
    $steam = $steam -replace '/', '\'
    $libs = @($steam)
    $vdf = Join-Path $steam 'steamapps\libraryfolders.vdf'
    if (Test-Path -LiteralPath $vdf) {
        foreach ($m in [regex]::Matches((Get-Content -LiteralPath $vdf -Raw), '"path"\s+"([^"]+)"')) {
            $libs += ($m.Groups[1].Value -replace '\\\\', '\')
        }
    }
    foreach ($l in ($libs | Select-Object -Unique)) {
        $d = Join-Path $l 'steamapps\common\Tomb Raider I-III Remastered'
        if ((Test-Path -LiteralPath "$d\tomb123.exe") -and (Test-Path -LiteralPath "$d\1")) { return $d }
    }
    return $null
}

# Offline logic tests: each one links the mod sources it covers against a fake game in memory.
$tests = @(
    @('home_parts_test', ''),  # Home rooms, lighting, grips and geometry
    @('selfbuild_test', 'src\selfbuild.cpp src\sha256.cpp src\model.cpp'),
    @('sha256_test', 'src\sha256.cpp'),
    @('facing_logic_test', 'src\facing.cpp'),
    @('grab_aim_logic_test', 'src\grab.cpp src\aim.cpp'),
    @('aimfire_test', 'src\aimfire.cpp'),
    @('fair_test', 'src\fair.cpp'),
    @('air_fire_test', 'src\featherfall.cpp src\jump.cpp src\fireproof.cpp'),
    @('kofont_test', 'src\kofont.cpp'),
    @('camera_test', 'src\camera.cpp'),
    @('noslide_hitfx_test', 'src\noslide.cpp src\hitfx.cpp src\god.cpp src\headshot.cpp'),
    @('headshot_test', 'src\hitfx.cpp src\headshot.cpp'),
    @('giveall_test', 'src\giveall.cpp'),
    @('flare_test', 'src\flare.cpp'),
    @('wheel_test', 'src\wheel.cpp src\model.cpp'),
    @('model_test', 'src\model.cpp'),
    @('relief_test', 'src\relief.cpp src\model.cpp'),
    @('map_test', 'src\map.cpp src\map_core.cpp'),
    @('menu_test', 'src\menu.cpp src\menu_draw.cpp src\gate.cpp src\ai_panel.cpp'),
    @('quest_test', 'src\quest_script.cpp src\quest_ui.cpp'),
    @('scene_skip_test', 'src\quest_script.cpp src\quest_ui.cpp src\gate.cpp'),
    @('sound_test', 'src\sound_mix.cpp src\vorbis.c src\engine_voice.cpp src\vehicle_audio.cpp test\sound_runtime.cpp'),
    @('bike_test', 'src\bike_sim.cpp src\engine_voice.cpp'),
    @('home_archive_test', ''),
    @('storyboard_test', ''),
    @('swap_test', ''),
    @('trg_size_test', ''),
    @('snow_tracks_test', ''),
    @('weather_test', ''),
    @('wide_tex_test', ''),
    @('spar_test', ''),
    @('traffic_test', ''),
    @('balance_response_test', ''),
    @('contact_ik_test', ''),
    @('motion_match_test', ''),
    @('vehicle_exchange_test', ''),
    @('driver_response_test', ''),
    @('grip_test', ''),
    @('prop_physics_test', ''),
    @('locomotion_test', ''),
    @('interaction_test', ''),
    @('encounter_test', ''),
    @('street_pose_test', ''),
    @('fall_test', ''),
    @('residents_test', ''),
    @('resident_actions_test', ''),
    @('cycle_test', 'src\bike_sim.cpp'),
    @('testctl_test', ''),
    @('sky_test', ''),
    @('ocean_test', ''),
    @('remote_mouse_test', ''),
    @('vehicle_test', 'src\vehicle_def.cpp src\vehicle_sim.cpp src\vehicle_damage.cpp src\vehicle_audio.cpp'),
    @('garage_test', 'src\vehicle_def.cpp src\vehicle_damage.cpp src\vehicle_garage.cpp'),
    @('vehicle_integration_test', 'src\vehicle_def.cpp src\vehicle_sim.cpp src\vehicle_damage.cpp src\vehicle_audio.cpp src\vehicle_garage.cpp src\vehicle_pool.cpp'),
    @('population_probe_test', 'src\population.cpp src\vehicle_def.cpp src\vehicle_sim.cpp src\vehicle_damage.cpp src\vehicle_garage.cpp src\vehicle_pool.cpp')
)

Push-Location $root
try {
    Invoke-Vc 'ml64 /nologo /c /Cp /Fo build\stubs.obj src\stubs.asm'
    # Production only. CRT asserts in stb_vorbis embed the absolute source path.
    # All offline tests below keep their assertions enabled.
    Invoke-Vc 'cl /nologo /std:c++17 /O2 /DNDEBUG /MT /LD /W4 /EHsc /Fobuild\ /Fe:build\tomb1.dll src\proxy.cpp src\selfbuild.cpp src\home_card.cpp src\sha256.cpp src\menu.cpp src\menu_draw.cpp src\fly.cpp src\god.cpp src\air.cpp src\dash.cpp src\weapon.cpp src\jump.cpp src\camera.cpp src\remote_mouse.cpp src\facing.cpp src\grab.cpp src\aim.cpp src\kofont.cpp src\featherfall.cpp src\fireproof.cpp src\aimfire.cpp src\noslide.cpp src\hitfx.cpp src\giveall.cpp src\headshot.cpp src\autopilot.cpp src\fair.cpp src\flare.cpp src\wheel.cpp src\model.cpp src\map.cpp src\map_core.cpp src\gate.cpp src\rock.cpp src\relief.cpp src\quest.cpp src\quest_script.cpp src\quest_ui.cpp src\lara_hd.cpp src\wide_tex.cpp src\testctl.cpp src\ai_panel.cpp src\climb.cpp src\bike.cpp src\bike_sim.cpp src\engine_voice.cpp src\sound.cpp src\sound_mix.cpp src\vorbis.c src\population.cpp src\vehicle_def.cpp src\vehicle_sim.cpp src\vehicle_damage.cpp src\vehicle_audio.cpp src\vehicle_garage.cpp src\vehicle_pool.cpp src\vehicle_rt.cpp src\editor.cpp build\stubs.obj /link /DEF:tomb1.def user32.lib gdi32.lib'
    Write-Host "built: $root\build\tomb1.dll"
    if (-not $Test) { return }

    $failed = @()
    foreach ($t in $tests) {
        $name = $t[0]
        $std = if ($name -in 'selfbuild_test','home_parts_test') { '/std:c++17' } else { '' }
        Invoke-Vc "cl /nologo $std /MT /EHsc /W4 /Fobuild\ /Fe:build\$name.exe test\$name.cpp $($t[1]) /link user32.lib >build\cl_$name.out || (type build\cl_$name.out & exit /b 1)"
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
    if (-not $Game) { $Game = Find-GameDir }
    $orig = $null
    if ($Game) {
        # The original may already be renamed to tomb1_orig.dll in the game folder.
        $orig = "$Game\1\tomb1_orig.dll"; if (-not (Test-Path $orig)) { $orig = "$Game\1\tomb1.dll" }
        if (-not (Test-Path $orig)) { $orig = $null }
    }
    if (-not $orig) { Write-Host 'harness skipped: the game was not found (pass -Game <folder> to run it)'; return }
    Invoke-Vc 'cl /nologo /MT /EHsc /W4 /Fobuild\ /Fe:build\harness.exe test\harness.cpp /link user32.lib psapi.lib'

    # 1. the supported original: the proxy must hook it
    $t = "$root\build\scratch\1"
    Remove-Item -Recurse -Force "$root\build\scratch" -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force $t | Out-Null
    Copy-Item $orig "$t\tomb1_orig.dll"
    Copy-Item "$root\build\tomb1.dll" "$t\tomb1.dll"
    # knock_off=1 so that the optional flying-heads hook is installed and checked too (it is off in the shipped ini)
    (Get-Content "$root\trr.ini" -Raw) -replace '(?m)^knock_off=0', 'knock_off=1' | Set-Content "$t\trr.ini" -Encoding ascii
    & "$root\build\harness.exe" $t
    $rc = $LASTEXITCODE
    Write-Host "--- trr.log from harness run ---"
    Get-Content "$t\trr.log"
    if ($rc -ne 0) { throw "harness failed" }

    # 2. an original that is not the supported build (one byte appended): the proxy must leave the game alone
    $b = "$root\build\scratch_bad\1"
    Remove-Item -Recurse -Force "$root\build\scratch_bad" -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force $b | Out-Null
    $bytes = [IO.File]::ReadAllBytes($orig) + [byte]0
    [IO.File]::WriteAllBytes("$b\tomb1_orig.dll", $bytes)
    Copy-Item "$root\build\tomb1.dll" "$b\tomb1.dll"
    Copy-Item "$root\trr.ini" "$b\trr.ini"
    & "$root\build\harness.exe" $b refuse
    $rc = $LASTEXITCODE
    Write-Host "--- trr.log from the refusal run ---"
    Get-Content "$b\trr.log"
    if ($rc -ne 0) { throw "harness (refusal run) failed" }
} finally { Pop-Location }
