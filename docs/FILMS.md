# Films

The films of the mod are not recordings. The game draws them while they play, from one text file each.
Change a line, save it, and the running film goes on with it.

| Where | What |
|---|---|
| `1\trr_films\NAME.film` | the script: shots, lens, people, words, sounds, light |
| `1\trr_films\sets\NAME\` | a place of its own (built by `laras_home/films/sets/NAME.py`) |
| `1\trr_films\models\NAME.fmd` | a model that moves (`laras_home/films/models/NAME.py`) |
| `1\trr_films\models\NAME.ppl`, `clips_*.fmd` | motions for people, for Lara and for the game's own models |
| `1\trr_films\pictures\NAME.bc7` | pictures that several sets and models share. Only in the shipped folder (`laras_home/films/share.py`); sets and models as the builders write them hold all of theirs, and both kinds are read |
| `1\trr_films\sounds\` | sounds and music; `sounds.txt` says which go round and how loud they are |
| `trr.ini`, `[films]` | what the player chose in the menu, page Films |

What stands in `[films]` for a film: `NAME` which film is shown there (0 ours, 1 the game's own, 2 neither), `NAME.version` the version chosen in
the menu, `NAME.seen=1` once it has been shown to its end in play, `NAME.turn` which of its turns comes next. The menu plays a film that has been
seen, or one with `NAME.open=1`, or any with `open=1`. A film the menu plays leaves nothing behind but its turn: no flag of the quests, no `seen`.
`first` and `again` have nothing to do with all this. They say whether she has been at that place in this life, and only the stages know that; the
menu always asks for the first form unless a version is chosen.

## A script

    film before_caves
    title The Mountain | 산
    cast lara lara outfit expedition
    cast guide game 3 PUNK1 when companion callum

    set home
    origin 237.124 50.728 -14.157 0
    air game

    shot 1 8000
      when first
      path lara 0 15.3 21.5 180 > 1 15.0 10.9 184
      cam 0 world 1.6 15.5 2.1 6.4 15.3 -2.4 20.5 > 15.1 1.5 3.4 15.0 1.05 11
      caption 1200 5200 The hill behind the house. | 저택 뒷산

- One statement a line, `#` begins a comment, words for the player stand as `English | Korean`.
- Metres: x to the east, y up, z to the north. Degrees: 0 looks north, 90 east.
- Marks of the lens, of people and of faces lie at a fraction of the shot, 0 to 1. Sounds, effects and moves begin at a millisecond.
- A version that is chosen in the menu makes its conditions true; if it says neither `first` nor `again`, it means `first`. Conditions are joined by `&`; a word left over is an error.
- Two shots with the same number are variants: the first whose `when` holds is played. `if ... else ... end` does the same for lines.
- `say WHO|HOW|English|Korean` is spoken; `think WHO|HOW|English|Korean` is heard, and no mouth moves: near, dry, lower, its words dimmer.
- `face lara 0 attend > .6 grin` is her expression, `look lara WHO/lens/x y z [at MS]` turns her eyes first, then her head, a little of her chest; `look lara ahead` lets go. Townspeople (`person`) look, too: `look WHO ...`; figures of the games (`game`) and models of our own (`own`) do not, and the log says so. `eyes_shut` closes her lids. In a set: a look at 0 is there with the first picture, a later one takes 0.8 s; seen close (a long lens, or from near) her face does half of what it does from afar; she blinks by herself; `face lara still` leaves a shot without expression, look and blinking.
- `hide lara.braid` and `hide lara.pack` take off her braid (live level) and her rucksack with its straps (in a set; in the live level the bag alone).
- A shot with spoken lines grows with the recording; its number of milliseconds is the least.

## What it may ask

`first`, `again`, `companion NAME`, `season NAME`, `hour 5..9`, `rain`, `snow`, `fog`, `clear`, `night`, `outfit NUMBER`, `finished CHAPTER`,
`flag NAME`, `lang ko`, `version NAME`, `chance 30`, `turn N of M`. Joined by `&`, turned round by `!`.

## Places

- `set NAME`: a place of its own. While it is shown the game stands still, and whole pictures are drawn in its stead.
- `set home`: the live level. Lara is the game's own Lara, and the hour, the weather and the season are what they are just then.
- Any other set: Lara comes out of the player's own files, with her braid. It hangs from the first picture of a shot on, swings, lies on her, on the ground she stands or lies on (the height of her path), and floats below the `sea` of the air. It blows only where the shot's `air` says a `wind`. `hide lara.braid [at MS]` takes it away, `show` brings it back. What is not hers (a chair, a wall) it does not feel.
- `set kingsmere`: the town.

All sets of a film are loaded before its first picture, at most five of them.

## The lens

`cam FRACTION SPACE LENS eye look > eye look`: 1 is the game's own angle, 2 twice as near. SPACE is `world` or somebody's name, and then the metres
count from his feet and turn with him. `fly` goes through many places on one curve. `focus 2.4 > 1.9 .35`, `hand .1`, `shake`, `ease no`.
`grade`, `expose`, `fade`, `dissolve` make the picture.

## Water

`air sea HEIGHT waves W deep RRGGBB murky N` lays level water to the horizon; what stands at it is mirrored. `air mirror near`, for one shot: somebody stands in still
water close to the lens, and her face is to be seen in it. Not where something leans out of the water towards the lens.

## Lamps

`light NAME at X Y Z [to X Y Z] reach METRES power P [> P] colour RRGGBB [flicker F] [from MS] [for MS]`, or `on WHO.part`. In a set it falls on everything.
At home it falls on the level and on Lara; with the word `things` at the end also on the models the film brings with it.

## Effects

`fx NAME AT LENGTH at X Y Z [to X Y Z] [size] [strength] [spread] [colour] [seed]`, or `fx NAME always ...`. In the live level they take their light
from the picture round the place they come from.

| Name | What | `size` |
|---|---|---|
| `kick` | snow or dust from a blow or a foot; `to` gives it a way; `always on WHO.foot_l`: at each step of that foot | 1: a foot in snow |
| `crumble` | stones from an edge, a little dust with them | metres of the edge, west to east; or `to` its other end |
| `eyes` | a pair that throws back the light, opens and blinks; `spread`: metres between them | 1: a wolf |
| `muzzle` | a shot; `on WHO.hand_r`: the pistol in that hand. Lights what is round it | 1: a pistol |
| `dust` `smoke` `steam` `breath` `spindrift` `fire` `torch` `sparks` `embers` `shards` `splash` `ripples` `glow` `magic` `jet` `arrows` `haze` `wash` `flash` `blast` | | metres |

`hold lara right pistol` (or `uzi`, `magnum`, `shotgun`, `flare`; `left`; `none`) gives the live Lara the game's own hands with it. `hold WHO right THING level at MS`: the thing stays upright whatever the hand does (cups, flasks, lamps). `rest 700` before a `say`: so many ms of silence.
A shot of the live level without `path lara` is one without her.
`air game lies .05`: the fresh snow of the weather is at most 5 cm deep while the film plays, the least that one of its shots names, for all of it;
what lies on the ground would drown in a hard winter. Afterwards it is as deep as before.
`furrow AT LENGTH WIDTH X Z > X Z ...`: what is dragged there leaves its track in the live level's snow; the places are evenly apart in time.
`hide lara.braid` and `hide lara.pack` leave out her braid and her rucksack for a shot: under a hood and a cape they would come through.

## Trying it

In the test channel (`trr_test.ini`), at Home:

| Line | What happens |
|---|---|
| `film watch NAME [TURN]` | plays it |
| `film shoot NAME DIR 30 [TURN]` | writes every picture into DIR, each exactly 1/30 s on; `laras_home/films/mix.py` makes an mp4 of them, with the sounds |
| `film key AT MS` | holds the skip key |
| `film way DIR` | when the next film is over: a picture every 100 ms of what follows, for eight seconds |
| `film auto 1` | films that come by themselves may come in a test, too |

Without the game: `tools/filmview.cpp` draws stills and small films with the same renderer. `test/film_test.cpp` reads every film we ship and says
what it does not understand; so does the log (`film: NAME: line 12: ...`).

## Code

| File | What |
|---|---|
| `src/film.h` | the language: reading, conditions, where everybody and the lens are at a moment. No game in it |
| `src/film_play.*` | plays them, in a level or in sets; answers the game when a film is due |
| `src/film_live.inl` | Lara in the live level: place, walk, moves, face, clothes |
| `src/film_braid.h` | Lara's braid in a set (in the live level it is the game's own): a chain in steps of a thirtieth of a second, the same for whoever asks and whenever; test/film_braid_test.cpp |
| `src/film_face.h` | her face: expressions, lips, lids, eyes; the same in the live level and in a set |
| `src/film_stage.*` | sets, air, people, lamps |
| `src/film_gl.*`, `film_shaders.h` | models, dust and fire, the finish of the picture |
| `src/film_shoot.*` | a film picture by picture |
| `src/film_loop.*`, `film_hook.h` | the game's own loop round a film, and the places where one is due |
| `src/film_words.*`, `film_sound.*` | words over the picture; sounds |
