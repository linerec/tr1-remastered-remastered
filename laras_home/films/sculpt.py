"""Clay for the films' creatures and castings: round pieces that melt into each other, cut, and turned into triangles.
    c = Clay(); c.cone(a, b, ra, rb, k=.1); c.ball(at, (rx, ry, rz), turn=(..)); c.cut.cone(...); V, F = c.mesh(.02)
A distance field over a grid, naive surface nets, corners then drawn onto the surface itself. Metres."""
import math

import numba as nb
import numpy as np


@nb.njit(cache=True, fastmath=True)
def _one(p, x, y, z):
    if p[0] == 0:                                           # round cone from a to b
        ax, ay, az = x-p[3], y-p[4], z-p[5]; bx, by, bz = p[6]-p[3], p[7]-p[4], p[8]-p[5]
        l2 = bx*bx+by*by+bz*bz; t = min(max((ax*bx+ay*by+az*bz)/max(l2, 1e-12), 0.), 1.)
        dx, dy, dz = ax-bx*t, ay-by*t, az-bz*t
        return math.sqrt(dx*dx+dy*dy+dz*dz)-(p[9]+(p[10]-p[9])*t)
    dx, dy, dz = x-p[3], y-p[4], z-p[5]                     # ellipsoid, turned (rows of its own axes)
    a, b, c = (p[9]*dx+p[10]*dy+p[11]*dz)/p[6], (p[12]*dx+p[13]*dy+p[14]*dz)/p[7], (p[15]*dx+p[16]*dy+p[17]*dz)/p[8]
    k0 = math.sqrt(a*a+b*b+c*c)
    a, b, c = a/p[6], b/p[7], c/p[8]
    k1 = math.sqrt(a*a+b*b+c*c)
    return k0*(k0-1)/max(k1, 1e-9) if k0 > 1e-6 else -min(p[6], p[7], p[8])


@nb.njit(cache=True, fastmath=True)
def value(P, x, y, z):
    d = 1e3
    for i in range(len(P)):
        p = P[i]; e = _one(p, x, y, z); k = p[2]
        if p[1] == 0:
            if d-e > k: d = e
            elif e-d < k: h = .5+.5*(d-e)/k; d = d+(e-d)*h-k*h*(1-h)
        else:
            e = -e
            if e-d > k: d = e
            elif d-e < k: h = .5+.5*(e-d)/k; d = d+(e-d)*h+k*h*(1-h)
    return d


@nb.njit(cache=True, fastmath=True, parallel=True)
def _grid(P, lo, s, n):
    g = np.empty((n[0], n[1], n[2]), np.float32)
    for i in nb.prange(n[0]):
        for j in range(n[1]):
            for k in range(n[2]): g[i, j, k] = value(P, lo[0]+i*s, lo[1]+j*s, lo[2]+k*s)
    return g


@nb.njit(cache=True, fastmath=True)
def _onto(P, V, N, steps, e):
    for i in range(len(V)):
        x, y, z = V[i]
        for t in range(steps+1):
            d = value(P, x, y, z)
            gx, gy, gz = value(P, x+e, y, z)-value(P, x-e, y, z), value(P, x, y+e, z)-value(P, x, y-e, z), value(P, x, y, z+e)-value(P, x, y, z-e)
            q = math.sqrt(gx*gx+gy*gy+gz*gz)+1e-12
            if t == steps: N[i, 0] = gx/q; N[i, 1] = gy/q; N[i, 2] = gz/q
            else: d = min(max(d, -e*8), e*8); x -= gx/q*d; y -= gy/q*d; z -= gz/q*d
        V[i, 0] = x; V[i, 1] = y; V[i, 2] = z


def nets(g, lo, s):
    """grid of distances -> corners, triangles turning left as seen from outside"""
    neg = g < 0; n = g.shape
    a = np.zeros([k-1 for k in n], np.int8)
    for i in (0, 1):
        for j in (0, 1):
            for k in (0, 1): a += neg[i:n[0]-1+i, j:n[1]-1+j, k:n[2]-1+k]
    cell = np.argwhere((a > 0) & (a < 8)); idx = np.full([k-1 for k in n], -1, np.int64); idx[tuple(cell.T)] = np.arange(len(cell))
    sm, cnt = np.zeros((len(cell), 3)), np.zeros(len(cell)); C = np.array([[(q >> b) & 1 for b in range(3)] for q in range(8)])
    G = np.stack([g[tuple((cell+c).T)] for c in C], 1)
    for p in range(8):
        for b in range(3):
            if C[p][b]: continue
            q = p | 1 << b; u, v = G[:, p], G[:, q]; m = (u < 0) != (v < 0); t = np.where(m, u/np.where(m, u-v, 1), 0)
            pt = np.repeat(C[p][None].astype(float), len(cell), 0); pt[:, b] += t; sm[m] += pt[m]; cnt[m] += 1
    V = (cell+sm/cnt[:, None])*s+lo; F = []
    for b in range(3):
        c, d = (b+1) % 3, (b+2) % 3; e = [slice(None)]*3; f = [slice(None)]*3; e[b] = slice(0, -1); f[b] = slice(1, None)
        m = neg[tuple(e)] != neg[tuple(f)]; at = np.argwhere(m); ok = (at[:, c] > 0) & (at[:, d] > 0) & (at[:, c] < n[c]-1) & (at[:, d] < n[d]-1); at = at[ok]; inside = neg[tuple(at.T)]
        def near(dc, dd): q = at.copy(); q[:, c] -= dc; q[:, d] -= dd; return idx[tuple(q.T)]
        w = np.stack([near(1, 1), near(0, 1), near(0, 0), near(1, 0)], 1); w[~inside] = w[~inside][:, ::-1]; F += [w[:, [0, 1, 2]], w[:, [0, 2, 3]]]
    return V, np.concatenate(F)


def turn(yaw=0., pitch=0., roll=0.):
    """rows: own right, up, ahead in the world; yaw 0 along z, pitch up, roll right side down"""
    y, p, r = np.radians([yaw, pitch, roll]); f = np.array([math.sin(y)*math.cos(p), math.sin(p), math.cos(y)*math.cos(p)]); s = np.array([math.cos(y), 0, -math.sin(y)]); u = np.cross(f, s); c, n = math.cos(r), math.sin(r)
    return np.stack([s*c-u*n, u*c+s*n, f])


class Clay:
    def __init__(self): self.p, self.sub = [], False
    @property
    def cut(self): self.sub = True; return self
    def _add(self, r): r[1] = float(self.sub); self.sub = False; self.p.append(np.array(r+[0.]*(18-len(r)), float)); return self
    def cone(self, a, b, ra, rb=None, k=.05): return self._add([0, 0, k, *a, *b, ra, ra if rb is None else rb])
    def ball(self, at, r, k=.05, turned=None): m = np.eye(3) if turned is None else turn(*turned); return self._add([1, 0, k, *at, *(np.broadcast_to(np.asarray(r, float), 3)), *m.ravel()])
    def line(self, pts, radii, k=.05):
        r = np.broadcast_to(np.asarray(radii, float), len(pts))
        for i in range(len(pts)-1): self.cone(pts[i], pts[i+1], r[i], r[i+1], k); self.p[-1][1] = 0
        return self
    def both(self, f):
        """what f makes, and the same on the other side of x = 0"""
        n = len(self.p); f(self)
        for p in self.p[n:]:
            q = p.copy(); q[3] = -q[3]
            if q[0] == 0: q[6] = -q[6]
            else:
                m = q[9:18].reshape(3, 3).copy(); m[:, 0] = -m[:, 0]; m[0] = -m[0]; q[9:18] = m.ravel()
            self.p.append(q)
        return self
    def mesh(self, s=.02, pad=2, box=None, steps=3):
        P = np.array(self.p)
        # what cuts goes last, whatever the order it was said in
        P = np.concatenate([P[P[:, 1] == 0], P[P[:, 1] == 1]])
        A = P[P[:, 1] == 0]; r = np.where(A[:, 0] == 0, np.maximum(A[:, 9], A[:, 10]), A[:, 6:9].max(1))[:, None]; e = np.where(A[:, :1] == 0, A[:, 6:9], A[:, 3:6])
        lo, hi = np.minimum(A[:, 3:6], e)-r, np.maximum(A[:, 3:6], e)+r; lo, hi = lo.min(0)-pad*s-.02, hi.max(0)+pad*s+.02
        if box is not None: lo, hi = np.maximum(lo, box[0]), np.minimum(hi, box[1])
        n = np.ceil((hi-lo)/s).astype(int)+1; V, F = nets(_grid(P, lo, s, n), lo, s); V = V.astype(float).copy(); N = np.empty_like(V); _onto(P, V, N, steps, s*.15); self.N = N
        return V, F


def around(V, F, axis=1, per=1., high=1.):
    """a picture laid round an upright (or lying) piece: -> V, F, UV with the seam cut open"""
    a, b = [(1, 2), (2, 0), (0, 1)][axis]; P = V[F].reshape(-1, 3); w = np.arctan2(P[:, a], P[:, b])/(2*math.pi); w = w.reshape(-1, 3); w = np.where(w-w.max(1, keepdims=True) < -.5, w+1, w).ravel()
    return P, np.arange(len(P)).reshape(-1, 3), np.stack([w*per, -P[:, axis]/high], 1)
