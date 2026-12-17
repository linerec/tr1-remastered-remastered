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

`soma77.json` lists the joints of Kimodo's SOMA skeleton (names, parents, places), from Kimodo.
