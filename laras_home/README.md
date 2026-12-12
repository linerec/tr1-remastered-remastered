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
.\package.ps1 -LarasHome laras_home  # in the repository root: the release zip with the LarasHome folder
```

- Python 3 with numpy and Pillow. texconv (DirectXTex) from `%TEXCONV%` or `~\tools\texconv\texconv.exe`.
- The game folder is `TR123_GAME` (the same variable `build.ps1` reads), else the path in `trlev.py`.
- `build_home.py` also needs files that are made once and not tracked: `out\sky\golden.png` (the sky picture,
  `skyprep.py`) and `out\snd\clips\*.wav` (the coast sounds, `sndprep.py`). `backup\` holds the game's own level
  files, taken by the first install. `build\`, `out\` and `backup\` are ignored.
- Limits the build asserts: a classic room at most 4096 vertices, GYM.TRG under 63 MiB (the game drops a level
  picture's tail past 64 MiB), at most 4096 object textures and 120 texture pages. Not asserted but just as hard:
  251 HD texture layer ids (the build has 250) and 254 rooms.

## Files

- `build_home.py` builds the level from the modules: `country.py` (fields, roads), `town.py`, `church.py`,
  `museum.py`, `closet.py`, `interior.py` (generic rooms), `coast.py` / `coastland.py` / `seasky.py` / `coastsnd.py`
  (the coast, its sky and sound), `mountain.py`, `greatwall.py` (the wall on the mountain), `wallport.py` (TR2's
  Great Wall opening rooms past the mountain tunnel), `worksite.py` (the building site and its foreman at the east
  tower's door, where the port ends), `climb.py` (TR3 climbing data), `extras.py` (imported models).
- `trlev.py` / `trg.py` read and write the level files; most other scripts are inspection tools used while building.
- `gt\` holds the in-game test scripts (PowerShell): `gt\rock\RestartHome.ps1`, `Teleport.ps1`, `Tour2.ps1` and so
  on drive the running game for screenshots (`gt\rock\shots\`, ignored).
- `quests\` holds Lara's Home's quest files (Winston, English and Korean); `docs\QUESTS.md` is the format.
