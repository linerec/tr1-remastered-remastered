"""Coast sounds made by code: surf, wind, geese and gulls in the form coastsnd.py takes:   python -B -I run.py sound_coast OUT_FOLDER

Mono, 44.1 kHz, sixteen bits. The four surfs and winds are loops without a seam. Their loudness (K-weighted) is what the volumes in
the level's sound details were tuned to.
"""
import math
import os
import sys

import numpy as np

import sound_kit as kit
from sound_kit import bp, drift, dust, ease, high, hump, low, put, shape, sweep
from sound_long import unit
from sound_short import cry, gull_laugh, gull_long, gull_mew, late

SR = 44100
# name: (loudness of the whole clip, its peak may not pass -1 dB)
LOUD = dict(surf_beach=-17.2, surf_rocks=-18.6, wind=-21.2, geese_a=-21., geese_b=-22.6, gull_a=-17.3, gull_b=-17.3, gull_c=-16., surf_far=-20.7)


def noise(r, n, f):
    return unit(shape(r.standard_normal(n), SR, f))


def surf_beach(r):
    """Waves on sand and shingle, seven seconds or so from one to the next: the fall, the rush up, the long hiss back."""
    n = int(33*SR)
    x = noise(r, n, lambda f: f**-.5*low(f, 800, 1)*high(f, 50, 2))*.35
    at = 0.
    while at < 31.5:
        d, big = r.uniform(5.2, 8.6), r.uniform(.55, 1.)
        m = int((d+3)*SR)
        t = np.arange(m)/SR
        fall_ = ease(t/1.1)*np.exp(-np.maximum(t-1.1, 0)/.8)
        rush = ease((t-.9)/.9)*np.exp(-np.maximum(t-2.0, 0)/1.3)
        back = ease((t-2.6)/1.4)*np.exp(-np.maximum(t-4.0, 0)/1.5)
        a = noise(r, m, lambda f: hump(f, 210, 1.2))*fall_*1.1
        b = sweep(r.standard_normal(m), SR, 380+2100*rush, .7, 0)
        c = shape(dust(r, m, SR, 5200*back+1, 1, 3.), SR, lambda f: hump(f, 3200, .9))
        put(x, (a+unit(b)*rush*1.2+unit(c)*back*.42)*big, at*SR)
        at += d
    return x


def surf_rocks(r):
    """Against the cliff's foot: it booms in the clefts, breaks, and comes down again as rain."""
    n = int(33*SR)
    x = noise(r, n, lambda f: f**-.7*low(f, 500, 1)*high(f, 35, 2))*.55
    at = 0.
    while at < 32:
        d, big = r.uniform(2.6, 5.6), r.uniform(.3, 1.)
        m = int(4.6*SR)
        t = np.arange(m)/SR
        boom = noise(r, m, lambda f: hump(f, 72, .9))*ease(t/.10)*np.exp(-np.maximum(t-.1, 0)/.65)*1.7
        crash = sweep(r.standard_normal(m), SR, 300+2600*np.exp(-t/.5), .7, 0)
        spray = shape(dust(r, m, SR, 3000*ease((t-.35)/.3)*np.exp(-np.maximum(t-.7, 0)/.8)+1, 1, 3), SR, lambda f: hump(f, 3600, .9))
        put(x, (boom+unit(crash)*ease(t/.06)*np.exp(-t/.55)*1.1+unit(spray)*.30*ease((t-.3)/.2)*np.exp(-np.maximum(t-.8, 0)/.8))*big, at*SR)
        at += d
    return x


def wind(r):
    """Over short grass and an edge: gusts of ten seconds, and the edge hums a little."""
    n = int(40*SR)
    g = np.clip(1+.55*drift(r, n, SR, .12)+.25*drift(r, n, SR, .5), .25, 3)
    x = noise(r, n, lambda f: f**-.6*low(f, 700, 1)*high(f, 45, 2))*g**1.3
    x += unit(sweep(r.standard_normal(n), SR, 330*g**.4, 3., 1))*g**1.8*.30
    return x+noise(r, n, lambda f: hump(f, 2600, .9))*g**1.8*.10


def surf_far(r):
    n = int(36*SR)
    g = np.clip(1+.35*drift(r, n, SR, .10)+.15*drift(r, n, SR, .35), .35, 2.2)
    return noise(r, n, lambda f: f**-.8*low(f, 260, 1)*high(f, 40, 2))*g+noise(r, n, lambda f: hump(f, 700, 1.))*.10*g**2


HONK = (.8, 1., .95, .8, .55, .4, .28, .18, .1)


def geese(r, seconds, many):
    """Greylags in a line, going over: every one of them says where it is, in two notes that break upward."""
    n = int(seconds*SR)
    x = np.zeros(n)
    for _ in range(many):
        f, t, a = r.uniform(400, 560), r.uniform(0, 1.2), r.uniform(.3, 1.)
        while t < seconds-.6:
            d = r.uniform(.16, .26)
            s = cry(r, SR, ((0, f*.8, 0), (.02, f, .8), (d*.45, f*1.04, .7), (d*.55, f*1.45, 1.), (d*.9, f*1.35, .7), (d, f, 0)), (1250, .9), HONK, .30, 55, .20)
            x = late(x, np.tanh(s*1.6), t, a*r.uniform(.6, 1.), SR)[:n]
            t += d+r.gamma(3, .32)
    t = np.arange(n)/SR
    u = (t-seconds*.5)/(seconds*.27)                        # they come and go
    return bp(x, SR, 300, 6000, 1)*np.exp(-u*u)


def make(name):
    r = np.random.default_rng((zlib_crc(name), 7))
    if name == 'geese_a' or name == 'geese_b':
        x = geese(r, 16. if name[-1] == 'a' else 14., 11 if name[-1] == 'a' else 7)
    elif name.startswith('gull_'):
        # Two voices and a pause: the cliff's own family, on the same notes as the city's
        i = 'abc'.index(name[-1])
        x = np.zeros(100)
        for k, (f, j, at) in enumerate((((gull_long, 1, 0), (gull_mew, 2, 4.4)), ((gull_mew, 1, 0), (gull_laugh, 2, 2.), (gull_mew, 4, 3.6)), ((gull_laugh, 0, 0), (gull_long, 3, 1.7)))[i]):
            y, sr = f(np.random.default_rng((i, k, 5)), j)
            m = int(len(y)*SR/sr)
            x = late(x, np.interp(np.arange(m)*sr/SR, np.arange(len(y)), y)/(np.abs(y).max()), at, 1. if k == 0 else .6, SR)
    else:
        x = {'surf_beach': surf_beach, 'surf_rocks': surf_rocks, 'wind': wind, 'surf_far': surf_far}[name](r)
    x = x-x.mean()
    x = x*kit.db(LOUD[name]-kit.loudness(x, SR, True))
    top = np.abs(x).max()
    if top > .89:                                           # the crest is rounded, not the whole turned down
        x = np.where(np.abs(x) < .6, x, np.sign(x)*(.6+.29*np.tanh((np.abs(x)-.6)/.29)))
    return x


def zlib_crc(s):
    import zlib
    return zlib.crc32(s.encode())


def main(out):
    os.makedirs(out, exist_ok=True)
    for name in LOUD:
        x = make(name)
        kit.wav(os.path.join(out, name+'.wav'), x, SR)
        print(f'{name:11s} {len(x)/SR:5.1f} s  {kit.loudness(x, SR, True):6.1f} dB  peak {20*math.log10(np.abs(x).max()):5.1f}  seam {kit.seam(x):.2f}  '
              + ' '.join(f'{v:3.0f}' for v in kit.bands(x, SR)), flush=True)


if __name__ == '__main__':

    main(sys.argv[1])
