"""What is white on the river under the shelf of `redcanyon`: lace round every boulder with a tail downstream, a hem along both banks, streaks that run with the water (to +z).
0 0 0 as the set's. Clip: run (the streaks drift, 1.3 m a second, 12 s)."""
import importlib.util
import math
from pathlib import Path

import numpy as np

from modelkit import BOTH_SIDES, SOFT
from painted import height_map
from setkit import smooth, tiling

SIDE = 512


def the_set():
    q = importlib.util.spec_from_file_location('redcanyon_set', Path(__file__).parent.parent/'sets'/'redcanyon.py')
    m = importlib.util.module_from_spec(q)
    q.loader.exec_module(m)
    return m


def lace(seed, dense):
    """Foam: a net of bubbles that tears; `dense` (0..1, n) says how closed it is from row to row (the picture's v)."""
    a, b, c = tiling(SIDE, seed, 1.5, 5, 60), tiling(SIDE, seed+1, 1.2, 14, 200), tiling(SIDE, seed+2, 2.4, 1, 8)
    net = np.exp(-(a/.36)**2)+.65*np.exp(-(b/.30)**2)
    pic = height_map('sea_foam', SIDE)                       # the drawn one, where it is there
    if pic is not None:
        net = np.roll(pic, seed*37, 1)*1.5
    k = net*.62+.30*c+dense[:, None]*1.25-.72
    return np.clip(smooth(k, .0, .55), 0, 1)


def build(M):
    K = the_set()
    v = (np.arange(SIDE)+.5)/SIDE
    white = np.broadcast_to(np.array([.80, .86, .84]), (SIDE, SIDE, 3))
    M.material('hem', colour=white, alpha=lace(5, np.clip(1.05*(1-v)**1.2, 0, 1))*(1-smooth(v, .8, .99))[:, None]*.62, rough=.9, emit=.10, flags=SOFT | BOTH_SIDES)
    u = v[None, :]
    a = lace(11, np.exp(-((v-.5)/.20)**2)*.9)*np.exp(-((v[:, None]-.5)/.26)**2)*smooth(u, .01, .22)*(1-smooth(u, .55, .98))
    M.material('streak', colour=white, alpha=np.clip(a*.34, 0, 1), rough=.9, emit=.10, flags=SOFT | BOTH_SIDES)
    r = np.random.default_rng(6)
    y = K.SEA+.06
    still, runs = M.bone('b_still'), M.bone('b_runs')

    def strip(I, O, rep, bone, mat='hem'):
        """Between two lines of places (x, z); u along them, v from the inner to the outer."""
        n = len(I)
        V = np.concatenate([np.stack([I[:, 0], np.full(n, y), I[:, 1]], 1), np.stack([O[:, 0], np.full(n, y-.02), O[:, 1]], 1)])
        t = np.linspace(0, 1, n)*rep+(r.random() if mat == 'hem' else 0)
        uv = np.concatenate([np.stack([t, 0*t+.004], 1), np.stack([t, 0*t+.996], 1)])
        i = np.arange(n-1)
        F = np.concatenate([np.stack([i, i+n, i+1], 1), np.stack([i+1, i+n, i+n+1], 1)])
        if np.cross(V[F[0, 1]]-V[F[0, 0]], V[F[0, 2]]-V[F[0, 0]])[1] < 0:
            F = F[:, ::-1]
        M.mesh(V, F, mat, uv=uv, bone=bone, smooth_=0)
    for x, z, k, _, _ in K.boulders():
        if abs(x-447) < 4 and -30 < z < 14:                  # its tail would lie before the lens of 14
            continue
        w = np.linspace(0, math.tau, 41)
        tail = 1+3.0*np.clip(np.cos(w), 0, 1)**2.5*r.uniform(.7, 1.5)
        q = .30*k*(1+.12*np.sin(w*3+x))
        e = 1.05*k*(1+.20*np.sin(w*2+z)+.10*np.sin(w*5+x))
        strip(np.stack([x+q*np.sin(w), z+q*np.cos(w)], 1), np.stack([x+e*np.sin(w), z+e*np.cos(w)*tail], 1), max(2, round(2.2*k)), still)
    z = np.arange(-130., 140., 1.5)                          # the banks: where the land comes out of the water
    for lo, hi in ((430., 453.), (453., 480.)):
        X = np.linspace(lo, hi, 120)
        H = K.height(X[None], z[:, None])
        wet = H < K.SEA
        x = np.where(wet.any(1), X[wet.argmax(1)] if lo < 440 else X[len(X)-1-wet[:, ::-1].argmax(1)], np.nan)
        s = 1 if lo < 440 else -1
        wide = 1.1+.7*np.sin(z*.31+lo)+.5*np.sin(z*.83)
        ok = np.isfinite(x)
        strip(np.stack([x-s*.8, z], 1)[ok], np.stack([x+s*np.maximum(wide, .35), z], 1)[ok], 70, still)
    n = 0
    while n < 90:
        x, z0 = r.uniform(437, 470), r.uniform(-125, 110)
        if K.height(x, z0) > K.SEA-1 or (abs(x-447) < 4 and -22 < z0 < 14):          # none before the lens of 14
            continue
        n += 1
        long_, wide = r.uniform(2.0, 8.0), r.uniform(.16, .52)
        t = np.linspace(0, 1, 11)
        c = np.stack([x+.10*long_*np.sin(t*4+n), z0+long_*t], 1)
        strip(c-[wide, 0], c+[wide, 0], 1, runs, 'streak')
    t = np.arange(12*12)/12
    o = np.tile(np.array(M.rest, float), (len(t), 1, 1))
    o[:, 2, 2] += 1.3*t
    M.clip('run', o, 12)
