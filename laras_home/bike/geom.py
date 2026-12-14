"""Small mesh kit for the motorbike model (model.py): tubes, lathes, lofts, plates. Space as in the game's models:
x right, y down, z forward, 1 block = 1024; the helpers take heights (up) and turn them into -y."""
import math

import numpy as np


def P(x, h, z):
    return np.array([x, -h, z], float)


def unit(v):
    v = np.asarray(v, float)
    return v / max(np.linalg.norm(v), 1e-12)


class Mesh:
    """triangles with a bone, a material and (for pictured parts) their own texture corners"""

    def __init__(self):
        self.V, self.F, self.bone, self.mat, self.uv, self.part, self.crease = [], [], [], [], [], [], []
        self.n, self.parts = 0, 0

    def add(self, part, bone, mat, uv=None, crease=40.0):
        V, F = part[0], part[1]
        if len(part) > 2 and uv is None:
            uv = part[2]
        V, F = np.asarray(V, float), np.asarray(F, int)
        a = V[F]                                              # drop the slivers of closed ends
        keep = np.linalg.norm(np.cross(a[:, 1] - a[:, 0], a[:, 2] - a[:, 0]), axis=1) > 1e-6
        F = F[keep]
        k = len(F)
        self.V.append(V); self.F.append(F + self.n); self.n += len(V)
        self.bone += [bone] * k; self.mat += [mat] * k
        self.part += [self.parts] * k; self.crease += [crease] * k
        self.parts += 1
        self.uv.append(np.full((k, 3, 2), np.nan) if uv is None else np.asarray(uv, float)[keep])

    def done(self):
        self.V = np.concatenate(self.V); self.F = np.concatenate(self.F); self.uv = np.concatenate(self.uv)
        self.bone = np.array(self.bone); self.part = np.array(self.part); self.crease = np.array(self.crease)
        self.mat = np.array(self.mat)
        return self

    def corner_normals(self):
        """per corner: the area-weighted mean of the faces round the point in the same part within its crease angle"""
        a = self.V[self.F]
        fn = np.cross(a[:, 1] - a[:, 0], a[:, 2] - a[:, 0])
        un = fn / np.maximum(np.linalg.norm(fn, axis=1, keepdims=True), 1e-12)
        key = {}
        for f in range(len(self.F)):
            for c in range(3):
                p = a[f, c]
                key.setdefault((self.part[f], round(p[0], 2), round(p[1], 2), round(p[2], 2)), []).append((f, c))
        N = np.zeros((len(self.F), 3, 3))
        for lst in key.values():
            fs = np.array([f for f, _ in lst])
            dots = un[fs] @ un[fs].T
            lim = math.cos(math.radians(self.crease[fs[0]]))
            s = (dots > lim).astype(float) @ fn[fs]
            for (f, c), n in zip(lst, s):
                N[f, c] = n
        return N / np.maximum(np.linalg.norm(N, axis=2, keepdims=True), 1e-12)


def grid(rings, closed=True, cap0=False, cap1=False, flip=False):
    """skin a list of rings (each m points) into triangles"""
    m, n = len(rings[0]), len(rings)
    V = np.concatenate([np.asarray(r, float) for r in rings])
    F = []
    for i in range(n - 1):
        for j in range(m if closed else m - 1):
            a, b = i * m + j, i * m + (j + 1) % m
            c, d = a + m, b + m
            F += [(a, b, d), (a, d, c)]
    V = list(V)
    for cap, i, s in ((cap0, 0, 1), (cap1, n - 1, 0)):
        if cap:
            c = len(V); V.append(np.mean(rings[i], 0))
            for j in range(m):
                a, b = i * m + j, i * m + (j + 1) % m
                F.append((c, b, a) if s else (c, a, b))
    F = np.array(F)
    return np.array(V), (F[:, ::-1] if flip else F)


def outward(part, inside=None):
    """turn the faces of a closed part outward (signed volume)"""
    V, F = np.asarray(part[0], float), np.asarray(part[1])
    c = V.mean(0) if inside is None else np.asarray(inside, float)
    a = V[F] - c
    if np.einsum('ij,ij->i', a[:, 0], np.cross(a[:, 1], a[:, 2])).sum() < 0:
        F = F[:, ::-1]
        if len(part) > 2:
            return V, F, np.asarray(part[2])[:, ::-1]
    return (V, F) if len(part) < 3 else (V, F, part[2])


def smooth_path(pts, per=6):
    """Catmull-Rom through the points"""
    p = np.asarray(pts, float)
    q = np.vstack([2 * p[0] - p[1], p, 2 * p[-1] - p[-2]])
    out = []
    for i in range(1, len(q) - 2):
        for t in np.linspace(0, 1, per, endpoint=False):
            a, b, c, d = q[i - 1], q[i], q[i + 1], q[i + 2]
            out.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    out.append(p[-1])
    return np.array(out)


def tube(path, r, n=8, caps=True, squash=None):
    """a round tube along a path; r: one radius or one per point; squash: (direction, factor) flattens the section"""
    path = np.asarray(path, float)
    r = np.full(len(path), r, float) if np.isscalar(r) else np.asarray(r, float)
    t = np.gradient(path, axis=0)
    t /= np.linalg.norm(t, axis=1, keepdims=True)
    up = np.array([1.0, 0, 0]) if abs(t[0][0]) < 0.9 else np.array([0, 1.0, 0])
    rings = []
    for k in range(len(path)):
        up = unit(up - t[k] * (up @ t[k]))
        side = np.cross(t[k], up)
        a = np.linspace(0, 2 * math.pi, n, endpoint=False)
        ring = np.cos(a)[:, None] * up + np.sin(a)[:, None] * side
        if squash is not None:
            d = unit(squash[0]); ring = ring - np.outer(ring @ d, d) * (1 - squash[1])
        rings.append(path[k] + ring * r[k])
    return outward(grid(rings, True, caps, caps)) if len(path) == 2 else _tube_out(grid(rings, True, caps, caps), path, n)


def _tube_out(part, path, n):
    """orient by the first ring's faces (a bent tube's signed volume about its centre may mislead)"""
    V, F = part
    f = F[0]
    nrm = np.cross(V[f[1]] - V[f[0]], V[f[2]] - V[f[0]])
    c = V[f].mean(0) - (path[0] + path[1]) / 2
    return (V, F) if nrm @ c > 0 else (V, F[:, ::-1])


def lathe(profile, origin, axis, n=32, closed=False, start=0.0, sweep=2 * math.pi):
    """turn (along, radius) points round an axis through origin; the outside is left of the profile's direction or
    made so by outward() for solids"""
    ax = unit(axis)
    u = unit(np.cross(ax, [0, 1, 0] if abs(ax[1]) < 0.9 else [1, 0, 0])); v = np.cross(ax, u)
    full = abs(sweep - 2 * math.pi) < 1e-6
    m = n if full else n + 1
    rings = []
    pr = list(profile) + ([profile[0]] if closed else [])
    for al, rad in pr:
        a = start + np.linspace(0, sweep, m, endpoint=not full)
        rings.append(np.asarray(origin, float) + ax * al + rad * (np.cos(a)[:, None] * u + np.sin(a)[:, None] * v))
    return grid(rings, full)


def solid_lathe(profile, origin, axis, n=32):
    return outward(lathe(profile, origin, axis, n))


def box(c, size, bevel=0.0, rot=None):
    """a box with bevelled edges (an 8-corner box when bevel is 0)"""
    s = np.asarray(size, float) / 2
    b = min(bevel, s.min() * 0.98)
    if b <= 0:
        V = np.array([[x, y, z] for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)], float) * s
        F = [(0, 1, 3), (0, 3, 2), (4, 6, 7), (4, 7, 5), (0, 4, 5), (0, 5, 1), (2, 3, 7), (2, 7, 6), (0, 2, 6), (0, 6, 4),
             (1, 5, 7), (1, 7, 3)]
        part = (V, np.array(F))
    else:
        def ring(x, y, z):
            return np.array([[-x, y, -z + b], [-x, y, z - b], [-x + b, y, z], [x - b, y, z], [x, y, z - b],
                             [x, y, -z + b], [x - b, y, -z], [-x + b, y, -z]])
        X, Y, Z = s
        part = grid([ring(X - b, -Y, Z - b), ring(X, -Y + b, Z), ring(X, Y - b, Z), ring(X - b, Y, Z - b)], True, True, True)
    V, F = outward(part)
    if rot is not None:
        V = V @ np.asarray(rot).T
    return V + np.asarray(c, float), F


def rot_x(d):
    a = math.radians(d); c, s = math.cos(a), math.sin(a)
    return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])


def hull2(circles, n=40):
    """convex outline (z, h) round circles (z, h, r)"""
    pts = np.array([(z + r * math.cos(a), h + r * math.sin(a)) for z, h, r in circles
                    for a in np.linspace(0, 2 * math.pi, 48, endpoint=False)])
    pts = pts[np.lexsort((pts[:, 1], pts[:, 0]))]

    def half(seq):
        out = []
        for p in seq:
            while len(out) >= 2 and (out[-1][0] - out[-2][0]) * (p[1] - out[-2][1]) - \
                    (out[-1][1] - out[-2][1]) * (p[0] - out[-2][0]) <= 0:
                out.pop()
            out.append(p)
        return out[:-1]
    h = np.array(half(pts) + half(pts[::-1]))
    return resample(h, n)


def resample(poly, n):
    q = np.vstack([poly, poly[:1]])
    d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]
    t = np.linspace(0, d[-1], n, endpoint=False)
    return np.stack([np.interp(t, d, q[:, 0]), np.interp(t, d, q[:, 1])], 1)


def round_poly(pts, r, per=4):
    """round the corners of a (z, h) polygon"""
    pts = np.asarray(pts, float); out = []
    for k in range(len(pts)):
        a, b, c = pts[k - 1], pts[k], pts[(k + 1) % len(pts)]
        u, v = a - b, c - b
        rr = min(r, 0.45 * np.linalg.norm(u), 0.45 * np.linalg.norm(v))
        p, q = b + unit(u) * rr, b + unit(v) * rr
        for t in np.linspace(0, 1, per + 1):
            out.append((1 - t) ** 2 * p + 2 * t * (1 - t) * b + t * t * q)
    return np.array(out)


def plate(poly, x0, x1, bevel=0.0, steps=1, dome=0.0):
    """a side plate: the (z, h) outline from x0 (back) to x1 (face), its face edge rounded by bevel, domed by dome"""
    poly = np.asarray(poly, float)
    c = poly.mean(0)
    s = np.sign(x1 - x0)
    size = np.linalg.norm(poly - c, axis=1).mean()

    def ring(x, inset):
        q = c + (poly - c) * (1 - inset / size)
        return np.stack([np.full(len(q), x), -q[:, 1], q[:, 0]], 1)
    rings = [ring(x0, 0)]
    if bevel > 0:
        for t in np.linspace(0, math.pi / 2, steps + 1):
            rings.append(ring(x1 - s * bevel * (1 - math.sin(t)), bevel * (1 - math.cos(t))))
    else:
        rings.append(ring(x1, 0))
    if dome > 0:
        for t in (0.35, 0.7):
            rings.append(ring(x1 + s * dome * math.sin(t * math.pi / 2), bevel + (size - bevel) * t))
    V, F = grid(rings, True, True, True)
    if dome > 0:
        V[-1][0] = x1 + s * dome
    return outward((V, F), inside=[(x0 + x1) / 2, -c[1], c[0]])


def section(w, top, bottom, z, n=20, p=2.6, wide=0.5, x0=0.0):
    """a rounded cross-section (superellipse) at z: half width w, from bottom to top; wide: height share of the widest
    place"""
    a = np.linspace(0, 2 * math.pi, n, endpoint=False) + math.pi / n
    c, s = np.cos(a), np.sin(a)
    x = np.sign(c) * np.abs(c) ** (2 / p) * w + x0
    mid = bottom + (top - bottom) * wide
    h = np.where(s > 0, mid + np.abs(s) ** (2 / p) * (top - mid), mid - np.abs(s) ** (2 / p) * (mid - bottom))
    return np.stack([x, -h, np.full(n, z) if np.isscalar(z) else z(h)], 1)


def helix(a, b, r, wire, turns, per=12, n=5):
    """a coil spring from a to b"""
    a, b = np.asarray(a, float), np.asarray(b, float)
    ax = unit(b - a); u = unit(np.cross(ax, [1, 0, 0])); v = np.cross(ax, u)
    k = int(turns * per) + 1
    t = np.linspace(0, 1, k); ang = t * turns * 2 * math.pi
    path = a + np.outer(t, b - a) + r * (np.cos(ang)[:, None] * u + np.sin(ang)[:, None] * v)
    return tube(path, wire, n)


def interp(zs, vals, z):
    """smooth (Catmull-Rom / monotone-ish) lookup of a profile"""
    zs, vals = np.asarray(zs, float), np.asarray(vals, float)
    i = int(np.clip(np.searchsorted(zs, z) - 1, 0, len(zs) - 2))
    t = (z - zs[i]) / (zs[i + 1] - zs[i])

    def slope(k):
        if k <= 0 or k >= len(zs) - 1:
            j = min(max(k, 0), len(zs) - 2)
            return (vals[j + 1] - vals[j]) / (zs[j + 1] - zs[j])
        d0 = (vals[k] - vals[k - 1]) / (zs[k] - zs[k - 1]); d1 = (vals[k + 1] - vals[k]) / (zs[k + 1] - zs[k])
        return 0.0 if d0 * d1 <= 0 else 2 * d0 * d1 / (d0 + d1)
    h = zs[i + 1] - zs[i]
    m0, m1 = slope(i) * h, slope(i + 1) * h
    return (2 * t ** 3 - 3 * t * t + 1) * vals[i] + (t ** 3 - 2 * t * t + t) * m0 + \
        (-2 * t ** 3 + 3 * t * t) * vals[i + 1] + (t ** 3 - t * t) * m1
