"""Her motorbike as the films hear it:  python -B bike.py RUNS OUT

RUNS: what tools/bike_film.cpp has written with the engine of the game (src/engine_voice.cpp), so that she rides the same machine in a film
and after it. Here come tyres on gravel, the wind, the way past the lens, the walls of the canyon. Adds its lines to OUT/sounds.txt.
"""
from pathlib import Path
import sys

import numpy as np
from scipy.signal import butter, fftconvolve, sosfilt

from foley import SR, bed, load, loudest, save

VOL = {'bike_full': (-3, 'loop shot'), 'bike_tunnel': (-2, 'loop shot'), 'bike_idle': (-11, 'loop shot'), 'bike_wakes': (-4, ''), 'bike_air': (-3, ''), 'bike_lands': (-1, ''), 'bike_brakes': (-3, ''), 'bike_pass': (-1, ''),
       'bike_far': (-15, 'loop shot'), 'bike_off': (-13, '')}


def f(x, kind, hz, o=1): return sosfilt(butter(o, hz, kind, fs=SR, output='sos'), x, axis=0)


def ground(r, n, much):
    """Tyres on gravel and hard sand; much: along n."""
    d = (r.random((n, 2)) < .02*much[:, None])*r.standard_normal((n, 2))*3
    return f(d, 'band', (900, 7000))+f(r.standard_normal((n, 2)), 'band', (150, 1400))*.35*much[:, None]


def walls(r, seconds, bright=2600, first=.03):
    n = int(seconds*SR)
    t = np.arange(n)/SR
    x = f(r.standard_normal((n, 2)), 'low', bright)*np.exp(-5.5*t/seconds)[:, None]*(t > first)[:, None]
    for at, g in ((.055, .5), (.13, .4), (.24, .3), (.41, .2)):
        x[int(at*SR), :] += g*8*np.array((1, .7) if g > .3 else (.6, 1))
    return x/np.sqrt((x**2).sum()/2)


def canyon(r, x, wet, seconds=1.1): return x+wet*np.stack([fftconvolve(x[:, c], w)[:len(x)] for c, w in enumerate(walls(r, seconds).T)], 1)


def past(r, x, v, near, when, seconds):
    """It comes from the left at v metres a second, is nearest (near metres) after `when`, and goes away to the right: pitch, air and place."""
    t = np.arange(int(seconds*SR))/SR
    d = np.sqrt((v*(t-when))**2+near**2)
    src = t-d/343                                            # when what is heard now was made
    src = np.clip((src-src[0])*SR, 0, len(x)-2)
    y = np.interp(src, np.arange(len(x)), x[:, 0])/np.maximum(d, 1)**.9
    far = f(y, 'low', 1100)
    k = np.clip((d-near)/90, 0, 1)
    y = y*(1-k)+far*k
    side = np.clip(v*(t-when)/d, -1, 1)*.9
    return np.stack([y*np.sqrt(.5*(1-side)), y*np.sqrt(.5*(1+side))], 1)


def main(runs, out):
    runs, out = Path(runs), Path(out)
    r = np.random.default_rng(182)
    raw = {p.stem: load(p) for p in runs.glob('*.wav')}
    full = raw['full']
    n = len(full)
    even = np.ones(n)
    ride = full*1.+ground(r, n, even)*.10+f(r.standard_normal((n, 2)), 'low', 700)*.05
    made = {'bike_full': bed(ride)[0], 'bike_idle': bed(raw['idle']+f(r.standard_normal((len(raw['idle']), 2)), 'low', 300)*.002)[0]}
    made['bike_tunnel'] = bed(canyon(r, f(ride, 'low', 5200), .85, 1.7))[0]
    made['bike_wakes'] = canyon(r, raw['wakes'], .16)
    air = raw['air']
    made['bike_air'] = np.r_[air, np.zeros((SR//3, 2))]*.8+f(r.standard_normal((len(air)+SR//3, 2)), 'band', (200, 2200))*np.r_[np.linspace(.02, .09, len(air)), np.linspace(.09, 0, SR//3)][:, None]
    la = raw['lands']
    t = np.arange(len(la))/SR
    thump = (np.sin(2*np.pi*(58*t+1.6*(1-np.exp(-t/.02))))*np.exp(-t/.09)*.9+f(r.standard_normal(len(t)), 'band', (300, 2600))*np.exp(-t/.05)*.35)[:, None]
    made['bike_lands'] = canyon(r, la+thump+ground(r, len(la), .4+1.6*np.exp(-t/.4))*.22, .18)
    br = raw['brakes']
    t = np.arange(len(br))/SR
    slide = f(r.standard_normal((len(br), 2)), 'band', (500, 4200))*(np.exp(-((t-.9)/.55)**2)*.16)[:, None]
    made['bike_brakes'] = canyon(r, br+slide+ground(r, len(br), np.exp(-((t-.9)/.8)**2)*1.6)*.12, .16)
    p = past(r, raw['away'], 27., 2.6, 1.5, 8.)
    made['bike_pass'] = canyon(r, p/np.abs(p).max(), .22, 1.6)
    c = f(raw['cruise'], 'low', 900, 2)
    made['bike_far'] = bed(canyon(r, c, 1.4, 2.4))[0]
    off = raw['off']
    q = np.r_[off, np.zeros((int(5.5*SR), 2))]
    at = 1.4
    while at < 6.4:                                         # the hot exhaust ticks, more and more slowly
        i, m = int(at*SR), 900
        q[i:i+m] += (np.sin(2*np.pi*r.uniform(2600, 5200)*np.arange(m)/SR)*np.exp(-np.arange(m)/95.)*r.uniform(.02, .055))[:, None]
        at += r.uniform(.12, .3)*(1+at*.22)
    made['bike_off'] = q
    lines = [l for l in (out/'sounds.txt').read_text('utf8').splitlines() if not l.startswith('bike_')] if (out/'sounds.txt').exists() else []
    for name, x in made.items():
        x = x*10**((-15-loudest(x))/20)
        save(out/(name+'.wav'), x)
        db, how = VOL[name]
        lines.append(f'{name} {how} vol {10**(db/20):.3f}'.replace('  ', ' '))
        print(f'{name:12s} {len(x)/SR:5.2f} s  peak {np.abs(x).max():.2f}')
    (out/'sounds.txt').write_text('\n'.join(lines)+'\n', 'utf8', newline='\n')


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
