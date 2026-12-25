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
    @('report_test', 'src\report.cpp src\update_net.cpp'),  # What a report shows, and what it must not
    @('update_test', 'src\update_core.cpp'),  # An update: put, change, take away, broken off, damaged
    @('facing_logic_test', 'src\facing.cpp'),
    @('grab_aim_logic_test', 'src\grab.cpp src\aim.cpp'),
    @('aimfire_test', 'src\aimfire.cpp'),
    @('fair_test', 'src\fair.cpp'),
    @('air_fire_test', 'src\featherfall.cpp src\jump.cpp src\fireproof.cpp'),
    @('kofont_test', 'src\kofont.cpp'),
    @('camera_test', 'src\camera.cpp'),
    @('rooms_test', ''),
    @('rooms_games_test', ''),
    @('rooms_offer_test', ''),
    @('rooms_eye_test', ''),
    @('rooms_care_test', ''),
    @('rooms_press_test', 'src\city_rooms_press.cpp src\city_press.cpp src\city_fame.cpp src\city_citizens.cpp src\citytape.cpp src\exchange.cpp src\year.cpp'),
    @('rooms_grand_test', 'src\city_rooms_grand.cpp src\city_rooms_sovereign.cpp'),
    @('rooms_rail_test', ''),
    @('rooms_trade_test', 'src\city_rooms_trade_film.cpp'),
    @('noslide_hitfx_test', 'src\noslide.cpp src\hitfx.cpp src\god.cpp src\headshot.cpp'),
    @('headshot_test', 'src\hitfx.cpp src\headshot.cpp'),
    @('giveall_test', 'src\giveall.cpp'),
    @('flare_test', 'src\flare.cpp'),
    @('wheel_test', 'src\wheel.cpp src\model.cpp src\keys.cpp src\menu_words.cpp'),
    @('model_test', 'src\model.cpp'),
    @('film_pictures_test', 'src\model.cpp'),   # Pictures the films keep once
    @('relief_test', 'src\relief.cpp src\model.cpp'),
    @('map_test', 'src\map.cpp src\map_core.cpp src\map_plan.cpp src\map_names.cpp src\keys.cpp'),
    @('keys_test', 'src\keys.cpp'),
    @('hud_test', 'src\hud.cpp src\keys.cpp src\look.cpp src\quest_ui.cpp'),
    @('menu_test', 'src\menu.cpp src\menu_draw.cpp src\gate.cpp src\ai_panel.cpp src\film_panel.cpp src\keys.cpp src\look.cpp src\hud.cpp src\menu_words.cpp src\update_net.cpp'),
    @('quest_test', 'src\quest_script.cpp src\quest_ui.cpp src\keys.cpp src\look.cpp src\hud.cpp'),
    @('main_line_test', 'src\quest_script.cpp'),  # The story in every order
    @('film_test', ''),           # The films' own language, and every film we ship
    @('film_rigs_test', 'src\film_rigs.cpp'),      # Where the parts of our own models are, for the lens and Lara, without a card
    @('film_braid_test', ''),     # Lara's braid in a film's set: never inside her, still at a cut, the same whoever asks
    @('film_contact_test', ''),
    @('film_home_test', ''),      # The films in the live Home: from which room it is drawn, and the curve the eye flies
    @('outbreak_test', ''),
    @('hand_contact_test', ''),
    @('world_contacts_test', ''),  # Baked scenery, moving vehicles and city prop supplements
    @('home_furniture_test', ''),  # Home furniture contacts, doors and action marks
    @('house_doors_test', ''),    # The house's two doors: no gap when shut, clear of the walls when open
    @('scene_skip_test', 'src\quest_script.cpp src\quest_ui.cpp src\gate.cpp src\keys.cpp src\look.cpp src\hud.cpp'),
    @('sound_test', 'src\sound_mix.cpp src\vorbis.c src\engine_voice.cpp src\vehicle_audio.cpp test\sound_runtime.cpp'),
    @('bike_test', 'src\bike_sim.cpp src\engine_voice.cpp'),
    @('home_archive_test', ''),
    @('stage_saves_test', ''),
    @('kept_test', ''),  # The small files of what the player has done
    @('shortage_test', ''),  # What is left out when memory is short, and what is said of it
    @('storyboard_test', ''),
    @('swap_test', ''),
    @('governor_test', ''),
    @('land_tiles_test', ''),
    @('mist_volume_test', ''),
    @('trg_size_test', ''),
    @('snow_tracks_test', ''),
    @('weather_test', ''),
    @('country_life_test', ''),   # The herds between the manor and Kingsmere
    @('country_floor_test', ''),  # The country's exact floor
    @('wide_tex_test', ''),
    @('spar_test', ''),
    @('traffic_test', ''),
    @('balance_response_test', ''),
    @('contact_ik_test', ''),
    @('two_rider_test', ''),
    @('motion_match_test', ''),
    @('vehicle_exchange_test', ''),
    @('driver_response_test', ''),
    @('pace_test', 'src\vehicle_def.cpp src\vehicle_sim.cpp src\vehicle_damage.cpp src\bike_sim.cpp'),       # how fast everything on wheels is; with GYM_LND on the country's own ground
    @('vehicle_files_test', 'src\vehicle_def.cpp'),       # every .vehicle file the build makes through the game's loader, and what a bad one does
    @('grip_test', ''),
    @('prop_physics_test', ''),
    @('locomotion_test', ''),
    @('interaction_test', ''),
    @('wait_hour_test', 'src\quest_script.cpp'),  # Every story at every hour: waiting leads on
    @('year_leap_test', 'src\year.cpp'),  # An hour skipped is an hour lived
    @('skip_drive_test', ''),  # The A37 up and down, before it may be skipped
    @('boarding_test', ''),  # Round every kind of vehicle to its door
    @('action_key_test', ''),  # Whose the action key is
    @('encounter_test', ''),
    @('street_pose_test', ''),
    @('fall_test', ''),
    @('residents_test', ''),
    @('resident_actions_test', ''),
    @('cycle_test', 'src\bike_sim.cpp'),
    @('testctl_test', ''),
    @('exchange_test', 'src\exchange.cpp'),
    @('citytape_test', 'src\citytape.cpp src\exchange.cpp'),
    @('teletext_test', 'src\teletext.cpp src\exchange.cpp'),
    @('source_test', ''),                                                       # no letter over 127 in src: MSVC reads it as ANSI
    @('stop_board_test', ''),
    @('machine_synth_test', 'src\machine_synth.cpp src\exchange.cpp'),
    @('speech_test', 'src\speech.cpp src\sha256.cpp src\vorbis.c'),
    @('stages_test', ''),
    @('sky_test', ''),
    @('almanac_test', ''),
    @('year_test', ''),
    @('city_fame_test', 'src\city_fame.cpp src\city_citizens.cpp'),
    @('city_press_test', 'src\city_press.cpp src\city_fame.cpp src\city_citizens.cpp src\citytape.cpp src\exchange.cpp src\year.cpp'),
    @('city_nods_test', 'src\city_nods.cpp'),
    @('city_edge_test', 'src\city_world.cpp'),
    @('city_market_test', ''),
    @('deck_test', 'src\home_decks.cpp'),
    @('home_tone_test', ''),
    @('city_sound_test', 'src\city_mix.cpp src\city_sound.cpp'),
    @('film_sound_test', 'src\film_sound.cpp src\vorbis.c'),
    @('film_words_test', 'src\film_words.cpp src\look.cpp src\hud.cpp src\keys.cpp'),   # What is written over a film
    # This test times repopulation after a jump and the cost per step. Use the same optimisation as the DLL.
    @('city_traffic_test', '/O2 src\city_traffic.cpp src\city_net.cpp src\city_walkers.cpp'),
    @('city_crowd_test', 'src\city_citizens.cpp src\city_walkers.cpp src\city_traffic.cpp src\city_net.cpp'),
    @('crowd_pose_test', ''),
    @('posture_test', ''),           # Her carriage: hands stay, nothing jumps, off is off
    @('city_citizens_test', 'src\city_citizens.cpp src\city_walkers.cpp src\city_traffic.cpp src\city_net.cpp'),
    @('city_thought_test', 'src\city_thought.cpp src\city_fame.cpp src\city_mind.cpp src\city_mind_news.cpp src\city_mind_act.cpp src\city_mind_tell.cpp src\city_citizens.cpp src\city_walkers.cpp src\city_traffic.cpp src\city_net.cpp'),
    @('city_small_test', 'src\city_small.cpp src\city_mind.cpp src\city_mind_news.cpp src\city_mind_act.cpp src\city_mind_tell.cpp src\city_citizens.cpp src\city_walkers.cpp src\city_traffic.cpp src\city_net.cpp'),
    @('city_mind_test', 'src\city_mind.cpp src\city_mind_news.cpp src\city_mind_act.cpp src\city_mind_tell.cpp src\city_citizens.cpp src\city_walkers.cpp src\city_traffic.cpp src\city_net.cpp'),
    @('city_trifle_test', 'src\city_trifle.cpp src\city_small.cpp src\city_watch.cpp src\city_mind.cpp src\city_mind_news.cpp src\city_mind_act.cpp src\city_mind_tell.cpp src\city_citizens.cpp src\city_walkers.cpp src\city_traffic.cpp src\city_net.cpp'),
    @('city_physics_test', 'src\city_physics.cpp /external:Ilib\jolt /external:W0 build\jolt.lib'),  # A yard of its own; with a city.trc as argument the whole town
    @('city_shot_test', 'src\city_physics.cpp /external:Ilib\jolt /external:W0 build\jolt.lib'),  # Her bullets on what stands in the street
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
    # Jolt Physics 5.7.0 (MIT, lib\jolt): built once and kept. SSE4.2 and nothing newer: any x64 processor since 2008.
    if (-not (Test-Path build\jolt.lib)) {
        New-Item -ItemType Directory -Force build\jolt | Out-Null
        Get-ChildItem lib\jolt\Jolt -Recurse -Filter *.cpp | ForEach-Object { '"' + $_.FullName.Substring($root.Length + 1) + '"' } | Set-Content -Encoding ascii build\jolt\files.txt
        Invoke-Vc 'cl /nologo /c /MP /std:c++17 /O2 /Ob3 /Oi /Gy /Gw /GS- /DNDEBUG /MT /W0 /EHsc /GR- /fp:fast /fp:except- /DJPH_USE_SSE4_1 /DJPH_USE_SSE4_2 /Ilib\jolt /Fobuild\jolt\ @build\jolt\files.txt > build\jolt\build.log'
        Invoke-Vc 'lib /nologo /out:build\jolt.lib build\jolt\*.obj'
    }
    # Production only. CRT asserts in stb_vorbis embed the absolute source path.
    # All offline tests below keep their assertions enabled.
    $dllCommand = 'cl /nologo /std:c++17 /O2 /DNDEBUG /MT /LD /W4 /EHsc /Fobuild\ /Fe:build\tomb1.dll src\proxy.cpp src\update_core.cpp src\update_net.cpp src\update_ui.cpp src\report.cpp src\engine.cpp src\keys.cpp src\look.cpp src\hud.cpp src\menu_words.cpp src\screen_film.cpp src\selfbuild.cpp src\home_card.cpp src\sha256.cpp src\menu.cpp src\menu_draw.cpp src\fly.cpp src\god.cpp src\air.cpp src\dash.cpp src\weapon.cpp src\jump.cpp src\camera.cpp src\remote_mouse.cpp src\posture_skin.cpp src\facing.cpp src\grab.cpp src\aim.cpp src\kofont.cpp src\featherfall.cpp src\fireproof.cpp src\aimfire.cpp src\noslide.cpp src\hitfx.cpp src\giveall.cpp src\headshot.cpp src\autopilot.cpp src\fair.cpp src\flare.cpp src\wheel.cpp src\model.cpp src\map.cpp src\map_core.cpp src\map_plan.cpp src\map_names.cpp src\gate.cpp src\rock.cpp src\relief.cpp src\quest.cpp src\quest_script.cpp src\quest_ui.cpp src\lara_hd.cpp src\wide_tex.cpp src\testctl.cpp src\ai_panel.cpp src\film_panel.cpp src\climb.cpp src\bike.cpp src\bike_sim.cpp src\engine_voice.cpp src\sound.cpp src\sound_mix.cpp src\speech.cpp src\vorbis.c src\population.cpp src\vehicle_def.cpp src\vehicle_sim.cpp src\vehicle_damage.cpp src\vehicle_audio.cpp src\vehicle_garage.cpp src\vehicle_pool.cpp src\vehicle_rt.cpp src\editor.cpp src\city_gl.cpp src\city_world.cpp src\city_game.cpp src\city_cars.cpp src\city_hurt.cpp src\city_twos.cpp src\city_people.cpp src\city_rooms.cpp src\city_rooms_gl.cpp src\city_rooms_play.cpp src\city_rooms_t.cpp src\city_rooms_toll.cpp src\city_rooms_a.cpp src\city_rooms_b.cpp src\city_rooms_c.cpp src\city_rooms_d.cpp src\city_life.cpp src\city_moves.cpp src\city_net.cpp src\city_traffic.cpp src\city_bus.cpp src\city_walkers.cpp src\city_physics.cpp src\stages.cpp src\film_loop.cpp src\stage_images.cpp src\stage_view.cpp src\stage_saves.cpp src\stage_gate.cpp src\exchange.cpp src\citytape.cpp src\teletext.cpp src\machine_synth.cpp src\machine_gl.cpp src\machine_models.cpp src\machine_paint.cpp src\machine_hand.cpp src\machine_video.cpp src\machine_places.cpp src\machine_show.cpp src\machines.cpp src\city_ears.cpp src\city_sound.cpp src\city_mix.cpp src\year.cpp src\year_paint.cpp src\year_gl.cpp src\year_models.cpp src\year_places.cpp src\year_show.cpp src\stop_board_show.cpp src\year_play.cpp src\city_nods.cpp src\city_market.cpp src\city_tops.cpp src\home_decks.cpp src\home_tone.cpp src\city_citizens.cpp src\city_small.cpp src\city_mind.cpp src\city_mind_news.cpp src\city_mind_act.cpp src\city_mind_tell.cpp src\city_mind_show.cpp src\city_mind_play.cpp src\city_watch.cpp src\city_trifle.cpp src\city_fame.cpp src\city_press.cpp src\year_post.cpp src\city_thought.cpp src\city_rooms_cafe.cpp src\city_rooms_care.cpp src\city_rooms_press.cpp src\city_rooms_sovereign.cpp src\city_rooms_grand.cpp src\city_rooms_rail.cpp src\city_rooms_trade_film.cpp src\city_rooms_trade.cpp src\country_floor.cpp src\country_life.cpp src\country_join.cpp src\city_crowd_play.cpp src\film_sound.cpp src\film_stage.cpp src\film_gl.cpp src\film_play.cpp src\film_words.cpp src\film_shoot.cpp src\home_gate.cpp src\film_home.cpp src\film_rigs.cpp /external:Ilib\jolt /external:W0 build\stubs.obj /link /DEF:tomb1.def user32.lib gdi32.lib build\jolt.lib /OPT:REF /OPT:ICF /MAP:build\tomb1.map'
    Invoke-Vc $dllCommand
    Write-Host "built: $root\build\tomb1.dll"
    # The same DLL with the way to GitHub in it (update_net.cpp): only that one file is compiled again.
    New-Item -ItemType Directory -Force build\online | Out-Null
    Invoke-Vc 'cl /nologo /c /std:c++17 /O2 /DNDEBUG /DTRR_ONLINE /MT /W4 /EHsc /Fobuild\online\ src\update_net.cpp'
    $objects = [regex]::Matches($dllCommand, 'src\\(\w+)\.(cpp|c)\b') | ForEach-Object { $n = $_.Groups[1].Value; if ($n -eq 'update_net') { 'build\online\update_net.obj' } else { "build\$n.obj" } }
    $objects + 'build\stubs.obj', 'build\jolt.lib', 'user32.lib', 'gdi32.lib' | Set-Content -Encoding ascii build\online\link.txt
    Invoke-Vc 'link /nologo /DLL /DEF:tomb1.def /OPT:REF /OPT:ICF /OUT:build\online\tomb1.dll @build\online\link.txt'
    Write-Host "built: $root\build\online\tomb1.dll"
    if (-not $Test) { return }

    $failed = @()
    foreach ($t in $tests) {
        if ($t[0] -eq 'vehicle_files_test') {               # Kingsmere's own file, written afresh if there is a Python with numpy: TRR_PYTHON, or the city's beside the tree
            $py = if ($env:TRR_PYTHON) { $env:TRR_PYTHON } else { Join-Path (Split-Path $PSScriptRoot) 'thirdparty\cityenv\Scripts\python.exe' }
            if (Test-Path $py) {
                $env:OPENBLAS_NUM_THREADS = '1'
                & $py -B -I laras_home\city\run.py drive build\kingsmere.vehicle | Out-Null
                if ($LASTEXITCODE -ne 0) { throw 'laras_home\city\drive.py does not write its file' }
            }
        }
        $name = $t[0]
        $std = if ($name -in 'vehicle_files_test','wheel_test','model_test','film_pictures_test','film_contact_test','relief_test','menu_test','scene_skip_test','year_leap_test','selfbuild_test','update_test','report_test','home_parts_test','exchange_test','citytape_test','teletext_test','machine_synth_test','speech_test','rooms_test','rooms_games_test','rooms_offer_test','rooms_eye_test','rooms_care_test','rooms_press_test','city_physics_test','city_shot_test','film_test','film_rigs_test','film_sound_test','rooms_grand_test','rooms_rail_test','rooms_trade_test','city_citizens_test','city_mind_test','city_fame_test','city_press_test','city_thought_test','city_small_test','city_trifle_test','map_test','kept_test','shortage_test','stage_saves_test','city_crowd_test','crowd_pose_test','posture_test','film_braid_test') { '/std:c++17' } else { '' }
        $opt = if ($t[1] -like '/O2 *') { '/O2' } elseif ($name -eq 'keys_test') { '/DTRR_KEYS_PAD_TEST' } else { '' }
        $sources = $t[1] -replace '^/O2 ', ''
        Invoke-Vc "cl /nologo $std $opt /MT /EHsc /W4 /Fobuild\ /Fe:build\$name.exe test\$name.cpp $sources /link user32.lib >build\cl_$name.out || (type build\cl_$name.out & exit /b 1)"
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

    # 1b. the stages in the game's own engine, without the game: the original DLL in a test process, the installed levels only read
    if (Test-Path "$Game\1\DATA\GYM.CLB") {       # (Lara's Home as TRR builds it: the way into Caves is there)
        New-Item -ItemType Directory -Force build\stage_box | Out-Null
        Invoke-Vc 'cl /nologo /std:c++17 /O2 /MT /EHsc /W4 /DSTAGE_BOX /DNOMINMAX /Fobuild\stage_box\ /Fe:build\stage_walk_test.exe test\stage_walk_test.cpp src\stages.cpp src\film_loop.cpp src\stage_images.cpp src\stage_gate.cpp src\stage_saves.cpp src\stage_view.cpp /link user32.lib'
        & cmd /c "build\stage_walk_test.exe `"$t\tomb1_orig.dll`" `"$Game\1`" > build\stage_walk_test.out 2>&1"
        $rc = $LASTEXITCODE
        Write-Host ("test {0,-22} exit {1}  {2}" -f 'stage_walk_test', $rc, (Select-String -Path build\stage_walk_test.out -Pattern 'RESULT' | Select-Object -Last 1).Line)
        if ($rc -ne 0) { Select-String -Path build\stage_walk_test.out -Pattern 'FAIL' | ForEach-Object { $_.Line }; throw "stage_walk_test failed" }
        if (Test-Path "$Game\2\tomb2.dll") {
            Copy-Item "$Game\2\tomb2.dll" "$t\tomb2.dll"
            Invoke-Vc 'cl /nologo /std:c++17 /O2 /MT /EHsc /W4 /DSTAGE_BOX /DNOMINMAX /Fobuild\stage_box\ /Fe:build\stage_two_test.exe test\stage_two_test.cpp src\stages.cpp src\film_loop.cpp src\stage_images.cpp src\stage_gate.cpp src\stage_saves.cpp src\stage_view.cpp /link user32.lib'
            & cmd /c "build\stage_two_test.exe `"$t\tomb1_orig.dll`" `"$Game\1`" `"$t\tomb2.dll`" > build\stage_two_test.out 2>&1"
            $rc = $LASTEXITCODE
            Write-Host ("test {0,-22} exit {1}  {2}" -f 'stage_two_test', $rc, (Select-String -Path build\stage_two_test.out -Pattern 'RESULT' | Select-Object -Last 1).Line)
            if ($rc -ne 0) { Select-String -Path build\stage_two_test.out -Pattern 'FAIL' | ForEach-Object { $_.Line }; throw "stage_two_test failed" }
            # The mod's own features in the second game's engine, in all 18 of its stages (two_mod_test.cpp).
            New-Item -ItemType Directory -Force build\two_box | Out-Null
            Invoke-Vc 'cl /nologo /std:c++17 /O2 /MT /EHsc /W4 /DSTAGE_BOX /Fobuild\two_box\ /Fe:build\two_mod_test.exe test\two_mod_test.cpp src\engine.cpp src\sha256.cpp src\camera.cpp src\posture_skin.cpp src\facing.cpp src\aim.cpp src\aimfire.cpp src\fair.cpp src\hitfx.cpp src\headshot.cpp src\grab.cpp src\noslide.cpp src\jump.cpp src\fly.cpp src\god.cpp src\air.cpp src\dash.cpp src\weapon.cpp src\featherfall.cpp src\fireproof.cpp src\flare.cpp src\giveall.cpp src\wheel.cpp src\model.cpp src\map.cpp src\map_core.cpp src\map_plan.cpp src\map_names.cpp src\keys.cpp src\menu_words.cpp src\stages.cpp src\film_loop.cpp src\stage_images.cpp src\stage_gate.cpp src\stage_saves.cpp src\stage_view.cpp /link user32.lib gdi32.lib'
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
