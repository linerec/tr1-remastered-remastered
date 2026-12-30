# Stages that touch

Where the story walks on, the last hall of one stage and the first of the next are the same hall in both level files, to
the sector and mostly to the vertex. `src/stages.h` holds these joins (a turn in quarters, a shift in sectors and clicks,
from the earlier stage's frame into the later one's); `src/stages.cpp` lets Lara walk through them.

Setting: `[stages] enabled=1` in `trr.ini` (on by default). With 0 nothing is hooked into the flow and every level ends
as in the game. The game's own flow also stays in challenge mode, in New Game+ (its statistics page asks for a save, the
only one beside the crystals), in demos, when she is dead, when the level is ended elsewhere (the game's own cheat, the
editor's reload), and at every end without a join. All addresses are RVAs in `tomb1_orig.dll`.

## The pass

Only where the next stage is not in memory (`resident=0`, or it could not be loaded beside this one).

1. The end trigger sets 0x126284; the next control phase (0x8CF0) returns 1. The hook round it (`stage_hooks()`,
   called by `control_hook` in `wheel.cpp`) sees flag, level and join, and copies what goes along: item, LARA_INFO,
   camera block, the camera angles in the input block, both views the picture is blended between, braid, holsters.
2. From here to the first tick of the next stage the interface slots that silence samples and music are empty, the
   ambience track is only started when its number differs, and iface+0x6BC (the game's film mode) is 1: the loader
   0x97900 then shows no picture, no fade and does not wait.
3. The level runner (0x17180) returns `level | 0x140`. `level()` in `home_flow.inl` asks `stages::next_stage()`, which
   writes what the statistics screen 0x189E0 and its caller 0x17760 would have written (done bit, statistics into the
   start record, kills, achievements, the next record) and gives the next number; the runner starts it.
4. Before the first control phase of the new level `put_her()` turns and moves everything into the new frame. Pointers
   into the old level are not copied: the 15 mesh pointers and the frames of both arms go over as "mesh i of object n",
   target and burning are cleared, her path node stays the new level's. Her animations have the same numbers and bytes
   in all 15 stages. If there is no floor where she would stand, she keeps the level's own start.

## Resident stages

`src/stage_images.*`. What a loaded stage is, apart from the graphics card, is `.data` of `tomb1_orig.dll` (0x105000 to
0x4FBB98, 4 MiB) and its part of the level pool. The pool is ours (512 MiB, `level_pool_patch`): 256 MiB for Home and
eight pieces of 32 MiB, so nothing in a stage ever moves. `load()` lets the game's own loader (0x40F70) run for another
level beside the live one, with the interface slots for pictures, sound and music empty, and puts everything back.
`take()` changes over: `.data` out, `.data` in, the names of the stage's three texture arrays in the exe, the wide
textures' list. `peek()` / `unpeek()` do the same for a look. `k_run` lists the spans that belong to the run (save
block, inventory rings, options, sound, timers) and stay.

At the first tick of a level, before its first picture, `load_neighbours()` brings in the whole chain it belongs to, removes the doors only one of
two stages has in their hall, and turns the end trigger into nothing (action 15). From then on `walk_check()` looks each
tick whether she stands on `Join::on` or `Join::back`; `walk()` closes the ledger as above, changes over and puts her
down exactly, with the last tick's place and joints, because the picture is blended between two ticks. Items of a stage
laid aside stand still. Doors, pickups, enemies and flipped rooms are as she left them, because they were never
unloaded.

A stage loaded from its beginning has things that wait for Lara's first steps in it: triggers under her starting place that
open the doors ahead or set up flooded rooms. She changes over beyond them, so `first_steps()` does them right after
loading (no cameras, no music). The anti-pads in the last hall that shut the door behind her do nothing any more, or there
would be no way back; and if she comes to a stage through its end without ever having been there, its last doors are open.
A shut door is a wall without floor data in the engine: the sector as it was lies in the door until it opens. So
`each_trigger()` reads the doors too, or an end trigger under a locked door comes back with the key (Khamoon). And a stage
out of a save block gets no ticks while it lies aside: `open_doors()` opens the floor under its open doors, as a tick would.

The first time she comes into a stage on foot she is well (1000), as at every new level of the game; when she has been
there she is as she is.

The mod's own things by level (lattice, air, relief maps, water map) are a `StageLook` (`src/stage_looks.inl`), made ahead for
every stage beside, from the files alone, and exchanged when she changes over:

- `starting()` asks for them before the film and the loading picture (`rock_want_stages`, the nearest first, three threads);
  `load_neighbours()` waits behind the loading picture for those next door, 1.5 s at most (`rock_await_stages`). A player who
  turns round at once stands at some doors after 3 ticks (Caves) or 17 (Vilcabamba, Lost Valley, the Sanctuary).
- Without them she is not let over and the other stage is not drawn. Who comes too early goes over by herself as soon as they
  are ready (`g_waits`); until 23 December she stood at an invisible wall until she took a run-up.
- The relief maps come afterwards, one stage at a time, wherever that stage is by then (`relief_poll`): most of Home's time
  goes into them.
- While she plays at most 8 MB go to the card in one picture (`kPortion`); Home's relief maps at once held one up for 149 ms.

Home lies beside every stage of Peru, loaded behind the loading picture: laid beside in play it would hold her up for half a
second, and without it who begins in Vilcabamba finds no way home. Its light and air are made only when she is in Caves.

The air (fog, exposure, snow)
is that of the stage that draws the hall while she is in it (`stages::air_level`) and goes over to the next one's in about
four seconds once she leaves it (`air_follow`). Lattice and air are built with the neighbour's rooms and face corners up to
12 sectors round the hall (`src/stage_near.inl`), so both stages work out the same mist, light and snow there; on the edge
where one stage's hall ends and the other goes on, shape and snow are zero, or displaced faces would leave gaps. What is made
from noise by place (mist, flakes) and the map of footprints lie in the places of the chain's first stage (`to_base`).
Values the programs get once a frame are set again when the stage changes within it (`g_look_epoch`).

## One hall

`src/stage_view.cpp`. The hall is in both files, what lies behind its ends only in one. While the hall's room is in the
live stage's draw list, the other stage is peeked, given the same view in its own frame and drawn from its hall room,
without a second clear. The hall itself is drawn once, from the earlier stage (`by_to`: from the later one): when both
are in memory the later one's triangles on the common sectors, and the walls that close either end, are taken out of the
index buffers on the card. Lights and light cubes of the two hall rooms are made the same, so she is lit the same. The
game gathers sprites and draws them at the end of a frame: they are flushed (0x5DB80) before each change of stage, or they
come out white. The puffs round her end when she leaves a stage; they would hang there.

## A cut

Palace Midas ends in a shaft she drops into, the Cistern in a flooded one, and at both the game has a fixed camera look on
as she leaves its picture. There the stages change with a cut (`Join::cut`): neither is drawn from the other, and the camera
is set up anew behind her as at a level's start (`camera_anew`). The Cistern's shaft and tunnel are the same place in the
Tomb of Tihocan, so she swims on; into the Cistern she comes standing where it begins (`Join::begins`), as in the game, since
the fall down the whole shaft would hurt her. Both are one way: a drop, and a shaft that floods behind her.

Not joined, although the places are the same: Natla's Mines and Atlantis, Atlantis and the Great Pyramid. A cut scene and a
film lie between, and they are the story.

## The gate

Home and Caves have no hall in common (`src/stage_gate.cpp`). An empty sky room of Home (95) becomes the floor of Caves'
first cave, a quarter turned and laid against the west end of the mountain's tunnel (105): sectors, slopes, doors, no
faces; Caves draws it. Built in memory from the player's own files at every start; if this Home has another tunnel
nothing is changed. The wall that closed the tunnel becomes the rock round the cave's mouth, its edges fitted to the outline
of the cave's mesh there; Home's open land stays out of the cave.

At home she has no guns; what she carried is kept in `Run::kit`. She keeps on what she wears both ways, except that she
does not go out in her gym clothes. Home's quests go on where they were (`quest_leaves_home`), its people and cars start
from their places as after a restart, because the modules that move them bind their items anew (`home_items_back`). While
she is away Home stands still.

## One life

`Run` and the save blocks by level (`src/stage_saves.cpp`) are one life: which stages she has been in, what she did in them,
what she has. It goes on when a stage ends the game's own way too (Qualopec to the Folly): `next_stage()` lays every stage
she has been in by as a block (`lay_by`), and `starting()` gives the runner the option it is to start:

| what is asked for | what starts |
|---|---|
| a stage she has not been in | the game's own start |
| one she has been in (after a statistics page, or by the story's door in Home) | option 0x19 with its block: as she left it, she at its beginning (`k_begin`), with what she has now |
| the stage she has just died in | option 0x19 with the block made when she came into it (`note_entry`): the other stages stay as they are, so nothing she found since is lost or lies there twice; she is well. A stage she did not come into on foot starts the game's way |
| a saved game | its block, and the file beside it |
| Home | what its last file knows (below) |
| a new game | nothing: a new life |

The block that is loaded is older than the run: records and counters are put back at the first moment of the level
(`level_begins`, the hook on 0x174C0 that sound.cpp uses too).

## Journeys

`src/stage_journey.inl`. Greece, Egypt and the island have no hall in common with Home; she goes there from Kingsmere's quays.
The windows there, what they say and when they sell are quests (`kingsmere.quest`): `do = journey greece | egypt | island | cat | hive`, and
`do = journey home` where a country begins, by way of `quest::journeys()`. A journey ends the level like an end trigger and
`next_stage()` names the level that starts. The first time that is the game's own start with its own film of the journey
(LIFT, VISION, CANYON); later the stage as she left it, behind its own loading picture. The way home is there for who has been
at Home in this life (`journeys().home`), by ship or on foot through Peru; a game from the menu does not see it. She steps off
where she left, or at the country's quay (`k_countries`) if she never left from there, and arrives well.

It is an addition: the menu, the statistics, films and cut scenes of the story are as they were. `[stages] home_first=1`
(on) brings her home after Qualopec (down the hill, to Winston at the gate: `k_hill`) and after Tihocan (by ship) instead of straight on.

Behind the credits of the Great Pyramid and of the Temple of the Cat she comes home too, if she has been there in this life:
`next_stage()` keeps what she did and has, `after_the_end()` stands in the place of the title (0x43C60, `proxy.cpp`). The game's
last page leaves New Game+ in the save block; a start of Home clears it, or Home would stand alone.

Natla's Mines, Return to Egypt and the Atlantean Stronghold begin with an empty bag (0x3C0A0). What she had is put by
(`put_by`, a block of its own in the files) and is hers again at home; bullets and medipacks are the larger number of the two.

What Home's story knew when she went (`quest_home_state`) lies in the save's file too. A game without it that comes home from
the mountain finds the gate open: else she would stand behind it.

## Saving

A slot of the game holds one stage. The hook on iface+0xD8 writes the snapshots of the other stages she has been in
beside it: `%LOCALAPPDATA%\TRR\Stages\slot_NN.trs` (`src/stage_saves.cpp`; a test writes to `%TEMP%`). A loaded save
finds its file by the block's contents and number; a slot without one starts its neighbours from their beginning. The
game's own file is not touched.

Home has no slot. `home.trs` in the same folder is written on a thread whenever she comes home, and read when Home starts:
after quitting, dying there or a crash the stages are as they were at her last homecoming. The file of another life is
kept once as `home.1.trs`. Each save of Home's own journal has its stages beside it (`<id>.stages` in the journal's folder,
two calls in `home_resume.inl`); one from before that loads as it did, with the stages from their beginning. In a test Home
remembers nothing unless `[test] stages_home=1`.

`test/stage_every.inl` does something of every kind in each of the fifteen stages (a block pushed, doors open for a minute,
creatures woken and killed, a pickup, a secret), saves and loads there, goes next door, saves and loads there, and comes back:
`every`. `hunted`: a creature at her heels in each hall. `chain`: the statistics of stages walked through against the game's
own way. `dash`: how soon she can stand at each door, and what happens there when the other stage's look is late. `modes`: New Game+ and the challenge mode. `demo`: the title's demos. `ub`: the journeys to Unfinished Business. `end`: behind the credits. `kept`: her guns over stages that begin with an empty bag. `shell`: a film's loop. `films`: which film is due where, the first time and later. `books`: every record, counter and achievement
of a chain, byte by byte against the game's own ends; Home's exercises; a finished stage left again; a secret and a death. `guarded`: a game under test
earns the player no achievement and writes none of his files (`src/test_guard.h`). What the
game's own save forgets without any stage beside it (`alone` lists it) is left out of the comparison. Large areas of the box
become memory only when they are touched; it takes about 300 MB.

## Films

`src/film_hook.h` lists every place where an old film is due and asks there for one of ours: `film::player()`. If nobody shows
anything the old film plays, as ever; when she comes to a country again only one of ours would play. The first game's films all go
through `stages::film()` (proxy.cpp, home_flow.inl). The two before the Great Wall play once in a life (`SEEN_WALL` in `Run::seen`):
each is asked for by itself in `films_before_two()`, while Home is live, and this game plays the old one if ours says no (`film_of_two()`: the
file lies in the other game's folder, which goes by one variable of the program). A film whose set is Home itself (`set home`) has only begun
when it answers yes and runs on in the ticks after: the next film and the visit wait while `filmplay::live()`, and `walk_check()` rests.

`src/film_loop.h` is the shell of a film of ours, what the game's own loop (0x73A60) does round its pictures: window, keys, test channel,
Steam, frame limit, and everything left behind as the old films leave it. `film watch SNOW` in the test channel shows one from Home.
`stage menu 1` (or 0) does from the running Home what New Game (or Lara's Home) does in the menu, films and all; every step is in the log
with its milliseconds (`stages::from_the_menu`, `stages::menu_step`). Nothing is saved.

The mountain's gate: Home's story said "enter `peru_door`: chapter caves", which ENDED Home there each time. With Caves beside Home
(`on_foot()`) that line does nothing and she walks through the passage. The first time in a life a film of ours may begin on the
forecourt (`film_at_the_gate()`); behind it she stands in the passage, still at Home. No old film plays there. The town hall, the
gate and a new game know of one another (`SEEN_PROLOGUE`): `Due::seen` says that she has had it whole. The gate's is shown once in a
life (`SEEN_GATE`), also to who turned back in the passage.

In the house's own clothes (outfit 2) she does not go into the mountain. Where no film dresses her she changes as she steps on to the
forecourt (`change_for_the_mountain()`): `quest_blink()`, a quarter of a second of black that ends by itself, the sound `change_clothes`,
and she runs on. Every other outfit is the player's choice and stays. Coming home she keeps the expedition's clothes on.

## The other game

`src/stage_two.inl`: a stage of Tomb Raider II in the middle of a tick of the live TR1 stage, and back to where she stands.
The tower's door in Home's copy of the wall is such a gate (`to_the_wall`, asked by the quest action `chapter wall`); with
`[stages] great_wall=0` the exe changes over to the other game instead, without a way back. She goes in the expedition's
clothes, never in those of the house. When she has finished the stage, `Run::finished` has bit 24 (`wall_done` in a quest) and
the book of the regions its page (`do = record wall`).

`run()` of `tomb2.dll` is called with its title replaced (0x75060): it sets itself up as ever, then loads the stage (0x6D9E0) and
plays it (0x25840). The first game waits. How that can be (`tomb123.exe` read):

- The exe owns the window, the GL context, the mixer thread, the texture arrays and the shaders; the three DLLs are loaded at
  the start and each has only the one table of functions the exe hands to `run()`. One of them is on because the exe calls it,
  not because it holds anything: exe+0xF0438 says which (the table's +0x18). A second variable, exe+0x41F1C4, is the game last
  set (+0x20): files are looked for in its folder, and the exe goes on with it when `run()` ends. Both are put back.
- The two share what the table hands out: the level's memory (+0x28), the buffer of the samples (+0x38), three texture arrays
  (exe+0xC94E950, 1 to 3) and the variables from +0x340 on. With its own memory, samples and arrays TR2 leaves TR1's stages
  as they are, to the byte; a voice of the mixer points into its buffer, so nothing is loaded twice.
- While it is on, TR1 has no Lara and the title's level number: the parts that know only the first game stand aside (quests,
  the town, the editor). The modules that serve both games work there by way of `src/engine.cpp`, which puts their hooks into
  `tomb2.dll`: camera, aiming, dash, wheel, map, thrower, lamp, and the picture of `rock.cpp`. The prompt line does too
  (`quest_prompt`, `other_game()`).

What goes with her (`kit_over`, `kit_back`): the start records of the two games have one layout for bullets, medipacks and the
four guns both know. Her outfit goes along as the player's choice (+0xA90), or TR2's loader dresses her for the stage; its list
holds the first game's outfits too, the training clothes among them. The first time the Wall adds what it gives a new game (shotgun, a medipack of each, flares). M16, grenades,
harpoon, flares, keys and finds stay there. She is well the first time, afterwards as she is.

Coming back: at the place where she came to her feet (`k_feet`) she is asked, "Back home"; then the stage is kept as she left
it, TR2's own save block (0x67F00, 0x6800 bytes) among the blocks of this life, in Home's file and in the saves. Finishing the
stage leads home too, and it begins anew the next time. Dying starts it again as she came into it; its passport's way out leads
home as she was when she went. A save in its passport would be a save
of Tomb Raider II, which knows nothing of Home: during a visit it is refused (`save_refused()`), and the prompt says why.

Round each level TR2 plays a sequence (0xFA970, a list of int16 for each level, played by 0x26D90): films, music, what all its secrets
are worth, the level, its last scene, "complete". The gate plays those lines by the game's own code, without the films (above):
`before_level()` with what the runner 0x25580 adds, `behind_level()` with the mark in the book of levels (+0xAAC) and the
statistics page 0x25AE0, which writes the record, asks for the achievements and has the options written.

The first picture came 172 ms after the press the first time and 140 ms the second (640 x 360, the files in memory already).
Not known yet: the sound, and what a player with other settings sees.

## The book of the regions

`src/region_book.h`, `regions.trb` beside `home.trs`: how long a whole country took her, how many of its secrets she found, the best
of both and how often she has done it. It belongs to no save and no life. A quest writes in it when she is home again
(`do = record peru | greece | egypt | island`) and shows the one line that comes back. A region with a level that has no time
(she was put past it) is not entered.

## Test channel

`stage journey greece | egypt | island | home` goes there without its film, `stage finished N` lets the story have come past
stage N, `stage end` ends the live one as its last trigger does, `stage wall` goes through
the tower's door as on a second visit, `stage two N SECONDS [PICTURES]` looks into Tomb Raider II; with -SECONDS she finishes the stage.


`stage goto N` starts level N without films, `stage state` logs Lara, `stage kit HP` gives all guns and that much
health, `stage gun N` the weapon she draws next, `stage record N` logs what the game keeps of level N, `stage save` and
`stage load` make and load the engine's snapshot in a buffer of our own (never the player's file). In a test the done
bits are not written to the player's file.

## The box

`test/stage_box.h`, `test/stage_walk_test.cpp`: `tomb1_orig.dll` in a test process, with these sources over it and nothing else
of the mod; no exe, window, card or sound, the installed levels only read, everything it writes beside the test program. The
engine runs on a fiber through its own level runner; the draw phase is a switch back to the test. She walks (a way over the
engine's own floor), takes things, dies, saves and loads by the engine itself, and stages are compared item by item and sector
by sector. With `card` the rooms' meshes are kept in memory, so what `stage_view.cpp` takes out can be checked. It takes half a
minute: `stage_walk_test tomb1_orig.dll "...\1" [cross|first|save|death|keys|counts|restarts|home|ways|storm|ends|begins|memory|card] [jN] [-v]`.
What it cannot show: the picture, sound, the other mods.
