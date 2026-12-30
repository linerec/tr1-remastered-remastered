"""Pure-numpy modelling kit for greens models (no shapely/earcut/numba needed).

Same local coordinate system as kit.py: metres, x along front, y up, z out towards the viewer (right-handed CCW outward).
"""
import math
from contextlib import contextmanager

import numpy as np

from mesh import Mesh, mat

M = 434.0
PI = math.pi


def rgb(*c):
    return int(c[0]) | (int(c[1]) << 8) | (int(c[2]) << 16) | (255 << 24)


def _coded(tint):
    r, g, b = tint & 255, (tint >> 8) & 255, (tint >> 16) & 255
    return ((r >> 3 << 11 | g >> 2 << 5 | b >> 3) / 65535.0 - 0.5) * 16.0, -8.0


def turn_matrix(turn=0.0, tilt=0.0, roll=0.0):
    a, b, c = (math.radians(v) for v in (turn, tilt, roll))
    ry = np.array([[math.cos(a), 0, -math.sin(a)], [0, 1, 0], [math.sin(a), 0, math.cos(a)]])
    rx = np.array([[1, 0, 0], [0, math.cos(b), math.sin(b)], [0, -math.sin(b), math.cos(b)]])
    rz = np.array([[math.cos(c), math.sin(c), 0], [-math.sin(c), math.cos(c), 0], [0, 0, 1]])
    return rz @ rx @ ry


FONT = {
    'A': '00 26 40|12 32', 'B': '00 06 36 45 44 33 03|33 42 41 30 00', 'C': '45 36 16 05 01 10 30 41',
    'D': '00 06 26 44 42 20 00', 'E': '40 00 06 46|03 33', 'F': '00 06 46|03 33',
    'G': '45 36 16 05 01 10 30 41 43 23', 'H': '00 06|40 46|03 43', 'I': '20 26', 'J': '01 10 20 31 36',
    'K': '00 06|46 02|13 40', 'L': '06 00 40', 'M': '00 06 22 46 40', 'N': '00 06 40 46',
    'O': '10 01 05 16 36 45 41 30 10', 'P': '00 06 36 45 44 33 03', 'Q': '10 01 05 16 36 45 41 30 10|22 40',
    'R': '00 06 36 45 44 33 03|23 40', 'S': '45 36 16 05 04 13 33 42 41 30 10 01', 'T': '20 26|06 46',
    'U': '06 01 10 30 41 46', 'V': '06 20 46', 'W': '06 10 24 30 46', 'X': '00 46|06 40',
    'Y': '06 23 46|23 20', 'Z': '06 46 00 40', '0': '10 01 05 16 36 45 41 30 10', '1': '14 26 20',
    '2': '05 16 36 45 44 00 40', '3': '06 46 23 33 42 41 30 10 01', '4': '30 36 02 42',
    '5': '46 06 03 33 42 41 30 10 01', '6': '36 16 05 01 10 30 41 42 33 03', '7': '06 46 10',
    '8': '13 04 05 16 36 45 44 33 13 02 01 10 30 41 42 33', '9': '10 30 41 45 36 16 05 04 13 43',
    '&': '40 05 16 26 35 02 01 10 20 42', '.': '20 21', '-': '13 33', "'": '26 24', '/': '00 46',
    '!': '26 22|20 21', ' ': '', ':': '24 25|21 22',
}


def strokes(text, high):
    k, out, x = high / 6.0, [], 0.0
    for c in text.upper():
        wide = {'I': 1.6, '.': 1.6, "'": 1.6, ':': 1.6, '1': 3.0, ' ': 2.4, 'M': 5.0, 'W': 5.4, '!': 1.6}.get(c, 4.0)
        s, off = (wide / 4.0 if wide > 2.5 else 1.0), (0.0 if wide > 2.5 else 2.0 - wide / 2.0)
        for part in FONT.get(c, '').split('|'):
            q = [((int(p[0]) - off) * s * k + x, int(p[1]) * k) for p in part.split()]
            if len(q) > 1:
                out.append(np.array(q))
        x += (wide + 1.5) * k
    x -= 1.5 * k
    return [q - (x / 2.0, 0.0) for q in out], x


class Kit(Mesh):
    """Lightweight pure-numpy Kit compatible with greens_kit.py."""

    def __init__(self, fine=True, seed=1):
        super().__init__()
        self.fine = fine
        self.parts = []
        self.R, self.o = np.eye(3), np.zeros(3)
        self.r = np.random.default_rng(seed)

    @contextmanager
    def at(self, x=0.0, y=0.0, z=0.0, turn=0.0, tilt=0.0, roll=0.0, scale=1.0):
        keep = self.R, self.o
        self.o = np.array([x, y, z], float) @ self.R + self.o
        rot = turn_matrix(turn, tilt, roll)
        sc = rot * np.asarray(scale, float)[..., None] if np.ndim(scale) else rot * scale
        self.R = sc @ self.R
        yield self
        self.R, self.o = keep

    def _put(self, p, n, m, ao, uv, tri):
        tint = None
        if isinstance(m, tuple):
            m, tint = m
        p = np.asarray(p, float).reshape(-1, 3)
        n = np.asarray(n, float).reshape(-1, 3) @ np.linalg.inv(self.R).T
        n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
        k = len(p)
        if tint is not None:
            uv = np.tile(_coded(tint), (k, 1))
        elif uv is None:
            uv = np.tile((-7.0 if mat(m) == mat('glass') else 0.0, 0.0), (k, 1))
        tri = np.asarray(tri, int).reshape(-1, 3)
        if np.linalg.det(self.R) < 0:
            tri = tri[:, ::-1]
        pw = p @ self.R + self.o
        ao_arr = np.broadcast_to(np.asarray(ao, float), (k,)).copy()
        # Subtle natural sky/ground occlusion so models never look flatly lit
        if mat(m) not in (mat('lamp'), mat('leaves'), mat('flowers')):
            up = np.clip(n[:, 1] * 0.14 + 0.88, 0.62, 1.0)
            foot = np.clip(0.78 + 0.22 * np.clip(pw[:, 1] / 0.55, 0.0, 1.0), 0.78, 1.0)
            ao_arr = np.clip(ao_arr * up * foot, 0.25, 1.0)
        self.parts.append((pw, n, np.full(k, mat(m)), ao_arr, np.asarray(uv, float), tri))
        return self

    def poly(self, pts, m, ao=1.0, uv=None, n=None, two=False):
        p = np.asarray(pts, float)
        k = len(p)
        if k < 3:
            return self
        if n is None:
            a = p - p[0]
            nv = np.cross(a[1:-1], a[2:]).sum(0)
            s = np.linalg.norm(nv)
            if s < 1e-10:
                return self
            n = nv / s
        n = np.asarray(n, float)
        n_arr = np.tile(n, (k, 1)) if n.ndim == 1 else n
        tri = np.array([(0, i, i + 1) for i in range(1, k - 1)], int)
        self._put(p, n_arr, m, ao, uv, tri)
        if two:
            self._put(p, -n_arr, m, ao, uv, tri[:, ::-1])
        return self

    def disc_z(self, cx, cy, r, z, m, n=18, back=False, arc=1.0, a0=0.0, ao=1.0):
        """A vertical circular (or semicircular) disc in the XY plane at z, facing +z (or -z if back=True)."""
        if arc >= 1.0 - 1e-6:
            ang = a0 + np.linspace(0.0, 2.0 * PI, n, endpoint=False)
            pts = np.stack([cx + r * np.cos(ang), cy + r * np.sin(ang), np.full(n, z)], 1)
        else:
            ang = a0 + np.linspace(0.0, 2.0 * PI * arc, n + 1)
            pts = np.stack([cx + r * np.cos(ang), cy + r * np.sin(ang), np.full(n + 1, z)], 1)
            pts = np.vstack([[cx, cy, z], pts])
        if back:
            pts = pts[::-1]
        return self.poly(pts, m, ao=ao, n=(0.0, 0.0, -1.0 if back else 1.0))

    def quads(self, q, m, n=None, ao=1.0, uv=None, two=False):
        q = np.asarray(q, float).reshape(-1, 4, 3)
        if not len(q):
            return self
        if n is None:
            nv = np.cross(q[:, 2] - q[:, 0], q[:, 3] - q[:, 1])
            keep = np.linalg.norm(nv, axis=1) > 1e-10
            if not keep.any():
                return self
            q, nv = q[keep], nv[keep]
            if uv is not None:
                uv = np.asarray(uv, float).reshape(-1, 4, 2)[keep]
            n = np.repeat(nv / np.linalg.norm(nv, axis=1, keepdims=True), 4, 0)
        k = len(q)
        b = np.arange(k)[:, None] * 4
        tri = np.concatenate([b + (0, 1, 2), b + (0, 2, 3)])
        ao_arr = np.asarray(ao, float)
        ao_arr = np.tile(ao_arr, k) if ao_arr.ndim == 1 and len(ao_arr) == 4 else ao_arr
        uv_flat = None if uv is None else np.asarray(uv, float).reshape(-1, 2)
        self._put(q.reshape(-1, 3), n, m, ao_arr, uv_flat, tri)
        if two:
            self._put(q.reshape(-1, 3), -np.asarray(n, float).reshape(-1, 3), m, ao_arr, uv_flat, tri[:, ::-1])
        return self

    def rect(self, x0, y0, x1, y1, z, m, ao=1.0, uv=None):
        return self.poly([(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], m, ao, uv)

    def floor(self, x0, z0, x1, z1, y, m, up=True, cell=0.0, ao=1.0):
        i, j = (max(1, int(round((b - a) / cell))) if cell and self.fine else 1 for a, b in ((x0, x1), (z0, z1)))
        x, z = np.meshgrid(np.linspace(x0, x1, i + 1), np.linspace(z0, z1, j + 1), indexing='ij')
        return self.sheet(np.stack([x, np.full(x.shape, y), z], -1), m, flip=up, smooth=False, weld=True, ao=ao)

    def sheet(self, g, m, flip=False, smooth=True, two=False, ao=1.0, around=False, along=False, uv=None, weld=False):
        g = np.asarray(g, float)
        a, b = g.shape[:2]
        if smooth or weld:
            def grad(v, closed, ax):
                if closed:
                    w = np.moveaxis(v, ax, 0)
                    d = np.empty_like(w)
                    d[1:-1] = w[2:] - w[:-2]
                    d[0] = d[-1] = w[1] - w[-2]
                    return np.moveaxis(d, 0, ax)
                return np.gradient(v, axis=ax)
            n = np.cross(grad(g, around, 0), grad(g, along, 1))
            l = np.linalg.norm(n, axis=2, keepdims=True)
            bad = l[..., 0] < 1e-9
            n = n / np.maximum(l, 1e-12)
            if bad.any():
                mean = np.where(bad[..., None], 0, n).sum((0, 1) if bad.sum() > a * b * 0.5 else (0,), keepdims=True)
                near = np.roll(n, 1, 1) + np.roll(n, -1, 1)
                near = np.where(np.linalg.norm(near, axis=2, keepdims=True) > 1e-6, near, mean)
                n = np.where(bad[..., None], near, n)
            i, j = np.meshgrid(np.arange(a - 1), np.arange(b - 1), indexing='ij')
            k = (i * b + j).ravel()
            t = np.concatenate([np.stack([k, k + b, k + b + 1], 1), np.stack([k, k + b + 1, k + 1], 1)])
            for s in ((1, -1) if two else ((-1,) if flip else (1,))):
                self._put(g.reshape(-1, 3), n.reshape(-1, 3) * s, m,
                          ao if np.ndim(ao) == 0 else np.asarray(ao).ravel(),
                          None if uv is None else np.asarray(uv).reshape(-1, 2),
                          t if s > 0 else t[:, ::-1])
            return self
        q = np.stack([g[:-1, :-1], g[1:, :-1], g[1:, 1:], g[:-1, 1:]], 2).reshape(-1, 4, 3)
        if flip:
            q = q[:, ::-1]
        w = None
        if uv is not None:
            uv = np.asarray(uv, float)
            w = np.stack([uv[:-1, :-1], uv[1:, :-1], uv[1:, 1:], uv[:-1, 1:]], 2).reshape(-1, 4, 2)
            w = w[:, ::-1] if flip else w
        return self.quads(q, m, uv=w, two=two, ao=ao if np.ndim(ao) == 0 else 1.0)

    def box(self, x0, y0, z0, x1, y1, z1, m, skip='', bevel=0.0, ao=1.0):
        x0, x1 = (x0, x1) if x0 <= x1 else (x1, x0)
        y0, y1 = (y0, y1) if y0 <= y1 else (y1, y0)
        z0, z1 = (z0, z1) if z0 <= z1 else (z1, z0)
        return self.boxes([(x0, y0, z0, x1, y1, z1)], m, skip, ao)

    def boxes(self, b, m, skip='', ao=1.0):
        b = np.asarray(b, float).reshape(-1, 6)
        if not len(b):
            return self
        x0, y0, z0, x1, y1, z1 = b.T
        s = np.stack
        faces = {
            'f': [(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)],
            'b': [(x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0)],
            'l': [(x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0)],
            'r': [(x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1)],
            'u': [(x0, y1, z1), (x1, y1, z1), (x1, y1, z0), (x0, y1, z0)],
            'd': [(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)],
        }
        q = [s([s(c, 1) for c in f], 1) for k, f in faces.items() if k not in skip]
        if not q:
            return self
        return self.quads(np.concatenate(q), m, ao=ao)

    def bars(self, a, b, w, m, d=None, up=(0, 1, 0), caps=False):
        a, b = np.asarray(a, float).reshape(-1, 3), np.asarray(b, float).reshape(-1, 3)
        if not len(a):
            return self
        t = b - a
        l = np.linalg.norm(t, axis=1, keepdims=True)
        keep = l[:, 0] > 1e-6
        if not keep.any():
            return self
        a, b, t = a[keep], b[keep], t[keep] / l[keep]
        u = np.broadcast_to(np.asarray(up, float), t.shape).copy()
        u[np.abs((t * u).sum(1)) > 0.97] = (0, 0, 1) if abs(up[2]) < 0.5 else (1, 0, 0)
        s = np.cross(t, u)
        s /= np.linalg.norm(s, axis=1, keepdims=True)
        v = np.cross(s, t)
        w = np.broadcast_to(np.asarray(w, float), (len(a),))[:, None] / 2.0
        d = w if d is None else np.broadcast_to(np.asarray(d, float), (len(a),))[:, None] / 2.0
        c = [s * w * i + v * d * j for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        q = [np.stack([a + c[i], a + c[j], b + c[j], b + c[i]], 1)[:, ::-1] for i, j in ((0, 1), (1, 2), (2, 3), (3, 0))]
        if caps:
            q += [np.stack([a + c[k] for k in range(4)], 1), np.stack([b + c[k] for k in (3, 2, 1, 0)], 1)]
        return self.quads(np.concatenate(q), m)

    def line(self, pts, w, m, d=None, up=(0, 1, 0), closed=False):
        p = np.asarray(pts, float)
        return self.bars(p if closed else p[:-1], np.roll(p, -1, 0) if closed else p[1:], w, m, d, up)

    def tube(self, path, r, m, n=6, ao=1.0, cap=True, closed=False):
        p = np.asarray(path, float)
        r = np.broadcast_to(np.asarray(r, float), (len(p),))
        t = np.gradient(p, axis=0)
        if closed:
            t[0] = t[-1] = p[1] - p[-2]
        t /= np.maximum(np.linalg.norm(t, axis=1, keepdims=True), 1e-12)
        a = np.cross((0.0, 1.0, 0.0) if abs(t[0][1]) < 0.9 else (1.0, 0.0, 0.0), t[0])
        a /= max(np.linalg.norm(a), 1e-12)
        w = np.linspace(0, 2 * PI, n + 1)
        rings = []
        for i in range(len(p)):
            a = a - t[i] * (a @ t[i])
            a /= max(np.linalg.norm(a), 1e-12)
            c = np.cross(t[i], a)
            rings.append(p[i] + r[i] * (np.cos(w)[:, None] * a + np.sin(w)[:, None] * c))
        g = np.array(rings)
        self.sheet(g, m, flip=True, around=closed, along=True, ao=ao)
        if cap and not closed:
            self.poly(g[-1][:-1], m, ao)
            self.poly(g[0][:-1][::-1], m, ao)
        return self

    def lathe(self, profile, n, m, centre=(0, 0, 0), ao=1.0, sharp=50.0, cap=True, arc=1.0, a0=0.0):
        q = np.asarray(profile, float)
        ang = a0 + np.linspace(0, 2 * PI * arc, n + 1)
        cs, sn = np.cos(ang), np.sin(ang)
        runs, at = [], 0
        d = np.diff(q, axis=0)
        for i in range(1, len(d)):
            u, v = d[i - 1], d[i]
            if (u @ v) < math.cos(math.radians(sharp)) * np.linalg.norm(u) * np.linalg.norm(v) - 1e-12:
                runs.append(q[at:i + 1])
                at = i
        runs.append(q[at:])
        smooth = n > 8
        o = np.asarray(centre, float)
        for run in runs:
            if len(run) < 2 or np.abs(np.diff(run, axis=0)).sum() < 1e-9:
                continue
            g = np.stack([np.stack([o[0] + r * cs, np.full(n + 1, o[1] + y), o[2] - r * sn], 1) for r, y in run], 1)
            self.sheet(g, m, smooth=smooth, around=arc == 1.0, ao=ao)
        if cap and q[-1, 0] > 1e-6 and arc == 1.0:
            self.poly([o + (q[-1, 0] * cs[k], q[-1, 1], -q[-1, 0] * sn[k]) for k in range(n)], m, ao)
        return self

    def gable(self, x0, x1, z0, z1, y, h, m, over=0.3, wall=None, thick=0.15, hip0=0.0, hip1=0.0):
        zm, r = (z0 + z1) / 2.0, h / ((z1 - z0) / 2.0)
        e = over
        a = [(x0 - e, y - e * r, z1 + e), (x1 + e, y - e * r, z1 + e),
             (x1 + (e if not hip1 else -hip1), y + h, zm), (x0 - (e if not hip0 else -hip0), y + h, zm)]
        b = [(x1 + e, y - e * r, z0 - e), (x0 - e, y - e * r, z0 - e), a[3], a[2]]
        self.poly(a, m)
        self.poly(b, m)
        if hip1:
            self.poly([a[1], b[0], a[2]], m)
        if hip0:
            self.poly([b[1], a[0], a[3]], m)
        for p, q in ((a[0], a[1]), (b[0], b[1])):
            if self.fine:
                self.poly([(p[0], p[1] - thick, p[2]), (q[0], q[1] - thick, q[2]), q, p], m)
        if wall:
            if not hip1:
                self.poly([(x1, y, z1), (x1, y, z0), (x1, y + h, zm)], wall)
            if not hip0:
                self.poly([(x0, y, z0), (x0, y, z1), (x0, y + h, zm)], wall)
        return self

    def letters(self, text, x, y, z, high, m, w=None, deep=0.01, wide=None, lift=0.004, neon=None, backs=True):
        lines_, l = strokes(text, high)
        if wide and l > wide:
            high *= wide / l
            lines_, l = strokes(text, high)
        w = w or high * 0.16
        a, b = [], []
        for q in lines_:
            a.append(q[:-1])
            b.append(q[1:])
        if not a:
            return self
        a, b = np.concatenate(a), np.concatenate(b)
        d = (b - a) / np.maximum(np.linalg.norm(b - a, axis=1, keepdims=True), 1e-9) * w * 0.5
        a, b = a - d * 0.98, b + d * 0.98
        n = np.stack([-d[:, 1], d[:, 0]], 1)
        o = np.array([x, y])
        q = np.stack([a - n, b - n, b + n, a + n], 1) + o
        z1 = z + lift + deep
        self.quads(np.dstack([q, np.full(q.shape[:2], z1)]), m)
        if self.fine and deep > 0.02:
            for i in range(4):
                s, t = q[:, i], q[:, (i + 1) % 4]
                self.quads(np.stack([np.c_[s, np.full(len(s), z + lift)], np.c_[t, np.full(len(s), z + lift)],
                                     np.c_[t, np.full(len(s), z1)], np.c_[s, np.full(len(s), z1)]], 1), m)
        return self

    def rail(self, pts, h, m, post=2.0, bars=2, r=0.025, post_r=0.03, closed=False):
        p = np.asarray(pts, float)
        if closed:
            p = np.concatenate([p, p[:1]])
        up = np.array([0.0, 1.0, 0.0])
        for k in (range(bars) if self.fine else (0,)):
            self.line(p + up * h * (1.0 - k / max(1, bars)), r * 2, m)
        a = []
        for s, t in zip(p[:-1], p[1:]):
            n = max(1, int(round(np.linalg.norm(t - s) / post)))
            if not self.fine:
                n = max(1, n // 2)
            a += [s + (t - s) * i / n for i in range(n + 1)]
        if a:
            a = np.unique(np.round(np.array(a), 4), axis=0)
            self.bars(a, a + up * h, post_r * 2, m, up=(0, 0, 1))
        return self

    def lattice(self, a0, a1, b0, b1, n, w, m, ends=True, cross=False):
        a0, a1, b0, b1 = (np.asarray(v, float) for v in (a0, a1, b0, b1))
        t = np.linspace(0, 1, n + 1)[:, None]
        a, b = a0 + (a1 - a0) * t, b0 + (b1 - b0) * t
        s, e = [a[0], b[0]], [a[-1], b[-1]]
        for i in range(n):
            if cross or i % 2 == 0:
                s.append(a[i]); e.append(b[i + 1])
            if cross or i % 2:
                s.append(b[i]); e.append(a[i + 1])
        if ends:
            s += list(a); e += list(b)
        out = np.cross(a1 - a0, b0 - a0)
        out = out / max(np.linalg.norm(out), 1e-9)
        size = np.full(len(s), w * 0.6)
        size[:2] = w
        return self.bars(np.array(s), np.array(e), size, m, up=out)

    def mast(self, w0, w1, h, n, bar, m, z=1.0, cross=False, y=0.0):
        c = [(-1, z), (1, z), (1, -z), (-1, -z)]
        for i in range(4):
            (ax, az), (bx, bz) = c[i], c[(i + 1) % 4]
            self.lattice((ax * w0 / 2, y, az * w0 / 2), (ax * w1 / 2, y + h, az * w1 / 2),
                         (bx * w0 / 2, y, bz * w0 / 2), (bx * w1 / 2, y + h, bz * w1 / 2), n, bar, m, cross=cross)
        return self

    def spray(self, at, w, h, turn=0.0, lean=0.0, material='flowers', cell=None, ao=1.0, n=None):
        """A crossed or single double-sided botanical card (leaves or flowers)."""
        c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        a = np.array([c, 0.0, s]) * (w * 0.5)
        up = np.array([-s * math.sin(lean), math.cos(lean), c * math.sin(lean)]) * h
        o = np.asarray(at, float)
        q = np.array([o - a, o + a, o + a + up, o - a + up])
        if cell is not None:
            u0, v0, u1, v1 = cell
        elif material == 'leaves':
            u0, v0, u1, v1 = (0.003, 0.503, 0.497, 0.997)
        else:
            u0, v0, u1, v1 = (0.0, 0.0, 1.0, 1.0)
        uv = np.array([(u0, v0), (u1, v0), (u1, v1), (u0, v1)])
        if n is None:
            nv = np.cross(q[1] - q[0], q[3] - q[0])
            nv = nv / max(np.linalg.norm(nv), 1e-9)
        else:
            nv = np.asarray(n, float)
        self.poly(q, material, ao=ao, uv=uv, n=nv, two=True)
        return self

    def arrays(self):
        if not self.parts:
            return (np.zeros((0, 3)),) * 2 + (np.zeros(0, int), np.zeros(0), np.zeros((0, 2)), np.zeros((0, 3), int))
        base = np.cumsum([0] + [len(p[0]) for p in self.parts])
        c = [np.concatenate([p[i] for p in self.parts]) for i in range(5)]
        return (c[0] * M, c[1], c[2], c[3], c[4], np.concatenate([p[5] + b for p, b in zip(self.parts, base)]))

    def triangles(self):
        return sum(len(p[5]) for p in self.parts)
