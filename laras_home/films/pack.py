"""The films' sounds as they are shipped:  python -B pack.py SOUNDS OUT QUALITY FILMS [FILMS ...]

Takes from SOUNDS (WAV) what the scripts of the folders FILMS call, and writes it to OUT as Ogg Vorbis, with a sounds.txt that has no other
names. Loops are packed with 2048 frames of themselves before and after, which src/film_sound.cpp cuts off again: what the packing does at
the ends of a file is not heard at the seam. Every file is read back and compared; what comes out differently is an error, what comes out
worse than the rest is packed once more, better.
"""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import re
import subprocess
import sys

import numpy as np

from foley import SR, load

SEAM = 2048
GOOD = 5.                                                    # dB of heard(); at quality 6 nearly every sound of ours lies below it, at 3 none does
EDGES = np.array([0, 100, 200, 300, 400, 510, 630, 770, 920, 1080, 1270, 1480, 1720, 2000, 2320, 2700, 3150, 3700, 4400, 5300, 6400, 7700, 9500, 12000, 15500])


def pressed(x, quality):
    return subprocess.run(['ffmpeg', '-v', 'error', '-f', 's16le', '-ar', str(SR), '-ac', str(x.shape[1]), '-i', 'pipe:0', '-c:a', 'libvorbis', '-q:a', str(quality), '-fflags', '+bitexact',
                           '-flags:a', '+bitexact', '-serial_offset', '77', '-f', 'ogg', 'pipe:1'], input=x.tobytes(), capture_output=True, check=True).stdout


def frames(raw):
    """How many the stream says it has: the last page knows."""
    at = last = 0
    while at < len(raw):
        k = raw[at+26]
        last = int.from_bytes(raw[at+6:at+14], 'little')
        at += 27+k+sum(raw[at+27:at+27+k])
    return last


def opened(raw, ears):
    return np.frombuffer(subprocess.run(['ffmpeg', '-v', 'error', '-f', 'ogg', '-i', 'pipe:0', '-f', 's16le', '-ac', str(ears), 'pipe:1'], input=raw, capture_output=True, check=True).stdout, '<i2').reshape(-1, ears)


def heard(a, b):
    """How far the error lies above what the sound itself hides, dB, in the worst hundredth of all moments and bands. A strict
    judge: it serves to find the file that suffers more than the others."""
    n = 2048
    a, d = a.astype(float).mean(1), (b.astype(float)-a).mean(1)
    if len(a) < n:
        a, d = np.pad(a, (0, n-len(a))), np.pad(d, (0, n-len(d)))
    at = np.arange(0, len(a)-n+1, n//2)[:, None]+np.arange(n)
    w = np.hanning(n)
    A, D = (np.abs(np.fft.rfft(q[at]*w, axis=1))**2 for q in (a, d))
    band = np.searchsorted(EDGES, np.fft.rfftfreq(n, 1/SR), 'right')-1
    one = np.eye(25)[band]
    A, D = (A@one)[:, :24], (D@one)[:, :24]                  # up to 15.5 kHz; what a packer cuts off above that nobody misses
    up, down = 10**(-2.5), 10**(-1.)                         # what is loud hides a little above itself, less below
    hide = A.copy()
    for k in range(1, 24):
        hide[:, k] = np.maximum(hide[:, k], hide[:, k-1]*down)
    for k in range(22, -1, -1):
        hide[:, k] = np.maximum(hide[:, k], hide[:, k+1]*up)
    quiet = (32768*10**(-88/20))**2*(w**2).sum()   # and below this nothing is heard at all
    ratio = 10*np.log10((D+1e-9)/(hide*10**(-.6)+quiet))
    return float(np.percentile(ratio, 99))


def one(job):
    p, loop, quality, out = job
    x = (np.clip(load(p), -1, 1)*32767).round().astype('<i2')
    if np.array_equal(x[:, 0], x[:, 1]):
        x = x[:, :1]
    y = np.concatenate([x[-SEAM:], x, x[:SEAM]]) if loop else x
    for q in (quality, quality+2, quality+4):
        raw = pressed(y.copy(), q)
        if frames(raw) != len(y):
            raise ValueError(f'{p.name}: {len(y)} frames went in, {frames(raw)} came out')
        z = opened(raw, x.shape[1])                          # ffmpeg reads whole blocks: its end may be a little short or long
        z = np.concatenate([z[:len(y)], y[len(z):]])
        z = z[SEAM:-SEAM] if loop else z
        worst = heard(x, z)
        if worst < GOOD:
            break
    (out/(p.stem+'.ogg')).write_bytes(raw)
    seam = float(np.abs(z[0].astype(int)-z[-1]).max()-np.abs(x[0].astype(int)-x[-1]).max()) if loop else 0.
    return p.stem, p.stat().st_size, len(raw), len(x)/SR, q, worst, seam


def main(sounds, out, quality, *films):
    sounds, out = Path(sounds), Path(out)
    out.mkdir(parents=True, exist_ok=True)
    called = {m[1] for f in films for p in Path(f).glob('*.film') for m in re.finditer(r'^\s*(?:sound|music) ([a-z0-9_]+)', p.read_text('utf8'), re.M)}-{'silence'}
    lines = {l.split()[0]: l for l in (sounds/'sounds.txt').read_text('utf8').splitlines() if l.strip() and l[0] != '#'}
    jobs, missing = [], []
    for n in sorted(called):
        files = [p for p in [sounds/(n+'.wav')]+[sounds/f'{n}_{k}.wav' for k in range(1, 13)] if p.exists()]
        jobs += [(p, ' loop' in lines.get(n, ''), float(quality), out) for p in files]
        if not files and ' sfx ' not in lines.get(n, ''):
            missing.append(n)
    if missing:
        raise SystemExit('called, but there is no sound: '+' '.join(missing))
    keep = {p.stem+'.ogg' for p, *_ in jobs}
    for p in out.iterdir():
        if p.name not in keep and p.suffix in ('.ogg', '.wav'):
            p.unlink()
    with ThreadPoolExecutor(3) as pool:
        made = list(pool.map(one, jobs))
    (out/'sounds.txt').write_text('# What the names of the films\' scripts are (src/film_sound.h). Packed by laras_home/films/pack.py\n'+'\n'.join(lines[n] for n in sorted(called) if n in lines)+'\n', 'utf8', newline='\n')
    a, b, s = (sum(m[k] for m in made) for k in (1, 2, 3))
    print(f'{len(made)} files for {len(called)} names, {s/60:.1f} minutes: {a/1e6:.0f} MB -> {b/1e6:.1f} MB, {b*8/1000/s:.0f} kbit/s; packed better than {quality}: {sum(m[4] > float(quality) for m in made)}')
    for m in sorted(made, key=lambda m: -m[5])[:8]:
        print(f'   {m[0]:20s} error {m[5]:5.1f} dB against what the sound hides, quality {m[4]:g}')
    print('   seams, how much larger the step has become (of 32768), worst:', max(m[6] for m in made))


if __name__ == '__main__':
    main(*sys.argv[1:])
