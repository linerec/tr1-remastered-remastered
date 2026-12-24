"""What falls when the third is thrown out of the sky, for before_khamoon.film: a head white with heat, a tail of fire along its way that thins and tears, smoke behind that.
0 the head's middle; it flies towards +z when the mark's yaw points there. Clips: fall (22 degrees down, 3 s over and over), strike (64 degrees down, .8 s: it grows as it comes). Spot: head."""
import math

import numpy as np

from modelkit import BOTH_SIDES, GLOW, SOFT
from setkit import smooth, tiling

SIDE = 512
FIRE, SMOKE = 640., 1150.                                    # metres of each


def band(n, seed, torn):
    """Along u from the head (0) to the end (1), across v: streaks that run with it, torn towards the end."""
    u, v = np.meshgrid((np.arange(n)+.5)/n, (np.arange(n)+.5)/n*2-1)
    a, b = tiling(n, seed, 1.6, 2, 90, (1., .10)), tiling(n, seed+1, 1.5, 4, 160, (1., .22))
    wide = .30+.55*np.sqrt(u)
    body = np.exp(-(v/wide)**2*2.2)
    k = body*(1-smooth(np.abs(v), .82, .99))
    return u, v, np.clip(k*(1+.55*a+.30*b)-torn*u*(.55-.45*a), 0, 1)


def build(M):
    n = SIDE
    r = np.hypot(*np.meshgrid(np.linspace(-1, 1, n), np.linspace(-1, 1, n)))
    M.material('head', np.broadcast_to(np.array([1., .95, .84]), (n, n, 3)).copy(), rough=1., emit=16., alpha=np.clip(1.1*np.exp(-(r/.20)**2)+.34*np.exp(-(r/.40)**2)+.10*np.exp(-(r/.75)**2), 0, 1)*(1-smooth(r, .70, .98)), flags=GLOW | BOTH_SIDES | SOFT)
    u, v, k = band(n, 5, .75)
    hot = np.clip(1-u*1.9, 0, 1)[..., None]*np.clip(k*1.4, 0, 1)[..., None]
    c = np.array([1., .24, .03])*(1-hot)+np.array([1., .88, .62])*hot
    M.material('fire', np.clip(c, 0, 1), rough=1., emit=7., alpha=np.clip(k*1.25, 0, 1)*(1-smooth(u, .55, 1.))*smooth(u, 0, .015), flags=GLOW | BOTH_SIDES | SOFT)
    u, v, k = band(n, 15, .40)
    M.material('smoke', np.clip(np.array([.060, .045, .050])*(1+.35*k[..., None]), 0, 1), rough=1., alpha=np.clip(k*.75, 0, 1)*smooth(u, .10, .30)*(1-smooth(u, .60, 1.)), flags=BOTH_SIDES | SOFT)
    V, F, m, uv = [], [], [], []

    def sheet(mat, length, r0, r1, turn, start=0.):
        """A ribbon in the axis, 16 pieces long, its two edges `r0` to `r1` away."""
        t = np.linspace(0, 1, 17)
        e = np.array([math.cos(turn), math.sin(turn), 0])
        w = r0+(r1-r0)*t**.7
        P = np.concatenate([np.stack([-e[0]*w, -e[1]*w, start-length*t], 1), np.stack([e[0]*w, e[1]*w, start-length*t], 1)])
        i = np.arange(16)
        f = np.concatenate([np.stack([i, i+17, i+18], 1), np.stack([i, i+18, i+1], 1)])
        q = np.concatenate([np.stack([.002+.996*t, 0*t+.003], 1), np.stack([.002+.996*t, 0*t+.997], 1)])
        M.mesh(P, f, mat, uv=q, smooth_=0)
    for i in range(3):
        sheet('smoke', SMOKE, 10, 58, math.pi*i/3+.3, -70.)
    for i in range(4):
        sheet('fire', FIRE, 11, 17, math.pi*i/4, 7.)
    for a in range(3):                                       # the head: three discs through its middle
        q = np.array([(-1, -1), (1, -1), (1, 1), (-1, 1)])*30.
        P = np.stack([(q[:, 0], q[:, 1], 0*q[:, 0]), (q[:, 0], 0*q[:, 0], q[:, 1]), (0*q[:, 0], q[:, 0], q[:, 1])][a], 1)
        M.mesh(P, [(0, 1, 2), (0, 2, 3)], 'head', uv=[(0, 0), (1, 0), (1, 1), (0, 1)], smooth_=0)
    rest = np.concatenate([q['p'] for q in M.v])
    rng = np.random.default_rng(4)
    ph = rng.uniform(0, math.tau, 6)

    def shape(t, down, size, long_):
        """It shivers across its way, more the further behind; then it is tipped and sized."""
        s = np.clip(-rest[:, 2]/FIRE, 0, 2)
        P = rest.copy()
        for a, k in ((0, 0), (1, 3)):
            P[:, a] += s*(5*np.sin(s*7-t*19+ph[k])+3*np.sin(s*15-t*31+ph[k+1])+9*np.sin(s*2.5-t*6+ph[k+2]))
        P[:, 2] = np.where(P[:, 2] < 0, P[:, 2]*long_, P[:, 2])
        P = P*size
        c, z = math.cos(math.radians(down)), math.sin(math.radians(down))
        return np.stack([P[:, 0], P[:, 1]*c-P[:, 2]*z, P[:, 1]*z+P[:, 2]*c], 1)
    fps = 24
    M.shapes('fall', np.array([shape(i/fps, 22., .9+.25*i/72, .55+.55*i/72) for i in range(72)]), fps=float(fps))
    M.shapes('strike', np.array([shape(i/fps, 64., .7+1.5*(i/20)**1.6, .8+.5*i/20) for i in range(21)]), fps=float(fps))
    M.spot('head', at=(0, 0, 0))
