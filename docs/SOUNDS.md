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

[space town]
rooms = 102-104 119-172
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

[bed town]
track = 3:73
file = wind.wav
where = town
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

Use `rooms = 98 99 119-172` (numbers and inclusive ranges) and/or `area = x0 z0 x1 z1`. Areas include their edges. Either selector can match.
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
| `start` | `resume` (default) resumes a silent bed where it stopped; `begin` restarts after it has faded completely out. |

Outdoor beds remain audible indoors at 18% gain with a low-pass filter: beds of `outdoors`, and beds of the
outdoor space the camera was last in (before any, the `where = outdoors` fallback space). So a town's bed, not
the countryside's, is heard muffled inside a town house. If another word in `where` already matches the indoor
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
[bed westborough_drive]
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
| market, city | Walking or driving in Westborough |
| a37, fields | A37 corridor or fast country driving |
| coast | Cove and waterfront |
| cheque | Video call at the inn |
| rain | Wet night in town |
| escape, chase | Recent combat, gunshot or contested theft, escalating with driving speed |
| pass | Mountain and cave approach |

Ordinary changes settle for two seconds. Scenes take priority immediately. Test logs list selected cues and mixer start masks in cue order from bit 1 through bit 12.
