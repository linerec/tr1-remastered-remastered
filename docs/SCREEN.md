# What the mod writes over the game

One look, one place for each kind of thing, and the key that is in the player's hand. Everything here is drawn by a few
files; nothing else opens a window, paints words into the picture or chooses a font.

| File | What it does |
|---|---|
| `src/look.h`, `look.cpp` | Colours, sizes, fonts, plates, key caps, lines of text with keys in them. GDI+, into any picture. |
| `src/hud.h`, `hud.cpp` | Where others hand in what they have to say: speech, keys, notes, a job's clock, a list. Any thread. |
| `src/keys.h`, `keys.cpp` | What a key is called now, whether it is held, the buttons and sticks of a pad. |
| `src/quest_ui.cpp` | Draws all of it into two layered windows, each only as large as what it shows. |
| `src/menu_draw.cpp` | The pages of the menu, in the same look; the title's start screen has the title's own. |
| `src/menu_words.cpp`, `tools/menu_words.txt` | The menus' words in short English and Korean. |
| `tools/uiview.cpp` | Draws every scene of `tools/uiview_scenes.inl` over pictures of the game: look at a change without the game. |
| `test/hud_test.cpp` | On every one of those scenes, seven sizes from 960 x 540 to 3840 x 2160, two languages, keys and pad: no plate on another, none on the minimap or on what she reads, none beyond the margin. |

## The design

Measures are of a picture 1080 lines high; it is scaled, and stands in the middle of a wider one.

- **Nothing a player has to read is smaller than 24.** Speech 34, prompts and rows 29, headings 34 to 40, hints 24. At 4K
  that is 48 pixels and more: to be read from a sofa.
- **Fonts**: Segoe UI, its Semibold for names; Malgun Gothic for Korean. A language file may name another (`docs/QUESTS.md`).
- **Colours**: ground `101B24` (83 % for a panel, 72 % under words), paper `F5F0E0`, soft `B4C0C6`, faint `75838C`, gold `F0C86E`,
  mint `63E1CC`, red `E8795C`. Gold is what is chosen and who speaks. Mint is the way and the companion. Red is loss, and the
  heading of the cheats.
- **A plate** has round corners and nothing else: no frame, no shadow, no lines. A gold line along its top says: this has your
  keys now.
- **Quiet**: nothing slides, blinks or types itself out but the lines of a quest's talk. Speech keeps its foot where it is
  whatever else comes and goes.

## The places

| What | Where |
|---|---|
| Speech: a quest, a talk, the telephone, a room, the radio, the street | in the middle, its foot on line 938; one speaker at a time, in that order |
| The keys: what the action key does, or the keys of the panel that is open | one line under it, line 992; never two. In a scene it stands in the black bar |
| A list to choose from: answers, the garage, settings | at the right, over the line where speech begins, so that Lara and whoever stands before her are seen |
| Voices overheard | at the left, over the minimap |
| A job's clock, then notes | at the top |
| Her loss; the skip bar | at the top, left and right |
| The menu | at the left; the game stands beside it and shows every change |
| Something to read: a sheet she holds up, a letter, a near look at a thing, a television | from line 26 to line 862; words and keys share the strip under it |

**Reading.** Nothing ever stands on what is to be read. Whoever draws a sheet asks `hud::sheet(w, h, its own width, its height)` for its
place; whoever moves the camera close says `hud::reading(0)` every frame and frames the thing by `hud::kNearUp` and `hud::kNearOut` (the
rooms do that by themselves for every view within two metres, `rooms_camera`; a `Thing` that says `exact()` is left alone). Meanwhile words
and keys are smaller, wider and lower, in one plate; a clock or a watch stands beside the sheet; a quest's note and what the mod itself
has to tell wait until she has done; and the minimap is away. `hud::away()` alone, said every frame, sends only the minimap away: her eyes
are elsewhere, at a telephone, a table, a film. What a room or a machine says and its keys are always on one plate.

**A film** has the whole picture (`hud::film()`, said every frame): nothing of the hud is drawn, and `src/film_words.cpp` draws the film's own
words into the finished picture. What is said stands in the lower black bar, at the size of all talk, without a plate and without a name;
where the window is too wide for a bar it stands on a plate where all talk ends. A place and a year stand in the same bar at the left, just
as high, behind a short upright gold line; without a bar, and in the first seconds of play after a film, on a plate at the lower left. Never
on the bare picture: over snow nobody can read it. When both come at once and would meet, what is said goes one row lower. Any key shows at the top right which one leaves the film; it wants to be held as long
as in a scene, and the gold line fills. A film with `skip once` ends at the first press and shows nothing.

Who has the action key when several could is not decided here but in `src/action_key.h`.

## How to put something there

Say it every tick or frame; what is not said again for a third of a second is gone.

```cpp
hud::say(hud::Room, {L"", L"\"Small mug, big mug?\"", -1, 0});             // who, words, how far spoken (0..1, or -1), colour
hud::keys_for(hud::Room, {{L"{use}", L"Order a pot of tea, 80 pence"}});
hud::note(L"Tape put away: side A", age);                                  // five seconds of its age
hud::tell(L"Not enough memory: ...");                                      // the mod itself to the player, called once: eight seconds
hud::Panel p; ... hud::panel(&p);                                          // a list; nullptr shuts it
```

Long words are shown in pieces of two lines as they are spoken. A price at the end of an answer (", 80 pence") gets a column.

## Keys

The game keeps its bindings, the device touched last and what is held in its interface table (`game_tr1.h`, `IFACE_BINDINGS`,
`IFACE_PAD_SCHEME`, `IFACE_KEYS_DOWN`). `keys::cap(keys::Use)` therefore says Ctrl with the Classic keys, E with the Modern
ones, whatever the player has made of it, and Y, a triangle or X on a pad.

In every text a word in braces is a key: `{use} {back} {jump} {walk} {look} {up} {down} {left} {right} {updown} {leftright}
{around} {enter} {space} {map} {wheel} {menu} {garage} {pager} {station} {horn} {click}`. Any other word in braces is drawn as it stands.

A pad (`[menu] pad=0` switches these off):

| Button | On foot | In a car | Menu | Map |
|---|---|---|---|---|
| right shoulder | tap: map; held: weapon wheel, right stick points | the same | | next goal |
| left shoulder | the pager, when a message waits | the garage in a bay, else the radio | | |
| Back held, cross up | map | the same | | |
| Back held, cross down | the TRR menu | the same | closes it | |
| Back held, cross right | | the lamps | | |
| Back held alone, Classic bindings only | weapon wheel, right stick points | the same | | |
| left stick pressed | | horn | | light or dark plan |
| cross, A, B, X, Y | the game's; the cross chooses in a list | | choose, do, back, recommended | move, mark, close, clear, to Lara |
| triggers | the game's | | | zoom |

The right shoulder is the mod's only while the game's own bindings leave it free (in Classic it is walk).
What the game itself does with a pad beyond its bindings (read in it on 23 December 2026, `IFACE_BACK_ALONE` in `game_tr1.h`), and what
the mod therefore leaves alone: both sticks pressed are photo mode; Back let go is the inventory, unless something was pressed with
it; Back with A, B, X, Y, a shoulder or a trigger is a weapon's key; the left stick let go is the quick load and the right one the
quick save wherever nothing is bound to them (in Classic the right one). Only the cross is free together with Back: there the mod has
its own, in both schemes, and `keys::taken()` then does what the game does after its own chords, so that no inventory opens. While a menu, the
wheel or the map holds the game, `keys::pump()` has the exe read the pads, for only its own loop does so.

## The words

Korean as a Korean writer would put it: short, plain, a little dry; no translated English. The menus' texts stay in the
sources in English and are looked up in `tools/menu_words.txt`: `=` the source's text, `e` a shorter English, `k` Korean, `#` a number.
`python -B tools/menu_words.py` makes `src/menu_words.inl` and names every text of the menus that has no Korean yet.

## To look at a change

```
uiview 3840 2160 ko keys OUT_FOLDER day.png night.png         every scene, Korean, keyboard; also xbox, ps, switch
menu_test   with TRR_MENU_PNG=<folder>                         every page of the menu, both languages
wheel_test  with TRR_WHEEL_BMP=<folder>                        the wheel
```

In a test window of the game: `shotui FILE` has all of it in the picture, an open menu too; `menu open, down 2, enter, shot FILE, close`;
`veh garage open|up|down|do|shut`; `map open, wait 500, shot FILE, close`.
