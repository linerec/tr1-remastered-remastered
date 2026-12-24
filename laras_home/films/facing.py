"""Which way a face looks: it is looked at from many sides, and what is mostly seen from behind is turned over; what is seen from both sides gets a second face.
The film's sets want faces that turn left as seen from outside (x right, y up, z away)."""
import hashlib
import math
import os
from pathlib import Path

import numba as nb
import numpy as np


@nb.njit(cache=True, fastmath=True)
def _look(P, F, W, z, who, front, back):
    z[:] = -1e30; who[:] = -1
    for t in range(len(F)):
        a, b, c = F[t]; x0, y0, x1, y1, x2, y2 = P[a, 0], P[a, 1], P[b, 0], P[b, 1], P[c, 0], P[c, 1]
        d = (x1-x0)*(y2-y0)-(x2-x0)*(y1-y0)
        if abs(d) < 1e-9: continue
        i0, i1, j0, j1 = int(max(0., math.floor(min(x0, x1, x2)))), int(min(W-1., math.ceil(max(x0, x1, x2)))), int(max(0., math.floor(min(y0, y1, y2)))), int(min(W-1., math.ceil(max(y0, y1, y2))))
        for j in range(j0, j1+1):
            for i in range(i0, i1+1):
                px, py = i+.5, j+.5; u = ((x1-px)*(y2-py)-(x2-px)*(y1-py))/d; v = ((x2-px)*(y0-py)-(x0-px)*(y2-py))/d; w = 1-u-v
                if u < -1e-4 or v < -1e-4 or w < -1e-4: continue
                q = u*P[a, 2]+v*P[b, 2]+w*P[c, 2]
                if q > z[j, i]: z[j, i] = q; who[j, i] = t
    for j in range(W):
        for i in range(W):
            t = who[j, i]
            if t < 0: continue
            a, b, c = F[t]; d = (P[b, 0]-P[a, 0])*(P[c, 1]-P[a, 1])-(P[c, 0]-P[a, 0])*(P[b, 1]-P[a, 1])
            if d > 0: front[t] += 1
            else: back[t] += 1


CACHE = Path(os.environ.get('TRR_FILM_CACHE', 'build/films/cache'))/'facing'


def out(V, F, W=None, views=30, both=.25):
    """-> F turned right (and doubled where both sides are seen), and which face each came from"""
    V, F = np.asarray(V, float), np.asarray(F, np.int64); W = W or (240 if len(F) < 2500 else 420 if len(F) < 20000 else 800)
    key = CACHE/(hashlib.sha1(np.round(V, 4).astype('<f4').tobytes()+F.tobytes()+repr((W, views, both)).encode()).hexdigest()+'.npy')
    if key.exists(): q = np.load(key); return q[:, :3], q[:, 3]
    c = (V.max(0)+V.min(0))/2; r = np.linalg.norm(V-c, axis=1).max()+1e-6; z, who = np.empty((W, W)), np.empty((W, W), np.int64); f, b = np.zeros(len(F)), np.zeros(len(F))
    for k in range(views):
        y = 1-2*(k+.5)/views; a = k*2.399963; q = math.sqrt(1-y*y); d = np.array([q*math.cos(a), y, q*math.sin(a)]); s = np.cross((0, 1, 0), d); s /= np.linalg.norm(s)+1e-12; u = np.cross(d, s)      # d: towards the eye; s right, u up as seen by it with d towards one: right-handed
        P = np.stack([(V-c)@s, (V-c)@u, (V-c)@d], 1); P[:, :2] = P[:, :2]/r*W/2+W/2; _look(P, F, W, z, who, f, b)
    # front here: turns left in a right-handed view, so its cross product looks to the eye; the sets are left-handed, so there it has to be the other way
    n = f+b; none = n == 0
    if none.any():                                          # never seen: as its neighbours in the list
        i = np.arange(len(F)); known = i[~none]
        if len(known): k = known[np.clip(np.searchsorted(known, i), 0, len(known)-1)]; f, b = np.where(none, f[k], f), np.where(none, b[k], b)
    n = np.maximum(f+b, 1); G = np.where((f >= b)[:, None], F[:, ::-1], F); two = np.minimum(f, b)/n > both; i = np.arange(len(F))
    G, i = np.concatenate([G, G[two][:, ::-1]]), np.concatenate([i, i[two]]); key.parent.mkdir(parents=True, exist_ok=True); np.save(key, np.concatenate([G, i[:, None]], 1)); return G, i


def inner(S, name, B, eye, smooth=20):
    """a Bag of walls, floors and ceilings that are looked at from inside: every face is turned to the point `eye`"""
    for m, (V, F, U, C) in B.out().items():
        n = np.cross(V[F[:, 1]]-V[F[:, 0]], V[F[:, 2]]-V[F[:, 0]]); away = (n*(np.asarray(eye, float)-V[F[:, 0]])).sum(1) > 0; S.mesh(f'{name}_{m}', V, np.where(away[:, None], F[:, ::-1], F), m, smooth_=smooth, tint=None if np.allclose(C, 1) else np.clip(C, 0, 1)**(1/2.2)); S.put(f'{name}_{m}', 0, 0, 0)


def emit(S, name, B, at=(0, 0, 0), yaw=0., smooth=35, put=True, sides=None):
    """a Bag becomes kinds of the set, one a material, all faces looking outwards"""
    names = []
    for m, (V, F, U, C) in B.out().items():
        n = f'{name}_{m}'; blade = m == 'blade'
        G = np.concatenate([F, F[:, ::-1]]) if blade else out(V, F)[0]
        S.mesh(n, V, G, m, smooth_=0 if blade else smooth, tint=None if np.allclose(C, 1) else np.clip(C, 0, 1)**(1/2.2), **({'N': np.tile((0., 1., 0.), (len(V), 1))} if blade else {})); names.append(n)
        if put: S.put(n, at[0], at[1], at[2], yaw=yaw)
    return names
