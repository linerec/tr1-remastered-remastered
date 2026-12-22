# laras_home: the extended Lara's Home

The developer builder for the extended Lara's Home. See [Native Home build](../docs/DEVELOPMENT.md#native-home-build) for the player-side compiler and release checks. It
reads the player's own game files (TR1's GYM, TR2's ASSAULT and WALL, TR3's climb animations and more) and writes a
new TR1 Lara's Home: the grounds, the countryside, a church with the museum lever, the coast, the mountain with
Winston's gate, the passage to TR2's Great Wall and the way down to Caves. No game files are in this repository.

See [Westborough districts](DISTRICTS.md) for the countryside plan, site entrances and traversal tests.

See [Home cinematics](../docs/CINEMA.md) for the study call and Rust & Rain sequence,
the editable shooting script, voice continuity, Blender fittings and isolated test shots.

Until 2026-12-12 it was a separate local repository (`trr_home`); its commits came in with their history, and each
names its old hash in a `Was-Trr-Home` line.

## Build, install, package

```powershell
python -I build_home.py              # writes build\ (GYM.PHD/TRG/TEX/PDP/MAP/CLB, MAIN.SFX, TEX\, ITEM\)
python -I install_home.py install    # game closed: backs up the originals once into backup\, copies build\ in
python -I install_home.py status     # which version is in the game
python -I install_home.py restore    # puts the game's own Lara's Home back
python -B -I westborough_build.py OUT  # Westborough (2.9.0-beta) on top of build\: OUT\build, quests, sounds
```

- Python 3 with numpy and Pillow. texconv (DirectXTex) from `%TEXCONV%` or `~\tools\texconv\texconv.exe`.
- The game folder is `TR123_GAME` (the same variable `build.ps1` reads), else the path in `trlev.py`.
- `build_home.py` also needs files that are made once and not tracked: `out\sky\golden.png` (the sky picture,
  `skyprep.py`) and `out\snd\clips\*.wav` (the coast sounds, `sndprep.py`). `backup\` holds the game's own level
  files, taken by the first install. `build\`, `out\` and `backup\` are ignored.
- Limits the build asserts: a classic room at most 4096 vertices, GYM.TRG under 2 GiB (the game alone refuses one
  over 64 MiB and shows the classic rooms without the sky room; TRR's proxy takes up to 2 GiB - 1, `src/trg_size.h`),
  at most 4096 object textures and 120 texture pages. Allow 254 rooms. The HD picture budget is 2047 including
  the TRG list, four engine slots and the additional distinct pictures from TRM models. The builder includes
  installed models and applies the build's ITEM overrides.

## Unarmed moves in Westborough

Use `python -B -I westborough_build.py OUT --spar` to include the optional moves and generated Foley.
For a separate patch from an existing traffic build, use `python -B -I spar.py OUT/build PATCH`.
The patch has a matched GYM.PDP and GYM.DRV for the DATA folder, and a sounds folder for trr_sounds.
Back up affected files and close the game before installation. The traffic build without the SPR1 trailer
keeps its original controls. The DLL setting `[quests] sparring=0` disables these moves.

Stand on dry ground with empty hands. Tap Attack near a person for a contextual slap. Use E for conversation.
Hold Aim to raise the guard. With equipment in inventory, hold Walk while entering guard. Tap Attack once
per beat, keeping Aim held. Holding Attack gives one hit. Move or release Aim to leave the stance.

Once in guard, release Walk. Tap Walk again in the last six ticks before a frontal hit
to parry. The strip shows the incoming strike. Tap Attack within 18 ticks of the parry
to counter the same person with a body shot. The response starts a new chain.
Holding Walk cannot parry twice. A normal guard still reduces damage.

The prompt counts connected hits. At 30 ticks per second, count the following windows from each contact,
including the brief impact pause. Both paths end in a kick and temporary knockdown. A miss, changing targets,
or a press between windows breaks the chain.

| Rhythm | Hit count | Press after each contact (ticks) |
| --- | --- | --- |
| Steady | 3 | 17–24, 17–24 |
| Quick | 5 | 8–13, 4–9, 4–9, 8–13 |

The target cannot counter during a successful chain. Bystanders can watch or run. A provoked person can
approach and counter. A guard reduces counter damage. A fallen person recovers through the traffic physics.

## The A37 and the Rust & Rain Inn

In a CAB2 build with `--cycle`, cross Avenue Bridge on the A37 and take
the first left at the crossroads. The Rust & Rain is on the right, opposite
the shops. Walk through the open doors to meet Larson. Continuing
north past the town instead takes you onto a country circuit. The two arms
rejoin at the north end and have separate routes back into town.
The first trip starts by answering the desk telephone in the room upstairs
and using the wardrobe for town clothes. For the expedition, hire Callum
in the square or Geoffrey at the estate gate. Collect the pool key, change
in the dressing room, recover the beach pickup and speak to Winston.

### Finding objectives in Home

Press **M** (the configured map key) to see the current main quest in gold
and optional conversations in turquoise. **Tab** centres the map on each
remaining destination in turn. **Space** returns to Lara. A and B identify
the two possible hires. Hiring either removes both offers. Later, the two
letters identify separate items to collect. Locations appear before the
surrounding floor is explored. The minimap shows nearby destinations and
keeps distant main goals at its edge.

The Home prop renderer places badges above nearby targets during play.
The panel counts the four unique villager conversations and nine audition
interviews, including a refusal. The fourth conversation needs the pistols.
Progress follows the current Home quest session. No markers are written to
the explored map file.

To extend an existing 186-room CAB2 **staging** build independently, run
`python -B -I layby.py BUILD NEW_OUTPUT [--voices DIR] [--night NIGHT_TEX]`. The inputs stay
untouched. Use the resulting PHD, TRG, PDP, DRV and MOT together with the
updated quest scripts and proxy. The 199 rooms include fourteen road rooms
and the riverside block in room 198. The inn uses
items 249 to 252. The contact at the counter and the idler in town both
use object 27 and keep separate item numbers. The attendant and the
contact have their own gestures. Item 252 uses its own six-second wait
loop and a separate introduction timed to the voice. The seated scene
includes a hand-off with a close-up of the cheque and uses six additional
MOT clips solved from the player's skeleton in `inn_acting.py`. The first
249 items and the offsets of the existing motion clips stay unchanged.
The road check walks the circuit centreline, both town exits, the street
across the old room boundary in both directions and a route to the counter.
A standalone run also puts optional audio in `NEW_OUTPUT/trr_sounds`.
The three moving vehicle bodies are built by `traffic_cabins.py` in the
preceding CAB2 step. Keep those ITEM files with the new district. Parked
cars behind the railings and the pub motorcycles are static scenery.

To check assembled geometry, run
`python -B -I model_audit.py BUILD ITEM inventory.csv --bindings DATA/GYM.MAP`.
The report lists room geometry, static placements, items, classic mesh slots
and every TRM in ITEM. The optional MAP supplies explicit model aliases.
An empty alias can also mean the default model is in use. Axis-aligned
triangles include floors, vehicle glass and masonry. Collapsed triangles
include classic compatibility faces and triangle fans. Check the actual
silhouette and placement in the game before changing the model.

The complete builder accepts `--inn-voices DIR`. Supply original 44.1 kHz
PCM16 WAVs, mono or stereo. The seven lines of `hill_call` use
`hill05.wav`, `hill06.wav`, then `hill00.wav` through `hill04.wav` in that
order. The four lines before the call optionally use `hill_bill.wav`,
`hill_question.wav`, `hill_shelf.wav` and `hill_contact.wav`. The next
two lines after the call use `hill_aside.wav` and `hill_help.wav`.
The optional recruitment takes are `hire_c1.wav` through `hire_c4.wav`
for Callum and `hire_g1.wav` through `hire_g4.wav` for Geoffrey.
Include their timing files and any matching `_music.wav` files in
the same directory as the seven call recordings. `hire_acting.py`
bakes both sides of each conversation into the MOT. Run
`python -B -I test_daily_motion.py NEW_OUTPUT` on a standalone road
build to check stance continuity, timing and foot drift.
Missing dubbing leaves the subtitles playable by hand. Each line
can have a separate score, for example `hill02_music.wav` beside
`hill02.wav`. Match the frame counts and pad with silence to time the
entrance. The music slider controls the score. Optional `hill_pub.wav`
loops while the camera is in the bar (room 198). All use the same WAV
format. Voice models, recordings and generated takes stay outside the repository.

To align a new English take, run `python -B -I lip_sync.py line.wav "Spoken words"`
with PocketSphinx and FFmpeg available. Include the generated
`line.wav.lip` beside the final WAV. The builder checks its timing and
checksum and copies it with the audio. Leave 2.8 seconds at the start
of `hill06.wav` for the reaction, throw and landing. Use `--lead-ms 2800`
to mark that passage as silence even if you add paper sounds. The reply
appears with the voice. See [QUESTS](../docs/QUESTS.md) for rig settings.

### Optional inn video link

The local HD movie supplies the picture on the small display. The game
reads `1/FMV/HD/CAFE.OGV` on a worker and retains a muted 192 by 132
pixel window in memory. No movie files go into a mod build. This feature
uses the 1920 by 720, 14.985 fps, 4:2:0 version and the HD props renderer.
Without that movie or the optional decoder the call continues on audio.

Use the Windows x64 build of [Theorafile](https://github.com/FNA-XNA/Theorafile/tree/70fef0f8f38727da61039a23c7003f481f583e1c)
in `1/trr_video/libtheorafile.dll` alongside its four license notices.
Build the upstream library with its Visual C++ project or the generic C
source list from its Makefile. Keep the decoder and the notices outside
the repository. The proxy does not fetch a decoder or launch an external player.

## Motion and recovery in Westborough

The matching Home traffic and motion pack enables an extra animation pass at
30 Hz. The player keeps the game's movement, animation numbers and input timing.
The draw hook uses a temporary pose for unarmed ground movement, practice and
impact reactions. It uses the Face Forward drawing hook (the default split setting)
for the player. Nearby walkers also have a separate pose on each rig. Their walk
cycles advance by distance. Set `motion=0` under `[home]` to disable this visual
pass. The traffic physics and pedestrian speed changes remain active.

- The feet track the floor below each ankle. The solver bends the leg at its
  original joints and preserves the orientation of the foot. Turning sharply,
  leaving the ground or changing rooms by teleport discards the previous stance.
- The spine responds to changes of speed and direction. A landing compresses
  the legs briefly. The normal clips take over during climbs, swimming and rides.
- The renderer skips residents and cars at 120 blocks from the current camera.
  This avoids long streaks across the screen when distant joints wrap around.
  Their routes and collisions continue, including during a scripted camera shot.
- Fallen residents use weighted constraints, joint limits and friction. A settled
  body can move again when struck or when the floor changes. A survivor braces,
  crouches and rises to the original idle pose once clear of traffic.

To inspect a take with the test channel, use `follow -1 120` for four seconds
beside the player or `follow 25 150` for five seconds beside the porter.
Use `follow -1 0` to stop. A test can offset the camera from the actor's
feet in world units. For example, `follow 32 180 -740 -853 -1170` looks
across the greengrocer's counter. Use an open area for the side camera.
The test log reports horizontal ankle displacement per tick for moving, fully
weighted feet before and after the visual pass. It excludes airborne feet.

## Everyday motion

The CAB2 build bakes the compact Kimodo tracks in `motions/daily.json`
and `motions/errands.json` through `daily_motion.py` and `errand_motion.py`.
It uses the installed actor rigs and each
person's quest idle. See [the action library](world/README.md#resident-actions)
for the selection rules. No model process or network access is needed in play.

For a local rebake against a CAB2 directory containing `GYM.PDP` and
`GYM.MOT`, run `python -B -I daily_motion.py bake SRC OUT` from this directory.
Use a new output directory. The command copies the original non-daily clips
into the new bank and writes its JSON index. The corresponding level must
use the same bench and counter heights from `town.py`. Rebuild the Westborough
level for changes to the furniture and keep its TRG, MOT and DLL together.
Run `python -B -I test_daily_motion.py BUILD` with the finished CAB2 directory
for tests of the feet, bench, counter, phone glass, handoffs and receiver.
The Westborough CAB2 build also runs `errand_sound.py`. For a separate
local sound bank, use `python -B -I errand_sound.py OUT`. Install the
resulting `errands.sound` and `errand_*.wav` together in `1/trr_sounds`.

## Traffic and exterior detail

A moving car can knock Lara aside in Westborough. Damage depends on the closing speed,
vehicle and whether she is in a cabin. A bus hits harder than a taxi. Only the first
contact counts until the car clears her. Parking, moving away and grazing the side
do not trigger damage. The red part of the health strip shows the loss.
The matching Home traffic build also uses the constable's HD geometry for the sergeant
when the game substitutes its stock 21-joint mesh for his 15-joint rig.

The landscape pass in `westborough_build.py` calls `exterior.py` to finish the market,
estate surroundings, river and promenade. Visibility across the walls uses additional
portals in GYM.PHD. GYM.TRG contains the new HD surfaces. Install both together.
The rooms, floor commands and actors retain their numbers. To check the pass against
the same build before detailing, run `python -B -I exterior_test.py BEFORE AFTER`
with the two folders containing GYM.PHD and GYM.TRG.

## HD layers and asset previews

Run these commands in `laras_home`. Use new output folders outside the game.

```powershell
python -I wide_test.py
python -B -I westborough_build.py OUT --pictures pictures.txt
python -I layhist.py OUT/build/GYM.TRG
python -I laycount.py OUT/build/GYM.TRG
python -I material.py 23 JOB
python -I preview_motion.py "A person shades their eyes with one hand." TAKE --seconds 3
```

The optional `pictures.txt` lists extra decimal DDS IDs separated by whitespace. The files must already be in the
game's TEX folder or in the build. Appending reserves layers and shifts the sky references. To draw a new surface,
assign its layer in the mesh. Layer numbers start at 1. Use `trg.read_vertices` for geometry, keep the layer in
`VDT['n'][:, 3]` and call `trg.packed_vertices` for disk records. Layers above 255 use the weight's sign bit and
three high bits. The weight is rounded to a multiple of eight and capped at 32760. Room parameters remain floats.

`material.py` sends a PNG reference to an agy worker for Nano Banana 3. Give it a TRG path in place of the number
to process each distinct room picture once. Each job has its own reference hash and response. Review the results
before installation, especially atlases and reflection images. With the game closed, place selected files from
`JOB/trr_materials` under `1/trr_materials` after backing up any files they replace. The maps are BC7_UNORM,
512 square with six mips. Red carries height and green carries gloss. Missing or unreadable maps use the usual
Rough Rock path. Depth and gloss both follow the relief setting.

Motion generation uses the local Kimodo installation in WSL and its cached weights. The preview folder holds
six takes, the selected JSON and copies of the level animation and traffic files. Use `--take 0` through
`--take 5` to try another in the same folder. The preview uses the existing wave slot (165). The optional
`--test SCRIPT.ps1` runs a local launcher with the output folder as its argument. It should back up and install
both files while closed, start the game in the background, send `gesture wave` in the test channel and restore
the files after capture. Without a launcher the command only writes preview files.

### Church Green and the cove

The `route_manor.py` command builds the western fields, bandstand, Church Green
entrance, cove shortcut and lookout after setting the manor grades. Use the
199-room input to this stage, before adding the vehicle fleet. The command
reads `build/tree_proto.npz` from the Home build. Pass `--tree PATH` if the
TR2 tree prototype is in a different directory.

The same command runs `downland.py` after the estate paths. It reuses the
three fields north of town (175 to 177) and appends 53 rooms. Keep the
earlier room numbers stable for traffic, story triggers and checkpoints.
Run it once on the 199-room input, then build the fleet. Ship the PHD, TRG,
DRV and SRF together with the matching DLL.

`one_ground.py` and `soft_light.py` finish the ground: one owner for every
stretch, and light that runs across the squares it is made of. Check them with
`python -B -I test_one_ground.py DATA` and `python -B -I test_soft_light.py`.

Check the completed 253-room level with `python -B -I test_downland.py DATA`.
The test follows the floor portals through the west pasture, the river
path behind the inn, the A37 and the coast. It checks both sides of all
14 approaches. The hills beyond the playable boundary are scenery.

Check the older town paths with
`python -B -I test_estate_links.py DATA`. The check reads the PHD, TRG and
SRF files and verifies the walkable connections in both directions, the
west hillside and the clearance at the quay.

### Optional Westborough finishes

```powershell
python -I street_test.py
python -B -I westborough_build.py OUT --streets PACK
```

Give the builder a folder containing your own `TEX/<id>.DDS` files and optional matching
`trr_materials/<id>.DDS` maps. Both use 512 × 512 BC7_UNORM with six mip levels. Keep the data channels
linear when converting material maps. The builder adds only the pictures available in the folder. It writes
the finished HD mesh, the original classic rooms and the selected assets to `OUT/build`. Without the option
the original build still works. These pictures and their source jobs stay outside the repository.

| Picture | Surface |
| --- | --- |
| 6100, 6101, 6102 | Granite setts, paving slabs, brick |
| 6103, 6109 | Two storefronts with different window displays |
| 6104, 6105, 6110 | Upper floors with two sash windows per panel |
| 6106, 6107 | Doorway and bay window |
| 6108 | Stone plinths, projecting sills and kerbs |
| 6111 | Market displays with the bakery above the pub, each half 2:1 |

The pack may also supply maps for existing wood and tile pictures 17, 23, 25 and 34. The original albedo
for these stays in the game. Check the staged files before installing. For an existing matching Westborough
build the changes are confined to `DATA/GYM.TRG`, the new TEX pictures and the maps. Use a DLL with wide
texture support, close the game and back up any files being replaced.

### Time of day in the Home remaster

A new borough clock starts at 08:00 and can resume from the residents' journal.
One game minute takes 90 simulation ticks.
The Home shaders preserve daylight until 17:00, fade to night by 21:00 and
bring the light back between 04:30 and 08:00. This uses the Rough Rock render
path in level 0. Classic graphics and campaign levels keep their own lighting.
In a test session, `town time 22:00` advances the simulation clock to the next
occurrence of that time. It also affects residents and memory ages.

#### Rain and vehicle lights

The borough clock also drives the weather. On the first day, showers start at
08:24 and 20:30, last 52 and 145 game minutes respectively, and leave a film
of water that drains over the next 64 game minutes. Later days use a forecast
based on the day number. Reloading the residents' journal restores the same
weather without storing another file. Rain sound uses the SFX and ambience
levels and softens under cover.

The CAB2 taxi, saloon and bus use the positions of the pairs of lamps in
`coachwork.py`. The nearest six powered vehicles illuminate the road in rain
and after dusk. Rear lamps brighten on deceleration. The HD post-process
traces the colour and depth of the current view for reflections on the town
streets and A37. Outside the screen it approximates the light from the sky,
street lamps and vehicles. The effect depends on the HD post-process, the
camera and the surface height. The rain shelter bounds for the inn and road
bridge must follow the layout if those structures move.

In the test channel use `town weather clear`, `town weather rain` or
`town weather wet` (after rain) for comparisons. `town weather auto` restores
the forecast. These overrides reset with the level, independently of the
journal. To check the automatic evening cycle on day one, advance to 22:00,
23:05 and 00:40 in order.

#### Window textures

For lit shop windows and street lamps, start with the optional street pack
above and the cycle build. Use a fresh directory for each output.

```powershell
python -B -I night_windows.py PACK/TEX NIGHT_TEX --texconv texconv.exe --references STUDIES
python -B -I westborough_build.py OUT --streets PACK --cycle BICYCLE.npz --night NIGHT_TEX
```

`night_windows.py` needs Pillow, NumPy and texconv. Optional reference studies
are square relights named after each daytime picture, e.g. `6104.jpg` or
`6104.png`. Omit `--references STUDIES` for the built-in pane lighting alone.
The masks are specific to the window layouts of the street pack. The script
preserves unchanged BC7 blocks at all six mip levels and produces pictures
6313–6317 and 6319–6321 (daytime ID plus 210), with 6322 for lamp glass.
Keep source images, references and generated textures outside the repository.

For an existing 186-room CAB2 build, pass the same `--night NIGHT_TEX` to
`layby.py`. Install the matching level files, the new TEX files and the proxy
together. The renderer blends illuminated panes individually and shades the
surrounding surfaces with up to twelve nearby lamps. The building refit,
manor furniture and planting are built by `architecture.py`, `manor_joinery.py`
and `hedgerows.py` during the A37 pass.

## Street details in the scenery recipe

Areas 06 through 11 cover the two banks, the inn, outer terraces and the
country circuit. They use HD scenery and leave the classic floors, vehicle
routes, quests and gameplay slots alone. Keep the centre of each junction,
the carriageway, doors and bus stops open when editing.

The optional placement field `dressing` selects extra detail during the bake.
`shade` and `tree` soften contact with the pavement or grass. The baker uses
the final positions, so removing an object also removes its shade. `tea`
fits the round ANTARC table, and `apples`, `pears` and `oranges` fit the
open ANTARC crate. `lorry` closes the COMPOUND cargo bed and enables the
paved service yard in room 186. To retain these additions, copy the decorated
placement in the editor. Its small parts travel with the parent.

## Editing Home scenery in the game

Run these commands in this directory. Use an existing vehicle stage as BASE, a
fresh directory for each output, and the installed trilogy directory for GAME.

~~~text
python -I scenery.py BASE PREVIEW --game GAME --editor
python -I scenery.py BASE EDITED --game GAME --edits DRAFT
~~~

With the game closed, back up the files being replaced. Use the stage's matching
level files and copy its local `trr_editor/scenery.tsv` and `trr_editor/scenery.mesh`
into the game's `1/trr_editor/` folder together. The mesh cache contains geometry
from the installed games. Keep it local and out of release archives.

Press F8 in Lara's Home. Point at an HD scenery object and use M to move it,
C to place a copy or B to detach the whole placement into the recipe's
detached list. V starts a fresh placement from the local palette. Comma and
period cycle through it. Turn the wheel to rotate 15 degrees per step, or
hold Ctrl for one degree. N toggles a 128-unit grid. Click to save or press
Esc to cancel the preview. Ctrl+Z undoes the last edit and Ctrl+Y redoes it.
The editor protects gameplay items, collision meshes and supports.

The transparent mesh shows the proposed placement. After the click, outlines
mark the source in orange and the destination in green. The installed level
stays intact. DRAFT is the file named `edits-<recipe digest>.json` under `1/trr_editor`.
Keep the matching source recipe. To edit a previously rebuilt level, supply
its `trr_editor/recipe.json` with `--recipe` on the next build. Always start
the build from BASE to avoid doubling the existing scenery. A draft for a
different recipe is rejected. The builder rechecks placement heights and
engine limits before the new stage is ready. Only install a validated stage.

### Optional local trilogy palette

To browse HD scenery beyond the placements on the current map, use a private
asset catalog for the same installed trilogy. LIBRARY is a separate output folder.

~~~text
python -I editor_library.py GAME CATALOG.json LIBRARY
python -I scenery.py BASE EDITED --game GAME --recipe RECIPE --edits DRAFT --catalog CATALOG.json
~~~

With the game closed, put the matching pair of library.tsv and library.mesh
in 1/trr_editor alongside the current map's scenery files. Keep the catalog,
thumbnails and both mesh caches on the local machine. Only the selected preview
mesh is loaded. V opens the palette, starting with variants on this map.
Page Up and Page Down jump between groups by game, asset type and category.
Comma and period step through entries. Hold Shift to move by ten.

A catalog entry is copy-only and identified by its source ID and content hash.
An unavailable catalog entry leaves an existing draft read-only. A successful
build retains the portable source metadata, including the crop for centred HD
kits. Use the updated recipe and matching scenery cache for subsequent edits.
The palette includes static HD scenery and room cuts. It does not allocate
gameplay slots or create collisions, NPCs, driveable vehicles, working doors,
sprite effects or quest items. The ground, per-room triangle and texture limits
still apply. Review the build report before installing any new level.

## Files

- `build_home.py` builds the level from the modules: `country.py` (fields, roads), `town.py`, `church.py`,
  `museum.py`, `closet.py`, `interior.py` (generic rooms), `coast.py` / `coastland.py` / `seasky.py` / `coastsnd.py`
  (the coast, its sky and sound), `mountain.py`, `greatwall.py` (the wall on the mountain), `wallport.py` (TR2's
  Great Wall opening rooms past the mountain tunnel), `worksite.py` (the building site and its foreman at the east
  tower's door, where the port ends), `climb.py` (TR3 climbing data), `extras.py` (imported models),
  `motorbike.py` and `bike\` (Lara's motorbike: the model, built by `bike\model.py`, and TR3's rider animations fitted to it).
- Westborough, the town west of the house (unfinished): `westborough_build.py` runs its steps on top of `build\`:
  `westborough.py` (the streets and 260 buildings; `gray_city.py`'s ground and checks) with `borough_traffic.py` (cab,
  bus and saloon models, their loops and the walkers, `westborough.quest`), `west90.py` (the Westborough 90 and
  `market_mews.py`'s shopfronts; `west90_blender.py` renders the car in Blender, not needed for a build) and
  `west_traffic.py` (`GYM.DRV`: every vehicle's driver poses and seats). Each step checks the hashes of what it builds on.
- `trlev.py` / `trg.py` read and write the level files; most other scripts are inspection tools used while building.
- `gt\` holds the in-game test scripts (PowerShell): `gt\rock\RestartHome.ps1`, `Teleport.ps1`, `Tour2.ps1` and so
  on drive the running game for screenshots (`gt\rock\shots\`, ignored).
- [Vehicles and motion library](ROADSTER.md) covers Blender export, boarding, drivers, street reactions and named clips.
  The `--cycle` build ends with `traffic_cabins.py`. It adds two working doors to each traffic model,
  eight reusable drivers and the five additional rhythm attacks. Keep the resulting PHD, PDP, DRV, MOT,
  vehicle TRMs and DLL together.
- [Westborough residents](world/README.md) adds optional local or model-driven schedules and dialogue in English and Korean. It is off until started.
- `quests\` holds Lara's Home's quest files (Winston, English and Korean); `docs\QUESTS.md` is the format.
- `people.py` places the congregation and walkers and checks both directions of each route against sectors,
  floor tilts, room portals, static collision boxes, town furniture and standing townsfolk. `npcanim.py` adds
  the seated loops and an unarmed monk's standing idle to both animation sets without taking new object slots. After a build, run
  `python -I itemcheck.py` and `python -I validate.py`; `python -I npcpreview.py out/npc` draws the built classic
  poses and route plans; add `--models` to draw the human contact sheet. Only five of the forty human models have
  empty hands and plain clothes, and three of those can walk, so each is used twice, in pews far apart.
- Windows: TR2's are solid and face out, TR1's face in (`drop_panes`, `windows_in` in `build_home.py`); openings to
  TR2 rooms that are not there have shutters (`shutters`).
- `church.py` also builds the stone spire; `frontdoor.py` cuts the front door of the house and hangs its open leaves.
- `homesound.py` makes every sound of `sounds\home.sound` (wind, sea air, cave, bell, organ, the villager's babble)
  from nothing, into `build\SOUND`; no recording is used. `python -I sndlook.py <wav>` draws one to look at.
