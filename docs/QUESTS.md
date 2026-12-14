# NPCs, dialogue and quests

TRR plays small story scenes from plain text files. The files say who stands where, what they say, what stops Lara,
and what a talk changes. NPCs talk to Lara in a dialogue box over a letterboxed close-up. Zones start talks, barriers
block paths until a condition holds, and flags tie everything together. You need no code and no rebuild. Drop
`.quest` files into `trr_quests\` next to `tomb1.dll`. The game reads them again within two seconds of a change.

The first content is Lara's Home (the extended level built by `laras_home/`). Winston stands at the foot of the mountain track and will not
let Lara up until she is dressed for it and carries her pistols.

## Files

```
1\trr_quests\home.quest        the content (English: the default and the reference)
1\trr_quests\home.ko.quest     an optional translation: only its text replaces the main file's
```

* The text is UTF-8, with or without a BOM. A line starting with `;` or `#` is a comment, and so is the end of a line
  after ` ;` (except in text: `say`, `name`, `prompt`, `title`, `do = note`).
* A file is made of `[sections]` with `key = value` lines. Ids are case-insensitive and contain no spaces.
* Ids are shared by every file, and flags are shared by every file. Two files can therefore work together, for example
  one setting a flag that another checks.
* Distances are in **blocks**: one floor tile is 1024 units. **x** runs east and **z** runs north, like the game's own
  coordinates. Heights are in units, and the engine's y grows **downward**.
* **Facing** is in degrees: 0 faces +z, 90 faces +x.

Problems are written to `trr.log` with their file and line, for example
`quest: home.quest:31: [talk]: unknown key 'sya'`. Each load also writes a summary line, such as
`quest: start: 1 files, 1 NPCs, 1 zones, 1 barriers, 7 talks`.

## [quest]

```
[quest]
level = 0              ; every section after this belongs to level 0 (Lara's Home); -1 or none = every level
title = The Mountain Track
```

## [npc id]

An NPC is an item placed in the level like any other: an object slot with a model and animations. It needs no control
routine of its own, because TRR animates it.

```
[npc winston]
object = 184           ; the TR1 object (slot) id of its item; the first such item in the level is the NPC
near = 151.5 64.5      ; optional: the item of `object` nearest this spot (x z, blocks; within 3 blocks) instead
angle = -90            ; optional: the way it faces at rest, in degrees (0 = +z, 90 = +x); default: as placed
name = Winston         ; shown over its lines (default: the id)
eye = 700              ; eye height above its feet, in units, for the camera (default 760)
look = 6               ; turns toward Lara when she is closer than this many blocks (0 = never; default 5)
reach = 1.8            ; Action or E closer than this, facing it, starts its `on = talk` talks (default 1.6)
solid = 0.32           ; Lara cannot come closer than this (0 = she walks through; default 0.3)
idle = 0               ; its idle loop, counted from the object's first animation (-1 = leave it alone)
walk = 1 2 3           ; start, loop, stop animations for `walk` (or a single loop)
walk_speed = 9         ; units a tick (30 ticks a second)
route = 20.5 44.0      ; optional patrol way points, x z in blocks
route = 20.5 52.0 6    ; wait 6 seconds here
route = 12.0 52.0 4 90 ; wait 4 seconds, facing 90 degrees
route_mode = back     ; loop (default), or back: there and back
voice = babble        ; a trr_sounds sound id, played for each of this NPC's lines
shoulder = right       ; the camera's side over its shoulder (left / right)
gesture = wave 38      ; a gesture by name: an animation that plays once, counted from the object's first (any number)
gesture = chat 39
greet = wave 3.5       ; it makes this gesture when Lara comes closer than 3.5 blocks (default 3; again once she has been well away)
```

The NPC turns back to the way it was placed once Lara walks away.

With a route it instead resumes its patrol. Give at least two distinct adjacent way points and a `walk` animation;
do not repeat the first point at the end of a loop. The first destination is the first `route` line. It keeps walking
even far from Lara, turns gradually, follows slopes and steps up to 300 units, and changes rooms through portals.
Its footprint and headroom must fit; a wall, closed barrier or larger step makes it stop and reverse the route.
Another NPC or Lara in its path makes it wait. Within its `look` distance (and on the same floor), it stops, faces
Lara and can talk; it continues the leg or remaining wait when she leaves. `look = 0` disables this greeting stop,
but it still avoids walking into people. A waypoint's facing applies while waiting there. Route waits use game
ticks, so menus do not spend them. Start, loop and stop animations are joined explicitly, even if the model's own
animation chain differs. A scripted `walk` or `turn` temporarily takes priority over the patrol.

Reloading files stops the old animation and starts the route again at its first destination, keeping the same bound
item even if it has walked away from `near`. A level restart binds items afresh. Routes are straight legs, not path
finding: place way points along an open, walkable path. The checker validates route syntax and animations, but only
the game can test the actual floor and doors. A `voice` names a `[sound]` from `trr_sounds/*.sound`; missing sounds
are handled by the sound system, not by the quest checker. Lara's lines and narrator lines do not play an NPC voice.

Several NPCs can share one object: give each a `near`, and each takes the nearest item that no other NPC has taken
(NPCs with `near` choose first). The engine turns an enemy's item a little at random when the level starts; `angle`
turns it back.

## [lara]

```
[lara]
gesture = shrug 162    ; her gestures: a name and one of her own animations (they must be in the level's model)
```

## [zone id]

A box on the floor plan. Talks start when Lara walks into it (`on = enter`) or presses Action or E inside it
(`on = use`).

```
[zone gate]
area = 150 64.0 153 65.75      ; x0 z0 x1 z1 in blocks (any order)
height = -5000 -3000           ; optional: y0 y1 in units
```

An `enter` talk fires once each time Lara comes in. It fires again only after she has left the zone. If she is in the
air or swimming when she enters, it waits until she is on her feet inside the zone. Entry stays armed until an
eligible talk actually starts: if its conditions become true while she is still inside, it can start then. Cutscenes,
climbing, scripted movement and other talks do not consume entry. Leaving during a talk still rearms the place.

`on = enter outdoors` and `on = enter indoors` use the sound system's open-sky classification instead of a `[zone]`.
These two names are reserved. They have the same arming and condition rules as zones; no `use` trigger is built in.
The first 15 level ticks (half a second) do not count for either built-in place, so an outdoor start can fire only
after that grace period and once she has normal control. A level start arms all places; after a file reload the place
she already occupies stays disarmed until she leaves it, just like an existing zone.

## [barrier id]

Floor cells that are a wall until a condition holds. TRR writes them as wall sectors in the room data, so the engine
itself stops Lara there. It also stops her camera and walking NPCs, and her jumps bounce off it. When the condition
holds, the cells are put back exactly as they were.

```
[barrier gate]
cells = 150 63 152 63          ; x0 z0 x1 z1: whole cells (inclusive); at most 64
open_when = gate_open          ; conditions (see below); none = always closed
room = 90                      ; only when two rooms have a floor in those cells
```

* Put a barrier where the reason for it can be seen, such as an NPC in the way, a gate model or a rock fall, and let a
  talk explain it.
* A barrier does not close while Lara stands on its cells. It closes once she has stepped off them.

## [talk id]

```
[talk gate_dress]
on = enter gate                ; enter <zone|outdoors|indoors> | use <zone> | talk <npc> | auto
npc = winston                  ; who is in the scene (camera, facing); `on = talk x` sets it to x
when = !dressed                ; conditions, comma separated; all must hold
once = yes                     ; play it only once (auto talks always play once)
camera = over_npc              ; over_npc | over_lara | auto | none | view <x> <y> <z> look <x> <y> <z>
prompt = Open the door         ; use / talk: the hint shown in reach (default "Examine" / "Talk to <name>")
say = winston: Ah. Lady Croft. I'm afraid I cannot let you up the mountain dressed like that.
say = lara: It's only a walk, Winston.
say = -: The wind picks up.    ; "-": no name (a narrator, a sign, a thought)
do = note Change into your expedition gear
```

**Gestures.** `say = winston (wave): Good morning.` makes the speaker play that gesture as the line starts. The names
are the speaker's own: `gesture` lines in its `[npc]` section, or in `[lara]` for her. The gesture ends by itself and
the talk does not wait for it; the next line's gesture takes over from it. A translation need not repeat them: its
lines take the gestures of the main file's lines in order.

**Which talk plays.** When something happens (Lara enters a zone, presses Action by an NPC, and so on), TRR plays
the **first talk in file order** for that trigger whose conditions hold and that is not a `once` talk already played.
Put the special cases first and the general case last. For example:

```
[talk gate_dress]        when = !dressed       once = yes     the first refusal, in full
[talk gate_dress_again]  when = !dressed                      afterwards, a short reminder
```

**While a talk plays**, the game reads no input. Lara and the NPC turn to face each other, and the camera eases to
the shot over about half a second.

| Key | What it does |
| --- | --- |
| Action, E, Enter or Space | Shows the whole line; the next press moves to the next line. |
| Esc | Skips the rest of the talk. Its actions still run. |

* Gamepads work through Action.
* Keys still held when the talk ends are ignored until they are released, so the last press does not also make Lara
  act.

**Cameras**

| Value | Shot |
| --- | --- |
| `over_npc` | Over the NPC's shoulder, at Lara's face |
| `over_lara` | Over Lara's shoulder, at the NPC's face |
| `auto` | Shot and reverse shot: each line shows the face of whoever speaks |
| `none` | The game's camera, with no letterbox (for hints and thoughts) |
| `view x y z look x y z` | A fixed shot from one point at another, for a view or a thought with no NPC: x and z in sectors (decimals are fine), y in units (negative is up, as in the game). The camera's room is Lara's. |

For example, at a lookout:

```
[talk lookout]
on = enter lookout
once = yes
camera = view 153.8 -22000 35.4 look 138.5 -17900 40.5
say = lara: One of these days I'll take the helicopter and fly out and see where it ends.
```

A fixed shot needs no `npc`. To try camera positions, put a copy of the talk without `once` into a scratch quest file:
quest files reload as soon as they are saved.

The distances live in `trr.ini`: `[quests] camera_back` (340) and `camera_side` (230). The second shot of a pair stays
on the same side of the line between the two speakers.

**Text** in `say` runs to the end of the line. `\n` breaks it, and long lines wrap by themselves. The box types a line
out (`[quests] text_speed`, 45 characters a second, 0 = at once) and pauses briefly after full stops and commas.

## Conditions

Comma separated. All must hold. Put `!` (or `not `) in front of a condition to negate it.

| Condition | Holds when |
| --- | --- |
| `dressed` | The flag `dressed` is set |
| `has pistols` | Lara carries the item (names below) |
| `seen gate_pass` | That talk has played |

Item names: `pistols shotgun magnums uzis pistol_ammo shotgun_ammo magnum_ammo uzi_ammo medipack big_medipack
puzzle1..puzzle4 leadbar key1..key4 pickup1 pickup2 scion`.

## Actions (`do =`, in order, when the lines are over)

| Action | Does |
| --- | --- |
| `set gate_open` / `clear gate_open` | Sets or clears a flag |
| `give medipack 2` | Puts items in Lara's inventory (count 1-99) |
| `walk winston 150.4 64.3 90` | The NPC walks there in a straight line (blocks), then faces 90 degrees (optional) |
| `turn winston 180` | The NPC turns to face that way |
| `anim winston wave` | The NPC plays a gesture (or an animation number, from its object's first); `anim lara shrug` for Lara |
| `note Find your pistols` | A short quest note at the top of the screen |
| `play other_talk` | Another talk follows at once |
| `sound bell` | Starts the named one-shot from `trr_sounds/*.sound` |
| `look 117.5 81.25 -9000 3` | Turns the view toward x z (blocks), y (units), for 3 seconds; duration defaults to 3 |

`walk` stops early if the floor ahead is a wall or a step. The NPC may change rooms on the way.

`look` leaves Lara in control. It orbits the camera around the chase target near her shoulders by the same eased yaw
as the view, and keeps Lara and the point side by side: the point a little to one side of the middle, Lara to the other
(the shoulder camera leaves her on her side). The camera stays at its height, so it sees over walls as well as it did;
it sinks, by at most 250 units, only for a point more than 18 degrees up. The close modern camera may cut her off below
the knees to keep a high point in the picture, and keeps
its shoulder offset. It also turns her head and a little of her torso when the point is in front of her. Both cameras
ease in and out over about half a second each (included in the duration). Short looks split their duration into equal
ramps. The pivot-to-camera path is swept in short steps with floor, ceiling and wall clearance through room portals;
obstacles bring it closer, and its distance eases back out. The drawing room follows the new camera position. With no
space at the pivot it retains the engine position and turns only the view. A blocked return can take a little longer
to regain its full distance. Mouse and stick camera turning are held during the look; movement and actions remain live.
Modern Controls retain the engine yaw from the beginning of the look, so holding forward keeps the same world direction
through the orbit and its return. Water, death,
drawing weapons, a cutscene or another talk ends the look early with an eased return. A reload or level change clears
it immediately. A talk containing only actions and no `say` lines never starts a dialogue scene or letterbox;
`sound` and `look` return immediately and do not take the input gate. Explicit `wait`, `fade` or scripted Lara movement
still blocks control as usual. For the first exit bell:

```
[talk first_bell]
on = enter outdoors
once = yes
do = sound bell
do = look 117.5 81.25 -9000 3.0
```

`look` accepts a positive duration up to 60 seconds. Repeating it replaces the previous target. Logs include
`quest: enter outdoors`, `quest: sound bell`, `quest: look at ... (Lara stays in control)`, and `quest: look finished`.
An interruption logs `quest: look ending early (0.5 s ease)`. Patrol binding logs `quest: NPC <id> patrol: ...`;
a blocked leg logs `quest: NPC <id> patrol blocked at ...; turning back`.

## Flags

* Flags have no declaration: the first `set` creates one. They live until the level is left, restarted or loaded.
  Lara's Home is always entered fresh. Saving flags with save games is a planned extension.
* `[quests] flags = dressed, gate_open` in `trr.ini` sets flags at every level start, to try a talk out without playing
  up to it.

## Translations

`home.ko.quest` sits next to `home.quest`:

```
[strings]
font = Malgun Gothic           ; the dialogue font for this language (Segoe UI has no Hangul)
lara = 라라                     ; Lara's name over her lines
talk = {name}에게 말 걸기        ; the overlay's own words, all optional: "Talk to {name}",
examine = 살펴보기               ; "Examine" (a `use` talk without a prompt),
next = 다음                     ; "Next" and "Close" at the end of a line,
close = 닫기
quest = 퀘 스 트                 ; "Q U E S T" over a note,
ride = 타기                      ; and the motorbike's "Ride" and
get_off = 내리기                 ; "Get off"

[npc winston]
name = 윈스턴

[talk gate_dress]
say = winston: 아, 아가씨. 그런 차림으로는 산에 보내드릴 수 없습니다.
say = lara: 그냥 산책이야, 윈스턴.
do = note 탐험 장비로 갈아입기       ; replaces the talk's notes, in order
```

The talks follow the game's own text language: `home.de.quest` is read when the game is set to German, and changing
the language in the game changes the talks between two of them. The codes are the names of the game's `TEXT` folders
in small letters: en de fr it es cs fi el hu nl pl pt ru uk sk sv tr da ja cn. The game has no Korean; where its
Japanese has been replaced by Korean (`ko_glyphs.bin`), `ko` is read for it. `[quests] language = ko` in `trr.ini`
fixes one language whatever the game is set to. A translated talk's `say` lines replace all of the main file's lines,
and the number of lines may differ. Anything the translation leaves out stays in English, and what talks do always
comes from the main file.

To check a folder without starting the game, `build\quest_test.exe --check <folder> ko` loads it as the game would and
prints its problems and every talk's lines in that language (UTF-8; redirect it to a file).

## trr.ini

```
[quests]
enabled = 1          ; 0: no NPCs, talks or barriers at all
language = auto      ; the game's language, or a code: reads <name>.<language>.quest over each file
text_speed = 45      ; characters a second; 0 = whole lines at once
camera_back = 340    ; dialogue camera: units behind the shoulder
camera_side = 230    ; and to the side
flags =              ; set at every level start (testing)
```

## How it works (for developers)

| File | Role |
| --- | --- |
| `src/quest_script.cpp` | Parsing, language files, conditions, choosing the talk (no game access; `test/quest_test.cpp` covers it). |
| `src/quest.cpp` | The game side, run after LaraControl each tick: sessions, barriers (sector edits, restored byte for byte), NPC animation through the engine's own animation chain (`ANIM_NEXT_ANIM`), solidity, triggers and the talk itself. The dialogue camera is applied in the shared LookAt hook (`camera.cpp`), which also moves the camera's room so the right rooms draw. |
| `src/quest_ui.cpp` | The overlay: two layered windows (top: letterbox bar and notes; bottom: bar, box, prompt) drawn with GDI+. |
| `src/gate.cpp` | The input gate (`GATE_DIALOGUE`): it holds the game's input back during a talk and passes the Action presses to the talk (`input_gate_take_shut`). |

Other mods can read and set flags with `quest_flag` / `quest_set_flag` (`common.h`).
