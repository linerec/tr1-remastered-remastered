# Gestures made with Kimodo

The clips in this folder (`wave`, `chat`, `cheer`, `present`, `shrug`, `think`, `facepalm`) were generated with NVIDIA
Kimodo (https://github.com/nv-tlabs/kimodo, code: Apache-2.0) and its model `kimodo-soma-rp` (SOMA-RP v1.2, NVIDIA Open
Model License). `generate.py` holds the sentences and the settings; six takes were made of each and one was picked by
eye. Every `.json` says which take it is and which part of it was kept. `../motion.py` brings them to the game's people
and to Lara.

The text encoder was LLM2Vec (McGill-NLP) with Meta Llama 3 8B Instruct (Llama 3 Community License). It only turned the
sentences into vectors: the clips are turns of joints and hold neither weights nor text of Llama.

The 18 performances in `daily.json` were made locally with the same model,
text encoder and generator, in two batches of six takes per prompt. Each
entry records its sentence, duration, batch seed and zero-based take number.
The first batch runs from `bench` to `dust`, the second from `stroll` to
`seaside`. To recreate the inputs, set `TRR_MOTION_JOB` to a separate
directory for each batch. Its `motion.json` holds a `clips` object mapping
each name to `[seconds, prompt]` in seed order. Run `generate.py encode`
and `generate.py make` in Kimodo's environment. From the builder directory
run `python -B -I daily_motion.py import JOB1 JOB2` to reduce the selected
takes to pelvis movement, chest and head turns, arm vectors and the walking
cycle's ankle positions at 15 Hz. Only the local bake uses game model data.

The 12 takes in `errands.json` were generated locally with the same Kimodo
setup, in two more batches of six candidates per prompt. The first batch
covers the sale and conversation, the second covers short contact movements.
Use the recorded prompts, duration and seeds in order, with the same two
generation steps above. Run
`python -B -I errand_motion.py import MARKET_JOB CONTACT_JOB` from the
builder directory. The local bake blends the takes, fits the feet and
solves the reaches against the game rigs.

`lara_walk.json` is Lara's walk in the scenes: three takes of `kimodo-soma-rp` out of eighty, made as above, the loop from
"A woman walks forward gracefully and unhurried, with an elegant upright posture, small steps placed almost on one line
and relaxed arms swinging slightly close to the body." (seed 13000, take 3), the stop from the same words (seed 13201, take 2),
the start from "A female ballet dancer walks forward calmly with light graceful steps, a straight back and relaxed arms."
(seed 13230, take 1), both with a line for the hips that the captured start and stop of a woman in the Rocketbox animations
gave (MIT). The push through a double door is from the first words again (seed 13302, take 4), with the palms given where the
leaves are for half a second. They were chosen by numbers, brought onto the
fifteen pieces, closed, and the soles planted; how far hips and shoulders swing, and how arms, back and head are carried, is
limited to what her captured walks measure. No key was set by hand. `cinema_motion.py` reads it, `src/lara_walk.h` moves her.

`soma77.json` lists the joints of Kimodo's SOMA skeleton (names, parents, places), from Kimodo.

The people of Kingsmere are made from the Microsoft Rocketbox avatars and move by its captured animations (MIT; the
text that goes with them is `laras_home/city/ROCKETBOX-LICENSE.txt`). Where the pack has no clip they move by takes of
`kimodo-soma-rp`, generated as above; `laras_home/city/people_motion.py` holds the sentences and the takes chosen. Only
the joints of `skin_standard.npz` of the Kimodo repository (Apache-2.0, as it states for its code base) are read, to
bring those takes to the pack's skeleton.

## crowd.json
Lara among people: a hand on somebody's arm or back, walking and running, both hands parting a crowd, sideways between two, a stagger. Takes of
NVIDIA Kimodo (as above) from sentences for a plain walk, a plain run and a small step back; no word says what is new in them. That was given as
places: the line of the hips and which way they look, where the feet come down in step with the player's pace, and a palm where somebody's arm is,
for half a second or a fifth of one. The clips begin and end in our own walk (lara_walk.json) and a run of the same kind (seed 9720, take 0), and the
arm that touches nobody swings as in these. The left hand is the right one in the mirror. No key was set by hand, none is out of a game.

## cycle_mount.json
Lara gets on her bicycle, from the right and from the left (off again is the same backwards): takes of NVIDIA Kimodo (as above) from a sentence
that says so, given as places: the bar for her hands, the foot that stands, the other one behind the saddle, and the pose she rides in at the end.

## bail.json
Lara throws herself out of a moving car, rolls over the shoulder and gets up (the other side is its mirror image), and the same fall from her
feet when a car knocks her down: two takes of NVIDIA Kimodo (as above) from a sentence that says so. They are played a third faster than made,
turned to the car's way, kept above the ground, and end as the takes end; into the stance of the player's own game the program goes over by itself.

## stance.json
How five of the townspeople stand while they talk or point (stance.py): pelvis, chest, head and weight at one quiet moment each of five takes of
NVIDIA Kimodo (as above), from sentences for people who stand, listen or chat. The take and the frame stand beside each.
