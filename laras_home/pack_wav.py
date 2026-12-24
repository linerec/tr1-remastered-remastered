"""The sounds of the manor and the country as they are shipped:  python -B pack_wav.py LIST FROM OUT [QUALITY]

LIST: names, one a line. Each file of FROM is written to OUT under its own name, .wav too, but as Ogg Vorbis: src/sound.cpp goes by the first
four bytes. What is shorter than 200 kB stays a WAV: a blow or a click gains nothing, and need not be unpacked while it sounds. Every
packed file is read back and compared; one that suffers more than the rest is packed better.
"""
from pathlib import Path
import shutil
import struct
import subprocess
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent/'films'))
import pack  # noqa: E402

SMALL = 200_000


def read(p):
    b = p.read_bytes()
    i = b.index(b'fmt ')+8
    form, ears, rate = struct.unpack_from('<HHI', b, i)
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', str(p), '-f', 's16le', '-ac', str(ears), '-ar', str(rate), 'pipe:1'], capture_output=True, check=True).stdout
    return np.frombuffer(raw, '<i2').reshape(-1, ears), rate


def main(names, source, out, quality='6'):
    source, out = Path(source), Path(out)
    shutil.rmtree(out, ignore_errors=True)
    out.mkdir(parents=True)
    a = b = kept = 0
    rows = []
    for n in (l.strip() for l in open(names, encoding='utf8')):
        if not n:
            continue
        p = source/n
        size = p.stat().st_size
        a += size
        if size < SMALL:
            shutil.copyfile(p, out/n)
            b += size
            kept += 1
            continue
        x, rate = read(p)
        pack.SR = rate
        for q in (float(quality), float(quality)+2, float(quality)+4):
            raw = pack.pressed(x.copy(), q)
            if pack.frames(raw) != len(x):
                raise SystemExit(f'{n}: {len(x)} frames went in, {pack.frames(raw)} came out')
            z = pack.opened(raw, x.shape[1])
            worst = pack.heard(x, np.concatenate([z[:len(x)], x[len(z):]]))
            if worst < pack.GOOD:
                break
        (out/n).write_bytes(raw)
        b += len(raw)
        rows.append((worst, n, q, size, len(raw)))
    print(f'{len(rows)} packed, {kept} short ones left as they are: {a/1e6:.1f} MB -> {b/1e6:.1f} MB; packed better than {quality}: {sum(r[2] > float(quality) for r in rows)}')
    for worst, n, q, size, got in sorted(rows, reverse=True)[:6]:
        print(f'   {n:22s} error {worst:4.1f} dB against what the sound hides, quality {q:g}, {size/1e6:.2f} -> {got/1e6:.2f} MB')


if __name__ == '__main__':
    main(*sys.argv[1:])
