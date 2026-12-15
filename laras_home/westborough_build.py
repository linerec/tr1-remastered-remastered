"""Westborough, the town west of Lara's Home (2.9.0-beta), on top of build_home.py's build\.

python -B -I westborough_build.py OUT

Runs the town's steps in OUT\work, each on the one before, as they were made:
  westborough.py (the town and its traffic models, borough_traffic.py; gray_city.py's ground and checks),
  west90.py (the Westborough 90, the parked utility wagon, and market_mews.py's shopfronts at the market entry),
  west_traffic.py (every taxi, bus and saloon can be driven; people fall when a vehicle hits them).
Then puts what package.ps1 -LarasHome takes into OUT: build\ (build\ with the town's level files in place, GYM.DRV,
the new models and pictures), quests\ (with westborough.quest, the walkers and the traffic) and sounds\.
Nothing is written to the game folder or to build\."""
import shutil, subprocess, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent


def run(script, arg):
    print('--', script, flush=True)
    subprocess.run([sys.executable, '-B', '-I', str(HERE / script), str(arg)], check=True)


def build(out):
    if out.exists():
        raise SystemExit(f'{out} is there already; give a new folder')
    work = out / 'work'
    town = work / 'town'
    run('westborough.py', town)
    drive = work / 'drive'
    shutil.copytree(town, drive / 'Before' / '1')
    run('west90.py', drive)
    # west_traffic.py reads the level beside its folder, as the game folder keeps it: work\1\DATA\GYM.PHD.
    (work / '1' / 'DATA').mkdir(parents=True)
    shutil.copyfile(drive / 'Build/1/DATA/GYM.PHD', work / '1/DATA/GYM.PHD')
    traffic = work / 'traffic'
    for d in ('Before/1/DATA', 'Build/1/DATA', 'Tests'):
        (traffic / d).mkdir(parents=True)
    for n in ('GYM.PDP', 'GYM.DRV'):
        shutil.copyfile(drive / 'Build/1/DATA' / n, traffic / 'Before/1/DATA' / n)
    run('west_traffic.py', traffic)

    b = out / 'build'
    src = HERE / 'build'
    b.mkdir()
    for n in ('GYM.CLB', 'GYM.BIK', 'GYM.TEX', 'MAIN.SFX'):
        shutil.copyfile(src / n, b / n)
    for d in ('TEX', 'ITEM', 'SOUND'):
        shutil.copytree(src / d, b / d)
    final = {'GYM.PHD': drive / 'Build/1/DATA', 'GYM.TRG': drive / 'Build/1/DATA', 'GYM.MAP': drive / 'Build/1/DATA',
             'GYM.PDP': traffic / 'Build/1/DATA', 'GYM.DRV': traffic / 'Build/1/DATA'}
    for n, d in final.items():
        shutil.copyfile(d / n, b / n)
    for base in (town, drive / 'Build/1'):
        for f in (base / 'ITEM').glob('*.TRM'):
            shutil.copyfile(f, b / 'ITEM' / f.name)
        for f in (base / 'TEX').glob('*.[dD][dD][sS]'):
            shutil.copyfile(f, b / 'TEX' / (f.stem + '.DDS'))
    q = out / 'quests'
    shutil.copytree(HERE / 'quests', q)
    shutil.copyfile(town / 'trr_quests/westborough.quest', q / 'westborough.quest')
    shutil.copytree(HERE / 'sounds', out / 'sounds')
    print('Westborough: ready in', out)


if __name__ == '__main__':
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    build(Path(sys.argv[1]).resolve())
