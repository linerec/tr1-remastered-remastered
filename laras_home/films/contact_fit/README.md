# Contact fitting for the study

This optional offline step stages a variant of the original telephone film. It consumes a matched local TRR build, including the player's existing motion bank and study models. Keep the source build and the generated overlay separate. The moves come from TRR's own motion bank (GYM.MOT) and its own takes, the book is TRR's own model; from the game's files only the lengths of Lara's bones are read. An accepted overlay goes out with the films' archive like every other clip: compared with all motions of the three games before.

## Bake

From this directory, run the script with a Python environment containing NumPy, SciPy, Pillow and the dependencies already used by the Home film tools.

    python -I bake.py PATH_TO_UNMODIFIED_TRR_1 NEW_OUTPUT
    python -I bake.py PATH_TO_UNMODIFIED_TRR_1 NEW_OUTPUT --carpet FOOTSTEPS_BANK RECORDING_MANIFEST

Use the second command only with a matched recording bank and its manifest. It verifies each PCM segment against the manifest before mixing two landings and ten steps. The first command omits this optional layer.

The input needs the original telephone film, open_book and clips_lara FMDs, GYM.PDP and GYM.MOT. The output directory must not already exist. The script writes a staging tree in NEW_OUTPUT/trial and two NumPy traces outside that tree. It does not install files or change game settings. Only use the overlay with a matching DLL. A regular build of the original cut remains possible. Keep both versions until the new performance has been reviewed.

## Reuse and review

* The root path uses film metres, Y up. The body bank uses 434 units per metre and Y down. The reference hand is the bare left hand of the Home outfit.
* The walk samples the existing entrance, cycle and stop using the integrated pace profile. Set individual timing, swing, sway, knee height and anticipation in Gait. Refit each actor and route separately. The study profile is only for the walk to the phone.
* A fit_ take owns spine and head turns. The regular body contact guard stays on. For a new prop solve contacts after smoothing and check against the packed pose, including the rounded world origin.
* The grip cue book_edge is specific to this book and left wrist orientation. It starts 190 ms before full pressure. The finger shader runs only on the matching hand mesh. The short and long film variants use the same take.
* For the moving book, the held board follows the packed wrist, the free board and five groups of pages turn about the spine, and the closed volume lands on a damped support. The solve runs at 240 Hz and is stored at 30 Hz. The earlier on_face support remains a live simulation. This is a constrained performance on a fixed seat, not a general interactive book.
* The bake checks the actual binary clips, cue counts, contact centres and stance intervals. A pressure centre is a proxy. Review the thumb from the page side, the outside fingers from the spine and the release from above. Check the full-speed edit separately. Film playback and deployment use the existing project procedures.

The numerics target this version of the rig. Use an unmodified input and a fresh output for each revision. Never rebake from an installed overlay.