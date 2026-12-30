TRR  v@VERSION@  -  Tomb Raider Remastered Remastered
A fan-made gameplay mod for Tomb Raider I-III Remastered (Steam). Made for Tomb Raider I.
In the extended Home, check "The gate to the Great Wall" in the Kingsmere panel before setting out.
With the gate on, Lara can visit Tomb Raider II and come back. With it off, changing games is a one-way trip.
The gate defaults to on if [stages] great_wall is missing. The supplied trr.ini sets great_wall=0.
Set tr2_mod=1 to use TRR controls when starting II from the main menu. III keeps its own controls.

Features you switch on and off in the game (Customize, Home): a weapon wheel, a map and minimap that mark the
keyholes, levers and locked doors Lara has found, modern over-the-shoulder aiming with a crosshair, face-forward
strafing, auto ledge grab and climb, dash, a chest flashlight, headshots, hit feedback, modern graphics, NPCs and
dialogue, and cheats such as God Mode and Fly Mode. And an extended Lara's Home (optional, folder LarasHome): the
grounds, a church, the coast, the mountains and a country road over the ridge into Kingsmere, a harbour city in the
year 1997 with nine thousand residents.
The extended Lara's Home is built on your PC from your own copy of the three games the first time the game
starts: the download carries none of their levels, models, pictures or sounds. It backs up the files it replaces
in folder 1 first, and folders 2 and 3 are only read. Kingsmere is TRR's own work.


REQUIREMENTS
- Tomb Raider I-III Remastered, Steam version, build 25209630.
- Windows 10 or 11, 64-bit.
- For the optional Home: the matching DLL, Remastered graphics, and NPCs and Graphics switched on in Customize.
- Graphics: a card with OpenGL 4. Kingsmere: a card with OpenGL 4.5, as nearly every card made since 2015 has. On
  another card the road ends at the city's edge and a line on the screen says so. Kingsmere takes about 5 GB of the card's
  memory, more in 4K than in a small window.
- Memory: with Kingsmere the game works in about 5 GB and reserves up to 12 GB. A PC with 16 GB is the right one for it.
  Leave Windows' paging file switched on. If memory runs short all the same, TRR leaves out a part of Kingsmere, says so on the
  screen and tries again the next time. Building Lara's Home the first time takes 1.7 GB for a moment.
- Disk: about 3.3 GB for the extended Lara's Home with Kingsmere, and up to 0.4 GB more when it replaces an older one:
  TRR keeps a copy of what it replaces in 1\trr_home_cache. The films take 0.7 GB more.
- For aim mode and Face Forward: "Modern" controls in the game's options.
TRR checks the game's own file (a SHA-256 fingerprint) every time the game starts. On any other version it
switches itself off, the game runs normally, and trr.log says why.


TELL US
F2 in the game (or F11, Tell us): choose what it is and write. The game waits until you are back. With it can go a
picture of the game and the end of trr.log without your name and folders; the version, the place in the game and the
graphics card always do. Ctrl+Enter:
- The edition that updates itself sends it from the game. "Look it over first" shows you everything in your browser,
  where you can change or delete what you like. A copy of what went out stays in 1\trr_reports.
- The other edition opens that page, and you press Send there.
No account is needed. Only the maker of TRR reads it, and neither your name nor your network address is kept. For an
answer, write on GitHub or Nexus Mods instead (public, free account); the page has buttons for both. Nothing is sent
before you press the button. English and Korean are both welcome. [menu] report_key in trr.ini changes the key.


UPDATING TRR
There are two editions of TRR with the same content:
- The one from https://linerec.github.io/trr-site updates itself. Each time Tomb Raider I starts it looks for a newer
  version on TRR's GitHub page, downloads only what has changed, puts it in and starts the game again. "Not now" puts it
  off to the next start. It sends nothing about you; TRR menu (F11), Updates: ask first. trr.ini, [update]: off.
- The one from other download sites never goes online: F11, Updates shows where new versions are. To change to the
  other edition replace only tomb1.dll, or use its download as described below.
A file of TRR you have changed yourself is copied to 1\trr_update\yours before it is replaced. If something goes wrong
the version you had stays, and 1\trr.log says why in a line starting "update:".

By hand, or from a version before 4.1.0: Close the game and replace only TRR's tomb1.dll. Keep tomb1_orig.dll and trr.ini.
For 5.0.0 the extended Lara's Home needs its new files as well: from 3.0 or later, copy the new folders trr_home, trr_city, trr_films and
trr_video over the old ones (step 4). The films of 4.0.0 still fit. The next start builds the new level and takes away the files only the old one
needed.
Your saves of the original game, the saves of Lara's Home, the garage and your settings stay as they are. A Home save
made in the town that Kingsmere replaces wakes Lara at the manor's gate, with everything she had and had done.
Coming from TRR 2.x with its extended Lara's Home (copied in as files)? Clean up once, with the game closed:
  a. In Steam: right-click the game > Properties > Installed Files > Verify integrity of game files. This puts
     back the game's own Lara's Home and sound file, and also the game's own tomb1.dll.
  b. Copy TRR's tomb1.dll from this archive into folder 1 again, replacing the one the check put back (keep
     your tomb1_orig.dll), then do step 4. What else 2.x had copied in, TRR knows and replaces by itself.

FIRST INSTALL
1. Close the game. In Steam: right-click Tomb Raider I-III Remastered > Manage > Browse local files, then open
   the folder named 1.
2. In that folder rename tomb1.dll to tomb1_orig.dll. Do NOT delete it and do not skip this step: TRR loads
   the game from tomb1_orig.dll.
3. Copy tomb1.dll and trr.ini from this archive into that same folder 1. Start Tomb Raider I and choose
   Classic or TRR on the title screen.
4. (Optional) The extended Lara's Home: copy trr_home, trr_city, trr_films and, if included, trr_video from
   LarasHome\1 in the matching Home archive into the game's folder 1 (trr_city is Kingsmere, trr_films the
   entrance of the caves on the hill, trr_video the video player of the opening, with its license notices). Start
   Tomb Raider I: the first time, a small card shows TRR building Lara's Home from your own copy of the three games
   (less than a minute on a fast disk). Later starts only check the result. Choose TRR on the title screen, then
   Lara's Home. The files it replaces are backed up in 1\trr_home_cache: keep that folder. If the game closes during
   the build, start it again: TRR puts the files right first.
   If Lara's Home still looks like the game's own, the build was refused and 1\trr.log says why, in a line starting
   "selfbuild: failed". "need original Steam 25209630" names a game file another mod has changed: Steam's Verify
   integrity puts it back. "preserving unknown file" names a file TRR does not know: move it somewhere else.
   "trr_city" or "trr_films" in the line means that folder is missing or of another version: copy it again. Then
   start again.
5. (Optional, after step 4) Copy trr_films from Films\1 in the matching Films archive into folder 1.
   Merge it with the folder from step 4 to keep the hill entrance. These films take the place of some of the
   game's own. The game draws them while they run, and they follow it: what Lara wears, the season, who came along.
   TRR menu, Films: watch them again, or put the game's own back. Without this archive the game shows its own films.

If you copied TRR's tomb1.dll over the game's before renaming, the game's own file is gone: in Steam,
right-click the game > Properties > Installed Files > Verify integrity, then start again from step 2.

A 1.x settings file named trmod.ini still works. You can also rename it to trr.ini. New options use
their defaults. The full list is in the trr.ini of this archive.


UNINSTALL
Delete 1\trr_update and 1\trr_reports if they are there. Delete 1\tomb1.dll (TRR's) and rename 1\tomb1_orig.dll back
to tomb1.dll. Steam's "Verify integrity of game files" does the same. Delete trr.ini and trr.log if you like.
Saves stay compatible: TRR does not change the save format.
The extended Lara's Home: with the game closed, delete the folders 1\trr_home (so it is not built again),
1\trr_city and 1\trr_films first, then use Steam's "Verify integrity of game files" to put back the game's own Lara's Home and sound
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
The TRR switch at the top (off = Classic) and every feature with its own switch, grouped, with a description of the one
you are on. The menus are in English, and in Korean when the game is. Up / Down select, Enter (or Left / Right) switch,
R puts back the recommended set, Esc closes: the changes apply together and are saved for the next start. In a level
the game waits while it is open.
While a TRR menu is open the game reads none of your keys.
ReShade also uses Home by default. If both open, change one of them: in trr.ini, [menu] key=Insert.

ON A PAD
Hold Back (it may be called View, Share or Create on the pad) and press the cross:
  up      the map
  down    the TRR menu
  right   the lamps of the car she is in
With the Modern bindings the right shoulder does it too: a tap is the map, held it is the weapon wheel, and the right
stick points. With the Classic bindings the right shoulder is walk, so there the weapon wheel is Back held by itself.
In a car: triggers for gas and brake, left stick to steer, left stick pressed for the horn, left shoulder for the radio,
or for the garage when she stands in a bay.
In a menu: the cross chooses, A does it, B goes back.
On the map: the left stick or the cross moves it, the triggers bring it nearer, A sets a mark, X clears it, Y goes back
to Lara.
A short press of Back is still the game's inventory, Back with a button is still a weapon, and both sticks pressed are
still photo mode. Prompts show the buttons of the pad in use. [menu] pad=0 in trr.ini switches all of it off.

NPCS, DIALOGUE AND QUESTS
TRR plays story scenes written in plain text: characters who stand in a level and talk to Lara, places that start a
talk when she walks in, and paths that stay closed until she has done what the story asks. They come from .quest
files in the folder 1\trr_quests (the extended Lara's Home brings its own, and so can level mods). Near a
character, "Talk to ..." shows at the bottom: Action or E talks. In a talk, Action, E, Enter or Space shows the
whole line and then the next one; Esc skips the rest. Writing your own: QUESTS.md in this archive.


SOUND OF A PLACE
The game gives every place the same indoor echo. TRR makes it follow the place: dry outdoors, the house's own
indoors, a church's, a cave's. Out of the box this works in the extended Lara's Home; in 1\trr.ini, [sound]
reverb=all makes the outdoor places of every level dry too, and enabled=0 turns all of it off. Levels can bring
sounds of their own (wind, sea, music, a bell) in the folder 1\trr_sounds: SOUNDS.md in this archive.

LARA'S HOME (extended; folder LarasHome, optional)
Lara's Home opens up outside the house: the grounds, a village church with a bell tower, a golden coast with a beach
and the sound of the sea, a mountain track up to a gate in the snow, and the A37, a winding road past fields, woods, a
water mill and a farm, over the ridge and down into Kingsmere. Winston has things to say about where Lara is going, and
the house has a few new doors.

THE OPENING
Follow the bell to St Bride's. Pull the lever in the tower and visit the gallery at Home.
Return to the study for the call. Change into town clothes, then take the A37 to Kingsmere and meet Larson at the
Copper Kettle, the corner cafe on Kingsway where the road comes into town. In the coach house stands a car for it: the
Eldermere Six, an open tourer of 1935 that belonged to Lara's great-aunt. The number 9 stops at the gate as well.
Hire Callum or Geoffrey, or go alone. Put on your expedition clothes, get your pistols and speak to Winston.
M opens the map. Tab goes through the
objectives and Space returns to Lara.
Voices are in English, with English and Korean dialogue text. The small video display uses your copy of CAFE.OGV. If
the decoder or movie is unavailable, the conversation continues on audio.

KINGSMERE (extended Lara's Home)
A harbour city in 1997: hills, a river with docks, a minster, a railway, a market on Saturdays and a paper that comes
out every day. The calendar follows the days of 1997, with the weather each had.
- People: some nine thousand live here, each with a home, work, family, friends and something on his mind. E beside
  somebody opens a talk: pick a question or say goodbye. What Lara does is seen, told and remembered, and how people
  meet her changes with it. In a crowd they make room for each other. [city] minds in trr.ini, or Show minds in the TRR
  menu under Kingsmere, writes over their heads how they are. Shots and fast cars make people duck, run or get up again;
  a shot is felt where it hits: they flinch, limp or hold an arm for a while. Whether it can kill somebody is a switch in
  the same place, off by default. Children can never be hurt.
- Police and ambulance come when something bad has happened. A constable has a word with Lara, a fine, or a night at the
  station for her. A death in Kingsmere ends at the infirmary the next morning, one at Lara's Home with Winston and a
  cup of tea: she plays on with what she had.
- Twelve stories of the town, each with a beginning, a turn and an end: people ask her, some at a door, some on the
  telephone. A small errand waits before the town already, where a car has broken down beside the A37: E beside its driver.
- Houses: pubs, shops, a cinema, a hotel, the post office, the station, a library, an arcade, a museum, a church, a
  radio studio and homes have an inside. Walk through the door in opening hours. The action key sits down, orders,
  plays, reads, rides the lift.
- The seafront: the beach is the way down from the promenade, the pier has its rides, and the sea goes out and comes in by
  the tables of 1997. Tide Tables on the harbour sells the printed one. Walk into the water and Lara wades; where it is
  deep enough she swims, and Jump takes her under. At low water the flats lie bare for a few hours. Mind the time.
- The underground: the entrances in the streets lead down by stairs, lift or escalator to six stations. Trains stop on
  their own; walk in, sit down, get out. Lara can step down to the rails and walk from station to station: listen, and
  know where the next alcove is. A train that catches her there is the end of her.
- Beacon Hill and the cable car: the road, the steps and a second line of cabins lead to the tower on top. The cabins of
  the town line go round for ever between Queen's Park, the Market Hall and the pier. Walk in, E sits down.
- Climbing in town: jump at a ledge, a pipe, a ladder, a sill or a line with Action held. Up, down, left and right move
  her, Jump leaps off. Awnings throw her up. [city] climbing=0 leaves only the walls the game itself knows.
- The line thrower: once Lara has taken it from the lifeboat case in the gallery it is on the weapon wheel and on J.
  J fires at the best hold in front of her. With it chosen on the wheel, hold the right mouse button to aim and press
  Action to fire. On the line, Forward and Back wind her up and down, Jump leaps off and Action lets go. It can go with
  her into the original levels (Customize, Line thrower everywhere). [hook] in trr.ini.
- Shops: with money from errands, fares and finds Lara can buy what helps her on her way. F lights a torch she owns.
- Winter: E, standing still on snow, picks up a snowball. The sledges in Queen's Park are for anyone.
- Blood and wounds: a row of the Kingsmere panel, from 0 (none) to 3. Nobody under eighteen is ever hurt.
- Vehicles: E beside a parked car gets in, from any side. Forward accelerates, back brakes and reverses, left and right
  steer, Jump is the handbrake, Action gets out. Motorcycles, mopeds and bicycles too. H is the horn, L the lamps.
  Boats run by themselves. The number 9 bus goes from the station to the manor and back by its timetable: wait at the
  stop, get on, pay, sit upstairs or down, ring the bell. Watch for traffic: a car can knock Lara down.
- Visitors from Tomb Raider I, II and III come to town on certain days, each with a reason to be there.
- From the quays she can sail to where the first game's later chapters begin, once she has finished the ones before.
- Machines of 1997: telephones, televisions with teletext, radios and tape decks work. Radio Kingsmere has its own
  programme round the clock. What it says about the roads is true.
- The year: weather, shop windows, boards, a market with a tree in December, and Winston's post on the hall table at home
  follow the calendar.
- Two games of Tomb Raider I at once: the second one reads what Kingsmere keeps and writes none of it, and says so.
The game runs locally. The optional AI companion for free conversation is a Python program and not in these archives:
it is in the source on GitHub, folder laras_home\world. Copy that folder to 1\laras_home\world and set it up in the AI
Companion panel (F11). What it knows of the residents lies in trr_city\kingsmere.folk. Models and API keys are yours.

REWIND '97 (Kingsmere, only if you start it)
A tape at Victory Video on Seaview Road, near the Sovereign Cinema, turns an evening in Kingsmere into an outbreak. Hold Z
for 1.5 seconds at the shop's entrance. Nothing of it starts by itself, and the outbreak is never written into a save:
leaving the level ends it, and so does Ctrl + Shift + Z, held for two seconds. What Lara has lost in health, used up or
been given by then stays as it is. (Shift + Z, held in front of somebody, starts a small one with that one person, without
rescues and grade.)
- V strikes, Shift + V strikes hard, with the guns away. Two hits and a third in time finish stronger. A blow against an
  attack that is just coming is a counter.
- B takes a lid, a plank or a brick from bins, pallets and crates, or takes the other thing into her hand; Shift + B puts
  two of them together. Each lasts for so many hits.
- E, five times quickly, gets Lara out of a hold.
- Z at the police station on Mercer Road: a shotgun, or a shield. Z at Casualty, by the library: the serum, and then Z in
  front of a patient. Z at Radio Kingsmere on Exchange Square sends the code, to be defended for 15 seconds. Two calls for
  help come in on the way.
- Hits, rescues and people treated add up to a grade.

STAGES THAT TOUCH
Where one stage of Tomb Raider I ends in the hall the next begins in, Lara simply walks on, and back again: from Lara's
Home through the mountain into the Caves and on to the Tomb of Qualopec, from St. Francis' Folly to the Tomb of Tihocan,
and from the City of Khamoon to the Sanctuary of the Scion. [stages] in trr.ini; enabled=0 ends every level as in the
original game.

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
- Modern Camera [on]: a camera close behind Lara's shoulder, with her a little to the left. A look has some weight:
  her head turns first and the view follows and comes to rest where you point. What is in the way only brings the
  camera nearer, it never turns the view. How close, how far to the left and how heavy: TRR menu (F11), Kingsmere,
  Camera, or [camera] in trr.ini, where close=0 brings back the camera of older versions. Turns on aim mode (below).
- Remote Mouse [off]: mouse look for a streamed single window (such as Workdock), applying to all three games' mouse
  look (and kept under Classic). Turns by cursor movement instead of centring the cursor, ignores stream re-sync jumps,
  and turns slowly when the cursor reaches the edges of the game window's client area ([camera] remote_mouse takes
  effect when you close Customize; remote_mouse_edge is read at start-up).
- Aim Assist [on]: the game's own lock-on gets a wider cone, longer range, faster arms and a tighter spread.
- Auto Grab [on]: with empty hands she reaches for a ledge by herself when there is one ahead in a jump,
  climbs up after the grab (hold back to stay hanging) and climbs 2-3 block walls she runs into.
- Dash [on]: hold Shift while running to sprint. In Modern controls Alt still walks.
  When Walk uses Shift (Classic), use left Shift to sprint forward and right Shift to walk.
  Existing [dash] key=V entries now mean Shift. Use key=0x56 for an explicit V binding.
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
With Modern Camera on, use Modern controls and draw the weapons. A crosshair appears in the middle of the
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
- Use Remastered graphics in the extended Home. In the ravine under the Great Wall "Get back up" is offered after half a
  minute. Where Lara is shut in between houses in Kingsmere, push on for a few seconds and a way out is offered.
- People and vehicles can clip scenery. Hand contact and close-ups may vary with the camera angle.
- Use matching releases of the Home folders and the DLL.


SOURCE CODE
https://github.com/linerec/tr1-remastered-remastered (MIT license): the full source of
tomb1.dll and the build and test scripts.


CREDITS
Code, dialogue, synthetic voices and texts were made with AI tools (Claude and OpenAI Codex among them) under the
author's direction and in-game testing. No recording of a person was used to make a voice. The people of Kingsmere are made from the
Microsoft Rocketbox avatars, its walls and streets from ambientCG's materials. Physics: Jolt. THIRD_PARTY.txt in this
archive names everybody, with their licences. This ZIP includes no movie, no model weights and no file of the three
games.
Unofficial: not affiliated with or endorsed by the game's developers or publishers.
