# Tomb Raider I Remastered Remastered

An unofficial fan-made gameplay mod for **Tomb Raider I** in *Tomb Raider I-III Remastered* (Steam): an in-game
menu (Home) with 18 mods you switch on and off while playing. Modern over-the-shoulder aiming with a crosshair,
face-forward strafing, auto ledge grab and climb, dash, double / infinite jump, headshots, hit feedback, super
weapons, God Mode, Fly Mode and more. Tomb Raider II and III are not touched.

- Download and description: [Nexus Mods](https://www.nexusmods.com/tombraidertrilogyremastered/mods/1147)
- Requires the Steam version, build 25209630, on Windows 10/11 64-bit.
- Not affiliated with or endorsed by Crystal Dynamics, Aspyr or Embracer. No game files are included.

## How it works

The game loads `1\tomb1.dll`. The mod's installer renames the game's own DLL to `1\tomb1_orig.dll` and puts the
mod's DLL (a *proxy*) in its place:

- `src/proxy.cpp` loads `tomb1_orig.dll` and forwards the game's two exports to it, so the game runs unchanged.
- It only patches the build it was made for: it checks the size of `tomb1_orig.dll` and the exact bytes at each
  place it patches. If anything differs (for example after a game update), the mods stay off and the game runs as
  normal. The installer also checks the SHA-256 of the original DLL before it changes anything.
- It patches one call site in the game code (the per-tick Lara control routine) to go through `pre()` / `post()`
  hooks, plus a few function hooks used by single mods. The addresses come from reverse engineering the original
  DLL; `src/game_tr1.h` lists them.
- The menu and on-screen effects are drawn on a transparent overlay window above the game.
- Files it touches, all next to itself in the game's `1\` folder: reads `trmod.ini` (and `ko_glyphs.bin`, if
  present), writes `trmod.log` and `trmod_state.ini` (super weapon ammo). No network access, no registry writes,
  no other processes.

`release/files/install.ps1` is what `Install.bat` runs: it finds the game, checks the SHA-256 of the original DLL
before renaming it, and refuses unknown versions without changing anything. `uninstall.ps1` puts it back.

## Building

Requirements: Windows 10/11 x64, Visual Studio 2022 or the *Build Tools for Visual Studio 2022* with the
"Desktop development with C++" workload. No other dependencies.

```powershell
git clone https://github.com/linerec/tr1-remastered-remastered
cd tr1-remastered-remastered
powershell -ExecutionPolicy Bypass -File build.ps1 -Test    # build\tomb1.dll, then all offline tests
powershell -ExecutionPolicy Bypass -File package.ps1        # dist\Tomb-Raider-I-Remastered-Remastered-<ver>.zip
```

- `build.ps1` builds `build\tomb1.dll` with `cl` and `ml64` (one command line; see the script).
- `-Test` also builds and runs the logic tests in `test\`. Each one links the mod code it covers against a fake
  game in memory, so no game is needed. When the game is installed, it also runs `test\harness.cpp`, which loads
  the new DLL against a scratch copy of the original `tomb1.dll` and checks the forwarders and the hook. The game
  folder is never changed.
- `package.ps1` makes the release zip from `build\tomb1.dll`, `trmod.ini` and `release\`, and writes
  `dist\SHA256SUMS.txt`.

The same build runs on GitHub Actions for every push (`.github/workflows/build.yml`).

MSVC output is not byte-for-byte reproducible (the linker stamps a time), so a DLL you build will not have the
same hash as the released one. The released files' hashes are in `dist\SHA256SUMS.txt` of each release and in
the release notes.

## Layout

| Path | What |
|---|---|
| `src/proxy.cpp` | DLL entry, version check, export forwarding, the main hook, config and log |
| `src/menu.cpp` | the in-game menu and crosshair overlay |
| `src/<mod>.cpp` | one file per mod (`fly`, `god`, `grab`, `facing`, `camera`, `superweapon`, ...) |
| `src/game_tr1.h` | game addresses and structure offsets |
| `test/` | offline tests and the pre-flight harness |
| `release/` | the end-user README, changelog, installer and uninstaller |
| `trmod.ini` | default settings, with a comment for every option |

## AI disclosure

The code was generated with AI (Anthropic's Claude) under the author's direction, design and in-game testing.

## License

MIT, see [LICENSE](LICENSE). Tomb Raider is a trademark of its respective owners.
