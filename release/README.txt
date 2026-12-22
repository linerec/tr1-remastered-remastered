TRR  v@VERSION@  -  Tomb Raider Remastered Remastered
A fan-made gameplay mod for Tomb Raider I-III Remastered (Steam). Changes Tomb Raider I only; II and III
are not touched.

Features you switch on and off in the game (Customize, Home): a weapon wheel, a map and minimap that mark the
keyholes, levers and locked doors Lara has found, modern over-the-shoulder aiming with a crosshair, face-forward
strafing, auto ledge grab and climb, dash, a chest flashlight, headshots, hit feedback, modern graphics, NPCs and
dialogue, and cheats such as God Mode and Fly Mode. And an extended Lara's Home (optional, folder LarasHome): the
grounds, a town, a church, the coast and the mountains around the house, with people to talk to.
The extended Lara's Home is built on your PC from your own copy of the three games the first time the game
starts: the download carries none of their levels, models, pictures or sounds. It backs up the files it replaces
in folder 1 first, and folders 2 and 3 are only read.


REQUIREMENTS
- Tomb Raider I-III Remastered, Steam version, build 25209630.
- Windows 10 or 11, 64-bit.
- For the optional Home, use the matching DLL, Remastered graphics, NPCs and modern graphics.
- For aim mode and Face Forward: "Modern" controls in the game's options.
TRR checks the game's own file (a SHA-256 fingerprint) every time the game starts. On any other version it
switches itself off, the game runs normally, and trr.log says why.


UPDATING TRR
Already using TRR? Close the game and replace only TRR's tomb1.dll. Keep tomb1_orig.dll and trr.ini.
If you use the extended Lara's Home of 3.0 or later, also copy the new trr_home folder over the old one (step 4).
Coming from TRR 2.x with its extended Lara's Home (copied in as files)? Clean up once, with the game closed:
  a. In Steam: right-click the game > Properties > Installed Files > Verify integrity of game files. This puts
     back the game's own Lara's Home and sound file, and also the game's own tomb1.dll.
  b. In folder 1 delete the folder trr_quests and these files that 2.x added:
     DATA\GYM.DRV, DATA\GYM.MOT, ITEM\WB90.TRM, ITEM\WBCAB.TRM, ITEM\WBSALOON.TRM,
     TEX\1188.DDS, TEX\1204.DDS, TEX\1205.DDS, TEX\1206.DDS
  c. Copy TRR's tomb1.dll from this archive into folder 1 again, replacing the one the check put back (keep
     your tomb1_orig.dll), then do step 4.

FIRST INSTALL
1. Close the game. In Steam: right-click Tomb Raider I-III Remastered > Manage > Browse local files, then open
   the folder named 1.
2. In that folder rename tomb1.dll to tomb1_orig.dll. Do NOT delete it and do not skip this step: TRR loads
   the game from tomb1_orig.dll.
3. Copy tomb1.dll and trr.ini from this archive into that same folder 1. Start Tomb Raider I and choose
   Classic or TRR on the title screen.
4. (Optional) The extended Lara's Home: copy the folders trr_home and trr_video from this archive's
   LarasHome\1 into the game's folder 1 (trr_video is the video player of the opening, with its license
   notices). Start Tomb Raider I: the first time, a small card shows TRR building Lara's Home from your own
   copy of the three games (about ten seconds on a fast disk). Later starts only check the result. Choose TRR
   on the title screen, then Lara's Home. The files it replaces are backed up in 1\trr_home_cache: keep that
   folder. If the game closes during the build, start it again: TRR puts the files right first.
   If Lara's Home still looks like the game's own, the build was refused and 1\trr.log says why, in a line
   starting "selfbuild: failed". "need original Steam 25209630" names a game file another mod has changed:
   Steam's Verify integrity puts it back. "preserving unknown file" names a file TRR does not know (for
   example one left over from 2.x, see UPDATING): delete it. Then start again.

If you copied TRR's tomb1.dll over the game's before renaming, the game's own file is gone: in Steam,
right-click the game > Properties > Installed Files > Verify integrity, then start again from step 2.

A 1.x settings file named trmod.ini still works. You can also rename it to trr.ini. New options use
their defaults. The full list is in the trr.ini of this archive.


UNINSTALL
Delete 1\tomb1.dll (TRR's) and rename 1\tomb1_orig.dll back to tomb1.dll. Steam's "Verify integrity of game
files" does the same. Delete trr.ini and trr.log if you like.
Saves stay compatible: TRR does not change the save format.
The extended Lara's Home: with the game closed, delete the folder 1\trr_home first (so it is not built
again), then use Steam's "Verify integrity of game files" to put back the game's own Lara's Home and sound
file. The files TRR added are listed in the "file" lines of home.recipe (paths inside folder 1); delete
those you want gone and keep unrelated files. After that, 1\trr_home_cache can be deleted too.


AFTER A GAME UPDATE
A Steam update replaces tomb1.dll, which simply turns TRR off; the game runs normally. If only the backup is
outdated, TRR notices it (trr.log says "mods disabled") and the game runs unmodded. A new game version needs a
new version of TRR.


HOW YOU START
On Tomb Raider I's title screen, under the game's logo, TRR asks how you want to play:
- Classic: the original game with the Remastered graphics. Nothing added, nothing changed.
- TRR: the features below, as you set them in Customize.
Left / Right choose, Enter starts (the title screen goes on as usual). Your choice is kept and comes up chosen
next time, so most of the time it is one Enter. Down, then Enter: Customize.
In trr.ini: [menu] show_at_start=0 leaves the start screen out (the kept choice is used).

CUSTOMIZE (Home, at any time)
The TRR switch at the top (off = Classic) and every feature with its own switch, grouped, with a description of
the one you are on. Up / Down select, Enter (or Left / Right) switch, R puts back the recommended set, Esc closes:
the changes apply together and are saved for the next start. In a level the game waits while it is open.
While a TRR menu is open the game reads none of your keys.
ReShade also uses Home by default. If both open, change one of them: in trr.ini, [menu] key=Insert.

NPCS, DIALOGUE AND QUESTS
TRR plays story scenes written in plain text: characters who stand in a level and talk to Lara, places that start a
talk when she walks in, and paths that stay closed until she has done what the story asks. They come from .quest
files in the folder 1\trr_quests (the extended Lara's Home brings one; level mods can bring their own). Near a
character, "Talk to ..." shows at the bottom: Action or E talks. In a talk, Action, E, Enter or Space shows the
whole line and then the next one; Esc skips the rest. Writing your own: QUESTS.md in this archive.


SOUND OF A PLACE
The game gives every place the same indoor echo. TRR makes it follow the place: dry outdoors, the house's own
indoors, a church's, a cave's. Out of the box this works in the extended Lara's Home; in 1\trr.ini, [sound]
reverb=all makes the outdoor places of every level dry too, and enabled=0 turns all of it off. Levels can bring
sounds of their own (wind, sea, music, a bell) in the folder 1\trr_sounds: SOUNDS.md in this archive.

LARA'S HOME (extended; folder LarasHome, optional)
Lara's Home opens up outside the house: the grounds, the estate's countryside with its lanes, fields and woods,
a village church with a bell tower, a golden coast with a beach and the sound of the sea, a mountain track up
to a gate in the snow, and, through a door in the sunken garden's wall, a town with some forty townsfolk from
Tomb Raider II and III, some of whom walk about. Winston has things to say about where Lara is going, and the house
has a few new doors. A soft wind blows outdoors and the sea joins in near the coast; the church has its bell, its
organ and its people in the pews.

THE OPENING
Leave Lara's bedroom to start the call. Change into town clothes, then follow the map to the Rust & Rain.
Cross Avenue Bridge on the A37 and take the first left. Meet Larson at the inn. Choose Callum or Geoffrey,
then prepare for the expedition and speak to Winston. M opens the map. Tab cycles objectives and Space
returns to Lara. Voices are in English, with English and Korean dialogue text. The small video display
uses your copy of CAFE.OGV. If the decoder or movie is unavailable, the conversation continues on audio.

WESTBOROUGH (extended Lara's Home)
Watch for traffic. A collision can hurt Lara or knock someone down. Approach a cab, saloon or bus from
the side. Use the interaction prompt to board. A driver may get out. Forward accelerates, back brakes
and reverses, left and right steer, and Jump stops hard. Use Action to leave when there is space.
The bicycle is between the shops opposite the chemist and bakery. Use Action to ride, hold Space or
Jump to crouch and release to hop. The rain, lamps and road reflections change with the time of day.

With empty hands, Attack near a person can hit them. Use E to talk. Hold Aim to guard and time separate
Attack presses to chain hits. With equipment in inventory, hold Walk while entering guard.
Press F6 near a resident to ask a question, Enter to send or Esc to cancel. F7 opens the memory settings.
The game runs locally. The optional AI companion, model downloads and API credentials are outside this ZIP.

THE MOTORBIKE (extended Lara's Home)
It stands in front of the house, to the left as Lara comes out of the front door. Beside it, Action (E) gets on.
Riding, Action stops and gets off, at any speed (give it gas again and she rides on). Forward: gas. Back: brake, and
then reverse. Left / Right: steer. Jump: the rear brake, which lets the back slide round for a tight turn. On a pad:
right trigger gas, left trigger brake, left stick to steer, Action and Jump as on foot. [bike] in trr.ini has the top
speed, acceleration, steering and engine volume; enabled=0 takes the riding out.

CLIMBING
On walls a level marks as climbable (so far the nets in the extended Lara's Home's back garden) Lara climbs as in
Tomb Raider III. Walk or run into one holding action (Modern Controls: grab), or hang from its top edge, or swim
up to it. Up, down, left and right move her, up at the top climbs over, jump leaps off backwards, letting go of
action (Modern Controls: roll/drop) drops her. Every other level plays as before. [climb] in trr.ini.

CHEATS (F11)
A panel of its own. Switches act at once, are never saved and are all off whenever the game starts. Also Give
all weapons and Give all items. The game waits while it is open.


TRR FEATURES (in Customize; default state in brackets)
- Weapon Wheel [on]: hold the middle mouse button, move the mouse toward a slot and let go: she takes that gun
  or uses that medipack, without the ring inventory. Slots: pistols, shotgun, magnums, uzis, flashlight (with
  the Flashlight on), large and small medipack, with their ammo / count; only what she carries is on the wheel.
  The game stands still while the wheel is open, as in the pause menu. Letting go in the middle
  cancels. Key, slots and mouse distance are in trr.ini ([wheel]). If the game's Look is bound to the same
  key, the wheel takes it: bind Look to another key to keep using it. Each slot shows the game's
  own remastered inventory model; the one you point at turns slowly. On the Flashlight slot the mouse wheel dims the
  flashlight (10-100 %).
  Two buttons sit outside the ring, bottom right and bottom left; push the mouse on past the ring toward one
  and let go to switch Fast Weapon Swap or the Crosshair while playing.
- Map [on]: press M for a map of the places Lara has seen. Nothing is on it until she has been there: as she
  goes, the floor a few blocks around her is filled in, as far as she can see (walls and high steps block her
  view). Seen from above, north up: walls as bright lines, drops as dark lines, water blue, holes in the floor
  dark, floors higher than her lighter, other storeys faded, and an arrow where she stands and faces. Once she
  has seen them, keyholes, puzzle slots, levers and the doors that something must open are marked: a keyhole or
  slot glows when she carries what fits it, a lever until it is pulled; a locked door is red with a badge for what
  opens it (key, puzzle piece, lever), an open door green, whatever is used grey. The big map lists them in its
  bottom left corner. Behind a locked door stays unexplored until it opens. No items, enemies, secrets or exits.
  The game stands still while it is open. Drag with the left mouse button (or W A S D) to move it, mouse wheel
  (or + / -) to zoom, right click (or Space) to go back to Lara, M or Esc to close. What she has seen is kept
  per level (folder trr_map next to trr.ini); a level started from its beginning starts with an empty map, a
  loaded save keeps it. Key and view distance in trr.ini ([map]).
- Minimap [on]: the same map, small and round, in the bottom left corner while playing. It turns with the camera
  (up is where the camera looks, the N on its rim points north). A marker that is ready to use but off the
  minimap gets a pointer on its rim. Corner, size and turning in trr.ini ([minimap]).
- Fast Weapon Swap [on]: draws and holsters three times as fast.
- Aim Crosshair [on]: the aim mode's crosshair (see AIM MODE).
- Face Forward [on]: with Modern controls, W+A / W+D run diagonally while her body, aim and camera keep
  facing forward; her hips and legs turn toward where she runs. Also while jumping. With weapons out, S walks
  backwards instead of turning her round.
- Modern Camera [off]: closer, over-the-shoulder camera. Lara stays in the middle of the screen while her
  weapons are away and moves to the side when she draws them. Turns on aim mode (below).
- Remote Mouse [off]: mouse look for a streamed single window (such as Workdock), applying to all three games' mouse
  look (and kept under Classic). Turns by cursor movement instead of centring the cursor, ignores stream re-sync jumps,
  and turns slowly when the cursor reaches the edges of the game window's client area ([camera] remote_mouse takes
  effect when you close Customize; remote_mouse_edge is read at start-up).
- Aim Assist [on]: the game's own lock-on gets a wider cone, longer range, faster arms and a tighter spread.
- Auto Grab [on]: with empty hands she reaches for a ledge by herself when there is one ahead in a jump,
  climbs up after the grab (hold back to stay hanging) and climbs 2-3 block walls she runs into.
- Dash [on]: hold V while running to sprint.
- Flashlight [on]: a tactical flashlight on Lara's chest (it replaces the Flare). The light is off when the
  game starts; F (or its slot on the weapon wheel) switches it on and off.
  The beam cuts through the mist and lights the rough rock; animal eyes glow in the dark. Key, click sound and
  brightness are in trr.ini ([flare]).
- Fair Combat [on]: with free aim, an enemy that runs behind her or shoots from behind the camera can only be
  answered by turning the view first. This keeps what she is looking at exactly as the game has it and eases only
  what happens out of view: enemies that have not noticed her take longer to when they are behind her, shooters
  out of view hit less (the first shots miss, a ricochet shows where they are), chasing animals cannot run
  from her front to her back close to her, bites from out of view do no damage right after an animal arrived
  and do not stack. Bosses are untouched; with the game's own auto-aim nothing changes. In trr.ini:
  [fair] preset=gentle, standard or strict (off = no rules), every rule can be set or switched off.
- Hit Feedback [on]: a small marker flashes around the crosshair when a shot hits: four short diagonal
  strokes, told apart by colour (pale grey = hit, white = kill, amber = a shot on the head; the colours are
  in trr.ini). No sound of its own: the game's own blood and hit sounds are not touched. With the shotgun a
  kill or a headshot also jolts the view a little. Presets in trr.ini: [hitfx] preset=subtle, classic or arcade.
- Headshots [on]: a hit on an enemy's head does 3x damage (1.5x for big enemies such as the T-Rex) and
  the head gets an extra burst of the game's blood. Not for Natla or Lara's double. In trr.ini:
  [headshot] damage, blood=0 for no extra blood, knock_off=1 to let a killing headshot knock the head off
  (off by default).
- Graphics [on]: a modern picture and richer places. Rough Rock: cave walls, cliffs and floors become uneven,
  cracked rock instead of flat block faces,
  different at every spot and the same every time you come back; buildings keep their edges, and short grass
  sways on grassy ground. Snowy floors get deep snow: Lara wades through it, each leg pushing its own hole,
  leaving a trench and footprints that fill in again after a few seconds, enemies wade too, items lie in a
  hollow so they stay in sight, and the snow ends in a soft, uneven edge on the stone around it. Sand gets a
  thin layer with footprints. Every level has its own air in the level itself (Lara and everything else sit in
  it, lit by the rooms' own light): a cold blue fog with ice crystals and Lara's breath in Caves, dust in the
  tombs and Egypt, damp mist in the Cistern, red heat and spores in Atlantis, embers in the Pyramid. It drifts
  its own way in each place, with gusts from outside, and looks the same whether Lara runs or stands; her shots
  leave a puff of smoke that rises and spreads into it, and drag it along each bullet's path. The main
  light falls through it in shafts, cut by walls, pillars and Lara and coming in only through real openings,
  with dust shining in them (one smooth volume
  of air that follows the camera, as in modern engines). Water: the surface mirrors the
  room and shows the floor below, bent by real waves that Lara stirs as she swims; a moving net of light under
  the surface, glints and foam on top, wet stone along the edge. Atlantis' flesh walls breathe. The game's textures
  get sharper too: filtered anisotropically, sharpened a little up close, with a fine grain on rock and ground,
  and brick, masonry and carvings look raised from the wall (Relief).
  Over it all a picture finish as in modern games: anti-aliasing, ambient occlusion in creases and corners, soft
  bloom on bright light, colour grading toward each level's own air and light, a vignette, sharpening and a fine
  grain.
  G on the start screen or anywhere in Customize (or Enter on the Graphics row) opens the Graphics panel,
  everything about speed and the picture in one place: PERFORMANCE (Quality; Frame rate, which shows the frames a
  second and the card's time of a frame on the screen), PICTURE (anti-aliasing and the finish), TEXTURES,
  DISTANCE (how far the world is drawn, and how far the air lets you see), and a row that opens the World panel with the rock, grass, snow, air and water values (W opens it from any row). Changes show live while the game waits behind it; Esc saves them ([rock] in
  trr.ini). Quality: Auto picks by the graphics card and steps down by itself while a level runs slow; Lowest and
  Low are for laptops' built-in graphics, Ultra adds finer shapes. Needs a graphics card with OpenGL 4
  tessellation.


CHEATS (F11; all off at every start)
- God Mode: infinite health; crushers, boulders and long falls cannot kill her.
- Fly Mode: swim through the air anywhere.
- Infinite Oxygen.
- Fireproof: she does not catch fire; flames, lava drops and lava floors do not hurt her.
- Feather Fall: a long fall slows to a gentle float, so she never takes fall damage.
- Sure Footing: no sliding down steep slopes; she can walk and run on them.
- Double Jump: jump once more in the air.
- Infinite Jump: jump again in the air as often as you like, toward the direction you hold. Replaces the
  Double Jump while on.
- Give Weapons (one press): every gun with plenty of ammo.
- Give Items (one press): medipacks, and every item still lying in the level (weapons, ammo, keys, puzzle
  items...). The Scion pieces stay where they are.


AIM MODE
Switch on Modern Camera, use Modern controls and draw the weapons. A crosshair appears in the middle of the
screen, the camera moves in over her right shoulder and she always faces where the camera looks:
W runs, A / D side-step, S walks backwards, the diagonals mix them (her hips turn, the upper body keeps
aiming). Jump plus a direction gives forward / side / back jumps. The crosshair decides where she aims and
what she hits; there is no lock-on, only a light aim assist for near misses (stronger for enemies right next
to her). Needs Face Forward on.


SETTINGS
<game folder>\1\trr.ini holds every option with an explanation (speeds, keys, camera distance, aim assist
strength, which mods start switched on, ...). It is read when the game starts. enabled=0 removes a mod from
the menus; default_on=1 puts it in the TRR set (Customize writes it for you).


TROUBLESHOOTING
- Nothing happens on Home: check <game folder>\1\trr.log. "mods disabled" means a different game version.
- Menu or crosshair not visible: they are drawn in a separate window over the game; try windowed mode.
- Slow with Graphics on: in its panel (Home, then G) switch on Frame rate to see the frames a second,
  and set Quality lower, or Render distance if it is slow outdoors. On a laptop make sure the game
  runs on the graphics card, not the processor's built-in graphics: trr.log says which one it uses ("rock: GL ...
  on ..."); in Windows, Settings > Display > Graphics, give tomb123.exe High performance.
- When reporting a bug, attach trr.log and say which mods were on. trr.1.log and trr.2.log are the logs of the
  two sessions before.


KNOWN ISSUES
- The first start after installing a new version takes longer (up to a few minutes on some graphics cards):
  the card compiles the Graphics shaders once, with a progress overlay at the start. Later starts are quick.
- In aim mode, changing direction still plays the game's own stop animations (up to about half a second).
- Use Remastered graphics in the extended Home. To return from the Great Wall ravine,
  choose Lara's Home on the title screen again.
- Most shops are facades. Traffic follows fixed routes. People and vehicles can clip scenery.
  Hand contact and close-ups may vary with the camera angle. Some background
  actions repeat. Start a fresh Home visit if an older level or interrupted event leaves a quest stuck.
- The opening and weather were tested with Remastered graphics. The wet-road effect depends on the
  camera angle and the visible scene. Use the matching Home recipe and DLL together.


SOURCE CODE
https://github.com/linerec/tr1-remastered-remastered (MIT license): the full source of
tomb1.dll and the build and test scripts.


CREDITS
AI-generated content includes code, dialogue and synthetic voice performances under the author's
direction and in-game testing. Development tools include Claude and OpenAI Codex.
Theorafile and its Ogg, Vorbis and Theora libraries retain their notices in the trr_video folder.
The video link reads the installed movie locally. This ZIP includes no movie or model weights.
TRR's own files include no game files. The extended Lara's Home (folder LarasHome) is Lara's Home rebuilt from
the game's own Tomb Raider I-III Remastered data; it works only with the game installed.
The gestures of its people were made with NVIDIA Kimodo.
Unofficial: not affiliated with or endorsed by the game's developers or publishers.
