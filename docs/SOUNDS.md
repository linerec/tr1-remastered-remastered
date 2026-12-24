# Sounds and acoustic spaces

Put UTF-8 `.sound` files and their WAV files in `trr_sounds` beside the proxy DLL, alongside `trr_quests`.
A sound can also be one of the games' own music or ambience tracks, read from the player's install (`track`).
Files are read in filename order. Edits, additions and deletions are checked once a second while playing;
decoding happens on a worker. A reload fades the old bank out before the new one fades in. Large files can
take longer to decode. Errors in `trr.log` use `sound: filename:line: message`. An invalid section is skipped;
an unreadable or missing file is skipped, leaving the other variants (or a bed's fallback) usable.

```ini
[level]
level = 0

[space church]
rooms = 98 99
reverb = hall 3

[space cave]
rooms = 105
reverb = echo 2

[space heights]
rooms = 90 91 107 111-118
reverb = off

[space outside]
where = outdoors
reverb = off

[bed country]
track = 3:120
file = wind.wav
where = outside
volume = 100
fade = 3000
bus = music
start = resume

[bed heights]
track = 2:29
file = wind.wav
where = heights
volume = 60
bus = music

[bed sea]
file = sea.wav
where = outdoors
near = 167 84
range = 12 45
volume = 55
fade = 2000

[bed organ]
file = organ.wav
where = church
bus = music
volume = 35
fade = 2000
start = begin

[sound bell]
file = bell.wav
at = 112.5 82.5 -9000
range = 8 140
volume = 90
bus = sfx
```

Sections following `[level]` belong to its `level` (0 is Lara's Home; default 0). IDs are case sensitive.
IDs must be unique within their level: spaces have their own namespace; beds and one-shots share one.
`;` and `#` start comments. Keys and keywords are lowercase. Each file starts again at level 0.

## Spaces

The listener is the camera, while quest `outdoors` / `indoors` uses Lara's room. Sky rooms are outdoors.
A room without sky also counts as outdoors when at least a fifth of its non-wall floor sectors open upward
into outdoor rooms; this propagates through stacked rooms. Classification is taken once at level start,
including save loads and restarts. Door movements and room flips do not reclassify it during play.

A space with a reverb whose `rooms` all lie under the open sky in this level is ignored, with a line in the log: it belongs to a house that is gone.

Use `rooms = 98 99 111-118` (numbers and inclusive ranges) and/or `area = x0 z0 x1 z1`. Areas include their edges. Either selector can match.
Optional `height = y0 y1` restricts both selectors. X and Z are floor tiles (1024 world units); heights
are world units, increasing downwards. The first matching explicit space wins. `where = outdoors` is a
fallback for unclaimed outdoor rooms. The selected camera space and indoor/outdoor state must remain
stable for 300 ms before changing, to avoid flutter at doorways.

`reverb = off` disables reverb. Other choices take an integer amount from 0 to 4:
`room`, `small`, `studio`, `large`, `hall`, `echo`. These are the engine's Room, Studio A, Studio B,
Studio C, Hall and Space Echo presets. Unclaimed indoor rooms use the engine's Studio B and its original
amount. The engine's effects receive this reverb; custom WAVs are mixed afterwards, so bake any desired
bell or organ reverberation into the recording.

## Beds

A bed loops while its place is audible. Several beds can overlap: wind continues under the sea.

| Key | Meaning / default |
| --- | --- |
| `file` | WAV filename in the same directory; no paths. |
| `track` | `game:number`, one of the games' own tracks: `3:73` is `3\TRACKS\73.OGG` in the game folder (game 1..3, number 0..999). For the installed TR1 opening mixes, use `1:CAFE:EN` (also DE, FR, JA or RU), `1:SNOW` or `1:SNOW:JA`. The files stay in TRACKS. |
| `where` | `outdoors`, `indoors`, `everywhere`, or a space ID. Several words mean any of them. Default `everywhere`. |
| `volume` | 0..100 percent, default 100. |
| `fade` | Fade in/out in milliseconds, 0..60000; default 2000. A minimum 10 ms ramp prevents clicks. |
| `near` | Optional X Z in blocks; distance is horizontal for beds. Beds retain their stereo image. |
| `range` | Full volume inside the first distance, silent beyond the second; smooth falloff between. Default `8 140`. |
| `bus` | `sfx` (default) or `music`; follows that game volume setting. |
| `stand_in` | `yes`: silent where Home has a sound of its own (Kingsmere and the country, below); heard in an install or a level without it. Default `no`. |
| `start` | `resume` (default) resumes a silent bed where it stopped; `begin` restarts after it has faded completely out. |

Outdoor beds remain audible indoors at 18% gain with a low-pass filter: beds of `outdoors`, and beds of the
outdoor space the camera was last in (before any, the `where = outdoors` fallback space). So the mountain's wind, not
the countryside's, is heard muffled inside a cave up there. If another word in `where` already matches the indoor
place, it plays normally there. This is a simple wall-muffling rule, not portal tracing;
it can be heard throughout an interior. Use `near` / `range` to localize exterior sources. Space-only beds,
such as the organ, fade completely out when the camera leaves that space.

Loops get a 10 ms overlap at their seam (at most a quarter of a very short clip). This slightly shortens
the loop period. Still author clean loop points for best results. Place fades use a sine equal-power curve;
volume, pan and filter changes are also ramped per sample.

## One-shots

`[sound id]` uses `file`, `track`, `volume`, `bus` and `range` as above. Repeat `file` to provide random
variants; with two or more usable files the last chosen variant is never immediately repeated. Beds use the
first usable file (`file` and `track` lines in their order): list a track first and a WAV after it as the
fallback for an install without that track. A bed on a fallback is noted in `trr.log`. A quest action `do = sound bell` or an NPC `voice = bell` starts the one-shot. The C++ interface
is `sound::play(id)` and `sound::stop(id)` in `sound.h`. One voice per ID is kept; retriggering fades the
previous voice out and restarts it. `stop` fades out over 100 ms.

Use `follow = hill02` in a second `[sound]` to start and stop it with
`hill02`. Set `bus = music` on this second sound for an independently
adjustable score. Both start commands reach the mixer in the same update.
Each clip runs to its own end. A stop on the lead fades both, including when
the player advances a dubbed line early. Subtitle timing follows the lead.
A follower takes one file and cannot be started separately. Its target must
be a regular one-shot at the same level, using the exact ID.

A dialogue WAV on the effects bus may have a matching `filename.wav.lip`
next to it. Generate one per variant after the final audio edit. The
[dialogue guide](QUESTS.md#mouth-animation) covers English phoneme
alignment, silent introductions and per-model mouth settings.

Optional `at = x z y` places the source in the world (X/Z blocks, Y world units). Its distance and pan follow
the camera throughout playback. Distance gently removes high frequencies. Positioned one-shots are treated
as exterior sources when the listener is indoors: 35% gain and a low-pass filter. This also affects a
positioned source inside a building, so use an unpositioned sound for indoor speech or music. Without `at`,
the source keeps its stereo image and has no wall attenuation or distance falloff.

## WAVs, game tracks, limits and settings

WAVs must be PCM 16-bit or Microsoft IMA ADPCM (format `0x11`), mono or stereo, 22050 or 44100 Hz.
IMA uses complete blocks with four-byte channel groups; a `fact` chunk can trim the decoded last block.
22.05 kHz is linearly interpolated to the host's 44.1 kHz output. Other encodings and rates are rejected.

`track` files are Ogg Vorbis, mono or stereo (the remaster's tracks are 44.1 kHz stereo). They are never
copied: the mod reads them from the player's install, two folders above `trr_sounds`. A level load keeps the
compressed file in memory and decodes only its first 4096 frames; the rest is decoded while it plays
(stb_vorbis, `src/stb_vorbis.c`, public domain or MIT), a few milliseconds of one core per second of sound.
Any file whose first bytes are `OggS` is read as Ogg Vorbis, so `file = x.ogg` works too.

Limits are 1 MiB per script, 256 sound sections across the scripts, 64 MiB per file and decoded clip,
and 256 MiB per level bank (decoded samples plus compressed tracks). Several levels may be declared, but only the current level's
WAVs are decoded. Avoid huge banks if you need reloads to finish within two seconds.

In `trr.ini`:

```ini
[sound]
enabled=1
default_on=1
volume=100
reverb=home
```

`enabled=0` installs no sound hooks. `default_on=0` starts the feature switched off. `volume` scales beds
only (percent), in addition to each bed's volume and its game bus setting. `reverb=home` applies space
rules only to levels having spaces in loaded `.sound` files; `all` also removes outdoor reverb in every
TR1 level; `off` leaves the original reverb behavior while custom sounds still work. Switching off restores
Studio B at the next game tick; leaving the level restores it at the level loop's return.

While somebody speaks (a take with lip timing, or a long one during a dialogue) beds and engines step back by 7 to 8 dB and Kingsmere by 9.
Loud things on top of each other are rounded towards the top (above 25000 of 32767) instead of cut. Decoders of Ogg files are
opened by the loader, not by the thread that mixes; that thread takes no lock, allocates nothing and frees nothing.

The custom mix fades to silence when ticks stop for 250 ms (inventory, pause, menus or loading), and fades
back in over 100 ms. It also stops at level exit, in title demos, and outside TR1. Underwater custom sounds
are low-passed and reduced to 45%. The host's final buffer is saturated after adding the custom sounds;
keep levels modest to leave headroom alongside the game's effects and music.

## Diagnostics and listening checks

At startup expect `sound: reverb call +0x2A15A hooked` and `sound: waveOutWrite import hooked`.
The pre-flight harness has no waveOut import, so it reports `import absent; acoustics only`.
A mismatched reverb call or level-loop prologue is refused without altering those bytes.

At each level start expect `sound: level N classified: ...` followed by `sound: level N loaded: ...`.
On the first audio buffers, expect `sound: waveOut format verified: PCM16 stereo 44100 Hz` if the open
was observed, or `inferred: two alternating 11760-byte buffers ...` if the host opened before the DLL.
The latter is a conservative buffer-shape check, not proof of the sample format. An observed unsupported
format is never mixed. Edits produce another `loaded` line, and bad assets report their file and line.
At level exit expect `sound: level ended; beds stopped, reverb type 3 restored`.

Live listening still needs the game: walk house -> outdoors -> church -> cave -> coast -> town -> mountain
and back, swing
the camera through a doorway, play a bell while turning and moving away, change both game volume sliders,
enter water, pause/open inventory, return to the title and switch to TR2/TR3. Confirm dry outdoor game
effects, distinct church/cave acoustics, wind under the sea, muffling indoors, smooth transitions and no
custom sounds outside active TR1 play. Try editing a WAV and a space while playing and check the reload log.

## Adaptive music in Lara's Home

An optional music bed can use one `score` value instead of `where` or `near`. The mixer follows the in-game music slider and lowers these tracks under dialogue. Original cinematic music stays available when the replacement is absent. Keep ambient wind and rain as ordinary beds.

```ini
[level]
level = 0
[bed city_drive]
file = drive.ogg
score = city
volume = 32
fade = 2500
start = resume
```

Install the definition and the referenced Ogg Vorbis recordings side by side in `1/trr_sounds`. Each cue may appear once. Use `begin` for a scene or escape and `resume` to continue a travel track after an interruption.

| Cue | Trigger |
| --- | --- |
| manor | House and estate |
| phone | Study call from shot 4 |
| market, city | On foot round Kingsmere's market cross; driving in the town |
| a37, fields | Driving on the A37 beyond the bridge; fast country driving |
| coast | Cove and waterfront |
| cheque | Video call in the cafe |
| rain | Wet night in town |
| escape, chase | Recent combat, gunshot or contested theft, escalating with driving speed |
| pass | Mountain and cave approach |

Ordinary changes settle for two seconds. Scenes take priority immediately. Test logs list selected cues and mixer start masks in cue order from bit 1 through bit 12.

The player's car radio fades Home score cues out over 120 ms and back in over 450 ms on switch-off or exit.
The cue continues to advance while muted. A street radio does not trigger this fade. Ambience on the music bus,
voices and vehicle sounds keep their own levels.

## Kingsmere and the country

Kingsmere and the country between it and Lara's gate share a separate mixer.

| Part | What it is |
| --- | --- |
| `trr_city\city.snd` | The bank: some 400 sounds made by code alone, `laras_home/city/sounds.py` (`run.py sounds OUT\city.snd`). |
| `trr_city\footsteps.snd` | Optional single-step recordings loaded alongside the main bank. |
| the sound map | Sections `SNDH SNDN SNDB SNDE SNDP` of `city.trc`, `laras_home/city/soundmap.py`: how loud each bed is where, how closed and how hard every place is, and the points: bells, pubs, buoys, masts, doors, gutters. |
| `src/city_sound.cpp` | The director. Once a step it knows the hour, the weekday, the season, the weather and the wind, and orders up to 48 voices. `src/city_mix.cpp` plays them: two ears, walls and air, echoes off what stands round, wind, a limiter. |
| `src/city_sound_land.inl` | The same director's part for the country. `DATA\GYM.LND` (`src/country_floor.h`) tells what lies where and how high: from that follow the places of larks, hedge and wood birds, the brook, the breakers, the wind in leaves, twigs and barley, and which hill stands between one and the sea. Houses, flocks and fields are named in `settle()`. Hours, seasons and weather are in `field_live()`. |

`[sound] city = 0..100` in `trr.ini` is its loudness (default 100); the game's sound slider applies too. `kingsmere.sound` in
`trr_sounds` keeps the engine's reverb out of the city.

Lara's steps are the director's everywhere at Home: `footing()` in `city_sound.cpp` asks the city's ground, GYM.LND, or whoever called
`citysound::sole()`; `sole_of()` in `city_ears.cpp` knows the house and its grounds (GYM.SRF). She is barefoot in the gym's outfit only.

### Optional footstep recordings

With the game closed, place `footsteps.snd` beside `city.snd`. Restart to reload. Remove just the optional file
to restore the base recordings and sound effects. The worker checks the whole pack before publishing it.
A missing pack is silent in the log. A rejected pack logs `city: ignoring footstep pack` and leaves the base bank intact.

Use the `TRCSND01` layout in `laras_home/city/sound_kit.py`. Each take should contain one contact, including
the decay of the sole on the surface. Use mono PCM16, 8 to 48 kHz, 16 frames through one second per take,
no loops or cycle data, zero group flags, and unique group names beginning with `step_` or `bare_`.
The same optional pack can contain four short car sounds. The player and traffic use `car_latch` when opening,
`car_cabin` when boarding, `car_outside` when leaving or when a passing car shuts its door. Street ambience
uses `car_door`. The existing vehicle cues remain the fallback when the city mixer cannot play a recording.
Limits are 8 MiB on disk, 4,194,304 frames total, 32 groups and 512 takes. Match the loudness target below.
Keep the source, creator, license and edit boundaries of each take with the pack.

A matching name replaces only that group. The additional names recognised by `footing()` and `tread()` are

| Group | Use when present | Without the group |
| --- | --- | --- |
| `step_asphalt` | Paved road | Stone |
| `step_earth` | Dry earth and paths | Gravel |
| `step_run_hard`, `step_run_grass` | Running in shoes on paving or grass | Ordinary step on that material |
| `step_tile` | Indoor tile with shoes | Stone |
| `bare_wood` | Barefoot on floorboards | Skin and board layers |

### Levels and new sounds

How loud things are: a voice about -20 dB (K-weighted), her steps -30 to -33, a street at noon -30, a market -30, her own car -26 to -29,
a field in the wind -33, a passage -39, a quiet night -48 to -53. Keep new sounds within that. `citywalk ... table=FILE` measures any scene.

To add a sound: write a function with `@sound('name', variants, level=.., near=.., reach=..)` in `sound_short.py` (happens
once) or `sound_long.py` (goes on), add the name to `EVERY_SOUND` in `city_sound.cpp`, and either give a kind of point a
line in `HABITS` (which hour, how often, how loud) and put such points on the map in `soundmap.py`, or start it with
`citysound::play("name", place)`. `run.py sounds x name sheet=a.png wav=FOLDER` makes one alone, with its spectrogram.
All sounds are brought to one loudness (-23 dB, K-weighted, the loudest eighth of a second or a whole loop); `level` is
what the source is above that at `near` metres.

With `from=OLD.snd` only the sounds named are made and the rest is taken from an old bank, with the levels of today.

`tools/citywalk.cpp` walks through the city and the country for the ears alone and writes a WAV. In the game the test channel's log has a line
`city: sound ...` every five seconds with the director's time, the voices and the level of each bus, and a file `trr_rec.txt`
with a number of seconds beside the DLL makes it write what goes to the loudspeakers to `trr_rec.wav`.
