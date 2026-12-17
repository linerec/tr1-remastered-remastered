"""Generate height (red) and gloss (green) for a TR1 HD picture in an isolated job folder."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from trlev import GAME
from trg import read_trg


def make(picture, job, source=None):
    if not 0 <= picture <= 65535:
        raise ValueError('invalid picture ID')
    job = job.resolve()
    job.mkdir(parents=True, exist_ok=True)
    texconv = os.environ.get('TEXCONV') or str(Path.home() / 'tools/texconv/texconv.exe')
    src = source or Path(GAME) / '1/TEX' / f'{picture}.DDS'
    stamp = job / 'source.json'
    ref = {'picture': picture, 'digest': hashlib.sha256(src.read_bytes()).hexdigest()}
    if stamp.exists() and json.loads(stamp.read_text(encoding='utf8')) != ref:
        raise ValueError('reference changed, use a new job directory')
    if not stamp.exists() and (job / 'material.png').exists():
        raise ValueError('unknown material source, use a new job directory')
    stamp.write_text(json.dumps(ref), encoding='utf8', newline='')

    def convert(src, *args):
        subprocess.run([texconv, '-nologo', '-y', *args, '-o', str(job), str(src.resolve())], check=True)

    convert(src, '-ft', 'png', '-f', 'R8G8B8A8_UNORM', '-m', '1')
    perms = ['command(*)'] + [f'{op}({job.as_posix()}{suffix})' for op in ('read_file','write_file')
                              for suffix in ('','/**')]
    settings = job / 'settings.json'
    settings.write_text(json.dumps({'permissions': {'allow': perms}}), encoding='utf8', newline='')
    prompt = (f'Use Nano Banana 3 image generation with {src.stem}.png attached as the reference. '
              'Make ONE 512x512 tileable packed PBR data texture. Preserve exact spatial alignment, orientation, '
              'scale, seams and every detail of the source. Red channel = height, 0 black at deepest gaps, '
              '255 at the highest points. Green channel = specular gloss, 0 rough matte to 255 glossy polished, '
              'dark in joints. Separate material from paint color. Dark and pale stones rise equally. '
              'Keep stone faces high and fairly smooth, only mortar and actual gaps should be low. '
              'Window panes are recessed, smooth with high gloss; wood and stone have low gloss. '
              'Blue channel zero, no alpha. Black, red, olive and yellow only. No color albedo, '
              'no normals, no lighting, text, borders, side-by-side panels or perspective. Save as material.png '
              'in this working folder. Do not generate the map procedurally or substitute another model. '
              'Do not change any other files or run Python. If unavailable report the error.')
    if not (job / 'material.png').exists():
        with (job / 'answer.json').open('wb') as out, (job / 'err.txt').open('wb') as err:
            result = subprocess.run(['agy', '-p', prompt, '--settings', str(settings), '--mode', 'accept-edits',
                                     '--sandbox', '--add-dir', str(job), '--output-format', 'json'],
                                    cwd=job, stdout=out, stderr=err)
        if result.returncode or not (job / 'material.png').exists():
            raise RuntimeError(f'no material map, see {job / "answer.json"} and err.txt')
    from PIL import Image
    with Image.open(job / 'material.png') as im:
        if im.width != im.height or im.width < 512:
            raise ValueError('expected square map of 512 pixels or more')
        if any(hi-lo < 8 for lo, hi in im.convert('RGB').getextrema()[:2]):
            raise ValueError('material map has no height or gloss variation')
    # Packed data is linear. Converting from an incidental PNG sRGB tag would deepen every groove.
    convert(job / 'material.png', '--ignore-srgb', '-f', 'BC7_UNORM', '-m', '6', '-w', '512', '-h', '512')
    output = job / 'trr_materials'
    output.mkdir(exist_ok=True)
    result = output / f'{picture}.DDS'
    raw = job / 'material.DDS'
    with raw.open('rb') as stream:
        h = stream.read(148)
    if (h[:4] != b'DDS ' or struct.unpack_from('<II8xI', h, 12) != (512, 512, 6)
            or h[84:88] != b'DX10' or struct.unpack_from('<I', h, 128)[0] != 98):
        raise ValueError('expected 512 square BC7_UNORM with six mip levels')
    raw.replace(result)
    print(result, flush=True)
    return result


def batch(level, job):
    """One isolated worker per picture. Existing outputs are reused on a restart."""
    output = job / 'trr_materials'
    output.mkdir(parents=True, exist_ok=True)
    for picture in dict.fromkeys(read_trg(level, False)['ids']):
        folder = job / 'jobs' / str(picture)
        dst = output / f'{picture}.DDS'
        src = level.parent / 'TEX' / dst.name
        if not src.is_file():
            src = Path(GAME) / '1/TEX' / dst.name
        stamp = folder / 'source.json'
        if dst.is_file() and stamp.is_file():
            digest = hashlib.sha256(src.read_bytes()).hexdigest()
            if json.loads(stamp.read_text(encoding='utf8')) == {'picture': picture, 'digest': digest}:
                continue
        shutil.copyfile(make(picture, folder, src), dst)


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('id', help='a DDS number or a .TRG for every room picture')
    ap.add_argument('job', type=Path)
    ap.add_argument('--source', type=Path)
    args = ap.parse_args()
    if args.id.isdecimal():
        make(int(args.id), args.job, args.source)
    elif args.source or not args.id.lower().endswith('.trg'):
        ap.error('provide a picture ID or a .TRG path without --source')
    else:
        batch(Path(args.id).resolve(), args.job.resolve())
