"""run.py fit_s_greens OLD_FOLDER NEW_FOLDER

Refits Kingsmere's open spaces in place (after s_ground and s_fronts, before s_things):
  1. Parks & village greens (greens_parks.py)
  2. The Minster's Close (greens_minster.py)
  3. Ringway & town gateways (greens_ringway.py)
  4. Dock aprons & mooring ropes (greens_docks.py)
  5. Council estate & suburb greens (greens_estates.py)
  6. Sea front promenade gaps (greens_seafront.py)

Pure numpy + mesh.py + bodies.py; looks up everything by kind and place, never by row number.
"""
import importlib
import sys
import time
from pathlib import Path

_HERE = str(Path(__file__).resolve().parent)
if _HERE not in sys.path:
    sys.path.insert(0, _HERE)

from greens_ground import CityRefit

MODULES = (
    'greens_parks',
    'greens_minster',
    'greens_ringway',
    'greens_docks',
    'greens_estates',
    'greens_seafront',
)


def refit(old_dir, new_dir, only=None):
    old_dir, new_dir = Path(old_dir), Path(new_dir)
    if old_dir.resolve() == new_dir.resolve():
        raise ValueError('OLD_FOLDER and NEW_FOLDER must be distinct')
    t0 = time.time()
    ref = CityRefit(old_dir)
    for mod_name in MODULES:
        if only and mod_name not in only:
            continue
        try:
            mod = importlib.import_module(mod_name)
        except ModuleNotFoundError:
            continue
        tm = time.time()
        mod.apply(ref)
        print(f'  {mod_name:18s} {time.time() - tm:5.2f} s', flush=True)
    ref.save(new_dir)
    print(f'Done in {time.time() - t0:.2f} s; counts: {dict(sorted(ref.counts.items()))}', flush=True)
    return ref


if __name__ == '__main__':
    args = sys.argv[1:]
    if len(args) < 2:
        raise SystemExit('Usage: run.py fit_s_greens OLD_FOLDER NEW_FOLDER [module ...]')
    refit(args[0], args[1], only=set(args[2:]) if len(args) > 2 else None)
