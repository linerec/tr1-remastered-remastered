# laras_home: the extended Lara's Home

The builder of the extended Lara's Home that the TRR release zip carries as the optional `LarasHome` folder. It
reads the player's own game files (TR1's GYM, TR2's ASSAULT and WALL, TR3's climb animations and more) and writes a
new TR1 Lara's Home: the grounds, the countryside, a church with the museum lever, the coast, the mountain with
Winston's gate, the passage to TR2's Great Wall and the way down to Caves. No game files are in this repository.

Until 2026-12-12 it was a separate local repository (`trr_home`); its commits came in with their history, and each
names its old hash in a `Was-Trr-Home` line.

## Build, install, package

```powershell
python -I build_home.py              # writes build\ (GYM.PHD/TRG/TEX/PDP/MAP/CLB, MAIN.SFX, TEX\, ITEM\)
python -I install_home.py install    # game closed: backs up the originals once into backup\, copies build\ in
python -I install_home.py status     # which version is in the game
python -I install_home.py restore    # puts the game's own Lara's Home back
python -B -I westborough_build.py OUT  # Westborough (2.9.0-beta) on top of build\: OUT\build, quests, sounds
.\package.ps1 -LarasHome laras_home  # in the repository root: the release zip with the LarasHome folder
```

- Python 3 with numpy and Pillow. texconv (DirectXTex) from `%TEXCONV%` or `~\tools\texconv\texconv.exe`.
- The game folder is `TR123_GAME` (the same variable `build.ps1` reads), else the path in `trlev.py`.
- `build_home.py` also needs files that are made once and not tracked: `out\sky\golden.png` (the sky picture,
  `skyprep.py`) and `out\snd\clips\*.wav` (the coast sounds, `sndprep.py`). `backup\` holds the game's own level
  files, taken by the first install. `build\`, `out\` and `backup\` are ignored.
- Limits the build asserts: a classic room at most 4096 vertices, GYM.TRG under 2 GiB (the game alone refuses one
  over 64 MiB and shows the classic rooms without the sky room; TRR's proxy takes up to 2 GiB - 1, `src/trg_size.h`),
  at most 4096 object textures and 120 texture pages, 251 HD texture layer ids (the build has 250): the DLL takes
  up to 2047 now (`src/wide_tex.h`), but this builder still writes a layer as one byte (open item 16 in
  `docs/DEVELOPMENT.md`). Not asserted but just as hard: 254 rooms.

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
