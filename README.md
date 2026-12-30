# TRR - Tomb Raider Remastered Remastered

An unofficial fan-made gameplay mod for **Tomb Raider I** in *Tomb Raider I-III Remastered* (Steam). It joins the
game's own start: on the title screen, under the game's logo, you choose **Classic** (the original game) or **TRR**,
and **Customize** (Home, at any time) switches each feature on its own, saved for the next start. **F11** opens the
TRR menu, one press from each panel: Features, Graphics, World, Weather and time, Kingsmere, Films, AI companion and **Cheats**
(off at every start). It speaks English and Korean, and a pad reaches all of it. Hold the middle mouse button, point and release to use the weapon wheel. The
map (M) and minimap fill in as Lara explores each adventure and mark the keyholes,
puzzle slots, levers and locked doors she has found. Lara's Home and Kingsmere have a printed sheet of their own,
light by day and dark by night, with streets, quarters and sights by name. Click it to set a mark, press Tab for the
next objective, Space for Lara and N for the other paper. The way there is drawn on the sheet and on the minimap.

Other features include modern over-the-shoulder aiming with a crosshair, face-forward strafing, auto ledge grab and climb, dash,
double / infinite jump, headshots, hit feedback, fair enemy behaviour for free aim (Fair Combat), a chest
flashlight (off until F), modern graphics, NPCs and dialogue from `.quest` files, God Mode, Fly Mode and more.
In the extended Home, **The gate to the Great Wall** in the Kingsmere panel lets Lara visit Tomb Raider II
and come back. The gate defaults to on when `[stages] great_wall` is absent. The supplied `trr.ini` explicitly
sets it to `0`, so check the panel before setting out. With the gate off, a game switch has no return trip.
`tr2_mod=1` also enables TRR controls when starting II from the main menu. Tomb Raider III keeps its own controls.

An archive of its own holds the optional **extended Lara's Home** (folder `LarasHome`): the grounds, a church, the coast,
the mountains, the foot of Tomb Raider II's Great Wall, a motorbike to ride, and a country road that winds over the
ridge into **Kingsmere**, a harbour city in the year 1997. The level is built on the player's PC from the player's own
copy of the three games ([`laras_home/`](laras_home/README.md)). Kingsmere is TRR's own work: streets, quays and a
minster made by a generator, some nine thousand residents with families, jobs and worries of their own, shops and pubs
to walk into, cars to drive, trains, boats, a market, weather as each day of 1997 had it, and a small economy of favours
and grudges that remembers what Lara does. It is a place to play in: walls, roofs, awnings and washing lines carry her,
a brass line thrower swings her across the streets, the sea has waves, tides and an inside, six underground stations
lie on a line she can ride or walk, a cable car goes round over the roofs, and Beacon Hill looks over all of it in four
seasons. Follow the bell to St Bride's, open the gallery, then go back to the manor
for the call that leads to the Copper Kettle on Kingsway. An evening in town can turn into an outbreak ([Rewind '97](docs/REWIND.md)).

A third archive, also optional, holds **twelve films** in place of some of the game's own. The game draws them while they run
([how they are written](docs/FILMS.md)).

Where the first game's stages touch, Lara walks on from one into the next, and back
([how it works](docs/STAGES.md)). The [quest guide](docs/QUESTS.md) and the [sound guide](docs/SOUNDS.md) are for level
authors, the [cinema guide](docs/CINEMA.md) covers the in-game scenes and the [resident guide](laras_home/world/README.md)
the optional companion program for free conversation, which is not part of the download.

- Download: [the edition that updates itself](https://linerec.github.io/trr-site/#install), which looks for a new version at every start,
  or [Nexus Mods](https://www.nexusmods.com/tombraidertrilogyremastered/mods/1147), which you update by hand. The content is the same ([how it works](docs/UPDATES.md)).
- Something wrong, an improvement, an idea, a story, a feature: press **F2** in the game, or [write here](https://github.com/linerec/tr1-remastered-remastered/issues). English and Korean are both welcome.
- Requires the Steam version, build 25209630, on Windows 10/11 64-bit. Graphics needs a card with OpenGL 4, Kingsmere one
  with OpenGL 4.5 and about 5 GB of the card's memory. With Kingsmere the game works in about 5 GB of memory and reserves up to 12 GB, so Windows' paging file
  should stay on. The extended Lara's Home takes about 3.3 GB on the disk, the films 0.7 GB more.
- Unofficial: not affiliated with or endorsed by Crystal Dynamics, Aspyr or Embracer. This repository holds no game
  files; the optional extended Lara's Home is built on the player's PC from the player's own copy and needs the game.

## Saving at Lara's Home

In the extended Home campaign, open the map (**M**) and press **R**.
Choose **Create a new save** and press **Enter** while on foot, outside a
conversation or fight. To resume after restarting the game, enter Lara's Home
first. Open the same list and choose a dated entry with **Up** or **Down**.
Press **Enter** to review the warning and **Enter** again to load. **Esc** cancels.

Each save is a separate file under `%LOCALAPPDATA%\TRR\Home`. Keep the files
you want to revisit. Home never writes to the original game's save slots.
A record keeps position, health, outfit, dressing-room key, pistols, medipacks,
quest progress, dialogue history, the town clock and residents' memory books.
Restoring an entry starts a new visit with those facts. Save again to keep
changes to a resumed visit. Street traffic and temporary physics restart.
The garage and campaign completion stay separate. A different Home layout
may make an old position unavailable.

English and Korean share the same records. Quest text follows the game's
language by default. The optional `[quests]` setting `language=en` or
`language=ko` selects a language for the journal and dialogue.

## Install

Three steps, by hand (the archives contain no installer or script: the DLL, `trr.ini` and texts in the first, Lara's Home
in the second, the films in the third):

1. Close the game and open its folder `1` (Steam: Manage > Browse local files).
2. Rename `tomb1.dll` to `tomb1_orig.dll`.
3. Copy TRR's `tomb1.dll` and `trr.ini` into the same folder. Start the game: choose Classic or TRR on the title screen.

4. Optional, the extended Lara's Home: copy the folders in `LarasHome\1` (`trr_home`, `trr_city`, `trr_films` and, if included, `trr_video`) into
   the game's folder `1`. The first start builds the level there and backs up what it replaces in `1\trr_home_cache`.
   Update these folders and the DLL together and keep your own settings.
5. Optional, after that, the films: copy the folder `trr_films` in `Films\1` into the same folder; it joins the one of step 4.

Uninstall: delete TRR's `tomb1.dll` and rename `tomb1_orig.dll` back. For the extended Lara's Home delete `1\trr_home`,
`1\trr_city` and `1\trr_films` first, then use Steam's *Verify integrity of game files*, which brings back the game's own Lara's Home.

## How it works

The game loads `1\tomb1.dll`. TRR's DLL is a *proxy* that takes its place; the game's own DLL is renamed to
`1\tomb1_orig.dll`:

- `src/proxy.cpp` loads `tomb1_orig.dll` and forwards the game's two exports to it, so the game runs unchanged.
- It only patches the build it was made for: it computes the SHA-256 of `tomb1_orig.dll` (`src/sha256.cpp`) and
  compares it with the one it was reverse-engineered against, and every hook also checks the exact bytes at the place
  it patches. If anything differs (for example after a game update), the mods stay off, `trr.log` says why and the
  game runs as normal. Nothing on disk is patched; the hooks live in memory.
- It patches one call site in the game code (the per-tick Lara control routine) to go through `pre()` / `post()`
  hooks, plus a few function hooks used by single mods. The addresses come from reverse engineering the original
  DLL; `src/game_tr1.h` lists them.
- The menus, crosshair and hit marker are drawn on a transparent overlay window above the game. While a menu or the
  map is open, the game's input poll is held back (`src/gate.cpp`), so its keys never reach the game.
- Files it touches, all next to itself in the game's `1\` folder: reads `trr.ini` (a 1.x `trmod.ini` is read if there
  is no `trr.ini`) and the folders `trr_*`, if present; writes `trr.log`, the map she has explored (`trr_map`) and
  compiled shaders (`trr_shaders`). With the extended Lara's Home it also puts the level it builds into `1\`, after a copy
  of each file it replaces went to `trr_home_cache`. Saves of Lara's Home, the garage and the residents' memories are in
  `%LOCALAPPDATA%\TRR`. The GitHub edition checks for updates and can send reports you submit with F2.
  The offline edition opens the report page in your browser. The optional companion has its own connection settings.

## Building

Requirements: Windows 10/11 x64, Visual Studio 2022 or the *Build Tools for Visual Studio 2022* with the
"Desktop development with C++" workload, and Python 3 on PATH. Jolt Physics and stb_vorbis are in the repository.

```powershell
git clone https://github.com/linerec/tr1-remastered-remastered
cd tr1-remastered-remastered
powershell -ExecutionPolicy Bypass -File build.ps1 -Test    # build\tomb1.dll, then all offline tests
powershell -ExecutionPolicy Bypass -File package.ps1        # dist\TRR-<ver>.zip
```

- `build.ps1` builds `build\tomb1.dll` and `build\online\tomb1.dll` from `src/sources.txt`.
- `-Test` also builds and runs the logic tests in `test\`. Each one links the mod code it covers against a fake
  game in memory, so no game is needed. When the game is installed, it also runs `test\harness.cpp`, which loads
  the new DLL against a scratch copy of the original `tomb1.dll` and checks the forwarders and the hooks, and
  against a deliberately altered copy, which it must refuse. The game folder is never changed.
- `package.ps1` makes the offline and GitHub archives and writes `dist\SHA256SUMS.txt`.
  See [the release inventory](docs/ADDING.md#refresh-the-home-release-lists) for the separate Home archive.

The same build runs on GitHub Actions for every push (`.github/workflows/build.yml`).

MSVC output is not byte-for-byte reproducible (the linker stamps a time), so a DLL you build will not have the
same hash as the released one. The released files' hashes are in `dist\SHA256SUMS.txt` of each release and in
the release notes.

## Layout

| Path | What |
|---|---|
| `src/proxy.cpp` | DLL entry, version check, export forwarding, the main hook, config and log |
| `src/sha256.cpp` | SHA-256 for the version check (no dependencies) |
| `src/menu.cpp` | the start screen, the TRR menu, Customize and Cheats (what they do), the overlay window and the crosshair |
| `src/menu_draw.cpp` | how the menus look (GDI+), `src/menu_ui.h` between the two |
| `src/gate.cpp` | holds the game's input back while a TRR menu or the map is open |
| `src/<mod>.cpp` | one file per mod (`fly`, `god`, `grab`, `facing`, `camera`, ...) |
| `src/game_tr1.h` | game addresses and structure offsets |
| `src/city_*`, `src/year_*`, `src/machine_*` | Kingsmere: picture, ground, physics, traffic, people, rooms, sound, the days of 1997 |
| `src/stage*` | the stages that touch |
| `src/selfbuild.cpp`, `src/home_*.h` | the builder that makes Lara's Home from the player's own games |
| `lib/jolt/` | Jolt Physics 5.7.0, unchanged |
| `laras_home/` | the makers of the level, of Kingsmere (`city/`) and of the residents' talk (`world/`), in Python |
| `test/` | offline tests and the pre-flight harness |
| `release/` | the end-user README, the changelog and the list of other people's work that go into the zip |
| `trr.ini` | default settings, with a comment for every option |

## AI disclosure

Code, dialogue, synthetic voices, a part of the pictures and sounds, and texts were made with AI tools (Anthropic's Claude and OpenAI Codex among them) under the
author's direction, design and in-game testing.

## License

MIT, see [LICENSE](LICENSE). What comes from others keeps its own licence: [release/THIRD_PARTY.txt](release/THIRD_PARTY.txt).
Tomb Raider is a trademark of its respective owners.
