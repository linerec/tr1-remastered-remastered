"""The steps of the people in a shot, where their feet really come down:

    python -B footsteps.py NAME.film SHOT BAKED STEPS OUT.wav [who[@shot][:weight] ...]

BAKED/sNN_WHO.npz is the motion of the shot (P: frames x 15 joints x 3, 434 to the metre, y down, thirty a second), STEPS the folder with the
takes step_snow_1.wav ... A foot that has flown and stands is a step; it is as far away and as much to one side as the lens of the script
sees it, and further off it is duller. Run it again when the motion or the lens has changed.
"""
from pathlib import Path
import re
import sys

import numpy as np
from scipy.signal import butter, sosfilt

from foley import SR, even, load, save

UNIT, RATE, FEET = 434., 30, (3, 6)


def lens(text, shot):
    """Every `cam` of the shot that stands in the world: (share of the shot, eye, what it looks at)."""
    keys, ms, on = [], 0, False
    for l in text.splitlines():
        w = l.split('#')[0].split()
        if w[:1] == ['shot']:
            on = w[1] == str(shot) and not ms
            ms = int(w[2]) if on else ms
        elif on and w[:1] == ['cam'] and w[2] == 'world':
            t, (a, *b) = float(w[1]), ' '.join(w[3:]).split('>')
            q = [float(v) for v in re.findall(r'-?\d*\.?\d+', a)][1:]
            keys.append((t, q[:3], q[3:6]))
            for k in b:
                q = [float(v) for v in re.findall(r'-?\d*\.?\d+', k)]
                keys.append((None, q[:3], q[3:6]))
    for i, k in enumerate(keys):                             # a second place without a time of its own: where the next one begins
        if k[0] is None:
            keys[i] = (keys[i+1][0]-1e-3 if i+1 < len(keys) else 1., *k[1:])
    return keys, ms/1000


def falls(P):
    """(second, place) of every foot that comes down."""
    out = []
    for j in FEET:
        p = P[:, j]/UNIT*(1, -1, 1)
        v = np.linalg.norm(np.gradient(p, 1/RATE, axis=0), axis=1)
        v = np.convolve(v, np.ones(3)/3, 'same')
        flown = False
        for i in range(1, len(v)):
            if v[i] > .9:
                flown = True
            elif flown and v[i] < .42:
                out.append((i/RATE, p[i]))
                flown = False
    return sorted(out, key=lambda q: q[0])


def main(film, shot, baked, steps, out, *who):
    keys, seconds = lens(Path(film).read_text('utf8'), int(shot))
    if not keys:
        print('no lens in the world: everybody two and a half metres in front of it')
    r = np.random.default_rng(1996+int(shot))
    takes = []
    for p in sorted(Path(steps).glob('step_snow_*.wav')):
        y = even(load(p)[:int(.46*SR)])
        n = int(.16*SR)
        y[-n:] *= np.linspace(1, 0, n)[:, None]
        takes.append(y.mean(1))
    mix, last = np.zeros((int((seconds+1)*SR), 2)), -1
    for w in who:
        w, _, weight = w.partition(':')
        w, _, other = w.partition('@')                       # lara@26: she does here what is baked for that shot
        P = np.load(Path(baked)/f's{int(other or shot):02d}_{w}.npz')['P'][:int(seconds*RATE)+1]
        said = []
        for t, p in falls(P):
            d, side = 2.5, 0.
            if keys:
                ts = [k[0]*seconds for k in keys]
                eye, at = (np.array([np.interp(t, ts, [k[i][c] for k in keys]) for c in range(3)]) for i in (1, 2))
                on = (at-eye)/np.linalg.norm(at-eye)
                right = np.array([on[2], 0, -on[0]])/np.hypot(on[0], on[2])
                d = max(.8, float(np.linalg.norm(p-eye)))
                side = float(np.dot(p-eye, right)/d)*.85
            k = int(r.integers(len(takes)-1))
            k += k >= last >= 0
            last = k
            y = np.interp(np.arange(0, len(takes[k]), r.uniform(.93, 1.05)), np.arange(len(takes[k])), takes[k])*float(weight or 1)*r.uniform(.8, 1.1)
            y = sosfilt(butter(1, np.clip(24000/(1+d/5), 1500, 16000), fs=SR, output='sos'), y)/d**.85
            i = max(0, int((t-.03)*SR))
            y = y[:len(mix)-i]
            mix[i:i+len(y), 0] += y*np.sqrt(.5*(1-side))
            mix[i:i+len(y), 1] += y*np.sqrt(.5*(1+side))
            said.append(f'{t:.2f}/{d:.1f}m')
        print(f'{w}: {len(said)} steps  '+' '.join(said))
    if not np.abs(mix).max() > 0:
        sys.exit('nobody takes a step: nothing written')
    x = even(mix)
    save(out, x)
    print(f'{out}: {len(x)/SR:.1f} s, peak {np.abs(x).max():.2f}')


if __name__ == '__main__':
    main(*sys.argv[1:])
