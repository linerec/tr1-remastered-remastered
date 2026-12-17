"""The motorbike for the original graphics: a few hundred flat-coloured faces in the game's own mesh format, one mesh per
bone (0 frame, 1 fork and handlebars, 2 front wheel, 3 rear wheel, 4 side stand), each about its bone's pivot."""
import math
import os
import struct
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import model  # noqa: E402
from geom import P, grid, outward, tube  # noqa: E402

PAINT, CHROME, ALU, STEEL, RUBBER, LEATHER, BLACK, GLASS, RED = ((58, 38, 120), (200, 204, 212), (150, 152, 158),
    (96, 98, 104), (30, 30, 32), (52, 40, 34), (44, 44, 48), (214, 222, 226), (150, 24, 20))


def ring(c, hw, hh, n, start=0.5):
    a = (np.arange(n) + start) * 2 * math.pi / n
    return np.stack([c[0] + hw * np.cos(a), c[1] + hh * np.sin(a), np.full(n, float(c[2]))], 1)


def loft(sections, n=6):
    """closed body through (x, height, z, half width, half height) sections"""
    return outward(grid([ring(P(x, h, z), w, t, n) for x, h, z, w, t in sections], True, True, True))


def block(x0, x1, h0, h1, z0, z1):
    r = [np.array([P(x0, h0, z), P(x1, h0, z), P(x1, h1, z), P(x0, h1, z)]) for z in (z0, z1)]
    return outward(grid(r, True, True, True))


def wheel(z, R, hw, rim):
    """tyre (12-sided, 3 faces round) and a disc on each side with the spokes' grey"""
    n = 12
    a = np.arange(n) * 2 * math.pi / n
    c = lambda x, r: np.stack([np.full(n, x), -R + r * np.cos(a), z + r * np.sin(a)], 1)
    tyre = grid([c(-hw * .6, rim), c(-hw, (R + rim) / 2 + 4), c(0, R), c(hw, (R + rim) / 2 + 4), c(hw * .6, rim)], True)
    t = outward(tyre, P(0, R, z))
    # the outside of a ring: away from the axle where it is tread, sideways where it is wall: sort by the wall's side
    V, F = np.asarray(t[0]), np.array(t[1])
    mid = V[F].mean(1)
    nrm = np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]])
    d = mid - P(0, R, z)
    core = d * (0, 1, 1)
    core *= ((R + rim) / 2 / np.maximum(np.linalg.norm(core, axis=1), 1e-6))[:, None]
    bad = np.einsum('ij,ij->i', nrm, d - core) < 0
    F[bad] = F[bad][:, ::-1]
    hub = [np.array([P(s * hw * .6, R, z)]) for s in (-1, 1)]
    discs = []
    for s, h in zip((-1, 1), hub):
        rr = c(s * hw * .6, rim)
        W = np.concatenate([rr, h])
        G = np.array([(k, (k + 1) % n, n) for k in range(n)])
        q = np.cross(W[G[0, 1]] - W[G[0, 0]], W[G[0, 2]] - W[G[0, 0]])
        discs.append((W, G if q[0] * s > 0 else G[:, ::-1]))
    return (V, F), discs


def parts():
    """(bone, (points, triangles), colour)"""
    out = []
    add = lambda b, p, col: out.append((b, (np.asarray(p[0], float), np.asarray(p[1])), col))
    for b, z, R, hw, rim in ((2, model.ZF, model.RF, 22, 104), (3, model.ZR, model.RR, 25, 102)):
        tyre, discs = wheel(z, R, hw, rim)
        add(b, tyre, RUBBER)
        for d in discs:
            add(b, d, STEEL)
    add(0, loft([(0, 352, -132, 34, 26), (0, 372, -40, 62, 50), (0, 382, 60, 74, 56), (0, 384, 136, 40, 40)], 8), PAINT)
    add(0, loft([(0, 334, -296, 44, 14), (0, 334, -200, 50, 14), (0, 338, -122, 38, 16)]), LEATHER)
    add(0, loft([(0, 340, -292, 52, 26), (0, 352, -400, 46, 24), (0, 360, -470, 26, 14)]), PAINT)
    add(0, loft([(0, 362, -466, 14, 9), (0, 362, -482, 14, 9)]), RED)
    for s in (-1, 1):
        add(0, block(*sorted((s * 38, s * 52)), 170, 308, -292, -150), PAINT)
        add(0, block(*sorted((s * 18, s * 56)), 204, 292, -148, -76), BLACK)
        add(0, tube([P(s * 14, 300, 160), P(s * 34, 80, 110), P(s * 37, 58, 0), P(s * 37, 64, -130), P(s * 35, 290, -156)], 9, 4), PAINT)
        add(0, tube([P(s * 30, 262, 88), P(s * 60, 236, 146), P(s * 80, 102, 118), P(s * 87, 72, 10), P(s * 88, 76, -140)], 12, 5), CHROME)
        add(0, tube([P(s * 88, 76, -140), P(s * 93, 112, -330), P(s * 96, 136, -470)], [14, 24, 17], 6), CHROME)
        add(0, tube([P(s * 48, 316, -330), P(s * 48, 150, -324)], 15, 5), CHROME)
        add(0, tube([P(s * 37, 130, -130), P(s * 42, 146, -330)], 10, 4), PAINT)
        add(0, tube([P(s * 60, 128, -104), P(s * 124, 128, -104)], 9, 4), RUBBER)
    add(0, block(-50, 50, 92, 190, -104, 92), ALU)
    add(0, block(-62, 62, 112, 180, -92, 84), STEEL)
    add(0, block(-46, 46, 190, 306, -24, 76), BLACK)
    fk = model.fork
    for s in (-1, 1):
        add(1, tube([fk(0, 0, s * 43), fk(150, 0, s * 43)], 13, 5), ALU)
        add(1, tube([fk(150, 0, s * 43), fk(334, 0, s * 43)], 9, 4), CHROME)
        add(1, tube([fk(300, 6, s * 43), fk(318, 4, s * 88), model.GRIP * (s, 1, 1) + (s * 34, 3, -8)], 8, 4), BLACK)
    add(1, outward(tube([fk(262, 20), fk(262, 60), fk(262, 96)], [34, 58, 56], 8)), BLACK)
    add(1, outward(tube([fk(262, 96), fk(262, 101)], [56, 40], 8)), GLASS)
    mud = [P(0, model.RF + (model.RF + 14) * math.cos(a), model.ZF + (model.RF + 14) * math.sin(a)) for a in np.radians((-78, -45, -10, 22))]
    add(1, tube(mud, 24, 4, squash=((1, 0, 0), 1.0)), PAINT)
    o = model.PIVOTS[4]
    add(4, tube([o, P(-100, 17, -6)], 8, 4), CHROME)
    add(4, block(-116, -86, 8, 16, -18, 10), CHROME)
    return out


def meshes(nearest, sign, geometry=None, pivots=None):
    """Rigid meshes as the PHD stores them. nearest(rgb) -> palette index; sign: the winding of the level's own meshes
    (sign of cross(b - a, c - a) . outward)"""
    if pivots is None:
        pivots = model.PIVOTS
    by = {b: [] for b in range(len(pivots))}
    for b, p, col in (parts() if geometry is None else geometry):
        by[b].append((p, nearest(col)))
    out = []
    for b in range(len(pivots)):
        V, N, tris = [], [], []
        for (W, F), c in by[b]:
            W = np.rint(W - pivots[b]).astype(int)
            n = np.zeros((len(W), 3))
            f = np.cross(W[F[:, 1]] - W[F[:, 0]], W[F[:, 2]] - W[F[:, 0]]).astype(float)
            for k in range(3):
                np.add.at(n, F[:, k], f)
            n /= np.maximum(np.linalg.norm(n, axis=1), 1e-6)[:, None]
            base = sum(len(v) for v in V)
            V.append(W); N.append(n)
            G = F if sign > 0 else F[:, ::-1]
            keep = np.linalg.norm(f, axis=1) > 0
            tris += [(*(G[i] + base).tolist(), c) for i in range(len(G)) if keep[i]]
        V, N = np.concatenate(V), np.concatenate(N)
        c = (V.min(0) + V.max(0)) // 2
        r = int(np.ceil(np.linalg.norm(V - c, axis=1).max()))
        assert len(V) < 1024, (b, len(V))
        m = struct.pack('<5h', *c.tolist(), r, 0) + struct.pack('<h', len(V)) + V.astype('<i2').tobytes()
        m += struct.pack('<h', len(V)) + np.clip(np.rint(N * 16384), -16384, 16384).astype('<i2').tobytes()
        m += struct.pack('<hhh', 0, 0, 0) + struct.pack('<h', len(tris)) + b''.join(struct.pack('<4H', *t) for t in tris)
        out.append(m)
    return out


if __name__ == '__main__':
    p = parts()
    print('faces', sum(len(q[1][1]) for q in p), 'points', sum(len(q[1][0]) for q in p))
    V = np.concatenate([q[1][0] for q in p]); print(V.min(0).round(), V.max(0).round())
