# Home cinematics

Edit `laras_home/opening.reel` and `laras_home/opening.cast.json`. Each talk replaces a named slot in the English and Korean Home quests. Story conditions and actions remain in the quests. Generated audio, model weights, Blender projects, fitted hands, approval records and built levels stay local.

## Prove uncertain work first

Mark a difficult contact, prop or change of performance with `proof name_v1` after the shot header. Make the smallest possible test. For example, rehearse one hand from above, in profile and from the reverse while the other hand keeps its approved pose. For dialogue include the cue, the reply and the next thought. Get the player's decision before extending the scene. Give a changed fitting a new revision. Approvals belong to one named fitting, independent of other fittings in the shot.

```powershell
python -B -I laras_home\cinema.py OUT --plan
python -B -I laras_home\test_cinema.py
```

The plan writes only `proofs.json`. The production pass checks a private JSON dictionary of proof names and decisions before invoking a worker. Only the literal value `approved` clears that proof. A silent rehearsal uses the first command without `--plan`. It needs no game data. To test an isolated fitting, use only a staging copy of the matching quest and changed pieces. Close the game, back up changed files, check their hashes and put the originals back after closing the test. Capture through the DLL test channel. While in a talk, `town frame 10 10754; wait 5; shotui PATH` holds a frame. `town resume` restarts that line. `town wrap` advances story actions and is unnecessary for a single fitting.

## Shot grammar

- `talk id` and `shot number guide_ms body face [clear|rain|video] [sound]` start a shot. A body is mandatory even for silent listening. Neither actor uses the gameplay rest pose as a performance. Use `poise` for weight transfer or give the actor a task. Both marks are required for welcomes, handshakes and guidance.
- `path fraction x z yaw > ...` and `peer ...` specify floor marks in blocks and degrees, starting at zero. Blocking is checked against the floor and room. `cam fraction space lens eyeX eyeY eyeZ lookX lookY lookZ > ...` uses world blocks for horizontal world coordinates, engine units for vertical height and local offsets. Each second endpoint contains six coordinates. Space may be world, player, partner or pair.
- `beat fraction expression` controls a change of expression. `lead ms` delays the first line. A shot without speech keeps its full guide duration. `say speaker|delivery|English|Korean` queues a performance. `gesture name` and `finish body sound` apply from the following line.
- Optional `sync .80 3 .704` ties 80% of the shot to 70.4% of spoken line three, counting from one. The compiler stretches camera and expression timing on either side of that point. Floor paths keep their original clock. Shot 27 uses the onset of the name from the approved recording. If that line changes, measure the new onset against the full line duration including its pause and adjust the last number. The score follows the same point.
- Use `video` throughout a laptop call, including the reverse angles. Use `unfold` to release a hand from the chin as the torso leans in. Keep the last expression and lens position when continuing the same move in the next shot.
- Optional `clearance .49` sets the minimum distance between the two floor marks in blocks. The compiler checks the whole path between keys. This checks the actors’ centres, so still check elbows, props and furniture in the shot. Walking phase and inn footfalls follow distance travelled across dialogue boundaries.
- A cast file describes a continuing scene, objectives and personal delivery. Keep a shared scene name through camera changes and linked talks. The recording session preserves the initial voice anchor, the preceding performance of that person, their cue and the following line. Reset at a genuine break. Rehearse a thought across the cut in one take when possible. The acoustic report flags jumps in pitch, spectral balance or pace for listening. A flag is never an instruction to flatten a voice.

## Reusing a performance

Keep the actor's stable direction and voice identity in `laras_home/cinema_actors.json`. A reel's cast file can override the direction and adds objectives for that scene. The actor's `voice` enters the recording key. Assign a new version on a recast so a cached WAV cannot silently revert the performance. The recording worker reads the voice ID, approved reference, timbre and line delivery in its queue. Store reference audio, synthesis tokens and audition decisions locally. Check a new delivery against the preceding and following lines. Keep the approved takes unless the change calls for another recording.

Each rehearsal or complete build writes an indexed JSON record under `OUT/templates`. The record covers every shot, camera, mark, expression, actor, script line, duration, score cue, proof name and available acoustic measurements. A content hash identifies the revision. Identical builds reuse it. The latest revision is in `latest.txt`. Keep the matching staged media and review frames with production revisions. A record stores filenames and instructions, not the media.

```powershell
python -B -I laras_home/cinema_library.py OUT
python -B -I laras_home/cinema_library.py OUT --shot 36 --say "Is that normal?|늘 저래요?" --say "On Tuesdays.|화요일마다요." --out aside.reel
```

This writes an editable shot block. Put it under the desired talk with a unique slate. Use `--revision ID` to retrieve a previous edit. The camera and path are for the original set. Recheck sight lines and clearance after relocating. Borrowing leaves the approval dictionary untouched. Use a new proof revision for changed contact or a new vocal performance requiring an audition.

`play larson.snub` selects the host's body clip and an expression sequence for every line, including the listener's turns. The compiler checks speaker order and body. Each line ends at its `end` fraction of the clip. Each face key is local to that line. Match the timing of the hand, laugh and recovery to the new turns. The dialogue clock drives both sides of the greeting and walking takes precedence on moving marks.

| Template | What to watch |
| --- | --- |
| `larson.welcome` | Let the waistcoat lead. The name carries across the room without a new vocal register. |
| `larson.snub` | Leave the hand offered through the boast. Show the brow lift, the refusal, then the cover laugh. |
| `larson.escort` | Let the sales pitch stay sincere through the guest's question. |
| `larson.correction` | Give the drip time to land before the one-word correction. |
| `larson.demonstrate` | Indicate the equipment, look over the shoulder, hear the interruption. |
| `larson.dodge` | Track the cheque, recoil, glance towards the laptop, recover. |
| `larson.bargain` | Ask for an answer, start to object, lose the words. |
| `larson.aside` | Follow the departing guest before turning to the barman. |

After a correction, update the shared performance for repeatable acting changes and the reel for set-specific framing. Rebuild and compare the same timestamps. Save a regression test for any repeatable failure. The first use of a different rig needs its own fitted joints, face profile and native clip binding.

## The Copper Kettle

The three scenes with Larson play in a cafe of Kingsmere, on the corner of Kingsway and Ringway. The room belongs to the city (`laras_home/city/places_cafe.py`); `laras_home/stages.json` has what the scenes need of it: where its floor plan lies in the level, the walls, the furniture and the marks.

A talk with the line `stage kettle` right under `talk id` gives its `path`, `peer` and `cam ... world` in metres of that room: x along the front as seen from the street, z out of the front, y up from the floor, yaw 0 looking out, 90 along x. `cinema.py` writes them into the quest in blocks and units of the level. If the house moves, change `stages.json`, the `[stage]` in `home.quest` and run `cinema.py OUT --write-source`.

```powershell
python -B laras_home/stage_plan.py OUT --shots 18,19,32
```

This draws every slate from above and lists what can be proved on paper: an eye outside the free room or behind something, a face that is not seen, an actor who walks through a wall, a table or the other. It knows nothing of light, hair or the fit of a hand. `test_cinema.py` runs the same check.

The seated mark is (-6.5, -3.25), the tabletop is 380 units and the seat's top 226 units above the floor. The laptop, the telephone, the envelope and the cheque are drawn by `home_props.h`, measured from the seat. Keep the cheque grip relative to the seated actor. Check shots 18, 19 and 32 in motion, plus the video insert in 21 and both cheque angles in 23.

## Local build

Run `cinema_props.model(destination)` and `cinema_grips.bake_grips(items,destination)` through Blender MCP in a fresh background project. The second input comes from the player's local ITEM directory. Keep the resulting SET and GRP together. The GRP2 file stores displacements of the original bare hands and a line in hand coordinates for the pen. The fitting pass checks every left-hand triangle against the full barrel and clip before export. The renderer uses the drawn wrist palette to transform the line and slides the nib along it to meet the page. No source TRM changes.

For close-ups, call `scene,hand,pen = cinema_grips.build_study(items,destination,props,depth=34.)` with the SET path as `props`. The scene pairs the actual pen triangles and the local left hand. The thumb, index and middle finger each have a vertex group. Edit the Writing shape key, keeping UV seam copies together. Save the scene locally and call `cinema_grips.write_study(hand,items,destination)` in object mode. This rechecks hand intersections and the pen clearance before updating only the left variant. Review both sides in the game before approving a new proof.

```powershell
python -B -I laras_home\cinema.py OUT --level BASE --props ASSETS\GYM.SET --takes TAKES --align --music --complete --decisions LOCAL.json
```

BASE is the read-only matched 199-room CAB2 Home folder containing DATA. The staging pass updates PHD, PDP, MOT and DRV together. `--worker adapter.py --python PYTHON` calls a local recording adapter with the queue path and takes directory. It must supply 44.1 kHz PCM16 WAVs named by the requested keys. Keep original audition takes. Direction changes invalidate a take, and the session report lets the editor check its neighbours. `--libs DIR` adds an isolated PocketSphinx installation. `--write-source` explicitly refreshes silent quest slots without exporting the local voices.

Check cuts.json, session.json, the active cinema.sound entries and both languages. Install only reviewed files, together with the tested DLL, while closed. Run the repository build with `powershell -ExecutionPolicy Bypass -File build.ps1 -Test` and run the Python checks above. Keep the studio, test settings and all player data outside version control.
