# Updates from the start of the game

`src/update_core.*` reads the list, compares, and puts files in place; `update_ui.cpp` asks and shows; `update_net.cpp`
talks to GitHub. `tools/update_pack.py` makes the files of an update; `test/update_test.cpp` covers all but window and
network.

## Two DLLs

Nexus Mods' file submission guidelines do not allow a mod to go online for updates unless support has agreed (they want
the reason and the source). So `build.ps1` links the DLL twice:

- `build\tomb1.dll`: no network code (`package.ps1` refuses it if `winhttp` is in it). For Nexus. F11, Updates tells where
  new versions are. It would also take the archive `TRR-V-Update.zip` copied into `1\trr_update`; that one is not published.
- `build\online\tomb1.dll`: compiled with `TRR_ONLINE`. For the GitHub release (`TRR-V-GitHub.zip`). At every start it
  asks for `releases/latest/download/trr-update.txt` (at most 4 seconds), over https and only from this repository.
  An update from an update archive of Nexus brings the other DLL.

## What happens

1. `begin()` in DllMain: an update that was broken off is taken back or finished (`trr_update\journal`).
2. `at_start()` in the `run` export: a list with a higher version than `TRMOD_VERSION`? In the online DLL it goes on by itself
   (`[update] auto=1`); with `auto=0`, and for `trr_update`, the question: now, later, skip.
3. Each file of an installed part is compared by SHA-256. What differs is fetched (ranges of the pack) or copied from
   `trr_update\files`, checked, and laid in `trr_update\new`. Up to here nothing of the installed version has changed.
4. The journal is written, old files move to `trr_update\old`, new ones into place, `tomb1.dll` last. If one move fails
   all go back. The game starts itself again (`TRR_AFTER` holds the old process: the new one waits for its end
   and does not look again) and clears `old`.

Only paths in TRR's own folders and `tomb1.dll` are accepted (`safe_path`): never settings, saves or the game's files. A
removed file is deleted only if it is byte for byte one TRR shipped; a changed one that is replaced goes to
`trr_update\yours`. Lara's Home is rebuilt from the new recipe by `selfbuild.cpp` at the next start.

## The list

Fields are parted by tabs; the last line is the SHA-256 of everything before it, which finds damage, not forgery: trust
rests on https and on the GitHub account.

    TRR-UPDATE 1
    version V
    note    ONE LINE
    part    NAME  FILE that shows it is installed, or -
    pack    TAG   NAME  SIZE
    file    PART  PATH  SINCE  SIZE  SHA256  plain | - | raw|lzms PACK OFFSET STORED
    gone    PATH  SINCE
    was     PATH  SHA256 of an earlier version
    end SHA256

`-`: not carried (unchanged since before the first pack). Lines with other first words are ignored; what an older DLL
could not do right needs a new number in the first line, and it then asks for nothing.

## A release

1. Raise `TRMOD_VERSION`, build, then `package.ps1` as always with `-Previous release\update\trr-update-OLD.txt -Note "..."`.
2. GitHub release with the tag `V`, marked latest: `trr-update.txt`, `TRR-V.pack`, `TRR.zip` (the GitHub archive), `TRR-LarasHome.zip` and
   `TRR-Films.zip`: always the same three names, so that the links of the site stay right.
   Every later list points to the older packs too, so never delete a release that has one.
3. Nexus: the archives as always. Never the GitHub archive.
4. The site (its own repository): the links go to `releases/latest/download/`, only the history needs the new version.
5. Copy `dist\update\trr-update.txt` to `release\update\trr-update-V.txt` and commit it.

In a test copy (`trr_test.ini`) updates are off; `[update] test=1` switches them on and `answer=1` says yes by itself.
