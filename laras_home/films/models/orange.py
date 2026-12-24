"""The orange she did not declare, half peeled, for before_khamoon.film (27 and its short form). Lies in her left hand (held.py's axes: y up the forearm, the palm looks to +x)."""
import math

import numpy as np

from carpentry import Work
from setkit import tiling

SIDE = 256
R = .037


def build(M):
    n = SIDE
    a, b = tiling(n, 5, 1.2, 14, 120), tiling(n, 8, 1.8, 1, 30)
    M.material('peel', np.clip(np.array([214, 104, 18], np.float32)*(1+.10*a[..., None]+.07*b[..., None]), 0, 255).astype(np.uint8), high=np.clip(.5+.4*a, 0, 1), rough=.42, relief=.0006, metres=.08)
    M.material('fruit', (.93, .55, .22), rough=.36)
    M.material('white', (.90, .82, .66), rough=.9)
    c = np.array([.038, -.045, .006])
    w, f = Work(), Work()
    t, p = np.linspace(0, math.pi, 25), np.linspace(0, math.tau, 41)
    T, Q = np.meshgrid(t, p, indexing='ij')
    ribs = R*.93*(1-.055*np.abs(np.cos(Q*5))**10*np.sin(T))   # ten pieces, a groove between any two
    top = Q*0+1.35+.22*np.sin(Q*3+1)+.10*np.sin(Q*7)          # where the peel ends, torn

    def ball(r, keep, mat, out=1):
        V = c+np.stack([r*np.sin(T)*np.cos(Q), r*np.cos(T), r*np.sin(T)*np.sin(Q)], -1)
        i, j = np.meshgrid(np.arange(24), np.arange(40), indexing='ij')
        ok = keep[:-1, :-1]
        a_ = (i*41+j)[ok]
        F = np.concatenate([np.stack([a_, a_+1, a_+42], 1), np.stack([a_, a_+42, a_+41], 1)])
        F = F if out > 0 else F[:, ::-1]
        W = V.reshape(-1, 3)
        d = -np.einsum('ij,ij->i', np.cross(W[F[:, 1]]-W[F[:, 0]], W[F[:, 2]]-W[F[:, 0]]), W[F].mean(1)-c)
        if (d.sum() < 0) == (out > 0):
            F = F[:, ::-1]
        f.add(W, F, mat)
    ball(ribs, T < 9, 'fruit')
    ball(R+0*T, T > top, 'peel')
    ball(R*.955+0*T, T > top, 'white', -1)
    # the strip that hangs down from it
    u = np.linspace(0, 1, 26)
    x = c[0]+R*np.sin(1.4)*np.cos(.5+u*2.4)*(1+.10*u)
    z = c[2]+R*np.sin(1.4)*np.sin(.5+u*2.4)*(1+.10*u)
    y = c[1]+R*np.cos(1.4)+.004-u*.075
    wide = .013*(1-.55*u)
    L = np.stack([np.stack([x, y+wide/2, z], 1), np.stack([x*1.0+.003*np.sin(u*9), y-wide/2, z], 1)], 1).reshape(-1, 3)
    k = np.arange(25)*2
    F = np.concatenate([np.stack([k, k+2, k+3], 1), np.stack([k, k+3, k+1], 1)])
    f.add(L, F, 'peel')
    f.add(L+np.array([.0009, 0, 0]), F[:, ::-1], 'white')
    f.into_model(M, smooth_=50)
