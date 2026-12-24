"""Boxes, bars, tubes and turned things for the sets and models of the films, collected by material and set down as one kind.

Metres, x right, y up, z away. Whatever is made here looks outwards: a face is written as it is seen from outside, turning left.
The same Work goes into a set (into_set) or into a model of its own (into_model).
"""
import math

import numpy as np

W = (1., 1., 1.)


def turn(p, yaw=0., pitch=0., roll=0.):
    """Points turned: roll about z, pitch about x (nose up), yaw about y (0 looks along +z, 90 along +x)."""
    p = np.asarray(p, float)
    for a, i, j in ((roll, 0, 1), (pitch, 1, 2), (yaw, 2, 0)):
        if a:
            c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
            q = p.copy()
            q[..., i], q[..., j] = p[..., i]*c-p[..., j]*s if i != 1 else p[..., 1]*c+p[..., 2]*s, p[..., i]*s+p[..., j]*c if i != 1 else p[..., 2]*c-p[..., 1]*s
            p = q
    return p


class Work:
    def __init__(self):
        self.v, self.f, self.m, self.t, self.uv, self.n = [], [], [], [], [], 0

    def add(self, V, F, mat, tint=W, uv=None):
        V, F = np.asarray(V, float), np.asarray(F, np.int64)
        self.v.append(V)
        self.f.append(F+self.n)
        self.m += [mat]*len(F)
        self.t.append(np.broadcast_to(np.asarray(tint, float), (len(V), 3)))
        self.uv.append(np.zeros((len(V), 2)) if uv is None else np.asarray(uv, float))
        self.n += len(V)
        return self

    def join(self, other, at=(0, 0, 0), yaw=0., pitch=0., roll=0., scale=1.):
        V = np.concatenate(other.v)*scale
        k = self.n
        self.v.append(turn(V, yaw, pitch, roll)+np.asarray(at, float))
        self.f.append(np.concatenate(other.f)+k)
        self.m += other.m
        self.t.append(np.concatenate(other.t))
        self.uv.append(np.concatenate(other.uv))
        self.n += len(V)
        return self

    # ---- faces
    def quad(self, a, b, c, d, mat, tint=W, both=False):
        """a b c d: turning left as seen from outside. The picture lies on it once, a its lower left."""
        uv = [(0, 1), (1, 1), (1, 0), (0, 0)]
        self.add([a, b, c, d], [(0, 1, 2), (0, 2, 3)], mat, tint, uv)
        if both:
            self.add([a, b, c, d], [(0, 2, 1), (0, 3, 2)], mat, tint, uv)
        return self

    def grid(self, P, mat, tint=W, close=False, both=False):
        """P: rows x columns x 3. Seen from outside the rows go up and the columns to the right."""
        P = np.asarray(P, float)
        if close:
            P = np.concatenate([P, P[:, :1]], 1)
        r, c = P.shape[:2]
        i, j = np.meshgrid(np.arange(r-1), np.arange(c-1), indexing='ij')
        a = (i*c+j).ravel()
        F = np.concatenate([np.stack([a, a+1, a+c+1], 1), np.stack([a, a+c+1, a+c], 1)])
        if np.ndim(tint) == 3:
            t = np.asarray(tint, float)
            tint = (np.concatenate([t, t[:, :1]], 1) if close else t).reshape(-1, 3)
        u, v = np.meshgrid(np.linspace(0, 1, c), np.linspace(1, 0, r))
        uv = np.stack([u, v], -1).reshape(-1, 2)
        self.add(P.reshape(-1, 3), F, mat, tint, uv)
        if both:
            self.add(P.reshape(-1, 3), F[:, ::-1], mat, tint, uv)
        return self

    def box(self, lo, hi, mat, tint=W, at=(0, 0, 0), yaw=0., pitch=0., roll=0., skip='', bevel=0.):
        """skip: letters of sides that nobody sees: l r (x), d u (y), f b (front -z, back +z)."""
        (x0, y0, z0), (x1, y1, z1) = lo, hi
        S = {'f': ((x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0)), 'b': ((x1, y0, z1), (x0, y0, z1), (x0, y1, z1), (x1, y1, z1)),
             'l': ((x0, y0, z1), (x0, y0, z0), (x0, y1, z0), (x0, y1, z1)), 'r': ((x1, y0, z0), (x1, y0, z1), (x1, y1, z1), (x1, y1, z0)),
             'u': ((x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1)), 'd': ((x0, y0, z1), (x1, y0, z1), (x1, y0, z0), (x0, y0, z0))}
        if bevel:
            return self._bevelled(lo, hi, bevel, mat, tint, at, yaw, pitch, roll)
        for k, q in S.items():
            if k not in skip:
                self.quad(*(turn(q, yaw, pitch, roll)+np.asarray(at, float)), mat, tint)
        return self

    def _bevelled(self, lo, hi, b, mat, tint, at, yaw, pitch, roll):
        lo, hi = np.asarray(lo, float), np.asarray(hi, float)
        mid, half = (lo+hi)/2, (hi-lo)/2
        b = min(b, half.min()*.98)
        P = np.array([[s*half[0], t*half[1], u*half[2]] for s in (-1, 1) for t in (-1, 1) for u in (-1, 1)])
        V = np.concatenate([P-np.sign(P)*np.array(k)*b for k in ((0, 1, 1), (1, 0, 1), (1, 1, 0))])
        from scipy.spatial import ConvexHull
        h = ConvexHull(V)
        F = h.simplices.copy()
        a, c, d = V[F[:, 0]], V[F[:, 1]], V[F[:, 2]]
        out = (-np.cross(c-a, d-a)*(a+c+d)).sum(1) < 0
        F[out] = F[out][:, ::-1]
        return self.add(turn(V+mid, yaw, pitch, roll)+np.asarray(at, float), F, mat, tint)

    def bar(self, a, b, wide, deep, mat, tint=W, up=(0, 1, 0)):
        """A square bar from a to b; wide across, deep along `up`."""
        a, b = np.asarray(a, float), np.asarray(b, float)
        t = b-a
        l = np.linalg.norm(t)
        t = t/max(l, 1e-9)
        up = np.asarray(up, float)
        if abs(t@up) > .98:
            up = np.array([0., 0, 1]) if abs(t[2]) < .9 else np.array([1., 0, 0])
        s = np.cross(up, t)
        s /= np.linalg.norm(s)
        u = np.cross(t, s)
        q = np.array([-s*wide/2-u*deep/2, s*wide/2-u*deep/2, s*wide/2+u*deep/2, -s*wide/2+u*deep/2])
        A, B = a+q, b+q
        for i in range(4):
            j = (i+1) % 4
            self.quad(A[i], B[i], B[j], A[j], mat, tint) if self._out(A[i], B[i], B[j], (a+b)/2) else self.quad(A[j], B[j], B[i], A[i], mat, tint)
        for e, m in ((A, -1), (B, 1)):
            self.quad(*(e if self._out(e[0], e[1], e[2], (a+b)/2) else e[::-1]), mat, tint)
        return self

    @staticmethod
    def _out(a, b, c, mid):
        return -np.cross(b-a, c-a)@(a-mid) > 0

    def tube(self, path, r, mat, tint=W, sides=8, cap=True, close=False):
        from setkit import tube
        V, F = tube(path, r, sides, cap=cap)
        return self.add(V, F, mat, tint)

    def lathe(self, profile, mat, tint=W, sides=24, at=(0, 0, 0), yaw=0., pitch=0., roll=0., a0=0., a1=360.):
        """profile: (radius, height) from below to above along the outside (then down the inside, for a cup)."""
        q = np.asarray(profile, float)
        full = a1-a0 >= 359.9
        w = np.radians(np.linspace(a0, a1, sides, endpoint=not full))
        P = np.stack([q[:, :1]*np.cos(w), np.broadcast_to(q[:, 1:], (len(q), len(w))), q[:, :1]*np.sin(w)], -1)
        return self.grid(turn(P, yaw, pitch, roll)+np.asarray(at, float), mat, tint, close=full)

    def plate(self, outline, y, thick, mat, tint=W, at=(0, 0, 0), yaw=0., pitch=0., roll=0.):
        """A flat piece: outline (x, z) turning left as seen from above; its top at y."""
        o = np.asarray(outline, float)
        n = len(o)
        top = np.stack([o[:, 0], np.full(n, y), o[:, 1]], 1)
        low = top-(0, thick, 0)
        k = np.arange(1, n-1)
        T = lambda p: turn(p, yaw, pitch, roll)+np.asarray(at, float)
        self.add(T(top), np.stack([0*k, k, k+1], 1), mat, tint)
        self.add(T(low), np.stack([0*k, k+1, k], 1), mat, tint)
        for i in range(n):
            j = (i+1) % n
            self.quad(*T(np.array([low[i], low[j], top[j], top[i]])), mat, tint)
        return self

    # ---- where it goes
    def arrays(self):
        return np.concatenate(self.v), np.concatenate(self.f), list(self.m), np.concatenate(self.t), np.concatenate(self.uv)

    def into_set(self, S, name, at=(0, 0, 0), yaw=0., smooth_=35., put=True, **more):
        V, F, m, t, _ = self.arrays()
        S.mesh(name, V, F, m, tint=None if np.allclose(t, 1) else t, smooth_=smooth_, **more)
        if put:
            S.put(name, *at, yaw)
        return name

    def into_model(self, M, bone='root', smooth_=35.):
        V, F, m, t, uv = self.arrays()
        for k in dict.fromkeys(m):
            f = F[np.array([q == k for q in m])]
            u, back = np.unique(f, return_inverse=True)
            M.mesh(V[u], back.reshape(-1, 3), k, uv=uv[u], bone=bone, smooth_=smooth_)


def strokes(text, high):
    """The town's own sign-writer (city/kit.py): the lines a word is drawn with, and its width. x from 0, y from 0."""
    import kit
    q, wide = kit.strokes(text, high)
    q = [np.asarray(l, float)[:, :2] for l in q]
    x0 = min(l[:, 0].min() for l in q)
    return [l-(x0, 0) for l in q], max(l[:, 0].max() for l in q)-x0


def lettering(text, high, thick):
    """The same word as flat shapes (shapely), one for each stroke's body run together."""
    from shapely.geometry import LineString
    from shapely.ops import unary_union
    q, wide = strokes(text, high)
    return unary_union([LineString(l).buffer(thick/2, cap_style=2, join_style=2) for l in q if len(l) > 1]), wide


def solid(work, shape, z0, z1, mat, tint=W, at=(0, 0, 0), side=None):
    """A flat shape (x, y) as a slab from z0 (front, towards -z) to z1."""
    at = np.asarray(at, float)
    for g in getattr(shape, 'geoms', [shape]):
        if g.is_empty:
            continue
        for t in _cut(g):
            q = np.asarray(t)
            if (q[1, 0]-q[0, 0])*(q[2, 1]-q[0, 1])-(q[2, 0]-q[0, 0])*(q[1, 1]-q[0, 1]) < 0:
                q = q[::-1]
            work.add(np.column_stack([q, np.full(3, z0)])+at, [(0, 1, 2)], mat, tint)
            work.add(np.column_stack([q, np.full(3, z1)])+at, [(0, 2, 1)], side or mat, tint)
        for ring, hole in [(g.exterior, False)]+[(r, True) for r in g.interiors]:
            c = np.asarray(ring.coords)[:-1]
            if ring.is_ccw == hole:
                c = c[::-1]
            for a, b in zip(c, np.roll(c, -1, 0)):
                work.quad(np.array([*a, z0])+at, np.array([*a, z1])+at, np.array([*b, z1])+at, np.array([*b, z0])+at, side or mat, tint, both=True)


def _cut(g):
    """A polygon with holes as triangles."""
    import mapbox_earcut as earcut
    rings = [np.asarray(g.exterior.coords)[:-1]]+[np.asarray(r.coords)[:-1] for r in g.interiors]
    v = np.concatenate(rings)
    e = np.cumsum([len(r) for r in rings]).astype(np.uint32)
    return v[earcut.triangulate_float64(v, e).reshape(-1, 3)]
