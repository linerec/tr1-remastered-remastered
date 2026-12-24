"""Bake to a new staging directory. Never write to the player's installation."""
from argparse import ArgumentParser
from pathlib import Path
import os
import shutil
import sys

def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('one', type=Path, help="matched, unmodified TRR folder 1")
    parser.add_argument('output', type=Path, help="new, empty staging path")
    parser.add_argument('--carpet', type=Path, nargs=2, metavar=('BANK', 'MANIFEST'))
    args = parser.parse_args()
    src = args.one.resolve(strict=True)
    out = args.output.resolve()
    if src in out.parents or out == src or out.exists():
        parser.error('Choose a new output directory outside the source folder')
    for f in ('DATA/GYM.PDP', 'DATA/GYM.MOT', 'trr_films/telephone.film',
              'trr_films/models/clips_lara.fmd','trr_films/models/open_book.fmd'):
        if not (src/f).is_file():
            parser.error('Missing '+f)
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    os.environ['TRR_FIT_INPUT'] = str(src)
    os.environ['TRR_FIT_OUTPUT'] = str(out)
    (out/'trial/trr_films/models').mkdir(parents=True)
    import trial
    trial.make()
    from verify_bake import check
    check(out)
    if args.carpet:
        bank, manifest = args.carpet
        os.environ['TRR_STEP_MANIFEST'] = str(manifest.resolve(strict=True))
        (out/'trial/trr_city').mkdir()
        (out/'trial/trr_films/sounds').mkdir()
        shutil.copyfile(bank,out/'trial/trr_city/footsteps.snd')
        import steps
    print('Generated staging files under',out/'trial')

if __name__ == '__main__':
    main()
