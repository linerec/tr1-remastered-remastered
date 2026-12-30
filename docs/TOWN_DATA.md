# Rebuilding the town

Run from the tree root. The ordered list is `laras_home/city/town.json`.
It starts at the complete m17e folder, runs 16 fits and supplies seven files
to reproduce m21a. The earlier history records separate runs and unknown joins.
Only the steps between start and target are executable.

## Set up

Use the project interpreter. In the example, replace the two paths and save
the JSON as `town.local.json` in the tree root. Git ignores it.

    {
      "root": "/path/to/shared/work",
      "python_sh": "/path/to/onecity/py.sh"
    }

The root contains the relative sources in `extras`, `job_closed_b/heavy.sh`
and `job_joy/chunk2.py` with its helpers. Git Bash must be on PATH.
Use the production Python environment with NumPy, SciPy, Pillow, Shapely
and Numba. Set TEXCONV for the room artwork if needed.
Pass `--local FILE` after make or check to use another config. Command flags
`--root`, `--python-sh`, `--heavy`, `--cache` (make) and `--chunk` (check)
override local paths. Relative paths start at the working directory.

## Replay and verify

    python -B -X utf8 tools/town.py plan
    python -B -X utf8 tools/town.py make START OUT
    python -B -X utf8 tools/tests.py quest_test
    python -B -X utf8 tools/town.py check OUT

START means the 29 files in `data_deep/m17e/out`. Give OUT a fresh location
outside the input bank. The tool queues each fit through heavy.sh, runs
`run.py STEP OLD NEW`, then links unchanged files into NEW. The 169-page
street texture must stay in place through the fits. The 177-page version
goes in with the other external files at publication. Treat every output
as read-only because it can share storage with START and the cache.

The cache defaults to `.town-cache` beside OUT. Each key covers the preceding
key, input hashes, step definition, script, local imports and declared sources.
A change invalidates that fit and all later fits. Keep the cache for revisions.
Check compares file names, sizes, SHA-256 and section layouts, then runs
chunk2 and limits. The quest test supplies the street guest peak.
An exact m21a match still returns failure for six existing capacity reports.
Two exceed the lighting budgets. Four reach fixed counts or the last slot.

## Add a fit

Write `laras_home/city/fit_j_example.py` following [ADDING.md](ADDING.md).
Find rows by kind and location, preserve earlier rows and write changed
files only, using temporary files inside NEW and replacing them atomically.

    python -B -X utf8 tools/town.py add fit_j_example --after fit_j_rails --why "Fit the quay steps"

Review the new row's reads, writes and reason. List non-imported inputs
under `sources` relative to the city scripts. Run from the same base twice
into fresh folders. Compare the results before updating checkpoints, target
hashes and section counts for a reviewed new town. Keep the old bank intact.

## If a fit stops

Read the named step and its last message. Check the preceding checkpoint,
required files and placement of the fit. Empty, identical or shorter results
stop the chain. The recorded bridge and stair replacements have exact
collision row deltas. A different loss still stops the build.
Fix the source, then repeat make. To force a suffix with a verified prefix use

    python -B -X utf8 tools/town.py make START NEW_OUT --from fit_j_bridge

If the prefix is stale or missing, omit `--from`. For damaged cache files,
choose a fresh `--cache` directory. Never edit a linked file in place.
