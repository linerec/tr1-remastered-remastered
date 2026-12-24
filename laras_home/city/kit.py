"""A larger modelling kit for great buildings, ships and machines. In metres: x along the front, y up, z out of it.

Kit is a Mesh (mesh.py), so pack.py takes what it makes. It adds frames to work in, walls with openings of any shape,
mouldings swept round a plan, shells, lattices, letters, paint face by face, and light baked into the corners.
Models are functions build(k): k.fine says whether the near or the far version is wanted.
"""
import hashlib
import math
import os
import tempfile
from contextlib import contextmanager
from pathlib import Path

import mapbox_earcut as earcut
import numpy as np

from mesh import Mesh, mat

M = 434.
PI = math.pi


def rgb(*c):
    return c[0] | c[1] << 8 | c[2] << 16 | 255 << 24


def _coded(tint):
    """Paint travels in the corner's uv: 565 in u, and v at its very end says so (city_shaders.h, mesh_vs)."""
    r, g, b = tint & 255, tint >> 8 & 255, tint >> 16 & 255
    return ((r >> 3 << 11 | g >> 2 << 5 | b >> 3)/65535.-.5)*16., -8.


def turn_matrix(turn=0., tilt=0., roll=0.):
    """Rows to multiply from the left: roll about z, then tilt about x, then turn about y as Mesh.add does. Degrees."""
    a, b, c = (math.radians(v) for v in (turn, tilt, roll))
    ry = np.array([[math.cos(a), 0, -math.sin(a)], [0, 1, 0], [math.sin(a), 0, math.cos(a)]])
    rx = np.array([[1, 0, 0], [0, math.cos(b), math.sin(b)], [0, -math.sin(b), math.cos(b)]])
    rz = np.array([[math.cos(c), math.sin(c), 0], [-math.sin(c), math.cos(c), 0], [0, 0, 1]])
    return rz@rx@ry


# ---------------------------------------------------------------------------------------------------- openings
class Hole:
    """A shape in a wall: corners counterclockwise."""

    def __init__(self, pts):
        self.p = np.asarray(pts, float)
        self.lo, self.hi = self.p.min(0), self.p.max(0)
        self.c = (self.lo+self.hi)/2
        self.w, self.h = self.hi-self.lo

    def moved(self, x, y=0.):
        return Hole(self.p+(x, y))

    def grown(self, d):
        """Every side further out by d (the shapes used here are convex)."""
        e = np.roll(self.p, -1, 0)-self.p
        e /= np.maximum(np.linalg.norm(e, axis=1, keepdims=True), 1e-9)
        n = np.stack([e[:, 1], -e[:, 0]], 1)
        m = n+np.roll(n, 1, 0)
        return Hole(self.p+m*(d/np.maximum((m*m).sum(1)/2, .3))[:, None])

    def span(self, v, axis=0):
        """Where the line x=v (axis 0) or y=v (axis 1) runs inside."""
        a, b = self.p, np.roll(self.p, -1, 0)
        s, t = a[:, axis]-v, b[:, axis]-v
        k = (s*t <= 0) & (np.abs(s-t) > 1e-9)
        o = 1-axis
        q = a[k, o]+(b[k, o]-a[k, o])*(s[k]/(s[k]-t[k]))
        return (q.min(), q.max()) if len(q) > 1 else (0., 0.)


def rect(x, y, w, h):
    return Hole([(x-w/2, y), (x+w/2, y), (x+w/2, y+h), (x-w/2, y+h)])


def arch(x, y, w, h, rise=None, n=12):
    """Round, or flatter with a rise of its own. h is the full height."""
    rise = w/2 if rise is None else rise
    r = (w*w/4+rise*rise)/(2*rise)
    a = math.asin(min(1., w/2/r))
    if rise > w/2+1e-6:
        a = PI-a
    t = np.linspace(a, -a, n+1)
    top = np.stack([x+r*np.sin(t), y+h-r+r*np.cos(t)], 1)
    return Hole(np.concatenate([[(x-w/2, y), (x+w/2, y)], top]))


def pointed(x, y, w, h, k=1., n=6):
    """A gothic arch; k: radius over width, 1 is equilateral."""
    r = k*w
    e = r-w/2
    rise = math.sqrt(r*r-e*e)
    a = math.asin(rise/r)
    t = np.linspace(0, a, n+1)
    right = np.stack([x-e+r*np.cos(t), y+h-rise+r*np.sin(t)], 1)
    left = np.stack([x+e-r*np.cos(t[::-1]), y+h-rise+r*np.sin(t[::-1])], 1)
    return Hole(np.concatenate([[(x-w/2, y), (x+w/2, y)], right, left[1:]]))


def disc(x, y, r, n=20, a0=0.):
    t = np.linspace(0, 2*PI, n, endpoint=False)+a0
    return Hole(np.stack([x+r*np.cos(t), y+r*np.sin(t)], 1))


def foil(x, y, r, lobes=4, n=4, a0=PI/4):
    """A quatrefoil and its kin."""
    q = r/(1+math.sin(PI/lobes))
    small = q*math.sin(PI/lobes)
    pts = []
    for i in range(lobes):
        a = a0+2*PI*i/lobes
        half = PI/2+PI/lobes*.98
        for t in np.linspace(-half, half, n+1)[:-1]:
            pts.append((x+q*math.cos(a)+small*math.cos(a+t), y+q*math.sin(a)+small*math.sin(a+t)))
    return Hole(pts)


# ---------------------------------------------------------------------------------------------------- letters
# Strokes on a grid 4 wide and 6 high; '|' lifts the pen.
FONT = {
    'A': '00 26 40|12 32', 'B': '00 06 36 45 44 33 03|33 42 41 30 00', 'C': '45 36 16 05 01 10 30 41', 'D': '00 06 26 44 42 20 00', 'E': '40 00 06 46|03 33',
    'F': '00 06 46|03 33', 'G': '45 36 16 05 01 10 30 41 43 23', 'H': '00 06|40 46|03 43', 'I': '20 26', 'J': '01 10 20 31 36', 'K': '00 06|46 02|13 40', 'L': '06 00 40',
    'M': '00 06 22 46 40', 'N': '00 06 40 46', 'O': '10 01 05 16 36 45 41 30 10', 'P': '00 06 36 45 44 33 03', 'Q': '10 01 05 16 36 45 41 30 10|22 40',
    'R': '00 06 36 45 44 33 03|23 40', 'S': '45 36 16 05 04 13 33 42 41 30 10 01', 'T': '20 26|06 46', 'U': '06 01 10 30 41 46', 'V': '06 20 46', 'W': '06 10 24 30 46',
    'X': '00 46|06 40', 'Y': '06 23 46|23 20', 'Z': '06 46 00 40', '0': '10 01 05 16 36 45 41 30 10', '1': '14 26 20', '2': '05 16 36 45 44 00 40', '3': '06 46 23 33 42 41 30 10 01',
    '4': '30 36 02 42', '5': '46 06 03 33 42 41 30 10 01', '6': '36 16 05 01 10 30 41 42 33 03', '7': '06 46 10', '8': '13 04 05 16 36 45 44 33 13 02 01 10 30 41 42 33',
    '9': '10 30 41 45 36 16 05 04 13 43', '&': '40 05 16 26 35 02 01 10 20 42', '.': '20 21', '-': '13 33', "'": '26 24', '/': '00 46', '!': '26 22|20 21', ' ': '',
}


def strokes(text, high):
    """Lines of a word, centred on 0: [(x, y) ...] each."""
    k, out, x = high/6., [], 0.
    for c in text.upper():
        wide = {'I': 1.6, '.': 1.6, "'": 1.6, '1': 3., ' ': 2.4, 'M': 5., 'W': 5.4, '!': 1.6}.get(c, 4.)
        s, off = (wide/4. if wide > 2.5 else 1.), (0 if wide > 2.5 else 2-wide/2)
        for part in FONT.get(c, '').split('|'):
            q = [((int(p[0])-off)*s*k+x, int(p[1])*k) for p in part.split()]
            if len(q) > 1:
                out.append(np.array(q))
        x += (wide+1.5)*k
    x -= 1.5*k
    return [q-(x/2, 0) for q in out], x


class Kit(Mesh):
    def __init__(self, fine=True, seed=1):
        super().__init__()
        self.fine = fine
        self.parts = []                       # points, normals, material, light, uv, triangles
        self.R, self.o = np.eye(3), np.zeros(3)
        self.r = np.random.default_rng(seed)
        self.windows = 0

    # ------------------------------------------------------------------------------------------ frames
    @contextmanager
    def at(self, x=0., y=0., z=0., turn=0., tilt=0., roll=0., scale=1.):
        keep = self.R, self.o
        self.o = np.array([x, y, z], float)@self.R+self.o
        self.R = (turn_matrix(turn, tilt, roll)*np.asarray(scale, float)[..., None] if np.ndim(scale) else turn_matrix(turn, tilt, roll)*scale)@self.R
        yield self
        self.R, self.o = keep

    def _put(self, p, n, m, ao, uv, tri):
        tint = None
        if isinstance(m, tuple):
            m, tint = m
        p = np.asarray(p, float).reshape(-1, 3)
        n = np.asarray(n, float).reshape(-1, 3)@np.linalg.inv(self.R).T
        n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
        k = len(p)
        if tint is not None:
            uv = np.tile(_coded(tint), (k, 1))
        elif uv is None:                                    # panes that show no room mirror the sky
            uv = np.tile((-7. if mat(m) == mat('glass') else 0., 0.), (k, 1))
        tri = np.asarray(tri, int).reshape(-1, 3)
        if np.linalg.det(self.R) < 0:
            tri = tri[:, ::-1]
        self.parts.append((p@self.R+self.o, n, np.full(k, mat(m)), np.broadcast_to(np.asarray(ao, float), (k,)).copy(), np.asarray(uv, float), tri))
        return self

    def poly(self, pts, m, ao=1., uv=None, n=None):
        """A flat face; corners counterclockwise as seen from outside, not necessarily convex."""
        p = np.asarray(pts, float)
        if n is None:
            a = p-p[0]
            n = np.cross(a[1:-1], a[2:]).sum(0)
            s = np.linalg.norm(n)
            if s < 1e-10:
                return self
            n = n/s
        n = np.asarray(n, float)
        flat = n if n.ndim == 1 else n.sum(0)
        k = len(p)
        if k < 5:
            tri = [(0, i, i+1) for i in range(1, k-1)]
        else:
            tri = _ears(p, flat, [k])
        return self._put(p, np.tile(n, (k, 1)) if n.ndim == 1 else n, m, ao, uv, tri)

    def quads(self, q, m, n=None, ao=1., uv=None, two=False):
        """Many separate quads at once: k x 4 x 3."""
        q = np.asarray(q, float).reshape(-1, 4, 3)
        if not len(q):
            return self
        if n is None:
            n = np.cross(q[:, 2]-q[:, 0], q[:, 3]-q[:, 1])
            keep = np.linalg.norm(n, axis=1) > 1e-10
            q, n = q[keep], n[keep]
            if uv is not None:
                uv = np.asarray(uv, float).reshape(-1, 4, 2)[keep]
            n = np.repeat(n/np.linalg.norm(n, axis=1, keepdims=True), 4, 0)
        k = len(q)
        b = np.arange(k)[:, None]*4
        tri = np.concatenate([b+(0, 1, 2), b+(0, 2, 3)])
        ao = np.asarray(ao, float)
        ao = np.tile(ao, k) if ao.ndim == 1 and len(ao) == 4 else ao
        self._put(q.reshape(-1, 3), n, m, ao, None if uv is None else np.asarray(uv).reshape(-1, 2), tri)
        if two:
            self._put(q.reshape(-1, 3), -np.asarray(n).reshape(-1, 3), m, ao, None if uv is None else np.asarray(uv).reshape(-1, 2), tri[:, ::-1])
        return self

    def rect(self, x0, y0, x1, y1, z, m, ao=1., uv=None):
        return self.poly([(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], m, ao, uv)

    def floor(self, x0, z0, x1, z1, y, m, up=True, cell=0., ao=1.):
        """A level field, in squares if light has to fall across it."""
        i, j = (max(1, int(round((b-a)/cell))) if cell and self.fine else 1 for a, b in ((x0, x1), (z0, z1)))
        x, z = np.meshgrid(np.linspace(x0, x1, i+1), np.linspace(z0, z1, j+1), indexing='ij')
        return self.sheet(np.stack([x, np.full(x.shape, y), z], -1), m, flip=up, smooth=False, weld=True, ao=ao)

    def sheet(self, g, m, flip=False, smooth=True, two=False, ao=1., around=False, along=False, uv=None, weld=False):
        """A skin through a grid of points a x b x 3; it faces da x db, or the other way. around, along: closed in a, in b."""
        g = np.asarray(g, float)
        a, b = g.shape[:2]
        if smooth or weld:
            def grad(v, closed, ax):
                if closed:                                  # first and last are the same place
                    w = np.moveaxis(v, ax, 0)
                    d = np.empty_like(w)
                    d[1:-1] = w[2:]-w[:-2]
                    d[0] = d[-1] = w[1]-w[-2]
                    return np.moveaxis(d, 0, ax)
                return np.gradient(v, axis=ax)
            n = np.cross(grad(g, around, 0), grad(g, along, 1))
            l = np.linalg.norm(n, axis=2, keepdims=True)
            bad = l[..., 0] < 1e-9
            n = n/np.maximum(l, 1e-12)
            if bad.any():                                   # a pole: borrow from the neighbours
                mean = np.where(bad[..., None], 0, n).sum((0, 1) if bad.sum() > a*b*.5 else (0,), keepdims=True)
                near = np.roll(n, 1, 1)+np.roll(n, -1, 1)
                near = np.where(np.linalg.norm(near, axis=2, keepdims=True) > 1e-6, near, mean)
                n = np.where(bad[..., None], near, n)
            i, j = np.meshgrid(np.arange(a-1), np.arange(b-1), indexing='ij')
            k = (i*b+j).ravel()
            t = np.concatenate([np.stack([k, k+b, k+b+1], 1), np.stack([k, k+b+1, k+1], 1)])
            for s in ((1, -1) if two else ((-1,) if flip else (1,))):
                self._put(g.reshape(-1, 3), n.reshape(-1, 3)*s, m, ao if np.ndim(ao) == 0 else np.asarray(ao).ravel(), None if uv is None else np.asarray(uv).reshape(-1, 2),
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
        return self.quads(q, m, uv=w, two=two, ao=ao if np.ndim(ao) == 0 else 1.)

    # ------------------------------------------------------------------------------------------ solids
    def box(self, x0, y0, z0, x1, y1, z1, m, skip='', bevel=0., ao=1.):
        if bevel and self.fine:
            c = min(bevel, (x1-x0)/2.2, (y1-y0)/2.2, (z1-z0)/2.2)
            hold = Mesh()._bevelled(x0, y0, z0, x1, y1, z1, 0, skip, c, ao)
            for p, n, _, a, _ in hold.f:
                self._put(p, n, m, a, None, [(0, i, i+1) for i in range(1, len(p)-1)])
            return self
        return self.boxes([(x0, y0, z0, x1, y1, z1)], m, skip, ao)

    def boxes(self, b, m, skip='', ao=1.):
        """Many boxes: rows of x0 y0 z0 x1 y1 z1."""
        b = np.asarray(b, float).reshape(-1, 6)
        if not len(b):
            return self
        x0, y0, z0, x1, y1, z1 = b.T
        s = np.stack
        faces = {'f': [(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)], 'b': [(x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0)],
                 'l': [(x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0)], 'r': [(x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1)],
                 'u': [(x0, y1, z1), (x1, y1, z1), (x1, y1, z0), (x0, y1, z0)], 'd': [(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)]}
        q = [s([s(c, 1) for c in f], 1) for k, f in faces.items() if k not in skip]
        if not q:
            return self
        return self.quads(np.concatenate(q), m, ao=ao)

    def bars(self, a, b, w, m, d=None, up=(0, 1, 0), caps=False):
        """Square bars from the points a to the points b, w wide (d deep)."""
        a, b = np.asarray(a, float).reshape(-1, 3), np.asarray(b, float).reshape(-1, 3)
        if not len(a):
            return self
        t = b-a
        l = np.linalg.norm(t, axis=1, keepdims=True)
        keep = l[:, 0] > 1e-6
        a, b, t = a[keep], b[keep], t[keep]/l[keep]
        u = np.broadcast_to(np.asarray(up, float), t.shape).copy()
        u[np.abs((t*u).sum(1)) > .97] = (0, 0, 1) if abs(up[2]) < .5 else (1, 0, 0)
        s = np.cross(t, u)
        s /= np.linalg.norm(s, axis=1, keepdims=True)
        v = np.cross(s, t)
        w = np.broadcast_to(np.asarray(w, float), (len(a),))[:, None]/2
        d = w if d is None else np.broadcast_to(np.asarray(d, float), (len(a),))[:, None]/2
        c = [s*w*i+v*d*j for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        q = [np.stack([a+c[i], a+c[j], b+c[j], b+c[i]], 1)[:, ::-1] for i, j in ((0, 1), (1, 2), (2, 3), (3, 0))]
        if caps:
            q += [np.stack([a+c[k] for k in range(4)], 1), np.stack([b+c[k] for k in (3, 2, 1, 0)], 1)]
        return self.quads(np.concatenate(q), m)

    def line(self, pts, w, m, d=None, up=(0, 1, 0), closed=False):
        p = np.asarray(pts, float)
        return self.bars(p if closed else p[:-1], np.roll(p, -1, 0) if closed else p[1:], w, m, d, up)

    def tube(self, path, r, m, n=6, ao=1., cap=True, closed=False):
        """A round bar along points; r may change along it."""
        p = np.asarray(path, float)
        r = np.broadcast_to(np.asarray(r, float), (len(p),))
        t = np.gradient(p, axis=0)
        if closed:
            t[0] = t[-1] = p[1]-p[-2]
        t /= np.maximum(np.linalg.norm(t, axis=1, keepdims=True), 1e-12)
        a = np.cross((0., 1., 0.) if abs(t[0][1]) < .9 else (1., 0., 0.), t[0])
        w = np.linspace(0, 2*PI, n+1)
        rings = []
        for i in range(len(p)):
            a = a-t[i]*(a@t[i])
            a /= np.linalg.norm(a)
            c = np.cross(t[i], a)
            rings.append(p[i]+r[i]*(np.cos(w)[:, None]*a+np.sin(w)[:, None]*c))
        g = np.array(rings)
        self.sheet(g, m, flip=True, around=closed, along=True, ao=ao)
        if cap and not closed:
            self.poly(g[-1][:-1], m, ao)
            self.poly(g[0][:-1][::-1], m, ao)
        return self

    def lathe(self, profile, n, m, centre=(0, 0, 0), ao=1., sharp=50., cap=True, arc=1., a0=0.):
        """A turned piece round y: (radius, y) upwards. Corners sharper than sharp stay corners."""
        q = np.asarray(profile, float)
        ang = a0+np.linspace(0, 2*PI*arc, n+1)
        cs, sn = np.cos(ang), np.sin(ang)
        runs, at = [], 0
        d = np.diff(q, axis=0)
        for i in range(1, len(d)):
            u, v = d[i-1], d[i]
            if (u@v) < math.cos(math.radians(sharp))*np.linalg.norm(u)*np.linalg.norm(v)-1e-12:
                runs.append(q[at:i+1])
                at = i
        runs.append(q[at:])
        smooth = n > 8
        o = np.asarray(centre, float)
        for run in runs:
            if len(run) < 2 or np.abs(np.diff(run, axis=0)).sum() < 1e-9:
                continue
            g = np.stack([np.stack([o[0]+r*cs, np.full(n+1, o[1]+y), o[2]-r*sn], 1) for r, y in run], 1)
            self.sheet(g, m, smooth=smooth, around=arc == 1., ao=ao)
        if cap and q[-1, 0] > 1e-6 and arc == 1.:
            self.poly([o+(q[-1, 0]*cs[k], q[-1, 1], -q[-1, 0]*sn[k]) for k in range(n)], m, ao)
        return self

    def plate(self, outer, holes, z0, z1, m, front=True, back=False, edge=False, reveal=None, open_=False):
        """A slab standing in the xy plane between z0 and z1 (z1 the front) with openings cut through it.

        The far version keeps only openings one can see through (open_)."""
        outer = outer if isinstance(outer, Hole) else Hole(outer)
        holes = list(holes) if self.fine or open_ else []
        ring = [outer.p]+[h.p[::-1] for h in holes]
        p = np.concatenate(ring)
        tri = earcut.triangulate_float64(p, np.cumsum([len(q) for q in ring]).astype(np.uint32)).reshape(-1, 3).astype(int)
        s = p[tri]
        cr = (s[:, 1, 0]-s[:, 0, 0])*(s[:, 2, 1]-s[:, 0, 1])-(s[:, 1, 1]-s[:, 0, 1])*(s[:, 2, 0]-s[:, 0, 0])
        tri = np.where((cr < 0)[:, None], tri[:, ::-1], tri)
        if front:
            self._put(np.c_[p, np.full(len(p), z1)], np.tile((0, 0, 1.), (len(p), 1)), m, 1., None, tri)
        if back:
            self._put(np.c_[p, np.full(len(p), z0)], np.tile((0, 0, -1.), (len(p), 1)), m, 1., None, tri[:, ::-1])
        rims = [(h.p, reveal or m) for h in holes]+([(outer.p[::-1], m)] if edge else [])
        for q, mm in rims:                                  # the sides look into the opening
            e = np.roll(q, -1, 0)
            f = np.stack([np.c_[q, np.full(len(q), z1)], np.c_[q, np.full(len(q), z0)], np.c_[e, np.full(len(q), z0)], np.c_[e, np.full(len(q), z1)]], 1)
            self.quads(f[:, ::-1], mm)
        return self

    def wall(self, x0, y0, x1, y1, z, m, holes=(), deep=.35, reveal=None, open_=False, back=False, thick=None, cell=0.):
        """A wall that faces +z at z. cell: cut into fields so that light can change across it."""
        if cell and self.fine and x1-x0 > cell*1.5:
            n = max(1, int(round((x1-x0)/cell)))
            cuts = np.linspace(x0, x1, n+1)
            for i in range(1, n):                           # never through an opening
                for h in holes:
                    if h.lo[0]-.05 < cuts[i] < h.hi[0]+.05:
                        cuts[i] = h.lo[0]-.1 if cuts[i]-h.lo[0] < h.hi[0]-cuts[i] else h.hi[0]+.1
            cuts = np.unique(cuts)
            for a, b in zip(cuts[:-1], cuts[1:]):
                self.wall(a, y0, b, y1, z, m, [h for h in holes if a <= h.c[0] < b], deep, reveal, open_, back, thick)
            return self
        t = thick or deep
        return self.plate([(x0, y0), (x1, y0), (x1, y1), (x0, y1)], holes, z-t, z, m, back=back, reveal=reveal, open_=open_)

    def ngon(self, h, z, m, uv=None, back=False, ao=1.):
        """An opening's own shape as a face."""
        p = np.c_[h.p, np.full(len(h.p), z)]
        if back:
            p = p[::-1]
            uv = None if uv is None else uv[::-1]
        return self.poly(p, m, ao, uv, n=(0, 0, -1.) if back else (0, 0, 1.))

    # ------------------------------------------------------------------------------------------ parts of buildings
    def room(self):
        """A number for the next window, so that every one has a room of its own behind it."""
        self.windows += 1
        k = self.windows*37 % 168
        return k % 12-5, k//12-7

    def glaze(self, h, z, deep=.25, cols=2, rows=3, frame=('gloss', rgb(236, 232, 222)), bar=.05, glass='glass', lit=True, sill=None, rim=.07, through=False):
        """Glass and bars in an opening of a wall whose face is at z."""
        fine = self.fine
        zp = z-deep if fine or through else z+.02
        if lit:
            a, b = self.room()
            f = (h.p-h.lo)/(h.hi-h.lo)
            uv = np.stack([a+.01+.98*f[:, 0], b+.01+.98*f[:, 1]], 1)
        else:
            uv = np.tile((-7., 0.), (len(h.p), 1))
        self.ngon(h, zp, glass, uv)
        d = .045 if fine else .012
        b = []
        for i in range(1, cols):
            x = h.lo[0]+h.w*i/cols
            y0, y1 = h.span(x)
            b.append((x-bar/2, y0, zp, x+bar/2, y1, zp+d))
        for j in range(1, rows):
            y = h.lo[1]+h.h*j/rows
            x0, x1 = h.span(y, 1)
            b.append((x0, y-bar/2, zp, x1, y+bar/2, zp+d*.8))
        self.boxes(b, frame, 'b' if fine else 'blrud')
        if rim and fine:
            g = h.grown(-rim)
            self.plate(h, [g], zp, zp+d*1.3, frame)
        if sill:
            self.box(h.lo[0]-.12, h.lo[1]-.14, z-deep, h.hi[0]+.12, h.lo[1], z+.12, sill, 'b' if fine else 'bd')
        return self

    def around(self, h, w, z, out, m, foot=None):
        """A raised band round an opening: an architrave, an arch ring."""
        g = h.grown(w)
        q = g.p.copy()
        q[:, 1] = np.maximum(q[:, 1], h.lo[1] if foot is None else foot)
        return self.plate(Hole(q), [h], z, z+out, m, edge=self.fine, open_=True)

    def sweep(self, path, profile, m, closed=True, smooth=False, caps=True, side=1., corner=True):
        """A moulding run round a plan. path: (x, z); profile: (out, y) from below; it stands on the outside of a closed path.

        Open paths: out is to the right of the way as seen from above with x to the right and z towards the viewer... times side."""
        p = np.asarray(path, float)
        if closed and np.allclose(p[0], p[-1]):
            p = p[:-1]
        if closed:
            x, z = p.T
            if (x*np.roll(z, -1)-np.roll(x, -1)*z).sum() > 0:
                p = p[::-1]
        e = np.roll(p, -1, 0)-p
        if not closed:
            e = e[:-1]
        e /= np.maximum(np.linalg.norm(e, axis=1, keepdims=True), 1e-12)
        n = np.stack([-e[:, 1], e[:, 0]], 1)*side
        if closed:
            before = np.roll(n, 1, 0)
        else:
            n = np.concatenate([n, n[-1:]])
            before = np.concatenate([n[:1], n[:-1]])
        k = n+before
        k = k/np.maximum((k*k).sum(1, keepdims=True)/2, .15)
        q = np.asarray(profile, float)
        g = np.empty((len(p), len(q), 3))
        g[..., 0] = p[:, None, 0]+k[:, None, 0]*q[:, 0]
        g[..., 2] = p[:, None, 1]+k[:, None, 1]*q[:, 0]
        g[..., 1] = q[:, 1]
        ends = g[0], g[-1]
        if closed:
            g = np.concatenate([g, g[:1]])
        if smooth or not corner:
            self.sheet(g, m, flip=side < 0, around=closed, smooth=True)
        else:
            self.sheet(g, m, flip=side < 0, smooth=False)
        if caps and not closed and len(q) > 2:
            for r, s in zip(ends, (1, -1)):
                r = r[::-1] if s*side > 0 else r
                self.poly(r, m)
        return self

    def slab(self, path, y, m, up=True, holes=()):
        """A level face over a plan of (x, z)."""
        rings = [np.asarray(q, float) for q in (path, *holes)]
        p = np.concatenate(rings)
        q = np.stack([p[:, 0], np.full(len(p), y), p[:, 1]], 1)
        return self._put(q, np.tile((0, 1. if up else -1., 0), (len(q), 1)), m, 1., None, _ears(q, np.array([0, 1. if up else -1., 0]), np.cumsum([len(r) for r in rings])))

    def gable(self, x0, x1, z0, z1, y, h, m, over=.3, wall=None, thick=.15, hip0=0., hip1=0.):
        """A pitched roof, its ridge along x. hip: how far an end leans in."""
        zm, r = (z0+z1)/2, h/((z1-z0)/2)
        e = over
        a = [(x0-(e if not hip0 else e), y-e*r, z1+e), (x1+e, y-e*r, z1+e), (x1+(e if not hip1 else -hip1), y+h, zm), (x0-(e if not hip0 else -hip0), y+h, zm)]
        b = [(x1+e, y-e*r, z0-e), (x0-e, y-e*r, z0-e), a[3], a[2]]
        self.poly(a, m)
        self.poly(b, m)
        if hip1:
            self.poly([a[1], b[0], a[2]], m)
        if hip0:
            self.poly([b[1], a[0], a[3]], m)
        for p, q in ((a[0], a[1]), (b[0], b[1])):
            if self.fine:
                self.poly([(p[0], p[1]-thick, p[2]), (q[0], q[1]-thick, q[2]), q, p], m)
        if wall:
            if not hip1:
                self.poly([(x1, y, z1), (x1, y, z0), (x1, y+h, zm)], wall)
            if not hip0:
                self.poly([(x0, y, z0), (x0, y, z1), (x0, y+h, zm)], wall)
        return self

    def steps(self, x0, x1, z0, y0, y1, m, tread=.32, n=None, side=True):
        """A flight that climbs away from the viewer: from (z0, y0) back to (z0-n*tread, y1)."""
        n = n or max(1, int(round((y1-y0)/.165)))
        if not self.fine and n > 8:
            n = max(4, n//5)
            tread = tread*5
        h = (y1-y0)/n
        i = np.arange(n)
        z = z0-i*tread
        self.boxes(np.stack([np.full(n, x0), np.full(n, y0), z-tread, np.full(n, x1), y0+(i+1)*h, z], 1), m, 'bd' if side else 'bdlr')
        return z0-n*tread

    def column(self, x, z, y0, y1, r, m, n=None, fluted=False, square=True):
        """Base, a shaft that swells, a capital."""
        n = n or (16 if self.fine else 6)
        h = y1-y0
        if self.fine:
            self.lathe([(r*1.32, .18*r), (r*1.36, .34*r), (r*1.2, .5*r), (r*1.22, .62*r), (r*1.02, .74*r), (r, 1.1*r), (r*.99, h*.35), (r*.85, h-1.5*r), (r*.92, h-1.38*r), (r*.85, h-1.3*r),
                        (r*.88, h-.95*r), (r*1.22, h-.45*r)], n, m, (x, y0, z), cap=False)
        else:
            self.lathe([(r*1.2, 0), (r, r), (r*.86, h-r*1.2), (r*1.2, h-r*.4)], n, m, (x, y0, z), cap=False)
        if square:
            self.box(x-1.35*r, y0, z-1.35*r, x+1.35*r, y0+.2*r, z+1.35*r, m, 'd')
            self.box(x-1.32*r, y1-.42*r, z-1.32*r, x+1.32*r, y1, z+1.32*r, m)
        return self

    def balustrade(self, a, b, y, m, h=1., gap=.42, w=.3, post=0.):
        """Balusters between two points of the plan."""
        a, b = np.asarray(a, float), np.asarray(b, float)
        d = b-a
        l = np.linalg.norm(d)
        with self.at(a[0], y, a[1], -math.degrees(math.atan2(d[1], d[0]))):
            self.box(0, 0, -w/2, l, .16*h, w/2, m, 'd')
            self.box(0, h-.16, -w/2-.03, l, h, w/2+.03, m)
            n = max(1, int(l/gap))
            if self.fine:
                for i in range(n):
                    self.lathe([(.05, .16*h), (.1, .34*h), (.045, .7*h), (.09, h-.16)], 5, m, (l*(i+.5)/n, 0, 0), cap=False)
            else:
                self.box(0, .16*h, -w*.12, l, h-.16, w*.12, m, 'udlr')
            for i in range(int(l/post)+1 if post else 0):
                x = min(l, i*post)
                self.box(x-w*.7, 0, -w*.7, x+w*.7, h+.06, w*.7, m, 'd')
        return self

    def letters(self, text, x, y, z, high, m, w=None, deep=.12, wide=None, lift=.03, neon=None, backs=True):
        """A word with its middle at x, standing on y, in front of z. neon: a glowing tube along the strokes."""
        lines_, l = strokes(text, high)
        if wide and l > wide:
            high *= wide/l
            lines_, l = strokes(text, high)
        w = w or high*.15
        a, b = [], []
        for q in lines_:
            a.append(q[:-1])
            b.append(q[1:])
        if not a:
            return self
        a, b = np.concatenate(a), np.concatenate(b)
        d = (b-a)/np.maximum(np.linalg.norm(b-a, axis=1, keepdims=True), 1e-9)*w*.5
        a, b = a-d*.98, b+d*.98
        n = np.stack([-d[:, 1], d[:, 0]], 1)
        o = np.array([x, y])
        q = np.stack([a-n, b-n, b+n, a+n], 1)+o
        z1 = z+lift+deep
        self.quads(np.dstack([q, np.full(q.shape[:2], z1)]), m)
        if self.fine and deep > .02:
            for i in range(4):
                s, t = q[:, i], q[:, (i+1) % 4]
                self.quads(np.stack([np.c_[s, np.full(len(s), z+lift)], np.c_[t, np.full(len(s), z+lift)], np.c_[t, np.full(len(s), z1)], np.c_[s, np.full(len(s), z1)]], 1), m)
        if neon:
            q = np.stack([a-n*.42, b-n*.42, b+n*.42, a+n*.42], 1)+o
            self.quads(np.dstack([q, np.full(q.shape[:2], z1+.05)]), ('lamp', neon))
        return self

    def rail(self, pts, h, m, post=2., bars=2, r=.025, post_r=.03, closed=False):
        """A handrail along points in space."""
        p = np.asarray(pts, float)
        if closed:
            p = np.concatenate([p, p[:1]])
        up = np.array([0, 1., 0])
        for k in range(bars) if self.fine else (0, ):
            self.line(p+up*h*(1-k/max(1, bars)), r*2, m)
        a = []
        for s, t in zip(p[:-1], p[1:]):
            n = max(1, int(round(np.linalg.norm(t-s)/post)))
            if not self.fine:
                n = max(1, n//2)
            a += [s+(t-s)*i/n for i in range(n+1)]
        if a:
            a = np.unique(np.round(np.array(a), 4), axis=0)
            self.bars(a, a+up*h, post_r*2, m, up=(0, 0, 1))
        return self

    def lattice(self, a0, a1, b0, b1, n, w, m, ends=True, cross=False):
        """Two chords a0-a1 and b0-b1 with n panels of bracing between them."""
        a0, a1, b0, b1 = (np.asarray(v, float) for v in (a0, a1, b0, b1))
        t = np.linspace(0, 1, n+1)[:, None]
        a, b = a0+(a1-a0)*t, b0+(b1-b0)*t
        s, e = [a[0], b[0]], [a[-1], b[-1]]
        for i in range(n):
            if cross or i % 2 == 0:
                s.append(a[i])
                e.append(b[i+1])
            if cross or i % 2:
                s.append(b[i])
                e.append(a[i+1])
        if ends:
            s += list(a[::1])
            e += list(b[::1])
        out = np.cross(a1-a0, b0-a0)
        out = out/max(np.linalg.norm(out), 1e-9)
        k = len(s)
        size = np.full(k, w*.6)
        size[:2] = w
        return self.bars(np.array(s), np.array(e), size, m, up=out)

    def mast(self, w0, w1, h, n, bar, m, z=1., cross=False, y=0.):
        """A square lattice tower on the origin."""
        c = [(-1, z), (1, z), (1, -z), (-1, -z)]
        for i in range(4):
            (ax, az), (bx, bz) = c[i], c[(i+1) % 4]
            self.lattice((ax*w0/2, y, az*w0/2), (ax*w1/2, y+h, az*w1/2), (bx*w0/2, y, bz*w0/2), (bx*w1/2, y+h, bz*w1/2), n, bar, m, cross=cross)
        return self

    # ------------------------------------------------------------------------------------------ out
    def arrays(self):
        if not self.parts:
            return (np.zeros((0, 3)),)*2+(np.zeros(0, int), np.zeros(0), np.zeros((0, 2)), np.zeros((0, 3), int))
        base = np.cumsum([0]+[len(p[0]) for p in self.parts])
        c = [np.concatenate([p[i] for p in self.parts]) for i in range(5)]
        return (c[0]*M, c[1], c[2], c[3], c[4], np.concatenate([p[5]+b for p, b in zip(self.parts, base)]))

    def triangles(self):
        return sum(len(p[5]) for p in self.parts)


def _ears(p, n, ends):
    """Triangles of a flat outline in space, whatever its shape."""
    k = int(np.argmax(np.abs(n)))
    i, j = [(1, 2), (2, 0), (0, 1)][k]
    q = np.stack([p[:, i], p[:, j]], 1)*((1, 1) if n[k] > 0 else (1, -1))
    tri = earcut.triangulate_float64(q, np.asarray(ends, np.uint32)).reshape(-1, 3).astype(int)
    s = q[tri]
    c = (s[:, 1, 0]-s[:, 0, 0])*(s[:, 2, 1]-s[:, 0, 1])-(s[:, 1, 1]-s[:, 0, 1])*(s[:, 2, 0]-s[:, 0, 0])
    return np.where((c < 0)[:, None], tri[:, ::-1], tri)


# ---------------------------------------------------------------------------------------------------- light
def _tree(p0, e1, e2):
    """Boxes round the triangles, split in the middle of the longest side. Leaves hold up to 4."""
    lo = np.minimum(np.minimum(p0, p0+e1), p0+e2)
    hi = np.maximum(np.maximum(p0, p0+e1), p0+e2)
    mid = (lo+hi)/2
    order = np.arange(len(p0))
    boxes, links = [], []

    def go(a, b):
        me = len(boxes)
        s = order[a:b]
        boxes.append(np.concatenate([lo[s].min(0), hi[s].max(0)]))
        links.append((0, 0))
        if b-a <= 4:
            links[me] = (-a-1, b-a)
            return me
        c = mid[s]
        ax = int(np.argmax(np.ptp(c, axis=0)))
        h = (b-a)//2
        order[a:b] = s[np.argpartition(c[:, ax], h)]
        go(a, a+h)
        links[me] = (go(a+h, b), 0)
        return me
    import sys
    sys.setrecursionlimit(10000)
    go(0, len(p0))
    return np.array(boxes), np.array(links, np.int64), order


def _baker():
    from numba import njit, prange

    @njit(parallel=True, fastmath=True, cache=False)
    def bake(pts, nor, boxes, links, p0, e1, e2, rays, reach, ground):
        out = np.ones(len(pts), np.float64)
        for i in prange(len(pts)):
            n0, n1, n2 = nor[i]
            sign = 1. if n2 >= 0 else -1.
            a = -1./(sign+n2)
            b = n0*n1*a
            t0, t1, t2 = 1.+sign*n0*n0*a, sign*b, -sign*n0
            s0, s1, s2 = b, sign+n1*n1*a, -n1
            stack = np.empty(64, np.int64)
            total = 0.
            for k in range(len(rays)):
                x, y, z = rays[k]
                d0, d1, d2 = t0*x+s0*y+n0*z, t1*x+s1*y+n1*z, t2*x+s2*y+n2*z
                o0, o1, o2 = pts[i]
                best = reach
                if ground and d1 < -1e-6 and -o1/d1 < best and o1 > 0:
                    best = -o1/d1
                i0 = 1./d0 if abs(d0) > 1e-12 else 1e12
                i1 = 1./d1 if abs(d1) > 1e-12 else 1e12
                i2 = 1./d2 if abs(d2) > 1e-12 else 1e12
                top = 1
                stack[0] = 0
                while top:
                    top -= 1
                    q = stack[top]
                    u, v = (boxes[q, 0]-o0)*i0, (boxes[q, 3]-o0)*i0
                    lo, hi = min(u, v), max(u, v)
                    u, v = (boxes[q, 1]-o1)*i1, (boxes[q, 4]-o1)*i1
                    lo, hi = max(lo, min(u, v)), min(hi, max(u, v))
                    u, v = (boxes[q, 2]-o2)*i2, (boxes[q, 5]-o2)*i2
                    lo, hi = max(lo, min(u, v)), min(hi, max(u, v))
                    if hi < max(lo, 0.) or lo > best:
                        continue
                    l, c = links[q]
                    if l >= 0:
                        stack[top] = q+1
                        stack[top+1] = l
                        top += 2
                        continue
                    for j in range(-l-1, -l-1+c):
                        h0, h1, h2 = d1*e2[j, 2]-d2*e2[j, 1], d2*e2[j, 0]-d0*e2[j, 2], d0*e2[j, 1]-d1*e2[j, 0]
                        det = e1[j, 0]*h0+e1[j, 1]*h1+e1[j, 2]*h2
                        if abs(det) < 1e-12:
                            continue
                        f = 1./det
                        r0, r1, r2 = o0-p0[j, 0], o1-p0[j, 1], o2-p0[j, 2]
                        u = f*(r0*h0+r1*h1+r2*h2)
                        if u < 0. or u > 1.:
                            continue
                        g0, g1, g2 = r1*e1[j, 2]-r2*e1[j, 1], r2*e1[j, 0]-r0*e1[j, 2], r0*e1[j, 1]-r1*e1[j, 0]
                        v = f*(d0*g0+d1*g1+d2*g2)
                        if v < 0. or u+v > 1.:
                            continue
                        t = f*(e2[j, 0]*g0+e2[j, 1]*g1+e2[j, 2]*g2)
                        if 1e-4 < t < best:
                            best = t
                total += 1.-(1.-best/reach)
            out[i] = total/len(rays)
        return out
    return bake


_bake = None


def lighten(p, n, tri, ao, reach=5., ground=True, rays=48, floor=.24, skip=None):
    """Corners and undersides see less sky: times what they had. In metres."""
    global _bake
    if not len(tri):
        return ao
    if _bake is None:
        _bake = _baker()
    # Points are taken a little way into their own faces, so that a foot sunk into the floor stays lit.
    mid = p[tri].mean(1)
    pull = np.zeros_like(p)
    count = np.zeros(len(p))
    for k in range(3):
        np.add.at(pull, tri[:, k], mid)
        np.add.at(count, tri[:, k], 1)
    pull = pull/np.maximum(count, 1)[:, None]-p
    l = np.linalg.norm(pull, axis=1, keepdims=True)
    at = p+pull*np.minimum(.3, .35/np.maximum(l, 1e-6))+n*.03
    cast = tri if skip is None else tri[~skip[tri[:, 0]]]
    p0, e1, e2 = p[cast[:, 0]], p[cast[:, 1]]-p[cast[:, 0]], p[cast[:, 2]]-p[cast[:, 0]]
    boxes, links, order = _tree(p0, e1, e2)
    k = np.arange(rays)+.5
    u, w = k/rays, k*2.399963
    r = np.sqrt(u)
    dirs = np.stack([r*np.cos(w), r*np.sin(w), np.sqrt(1-u)], 1)
    # One answer for corners in the same place that look the same way.
    key = np.round(np.concatenate([at*50, n*20], 1)).astype(np.int64)
    _, first, back = np.unique(key, axis=0, return_index=True, return_inverse=True)
    got = _bake(at[first], n[first], boxes, links, p0[order].copy(), e1[order].copy(), e2[order].copy(), dirs, float(reach), bool(ground))
    return ao*(floor+(1-floor)*np.clip(got*1.12, 0, 1)**.9)[back.ravel()]


class Ready(Mesh):
    """A finished model in level units."""

    def __init__(self, data):
        super().__init__()
        self.data = data

    def arrays(self):
        return self.data

    def triangles(self):
        return len(self.data[5])


CACHE = Path(os.environ.get('CITY_CACHE') or Path(tempfile.gettempdir())/'kingsmere_models')
_sources = {}


def _source(name):
    if name not in _sources:
        here = Path(__file__).parent
        _sources[name] = hashlib.sha1(b''.join((here/n).read_bytes() for n in ('kit.py', 'mesh.py', name+'.py') if (here/n).exists())).hexdigest()
    return _sources[name]


def make(build, fine, name='', key='', reach=5., ground=True, seed=1, **k):
    """Runs a build function, bakes its light, remembers the result between runs."""
    where = CACHE/f"{name or build.__name__}{'' if fine else '_far'}_{hashlib.sha1(repr((_source(build.__module__), key, reach, ground, seed, sorted(k.items()))).encode()).hexdigest()[:12]}.npz"
    if name is not None and where.exists():
        try:
            with np.load(where) as z:
                return Ready(tuple(z[f'a{i}'] for i in range(6)))
        except (OSError, ValueError, KeyError):
            pass
    kit = Kit(fine, seed)
    build(kit, **k)
    p, n, m, ao, uv, tri = kit.arrays()
    see = np.isin(m, [mat(x) for x in ('leaves', 'flowers', 'net')])
    ao = lighten(p/M, n, tri, ao, reach, ground, 48 if fine else 24, skip=see)
    data = (p.astype(np.float32), n.astype(np.float32), m.astype(np.int16), ao.astype(np.float32), uv.astype(np.float64), tri.astype(np.int32))
    if name is not None:
        CACHE.mkdir(parents=True, exist_ok=True)
        tmp = where.with_suffix(f'.{os.getpid()}.tmp.npz')
        np.savez(tmp, **{f'a{i}': a for i, a in enumerate(data)})
        os.replace(tmp, where)
    return Ready(data)


def model(build, name=None, **k):
    """A maker for props.PROPS."""
    def maker(fine):
        return make(build, fine, name or build.__name__, **k)
    maker.__name__ = name or build.__name__
    return maker


def split(ready, cell, cells=None):
    """One model as pieces on a grid of cell metres: {(i, j): (middle, Ready)}. The far version follows the near one's cells."""
    p, n, m, ao, uv, tri = ready.data
    if not len(tri):
        return {}
    c = p[tri].mean(1)[:, [0, 2]]/(cell*M)
    k = np.floor(c+.5).astype(int)
    if cells is not None:                                   # what lies outside goes to the nearest cell
        have = np.array(sorted(cells))
        d = ((k[:, None, :]-have[None])**2).sum(2)
        k = have[np.argmin(d, 1)]
    out = {}
    for key in np.unique(k, axis=0):
        t = tri[(k == key).all(1)]
        used, back = np.unique(t.ravel(), return_inverse=True)
        o = np.array([key[0]*cell*M, 0, key[1]*cell*M])
        out[tuple(int(v) for v in key)] = (o, Ready((p[used]-o, n[used], m[used], ao[used], uv[used], back.reshape(-1, 3))))
    return out
