"""run.py fit_sound OLD NEW [town|deep]. Installed effects and ONECITY are read only."""
from pathlib import Path
import sys
import sound_fit_deep as fit


def main(old, new, part='both'):
    old, new = Path(old).resolve(), Path(new).resolve()
    if old == new or part not in ('town', 'deep', 'both'):
        raise ValueError('give distinct source and destination directories and town, deep or both')
    if part != 'deep':
        fit.town(old, new)
    if part != 'town':
        fit.underground(old, new)


if __name__ == '__main__':
    main(*sys.argv[1:])
