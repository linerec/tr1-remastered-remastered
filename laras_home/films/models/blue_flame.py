"""The flame of the blowtorch once it burns blue: a short white tongue in a long, see-through violet one. 0 the nozzle, it goes along +z. Clip `burn` (goes on)."""
import math

import numpy as np

from setkit import fbm

SIDE = 256


def tongue(long, wide, t, seed, n=22, k=14):
    s = np.linspace(0, 1, n)
    r = wide*(np.sin(np.clip(s, 0, 1)**.55*math.pi)**.8*(1-.35*s)+.10*(1-s))
    a = np.linspace(0, math.tau, k)
    S, A = np.meshgrid(s, a, indexing='ij')
    lick = 1+.16*fbm(np.cos(A)*1.4+seed, S*5-t*6., 3, seed)
    x = r[:, None]*lick*np.cos(A)+.030*long*S**2*math.sin(t*math.tau*2+seed)
    y = r[:, None]*lick*np.sin(A)+.022*long*S**2*math.cos(t*math.tau*3+seed)
    z = long*S*(1+.05*math.sin(t*math.tau*2+seed*2))
    return np.stack([x, y, z], -1).reshape(-1, 3)


def build(M):
    n = SIDE
    v = (np.arange(n)/(n-1))[:, None]*np.ones((1, n))         # 0 the nozzle, 1 the tip
    fade = np.clip(1-v, 0, 1)**1.2*np.clip(v*14, 0, 1)
    M.material('core', np.broadcast_to(np.array([.86, .94, 1.]), (n, n, 3)).copy(), rough=1., emit=14., alpha=np.clip(fade*2.2, 0, 1), flags=32)
    c = np.stack([.16+.35*v, .30+.12*v, 1.-.12*v], -1)
    M.material('mantle', c, rough=1., emit=2.2, alpha=fade*.30, flags=32)
    parts = [('core', .062, .0032, 3), ('mantle', .155, .0105, 5), ('mantle', .100, .0070, 9)]       # a needle of 6 cm in a pale sleeve of 15 (DIRECTOR)
    k, m = 14, 22
    i, j = np.meshgrid(np.arange(m-1), np.arange(k-1), indexing='ij')
    a = (i*k+j).ravel()
    F = np.concatenate([np.stack([a, a+1, a+k+1], 1), np.stack([a, a+k+1, a+k], 1)])
    uv = np.stack(np.meshgrid(np.linspace(0, 1, m), np.linspace(0, 1, k), indexing='ij')[::-1], -1).reshape(-1, 2)
    for name, l, w, s in parts:
        M.mesh(tongue(l, w, 0., s), np.concatenate([F, F[:, ::-1]]), name, uv=uv)
    M.shapes('burn', np.array([np.concatenate([tongue(l, w, q/24., s) for _, l, w, s in parts]) for q in range(24)]), fps=24., loop=True)
    M.spot('tip', at=(0, 0, .12))
