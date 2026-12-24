"""Half a metre of the lift's cable where the flame eats it, for before_folly.film: six strands laid round a core. Clip `burn`, 8 s: one after another they part
and spring away, the last at 7.6 s. 0 the lower end, the flame at .25.
"""
import math

import numpy as np

from setkit import tube

SIDE = 512
LONG, HOT, R, r = .5, .25, .0125, .0072
SNAP = (2.6, 3.4, 4.3, 5.0, 5.9, 7.62)                      # when each strand goes, seconds
FPS, N, SEG = 15., 121, 44


def halves(k, t):
    """Middle lines of strand k below and above the flame at second t."""
    out = []
    since = t-SNAP[k]
    for up in (0, 1):
        s = np.linspace(0, 1, SEG//2)
        y = HOT*s if not up else LONG-(LONG-HOT)*s           # from the fast end to the flame
        a = k*math.tau/6+y/LONG*math.tau*2.2
        c = np.stack([R*np.cos(a), y, R*np.sin(a)], 1)
        if since > 0:
            much = (1-math.exp(-since*7))*(1+.35*math.exp(-since*3)*math.sin(since*31))
            free = np.clip((s-.55)/.45, 0, 1)**1.6           # the loose end curls outwards and back
            b = k*math.tau/6+HOT/LONG*math.tau*2.2+(.5 if up else -.4)
            out_ = np.array([math.cos(b), 0, math.sin(b)])
            c = c+free[:, None]*much*(out_*(.030+.012*((k*7) % 5)/4)+np.array([0, .022 if up else -.022, 0]))
            c = c+(free**3)[:, None]*much*np.array([0, .030 if up else -.034, 0])
        if since > 0 and k == 5 and up:
            c[:, 1] += .9*max(0, since-.05)**1.5*12
        out.append(c)
    return out


def build(M):
    M.material('wire', (.20, .20, .21), rough=.35, metal=.8)
    M.material('hot', (1., .16, .035), rough=.6, emit=1.7)
    M.material('white', (1., .62, .30), rough=.6, emit=5.)
    rad = np.full(SEG//2, r)
    rad[-1] *= .55
    first, frames = [], []
    for f in range(N):
        frames.append(np.concatenate([tube(c, rad, 7)[0] for k in range(6) for c in halves(k, f/FPS)]))
    at = 0
    for k in range(6):
        for c in halves(k, 0.):
            V, F = tube(c, rad, 7)
            y = V[F].mean(1)[:, 1]
            d = np.abs(y-HOT)
            for name, keep in (('white', d < .018), ('hot', (d >= .018) & (d < .075)), ('wire', d >= .075)):
                if keep.any():
                    first.append((name, at+F[keep]))
            at += len(V)
    V0 = frames[0]
    order = []                                                # each material its own corners, in the order the shapes want them
    for name in ('wire', 'hot', 'white'):
        G = np.concatenate([g for n, g in first if n == name])
        u, back = np.unique(G, return_inverse=True)
        M.mesh(V0[u], back.reshape(-1, 3), name, uv=np.zeros((len(u), 2)), smooth_=80)
        order.append(u)
    order = np.concatenate(order)
    M.shapes('burn', np.array([v[order] for v in frames]), fps=FPS)
