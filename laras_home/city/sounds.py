"""Kingsmere's sound bank, made from nothing:  python -B -I run.py sounds OUT/city.snd [names ...] [wav=FOLDER] [sheet=FILE.png] [from=OLD.snd]

With names only those are made (for listening and looking), the bank is then left alone; with from= they go into a new bank
together with all the others of an old one, whose levels are taken anew from the code (`none` makes nothing). To add a sound write a function
with @sound in sound_short.py (once) or sound_long.py (for ever) and use its name: soundmap.py puts it on the map,
src/city_sound.cpp decides when; without either, citysound::play("name", place) plays it.
"""
import math
import multiprocessing as mp
import os
import sys
import tempfile
import time

os.environ.setdefault('NUMBA_CACHE_DIR', os.path.join(tempfile.gettempdir(), 'city_sounds_numba'))

import numpy as np                                                                                       # noqa: E402

import sound_kit as kit                                                                                  # noqa: E402
import sound_land                                                                                        # noqa: E402
import sound_crowd                                                                                       # noqa: E402
import sound_long                                                                                        # noqa: E402
import sound_rooms                                                                                       # noqa: E402
for _m in sorted(p.stem for p in __import__('pathlib').Path(__file__).parent.glob('sound_rooms_*.py')):     # and those of single places
    __import__(_m)
import sound_short                                                                                       # noqa: E402
import sound_voices                                                                                      # noqa: E402  (last: it stands on the others)

assert sound_crowd and sound_land and sound_long and sound_short and sound_rooms and sound_voices


def one(name):
    t = time.time()
    made = kit.make(name)
    return name, made, kit.SOUNDS[name]['cycles'], time.time()-t


def spectrogram(x, sr, w=300, h=110, top=12000.):
    """A picture strip: time across, 40 Hz .. top upwards in octaves, 70 dB from white to black."""
    n = 1024
    hop = max(1, len(x)//w)
    if len(x) < n+w:
        x = np.pad(x, (0, n+w-len(x)))
    at = np.linspace(0, len(x)-n, w).astype(int)
    s = np.abs(np.fft.rfft(x[at[:, None]+np.arange(n)]*np.hanning(n), axis=1))**2
    for k in range(1, max(1, min(8, hop//(n//2)))):
        a = np.clip(at+k*n//2, 0, len(x)-n)
        s = s+np.abs(np.fft.rfft(x[a[:, None]+np.arange(n)]*np.hanning(n), axis=1))**2
    f = 40*(min(top, sr*.49)/40)**(np.arange(h)/(h-1))
    b = np.clip((f*n/sr).astype(int), 0, n//2)
    d = 10*np.log10(s[:, b]+1e-9)
    d = np.clip((d-d.max()+70)/70, 0, 1)
    return (255-d.T[::-1]*255).astype(np.uint8)


def sheet(path, made, cols=5):
    from PIL import Image, ImageDraw
    cells = [(f'{n} {i}  {len(x)/sr:.2f}s', x, sr) for n, c in made.items() for i, (x, sr) in enumerate(c[:2 if len(made) > 8 else 9])]
    w, h = 300, 110
    im = Image.new('L', (cols*(w+8), math.ceil(len(cells)/cols)*(h+40)), 255)
    d = ImageDraw.Draw(im)
    for k, (t, x, sr) in enumerate(cells):
        a, b = k % cols*(w+8), k//cols*(h+40)
        d.text((a+2, b), t, fill=0)
        im.paste(Image.fromarray(spectrogram(x, sr)), (a, b+12))
        m = np.abs(x[:len(x)//w*w]).reshape(w, -1).max(1) if len(x) >= w else np.zeros(w)
        m = m/(m.max()+1e-9)*22
        for i, v in enumerate(m):
            d.line((a+i, b+h+36-v, a+i, b+h+36), fill=90)
    im.save(path)


def main(out, *more):
    only = [q for q in more if '=' not in q]
    opt = dict(q.split('=', 1) for q in more if '=' in q)
    names = [n for n in only if n != 'none'] if only else list(kit.SOUNDS)
    old = kit.ready(opt['from']) if 'from' in opt else None
    if old is not None:
        names += [n for n in kit.SOUNDS if n not in old and n not in names]
    t0 = time.time()
    with mp.Pool(max(1, min(int(opt.get('jobs', 4)), len(names)))) as pool:
        done = {}
        for n, c, turns, _ in pool.imap_unordered(one, sorted(names, key=lambda n: -kit.SOUNDS[n]['flags'])):
            done[n], kit.SOUNDS[n]['cycles'] = c, turns
    made = {n: done[n] for n in names}
    print(f'{time.time()-t0:.1f} s, {len(made)} sounds, {sum(map(len, made.values()))} clips, {sum(len(x)/sr for c in made.values() for x, sr in c):.0f} seconds', flush=True)
    if 'table' in opt or only:
        for n, c in made.items():
            q = np.mean([kit.bands(x, sr) for x, sr in c], 0)
            print(f"{n:15s} {np.mean([len(x)/sr for x, sr in c]):5.2f} s  crest {np.mean([20*math.log10(np.abs(x).max())-kit.TARGET for x, sr in c]):4.1f}   "
                  + ' '.join(f'{v:3.0f}' for v in q))
    if 'wav' in opt:
        os.makedirs(opt['wav'], exist_ok=True)
        for n, c in made.items():
            for i, (x, sr) in enumerate(c):
                kit.wav(os.path.join(opt['wav'], f'{n}_{i}.wav'), x/max(1, np.abs(x).max()), sr)
    if 'sheet' in opt:
        sheet(opt['sheet'], made)
    if only and old is None:
        return
    rows, size = kit.pack(out, made, old)
    long = {}
    for name, sec, sr, top, err, seam in rows:
        q = long.setdefault(name, [0, 0., sr, 0., -99., 0.])
        q[0], q[1], q[3], q[4], q[5] = q[0]+1, q[1]+sec, max(q[3], top), max(q[4], err), max(q[5], seam)
    for name, (n, sec, sr, top, err, seam) in long.items():
        s = kit.SOUNDS[name]
        print(f"{name:15s} {n:2d} x {sec/n:5.2f} s {sr:5d}  {s['level']:+4.0f} dB at {s['near']:3.0f} m, gone at {s['reach']:5.0f}  crest {20*math.log10(top)-kit.TARGET:4.1f}"
              f"  coding {err:5.0f} dB  {f'seam {seam:.2f}' if s['flags'] & kit.LOOP else ''}")
    worst = [n for n, q in long.items() if q[5] > 6]
    print(f'{size/1e6:.1f} MB, {sum(q[1]*q[2]*2 for q in long.values())/1e6:.0f} MB unpacked', 'seams:' if worst else '', *worst)


if __name__ == '__main__':
    mp.freeze_support()
    main(*sys.argv[1:])
