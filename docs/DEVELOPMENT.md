# TRR development notes (handoff)

Written 2026-12-03 for whoever continues the work (another PC or another session). It records where things
stand, how to build/test/install, how the code is laid out, what was verified in the game binary and what was
only inferred, and what is still open. `README.md` is the user-facing description; this file is the working
knowledge.

## 1. State in one paragraph

TRR 2.0.0-beta is feature complete for what was planned: the 1.x mod menu (renamed TRR), super weapons removed,
a colour-coded hit marker, headshot x3, close-range aim assist, and the new **Fair Combat** mod (enemy behaviour
that stays fair under free aim). The code builds, all offline tests and the harness against the real
`tomb1_orig.dll` pass, CI is green. **It has not been played in the game by anyone since the TRR changes**: the
hit marker colours, the headshot burst, the menu key, and every Fair Combat number are untested by feel. That is
why the version label is `beta`. It was uploaded to Nexus (mod 1147) as the main file; the virus scan was still
running at the time of writing. **2.1.0-beta** (2026-12-03) adds the Flare, the centred camera with empty hands, the
knock-off fix for the remastered graphics and the armed walk backwards; none of it has been seen in the game yet.
**2.2.0-beta** (2026-12-06) adds the Weapon Wheel (with item models, outer buttons and the flare dimmer), the
Modern Controls ledge-grab fix for Face Forward, and the switch-only menu. The owner has played with the wheel; its
fixes (pause instead of slow motion, held picture, the wheel key no longer switching on the game's Look) are in.
**2.3.0-beta** (2026-12-07) adds the **Map** (M) and the **Minimap** (open item 12). **2.4.0-beta** (2026-12-07)
starts like part of the game: a start screen on the title (Classic or TRR), Customize (Home: every feature, applied
together and saved) and a separate Cheats panel (F11, never saved), with a new GDI+ look and the game's input held
back under them (open item 13). **2.5.0-beta** (2026-12-10) adds **Graphics** (`src/rock.cpp`, `src/relief.cpp`):
tessellated rough rock, grass, deep snow and sand with prints, each level's own air (a froxel volume of fog, mist and
light shafts that enter rooms only through their openings), water with reflections and waves, Relief (parallax
occlusion mapping on masonry), a picture finish (AA, AO, bloom, grading) and quality tiers with Auto; the Graphics and
World panels (G, W). The owner has played most of it in Caves on a 4070 Super and an Intel Arc laptop. **2.5.1-beta**
(2026-12-11) is a hotfix built from the 2.5.0-beta code (branch `hotfix-2.5.1`): with Graphics on, any engine water
surface in view froze and smeared the picture (reported on Nexus from City of Vilcabamba); the fix is also on
`trr-dev`.

**2.6.0-beta** (2026-12-11, 69ff606; on Nexus, with the extended Lara's Home from `trr_home` as the optional folder
`LarasHome`, `package.ps1 -LarasHome`) adds the **map markers** (keyholes, puzzle slots, levers and locked doors once
seen; open item 14), a flashlight that no longer lights Lara's back, light shafts that fade at the shadow map's edge,
and everything that was on `trr-dev` after 2.5.1-beta: the chest
**Flashlight** replaces the Flare (`src/flare.cpp`, still `flare_mod` and `[flare]`; the light starts off, F), the
shaders compile in the background behind a warm-up overlay, **NPCs, dialogue and quests** from `.quest` files
(`docs/QUESTS.md`; tried in game with the Lara's Home extension's quest at its mountain gate), Lara's Home ends into
Caves (`home_exit_patch` in `proxy.cpp`) and the **room bounds guard** (`room_bounds_guard`, bug B0004: two rooms
seeing each other through openings ran GetRoomBounds over the camera's matrix). A new game reaches Caves with all of
it on. Note for test scripts: on 2026-12-11 the start screen came 58 s after launch, so wait longer than 30 s.

**2.6.1-beta** (2026-12-11; patch release from `trr-dev`, same Lara's Home files as 2.6.0-beta) adds the shader
progress card and menu line on every graphics card (copies taken up as soon as the driver has them ready, e3f801a) and
fixes the pale nested rectangles round Lara at the mouth of Caves (44609bc): the flashlight and the fill round Lara
were added onto the game's additive sprites (program 184, blend ONE/ONE) over each sprite's whole square; `inject_fog`
now gives them only to opaque and premultiplied draws (`uFogN.w < 1.5`).

**2.6.2-beta** (2026-12-11; from `trr-dev`, with the Lara's Home files of `trr_home` a7a6b44: the seabed goes on far out to sea, no ridge past the shallows) adds **the sky haze** (Lara's Home only, with the far-sea rooms of `trr_home` coastland.py). The
game fades far faces toward one flat fog colour (`exp(-(d / 15000)^2)` left), so where the world ends against the sky
dome its last faces showed as a pale band with a hard edge (the beach's far seabed). `sky_capture` makes the game's sky
draw once more, just before the game's own, into a texture of our own (no depth test, cleared to the fog colour,
mipmapped); the first finish pass (`kPostFix`) then swaps the flat fog colour for the sky behind the pixel by the same
amount, blurred where the face is only partly gone (no clouds through the sea stacks), sharp at the far edge. The fog
colour is read from a world draw's `uFogColor` (the sky's program has none). Sky pixels (depth 1) are left alone.
`[rock] debug_cut` 65536 turns it off. Seen in game by Claude (2026-12-11): the beach looking E, NE and SE, the
parkland W and SSW; no seam where the sea faces end. Not seen: other screen sizes, Graphics off (then the band stays).
Then the water (owner: the far water went white with distance): faces under the sea's surface (`Atmos::sea_y`, 5120
in Lara's Home; world y from the depth and the game's view, `uHazeV`) take the sky sharp, so the water becomes the
painted sea behind it instead of the blurred bright sky over the horizon; and in Lara's Home the game's fog line fades
added light to nothing (`fog_blend` 4: the sea's 4 to 6 added layers no longer take the pale fog colour with distance).

**2.7.0-beta** (2026-12-13; from `trr-dev`, with the Lara's Home files `laras_home/` builds: the Great Wall past the
mountain, its building site and foreman, the hall without crates, single windows, the casting scenes, Winston's new
quarrel and Lara's lines before and after his nagging) adds **TR3 climbing** (860b01c, `src/climb.cpp`), **no country
air indoors** (below) and **the render and fog distance** (Graphics panel, DISTANCE; `[rock] view_dist`, `fog_dist`,
blocks). The owner saw far hills and buildings vanish into the sunset at Lara's Home: the game cuts the world at 64 blocks and fades it to a flat colour with
`exp(-(d / 15000)^2)`, and the 2.6.2 sky haze then showed the sky *through* the far faces. Now: (1) the engine's
far z (rva 0x2CB8DC, written by InitWindow at 0x759BA) is set every step from Render distance, 16 to 128 blocks;
128 is the most its 32-bit view maths holds (view z is kept <<14), so the menu stops there. Graphics off or the
classic look leaves 64. (2) The game's projection far plane (65536) is pushed out to match in
`hk_uniform_matrix4fv` (`far_proj`: only a perspective whose far is the game's 64 blocks). (3) Every world shader's
fog (the game's 19 gaussian and 7 linear lines, and rock's own) is swapped for `kFarFog` (`uRkFar`: fog distance,
edge fade start/end, falloff power), and the sky haze in `kPostFix` became aerial perspective: far faces go toward
the sky's blurred colour (air) and stay solid; only the last 86-98% of the drawn reach fades into the sharp sky, so
the engine's cut (by depth, not distance) never shows. (4) The reach is never more than what the fog leaves 1/500
of (but at least the game's 64 blocks), so thick fog costs nothing extra. Fog distance Auto: the game's fog, or the
level's `Atmos::fog_far` (Lara's Home 160 blocks, exponential). Seen in game by Claude (2026-12-12, Lara's Home):
the avenue toward the house (35 blocks) solid where the old build showed it see-through; the lookout over the
church; GPU 3D load the same as before at the same spot (about 25 %). Not seen: other levels with a long fog
distance, other screen sizes. Past 128 blocks would need a far-field of our own (the engine cannot place it).

Then **no country air indoors** (Lara's Home; the owner felt the fog inside the house). Three things lay over dark
beams and paintings: the far fog (by distance alone, in the sunset's gold), the froxel haze and the light shafts. Now
`Level::air` tells the air under a roof (`kAirIn`) from the air outdoors (`kAirOut`): `rooms_indoors` takes the rooms
without the sky flag (0x100), less those that open upward into one that has it over a fifth of their cells or more (the
hedge maze's lanes). (1) While the eye is indoors (`far_indoors`, over half a second through a door) the world shaders
leave the far fog out (`uRkFar` scaled out of reach) and `kPostFix` puts it in only for the stretch of each pixel's look
that is outdoors (`rk_in_len`), so the hills seen through a door keep their haze. This needs the sky haze running; where
it does not, the old fog stays. (2) `Atmos::in_haze`, `in_shafts`: 80% less haze and 70% weaker shafts at a point under
a roof (`rk_roof`); 0 for every other level. Seen in game by Claude (2026-12-12, old and new build from the same camera):
hall, library, museum, church, gym, the Great Wall's passage clearer and darker in the darks; the avenue outdoors the
same to within noise; running out of the church door, no jump. Not seen: the GPU's load, the layered (non-compute)
volume, a camera outdoors looking far into a building.

**2.8.0-beta** (2026-12-14; from `trr-dev`, with the Lara's Home files `laras_home/` builds): **Lara's Home has sound, people,
a bell and a motorbike.** The owner's list: outdoor sound outdoors, a
soft wind that the sea joins, the hole by the front door, a bell that makes Lara look at the church, church music,
people in the church and walking about, one of them out of an animal-village game. Built by several agents in their own
worktrees and merged here.
(1) **Sound of a place** (`src/sound.cpp`, `src/sound_mix.cpp`, `docs/SOUNDS.md`): the reverb the game sets once for
all of TR1 (type 3) is set by the camera's room (outdoors dry, house 3, church 5, cave 4, fading over a door), and beds,
points and one-shots from `1\trr_sounds\*.sound` are mixed into the host's `waveOutWrite` buffers. Recorded at the
loudspeaker (2026-12-13): hall -55 dB, forecourt -40, field -39, square -41, church -38, coast -37, tunnel -50; nothing while
the inventory ring is open. Judged by numbers: no one has listened for taste yet.
(2) **Quest engine**: talks `on = enter outdoors / indoors`, walking NPCs (`path`), voices, `sound`, and `look = x y z seconds`, a
look that leaves her the controls (`camera.cpp`, `look_view`: the camera orbits round her; she and the landmark stand side
by side; it waits while the ring or the Capture Mode is open).
(3) **Lara's Home**: spire and bell (`church.py`), the front door (`frontdoor.py`), 59 people of whom 6 walk and the rest
stand or sit (`people.py`, `npcanim.py`, `itemcheck.py`), sounds made from nothing (`homesound.py`). **The windows**: TR1's
house windows have no outside (their frames and glass stood up to 110 units in front of the facade, seen from behind), and
`build_home.py` had dropped TR2's panes there (b20434d), which left holes in the facade, one on each side of the front door.
Now TR2's windows are solid from outside and TR1's stay inside (`drop_panes`, `windows_in`), and the openings of TR2 rooms that are
not there have closed oak shutters (`shutters`) instead of black.
(4) **The wrong texture class, every level** (`rock.cpp`): the remastered room meshes number their textures by the
`.TRG`'s own list, from 1; the classes (rock, ground, snow, masonry, worked, plant, flesh) were taken from the `.TEX` list,
from 0. By area 27 to 83 % of each level's walls had another texture's class: brick joints on paintings and plaster
in Lara's Home, ice and teeth in the snow at the start of Caves. `trg_textures()` reads the right list; `look_of_texture()` adds
the textures above the table (`kMoreTextures`); the shape of the walls still follows the `.PHD`'s faces, so nothing moves.
`[rock] debug_layers=1` shows the old way. Seen in game: Lara's Home and eight places in Caves, old and new from the same spot;
Lara's Home stays at 60 frames a second, the blades that now grow on its lawns cost under 0.9 ms. Not seen: the other levels.
(5) **The talks follow the game's language** (`[quests] language=auto`, now the default): the index at iface+0x850
(`IFACE_LANGUAGE`) picks `home.<code>.quest`, also when the language is changed while a level runs (between two talks). The
Japanese slot counts as Korean when `ko_glyphs.bin` has rewritten its glyph table (`kofont_applied()`). The prompt and the
buttons of the box are texts too: `[strings]` in the language file. Seen in game with the Korean overlay (2026-12-13).
(6) **Gestures** (`laras_home/motion.py`, `laras_home/motions/`): clips made with NVIDIA Kimodo become animations after an
object's own ones (GYM: object 7 gets 38..41, Lara 162..165). The quest files name them (`gesture = wave 38`) and lines use them
(`say = villager (wave): ...`), also `greet` and `do = anim`. `motions/NOTICE.md` says how the clips were made and under which
licences; `motions/generate.py` needs Kimodo, the build does not. Limits: a TR1 body has 15 stiff pieces, so no fingers, shoulders
or faces; only arms move unless the clip says `legs`.
(7) **Grass** (`rock.cpp`): the list of blades was too short for Lara's Home. `texture_green()` let blades grow on leaf cards (the
trees' alone are four times the area of the lawns), and which blades got in changed from frame to frame: bare squares, flicker. Cards (a
texture with holes) grow none now, nor the maze's hedge, whose leaves are modelled, nor the rooms where the level has tufts of its own
(texture 1142 in the `.TRG`: `trg_textures()` finds them, `uGrassOwn` holds their boxes). If the list still fills up, the reset
shader thins the far grass (`rk_thin`) instead of dropping blades at random.
(8) **The motorbike** (`src/bike.cpp`, `bike_sim.cpp`, `engine_voice.cpp`; `laras_home/motorbike.py`, `laras_home/bike/`). TR1 has no
vehicles, so all of it is here; only a level with a `<LEVEL>.BIK` has one. *Data:* object 182 (TR1's unused BOAT slot) with an HD model of our
own (`bike/model.py` builds `MOTORBIKE.TRM`), and TR3's quad bike rider's 29 animations, read from the player's own `3/DATA/HOUSE` files
and re-fitted to the bike (`bike/ride.py`), after Lara's own (states 71..94; the climb has 59..64). The level is at 370 of the game's 383
pictures. *Riding:* LaraAboveWater (0x21250, her whole tick on land) is not called while she rides; `bike_tick` runs instead, as TR3 does it.
The mods that act on her on foot skip their `pre()` / `post()` then (`on_foot_only` in proxy.cpp). `bike_sim.cpp` has the ground, walls, speed and
leaning without any game access (`test/bike_test.cpp`: hedges, narrow gates, a person in the way, hill starts, kerbs); `bike_world.h` is what it asks
of a level. `engine_voice.cpp` makes the engine's sound itself, sample by sample, into our mixer. *Quests:* getting on and off uses the quest
prompt (`[strings]` `ride`, `get_off`), barriers and NPCs are solid to the bike (the mountain track stays closed until Winston lets her by), and a talk by
zone waits until she is off. *Test drives:* with a `1/trr_test.ini`, `[bike] test = warp:63:40.5:90 on20 to:75.5:40.5 gl45 h20 b60 off` rides by
itself (the steps are explained at `struct Step`); the line is read again while the game runs, so a new line is a new drive. Delete the
file afterwards. Seen in game (2026-12-14): the whole way from the house to the mountain gate, both sides on and off, hedges, the beach slope, the
inventory and photo mode while riding, the keyboard. Not seen: a pad in a hand, Classic graphics beyond a look, other people's frame rates.
(9) **Frames to the screen** (`swap_before` in rock.cpp). Measured by recording every composed frame (2026-12-13, the owner's PC): the game makes
60 even frames a second, but in a window Windows showed the picture from two frames ago in between, up to 40 times in 12 seconds of running
(judder), and in full screen a single unfinished picture now and then (no colour grading, sometimes no sky: a pale flash). `glFinish` alone did
not cure the window (44, 30, 15 and 2 times). Now a window swaps at once after `glFinish` and waits for the composition (`DwmFlush`): 0 old
pictures in 12 seconds, against 19 the game's own way in the same run; the owner finds it much better. Full screen does `glFinish` before the
swap: no flash in 24 seconds, against one in 23 the game's own way (too few to be sure). `[rock] swap_mode` (window) and `swap_full`, 0..5, for comparing; only with a `trr_test.ini`. Nothing changes when V-sync is off.
The even way is not for every computer: the day after, with a virtual display beside the real one and the card at 660 MHz, the same build made 27
frames a second in a window and the game's own way 60 (`DwmFlush` alone came back 52 times a second there, every eighth time after two pictures).
So `swap_pick.h` times the frames, tries the game's own way for a second when they come late, keeps the faster one and looks again after 2, 4, 8 ...
minutes (trr.log: "frames to the screen"). `[rock] swap_pick=0` in a `trr_test.ini` switches that off, for comparing the modes.
At Home with V-sync, the automatic fallback keeps the GPU completion wait (mode 1). Mode 1 skips the A/B speed comparison.
In a window, three consecutive long waits inside DwmFlush (at least 80 ms and at least four display periods) also trigger
the fallback, even if the frames exceed the 250 ms loading filter. A retry ends on its first such wait.
At Home, if three out of sixteen driver swaps themselves block that long after the GPU fence, the same automatic
setting temporarily paces finished frames by the refresh clock instead (internal mode 6). Driver sync is tried again
after 30 s, backing off to 4 minutes on repeated stalls. Probes wait for half a second of stillness and abort
on the first blocked swap in the first 16 frames. V-sync off, explicit mode 0 and swap_pick=0 bypass this.
The unarmed Home chase camera damps small vertical oscillations on foot and in vehicles at control tick rate.
Large height changes, cuts, airborne jumps, aiming, look, editor, fixed and scripted views bypass the filter.
In the test channel, `camtrace N` (0..1200, 0 stops) logs the next N LookAt calls plus matching world frames.
Each camtrace row gives QPC ticks, player xyz, original eye and target, rendered eye and target, roll, camera type,
riding and override flags. Each viewtrace gives QPC ticks, blend fraction (0..256), eye and view axis at draw time.
For a flash, check trr.log for `incomplete Home frame` (a missing camera or unfinished post-processing in play, rate-limited)
and `frames to the screen` (presentation changes). The test channel also counts these misses over 120 world frames.
Neither the counters nor the game's internal shots can verify what the display actually showed.
At Home, [rock] sight_fade controls the maximum foreground fade in percent (90 by default, 0 disables it).
The world shader projects a soft corridor from the camera to the player and leaves the floor and the player's
end of the ray intact. On supported hardware, a 32-bit storage buffer at binding 5 records the nearest
obstructing surface per pixel. The post pass checks the scene depth and composites it once, even across
multiple cabin walls. Older drivers use a stationary screen-door pattern. Editor, photo, dialogue and
riding views skip the effect. The test channel can vary the setting in trr_test.ini while the game is running.
(10) **Beyond 128 blocks.** `HairControl` (0x568D0) takes the braid's joints out of a matrix in world units << 14, which wraps at 131072 units:
east of the beach her braid stood on end. `hair_range_patch` (proxy.cpp) puts each joint back next to the one before. Whatever else keeps
whole-world positions in a matrix has the same limit; everything else seen so far works relative to the item or the view.
(11) `capture_mode()` (wheel.cpp): overlays ask for the game's photo mode themselves. The minimap took it from what Lara's tick publishes, and that tick
stands still in photo mode.

**2.9.0-beta** (2026-12-15; from `trr-dev`; a preview, the town is unfinished): **Westborough and driving.** The town
was built on 2026-12-14/15 by another agent session in the game folder's `TR1-Gray-City`, `TR1-Westborough`,
`TR1-Westborough-Drive` and `TR1-Westborough-Traffic` work folders (each with Before/Build copies, a manifest and an
Install/Restore pair; not part of the release), in four steps on top of the 2.8 Lara's Home:
`gray_city.py` (ground, the opened bank wall, the checks), `westborough.py` + `borough_traffic.py` (260 buildings,
the cab, bus and saloon models in the empty KEY_HOLE1-3 slots, 23 loops, 109 walkers in `westborough.quest`),
`west90.py` + `market_mews.py` (the Westborough 90 in KEY_HOLE4, item 239, the shopfronts at the market entry;
`west90_blender.py` only renders it), `west_traffic.py` (`GYM.DRV`: driver poses and seats for every vehicle).
`laras_home/westborough_build.py OUT` runs the steps in order and leaves `OUT\build`, `quests`, `sounds` for
`package.ps1 -LarasHome OUT`; rebuilt that way, all 13 town files are byte for byte the ones tested in the game.
DLL: `estate_drive.h`, `estate_car.inl` (getting in and out, driving any vehicle through the bike's world and camera),
`street_traffic.h` (vehicle boxes, seats, contacts), `street_npc.inl` + `street_ragdoll.h` (HP 100 each, 15-point
bodies that fall, get up, or stay down at 0). Checked in the game before the upload: 60 frames a second in the town
(window 1600 x 1000, Ultra), the 90 driven up the high street, log "Traffic v2 active, 46 road vehicles, 168 physical
NPCs". Not checked in the game: driving a cab or a bus, hitting people, the Classic graphics.

**2.10.0-beta** (2026-12-17, on Nexus; an unfinished preview). A voiced Home prologue, the A37 and Rust & Rain,
objective markers, the bicycle, traffic boarding, street combat, local conversations and memory, weather
and night lighting. The offline companion is optional and ships separately as source. See
[CINEMA](CINEMA.md) for the staging pipeline, [ROADSTER](../laras_home/ROADSTER.md) for controls and
[residents](../laras_home/world/README.md) for the player-facing settings. Check both language packs,
all active WAV references and the matching motion, vehicle and level headers before distributing.

**2.11.0-beta** (2026-12-18, 5c991f3, on Nexus; still an unfinished preview; Lara's Home files: the 2.10.0-beta town
build with the opening's new cinema output, `package.ps1 -LarasHome <town> -Cinema <reel>`): weather and the hour
at Lara's Home (panel H), a sky worked out by the hour and the weather (`src/home_sky.inl`, `sky_atmo.h`,
`sky_photo.h`), a moving ocean (`src/home_ocean.inl`, `ocean_spec.h`), the F11 TRR menu (`menu.cpp` hub), the
model walk and the head-first turns in scenes (`home_motion.inl`), a new telephone conversation (`opening.reel`,
shot 38), recorded-sounding foley (`cinema_foley.py`, takes from a local worker via `cinema.py --foley`), and the
snow fixes in `rock.cpp`: a sky map (the highest face over each 128-unit column, Lara's Home only) keeps snow out
from under roofs, road markings (thin flat faces just above the road, PHD and HD mesh) are hidden under weather
snow, and the snow's light leaves out the material tint and the warm sun the builders bake into the vertices.

**After 2.9.0-beta** (2026-12-15; on `trr-dev`, not released): **the town joined up, and no more 383 HD pictures.**
- World (`laras_home/riverside.py`, `green.py`, `shore.py`; `westborough.py` runs them, so `westborough_build.py OUT`
  builds everything): the River Wend through the town with five bridges, the seafront (a ragged coast of sandy
  crescents between rocky points, two piers with lighthouses, a sea that heaves and breaks), Church Green (rooms
  180..183) from the river walk up to the churchyard's north gate; the town's trees are the countryside's TR2 tree;
  outdoors the music is the games' own ambience tracks (Ogg, through `stb_vorbis.c`). Seen in the game as a build
  installed by hand. Not judged by ear yet: the ambience volumes.
- `src/trg_size.h`: the game takes a `.TRG` of up to 2 GiB - 1 (it refused one over 64 MiB); GYM.TRG is 94 MB now.
- `src/wide_tex.cpp` / `wide_tex.h` (the header explains it all): **up to 2047 HD pictures a level**. Three limits
  were in the way: the DLL's list of 384 ids (and its TRM loader's cap), the exe's 512 x 512 texture array of 384
  slices (class 3, made once at start), and the vertex's layer byte (255). Now the list lives in a buffer of our own
  (the 4 instructions that address it retargeted), the exe's LoadList / LoadMore (interface table +0x240 / +0x248)
  are ours and make the array again with as many slices as the level needs (a multiple of 128, at most the GPU's
  limit, 2048 on a 4070 Super; it never shrinks), and the room vertex shaders are linked again with a decode:
  a layer 256..2047 keeps its low byte in the normal's w and its high bits, with the sway weight / 8, in a negative
  p[3] (`wide::encode`; no TR1-3 `.TRG` has a negative p[3]). Rough Rock's per-layer tables (class, grass, relief
  slice) are one `uvec4 uLayerTab[256]`, 16 bits a layer. `[engine] wide_textures=0` switches it off. Seen in the
  game with a test GYM.TRG of 450 ids (572 with the TRMs' own): 640 slices, the ground on layer 450 drawn with its
  picture and Rough Rock's look for it. The builder also supports wide layers (item 16).
- `src/testctl.cpp` / `testctl.h`: the test channel (section 3), so a test needs neither the keyboard nor the front.

## 2. Branches and rules

- `trr-dev` is the active branch and the source of truth. Since 2026-12-09 `main` follows it (the owner's call: a
  laptop builds from `main`); the tag `v1.0.1` marks the old 1.0.1 release. The earlier private repository (`tr123-mods`) is obsolete for TRR work; do not export it over
  `trr-dev`.
- Every push to `trr-dev` goes to `main` too, as a fast-forward (the owner's standing word, 2026-12-13: a one-person
  project), once the build is green: `git push origin trr-dev trr-dev:main`. Never force it.
- Do not, without the owner's explicit go-ahead: create a tag or a GitHub release, rename the repository, or upload to
  Nexus.
- Commit only after `build.ps1 -Test` exits 0 and shows both harness runs PASS. Never chain commit/push after a
  build in one command that could continue on failure.
- Keep personal information (names, mail addresses, local user paths) out of the repository and the Nexus text.
- No time estimates in plans. Decisions already made: product name TRR; core = modern controls and combat polish,
  cheats stay separate and off by default; no Super Weapons; plain zip, no scripts or installers; code signing on
  hold; headshot x3 (x1.5 for big enemies).

## 3. Build, test, package, install

```powershell
powershell -ExecutionPolicy Bypass -File build.ps1 -Test    # DLL + offline tests + harness (needs the game)
powershell -ExecutionPolicy Bypass -File package.ps1        # dist\TRR-<ver>.zip, dist\SHA256SUMS.txt
python -B -I laras_home\home_compile.py GAME STOCK TARGET NEW_DIRECTORY --stage STAGE --layout LAYOUT
```

### Ground and rooms in Lara's Home

What the picture shows depends on the rooms the portals let through that frame. Two mistakes made it flash while Lara
ran or drove, and both are easy to make again when the map grows:

- **A copy of the neighbour's ground.** Two rooms with the same stretch, lit and textured a little differently, take
  turns. `one_ground.py` names one owner for each stretch and takes the copies out (last step of `route_manor.py`).
  `kHomeLinks` in `src/room_links.inl` draws the owner with the rooms that look onto it.
- **A room the portals lose.** On open ground the way to a field that fills half the picture may lead through a gate
  behind the camera. `open_ground` in `src/room_links.inl` lists the rooms drawn whenever they are near and in view.
  New outdoor rooms belong there.

`soft_light.py` then lights natural ground as one surface. Checks: `test_one_ground.py DATA`, `test_soft_light.py`, and
in the game the test channel's `rooms near 24` against `rooms normal` from standing places all over the map: the two
pictures must be the same but for the waves.

### Native Home build

- GAME contains folders 1, 2 and 3. STOCK holds the six original files GYM.PHD, TRG, PDP, TEX,
  MAP and MAIN.SFX. TARGET is the tested 1 tree. Use a new, private output directory.
  The developer compiler uses the level readers, NumPy and Pillow. Players only need the DLL
  and reviewed data. The compiler never modifies a game installation.
- STAGE is the matching pre-scenery tree with DATA, TEX and ITEM subdirectories.
  LAYOUT is the portable scenery JSON used by the editor to build TARGET. Both belong
  to the developer. Players need only their original game files and the mod.
  The compiler records triangle selections, placements, lighting changes and render
  pass order. It refuses gaps, overlaps, unknown originals and changes to the
  reference build. Use --local-test to mark a directory as ineligible for release.
- The reference hashes and sources are pinned in laras_home/home_assets.json.
  Four DDS pictures use CPU BC7 encoding at six mip levels. Native hashes are
  separate from reference texconv hashes. Compare the decompressed pictures with
  python -B -I laras_home/test_home_dds.py REFERENCE_TEX BUILT_TEX.
- The planting table stores coordinates, room origins, scales, angles and hedge
  colours. Selectors in home_estate and home_scene are specific to this map.
  Review every new payload against its producer before changing the catalog. Rebuild
  using only the listed originals and the candidate recipe in an isolated tree,
  compare output hashes and run in-game checks before approving a new release.
- To test an isolated installation, back up all target paths first with the game closed. Start with
  the original six files, the matching proxy and a copy of the compiler output at `1/trr_home`.
  The run stub preserves the x64 argument registers, calls the builder outside the loader lock, then
  starts the mods before forwarding to the original run function. This lets quest and vehicle startup
  read the new files. An unsupported original DLL never starts the builder.
- `home.recipe` uses TRRH1 followed by source records (relative path, size, SHA-256), file records
  (target under 1, size, SHA-256), operations, end per file and done at EOF. Input 0 names content by
  hash under trr_home. Inputs 1..3 are game paths. Operations reference zero-based source numbers
  and byte offsets. copy takes a byte count, frames takes count, stride and bones, vertices takes count
  and layer, tile takes 65536, palette source and palette offset, layer takes old layer plus one and
  new layer. word writes an unsigned 16-bit ID. repeat references earlier bytes of the same output.
  rooms, pages, objects, meshes and nav handle classic levels. rider and grips adapt poses.
  lighting, estate and scene assemble HD geometry in drawing order. dds composites game
  pictures on the CPU. The corresponding Python programs and C++ readers share the
  same record layout. See src/selfbuild.cpp and test/selfbuild_test.cpp.
- The map after version 3.0 is stored on top of that first build, not compiled again. `home_update.py` compares the
  tested folder 1 with the reviewed first build and writes the next recipe: GYM.TRG gets a `town` operation
  (home_town.py, twin src/home_town.h: corrections as differences, kept triangles as positions, trees as poses, TRR's
  own geometry), GYM.PHD and GYM.DRV a `delta`, TRR's own files are replaced whole. It refuses a payload that holds
  bytes of a game file. Install its `built/` files before the last check in the game, then use `--pin`.
  FIRST and BASE are always the 3.0 output (firstRecipe and firstFiles in home_assets.json), whatever came between.
- `prior NAME SHA-256` lines name files of earlier TRR versions, from the 2.x zips on. They are replaced like our own
  and kept in the cache. The six originals 2.x copied over still have to come back from Steam first.
- A refused build shows a notice for half a minute with the file and what to do (home_card.cpp).
- All inputs and target identities are checked before staging. Backups are named by SHA-256 in
  `1/trr_home_cache`. After verifying staged outputs, the DLL writes a pending journal, replaces files
  and finally renames pending to installed. A restart rolls back an interrupted transaction before
  trying again. An unknown modified destination stops the build. Keep the cache when updating.
- Only a reviewed production recipe may enter `package.ps1 -LarasHome DIRECTORY -Game GAME`
  (optionally `-Video DECODER_DIRECTORY`). release/home_check.ps1 validates the exact recipe hash,
  permitted payload hashes, output names, reference hashes and stock-file collisions. Never use the
  local fixture as a release input. The old town and cinema staging folders are developer inputs only.

- Needs Visual Studio 2022 or its Build Tools (C++ workload). `build.ps1` finds MSVC and the game (Steam registry,
  or the `TR123_GAME` variable). The game is only read; a scratch copy is used.
- Offline tests (`test/*_test.cpp`) link the mod source against a fake game image in memory. `test/harness.cpp`
  loads the new DLL against a scratch copy of the real `tomb1_orig.dll`, checks that every hook's expected bytes are
  present, and then loads an altered copy that it must refuse. CI (`.github/workflows/build.yml`, windows-2022)
  runs the same without the game.
- `test/overlay_test.cpp` is a manual visual test of the menu overlay and is not part of `build.ps1`.
- The version is `TRMOD_VERSION` in `src/common.h`; `package.ps1` refuses a DLL that does not contain the title.
- Test runs can override settings without touching the user's `trr.ini`: a `trr_test.ini` beside it (same sections
  and keys) wins over it for everything read with `cfg_int` (logged as `(trr_test.ini)`). Delete it afterwards; a
  panel that saves still writes its values into `trr.ini`.
- **Test channel** (`src/testctl.h`; on only with a `trr_test.ini`): commands in `1\trr_cmd.txt` (write it whole: a
  `.tmp` renamed) run inside the game's input poll (`gate.cpp`), so they reach the title and the ring too and the game
  window can stay small behind other windows while the owner works: `hold <keys> <polls>` (`fwd back left right jump
  draw action walk look stepl stepr roll inv enter esc`, joined by `+`, or a hex mask), `release`, `wait <polls>`,
  `tp x y z room yaw` (ItemNewRoom, the camera with her), `gesture <name>` (Home standing gesture),
  `town inspect <item>` (Home traffic, rider and pedestrian state), `town stage <item> <x> <z> <yaw>`
  (Home collision test, temporarily hold an existing pedestrian 78/79 or traffic car 85/88 on a nearby
  floor within eight sectors for up to 600 ticks, coordinates in world units and yaw in degrees),
  `alarm` (Home crowd alarm with the optional `--spar` build), `shot <png>` (the frame read back from GL after Rough Rock's
  finish), `shotui <png>` (with the dialogue overlay) and `shotmap <n> <png>` (with the map drawn offscreen
  without taking input). For `shotmap`, use 0 to centre on Lara, 1 and up to centre on a quest destination in
  Tab order, or -1 for the minimap. A poll is a tick (30 a second) in a level, a frame in the menus. When all have run, `1\trr_cmd.done` says
  `done <n> level <l> lara <x> <y> <z> <room> <yaw>`. `[test] window=x,y,w,h` keeps the window there (on a level load
  the game grew it to 512 x 32768); a window handle in `1\trr_focus.txt` gets the front back from the game during its
  first 30 seconds (the game takes it at start, even when started with SW_SHOWNOACTIVATE). The game goes on at 30
  ticks a second behind other windows. With a valid test window, mouse look sees a fixed virtual pointer.
  It cannot centre, hide or restore the desktop pointer. The in-game overlays leave physical input alone.
  Send `mouseinfo` to log the counts of virtual reads and blocked cursor operations. If isolation cannot
  start, background commands remain disabled. Omit `window` for interactive mouse testing. Lara's Home takes 40..60 s to load: send `wait 60` until the line says level 0.
  Start a test: write `trr_test.ini` and `trr_focus.txt`, start `tomb123.exe` without activating it, send
  `hold enter 1` + `wait 90` until level 0. End: close the game, delete `trr_test.ini` and the channel's files.
- Local install (game closed): a helper that does what is needed is simple to recreate: build with tests, check the
  SHA-256 of `1\tomb1_orig.dll` (979990F9...), refuse while `tomb123.exe` runs, back up the old `1\tomb1.dll`,
  copy `build\tomb1.dll`, never overwrite the user's `trr.ini`.
- Pitfalls met so far: a Bash shell collapses backslashes (use PowerShell for Windows paths); `$home` is read-only in
  PowerShell; `trr.ini` is stored with LF line endings; a multi-line text replace through a Python one-liner once
  matched nothing without an error, so check diffs.

## 4. Code layout

- `src/proxy.cpp`: the proxy DLL. Loads `tomb1_orig.dll`, forwards the two exports, verifies the original's SHA-256,
  hooks the per-tick Lara control call site (`pre()` / `post()` of each mod), loads `trr.ini`, writes `trr.log`.
  `k_mods[]` lists all mods. A `Mod` is `{name, label, init, pre, post, on_toggle, on, available}`; `label` null
  means no menu entry.
- `src/common.h`: shared helpers (`cfg_int`, `cfg_str`, `install_entry_hook(fn, expected_bytes, stolen, hook, &orig)`
  which checks the prologue and builds a trampoline, logging). `src/game_tr1.h`: every RVA and struct offset.
- Mods (one file each): `giveall fly god air featherfall noslide grab facing dash weapon jump(+infjump) camera aim
  aimfire fair hitfx headshot`; `climb` (TR3 climbing on the walls a level's `<LEVEL>.CLB` marks: TR3's climb
  animations appended to the level's .PDP by trr_home climb.py, states 59..64 in extended copies of LaraAboveWater's
  two state tables, TestLaraVault / lara_col_hang / swimming collision wrapped for getting on) has no menu entry;
  `autopilot` and `kofont` are developer tools (Korean glyph slot proof of concept)
  without menu entries. `menu.cpp`: the start screen, Customize and Cheats (state machine `handle(Key)`, the
  feature table `kFeatures`, saving), one per-pixel-alpha overlay window (UpdateLayeredWindow) and the crosshair /
  hit marker window; `menu_draw.cpp` paints a `ui::View` (`menu_ui.h`) with GDI+ (a cached layer for what does not
  change on a screen, the rest per redraw: a few ms at 1080p). `gate.cpp` wraps the game's input poll (IFACE+0x60) so no game loop reads input while a TRR menu
  or the map is open (`input_gate_set(GATE_MENU / GATE_MAP)`).
- `map_core.cpp` (no game access: rooms read from raw memory, GetFloor-like lookup, sight rays, markers (keyholes,
  slots, levers, doors and their locks from the floor-data triggers), file format, drawing,
  the minimap's turned picture; tested by `test/map_test.cpp`) and `map.cpp` (the game side of the map and minimap:
  level tracking, trr_map files, overlay windows, input hooks). The control / draw phase hooks that stop the game are
  in `wheel.cpp` (`pause_hooks_install`, shared by the wheel and the map).
- Quests: `quest_script.cpp` (parsing, languages, conditions, which talk plays; no game access, tested by
  `test/quest_test.cpp`), `quest.cpp` (NPCs, zones, barriers, talks, the dialogue camera through `camera.cpp`'s
  LookAt hook), `quest_ui.cpp` (the GDI+ dialogue box), `lara_hd.cpp` (outfit switch, gun hands for Lara's Home).
  The format for level authors is `docs/QUESTS.md`, which `package.ps1` puts in the zip. `quest_logic.h`: routes and
  zones without game access.
- Sound: `sound_mix.cpp` (`.sound` files, WAV and IMA decoding, the games' Ogg tracks streamed through stb_vorbis
  (`stb_vorbis.c`, public domain, compiled once in `vorbis.c`), the mixer; no game access, `test/sound_test.cpp`) and
  `sound.cpp` (the hooks, which room is what space, the host's volumes; `test/sound_runtime.cpp`). The format is
  `docs/SOUNDS.md`, also in the zip. Settings `[sound]` in trr.ini.
- The HD countryside around Westborough uses `land::sample(x, z)` in `src/home_land.h`. Inputs are in
  sectors, output Y in game units (down is positive). `home_land.inl` fits a continuous grid under existing
  floors once per level load, then draws it before the water. `surfaced` marks streets and the inn for extra
  depth separation. Update those footprints when expanding the town. The relief is scenery. Walkable ground
  still requires level sectors, portals and collision in the builder. Check the bridge, west bank and the
  northern road from high oblique views and from street level after changing the grid.
- On the GPU grass path in `rock.cpp`, the blade budget is shared across all batches of 128 indirect commands
  in the frame. Reset the peak only at the frame boundary. Test snowy lawns with a stationary camera and
  compare several frames with the same patch in clear weather.
- Home interactions use `motion_match.h` for short searches inside authored clips, `contact_ik.h` for
  gaze, chest and four limb goals, and `balance_response.h` for recovery after an impulse. The first use
  is a [two-actor vehicle entry](ACTOR_CONTACTS.md).
- Settings: `trr.ini` (documented inline, one section per mod). A 1.x `trmod.ini` is read when there is no `trr.ini`.
- Engine limits: `trg_size.h` (a `.TRG` up to 2 GiB - 1), `wide_tex.cpp` (up to 2047 HD pictures a level; section 1,
  "After 2.9.0-beta"). Test channel: `testctl.cpp` (section 3).
- Hooks are guarded: a missing or mismatching prologue turns that rule or mod off and says so in `trr.log`;
  `fair.cpp` additionally wraps each hook body in SEH and switches itself off on a fault.
- `laras_home/`: the extended Lara's Home's level builder (Python; `laras_home/README.md`). It writes the
  level files from the player's own game data, so none are tracked (`build/`, `out/`, `backup/` ignored). It was
  the local repository `trr_home` until 2026-12-12 (merged with its history; old hashes in `Was-Trr-Home`
  lines: 28be12c = 2634266, a7a6b44 = f385c88, d96f0c2 = b20434d, 0b18605 = 181f777, c812f0f = 03e0b56).
  The DLL and the level meet in the quest files, the `.sound` files, `<LEVEL>.CLB` (climb.cpp), Atmos (rock.cpp) and
  home_exit_patch (proxy.cpp).

## 5. What is known about the game binary

Image base `0x180000000`, RVA = address minus base. Analysis was done with Ghidra (via an MCP server) on a copy of
`tomb1_orig.dll`; the decompiler output is read by hand, so the semantics below are **observed in code** unless
marked inferred. Item array stride `0xE50` at RVA `0x420D78`.

| What | RVA | Notes |
|---|---|---|
| Object setup | 0x414A0 | per object: hit points (two sets, which is used is not verified), flags. Creature ids 7-34. |
| AIInfo | 0x1F20 | `void(ITEM*, AI_INFO*)`. AI_INFO: +0 enemy zone u16, +2 Lara zone u16 (\|0x4000 unreachable), +4 dist^2 int32 (0x7FFFFFFF far), +8 ahead, +0xC bite, +0x10 angle i16, +0x14 facing i16. The engine's own "not seen" state: zone 0x4000, dist 0x7FFFFFFF, rest 0. |
| CreatureAnimation | 0x32A0 | `int64(item no, turn, tilt)`. Every enemy controller calls it; it applies movement, reverts to the old x/y/z and returns 1 when another creature is in the way. |
| ShotLara | 0x35050 | `bool(ITEM*, dist2, gun, dmg)`. Hit chance ((0x3100000 - d^2)/0x620 - 0x2000)/32768; d^2 >= 0x3100001 is a certain miss (ricochet). Only the five human controllers call it. |
| DamageLara | 0x5AEF0 | `(dmg, alt, time, flag, attacker ITEM*)`, attacker is the fifth (stack) argument and may be null. |
| Mood fn | 0x26D0 | not hooked. Creature block = pointer at item+0x50, mood int at +0x14 (0 bored, 1 attack, 2 escape, 3 stalk: **inferred**, the standard TR1 scheme). |
| EnableBaddieAI | 0x304D0 | 20 creature AI slots, the farthest enemy loses its slot when full. |
| Camera | 0x420C40 / 0x420C50 / 0x420C60 | position, target (int32 xyz), camera type (4 = cinematic). Move reference yaw 0x420CC4. |
| Far z (draw distance) | 0x2CB8DC | int32 view z <<14; InitWindow (0x75980) writes 0x40000000 (64 blocks) at 0x759BA (`C7 05 .. 00 00 00 40`). Read by the portal test 0x0E0A0 (clamped to 0x14000000 for the classic look), S_GetObjectBounds 0x64840, 0x758D0 and the sprite projection 0x736F0. 0x7FFFFFFF = 128 blocks, the 32-bit limit. |
| Draw list | 0xE030 / 0xDED0 / 0xE0A0 | `void(camera room)` starts the frame's room list and walks the portals. List int16[200] at 0x420AA0, length 0x420C34, the level's room count right behind it at 0x420C30: over 200 rooms would overwrite it (`DRAW_LIST_MAX`). View position 0x2CB92C / 93C / 94C, lens 0x2CB950, picture centre 0x2CB904 / 908, size 0x2CB8E4 / 8E0. |
| Reverb call | 0x2A15A | the call in TR1's level start that sets the host's reverb to type 3 for every level; hooked by `sound.cpp` (bytes checked). |
| Level loop | 0x174C0 | runs one level from start to end; its return is where the sounds stop and reverb 3 comes back. |

The `.TRG` (remastered rooms): a vertex's `n[3]` is its texture's layer, counted from 1 in the `.TRG`'s own id list; the
`.TEX` list (from 0) and its table belong to the `.PHD`'s faces. Faces are drawn from one side, except in mesh records
of type 14 (see-through glass); type 3 is a solid face with a reflection.

Item fields: +0x10 object id, +0x1C room, +0x22 speed, +0x26 hit points, +0x28 box, +0x58/+0x5C/+0x60 position,
+0x66 yaw, +0x1E4 flags (0x10 = hit). Boss ids 18, 23, 27-34; human enemies 27, 28, 30, 31, 32; animals 7, 8, 10-17, 19.
The engine has no camera or "in view" notion, no crouch/cover states, and at most 20 thinking enemies.
Prologue bytes used by the entry hooks are in `test/harness.cpp` and `src/fair.cpp`.

## 6. Fair Combat (`src/fair.cpp`, `src/fair_math.h`, `test/fair_test.cpp`)

Problem: with free aim an enemy that runs behind Lara, hugs her back or shoots from behind the camera can only be
answered by first turning the view. Rules ease only what happens out of view; everything in view stays as the game
has it. The "out of view" amount `t` is 0 within 70 degrees of the view direction and 1 from 130 degrees on (Lara
centred bearing off the camera line plus the aim view offset), blended in between.

| Rule | Hook | Effect |
|---|---|---|
| notice | AIInfo | a bored enemy behind her gets the engine's "not seen" state for up to `notice` ticks (36), scaled down to 0 between 3 tiles and 1 tile away (and only within 10 tiles); hunting, hit and boss enemies are exempt |
| ranged | ShotLara | out-of-view hit chance lerp to `ranged_hit` (0.25), at most `ranged_shooters` (2) out-of-view shooters per 30-tick window, first `ranged_first` (10) ticks of an exchange miss |
| no_pass, slow | CreatureAnimation | chasing animals cannot cross from her front half to her back half within `no_pass` (3072) units (restores the old position, released after 90 blocks); out of view and far they move `slow` (0.8) x, scaled in between 2 and 4 tiles |
| grace | DamageLara | non-human bites right after arriving out of view do nothing (`arrival` 8 ticks); a second out-of-view enemy's hit within `hurt_grace` (15) ticks is ignored |

Presets `gentle` / `standard` / `strict` / `off` in `[fair]`. Active only with modern aiming + Modern Camera + Modern
Controls. `trr.log` gets a "fair: 5 s: ..." summary while fighting; use it for tuning. The numbers are guesses.
Research and sources (Korean): `docs/ENEMY_FAIRNESS_RESEARCH_2026-12-03.md`. Close-range aim assist
(`[aimmode] close_assist`) lives in `src/aimfire.cpp`.

## 7. Open items

Play-test checklist (nothing below has been seen in the game yet):
1. Menu keys (Customize on Home, Cheats on F11; see item 13), menus draw, toggles work.
2. Hit marker colours: pale grey hit, white kill, amber headshot; no ring.
3. Headshot x3 and the blood burst; knock_off is off by default.
4. Fair Combat: do enemies still get stuck, does `slow` look like foot sliding, are bats/other flyers fine, is the
   notice delay readable, do gentle/strict presets make sense. Is mood 0 really "bored"?
5. Close-range assist feel (`close_assist`, 0 disables).
6. Aim mode: the known issue that stopping plays the game's stop animation.
7. Flare (off by default, `F`): does the remastered renderer light the room with it, and the classic one; does `F`
   clash with a game key; is the fire sound (sample 150) fitting. Research: `docs/FLARE_RESEARCH.md`.
8. Modern Camera `center_unarmed`: Lara centred with weapons away, the pan to the shoulder on drawing them.
9. `knock_off=1` with the remastered graphics: no second head on the neck any more (bones collapsed in the hook of
   0x6C190, see game_tr1.h `RVA_SKIN_*`); check that the neck looks clean on a wolf, a cat and a human.
10. Tester report (Nexus, 2026-12-03, clarified 12-04): the Modern Controls turn-round ledge grab (hold action and
   run off an edge: she spins round and catches it) never caught the ledge with TRR; tank controls were fine. Cause:
   Face Forward. The grab is REACH + anim 46 -> 161 (Turn180 effect) -> 95 (see game_tr1.h `RVA_TURN_GRAB_TEST`), and
   Face Forward's air rules put her yaw back to the take-off direction every tick, so LaraTestHangJump kept looking
   away from the ledge. Fixed (uncommitted): facing.cpp leaves her to the engine from the grab's first tick, or from
   any spin in the air (yaw more than 22.5 degrees off while airborne, e.g. the mid-air rolls), until she lands or
   hangs; facing_logic_test section 19. Check in game: the grab with Face Forward on, a mid-air roll, and that normal
   jumps still keep her facing forward.
11. Weapon Wheel (src/wheel.cpp, 2026-12-04, uncommitted): hold [wheel] key (MButton), point, release. The choice is
   written into the game's own hotkey slot (IFACE_HOTKEY) right before the hotkey handler 0x8750 runs; the control
   phase 0x8CF0 is hooked to stop the game while it is open; a WH_MOUSE_LL hook on the wheel's overlay thread takes the mouse
   while it is open. Seen in game by Claude (SendInput in Lara's Home, Give Everything): all five test directions
   picked the right slot, the shotgun appeared on her back after choosing it, the camera stayed still, mouse look
   came back after closing. What did not work and why: undoing the camera turn in the poll block (the exe keeps its
   own running total and the camera caught up after closing); the poll block's mouse fields (0x420CE4) stay 0 in a
   level. Still to check by a person: the feel of mouse_range 150, whether the middle mouse button is bound in the
   game, the uzis / medipack slots in a real level, controllers (the wheel takes the mouse only).
   Outer buttons (owner's request, same day): Give Weapons / Give Items (giveall.cpp split, giveall_request) and
   Fast Swap (weapon_mod, now default on); giveall and weapon have no menu label any more (the menu shows 18
   toggles). The buttons sit in the slot gaps nearest top-left / top-right / bottom and need the pointer past
   kReach 1.3 (it goes to 1.6). Seen in game by Claude: all three worked, the menu no longer lists them.
   Then a fourth button, Crosshair on / off (menu.cpp crosshair_set, [aimmode] crosshair is the start value); the
   four buttons now sit at the corners (fast swap bottom right, crosshair bottom left).
   Item models (src/model.cpp): the game's 1\ITEM\*_OPTION.TRM and its 1\TEX\<id>.DDS (BC7, mip 1 = 256x256) are
   read when the wheel first opens and drawn by a small software renderer (2x supersampled, z-buffer, bilinear,
   two-sided light). The pointed-at model is re-rendered every overlay tick at a turning yaw over a cached layer.
   BC7: all 8 modes; the 3-subset partition / anchor tables are from memory (modes 0 and 2 are under 3 % of these
   textures' blocks; a wrong entry would only tint a block). Flare dimmer: [flare] brightness scales the light's
   colour and a third of its reach; the wheel's mouse hook turns WM_MOUSEWHEEL on the Flare slot into 10 % steps
   and cfg_set_int writes it back. Seen in game by Claude: 6 models loaded, the shotgun turned, the dimmer went
   90/80/70/80 and trr.ini kept 80. Not seen: how the dimmed flare light looks in a level.
   2026-12-05, owner's report: the picture stuttered badly while the wheel was open, after using it movement and the
   aim mode stopped working, and guns she did not have were on the wheel. Changes (uncommitted):
   (a) The low-level mouse hook moved off the drawing thread onto a thread of its own (mouse_thread) that only runs
   the hook. Windows sends every desktop mouse event to the hooking thread and waits for the answer before it handles
   any further input, keyboard included; on the drawing thread every painted frame held that up. The hook lets
   everything through when the drawing thread has not ticked for 400 ms, and the flare dimmer's notches are only
   counted in the hook (the trr.ini write happens on the drawing thread). (b) `slowmo` defaults to 0, the game stands
   still while the wheel is open: the engine only has whole 30 Hz ticks, so 0.25 meant about 7 picture updates a
   second. The owner's game trr.ini had `slowmo=0.25` written by the earlier session; it was set to 0. (c) Only carried
   slots are on the wheel (the flare only with the Flare mod on), taken when it opens (g_vis / g_vn; ring index j =
   slot g_vis[j]). With fewer than 4 slots the outer buttons sit at the corners; within 12 degrees of a slot's middle
   the slot wins over a button. An empty wheel still opens for the buttons. (d) trr.log: "open with N slot(s)", and
   gun status / gun / requested at the choice and 1.5 s later. Which of (a) and (b) caused the lost movement / aim was
   not pinned down; the owner played the new build right after (23:37, a "Return to Egypt" save) and the log shows the
   wheel with 2, 4 and 7 slots, Give buttons, shotgun / magnums / uzis taken, and aiming and moving afterwards.
   Also giveall's "N new gun(s)" log count was always 0 (Inv_AddItem returns 0 for guns); it now counts by
   Inv_RequestItem before and after.
   2026-12-06, owner: much better, but under some conditions she still stops moving after using the wheel (they will
   say when it happens); and the wheel should simply pause the game like ESC, the time fiddling looked like a bug.
   Found: with the game stopped the picture still shook. The remastered renderer blends every frame between the
   last two ticks by RVA_FRAME_FRAC (0x2CB8D8, written by IFACE+0x80 at the end of the draw phase 0xD900); with no
   ticks coming the blend kept running, so whatever moved in the last tick (the camera too) slid back and forth 30
   times a second. The game's own Capture Mode (IFACE+0x374) draws with 256. Changes (uncommitted): slow motion and
   [wheel] slowmo are gone, the control hook gives no ticks while the wheel is open, and a draw phase hook pins the
   blend at 256 from the first frame after ticks were held back until the next tick runs (wheel_test section 4/5).
   If the overlay thread has not ticked for 1 s the control hook closes the wheel and the game runs on (section 10).
   For the movement report: trr.log keeps the last two sessions (trr.1.log, trr.2.log; proxy.cpp), every close gets
   a "wheel: 1.5 s after it closed" line with the movement keys (WASD / arrows), the game's input before and after
   the mods, the held mask IFACE+0x6E4, Lara's state / anim / speed / position, gun status, LARA_INFO+0x3C flags and
   the walk-to-item fields (+0x38 / +0x3A), the control scheme and the wheel / mouse hook state; and "watch:" lines
   (same state) when a movement key is down for 1 s while the game reads no movement, or the game reads movement for
   1.5 s while she stays within 64 units (forward / back only with tank controls; at most 40 a session; section 11).
   Ruled out on paper: the overlay window cannot take focus (WS_EX_TRANSPARENT | WS_EX_NOACTIVATE, HTTRANSPARENT,
   MA_NOACTIVATE); the hotkey handler 0x8750 only sets request_gun_type (and draw / hand meshes); the flare slot
   only adds a light.
   Same night, the owner: "she stopped, W A S D do nothing". trr.log: three wheel uses (the first opened while she
   ran), then "watch:" lines: keys W / D / W+A+S, input 1 / 8 / 0x1004 read, Lara state 2 goal 2 anim 103 (idle
   frames advancing), speed 0, guns 0, Modern Controls. Even the roll bit (0x1000) did nothing, so the input was cut
   before the state routine. Cause: Look. With Modern Controls 0xA10B0 (start of the land control 0x21250) toggles
   LARA_INFO+0x40 bit 0 on IN_LOOK (0x200) and, while it is set, runs the look routine 0x21150 and cuts the input to
   & 0x2000020. The owner's game had LARA_INFO+0x40 = 1 and head angles 0x33E9E0/E2 = -552 / -1720; clearing the bit
   with WriteProcessMemory let her move. The wheel key (MButton) is evidently also the game's Look: a tick that
   polled the press before the wheel stopped the game toggled look mode on (a race, hence "sometimes"; with the
   older slow motion the polls during the wheel toggled it every time, which was the first report's "movement and
   aim dead"). Fix: wheel_pre takes IN_LOOK out of the input while the wheel key is down and for 10 ticks after the
   wheel closed (hold_back_look; wheel_test section 12), and logs once "the wheel key is also the game's Look key".
   log_state shows "look mode". Installed by Install-OnExit.ps1 when the owner closes the game (DLL 1E3F4CBC).
   A second, short stop at 00:28:14.8 fits the same race: the wheel opened while she ran (13.8), she kept running
   (look only cuts the input while she stands: the run states clear the "look allowed" bit LARA_INFO+0x3C 0x08),
   stood at 14.8 and stayed, and the next wheel press (17.3) toggled look off again. Each use is a coin toss, so
   the stop came and went. (The game saw the press 3 ms before the overlay opened: raw 0x200 at 00:28:07.592.)

12. Map and Minimap (2026-12-07, owner's request: "a map that fills in where you have been, like other games, but no
   more guidance than that; keep it a hard game", then "a minimap too"). Engine facts (game_tr1.h, from GetFloor
   0x9A20, GetHeight 0x9E30, FlipMap 0x58020, the control phase): ROOM sector grid at +0x10, x / z +0x28 / +0x30,
   sectors along z / x +0x3C / +0x3E, flip twin +0x64; 12-byte SECTOR (floor data index, pit / sky rooms, floor /
   ceiling clicks); floor data at 0x420A60 (GetFloor's order: tilt, roof, door); flip status 0x420D64; level number
   0x105AB8 (V: 0 in Lara's Home); level timer 0x4F4BD0 (+1 per tick after LaraControl, 0 in a fresh level's first
   tick). Reveal: 36 rays from her feet out to [map] reveal blocks (3), through openings like GetFloor, stopping at
   walls, floors above her eyes and ceilings below them (eyes kept under the ceiling over her for low water
   tunnels). Saved per level (number + a flip-proof hash of the room layout) in 1\trr_map, every 10 s and on close;
   timer < 30 ticks when a level is first seen = started from its beginning = empty. The map pauses the game through
   wheel.cpp's control hook (map_holds_game). The game sees keys pressed on the map although the low-level hook
   takes them from Windows (Esc opened the inventory as the map closed): on the first tick after closing the game's
   held-input mask IFACE+0x6E4 is set to all bits, so every key still down is ignored until let go (seen in game:
   Esc no longer opens the inventory). The minimap is a second overlay window on the map's thread: paint() into a
   north-up picture round her, turned by the camera heading (camera position -> target) and cut round.
   Seen in game by Claude (Lara's Home, Modern Controls): level 0 named, the map opens / closes with M and Esc, zoom,
   drag (each injected mouse step moved it 55 px: Windows' pointer speed applies), right click centres, the map
   grows as she runs (20 -> 44 sectors), the minimap turns with the camera and hides under the TRR menu, the menu
   lists "Map (M)" and "Minimap". Not seen: a real level with water, holes, several storeys and flip maps; a saved
   game loaded mid-level (the file path is only tested offline); whether M is bound in the game's own controls;
   controllers (the map takes mouse and keyboard only). [map] debug=1 writes the room she is in to trr.log when the
   map opens, the game's input bits when the map key is pressed, and room changes.
   Checks the same day (owner: "test heights, secrets, cases where the map gets out of step"):
   - Offline against every real level (a throw-away tool that loads 1\DATA\*.PHD and UB\*.PHD into the running game's
     memory layout and runs map_core on it): GYM's hash equals the one the game produced (CA439040), so the layout
     matches the game; the 20 levels have 20 different hashes; swapping every flip pair keeps the hash and the twins
     in all 15 levels with flip maps; no opening ping-pongs or leads into a twin; every floor can be revealed from
     some floor; the only lookups that do not give back the sector stood on are zero-height sectors under a ceiling
     opening (the game's GetFloor does the same). Sight costs about 0.01 ms (worst 0.34 ms), a fully explored
     1600 x 1000 map 2-13 ms, the minimap 1-3 ms. Secrets (sectors with a "secret" trigger, 97): 36 can only be
     revealed from inside their own room, 33 also from 1-5 places next to it, 25 from more (big halls are made of
     several rooms), 3 are in flip twins (revealed once the flip has happened). The map shows no items, so a secret
     shows only as floor once she has been within 3 blocks with a clear view of it.
   - Found and fixed: the rooms were read only at the level start and on flip maps, but door objects turn a shut door's
     sectors into walls in memory and back when it opens (0x33540 / 0x33B20 write 0x81FF81FF at sector +8; pushed
     blocks change floor heights too). The rooms are now read again every 2 s (geometry_sig decides whether anything
     changed); map_test section 11b.
   - In game (Lara's Home): down the stairs into the hall (heights shaded, the room above lighter), M is not bound in
     the game (input bits 0 when pressed), the minimap hides under the game's inventory, the weapon wheel and the TRR
     menu, Map off hides it and M does nothing, the map closes when another window comes to the front, a smaller game
     window gets a smaller minimap in its corner.

13. Start screen, Customize, Cheats (2026-12-07). First the owner's request: "cheats can live on F11, but the things
   that make the game fun, the map, the wheel, should be On/Off at the start or in a menu and applied together" (they
   chose a window at the start plus Home, the recommended split, cheats off at every start, Give Weapons / Give
   Items moved from the wheel to the cheat menu). Then: "it should not look like a variant menu a mod adds, but like
   a well-made expansion that sets the game up to start with these modes: part of how the game starts, as simple as
   an On/Off switch, details in a menu of their own, cheats elsewhere with a different key". Mockups (HTML over game
   screenshots, rendered with Edge headless) were approved as they were ("very good, go ahead").
   - Start screen: when the title ring first polls input (the gate records the poll's return address; +0x1B8C1 in
     0x1B7B0, game_tr1.h `RVA_RING_POLL_RET`), the window has been in front 0.8 s and no level is played. TR1's own
     code also polls during the photosensitivity warning (+0x9EA39) and the logo screens (+0x6382E, about 12 s): a
     first build waited only for "TR1 polls" and opened over the Aspyr logo. The game's own logo stays visible (the
     veil is clear at the top); two cards, Classic / TRR, and "Customize TRR features" under them. `[menu] trr`.
   - Customize (`[menu] key`, Home; or from the start screen, which it returns to): `kFeatures` (13 mods + the
     crosshair, in 3 groups, with a description and up to two key / value lines; `%s` = the key from that section's
     `key`). The switches are a draft; Esc applies (`apply_mode`: mod on = TRR && in the set) and saves the mode and
     every feature's default_on / `[aimmode] crosshair`. With TRR on the draft starts from the switches as they are
     (so a wheel button change shows, and is kept on close). R = the recommended set (all but Flare and Modern
     Camera). In a level it holds the game (`menu_holds_game` in the wheel's control hook; `pause_hooks_install` is
     also called from `menu_start`, so this works with the wheel and the map off).
   - Cheats (`[menu] cheat_key`, F11): `kCheats` switched off in `build` whatever default_on says; Give calls
     `giveall_request` (it runs when the game goes on). Holds the game too. Same key for both: the cheats keep it,
     Customize moves to Home (End if the clash is Home).
   - Look (`menu_draw.cpp`): 1920 x 1080 design scaled to the window and centred; Palatino Linotype / Segoe UI;
     symbols as `\u` escapes (the compiler reads the source as the ANSI code page: raw UTF-8 arrows came out garbled).
     Every screen has a cached layer (veil computed per pixel, panel, headings, key hints) rebuilt only when the
     screen or the size changes; a redraw copies it and paints the rows: 2-5 ms in the game at 1080p (the first
     build drew everything every time with GDI+ gradients: 160-380 ms, and short key taps were lost meanwhile; the
     key edge also uses GetAsyncKeyState bit 0 now). Fade in / out with the layered window's constant alpha.
     `test/menu_test.cpp` drives every screen with keys and checks what is switched and saved, then paints each
     screen and checks the alpha where it must be solid / clear; with `TRR_MENU_PNG=<folder>` it saves PNGs over
     `bg_title.png` / `bg_level.png` from that folder (for looking at the design without the game).
   - Wheel: two outer buttons, Fast Swap (135 deg) and Crosshair (225 deg), placed in the gaps with 2+ slots.
   - Input gate (`gate.cpp`): every game input loop calls `call [IFACE+0x60]` with the 0x420CC0 block (ControlPhase
     0x8CF0, menu loop 0x1A230, demo 0x5FB0, title / inventory ring 0x189E0 and 0x1B7B0; checked with REA). The
     wrapper (installed from the menu thread's timer, re-checked every tick) still calls the game's poll, but while
     a source is set returns 0, zeroes the axes and the mouse movement (+0x24 / +0x28), puts back the camera fields
     the mouse turns inside the poll (+4..+0x11) and sets IFACE_HOTKEY to -1. When the last source clears, the first
     poll after it holds back everything it sees until let go (covers a menu that closes before the game polls
     again). `test/menu_test.cpp` covers rows, draft / Apply / Cancel, cheats off, Give, and the gate.
   - Seen in the game by Claude (2026-12-07, SendInput): the start screen opens as the title ring comes up (the
     same millisecond in the log), also with the window focused from the first second; with it open Left / Enter
     never reach the ring, and with it closed the same Left turns the ring; Down + Enter opens Customize over the
     title, a switch marks its row, Esc returns to the start screen, Enter starts as TRR; in Lara's Home, Home and
     F11 open Customize and Cheats and the level timer stops (+0 ticks in 1.5 s, +30/s after); Give Weapons gives 4
     guns; the minimap hides under the menus; trr.ini changes only as switched (checked against a backup).
   - Overlay windows and WM_CLOSE: .NET `Process.CloseMainWindow` (the test scripts) sends WM_CLOSE to the first
     visible unowned window of the process, which can be a TRR overlay (the menu, the minimap). DefWindowProc then
     destroyed it (the minimap vanished, the menu thread stopped answering) and the game never got the close; this
     looked like the game hanging on exit from a level, with 2.3.0-beta too. The overlays now pass WM_CLOSE on to
     the game window (`overlay_close_to_game`). The test scripts should post WM_CLOSE to the `TombWnd` window.

14. Map markers (2026-12-11, owner's request: "for this to work like a modern game, the places that need a key, doors
   (locked or not; the map must not open past a locked door), levers and buttons should show on the map from the
   moment the player finds them, so while roaming the player always knows the current goal"). Pickups, enemies,
   secrets and exits stay off the map (the 12-07 "keep it a hard game" choice). `[map] marks=1` (default 1).
   - Data (map_core `read_marks`, offline): every item in the rooms' item lists (ROOM +0x60, ITEM +0x1E next) whose
     object is a keyhole 137-140, puzzle slot 118-121 / filled 122-125, lever 55-56, door 57-64 or trapdoor 65-66.
     A door's lock comes from the floor-data triggers that name it (TO_OBJECT actions): key trigger -> key or puzzle
     piece (by the keyhole / slot item the trigger names), switch -> lever, trigger / pad -> walk (shown only as
     shut / open), anything else -> other; the strongest wins; no trigger at all -> not shown (scenery doors, e.g.
     GYM door 22). Checked offline over every TR1 PHD (a throw-away mirror of the parse): 0 parse anomalies; locks
     LEVER 108, walk 38, none 23, KEY 17, other 16, PUZZLE 8. Quest NPCs standing in PUZZLE_DONE slots are left
     out (`quest_npc_item`).
   - Found: a marker is found once an explored non-wall sector in the 3 x 3 block round it has its floor within 6
     clicks of the item. The area past a shut door stays unexplored without extra code: the door control writes
     walls over the door's sectors, so sight stops there until it opens. The file (version 2) keeps found and used
     per marker; version 1 files still load.
   - State (map.cpp `update_marks`, every 10 ticks): keyhole / slot done = item status != 0 (or the slot's object
     became PUZZLE_DONE), ready = she carries the key / piece (Inv_RequestItem); lever done = its state differs from
     the state of its object's first animation (OBJECT_INFO +0x48 = anim index: lever 192 state 1, door 196, read in
     game), used once pulled; door open = state 1. Status 3 (invisible) hides a marker.
   - Drawing (map_core `paint_marks`, `mark_icon`): gold keyhole, violet gem slot, cyan lever (light blue under
     water); ready ones glow with a second rim, waiting ones dim, used ones grey; doors a bar along the door's face
     (red + a badge of what opens it when locked, light when shut, thin green when open); trapdoors a square; two
     rings for 1.5 s when found. Minimap: clipped to its circle, ready markers outside get a pointer on the rim, her
     arrow drawn again on top. Big map: a key in the bottom left, one row per kind with counts, ready rows bright.
   - Seen in game by Claude (Lara's Home, 2026-12-11): 7 markers read (museum door, bell-tower lever, scenery door 22,
     4 NPCs); the museum door shows red with the lever badge from the library, the lever cyan with a halo when she
     reaches the tower top; pulled (E): lever state 1 -> 0, door state 0 -> 1, the map shows the lever grey and the
     door green; no markers on the town NPCs. map_test section 13 covers the parse, locks, found, state changes,
     NPC hiding, the file round trip (v1 and v2) and the drawing. Not seen: a real TR1 level with keys and puzzle
     slots (Vilcabamba: door 8 key, door 78 puzzle), underwater levers, trapdoors, timed doors.
15. Sound, people and bell (2026-12-13), still open: how it sounds to a person (levels were only measured); the
    texture classes of levels 2 to 15 have not been looked at since the fix; made-to-measure motions (NVIDIA Kimodo,
    text to motion) were researched, not tried: the weights want a licence accepted by the owner.
16. **Wide HD textures in the builder** (2026-12-15, implemented). See `laras_home/trg.py` and
    `laras_home/wide_test.py`. The final build with the original 250 IDs matched every file in the shore6 build.
    A separate test added 270 distinct DDS pictures and moved the original layers above 255. In the game all 642
    pictures loaded including models and the engine's four. Room floats of types 3, 14 and 17 moved to layers
    288..449. Room 11 kept its tiled floor and room 183 drew the new stone surface on layer 520. Other room
    parameter types still need a visual check on a level that uses them. The builder reserves space for all
    installed model pictures, so the computed upper bound can exceed the active count.
17. **Asset tools** (2026-12-15). `material.py` makes height and gloss maps for one picture or an entire TRG.
    The DLL accepts optional BC7 maps from `1/trr_materials` and keeps automatic relief for uncovered masonry.
    `preview_motion.py` retargets a Kimodo take into copies of GYM.PDP and GYM.DRV. The test channel accepts
    `gesture <name>` while standing. Keep the local test launcher, media jobs and model weights outside this
    repository. Voice, sound effects and timed music are local experiments. Use only original text-designed
    voices. Get the owner's approval for new model names, sizes and licenses before downloading anything.

    The optional Westborough finishes (`westborough_build.py --streets`) exercise layers 251 through 262
    in the playable town. Street geometry uses HD-only kerbs and sills so collision, vehicle routes and saves
    keep the same room layout. See `laras_home/README.md` for the picture slots and local pack layout.

Not built (ideas from the research): melee token / slot ring (limit simultaneous melee), chase hesitation, off-view
threat indicator, quick turn. Roadmap: a signature/AOB fallback so a game update does not switch the mod off,
optional exe-level render hook, signed installer or FOMOD (code signing is on hold).

## 8. Release and Nexus

- Mod page: Nexus "Tomb Raider I-III Remastered" mod 1147, name "Tomb Raider I Remastered Remastered" (not renamed).
  The 2.0.0-beta zip (tomb1.dll, trr.ini, README, CHANGELOG, no scripts) was uploaded as an update of the main file;
  the old 1.0.0 and 1.0.1 files (with Install.bat and PowerShell scripts) sit under "Old files" and were quarantined.
- 2026-12-03: `TRR-2.1.0-beta.zip` (from 138fd6e, tomb1.dll SHA-256 DC3C70B8...B555) was uploaded with "Update existing
  file" on the 2.0.0-beta main file, which moved 2.0.0-beta to "Old files" (not archived). The mod version is
  2.1.0-beta, and the file got a 4-line changelog. The short description now says 19 mods with a flare. In the full
  description: the intro, a Flare highlight, a Flare line in "All mods", the commit and hash, and 2.1.0-beta lines
  under "Changes since 1.0.1". It was listed with a green check right after the upload.
- 2026-12-06: `TRR-2.2.0-beta.zip` (from b444800, tomb1.dll SHA-256 67AAE482...3987) was uploaded the same way
  ("Update existing file" on the 2.1.0-beta main file, not archived; 2.1.0-beta is under "Old files"). The mod
  version is 2.2.0-beta (set by the file form's "Update mod version" box), and the file got a 5-line changelog.
  Short description: the weapon wheel and 18 mods (the field takes 350 characters; its counter shows 0 whatever
  is typed). Full description: the intro, a Weapon Wheel highlight first ("new" taken off Fair Combat and the
  Flare), the "All mods" list with Weapon Wheel in place of Give Everything and without Fast Weapon Draw/Holster,
  the commit and hash, and two 2.2.0-beta lines under "Changes since 1.0.1". The description editor is SCEditor:
  `sceditor.instance(<the bbcode textarea>).val(...)` sets it, and a typed key afterwards makes the form save it.
  The mod's own "Virus scan" line still read "Some suspicious files" right after (the old 1.0.x files); the new
  file offered a manual download.
- 2026-12-07: `TRR-2.3.0-beta.zip` (from 146ab07, tomb1.dll SHA-256 DE277EC9...B3FE, zip 2ACE5CFD...25D9) was uploaded
  the same way ("Update existing file" on the 2.2.0-beta main file, not archived; 2.2.0-beta is under "Old files"),
  mod version 2.3.0-beta, a 5-line changelog; the new file had its green scan check right away. Short description:
  the weapon wheel, the map and minimap and 20 mods (343 of 350 characters). Full description (changed in place
  from the page's own text, so the rest stayed byte for byte): intro (20 mods, 2.3.0-beta), a "Map and Minimap
  (new)" highlight first ("new" taken off the wheel), Map and Minimap in "All mods", commit and hash, two 2.3.0-beta
  lines under "Changes since 1.0.1", a known issue (the map takes mouse and keyboard only). Gallery: map, minimap and
  a new menu picture (20 switches, v2.3.0-beta) uploaded with captions and placed 2nd, 3rd and 6th; the old
  18-switch menu picture is hidden, not deleted. Gallery order only changes by dragging: a script that sends
  pointerdown on the card's grab handle, 25 pointermoves and pointerup works, then Save. The screenshots were taken
  in Lara's Home (the title ring ignored injected arrow keys this time, so Caves could not be started).
- 2026-12-07: `TRR-2.4.0-beta.zip` (from 1631cea, tomb1.dll SHA-256 B773C3BA...9598, zip D831D099...E4F0) was uploaded
  with "Update existing file" on the 2.3.0-beta main file (not archived; 2.3.0-beta is under "Old files"), "Update
  mod version" ticked (2.4.0-beta), a 5-line changelog; the new file had its green scan check right away. The
  Update button opens a native file picker: upload with file_upload to the hidden input instead. Short description
  rewritten for the start screen / Customize / Cheats (347 of 350). Full description changed in place by exact
  anchors (careful: the masked readout shows `=` as `_`, the real text has `[size=4]`): intro, a "Start screen,
  Customize and Cheats (new)" highlight first, the wheel's two buttons, "All mods" split into Features (Customize)
  and Cheats (F11), install step 3, "imports kernel32, user32, gdi32 and gdiplus", commit and hash, two 2.4.0-beta
  lines, known issues (Customize, keyboard only). SCEditor adds a line break after `[/list]` before a heading.
  Gallery: every picture of the old interface deleted (the three wheel shots with Give buttons, the 20-switch menu,
  the hidden 1.0 and 18-switch menus); six new ones (start screen, Customize on the title and in Caves, Cheats, the
  two-button wheel, the flare dimmer) with captions, placed first, the start screen as the thumbnail. Captions:
  hover a card, the ... menu, Edit title. Order: the same pointer-event drag on the card's grip svg, then Save.
  Screenshots: tr123-mods\release\nexus\screenshots (README.ko.md there lists files, order and captions).
- 2026-12-10: `TRR-2.5.0-beta.zip` (from 99fda95, tomb1.dll SHA-256 0E589F24...A160, zip 19B48792...2060) was uploaded
  with "Update existing file" on the 2.4.0-beta main file (not archived; 2.4.0-beta is under "Old files"), "Update
  mod version" ticked (2.5.0-beta), a 5-line changelog, the file description with the new commit and hash; the new
  file had its green scan check right away. The Update button only arms the hidden second file input: click it with
  HTMLInputElement.prototype.click patched to swallow the file input's click (no native picker), then file_upload to
  that input. Short description: Graphics added (350 of 350). Full description changed in place by exact anchors:
  "gameplay and graphics mod", intro and version, a "Graphics (new)" highlight first ("new" taken off the start
  screen), "Graphics [on]" in Features, commit and hash, "the graphics draw through the game's own OpenGL" (the DLL
  still imports only kernel32, user32, gdi32, gdiplus), two 2.5.0-beta lines, a Graphics known issue (lower Quality
  or switch it off). Gallery: six Graphics shots (Caves air, deep snow, Egypt relief, Atlantis, Lara's Home finish,
  the Graphics panel; 1920x1080 on Ultra, DLL 0E589F24) with captions, placed first; the start screen stays the
  thumbnail. An image title with an apostrophe got a 403 from media/save: write captions without apostrophes.
- 2026-12-11: `TRR-2.5.1-beta.zip` (from 8053d7f on branch `hotfix-2.5.1`, which starts at f13572a, the 2.5.0-beta
  code without the two later trr-dev commits; tomb1.dll SHA-256 74C810CE...6E69, zip 8B31AD7F...7EFF) was uploaded
  with "Update existing file" on the 2.5.0-beta main file (not archived; 2.5.0-beta is under "Old files"), "Update
  mod version" ticked (2.5.1-beta), a 4-line changelog, the file description with the branch, commit and hash. Same
  steps as 2.5.0-beta (patched input click, then file_upload). Full description changed in place by exact anchors:
  the intro's version, branch/commit/hash, "(2.0.0-beta to 2.5.1-beta)" and one 2.5.1-beta line; the short
  description has no version and was not touched. The fix was checked in game first: a 2.5.0-beta build froze in
  Vilcabamba on the run north to the first pool, this build did not. Reply posted under TarukNightclaw's report
  (10 Dec 5:33PM) with the update steps and the Graphics-off fallback. The game's mod page path is
  `tombraidertrilogyremastered`, not `tombraideriiiiremastered`. Unlike the last uploads, the virus scan was still
  running several minutes after this one.
- 2026-12-11: `TRR-2.6.0-beta.zip` (from 69ff606 on `trr-dev` and `main`; tomb1.dll SHA-256 0FF56B92...003A, zip
  73508656...60B6, 98.1 MB with the extended Lara's Home in `LarasHome\1`) was uploaded with "Update existing file" on
  the 2.5.1-beta main file (not archived), "Update mod version" ticked (2.6.0-beta), a 5-line changelog, the file
  description with branch, commit and hash. The zip is far over the Chrome extension's 10 MB file_upload limit, and a
  page on nexusmods.com cannot fetch from a local server (Chrome blocks it). What worked: split the zip into 9 MB
  parts, file_upload each part into a file input added to the page, join them in the page into one File (SHA-256
  checked in the page against the local zip), arm the row's Update (patched input click) and set the File on that
  input with a DataTransfer plus input/change events. Description: an author's note at the top (stabilizing next,
  report bugs at once with trr.log, Lara's Home ideas welcome, an apology to GOG players: Steam build 25209630 only,
  GOG to be bought and tested, no promise), Lara's Home and Map markers highlights, the Flashlight in place of the
  Flare (highlight, Features, Weapon Wheel text), install step 4 and its uninstall, "no game files" in About the DLL,
  commit and hash, three 2.6.0-beta lines, two known issues (long first start after a new version, Lara's Home a
  work in progress). Short description rewritten (350 of 350). Gallery: four pictures placed first (the coast, the
  town square, townsfolk talking, the map markers) and the two Flare pictures hidden (Hidden images, not deleted).
  The gallery's drag needs a pause after pointerdown (400 ms) and about 1.5 s between drags.
- 2026-12-11: `TRR-2.6.1-beta.zip` (from 203f1c5 on `trr-dev` and `main`; tomb1.dll SHA-256 C676A886...59E7, zip
  D2607B26...3966, 98.1 MB, the Lara's Home files byte for byte those of 2.6.0-beta) was uploaded with "Update
  existing file" on the 2.6.0-beta main file (not archived), display name "TRR 2.6.1-beta", "Update mod version"
  ticked (2.6.1-beta), a 4-line changelog, the file description with the new commit and hash. Same 9 MB parts as
  2.6.0-beta; the extension takes one part per file_upload call (two in one batch exceed its 10 MB limit). The form
  guessed the file version "2.6.1" from the zip name: type the full "2.6.1-beta". Full description changed in place
  by exact anchors: the intro's version, commit and hash, "(2.0.0-beta to 2.6.1-beta)", one 2.6.1-beta line (the
  rectangles round Lara, the shader progress) and the first-start known issue now names the progress card; the
  short description has no version and was not touched. The virus scan was in progress right after the upload.
- 2026-12-11: `TRR-2.6.2-beta.zip` (from b269dc0 on `trr-dev` and `main`, Lara's Home files from `trr_home` a7a6b44;
  tomb1.dll SHA-256 3B025A3D...3E66, zip 8FAED8BC...F4E3, 98.3 MB; against 2.6.1-beta only CHANGELOG, README,
  tomb1.dll, GYM.PHD and GYM.TRG differ) was uploaded the same way: "Update existing file" on the 2.6.1-beta main
  file (not archived), display name "TRR 2.6.2-beta", file version typed in full, "Update mod version" ticked, a
  4-line changelog (the seabed, far things into the sky picture, no white far water, the two changed GYM files), the
  file description with the new commit and hash. Full description by anchors: the intro's version, commit and hash,
  "(2.0.0-beta to 2.6.2-beta)" and one 2.6.2-beta line. One Chrome profile's new-site session had gone stale
  ("You have been logged out", then "Failed to fetch mod settings (403)" on every edit page while the account page
  still showed the user signed in); another Chrome window where the user was signed in worked at once. The virus
  scan was in progress right after the upload.
- 2026-12-13: `TRR-2.7.0-beta.zip` (from b11b579 on `trr-dev`, `main` the same day; tomb1.dll SHA-256 0655676F...5CDA, zip
  5FD93E28...EB0E, 105 MB with Lara's Home from `laras_home/`: GYM.CLB and 20 TEX files are new, GYM.PDP/PHD/TEX/TRG and
  the quest files changed) was uploaded the same way (13 parts): "Update existing file" on the 2.6.2-beta main file (not
  archived), display name "TRR 2.7.0-beta", file version typed in full, "Update mod version" ticked, the file
  description with the new commit and hash. Saving the file then opened an "Add changelog" window that wants the file
  chosen: type "2.7.0" in its list, pick it, Save (a 6-line changelog, on the page once). The virus scan was in progress
  right after. Full description by anchors (intro, the Lara's Home and Graphics highlights, updating, commit and hash,
  three 2.7.0-beta lines, a known issue). Its first saves answered 403 with a Cloudflare challenge ("Failed to save
  mod", `cf-mitigated: challenge`); opening the edit page afresh and saving once more a little later went through. If
  a check for people comes up on the page itself, that is the owner's to answer.
  The owner then could not find 2.7.0 on the page: the first heading read "A note from the author (2.6.0-beta)" and the
  news sat only in the change list far below. So a section "New in <version>" now stands above that note, and the short
  description (348 of 350) names the news too. At every release: rewrite both, leave the author's note to the owner.
  Pictures the same day: six 1920x1080 ones went into the gallery (26 items) and stand first: the Great Wall, the
  foreman, climbing, the far view in 2.6.2-beta and 2.7.0-beta side by side, Winston at the gate, the casting; the
  start screen stays the thumbnail. Three of them (wall, climbing, far view) also stand in "New in 2.7.0-beta" as
  `[img]` with the gallery picture's own address, so deleting one from the gallery empties its place in the text. The
  note's heading lost its version, "A note from the author"; its text is unchanged. The extension's 10 MB limit counts
  for a whole batch: two pictures per batch. A card dragged onto the first place lands second, so drag them up in
  reverse order and at the end drag the old first one down behind them. For pictures of a talk the game must stay in
  front: the mod's overlay, talk box included, hides while another program has the focus.
  Checked in game first with this DLL: the new English talks at the gate, the dressing room and the pistols; the way
  from the tunnel into Caves; Caves' air as before.
- 2026-12-14: `TRR-2.8.0-beta.zip` (from 26a45a3 on `trr-dev` and `main`; tomb1.dll SHA-256 B74DD83D...D0B3, zip
  B5362653...6B84, 121.6 MB; new against 2.7.0-beta: SOUNDS.md, `1\trr_sounds`, GYM.BIK and MOTORBIKE.TRM) was uploaded
  the same way (14 parts): "Update existing file" on the 2.7.0-beta main file (not archived), display name
  "TRR 2.8.0-beta", file version typed in full, "Update mod version" ticked. This time the form had an "Add changelog"
  part of its own, so nothing was asked after Save; a file's menu has "Edit changelog" for later. The virus scan was in
  progress right after. Short description rewritten (350 of 350), "New in 2.8.0-beta" in place of the 2.7.0 section with
  four gallery pictures as `[img]`, the Lara's Home highlight, install step 4 and uninstall (`1\trr_sounds`), commit and
  hash, four 2.8.0-beta lines, a known issue (the motorbike's handling). Gallery: six pictures placed first (32 items):
  the motorbike, the coast, the lane to the church, the congregation, the gestures, the avenue; a card dragged onto the
  first place landed first this time. The pictures come from the frame itself ([rock] profile=1 and debug_shot=n in a
  `trr_test.ini`), so nothing of the desktop is in them and the game need not be in front.
  The check in game before the upload paid off: the first build of 2.8.0-beta (e0e4d23) made 27 frames a second in a
  window on that PC (open item 9, Frames to the screen) and was never uploaded.
- 2026-12-15: `TRR-2.9.0-beta.zip` (from 42fee50 on `trr-dev` and `main`; tomb1.dll SHA-256 838DF5BF...67A8, zip
  C0D15E54...4BDD, 122.7 MB, 258 files; new against 2.8.0-beta: GYM.DRV, four TRMs, two TEX pictures and
  `westborough.quest`) was uploaded the same way (14 parts of 9 MB; the browser tool takes about 10 MB per call, and a
  batch of calls counts as one): "Update existing file" on the 2.8.0-beta main file (not archived), "Update mod
  version" ticked, seven changelog lines that start with UNFINISHED PREVIEW. Short description 344 of 350; "New in
  2.9.0-beta: Westborough, an UNFINISHED town (a preview)" with a "Please note" line, four `[img]` pictures and a "Not
  there yet" item; the Lara's Home highlight, commit, hash, two 2.9.0-beta lines and a known issue (Westborough is
  unfinished). The description box is SCEditor: setting the hidden textarea is not saved, only
  `sceditor.instance(textarea).val(...)` plus `updateOriginal()` and one typed key (a space and Backspace). Gallery:
  five pictures with captions placed first (37 items). Mouse drags did nothing this time; pointer events sent from
  the page (pointerdown on the card, 30 pointermoves, pointerup) moved the last card onto the first place, so the
  five went up in reverse order. The pictures come from the frame (`debug_shot`), with Lara put in place by
  `Teleport.ps1` (positive yaw only) and the camera turned by `CamAim.ps1`.
- 2026-12-17: `TRR-2.10.0-beta.zip` (packaged by Codex from 4d36ab9 on `trr-dev` and `main`; tomb1.dll SHA-256
  1D704FAD...FD6B7, zip 9B3E3995...DEDA3, 227.2 MB, with `1\trr_materials` and `1\trr_video`: libtheorafile.dll and
  four licence notices) was uploaded the same way (27 parts of 9 MB, joined in the page and checked there by SHA-256):
  "Update existing file" on the 2.9.0-beta main file (not archived), "Update mod version" ticked, eight changelog lines
  that start with UNFINISHED PREVIEW. Before the upload: `build.ps1 -Test` passed, a fresh DLL matched the zip's except
  the PE timestamp, and Lara's Home loaded in a small background window (393 HD pictures, a 512-slice array, "Traffic
  v2 active, 46 road vehicles, 168 physical NPCs"). In the background the game runs at about 4 frames a second with the
  2.9 DLL too: that is the background window, not 2.10. Short description 328 of 350; "New in 2.10.0-beta: A call at
  Croft Manor (an UNFINISHED preview)" with a "Please note" line, five `[img]` pictures and a "Not there yet" item; the
  intro, the Lara's Home highlight, install step 4 (`1\trr_materials`, `1\trr_video`), the imports (imm32 is new),
  commit, DLL and zip hashes, two 2.10.0-beta lines, and the known issue now covers the opening as well as the town.
  Gallery: Codex's five pictures of the Rust & Rain with captions, placed first (42 items) by the same pointer events
  sent from the page. "Generative AI usage" on the General page: AI-Generated ticked for the mod content and for media
  (the page text), with a line on how AI was used. One Save answered 403; the same Save went through on the next try.
  The file's scan: "Safe to use"; the mod page's "Virus scan" line read "Some suspicious files" that day and "Safe
  to use" by the next.
- 2026-12-18: `TRR-2.11.0-beta.zip` (from 5c991f3 on `trr-dev` and `main`, CI green on both; tomb1.dll SHA-256
  6D3CE4DC...2DD3F, zip 3092EE5A...14E49, 230.0 MB; Lara's Home from the 2.10.0-beta town build plus the opening's new
  cinema output) was uploaded the same way (26 parts of 9 MB, joined and checked in the page): "Update existing file"
  on the 2.10.0-beta main file, which moved to "Old files", "Update mod version" ticked, eight changelog lines that
  start with UNFINISHED PREVIEW. Before the upload: `build.ps1 -Test` passed, the zip's Lara's Home files matched the
  installed ones byte for byte, and the new DLL loaded Lara's Home in a small background window. Short description
  329 of 350. Description: "New in 2.11.0-beta: Weather, sky and sea (an UNFINISHED preview)" with five items and
  seven `[img]` pictures, then the 2.10 text under "Also in this preview (since 2.10.0-beta)"; the intro, the cheats
  now reached through the F11 menu (three places), commit and hashes, a 2.11.0-beta line under the changes, a known
  issue for the new weather, and the new sound effects named as AI-generated. Gallery: eight pictures with captions
  placed first (50 items) by the pointer events sent from the page; the coast ones were taken in clear weather set
  through `trr_test.ini` (`[weather] kind=0`, `wet=0`), because the saved setting was snow, and the menu picture
  was redrawn by `menu_test` (`TRR_MENU_PNG`) so that it shows the new version. Every Save went through first time;
  the mod page's "Virus scan" line reads "Safe to use".
- 2026-12-20: `TRR-3.0.0.zip` (from 2f41042 on `trr-dev` and `main`, CI green on both; tomb1.dll SHA-256 37CCAE55...0391B, zip
  EEF48713...BCB8, 139,435,165 bytes, shown as 133.0 MB). `LarasHome\1\trr_home` now holds the 421 mod `.bin` files
  and `home.recipe` (591F3B66...2768) instead of built game files, next to `trr_video`; the DLL builds Lara's Home
  from the player's own folders 1, 2 and 3 at the first start. Uploaded the same way (15 parts of 9 MB, joined and
  checked in the page): "Update existing file" on the 2.11.0-beta main file, which moved to "Old files", "Update mod
  version" ticked, six changelog lines, the file description with commit and DLL hash. The first `Update` click went
  to the "Update" category chip above the list, which has the same text: click the button inside the file's row.
  Before the upload: `build.ps1 -Test` passed (53 of 53 tests, the harness ALL PASS); the 421 `.bin` files share no run
  of 512 bytes or more with any of the 441 game inputs (stock TR1 GYM and MAIN.SFX, TR2, TR3); in the Steam depot
  manifests only the six stock GYM files and MAIN.SFX are among the 776 output paths. Claude did not run this DLL in
  the game (the game was in use); Codex's real-game run of the same recipe took 9.6 s at the first start and 2.5 s at
  the next. Short description 332 of 350 (the GraphQL API returns only its first 240 or so characters). The
  description was rewritten for 3.0.0 with no preview or beta wording (nine `[img]` pictures, a "New in 3.0.0" list,
  install step 4 with `trr_home` and `trr_video`, updating from 3.0+ and from 2.x). The 16 gallery captions with
  preview or beta wording were renamed through the page's own `POST /api/flamework/mods/media/images`
  (`{"action":"edit-title","gameId":6144,"imageId":...,"title":...}`, the id is in the card's React props) followed
  by `POST /api/flamework/mods/media/save`. After a reload the General page asks "Leave site?" because SCEditor
  re-normalises the saved text; leaving loses nothing.
- Updating from 2.x: the 2.x Lara's Home was copied into the game, and the builder refuses to overwrite files it does
  not know. After Steam's Verify a 2.x player still has `1\trr_quests` and nine leftovers (`DATA\GYM.DRV`,
  `DATA\GYM.MOT`, `ITEM\WB90.TRM`, `ITEM\WBCAB.TRM`, `ITEM\WBSALOON.TRM`, `TEX\1188.DDS`, `1204`, `1205`, `1206`);
  README.txt (UPDATING) lists them. Otherwise only `trr.log` says "selfbuild: failed: preserving unknown file" and the
  game's own Lara's Home loads.
- Nexus comments: the tester Binhuxt (03 Dec) reported the camera, ledge-grab and two-heads issues. The reply under it
  (owenkdev, 03 Dec 10:46PM) asks for the exact ledge-grab moves (open item 10).
- What was learned about the quarantine: Nexus publishes no list of blocked file types. Its help page names
  "potentially malicious file types", scanner hits, nested archives, password protected and unreadable archives. A
  support answer quoted on the Nexus forum says most .bat and almost all .exe/installers are quarantined, and a
  clean VirusTotal report is not enough. The 1.0.1 zip scored 1 of 67 on VirusTotal (one vendor, a generic
  heuristic) and carried `contains-pe`, `obfuscated`, `detect-debug-environment`, `long-sleeps` tags, which a
  hooking DLL naturally triggers. Which of scripts, DLL or the one detection caused the quarantine is not known.
- Every new upload restarts the scan. Do not delete a blocked file while a review is pending (it breaks the version
  history). Support is reached at support@nexusmods.com with the mod link, the source link and build steps; a
  ticket for the 1.0.x quarantine is open. A follow-up mail about the new upload has not been sent.
- The version label `2.0.0-beta` was chosen to say "not play-tested". Changing it means a rebuild, a new zip and a
  new upload.
