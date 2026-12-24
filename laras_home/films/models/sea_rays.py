"""Daylight that comes down through a sea, for before_khamoon.film 22: broad soft shafts, brighter above, all from one side, each its own width. 0 in the middle of the ground. Clip: sway (they lean and fade into each other, 8 s)."""
import math

import numpy as np

from modelkit import BOTH_SIDES, GLOW, SOFT
from setkit import smooth, tiling

SIDE = 512


def build(M):
    n = SIDE
    v, u = np.mgrid[0:n, 0:n]
    u, v = (u+.5)/n*2-1, (v+.5)/n                            # v 0 above
    fine = tiling(n, 91, 2.2, 1, 24, (1., .04))              # streaks that run down it
    a = np.exp(-(u/.42)**2)*(1-smooth(np.abs(u), .72, .98))*(1+.35*fine)*(1-smooth(v, .30, 1.))*smooth(v, 0, .06)
    M.material('ray', np.broadcast_to(np.array([.55, .93, .86]), (n, n, 3)).copy(), rough=1., emit=1.5, alpha=np.clip(a*.24, 0, 1), flags=GLOW | SOFT | BOTH_SIDES)
    r = np.random.default_rng(12)
    lean = np.array([.34, 1., -.22])                         # the way to the light
    for k in range(11):
        x, z, w, h = r.uniform(-26, 34), r.uniform(8, 60), r.uniform(1.6, 5.2), r.uniform(34, 52)
        foot, top = np.array([x, -1., z]), np.array([x, -1., z])+lean*h
        s = np.array([w, 0, .15*w])
        M.mesh(np.array([foot-s*.62, foot+s*.62, top+s, top-s]), [(0, 1, 2), (0, 2, 3)], 'ray', uv=[(.003, .997), (.997, .997), (.997, .003), (.003, .003)], smooth_=0)
    rest = np.concatenate([q['p'] for q in M.v])
    t = np.arange(8*8)/8.
    ph = np.repeat(r.uniform(0, math.tau, 11), 4)
    F = np.repeat(rest[None], len(t), 0)
    up = np.clip((rest[:, 1]+1)/40, 0, 1.4)
    F[:, :, 0] += up*(1.5*np.sin(t[:, None]*math.tau/8+ph))
    M.shapes('sway', F, fps=8., loop=True)
