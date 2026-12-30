# NPCs, dialogue and quests

TRR plays small story scenes from plain text files. The files say who stands where, what they say, what stops Lara,
and what a talk changes. NPCs talk to Lara in a dialogue box over a letterboxed close-up. Zones start talks, barriers
block paths until a condition holds, and flags tie everything together. You need no code and no rebuild. Drop
`.quest` files into `trr_quests\` next to `tomb1.dll`. The game reads them again within two seconds of a change.

The first content is Lara's Home (the extended level built by `laras_home/`). Winston stands at the foot of the mountain track and will not
let Lara up until she is dressed for it and carries her pistols.

## Files

```
1\trr_quests\home.quest        English content and rules
1\trr_quests\home.ko.quest     Korean text for the same IDs
```

The loader sorts base names before reading the scripts. Use one name without dots before
`.quest` and keep each file below 4 MiB. In the source tree, put both files in
`laras_home/quests` and [refresh the Home lists](ADDING.md#refresh-the-home-release-lists).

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
level = 0              ; every section after this belongs to level 0 (Lara's Home). Use -1 for every level.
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
pin = -4200                    ; optional: how high the thing lies, for the mark on the map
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
| `finished greece` | Lara has finished that chapter. See `src/regions.h` for region names and `chapter_number` in `src/quest_script.cpp` for other chapters. |
| `venice_done` | She has been to that region from the house and is home again (`wall_done`, `venice_done`: any row of `src/regions.h`). Use this for the steps of a story: `finished` is also true for a player who completed the chapter in the original games. |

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
| `record peru` | Records her results for an open region in `src/regions.h` and tells them. These include `peru`, `greece`, `egypt`, `island`, `cat`, `hive` and `wall`. |
| `best peru` | Only tells what the book says: her fastest time, the most secrets, how often she has been there |
| `journey greece` | Takes her to an open ship destination (`greece`, `egypt`, `island`, `cat` or `hive`) or `home` again. The flag `unfinished_business` checks completion of Atlantis or a prior visit to either extra pair. Check `journeys` before departure and `way_home` for a return. |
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

* The first `set` creates a flag. A fresh Home starts afresh. When Lara leaves Home for a stage,
  its flags and the talks she has seen travel with the stage save and come back with her.
  A running watch starts counting again. A walk still under way starts at its first point.
  Give each leg its own `over` flag to keep the ground she has covered.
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
fixes one language whatever the game is set to. A translated talk's `say` lines replace the whole list.
Keep the same count and speakers in the same order. Each line takes its English recording key from that
position. Translate every prompt and note too. Missing text can leave English on screen.

Run from the source root, with the last command pointing to the actual voice bank.

    python -B -X utf8 tools/tests.py quest_test
    build\tests\quest_test\quest_test.exe --check laras_home\quests ko
    python -B -X utf8 tools/quest_check.py --voices CITY/voices.trv

Use `en` for the English dump. The Python checker also accepts a quest folder as a positional argument.
It checks dependencies, first-match shadows and map destinations. A possible path still needs a walk
in the game to confirm space and timing. Each named speaker uses the first 16 hex digits of the SHA-256
of UTF-8 `speaker|exact English words` unless a named dub supplies that line.
For a deliberate exception, put the exact diagnostic without its location, then ` | ` and a reason on
one line of `check_known.txt`. Remove it when the diagnostic goes away or the check will fail.

## Special occasions

People who are not of the town, such as the models of the three games, do not stand about in Kingsmere. They come on certain
days, for a reason. An `[occasion]` says who, where, when and on what condition:

```
[npc colonel]
object = 23
name = Colonel         ; no `near`: he gets an item of this object while he is wanted

[occasion regiment]
title = The old regiment
cast = colonel 85.71 827.17 172   ; who, x z in blocks, which way he faces; up to sixteen lines
days = sun holiday                ; mon .. sun, weekdays, weekend, holiday (the bank holidays of 1997); none: every day
dates = 11-09..11-11 12-24        ; MM-DD or a span, also over the year's end; none: all year
hours = 9.5..14 22..26            ; hours of the clock; past midnight counts on. None: all day
when = finished greece, !briefed  ; the usual conditions
also = errand_bell                ; while this holds only the hours count: what has been begun can be ended
chance = 60                       ; in so many of a hundred of those days, the same all day long
```

- A cast without a place appears where his own `near` item stands: the congregation in the church.
- He comes and goes only where Lara cannot see it: behind her, far off, or behind a house. Changing the date or the hour by
  hand moves everybody at once.
- On New Year's Day, Good Friday, Christmas Day and Boxing Day a weekday in `days` counts for nothing: only `holiday` brings somebody out then.
  An occasion without `days`, and what `also` keeps going, does not stop for them.
- South of Kingsmere (z under 488) the ground is the level's own. There a cast needs its height, about: `cast = bram 1.2 306.1 -19 stand 1850`.
  The word before it is what a townsman would do; the models of the three games only stand.
- One npc has one role at a time. Of two occasions that want him the first in the file has him. If all items of his object
  are taken, he stays away.
- The people of the town walk round a guest. The journal counts an audition whose actor is away, but shows no pin.
- `python -B laras_home/occasion_spots.py check CITY.trc laras_home/quests/kingsmere.quest` tests every place: out of the
  houses, the lanes and the doorways, with enough of the pavement left. `find CITY.trc U V` proposes places near a point.

### What he has to say

With a `[chat]` the action key opens the panel the citizens talk in. Without one it starts his `on = talk` talk directly.

```
[chat colonel]
hello = seen regiment_talk | Back again? Good.       ; the first that fits; the last one has no condition
hello = Your father was a terrible shot.
scene = regiment_talk | You knew my father?          ; a talk he would have for her now, and what she says to begin it
ask = Who are you waiting for? | The regiment.       ; asked once a conversation; `conditions |` may stand in front
bye = Shoulders back, eyes front.
```

A question has 78 letters at most, an answer 250. The panel shows eight rows and her goodbye. A language file repeats the lines in the same order without
conditions and talk ids (`ask = question | answer`).

### Errands

```
[errand bell]
npc = amina
title = The red line
steps = downs_bell_0 downs_bell_1 downs_bell_2 downs_bell_3
```

The steps are talks: asked, things to look at (`on = use` a zone with a `pin`), told. The journal counts finished errands and
the map shows the next step of what she has taken on.

### Townspeople

One of the town's own people can have a part. The city goes on drawing him; the story borrows him for as long as it needs him.

```
[npc emmett]
citizen = Emmett Clinker          ; his name in citizens.dat ("yes": only a name over what he says)
name = Emmett Clinker
bears = brisk                     ; plain brisk tired low cross merry nervous drunk limping strolling old

[npc skipper]
looks = docker 14                 ; nobody of the town: a kind of person and a number
follows = bus_on 1.8              ; goes with her while this flag is set, so many metres behind; into a car with her as well
route = 82.30 777.30 14 169       ; x z, seconds he stays, which way he looks then; several lines: his round
vanishes = yes                    ; is gone when nobody looks
```

`cast = emmett 24.95 756.18 170 read [height]` says what he does there: stand wait sit chair lean rail read sitread smoke phone pace
work eat papers listen lookup glass dance kneel grief ... The same words stand in brackets behind a speaker: `say = emmett (point): There.`

A `[chat]` of a townsman stands in the panel of his own life, beside what he would talk about anyway.

### Stories

An errand needs an NPC, a title and at least two steps. A missing talk on either side of a slash
causes the loader to log and drop that errand. Other errands remain available.
Use `secret = yes` to hide the errand until it starts, and `a/b` where talk `b` does as well
as `a`. The stories stand in `errands.quest` and `highstreet.quest`. Each has a Korean companion.
`quest_test` plays the talks in different orders and looks for a way to the end from every situation.

```
[talk ride]
on = hear emmett                  ; she passes two who talk; the words run under the picture and hold nobody
on = call home                    ; the telephone in her study rings
captions = yes                    ; the words run under the picture; at_once = yes: what it does, it does while she speaks
where = car_of_the_story          ; the pin of this step on the map: a zone, somebody, a car
when = has_cake, is driving cake_van, is still, is near bride 14
do = befriend emmett              ; he thinks better of her for good
do = pay 20

[walk to_the_arch]                ; somebody walks ahead, waits for her, and the flag says that they are there
npc = emmett
when = ghosts_on
way = 24.9 756.2 26.1 749.0
over = at_the_arch

[watch cake_knocks]               ; a strain: a clock, knocks to the car, or somebody who must not see her
when = has_cake, is driving cake_van
knocks = 5                        ; or seconds = 240, or seen_by = tapp 12 (metres)
over = cake_ruined                ; the flag when it is lost, or the time is up
title = The cake

[car cake_van]                    ; stands ready for her while its condition holds
kind = van_small
at = 17.70 924.36 -3
tint = d8c8a0

[prop bean_row]                   ; a thing of the city's own, by its name there
model = hedge
at = 28.20 898.40 0               ; x z, facing, and a height if it does not stand on the ground
scale = .4
```

A prop can shine: `light = 9 2.4 1690` is a lamp that reaches nine metres, with its strength and the height of the flame over
the foot (130 units without the third number). Give it `when = is lamps`, and a second one without light for the day.

In *Three Minutes Slow* a walk can end at a window. These lines are optional.

* `waits = 17` lets her fall seventeen metres behind. The usual range is 2 to 60.
  With `waits = 0` he goes on alone and finishes even if she never comes near.
* `pace = hurry` uses his own hurry if he has one. With `pace = hurry spotted` he walks
  until the flag `spotted` is set and hurries while it holds.
* `pause = 19 80 glass` has him spend nineteen seconds at the last point, turning to face
  80 degrees. Give a positive time up to 300 seconds and a facing in degrees.
  After the pause he goes on when she is within `waits` metres, or at once with zero.
  The optional `glass` lets him see a narrow reflection straight behind him during the stop
  (sixteen degrees either side). The usual wall and height checks still apply.

In a watch, `seen_by = emmett 13 lit` scales his thirteen metres by the light where **she**
stands. Daylight gives full range. Dusk blends towards the strongest lamp at chest height,
from 36 percent between pools up to full range. List zone names separated by spaces after
`windows =` for full range, or `shade =` for 24 percent at night under canvas. Shade wins
where they overlap. Both lists require `lit`. At less than 1.6 metres he can still hear her.
Without `lit` the range stays fixed.

`is lamps` follows the town's lighting hour on foot and the vehicle lamp check when driving.
`is riding` covers vehicles, bikes and the bus. Use `!is riding` for a finish on foot.
Other conditions include night rain snow fog wet still swimming, `is driving [car or kind]`, `is hour 22..29`,
`is date 12-24..12-26`, `is day fri`, `is radio kingsmere`, `is room NAME`, `is near NPC METRES`, `is with NPC`, `is told WORD`. Any of them may
begin with `!`. The flag `phone_lamps` lets the box she stands at ring with the call `== ring lamps` of `src/exchange_words.txt`;
`phone_lamps_told` says that she has had it.

### A room of the town as a stage

```
[stage kettle]
room = 253
seat = 15315.2 573292.9 310.54    ; Lara's place at the table, in units and degrees
floor = 2370                      ; the floor of the house, which the engine does not know
house = 15.13 558.17 18.57 562.20 ; its corners inside, x z in blocks, three or more
keeper = 16346.9 576236.2         ; who keeps it stands here
```

The props of a scene, the seated clips and the floor under the actors are measured from the seat, whichever way the house stands.
`citizen = yes` in an `[npc]` makes him one of the town's own people: he needs no item, only his name over his lines, and he turns
to Lara when he speaks.

## The Home prologue and timed dialogue

`[quests] prologue=1` (default) starts with St Bride's bell and the gallery.
The call follows the gallery visit. Change for town and meet Larson at the Copper Kettle
in Kingsmere. Hiring a companion is optional.
Use `prologue=0` for the earlier gate rules. `original_briefing=1` plays the
installed CAFE movie at the cafe's door in place of the new conversation.
The regular New Game sequence remains available from the title screen.

- `chapter briefing` records the completed in-world call. `chapter cafe`
  plays the original first movie and records it. Either suppresses a
  duplicate screening on the next approved departure from Home.
- `chapter caves` tries the joined passage first. Otherwise the engine handles level completion.
  In the tower story `chapter wall` checks for Shen's commission (`dagger_wish`).
  With joined stages, a supported second game and the Great Wall gate on, she can return
  through the gate. The separate game switch requires TR1 completion and has no return passage.
- The level 15 ending records a marker in `%LOCALAPPDATA%/TRR/TR1.complete`.
  F11's completion switch applies only to the current process. It does not
  clear an earned ending. Test sessions ignore the marker and never write it.
  This feature does not inspect old saves or change platform achievements.
- `camera = portrait` frames the listener with a slow push in, sampling
  floors and ceilings on both sides. `dub = first second -` assigns two
  sound ids and one manual line to a three-line talk. Every translation
  must keep the same number of lines. The sound cursor advances the text.
  Action advances early and stops that line. Escape skips the remaining talk.
- `do = cue signal 4350` waits for 4,350 milliseconds of mixed audio from
  a previous `do = sound signal`. Each time is relative to the start of
  the one-shot. Missing, stopped, replaced or stalled audio releases the
  wait. `do = stop_sound signal` fades it out.

## Timed dialogue cameras

A `cut` starts one shot on a numbered line of a talk with a camera.
The first three numbers are the line (starting at 1), the offset in
milliseconds and the positive duration of the move. The next word selects
a coordinate system. Give two XYZ triples for the starting eye and aim,
then `to` and two triples for the ending eye and aim.

```ini
camera = portrait
cut = 1 0 2100 world 28.6 1630 658.7 29 1980 659.2 to 28.8 1690 658.8 29 1980 659.2
cut = 1 2600 3400 player -540 680 750 50 570 38 to -330 680 520 32 620 40
```

- `world` uses the same axes as `camera = view`. X and Z are in blocks.
  Y is the absolute engine height, positive down.
- `player` uses engine units relative to the player's feet and facing.
  The axes are right, up and forward. Both endpoints use the same basis.
- `partner` uses the NPC's feet and the direction from the NPC to the
  player. `pair` uses their midpoint and faces from the player to the NPC.
  Both use right, up and forward in engine units. The lateral camera offset
  in a pair shot scales with the distance between the actors.
- Append `lens 3.15` to narrow the HD world view while keeping the camera
  clear of the face. The multiplier is 1 to 5, default 1. Each cut resets
  the lens. Subtitles and menus keep their normal size.
- List up to 128 cuts in increasing line and offset order. A shot eases
  between the two poses and holds until another cut or the end of the line.
  Each line starts fresh. The next cut may interrupt a move.
- Voiced lines follow the mixer cursor. Manual lines use elapsed time from
  the appearance of the text. A missing track still permits manual advance.
  The talk camera provides the view before the first cut or when a setup
  fails the floor, ceiling or 32-block distance check. Check furniture in
  game because floor data cannot describe every prop.

### Somewhere else, and the doors of the house

A cue can begin in another place. She is put there, in whatever room it is, and the picture cuts:

```
cue = 43 2700 -1 poise clear -
put = 56.53 40 2560 90            ; x z in blocks, y, which way she looks
door = 891 front open             ; milliseconds into the cue; study or front; open or shut
mark = 351 56.53 40 90
mark = 2700 57.48 40 90
```

`do = put lara 59.9 40 2560 48` does the same as an action, in Kingsmere and out of the water too. A skipped scene does every action it has, so its last one says where she stands
in the end, watched or not; the map knows the rooms of every `put`. `do = fade in 500 on` goes on while the picture comes up.

Lara walks at her own pace (`src/lara_walk.h`: out of a stand, on, and into one). The marks have to give her the time for it; `cinema.py` sees to that
when a recording makes a cue longer or shorter, and `quest_test --check DIR` names every walk that is hurried.

The two doors (`src/house_doors.h`) are shut until she is dressed for the town. The flags `study_shut` and `front_shut` keep one shut after that; the
front door opens again, and stays open, when she comes back to it.

## Dialogue acting in Home

Add beats to a talk to direct the listener. Each line uses the same clock
as `cut`. Number lines from one, then give the arrival time in milliseconds
and the pose. A pose holds into the next line. List up to 256 beats in
strict line and time order.

```ini
beat = 1 0 distant
beat = 1 1800 distant
beat = 1 2240 glance
beat = 1 2890 attend
beat = 1 4120 engage
beat = 2 950 consider
beat = 2 1860 amused
beat = 2 2830 rest
```

Additional directions include `dismiss`, `doubt`, `grin`, `read`, `stung`
and `irked`. Repeat the
current pose before a new beat to delay the reaction. Eyes lead the brow,
then the neck and shoulders catch up. Standing gestures retain their
original animation clock. At the seat of the `[stage]`, `appointment`, `hill_call` and
`weighing_up` use the seated performance instead. A player-relative camera
there follows the neck displacement, keeping a close shot stable through
a change of posture. The optical axis still allows small head rotations.
The draw overrides leave movement and collision with the game.

### Acting with a conversation partner

A talk with an NPC can set `performance = hire_callum`. The first line then
uses two MOT entries called `hire_callum.1`, one for rig 0 and one for the
NPC's rig. The two tracks must have matching lengths. Both sample the
line clock at 30 Hz and hold the last frame. Start the next track in
the same stance. The actor pauses their route for the conversation.
A skip and a normal exit both release the resident's pose.

Use `reaction = 2 930 doubt` for the partner's expression on line two.
Use the same names and timing rules as `beat`. The two lists are independent,
so the listener can react before speaking. Only the speaker's line plays
through the mouth animation. Keep these directions in the base script
when localized versions share the recording.

### Mouth animation

The HD face pass follows the voice playing for the current speaker.
A dubbed WAV can have a phoneme table beside it, e.g. `line.wav.lip`.
Generate it from the English recording and the words actually spoken,
independently of the subtitle language. Install PocketSphinx 5.0.4 in
the Python environment and put FFmpeg on PATH for the baking step.

```sh
python -B -I laras_home/lip_sync.py line.wav "Keep the cheque." --word "cheque=CH EH K"
```

Write out numbers. Supply missing pronunciations with repeatable
`--word` options. The game checks the WAV checksum and timing. Rebuild
the table after editing a take. Without valid timing the game estimates
mouth movement from the voice samples. Music, ambient loops and streamed
tracks do not drive it. For single-take dubs a silent introduction of
at least 600 ms delays the caption until the first phone if 1.4 seconds
of reading time remain.

The player uses the existing HD head joints. For an NPC with a rigid
face, add a `mouth` entry to its `[npc]` section and use `dub` in the
talk or a `voice` on the NPC. The innkeeper uses the following values.

```ini
mouth = 10620 14 -248 64 15
```

The fields specify the HD draw's index count, head joint, lip centre Y
and Z in model space, and lip half-width. X is centred on the head.
Calibrate these per model. The effect checks the speaker's position
as well as the draw and joint. Unconfigured NPCs keep their usual face.
This requires Home motion and the supported HD draw path.

## Quest dialogue in the player's own words

A `[memory]` topic belongs to a particular NPC and level. It reads the same
conditions as the scripted talks. The player's question cannot set a flag,
give or take anything, play a talk or make a `seen` condition true. The
resident's ordinary memories can fade independently of this dialogue.

```ini
[memory dressing_key]
npc = winston
type = collect
match = key|dressing room|wardrobe
phase = complete
when = dressed
say = You have changed, Madam. The key is still yours to keep.
phase = carrying
when = has key1, !dressed
say = You have the key, Madam.
detail = The dressing room is off the library, on the east side, Madam.
aside = Do dry the key before you put it away.
phase = missing
when = !has key1, !dressed
say = I believe you had the key when you went swimming, Madam.
```

Choose a type for the subject. Use `collect` for an item, `prepare` for
several requirements, `meeting` for a conversation or appointment and
`task` for other objectives. All types use explicit `when` conditions.
List the most specific topic first, with the most advanced phase first.
The first matching topic with an active phase wins. A completed objective
can take priority over a key Lara still carries.

Each phase needs a unique ID, a non-empty `when` and a `say` line. Use
`detail` for a reason or a hint. The optional `aside` illustrates the voice. With AI on, the companion
writes the entire reply from required facts and the speaker's background.
A failed check falls back to the current scripted line. Keep each line within 92 UTF-16 units. Use up to three
topics per resident and 32 phases per topic. IDs contain lowercase ASCII
letters, digits and underscores. The topic ID limit is 39 characters,
the phase ID limit is 23. Separate case-insensitive English or Korean
search phrases with `|` and keep the entire `match` value within 135 units.

In a language file repeat the topic ID and use the same phase IDs to target
the translated lines. Translate `match` too. Conditions, type and speaker
always come from the main file.

```ini
[memory dressing_key]
match = 열쇠|옷방|탈의실
phase = carrying
say = 열쇠는 찾으셨군요, 아가씨.
detail = 서재 동쪽 벽에 있는 문입니다, 아가씨. 그 열쇠로 열리지요.
aside = 열쇠도 수영은 충분히 했을 겁니다.
```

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
| `src/quest_ui.cpp` | The overlay: two layered windows (top: letterbox bar and notes; bottom: bar, speech, keys, lists) in the mod's look (`SCREEN.md`). |
| `src/gate.cpp` | The input gate (`GATE_DIALOGUE`): it holds the game's input back during a talk and passes the Action presses to the talk (`input_gate_take_shut`). |

Other mods can read and set flags with `quest_flag` / `quest_set_flag` (`common.h`).

A `[car]` with `stalled = yes` has broken down: it blinks, nobody can drive it, and the flag `car_ID` holds while it stands there, so that its
driver does not wait beside nothing. `do = car ID tries` (the starter, in vain), `starts`, `goes` (it pulls out and is traffic from then on).
Example: `olive`, the first errand on the way to town. The drivers of the traffic's own breakdowns say a line or two when E is pressed beside
them (`src/roadside.inl`).
