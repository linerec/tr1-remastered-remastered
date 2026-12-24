"""The skin of rock over the gold, in slabs. Whole it is the hill of sets/island.py; it bursts from the top down, and three of the slabs
come very near the lens of pyramid.film. Clips: whole, burst (9 s; from 9 on nothing is left of it)."""
import math

import numpy as np

import flying
from setkit import fbm, load, smooth

SIDE = 1024
isle = load('island')
STEP = 2.7
LENS = np.array([42.8, 7.7, -176.])                                  # pyramid.film


def build(M):
    q = isle.strata()
    M.material('rock', colour=q['colour'], high=q['high'], rough=q['rough'], relief=q['relief'], metres=7.)
    q = isle.sand()
    M.material('sand', colour=q['colour'], high=q['high'], rough=q['rough'], relief=q['relief'], metres=7.)
    u = np.arange(-150, 150+STEP, STEP)
    X, Z = np.meshgrid(u, u, indexing='ij')
    r = np.random.default_rng(8)
    J = r.uniform(-.3, .3, X.shape+(2,))*STEP
    X, Z = X+J[..., 0], Z+J[..., 1]
    Y = isle.height(X, Z, True)+.12
    o = isle.open_(X, Z)
    n = len(u)
    i, j = np.meshgrid(np.arange(n-1), np.arange(n-1), indexing='ij')
    a, b, c, d = i*n+j, (i+1)*n+j, (i+1)*n+j+1, i*n+j+1
    F = np.concatenate([np.stack([a, b, c], -1).reshape(-1, 3), np.stack([a, c, d], -1).reshape(-1, 3)])      # counter-clockwise from above, x right, z away
    P = np.stack([X, Y, Z], -1).reshape(-1, 3)
    w = o.reshape(-1)
    bare = np.asarray(isle.height(X, Z), float).reshape(-1)              # what lies there when the skin is gone
    F = F[(w[F] > .02).any(1) & ((P[F][:, :, 1]-bare[F]).max(1) > .5)]
    # Its outer edge dips into the sand: no step and no line where the skin begins.
    e = np.concatenate([F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]])
    code = e.min(1)*len(P)+e.max(1)
    k, many = np.unique(code, return_counts=True)
    edge = np.zeros(len(P), bool)
    once = np.isin(code, k[many == 1])
    edge[e[once].ravel()] = True
    P[edge, 1] = np.minimum(P[edge, 1]-.25, bare[edge]-.25)
    # Slabs: every triangle goes to the nearest of so many seeds; borders are ragged by a noise.
    mid = P[F].mean(1)
    seeds = [mid[r.integers(len(mid))]]
    while len(seeds) < 200:                                           # far from one another
        k = mid[r.integers(0, len(mid), 40)]
        seeds.append(k[np.argmax(np.min(np.linalg.norm(k[:, None]-np.array(seeds)[None], axis=2), 1)*r.uniform(.45, 1, 40))])
    seeds = np.array(seeds)
    m2 = mid+3.2*np.stack([fbm(mid[:, 0]*.12, mid[:, 2]*.12, 3, 61+k) for k in range(3)], -1)
    # Three sizes: sixteen great blocks (none over some 25 m: a larger one hangs in the air like a cloth), some fifty as large as a house, the rest a room or less.
    size = np.r_[np.full(16, 1.95), np.full(56, 1.15), np.full(len(seeds)-72, .62)]
    own = np.argmin(np.linalg.norm(m2[:, None]-seeds[None], axis=2)/size, 1)
    centre, spin, speed, delay, wide = [], [], [], [], []
    view = LENS*[1, 0, 1]/np.linalg.norm(LENS[[0, 2]])
    aside = np.array([view[2], 0, -view[0]])                       # across the lens' way: that is where they make room
    for k in range(len(seeds)):
        f = F[own == k]
        if not len(f):
            continue
        used, back = np.unique(f, return_inverse=True)
        f = back.reshape(-1, 3)
        top = P[used]
        nrm = np.zeros_like(top)
        fn = -np.cross(top[f[:, 1]]-top[f[:, 0]], top[f[:, 2]]-top[f[:, 0]])
        for e in range(3):
            np.add.at(nrm, f[:, e], fn)
        nrm /= np.maximum(np.linalg.norm(nrm, axis=1, keepdims=True), 1e-9)
        out = nrm.mean(0)
        out /= np.linalg.norm(out)
        area = np.linalg.norm(np.cross(top[f[:, 1]]-top[f[:, 0]], top[f[:, 2]]-top[f[:, 0]]), axis=1).sum()/2
        across = math.sqrt(area)
        deep = np.clip(across*r.uniform(.30, .48), 1.2, 10.)          # blocks, not plates
        heavy = float(np.clip((across-5)/16, 0, 1))
        mean = top.mean(0)
        low = top-nrm*deep*(.45+.55*r.random((len(top), 1)))-(top-mean)*.22           # narrower behind: broken stone
        V = [top[f].reshape(-1, 3)]
        N0 = [np.repeat(nrm[f].reshape(-1, 3), 1, 0)]
        V.append(low[f[:, ::-1]].reshape(-1, 3))
        N0.append(None)
        edges = np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]])
        key = {}
        for p, q_ in edges:
            key[(p, q_)] = key.get((p, q_), 0)+1
        rim = [(p, q_) for p, q_ in edges if (q_, p) not in key]
        S = []
        for p, q_ in rim:
            S += [low[p], low[q_], top[q_], low[p], top[q_], top[p]]
        V.append(np.array(S))
        name = M.bone(f's{k}', at=mean)
        for part, (v, nn) in enumerate(zip(V, N0+[None])):
            fl = np.arange(len(v)).reshape(-1, 3)
            fn = -np.cross(v[fl[:, 1]]-v[fl[:, 0]], v[fl[:, 2]]-v[fl[:, 0]])
            fn /= np.maximum(np.linalg.norm(fn, axis=1, keepdims=True), 1e-9)
            face = np.repeat(fn, 3, 0)
            ax = np.argmax(abs(face), 1)
            uv = np.where((ax == 0)[:, None], v[:, [2, 1]], np.where((ax == 1)[:, None], v[:, [0, 2]], v[:, [0, 1]]))*np.array([1, -1])/7.
            N = nn if nn is not None else face
            if part == 0:                                                # above it is what the hill is there: sand below, layers of rock higher up
                g = (v[fl].mean(1), nn[fl].mean(1))
                st = isle.stony(g[0][:, 0], g[0][:, 2], np.clip(g[1][:, 1], 0, 1)) > .42-.32*heavy      # a great block is stone all round: pale sand on it would outshine the gold
                for mat, on in (('rock', st), ('sand', ~st)):
                    if on.any():
                        c = fl[on].reshape(-1)
                        M.mesh(v[c], np.arange(len(c)).reshape(-1, 3), mat, uv=uv[c], bone=name, N=N[c])
            else:
                M.mesh(v, fl, 'rock', uv=uv, bone=name, N=N, ao=np.full(len(v), .7))
        centre.append(mean); 
        push = out*np.array([1, .3, 1])
        rr = np.linalg.norm(mean[[0, 2]])
        off = float(mean@aside)
        part = aside*(1 if off > 0 else -1)*r.uniform(9, 17)*min(1, .45+abs(off)/40)
        speed.append(push*r.uniform(17, 34)*(1-.72*heavy)+part*(1+.35*heavy)+np.array([0, r.uniform(10, 27)*(1.25-rr/200)*(1-.45*heavy), 0])+r.normal(size=3)*3.*(1-.7*heavy))
        # The sand of the lower slopes does not fly like stone: it breaks where it lies and goes down into its own dust.
        low_ = 1-.82*float(smooth(np.array(rr), 80, 112)); speed[-1] = speed[-1]*[low_, .55*low_+.45*low_**2, low_]
        spin.append([*r.normal(size=3), r.uniform(.14, .7)*(1-.86*heavy)*(.4+.6*low_)])
        wide.append(across)
        delay.append(.02+rr*.0085+r.uniform(0, .12))
    centre, speed, spin, delay, wide = np.array(centre), np.array(speed), np.array(spin), np.array(delay), np.array(wide)
    print('blocks', len(wide), 'across', np.percentile(wide, (5, 50, 90, 100)).round(1))
    # Three slabs on the lens' side of the hill: past it at the left, over it, past it at the right.
    side = np.argsort(np.linalg.norm(centre-np.array([14, 48, -40]), axis=1)+np.where(wide > 6, 500, 0))[:9]      # small ones: nothing near may hide the gold
    for k, (off, when) in zip(side[[0, 3, 6]], (((-12.5, 4.5, 9), 1.5), ((5.5, 12.5, 7), 1.9), ((15.5, 2.5, 13), 1.25))):
        speed[k] = flying.aimed(centre[k], LENS+np.array(off), when)
        spin[k, 3] = r.uniform(.25, .5)
        delay[k] = .1
    rest = np.array(M.rest, float)
    M.clip('whole', rest[None], 20)
    rows = np.tile(rest, (181, 1, 1))
    rows[:, 1:] = flying.thrown(rest[1:], speed, spin, delay, 9, 20, floor=-14)
    rows[-1, 1:, 1] = flying.AWAY
    M.clip('burst', rows, 20)
