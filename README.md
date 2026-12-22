# TRR - Tomb Raider Remastered Remastered

An unofficial fan-made gameplay mod for **Tomb Raider I** in *Tomb Raider I-III Remastered* (Steam). It joins the
game's own start: on the title screen, under the game's logo, you choose **Classic** (the original game) or **TRR**,
and **Customize** (Home, at any time) switches each feature on its own, saved for the next start. **F11** opens the
TRR menu, one press from each panel: Features, Graphics, World, Weather, AI Companion and **Cheats** (off at every
start). Hold the middle mouse button, point and release to use the weapon wheel. The
map (M) and minimap fill in as Lara explores each adventure and mark the keyholes,
puzzle slots, levers and locked doors she has found. At Lara's Home the entire map is visible from the start.
A north-up overview tracks her position and heading alongside a zoomable local map. Press Space to centre
on Lara or Tab to inspect the next objective. In Westborough, click either map to set a waypoint or
press Enter for the centre of the detail view. Drag to pan and press Delete to clear the waypoint.
The purple line follows roads and the dots show walking sections. The minimap updates the route as
you move. Guidance ends on arrival or when you leave Home.

Other features include modern over-the-shoulder aiming with a crosshair, face-forward strafing, auto ledge grab and climb, dash,
double / infinite jump, headshots, hit feedback, fair enemy behaviour for free aim (Fair Combat), a chest
flashlight (off until F), modern graphics, NPCs and dialogue from `.quest` files, God Mode, Fly Mode and more.
Tomb Raider II and III are not touched. The release zip also carries an optional **extended Lara's Home** (folder
`LarasHome`): the grounds, countryside, a church, the coast, the mountains, the foot of Tomb Raider II's Great Wall
and a town with townsfolk round the house, and a motorbike to ride there, built from the game's own data by the level
builder in [`laras_home/`](laras_home/README.md). West of the house lies Westborough, an unfinished bigger town with
cabs, buses and saloons that Lara can drive.

The **Home preview** (since 2.10.0-beta) starts when Lara leaves her room. Follow the telephone call to the Rust & Rain,
choose a companion and prepare for the expedition. Press **M** for objectives, **Tab** to cycle through them and
**Space** to return to Lara. Westborough has changing weather, a bicycle and street encounters. Since 2.11.0-beta the weather, the hour, the
sky and a moving sea at Lara's Home are set from its own panel (**H**, or **F11**).
The [cinema guide](docs/CINEMA.md) covers the in-game scenes and the [resident guide](laras_home/world/README.md)
covers local conversations and the optional companion. The companion is separate from the game ZIP.

- Download and description: [Nexus Mods](https://www.nexusmods.com/tombraidertrilogyremastered/mods/1147)
- Requires the Steam version, build 25209630, on Windows 10/11 64-bit.
- Unofficial: not affiliated with or endorsed by Crystal Dynamics, Aspyr or Embracer. This repository holds no game
  files; the optional extended Lara's Home in the release zip is rebuilt from the game's own data and needs the game.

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

Three steps, by hand (the release zip contains no installer or script: the DLL, `trr.ini`, a README and the optional
Lara's Home files):

1. Close the game and open its folder `1` (Steam: Manage > Browse local files).
2. Rename `tomb1.dll` to `tomb1_orig.dll`.
3. Copy TRR's `tomb1.dll` and `trr.ini` into the same folder. Start the game: choose Classic or TRR on the title screen.

4. Optional, the extended Lara's Home: copy the zip's `LarasHome\1` folder onto the game folder (it fills `1\DATA`,
   `1\SFX`, `1\TEX`, `1\ITEM`, `1\trr_quests`, `1\trr_sounds`, `1\trr_materials` and `1\trr_video`).
   Back up replaced files first. Update the Home folder and DLL together and keep your own settings.

Uninstall: delete TRR's `tomb1.dll` and rename `tomb1_orig.dll` back (or use Steam's *Verify integrity of game files*,
which also brings back the game's own Lara's Home).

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
  is no `trr.ini`) and `ko_glyphs.bin`, if present; writes `trr.log`. No network access, no registry writes, no other
  processes.

## Building

Requirements: Windows 10/11 x64, Visual Studio 2022 or the *Build Tools for Visual Studio 2022* with the
"Desktop development with C++" workload. No other dependencies.

```powershell
git clone https://github.com/linerec/tr1-remastered-remastered
cd tr1-remastered-remastered
powershell -ExecutionPolicy Bypass -File build.ps1 -Test    # build\tomb1.dll, then all offline tests
powershell -ExecutionPolicy Bypass -File package.ps1        # dist\TRR-<ver>.zip
```

- `build.ps1` builds `build\tomb1.dll` with `cl` and `ml64` (one command line; see the script).
- `-Test` also builds and runs the logic tests in `test\`. Each one links the mod code it covers against a fake
  game in memory, so no game is needed. When the game is installed, it also runs `test\harness.cpp`, which loads
  the new DLL against a scratch copy of the original `tomb1.dll` and checks the forwarders and the hooks, and
  against a deliberately altered copy, which it must refuse. The game folder is never changed.
- `package.ps1` makes the release zip from `build\tomb1.dll`, `trr.ini` and `release\`, and writes
  `dist\SHA256SUMS.txt`.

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
| `test/` | offline tests and the pre-flight harness |
| `release/` | the end-user README and changelog that go into the zip |
| `trr.ini` | default settings, with a comment for every option |

## AI disclosure

The code was generated with AI (Anthropic's Claude) under the author's direction, design and in-game testing.

## License

MIT, see [LICENSE](LICENSE). Tomb Raider is a trademark of its respective owners.
