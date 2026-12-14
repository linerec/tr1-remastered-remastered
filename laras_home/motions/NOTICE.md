# Gestures made with Kimodo

The clips in this folder (`wave`, `chat`, `cheer`, `present`, `shrug`, `think`, `facepalm`) were generated with NVIDIA
Kimodo (https://github.com/nv-tlabs/kimodo, code: Apache-2.0) and its model `kimodo-soma-rp` (SOMA-RP v1.2, NVIDIA Open
Model License). `generate.py` holds the sentences and the settings; six takes were made of each and one was picked by
eye. Every `.json` says which take it is and which part of it was kept. `../motion.py` brings them to the game's people
and to Lara.

The text encoder was LLM2Vec (McGill-NLP) with Meta Llama 3 8B Instruct (Llama 3 Community License). It only turned the
sentences into vectors: the clips are turns of joints and hold neither weights nor text of Llama.

`soma77.json` lists the joints of Kimodo's SOMA skeleton (names, parents, places), from Kimodo.
