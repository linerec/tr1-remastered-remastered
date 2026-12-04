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

## 2. Branches and rules

- `trr-dev` is the active branch and the source of truth. `main` and the tag `v1.0.1` are the old 1.0.1 release
  and are untouched. The earlier private repository (`tr123-mods`) is obsolete for TRR work; do not export it over
  `trr-dev`.
- Do not, without the owner's explicit go-ahead: merge into `main`, create a tag or a GitHub release, rename the
  repository, or upload to Nexus. Pushing to `trr-dev` is fine once the build is green.
- Commit only after `build.ps1 -Test` exits 0 and shows both harness runs PASS. Never chain commit/push after a
  build in one command that could continue on failure.
- Keep personal information (names, mail addresses, local user paths) out of the repository and the Nexus text.
- No time estimates in plans. Decisions already made: product name TRR; core = modern controls and combat polish,
  cheats stay separate and off by default; no Super Weapons; plain zip, no scripts or installers; code signing on
  hold; headshot x3 (x1.5 for big enemies).

## 3. Build, test, package, install

```powershell
powershell -ExecutionPolicy Bypass -File build.ps1 -Test    # DLL + 11 offline tests + harness (needs the game)
powershell -ExecutionPolicy Bypass -File package.ps1        # dist\TRR-<ver>.zip, dist\SHA256SUMS.txt
```

- Needs Visual Studio 2022 or its Build Tools (C++ workload). `build.ps1` finds MSVC and the game (Steam registry,
  or the `TR123_GAME` variable). The game is only read; a scratch copy is used.
- Offline tests (`test/*_test.cpp`) link the mod source against a fake game image in memory. `test/harness.cpp`
  loads the new DLL against a scratch copy of the real `tomb1_orig.dll`, checks that every hook's expected bytes are
  present, and then loads an altered copy that it must refuse. CI (`.github/workflows/build.yml`, windows-2022)
  runs the same without the game.
- `test/overlay_test.cpp` is a manual visual test of the menu overlay and is not part of `build.ps1`.
- The version is `TRMOD_VERSION` in `src/common.h`; `package.ps1` refuses a DLL that does not contain the title.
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
  aimfire fair hitfx headshot`; `autopilot` and `kofont` are developer tools (Korean glyph slot proof of concept)
  without menu entries. `menu.cpp` draws the menu, crosshair and hit marker on a transparent overlay window.
- Settings: `trr.ini` (documented inline, one section per mod). A 1.x `trmod.ini` is read when there is no `trr.ini`.
- Hooks are guarded: a missing or mismatching prologue turns that rule or mod off and says so in `trr.log`;
  `fair.cpp` additionally wraps each hook body in SEH and switches itself off on a fault.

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
1. Menu key (default Home; the owner uses F11 via `[menu] key=`), menu draws, toggles work.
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
   phase 0x8CF0 is hooked for the slow motion; a WH_MOUSE_LL hook on the wheel's overlay thread takes the mouse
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

Not built (ideas from the research): melee token / slot ring (limit simultaneous melee), chase hesitation, off-view
threat indicator, quick turn. Roadmap: a signature/AOB fallback so a game update does not switch the mod off,
optional exe-level render hook, signed installer or FOMOD (code signing is on hold), cheats as a separate part.

## 8. Release and Nexus

- Mod page: Nexus "Tomb Raider I-III Remastered" mod 1147, name "Tomb Raider I Remastered Remastered" (not renamed).
  The 2.0.0-beta zip (tomb1.dll, trr.ini, README, CHANGELOG, no scripts) was uploaded as an update of the main file;
  the old 1.0.0 and 1.0.1 files (with Install.bat and PowerShell scripts) sit under "Old files" and were quarantined.
- 2026-12-03: `TRR-2.1.0-beta.zip` (from 138fd6e, tomb1.dll SHA-256 DC3C70B8...B555) was uploaded with "Update existing
  file" on the 2.0.0-beta main file, which moved 2.0.0-beta to "Old files" (not archived). The mod version is
  2.1.0-beta, and the file got a 4-line changelog. The short description now says 19 mods with a flare. In the full
  description: the intro, a Flare highlight, a Flare line in "All mods", the commit and hash, and 2.1.0-beta lines
  under "Changes since 1.0.1". It was listed with a green check right after the upload.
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
