# Adding to the mod

Work from the tree root. Keep LF line endings and ASCII in C++.
Use the project interpreter with `-B -X utf8`. Write generated files into a fresh work folder.
On the shared machine prefix any Python command that opens `city.trc` or needs over 3 GB
with `bash ../job_closed_b/heavy.sh`. Use the build queue for a full DLL build.

## A source file

Put the implementation in `src`. Add its filename, for example `gate.cpp`, once under the
right family in `src/sources.txt`. Headers and included fragments stay out of this list.
Use a unique stem since each source produces one object named after the stem.
Both DLLs use this list. An entry such as `update_net.cpp | /DTRR_ONLINE` asks for
a second compile with the extra option for the online DLL only.
If a link fails, search the list for the file defining the missing function.
Check the link map in `build` and the second link's inputs in `build/online/link.txt`.

## An offline test

Write `test/NAME.cpp` with a main that returns nonzero on failure.
Add one line to `test/list.txt` with the stem, options, extra sources or libraries,
and seconds allowed per run. Leave empty fields between the bars. For example,

    gate_test | /O2 | src/gate.cpp | 30

The runner supplies the test source, C++17 and enabled assertions. Link small pure files.
For an unrelated game service include a shared stub such as `test/stubs_fight.h`
in one translation unit. Keep the real implementation in tests of that service.
Use the private temp folder for writes. The working directory is the tree root.

    python -B -X utf8 tools/tests.py gate_test
    python -B -X utf8 tools/tests.py --changed
    python -B -X utf8 tools/tests.py

An unknown name usually means a missing list entry. Inspect `build/tests/NAME/cl.txt`
for compile and link errors, `out.txt` for assertions, and story subfolders for each walk.
The runner uses up to six jobs and exits nonzero on failure. `--changed` follows linked
files and local includes against HEAD, so after a commit or a merge it finds nothing: use
`--since REV` there. Choose tests by name for data or script edits.
`build.ps1 -Test` calls the same runner after building and can also run installation checks.

## A quest

Add `laras_home/quests/ID.quest` following `docs/QUESTS.md`. The loader scans the folder.
Give each zone and talk a unique ID. Connect a `[zone ID]` to a `[talk examine_ID]`
with `on = use ID`. Check the area and height, the `when` condition and what each
`do = set FLAG` unlocks. Keep saved IDs stable. Put translated text under matching
IDs in `ID.ko.quest`. Keep the conditions and actions in the base file.
Run `tools/tests.py quest_test wait_hour_test` after calendar or dialogue changes.
The set runs `tools/quest_check.py`. Pass `--voices PATH/voices.trv` to that checker
to compare English takes too. See `docs/QUESTS.md` for the exception file.
Refresh the Home lists below after changing a file.
For a new side story walked with the main line, add the filename to `beside[]`
in `test/main_line_test.cpp`. Run `tools/tests.py main_line_test` to walk each part.

## A region

A region is one place of the older games with all its stages, and it is one row.

1. `src/regions.h`: a row at the END of `k_regions`. Its place is its page in the book of
   times and its stand in the gallery, so rows never move and never go. `kInTheBook` is full
   at 16: another row needs a new version of the book file (`region_book.h`), old books stay readable.
2. `open = true` only when there is a way there in the world: a quest that begins in the town,
   people who give her the reason to go, and a thing to bring home. A region never simply opens.
   `after` and `laid` say whose find has to lie in the gallery first.
3. The way: `src/stages.h` has the joins (hill, ship, the tower's door). A stage of the second
   game goes through `stage_two.inl`, one of the third through `stage_three.inl`
   (`[stages] tr3_mod`). The expedition itself (`src/trek.h`) begins when she goes through and
   is remembered with her life; a quest asks with `finished NAME` whether it was done.
4. The stand's picture, its lamp and the find: a museum piece, see below.
5. Checks without the game: `tools/tests.py region_book_test city_fame_test trek_test
   stage_saves_test quest_test`; the boxes `stage_two_test` and `stage_three_test` with the
   player's own games. In the game, a test run only: `stage trek NAME [LEVEL]`, then `until N`.

## A thing she can own

One row of `stock` in `src/own_things.h`: id, step, price in pence, what it needs, both names,
its switch, its model. The id stands in the player's account for good. A quest sells it with
`do = buy ID` and asks with `owns ID`; the words of the seller and her voice belong to the
quest. It is something people bought in 1997, it can do something new, and it works
in the town, under it and in the stages alike. Then `tools/tests.py account_test quest_test`.

## A sound

Add a unique `[sound ID]` and `file = ID.wav` to `laras_home/sounds/home.sound`.
Put the file beside the definition in the sound pack. All `.sound` files share
`kMaxSounds` in `src/sound_mix.h`, including beds and entries for other levels.
For town audio, register a function with `@sound` in `laras_home/city/sound_short.py`
or `sound_long.py`. Place it in `soundmap.py` or call `citysound::play` by name.
Repack with `python -B -X utf8 laras_home/city/run.py sounds OUT/city.snd`.
Check both file bytes and decoded samples. Run `tools/tests.py sound_test city_sound_test`.

## A clip

Send the lead the action, duration, hand contacts and foot plants. Use generated takes.
Follow `laras_home/moves/README.md` for `jobs.py`, selection and `bake.py` with the viewer.
Keep each move and direction pair unique. For a new move append its enum value
and update `LastMove` in `src/lara_moves.h` with the motion owner.
Review contact sheets, joint limits and loop seams. Pack the production `lara_moves.bin`.
Check clip count, peak frames and bytes. Run `tools/tests.py lara_moves_test facing_logic_test`.

## A town data step

Follow `laras_home/city/fit_loose.py`. Add `fit_j_NAME.py` beside it.
The runner resolves the filename. Give the lead its place in the build order.

    bash ../job_closed_b/heavy.sh python -B -X utf8 laras_home/city/run.py fit_j_NAME OLD NEW

Read OLD only. Find things by kind and location, preserve rows and append new ones.
For meshes retain used corners with `np.unique(index, return_inverse=True)`.
Write changed files only, using a fresh temporary file in NEW and `os.replace`.
Repeat from the same OLD into a second fresh folder and compare the output bytes.

## A museum piece

Check `kThings` and `kParts` in `src/museum.h` first. All current stands are occupied.
For another stand coordinate an extension of the array bounds and layout with the lead.
Append a `Thing` in `src/museum_b.cpp`. Preserve the first six entries in `things_a`
and the split in `thing()`. Match its index in `thing_spot()` and the bilingual
`Old` labels in `src/museum_room.cpp`. Build all three detail levels in `make`.
Keep `pose` free of allocation, file reads and drawing calls.
In the gallery quest generator follow `museum_helmet` for zone `museum_ID`,
talks `thing_ID_1` and following, and flag `museum_at_ID`. Check both museum quest
files, run the quest tests and inspect the stand with `tools/museumview.cpp`.

## Refresh the Home release lists

    python -B -X utf8 tools/release_list.py --check
    python -B -X utf8 tools/release_list.py --write
    python -B -X utf8 tools/release_list.py --check
    bash ../job_closed_b/heavy.sh python -B -X utf8 tools/release_list.py --dry-run --data CITY

Review the first comparison before writing. The dry run prints all destinations,
removals, exclusions and differences without writing or packing. Use `--check
--data CITY --gate GATE` under the same queue for a failing comparison with the
reviewed inputs. CITY is the folder containing city.trc. GATE contains models
and sets. Package the tested recipe only after the review in DEVELOPMENT.md.

Add new kinds in `tools/release_list.py` under `KINDS`. A row names a source,
destination and files. A private row gives a reason instead of a destination.
Source quests in both languages, sound definitions and their WAV references,
and vehicle definitions enter the plan automatically. Copy the actual source
files and generated audio to the named places in TARGET before building.
The inventory records source hashes separately from reviewed recipe hashes.
The release tool never changes the latter. The original source hashes for
games 2 and 3 describe inputs read on the player's machine only.

The city reader opens `far` as a file. The six names under `sea/` come from
`src/sea_voice.cpp`. Adding another requires updating the narrow path checks
in `src/selfbuild.cpp` and `release/home_check.ps1` too. Keep `finds.json`
and `print2_manifest.json` with the build inputs. Neither has a game reader.
The city licence comes from `laras_home/city/ROCKETBOX-LICENSE.txt`.

**Never pack the private deep.snd.** Rebuild without every group marked
`own` at byte 52 of its group record. Exclude the voice bank keyed
`fcf50b35`, other games' files, home.trsb and outside music. Verify the
provenance of new recordings before pinning. A filename cannot establish it.

## Check capacity before packing

    bash ../job_closed_b/heavy.sh python -B -X utf8 tools/limits.py DATA_FOLDER

Pass the assembled town folder or its parent containing `trr_city`. Without an argument
the tool looks in the working directory and local build folders. Check the printed paths.
It falls back to tree quests and sound definitions when those are absent in the pack.
WARN starts at 90%. FAIL starts at 100% and returns exit code 1 even for a legal last slot.
INFO marks a dynamic count. DATA means an input is missing. Refresh the street peak with
`tools/tests.py quest_test` on the tree quests. Starred rows count all declared props.
Follow the source location to check a limit, and look for refusal details in `trr.log`.
