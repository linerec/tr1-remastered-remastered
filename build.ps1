# Builds build\tomb1.dll (the TRR proxy DLL) with the MSVC x64 tools: Visual Studio 2022 or its Build Tools, with the
# "Desktop development with C++" workload. Run from any folder:
#   powershell -ExecutionPolicy Bypass -File build.ps1          # the DLL only
#   powershell -ExecutionPolicy Bypass -File build.ps1 -Test    # the DLL, then every offline test
# -Test builds and runs the logic tests (no game needed). When the game is installed it also runs the pre-flight
# harness: it loads the new DLL against a scratch copy of the game's original tomb1.dll (and against a deliberately
# wrong one, which it must refuse). The game folder itself is never changed. -Game picks the game folder; by default
# it is found through Steam (or the TR123_GAME variable).
param([switch]$Test, [switch]$TestDeps,
      [string]$Game = '')
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
New-Item -ItemType Directory -Force "$root\build" | Out-Null

& python -I -B -X utf8 "$root\laras_home\world\world_words.py"
if ($LASTEXITCODE -ne 0) { throw 'The town talk tables could not be built' }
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

Push-Location $root
try {
    if (!$TestDeps) { Invoke-Vc 'ml64 /nologo /c /Cp /Fo build\stubs.obj src\stubs.asm' }
    # Jolt Physics 5.7.0 (MIT, lib\jolt): built once and kept. SSE4.2 and nothing newer: any x64 processor since 2008.
    if (-not (Test-Path build\jolt.lib)) {
        New-Item -ItemType Directory -Force build\jolt | Out-Null
        Get-ChildItem lib\jolt\Jolt -Recurse -Filter *.cpp | ForEach-Object { '"' + $_.FullName.Substring($root.Length + 1) + '"' } | Set-Content -Encoding ascii build\jolt\files.txt
        Invoke-Vc 'cl /nologo /c /MP /std:c++17 /O2 /Ob3 /Oi /Gy /Gw /GS- /DNDEBUG /MT /W0 /EHsc /GR- /fp:fast /fp:except- /DJPH_USE_SSE4_1 /DJPH_USE_SSE4_2 /Ilib\jolt /Fobuild\jolt\ @build\jolt\files.txt > build\jolt\build.log'
        Invoke-Vc 'lib /nologo /out:build\jolt.lib build\jolt\*.obj'
    }
    if ($TestDeps) { return }
    # Production only. CRT asserts in stb_vorbis embed the absolute source path.
    # All offline tests below keep their assertions enabled.
    # JOY net. All defines on the old command applied to every translation unit.
    $sources = @()
    $online = @{}
    foreach ($line in Get-Content src\sources.txt) {
        $row = ($line -split '#', 2)[0].Trim()
        if (!$row) { continue }
        $file, $options = $row -split '\s*\|\s*', 2
        if ($file -notmatch '^\w+\.(cpp|c)$' -or $sources -contains "src\$file") { throw "bad source: $row" }
        $sources += "src\$file"
        if ($options) { $online["src\$file"] = $options }
    }
    $moves = if (Select-String -Quiet -Path src\city_wild.h -Pattern 'void crumble\(') { '/DSTAGE_MOVES ' } else { '' }
    $dllCommand = 'cl /nologo /DWITH_RIDES /external:W0 /external:Ilib\jolt /DWITH_BEASTS ' + $moves +
        '/MP8 /std:c++17 /O2 /DNDEBUG /MT /LD /W4 /EHsc /Fobuild\ /Fe:build\tomb1.dll ' + ($sources -join ' ') +
        ' build\stubs.obj /link /DEF:tomb1.def user32.lib gdi32.lib build\jolt.lib /OPT:REF /OPT:ICF /MAP:build\tomb1.map'
    Invoke-Vc $dllCommand
    Write-Host "built: $root\build\tomb1.dll"
    New-Item -ItemType Directory -Force build\online | Out-Null
    foreach ($file in $online.Keys) {
        Invoke-Vc "cl /nologo /c /std:c++17 /O2 /DNDEBUG $($online[$file]) /MT /W4 /EHsc /Fobuild\online\ $file"
    }
    $objects = foreach ($file in $sources) {
        $name = [IO.Path]::GetFileNameWithoutExtension($file)
        if ($online.ContainsKey($file)) { "build\online\$name.obj" } else { "build\$name.obj" }
    }
    $objects + 'build\stubs.obj', 'build\jolt.lib', 'user32.lib', 'gdi32.lib' | Set-Content -Encoding ascii build\online\link.txt
    Invoke-Vc 'link /nologo /DLL /DEF:tomb1.def /OPT:REF /OPT:ICF /OUT:build\online\tomb1.dll @build\online\link.txt'
    Write-Host "built: $root\build\online\tomb1.dll"
    if (-not $Test) { return }

    # Offline tests, each in its own environment. Leave the optional installation checks below.
    & python -B -X utf8 tools\tests.py
    if ($LASTEXITCODE -ne 0) { throw 'Offline tests failed' }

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

    # 1b. the stages in the game's own engine, without the game: the original DLL in a test process, the installed levels only read
    if (Test-Path "$Game\1\DATA\GYM.CLB") {       # (Lara's Home as TRR builds it: the way into Caves is there)
        New-Item -ItemType Directory -Force build\stage_box | Out-Null
        Invoke-Vc 'cl /nologo /std:c++17 /O2 /MT /EHsc /W4 /DSTAGE_BOX /DNOMINMAX /Fobuild\stage_box\ /Fe:build\stage_walk_test.exe test\stage_walk_test.cpp src\stages.cpp src\film_loop.cpp src\stage_images.cpp src\stage_gate.cpp src\stage_saves.cpp src\trek.cpp src\sha256.cpp src\region_book.cpp src\stage_view.cpp /link user32.lib'
        & cmd /c "build\stage_walk_test.exe `"$t\tomb1_orig.dll`" `"$Game\1`" > build\stage_walk_test.out 2>&1"
        $rc = $LASTEXITCODE
        Write-Host ("test {0,-22} exit {1}  {2}" -f 'stage_walk_test', $rc, (Select-String -Path build\stage_walk_test.out -Pattern 'RESULT' | Select-Object -Last 1).Line)
        if ($rc -ne 0) { Select-String -Path build\stage_walk_test.out -Pattern 'FAIL' | ForEach-Object { $_.Line }; throw "stage_walk_test failed" }
        if (Test-Path "$Game\2\tomb2.dll") {
            Copy-Item "$Game\2\tomb2.dll" "$t\tomb2.dll"
            Invoke-Vc 'cl /nologo /std:c++17 /O2 /MT /EHsc /W4 /DSTAGE_BOX /DNOMINMAX /Fobuild\stage_box\ /Fe:build\stage_two_test.exe test\stage_two_test.cpp src\stages.cpp src\film_loop.cpp src\stage_images.cpp src\stage_gate.cpp src\stage_saves.cpp src\trek.cpp src\sha256.cpp src\region_book.cpp src\stage_view.cpp /link user32.lib'
            & cmd /c "build\stage_two_test.exe `"$t\tomb1_orig.dll`" `"$Game\1`" `"$t\tomb2.dll`" > build\stage_two_test.out 2>&1"
            $rc = $LASTEXITCODE
            Write-Host ("test {0,-22} exit {1}  {2}" -f 'stage_two_test', $rc, (Select-String -Path build\stage_two_test.out -Pattern 'RESULT' | Select-Object -Last 1).Line)
            if ($rc -ne 0) { Select-String -Path build\stage_two_test.out -Pattern 'FAIL' | ForEach-Object { $_.Line }; throw "stage_two_test failed" }
            # The mod's own features in the second game's engine, in all 18 of its stages (two_mod_test.cpp).
            New-Item -ItemType Directory -Force build\two_box | Out-Null
            Invoke-Vc 'cl /nologo /std:c++17 /O2 /MT /EHsc /W4 /DSTAGE_BOX /Fobuild\two_box\ /Fe:build\two_mod_test.exe test\two_mod_test.cpp src\engine.cpp src\sha256.cpp src\camera.cpp src\gaze.cpp src\posture_skin.cpp src\facing.cpp /DMOVES_OFFLINE src\lara_moves.cpp src\aim.cpp src\aimfire.cpp src\fair.cpp src\hitfx.cpp src\headshot.cpp src\grab.cpp src\noslide.cpp src\jump.cpp src\fly.cpp src\god.cpp src\air.cpp src\dash.cpp src\weapon.cpp src\featherfall.cpp src\fireproof.cpp src\flare.cpp src\giveall.cpp src\wheel.cpp src\model.cpp src\map.cpp src\map_core.cpp src\map_plan.cpp src\map_names.cpp src\keys.cpp src\menu_words.cpp src\stages.cpp src\film_loop.cpp src\stage_images.cpp src\stage_gate.cpp src\stage_saves.cpp src\trek.cpp src\region_book.cpp src\stage_view.cpp /link user32.lib gdi32.lib'
            & cmd /c "build\two_mod_test.exe `"$t\tomb1_orig.dll`" `"$Game\1`" `"$t\tomb2.dll`" levels 1 18 > build\two_mod_test.out 2>&1"
            $rc = $LASTEXITCODE
            Write-Host ("test {0,-22} exit {1}  {2}" -f 'two_mod_test', $rc, (Select-String -Path build\two_mod_test.out -Pattern 'RESULT' | Select-Object -Last 1).Line)
            if ($rc -ne 0) { Select-String -Path build\two_mod_test.out -Pattern 'FAIL' | ForEach-Object { $_.Line }; throw "two_mod_test failed" }
            # How the hooks get into it: at the loader's word, and only into the known file (one byte more: left alone).
            New-Item -ItemType Directory -Force build\scratch_bad2 | Out-Null
            [IO.File]::WriteAllBytes("$root\build\scratch_bad2\tomb2.dll", [IO.File]::ReadAllBytes("$t\tomb2.dll") + [byte]0)
            foreach ($how in @(@("$t\tomb2.dll", 'loader'), @("$root\build\scratch_bad2\tomb2.dll", 'refused'), @("$t\tomb2.dll", 'late'))) {
                & cmd /c "build\two_mod_test.exe `"$t\tomb1_orig.dll`" `"$Game\1`" `"$($how[0])`" $($how[1]) > build\two_mod_$($how[1]).out 2>&1"
                $rc = $LASTEXITCODE
                Write-Host ("test {0,-22} exit {1}  {2}" -f "two_mod $($how[1])", $rc, (Select-String -Path "build\two_mod_$($how[1]).out" -Pattern 'RESULT' | Select-Object -Last 1).Line)
                if ($rc -ne 0) { Select-String -Path "build\two_mod_$($how[1]).out" -Pattern 'FAIL' | ForEach-Object { $_.Line }; throw "two_mod_test $($how[1]) failed" }
            }
        }
    } else { Write-Host 'stage_walk_test skipped: this game has no Home of TRR' }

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
