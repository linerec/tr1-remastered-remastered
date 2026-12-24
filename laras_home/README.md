# laras_home: the makers of Lara's Home, the country and Kingsmere

The developer side of the extended Lara's Home. It reads the player's own game files (TR1's GYM, TR2's ASSAULT and WALL, TR3's climb
animations and more) and writes a new TR1 Lara's Home: the house and its grounds, the coast, the mountain with Winston's gate and the way down
to Caves, the country with the A37, and at its end Kingsmere, a harbour town of 1997. No game files are in this repository, and none are
in what is shipped: players build the level on their own machine, see [Native Home build](../docs/DEVELOPMENT.md#native-home-build).

| Folder | What it makes |
|---|---|
| here | the house, its grounds, the coast and the mountain; the scenes; the quests; the tools for the level files |
| `shire/` | the country between the manor and Kingsmere: hills, the A37, farms, the lighthouse, animals, the seasons on the ground |
| `city/` | Kingsmere: streets, houses, rooms, traffic, people, what they think and say, its sounds, radio and papers |
| `quests/` | everything people say and ask for, English and Korean ([format](../docs/QUESTS.md)) |
| `handkit/` | [HD hand contact](../docs/HAND_CONTACT.md) for props in gameplay and films, with reusable local poses |
| `motions/` | captured and generated movement, with its [notice](motions/NOTICE.md) |
| `vehicles/`, `vehicles_def/` | the cars one can drive ([vehicles](ROADSTER.md)) |
| `world/` | optional local or model-driven talk for the residents ([how](world/README.md)). Off until started |

Until 2026-12-12 it was a separate local repository (`trr_home`); its commits came in with their history, and each names its old hash in a
`Was-Trr-Home` line.

## Build, install, package

The level is made in three steps, the town beside it. Each reads the folder the one before has written.

```powershell
python -I build_home.py                     # the house, grounds, coast, mountain: build\ (GYM.PHD/TRG/TEX/PDP/MAP/CLB, MAIN.SFX, TEX\, ITEM\)
python -B -I westborough_build.py OUT       # the first town of 2.9 to 3.0, its cars, drivers and motion banks, on top of build\
cd shire
python -B -I run.py paint LEVEL\TEX paint.png
python -B -I run.py build DATA KEEP.npz EDGE.npz LEVEL     # DATA: the level so far, with Kingsmere's room in it (city/level.py). Takes the old
                                                           # towns out, lays the country in their place; GYM.LND is its exact ground
python -B -I run.py check LEVEL CITY.trc

cd ..\city                                  # Kingsmere: one file, city.trc, and what goes with it
python -B -I run.py kingsmere PLAIN.trc EDGE.npy
python -B -I run.py traffic add PLAIN.trc NET.trc
python -B -I run.py soundmap NET.trc BASE.trc edge=EDGE.npy
python -B -I run.py rooms BASE.trc CITY.trc ROOMS.trr people=DIR
python -B -I run.py citizens build CITY.trc FOLDER
python -B -I run.py minds build FOLDER
```

The first town is not in the game any more, but its level is still the ground the country is laid on: its rooms, items and motion banks keep their
numbers, and old saves can be read because of that. `westborough.py`, `west90.py`, `layby.py`, `downland.py` and the scripts they call are kept for this
step only. Whoever looks for how something in today's game is made looks in `shire/` and `city/`.

`install_home.py install | status | restore` puts the first step into a game for a look (game closed; it backs up the originals once).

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

## The house

- `frontdoor.py` widens the front door between the hall and the porch. Its leaves, and those of the study, are not in the level: `src/house_doors.h`
  makes them, in the wood of the panelling beside them, and `src/home_doors.inl` draws them with the room, so that they can open. The small table for
  the second telephone comes from the same bench. `door_sound.py` makes their sounds, `house_sounds.py` one tune of the stories.
- `church.py` also builds the stone spire. `museum.py`, `closet.py` and `worksite.py` are the museum behind the library, the dressing room and the
  building site at the Great Wall. `homesound.py` makes every sound of `sounds\home.sound` from nothing.
- Windows: TR2's are solid and face out, TR1's face in (`drop_panes`, `windows_in` in `build_home.py`); openings to TR2 rooms that are not there have
  shutters.

## Scenes and stories

- `opening.reel` is the shooting script of the scenes: the call, the way out of the house, the Copper Kettle, the parting. `cinema.py` turns it into the talks
  of `quests/home.quest`, with or without recordings. [Home cinematics](../docs/CINEMA.md) has the commands.
- `python -B -I cinema.py OUT --write-source` after every change of the reel. With `--takes DIR` it measures the recordings, and cuts, captions, lips, score and
  Lara's own steps follow their lengths.
- `stages.json` says where a room of Kingsmere serves as a set; `stage_plan.py` checks every mark and camera of the reel against its plan.
- `quests/kingsmere.quest` holds the people who come to Kingsmere on special days and what they say; `quests/errands.quest` the twelve stories. Their talks,
  townspeople, cars, clocks and pins are described in [QUESTS](../docs/QUESTS.md). `python -B occasion_spots.py check CITY.trc FILE.quest` looks whether
  somebody can stand where a quest puts him.

## Movement

The matching motion pack enables an extra animation pass at 30 Hz. The player keeps the game's movement, animation numbers and input timing; the draw hook
uses a temporary pose. Set `motion=0` under `[home]` to disable it.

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

Clips are baked from the compact tracks in `motions/` (`daily_motion.py`, `errand_motion.py`, `cinema_motion.py`); no model process or network access is needed in
play. Lara's walk in the scenes is a clip of its own and moves her by a table, `src/lara_walk.h`.

## Unarmed moves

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

## HD layers and asset previews

Run these commands in `laras_home`. Use new output folders outside the game.

```powershell
python -I wide_test.py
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

## Tools

- `trlev.py` / `trg.py` read and write the level files; most other scripts are inspection tools used while building.
- `gt\` holds the in-game test scripts (PowerShell): `gt\rock\RestartHome.ps1`, `Teleport.ps1`, `Tour2.ps1` and so
  on drive the running game for screenshots (`gt\rock\shots\`, ignored).
- [Vehicles and motion library](ROADSTER.md) covers Blender export, boarding, drivers, street reactions and named clips.
  Keep PHD, PDP, DRV, MOT, the vehicles' TRMs and the DLL of one build together.
- `people.py` places the congregation and walkers and checks both directions of each route against sectors,
  floor tilts, room portals, static collision boxes, town furniture and standing townsfolk. `npcanim.py` adds
  the seated loops and an unarmed monk's standing idle to both animation sets without taking new object slots. After a build, run
  `python -I itemcheck.py` and `python -I validate.py`; `python -I npcpreview.py out/npc` draws the built classic
  poses and route plans; add `--models` to draw the human contact sheet. Only five of the forty human models have
  empty hands and plain clothes, and three of those can walk, so each is used twice, in pews far apart.
- `python -I sndlook.py <wav>` draws a sound to look at.
