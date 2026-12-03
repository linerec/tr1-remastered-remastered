Tomb Raider I Remastered Remastered  v@VERSION@
A fan-made gameplay mod for Tomb Raider I-III Remastered (Steam). Changes Tomb Raider I only; II and III
are not touched.

An in-game menu with 18 gameplay mods you switch on and off while playing: modern over-the-shoulder aiming
with a crosshair, face-forward strafing, auto ledge grab and climb, dash, double / infinite jump, headshots,
hit feedback, super weapons, God Mode, Fly Mode and more. No game files are included or overwritten; the
installer only renames the game's own tomb1.dll so it can be put back at any time.


REQUIREMENTS
- Tomb Raider I-III Remastered, Steam version, build 25209630. The installer checks the exact game file and
  refuses other versions without changing anything.
- Windows 10 or 11, 64-bit.
- For aim mode and Face Forward: "Modern" controls in the game's options.


INSTALL
1. Close the game.
2. Extract this archive anywhere (for example to your Desktop).
3. Double-click Install.bat. It finds the game in your Steam libraries (or asks for the folder), keeps the
   game's original 1\tomb1.dll as 1\tomb1_orig.dll and copies the mod in.
4. Start Tomb Raider I and press Home to open the mod menu.

Manual install, instead of Install.bat:
1. In <game folder>\1\ rename tomb1.dll to tomb1_orig.dll. Do not delete it: the mod loads the game from it.
2. Copy files\tomb1.dll and files\trmod.ini into <game folder>\1\.

Updating from an older version of this mod: run Install.bat again. Your trmod.ini is kept; the new defaults
are written next to it as trmod.default.ini.


UNINSTALL
Double-click Uninstall.bat. By hand: delete 1\tomb1.dll and rename 1\tomb1_orig.dll back to tomb1.dll.
Steam's "Verify integrity of game files" also restores the original tomb1.dll.
Saves stay compatible: the mod does not change the save format.


AFTER A GAME UPDATE
A Steam update replaces tomb1.dll, which simply turns the mod off; the game runs normally. If only the
backup is outdated, the mod notices it (trmod.log says "mods disabled") and the game runs unmodded. A new
game version needs a new version of the mod.


THE MENU
Home opens and closes it. While it is open: 8 / 2 (number row or numpad) select, 4 / 6 or Enter switch the
selected mod on or off. A short tone confirms (high = on, low = off).
ReShade also uses Home by default. If both open, change one of them: in trmod.ini, [menu] key=Insert.


THE MODS (default state in brackets)
- Give Everything now (one shot): every gun with plenty of ammo, medipacks and super-weapon ammo, and every
  item still lying in the level (weapons, ammo, keys, puzzle items...). The Scion pieces stay where they are.
  It switches itself off again; use it once per level.
- Super Weapons [on]: press B to switch what the shotgun fires: shotgun -> plasma cannon (a slow plasma
  ball that bursts on the first wall or enemy) -> nuke launcher -> shotgun. They use their own ammo (from Give
  Everything). A panel at the bottom right shows the choice and the ammo. Careful: the nuke hurts her up close.
  Works in every level: if she has no shotgun (a new game, Natla's Mines), B gives her one.
- Fly Mode [off]: swim through the air anywhere.
- God Mode [off]: infinite health; crushers, boulders and long falls cannot kill her.
- Infinite Oxygen [off].
- Feather Fall [off]: a long fall slows to a gentle float, so she never takes fall damage.
- Sure Footing [off]: no sliding down steep slopes; she can walk and run on them.
- Auto Grab [on]: with empty hands she reaches for a ledge by herself when there is one ahead in a jump,
  climbs up after the grab (hold back to stay hanging) and climbs 2-3 block walls she runs into.
- Face Forward [on]: with Modern controls, W+A / W+D run diagonally while her body, aim and camera keep
  facing forward; her hips and legs turn toward where she runs. Also while jumping.
- Dash [on]: hold V while running to sprint.
- Fast Weapon Draw/Holster [off]: draws and holsters three times as fast.
- Double Jump [off]: jump once more in the air.
- Infinite Jump [off]: jump again in the air as often as you like, toward the direction you hold.
  Replaces the Double Jump while on.
- Modern Camera [off]: closer, over-the-shoulder camera. Turns on aim mode (below).
- Aim Assist [on]: the game's own lock-on gets a wider cone, longer range, faster arms and a tighter spread.
- Fireproof [off]: she does not catch fire; flames, lava drops and lava floors do not hurt her.
- Hit Feedback [on]: a hit flashes on the enemy, a marker flashes on the crosshair (white = hit, red =
  kill, red with a ring = headshot), a hit sound plays and the view kicks.
- Headshots [on]: a hit on an enemy's head does 10x damage; a killing headshot knocks the head off.
  Not for Natla or Lara's double. No blood / no knock-off: [headshot] blood=0 / knock_off=0 in trmod.ini.


AIM MODE
Switch on Modern Camera, use Modern controls and draw the weapons. A crosshair appears in the middle of the
screen, the camera moves in over her right shoulder and she always faces where the camera looks:
W runs, A / D side-step, S walks backwards, the diagonals mix them (her hips turn, the upper body keeps
aiming). Jump plus a direction gives forward / side / back jumps. The crosshair decides where she aims and
what she hits; there is no lock-on, only a light aim assist for near misses. Needs Face Forward on.


SETTINGS
<game folder>\1\trmod.ini holds every option with an explanation (speeds, keys, camera distance, aim assist
strength, which mods start switched on, ...). It is read when the game starts. enabled=0 removes a mod from
the menu; default_on=1 starts it switched on.


TROUBLESHOOTING
- Nothing happens on Home: check <game folder>\1\trmod.log. "mods disabled" means a different game version.
- Menu or crosshair not visible: they are drawn in a separate window over the game; try windowed mode.
- When reporting a bug, attach trmod.log and say which mods were on.


KNOWN ISSUES
- In aim mode, changing direction still plays the game's own stop animations (up to about half a second).
- Hit flashes, super-weapon models and their effects are drawn over the game picture, so they can show in
  front of walls.


SOURCE CODE
https://github.com/linerec/tr1-remastered-remastered (MIT license): the full source of
files\tomb1.dll, the installer scripts and the build and test scripts.


CREDITS
Code generated with AI (Anthropic's Claude) under the author's direction, design and in-game testing.
No original game files are included.
Unofficial: not affiliated with or endorsed by the game's developers or publishers.
