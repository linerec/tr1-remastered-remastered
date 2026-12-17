r"""Westborough, the town west of Lara's Home (2.9.0-beta), on top of build_home.py's build\.

python -B -I westborough_build.py OUT [--pictures pictures.txt] [--spar] [--cycle MODEL.npz] [--cycle-voice FILE.wav] [--inn-voices DIR]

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


def run(script, arg, *options):
    print('--', script, flush=True)
    subprocess.run([sys.executable, '-B', '-I', str(HERE / script), str(arg), *options], check=True)


def build(out, pictures=(), streets=None, spar=False, cycle=None, voice=None, inn_voices=None, night=None):
    if out.exists():
        raise SystemExit(f'{out} is there already; give a new folder')
    work = out / 'work'
    town = work / 'town'
    run('westborough.py', town, *(['--streets', str(streets.resolve())] if streets else []))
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
    if (town / 'trr_materials').is_dir():
        shutil.copytree(town / 'trr_materials', b / 'trr_materials')
    sys.path.insert(0, str(HERE))
    from trg import append_pictures, check_home_budget, read_trg, write_trg
    from trlev import GAME
    path = b / 'GYM.TRG'
    level = read_trg(path, False)
    added = [i for i in dict.fromkeys(map(int, pictures)) if i not in level['ids']]
    check_home_budget(level['ids'] + added, b)
    if added:
        for i in added:
            if not any((d / f'{i}.DDS').is_file() for d in (b / 'TEX', Path(GAME) / '1/TEX')):
                raise FileNotFoundError(f'No HD texture for ID {i}')
        append_pictures(level, added)
        path.write_bytes(write_trg(level))
    q = out / 'quests'
    shutil.copytree(HERE / 'quests', q)
    shutil.copyfile(town / 'trr_quests/westborough.quest', q / 'westborough.quest')
    shutil.copytree(HERE / 'sounds', out / 'sounds')
    if spar or cycle:
        run('spar.py', b, str(work / 'spar'))
        for n in ('GYM.PDP', 'GYM.DRV'):
            shutil.copyfile(work / 'spar' / n, b / n)
        bank = work / 'spar/sounds'
        shutil.copyfile(bank / 'spar.sound', out / 'sounds/spar.sound')
        for wav in bank.glob('*.wav'):
            shutil.copyfile(wav, b / 'SOUND' / wav.name)
    if cycle:
        staged = work / 'cycle'
        run('cycle.py', b, str(staged), str(cycle.resolve()))
        for n in ('GYM.PHD', 'GYM.PDP', 'GYM.MAP', 'GYM.DRV', 'GYM.MOT', 'ITEM/WBCYCLE.TRM'):
            shutil.copyfile(staged / n, b / n)
        bank = staged / 'sounds'
        run('cycle_sound.py', bank, *(['--voice', str(voice.resolve())] if voice else []))
        shutil.copyfile(bank / 'cycle.sound', out / 'sounds/cycle.sound')
        run('errand_sound.py', bank)
        shutil.copyfile(bank / 'errands.sound', out / 'sounds/errands.sound')
        for wav in bank.glob('*.wav'):
            shutil.copyfile(wav, b / 'SOUND' / wav.name)
    from exterior import assemble
    assemble(b, b, src / 'tree_proto.npz')
    # CAB2 records the size of the final PHD, including the exterior pass.
    if cycle:
        cabins = work / 'cabins'
        run('traffic_cabins.py', b, str(cabins))
        for name in ('GYM.PHD', 'GYM.PDP', 'GYM.DRV', 'GYM.MOT', 'GYM.motions.json',
                     'ITEM/WBCAB.TRM', 'ITEM/WBBUS.TRM', 'ITEM/WBSALOON.TRM'):
            shutil.copyfile(cabins / name, b / name)
        # Extend the finished CAB2 town as one set. The new gesture changes
        # PDP size and the road changes PHD size, both recorded by the fleet.
        road = work / 'a37'
        run('layby.py', b, str(road), *(['--voices', str(inn_voices.resolve())] if inn_voices else []),
            *(['--night', str(night.resolve())] if night else []))
        if night:
            for path in (road/'TEX').glob('*.DDS'):
                shutil.copyfile(path,b/'TEX'/path.name)
        for name in ('GYM.PHD','GYM.TRG','GYM.PDP','GYM.MOT','GYM.DRV','GYM.motions.json'):
            shutil.copyfile(road/name, b/name)
        if inn_voices:
            for path in (road/'trr_sounds').iterdir():
                target = out/'sounds' if path.suffix == '.sound' else b/'SOUND'
                shutil.copyfile(path, target/path.name)
    print('Westborough: ready in', out)


if __name__ == '__main__':
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('out', type=Path)
    parser.add_argument('--pictures', type=Path, help='whitespace-separated extra DDS IDs')
    parser.add_argument('--streets', type=Path, help='optional Westborough TEX and trr_materials folders')
    parser.add_argument('--spar', action='store_true', help='add Home unarmed moves and reactions')
    parser.add_argument('--cycle',type=Path,help='Blender NPZ export, includes sparring and named clips')
    parser.add_argument('--cycle-voice',type=Path,help='Optional original 44.1 kHz PCM16 approach line')
    parser.add_argument('--inn-voices',type=Path,help='Folder of seven original inn dialogue WAVs')
    parser.add_argument('--night',type=Path,help='Night window DDS directory')
    args = parser.parse_args()
    if args.night and not args.cycle:
        parser.error('--night requires --cycle')
    if args.inn_voices and not args.cycle:
        parser.error('--inn-voices requires --cycle')
    if args.cycle_voice and not args.cycle:
        parser.error('--cycle-voice requires --cycle')
    ids = args.pictures.read_text(encoding='utf8').split() if args.pictures else []
    build(args.out.resolve(), ids, args.streets, args.spar, args.cycle, args.cycle_voice, args.inn_voices, args.night)
