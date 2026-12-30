"""The kit behind cars.py: smooth bodies from drawings. Millimetres in here, level units come out. y up, z ahead.

A Shell is an outline seen from above that changes with the height, closed by a lid; the edge between the two is
rolled. A Sheet is one surface of it with drawings laid on: what is drawn later covers what was drawn before, and
emit() cuts all of it along one grid, so the pieces share their corners and take their normals from the surface.
Everything is made for the half with x > 0 (the driver's left) and mirrored.
"""
import math

import mapbox_earcut as earcut
import numpy as np
import shapely
from shapely.geometry import LineString, Polygon, box
from shapely.ops import unary_union

from mesh import Mesh

MM = .434                       # level units in a millimetre


# ------------------------------------------------------------------------------------------------ colours
def dye(r, g, b, rough=.5, metal=False, within=False):
    """Any colour, not the thing's own: sRGB, packed into the corner's uv for the shader. within: lit by the lamp inside."""
    c = int(r) >> 3 << 11 | int(g) >> 2 << 5 | int(b) >> 3
    return 'livery', (c/65535*16-8, rough+metal+2*within)


PAINT = 'carpaint'
GLASS, DARK = ('carglass', (0., 0.)), ('carglass', (-7., 0.))       # one sees through the first
RUBBER = dye(11, 11, 12, .8)
GAP = RUBBER[0], (RUBBER[1][0], 3.8)            # shut lines: they sink into the paint further away
BLACK = dye(24, 24, 26, .55)                  # bumpers, mouldings
GREY = dye(74, 76, 78, .5)
CHROME = dye(206, 208, 212, .18, True)
SILVER = dye(158, 160, 164, .36)
INSIDE, SEAT, LINING = dye(36, 36, 39, .9, False, True), dye(58, 60, 68, .95, False, True), dye(150, 146, 136, .95, False, True)
CLEAR, RED, AMBER, WHITE, BLUE = (('lens', (k, 0.)) for k in range(5))


# ------------------------------------------------------------------------------------------------ lines
class Line:
    """v(t) through (t, v[, r]) points, corners rounded over r before and behind."""

    def __init__(self, *pts):
        T, V, self.knots, self.sharp = [], [], [], []
        n = len(pts)
        for i, q in enumerate(pts):
            t, v, r = q[0], q[1], q[2] if len(q) > 2 else 0
            if 0 < i < n-1 and r > 0:
                (a, va), (b, vb) = pts[i-1][:2], pts[i+1][:2]
                l, h = min(r, .49*(t-a)), min(r, .49*(b-t))
                s = np.linspace(0, 1, 25)
                p0, p2 = (t-l, v-(v-va)/(t-a)*l), (t+h, v+(vb-v)/(b-t)*h)
                T += list((1-s)**2*p0[0]+2*s*(1-s)*t+s*s*p2[0])
                V += list((1-s)**2*p0[1]+2*s*(1-s)*v+s*s*p2[1])
                self.knots += [t-l, t+h]
                self.sharp += [t-l, t+h] if r < 31 else []
            else:
                T.append(t)
                V.append(v)
                self.knots.append(t)
        T, V = np.array(T, float), np.array(V, float)
        if len(T) > 1:
            a, b = (V[1]-V[0])/(T[1]-T[0]), (V[-1]-V[-2])/(T[-1]-T[-2])
            T, V = np.r_[T[0]-3000, T, T[-1]+3000], np.r_[V[0]-3000*a, V, V[-1]+3000*b]
        self.T, self.V = T, V

    def __call__(self, t):
        return np.interp(t, self.T, self.V)


def fn(x):
    return x if callable(x) else Line((0., float(x)))


def simplify(q, tol):
    """Which samples a polyline in any number of dimensions needs."""
    keep = np.zeros(len(q), bool)
    keep[[0, -1]] = True
    todo = [(0, len(q)-1)]
    while todo:
        a, b = todo.pop()
        if b-a < 2:
            continue
        s = np.linspace(0, 1, b-a+1)[1:-1, None, None]
        d = np.linalg.norm(q[a+1:b]-(q[a]*(1-s)+q[b]*s), axis=-1).max(-1)
        k = int(d.argmax())
        if d[k] > tol:
            k += a+1
            keep[k] = True
            todo += [(a, k), (k, b)]
    return np.flatnonzero(keep)


def merge(values, least):
    out = []
    for v in sorted(values):
        if not out or v-out[-1] > least:
            out.append(float(v))
    return np.array(out)


# ------------------------------------------------------------------------------------------------ drawing
def polygons(g, least=5.):
    if g is None or g.is_empty:
        return []
    return [p for p in (g.geoms if hasattr(g, 'geoms') else [g]) if isinstance(p, Polygon) and p.area > least]


def rect(x0, y0, x1, y1, r=0., n=2):
    b = box(min(x0, x1), min(y0, y1), max(x0, x1), max(y0, y1))
    return b.buffer(-r).buffer(r, quad_segs=n) if r else b


def shape(*pts, r=0., n=0):
    p, n = Polygon(pts).buffer(0), n or (1 if r < 18 else 2)
    return p.buffer(-r, join_style=2).buffer(2*r, quad_segs=n).buffer(-r, quad_segs=n).simplify(.4) if r else p


def circle(x, y, r, n=16, turn=.5):
    return Polygon([(x+r*math.cos(2*math.pi*(k+turn)/n), y+r*math.sin(2*math.pi*(k+turn)/n)) for k in range(n)])


def stroke(pts, w, n=2):
    return LineString(pts).buffer(w/2, cap_style=2, join_style=2, quad_segs=n)


def dense(p, step):
    out = [p[0]]
    for a, b in zip(p[:-1], p[1:]):
        k = max(1, int(math.ceil(math.dist(a, b)/step)))
        out += [(a[0]+(b[0]-a[0])*i/k, a[1]+(b[1]-a[1])*i/k) for i in range(1, k+1)]
    return out


def warp(g, f, step=70.):
    """A drawing seen from a side, put on the surface: every corner goes through f."""
    out = []
    for p in polygons(g, 0):
        rings = []
        for ring in [p.exterior]+list(p.interiors):
            q = np.array(dense(list(ring.coords), step)[:-1])
            rings.append(np.stack(f(q[:, 0], q[:, 1]), 1))
        w = Polygon(rings[0], rings[1:])
        out.append((w if w.is_valid else w.buffer(0)).simplify(.4))
    return unary_union(out) if out else Polygon()


# ------------------------------------------------------------------------------------------------ surfaces
def share(rings):
    """Corners of one piece that lie on the edge of another become corners there too; then all is cut into fans."""
    all_ = np.unique(np.round(np.concatenate(rings), 3), axis=0)
    all_ = all_[np.argsort(all_[:, 0])]
    for q in rings:
        out, extra = [], []
        e = np.roll(q, -1, 0)
        for a, b in zip(q, e):
            out.append(a)
            extra.append(False)
            lo, hi = min(a[0], b[0])-.05, max(a[0], b[0])+.05
            c = all_[np.searchsorted(all_[:, 0], lo):np.searchsorted(all_[:, 0], hi)]
            c = c[(c[:, 1] > min(a[1], b[1])-.05) & (c[:, 1] < max(a[1], b[1])+.05)]
            d = b-a
            l = math.hypot(*d)
            t = (c-a) @ d/l
            on = (np.abs((c-a) @ (-d[1]/l, d[0]/l)) < .03) & (t > .2) & (t < l-.2)
            if on.any():
                k = np.argsort(t[on])
                out += list(c[on][k])
                extra += [True]*len(k)
        if len(out) == len(q):
            yield [q]
            continue
        p, n = np.array(out), len(out)
        for i in range(n):                                # a corner that sees all others without a flat triangle
            r = np.roll(p, -i, 0)
            x = (r[1:-1, 0]-r[0, 0])*(r[2:, 1]-r[0, 1])-(r[1:-1, 1]-r[0, 1])*(r[2:, 0]-r[0, 0])
            if (np.abs(x) > .02).all():
                yield [r]
                break
        else:
            c = q.mean(0)
            yield [np.array([c, p[i], p[(i+1) % n]]) for i in range(n)]


def unfold(p, n, r):
    """Orders of a piece's corners in which its fan nowhere turns over in space; else its good triangles one by one."""
    c, up, order = len(p), n.sum(0), np.arange(len(p))
    for i in range(c):
        k = np.roll(order, -i)
        q, f = p[k], r[k]
        face = np.cross(q[1:-1]-q[0], q[2:]-q[0]) @ up
        flat = np.abs((f[1:-1]-f[0])[:, 0]*(f[2:]-f[0])[:, 1]-(f[1:-1]-f[0])[:, 1]*(f[2:]-f[0])[:, 0])
        if (face > 0).all() and (flat > .02).all():
            return [k]
        if i == 0:
            first = [np.array([0, j+1, j+2]) for j in np.flatnonzero(face > 0)]
    return first


class Sheet:
    tol, bend = 2.4, .12
    folded = False

    """F(a, b) -> points; the outside looks along dF/db x dF/da."""

    def __init__(self, F, domain, al, bl):
        self.F, self.domain, self.al, self.bl = F, domain, np.asarray(al, float), np.asarray(bl, float)
        self.layers, self.holes = [], []
        self.nodes = None

    def add(self, g, mat, off=0., ao=None, uv=None, side=0):
        if g is not None and not g.is_empty:
            self.layers.append((g, mat, off, ao, uv, side))
        return self

    def cut(self, g):
        self.holes.append(g)
        return self

    def frame(self, a, b, ca=None, cb=None):
        """Points and normals; the normal is taken a little towards (ca, cb), so creases on the grid stay sharp."""
        p = self.F(a, b)
        if ca is not None:
            l = np.hypot(ca-a, cb-b)
            k = np.minimum(.3, 2.5/np.maximum(l, 1e-6))
            a, b = a+(ca-a)*k, b+(cb-b)*k
        e = 1.
        n = np.cross(self.F(a, b+e)-self.F(a, b-e), self.F(a+e, b)-self.F(a-e, b))
        return p, n/np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-9)

    def split(self, g, tol, bend):
        """Pieces of a drawing, cut along the grid only where the surface leaves the plane by tol or turns by bend."""
        if self.nodes is None:
            a, b = np.meshgrid(self.al, self.bl, indexing='ij')
            da, db = (np.pad(np.diff(x), (1, 1), mode='edge') for x in (self.al, self.bl))
            sides = []                                   # a crease has a normal on either side
            for i in (0, 1):
                for j in (0, 1):
                    ca = a+(da[1:] if i else -da[:-1])[:, None]
                    cb = b+(db[1:] if j else -db[:-1])[None]
                    sides.append(self.frame(a.ravel(), b.ravel(), ca.ravel(), cb.ravel())[1].reshape(a.shape+(3,)))
            self.nodes = self.F(a, b), sides
        P, N = self.nodes
        al, bl = self.al, self.bl
        out = []

        def off(X, s, w, i0, i1, j0, j1):
            """Distance of the nodes from the straight lines between the ends, along each way."""
            A = np.linalg.norm(X-(X[:1]*(1-s)+X[-1:]*s), axis=-1)
            B = np.linalg.norm(X-(X[:, :1]*(1-w)+X[:, -1:]*w), axis=-1)
            return A.max(1), B.max(0)

        def go(p, i0, i1, j0, j1):
            while i0+1 < i1 and al[i0+1] <= p.bounds[0]+.3:
                i0 += 1
            while i1-1 > i0 and al[i1-1] >= p.bounds[2]-.3:
                i1 -= 1
            while j0+1 < j1 and bl[j0+1] <= p.bounds[1]+.3:
                j0 += 1
            while j1-1 > j0 and bl[j1-1] >= p.bounds[3]-.3:
                j1 -= 1
            if i1-i0 > 1 or j1-j0 > 1:
                s = ((al[i0:i1+1]-al[i0])/max(al[i1]-al[i0], 1e-9))[:, None, None]
                w = ((bl[j0:j1+1]-bl[j0])/max(bl[j1]-bl[j0], 1e-9))[None, :, None]
                A, B = (x/tol for x in off(P[i0:i1+1, j0:j1+1], s, w, i0, i1, j0, j1))
                for n in N:
                    a, b = off(n[i0:i1+1, j0:j1+1], s, w, i0, i1, j0, j1)
                    A, B = np.maximum(A, a/bend), np.maximum(B, b/bend)
                A[[0, -1]] = 0
                B[[0, -1]] = 0
                if max(A.max(), B.max()) > 1:
                    try:
                        if A.max() >= B.max():
                            k = i0+int(A.argmax())
                            q = [shapely.clip_by_rect(p, al[0]-99, bl[0]-99, al[k], bl[-1]+99), shapely.clip_by_rect(p, al[k], bl[0]-99, al[-1]+99, bl[-1]+99)]
                            r = (i0, k, j0, j1), (k, i1, j0, j1)
                        else:
                            k = j0+int(B.argmax())
                            q = [shapely.clip_by_rect(p, al[0]-99, bl[0]-99, al[-1]+99, bl[k]), shapely.clip_by_rect(p, al[0]-99, bl[k], al[-1]+99, bl[-1]+99)]
                            r = (i0, i1, j0, k), (i0, i1, k, j1)
                    except shapely.errors.GEOSException:
                        out.append(p)
                        return
                    for x, t in zip(q, r):
                        for y in polygons(x, .5):
                            go(y, *t)
                    return
            out.append(p)
        for p in polygons(g):
            go(p, 0, len(al)-1, 0, len(bl)-1)
        return out

    def rings(self, g, tol, bend):
        """Convex corners, with the clock."""
        for c in self.split(g, tol, bend):
            c = shapely.geometry.polygon.orient(c, -1.)
            q = np.asarray(c.exterior.coords)[:-1]
            d = np.roll(q, -1, 0)-q
            q = q[np.hypot(d[:, 0], d[:, 1]) > .05]
            if len(q) < 3:
                continue
            d = np.roll(q, -1, 0)-q
            e = np.roll(d, 1, 0)
            turn = (e[:, 0]*d[:, 1]-e[:, 1]*d[:, 0])/(np.hypot(*d.T)*np.hypot(*e.T))
            if not c.interiors and (turn < 1e-4).all():
                yield q
                continue
            rings = [q]+[np.asarray(i.coords)[:-1] for i in c.interiors]
            pts = np.concatenate(rings)
            for t in earcut.triangulate_float64(pts, np.cumsum([len(x) for x in rings]).astype(np.uint32)).reshape(-1, 3):
                t = pts[t]
                area = (t[1]-t[0])[0]*(t[2]-t[0])[1]-(t[1]-t[0])[1]*(t[2]-t[0])[0]
                if abs(area) > .02:
                    yield t if area < 0 else t[::-1]

    def pieces(self, only=None, less=None, side=1):
        """What is left to see of every drawing."""
        room = self.domain
        for h in self.holes:
            room = room.difference(h)
        if only is not None:
            room = room.intersection(only)
        if less is not None:
            room = room.difference(less)
        cover, out = None, []
        for g, mat, off, ao, uv, s in reversed(self.layers):
            if s and s != side:
                continue
            p = g.intersection(room)
            if cover is not None:
                p = p.difference(cover)
            cover = g if cover is None else cover.union(g)
            out.append((p, mat, off, ao, uv))
        return out[::-1]

    @staticmethod
    def folds(m, got, q, p, n):
        """Return the cut edges of a panel into the joint. Use the actual edges after subdivision,
        including the little pieces where a moulding runs across a door."""
        edges, pairs = {}, []
        keys = list(map(tuple, np.rint(q*100).astype(int)))
        start = 0
        for ring, mat, off, _, _ in got:
            end = start+len(ring)
            for i in range(start, end):
                j = i+1 if i+1 < end else start
                other = edges.pop((keys[j], keys[i]), None)
                if other is None:
                    edges[keys[i], keys[j]] = i, j, mat, off
                    continue
                a, b, cloth, level = other
                if abs(level-off) < 1.9:
                    continue
                if level > off:
                    pairs.append((a, b, j, i, cloth, mat))
                else:
                    pairs.append((i, j, b, a, mat, cloth))
            start = end
        if not pairs:
            return
        a, b = np.array([pair[:2] for pair in pairs]).T
        side = np.cross(p[b]-p[a], n[a]+n[b])
        side /= np.maximum(np.linalg.norm(side, axis=1, keepdims=True), 1.e-8)
        # Narrow the bottom of the channel. Adjacent pieces must meet at the same point even at a bend.
        inset = {}
        for (_, _, i, j, _, floor), v in zip(pairs, side):
            if floor == GAP:
                for k in (keys[i], keys[j]):
                    inset[k] = inset.get(k, 0.)+v
        if inset:
            for k, v in inset.items():
                inset[k] = v*(1.65/max(np.linalg.norm(v), 1.))
            start = 0
            for ring, mat, *_ in got:
                if mat == GAP:
                    for i in range(start, start+len(ring)):
                        if keys[i] in inset:
                            p[i] += inset[keys[i]]
                start += len(ring)
        for (i, j, u, v, high, low), wall in zip(pairs, side):
            trim = high if high != 'lens' and high != GLASS else RUBBER
            edge = low == GAP or high == PAINT
            ns = np.array([n[j], n[i], wall, wall]) if edge else None
            put(m, trim, [p[j], p[i], p[u], p[v]], [1., 1., .38, .38], ns)

    def emit(self, m, only=None, less=None, side=1, shift=0., inside=None, tol=None, bend=None):
        """inside: a material for the back of the sheet, seen from within."""
        tol, bend = tol or self.tol, bend or self.bend
        got = []
        pieces = self.pieces(only, less, side)
        if inside is not None:                             # one lining round the panes
            panes = [l[0].simplify(9.) for l in self.layers if l[1] is GLASS]
            room = self.domain if only is None else self.domain.intersection(only)
            for h in self.holes:
                room = room.difference(h)
            room = room if less is None else room.difference(less)
            pieces = [(room.difference(unary_union(panes)) if panes else room, inside, 0., None, None)]
        for g, mat, off, ao, uv in pieces:
            regions = [g]
            if self.folded and mat == 'lens' and not g.is_empty:
                x, y, a, b = g.bounds
                if b-y > 85:
                    regions = [g.intersection(box(x-1, lo, a+1, hi)) for lo, hi in ((y-1, (y+b)/2), ((y+b)/2, b+1))]
            for region in regions:
                for q in self.rings(region, tol, bend):
                    got.append((q, mat, off+shift, ao, uv))
        if not got:
            return m
        got = [(q, *g[1:]) for g, w in zip(got, share([g[0] for g in got])) for q in w]
        q = np.concatenate([g[0] for g in got])
        size = np.array([len(g[0]) for g in got])
        c = np.repeat(np.stack([g[0].mean(0) for g in got]), size, 0)
        p, n = self.frame(q[:, 0], q[:, 1], c[:, 0], c[:, 1])
        if inside is not None:                             # where the roof runs out into a point its normal may flip, and the lining would stand outside
            o = np.stack([p[:, 0], np.maximum(p[:, 1]-900, 0), 0*p[:, 0]], 1)
            n = np.where((np.einsum('ij,ij->i', n, o) < -.1*np.linalg.norm(o, axis=1))[:, None], -n, n)
        p = p+n*np.repeat([g[2] for g in got], size)[:, None]
        if self.folded and inside is None:
            at = 0
            for r, mat, _, _, uv in got:
                s = slice(at, at+len(r))
                at += len(r)
                if mat != 'lens':
                    continue
                tex = np.stack(uv(p[s], r), 1)
                # The fluted glass spans the mouth. The concave reflector behind still carries
                # the lamp code, bulb coordinates and the division between brake and tail light.
                put(m, ('carglass', (2., 1.)), p[s]+n[s]*3., n=n[s])
                y = np.clip(tex[:, 1]*2-1, -1., 1.)
                depth = 13 if abs(tex[0, 0]) < .5 else 7
                p[s] -= n[s]*(depth*(1-y*y))[:, None]
                n[s, 1] -= y*.32
                n[s] /= np.maximum(np.linalg.norm(n[s], axis=1, keepdims=True), 1.e-9)
            self.folds(m, got, q, p, n)
        at = 0
        for r, mat, _, ao, uv in got:
            s = slice(at, at+len(r))
            at += len(r)
            name, tex = mat if isinstance(mat, tuple) else (mat, None)
            if uv is not None:
                tex = np.stack(uv(p[s], r), 1)
            elif tex is not None:
                tex = np.tile(tex, (len(r), 1))
            a = shade(p[s]) if ao is None else ao
            for k in unfold(p[s], n[s], r):
                t = None if tex is None else tex[k]
                if inside is not None:
                    m.poly(np.roll(p[s][k][::-1], 1, 0)*MM, name, .75, None if t is None else np.roll(t[::-1], 1, 0), -np.roll(n[s][k][::-1], 1, 0))
                else:
                    m.poly(p[s][k]*MM, name, np.broadcast_to(a, len(r))[k], t, n[s][k])
        return m

    def edge(self, m, line, deep, mat, ao=.7, back=False, step=80.):
        """A strip that turns inwards along a drawn line: the lip of an arch, the thickness of a door."""
        for l in (line.geoms if hasattr(line, 'geoms') else [line]):
            if l.geom_type != 'LineString' or l.length < 2:
                continue
            q = np.array(dense(list(l.coords), step))
            p, n = self.frame(q[:, 0], q[:, 1])
            w = p-n*deep
            name, tex = mat if isinstance(mat, tuple) else (mat, (0, 0))
            for i in range(len(q)-1):
                f = [p[i], p[i+1], w[i+1], w[i]]
                m.poly(np.array(f[::-1] if back else f)*MM, name, ao, np.tile(tex, (4, 1)))
        return m


def shade(p):
    """Low parts see less sky."""
    return np.clip(.58+p[:, 1]/1100., 0, 1)


class Shell:
    """half(y): half the width; front(y), rear(y): where it ends; top(z): the lid along the middle, crown lower at the sides.
    Between z = A and B the walls run straight ahead; beyond them they turn round a corner of squareness n."""

    def __init__(self, half, front, rear, A, B, top, nf=5., nr=5., crown=20., rho=30., taper=None, bowf=0., bowr=0., flares=(), at=None):
        self.half, self.front, self.rear, self.A, self.B = fn(half), fn(front), fn(rear), A, B
        self.top, self.nf, self.nr, self.crown, self.rho = fn(top), fn(nf), fn(nr), fn(crown), fn(rho)
        self.taper = fn(taper) if taper is not None else None
        self.bowf, self.bowr, self.flares = fn(bowf), fn(bowr), list(flares)
        self.at = at if at is not None else 600.
        self.wide = float(self.half(self.at))
        self.tab = []
        for E, lim, n in ((self.front, B, self.nf), (self.rear, A, self.nr)):
            t = np.linspace(0, 1, 1601)
            c = self._corner(t, float(n(self.at)))
            q = np.stack([c[0]*self.wide, c[1]*abs(float(E(self.at))-lim)], 1)
            s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]
            self.tab.append((s, t))
        self.u1, self.u0 = B+self.tab[0][0][-1], A-self.tab[1][0][-1]

    @staticmethod
    def _corner(t, n):
        x, z = np.minimum(1., 2-2*t), np.minimum(1., 2*t)
        k = (np.maximum(x, 1e-9)**n+np.maximum(z, 1e-9)**n)**(-1/n)
        return x*k, z*k

    def P(self, u, v, inset=0.):
        u, v = np.broadcast_arrays(np.asarray(u, float), np.asarray(v, float))
        z, cx = u.copy(), np.ones(u.shape)
        for on, sign, E, lim, bow, n, (s, t) in ((u > self.B, 1, self.front, self.B, self.bowf, self.nf, self.tab[0]),
                                                 (u < self.A, -1, self.rear, self.A, self.bowr, self.nr, self.tab[1])):
            if on.any():
                x, c = self._corner(np.interp(np.abs(u[on]-lim), s, t), n(v[on]))
                z[on] = lim+sign*(np.abs(E(v[on])-lim)-inset-bow(v[on])*x*x)*c
                cx[on] = x
        w = self.half(v)-inset
        if self.taper is not None:
            w = w-self.taper(z)
        for f in self.flares:
            w = w+f(z, v)
        return np.stack([w*cx, v, z], -1)

    def lid(self, x, z):
        return self.top(z)-self.crown(z)*(np.asarray(x)/self.wide)**2

    def corner(self, u):
        """Where wall and lid would meet."""
        y = np.full(np.shape(u), float(self.top((self.A+self.B)/2)))
        for _ in range(60):
            p = self.P(u, y)
            y = y+.6*(self.lid(p[..., 0], p[..., 2])-y)
        return self.P(u, y)

    def _roll(self, u):
        c = self.corner(u)
        y = c[..., 1]
        t = c-self.P(u, y-4)
        t /= np.linalg.norm(t, axis=-1, keepdims=True)
        rho = float(self.rho(0.))
        p0 = self.P(u, y-rho*t[..., 1])
        p2 = self.P(u, y, rho)
        p2[..., 1] = self.lid(p2[..., 0], p2[..., 2])
        return p0, c, p2

    def roll(self, u, b):
        u, b = np.broadcast_arrays(np.asarray(u, float), np.asarray(b, float))
        s = (b/self.arc)[..., None]
        flat, back = np.unique(u.ravel(), return_inverse=True)
        p0, p1, p2 = (q[back].reshape(u.shape+(3,)) for q in self._roll(flat))
        return (1-s)**2*p0+2*s*(1-s)*p1+s*s*p2

    arc = 60.

    # drawings from the side (z, y), from ahead or behind (x, y)
    def on_side(self, z, y):
        z, y = np.asarray(z, float), np.asarray(y, float)
        lo, hi = np.full(z.shape, self.u0), np.full(z.shape, self.u1)
        for _ in range(46):
            m = (lo+hi)/2
            less = self.P(m, y)[..., 2] < z
            lo, hi = np.where(less, m, lo), np.where(less, hi, m)
        return np.where((z >= self.A) & (z <= self.B), z, (lo+hi)/2), y

    def on_end(self, front):
        def f(x, y):
            x, y = np.asarray(x, float), np.asarray(y, float)
            lo, hi = (np.full(x.shape, self.B), np.full(x.shape, self.u1)) if front else (np.full(x.shape, self.A), np.full(x.shape, self.u0))
            for _ in range(46):
                m = (lo+hi)/2
                wide = self.P(m, y)[..., 0] > x
                lo, hi = np.where(wide, m, lo), np.where(wide, hi, m)
            return np.where(x <= 0, self.u1 if front else self.u0, (lo+hi)/2), y
        return f

    def lines(self, tol, ybot, must_u=(), must_v=()):
        """The grid: where the surface bends, and where somebody asks for a line."""
        u = np.unique(np.r_[np.linspace(self.u0, self.u1, 361), self.A, self.B])
        ymax = float(self.corner(u)[:, 1].max())
        v = np.linspace(ybot, ymax, 141)
        q = self.P(u[:, None], np.linspace(ybot, ymax-1, 7)[None])
        c = np.stack(self._roll(u), 1)
        tol_u = tol if not self.flares else min(tol, 4.)
        ul = u[simplify(np.concatenate([q, c], 1), tol_u)]
        q = self.P(np.r_[np.linspace(self.u0, self.u1, 15 if not self.flares else 75), self.A, self.B][None], v[:, None])
        vl = v[simplify(q, tol_u)]
        ul = merge(np.r_[ul, [x for x in must_u if self.u0 < x < self.u1]], 9.)
        ul[-1] = self.u1
        vl = merge(np.r_[vl, [x for x in must_v if ybot < x < ymax]], 7.)
        return ul, vl

    def sheets(self, tol, ybot, must_u=(), must_v=(), rolls=2, tol_lid=None):
        """-> wall, rolled edge, lid. ybot: a height, or a function of u."""
        low = ybot if callable(ybot) else (lambda u: np.full(np.shape(u), float(ybot)))
        ul, vl = self.lines(tol, float(np.min(low(np.linspace(self.u0, self.u1, 60)))), must_u, must_v)
        p0, _, p2 = self._roll(ul)
        wall = Polygon([(a, b) for a, b in zip(ul, low(ul))]+[(a, b) for a, b in zip(ul, p0[:, 1])][::-1])
        ring = [(max(a, 0.), b) for a, b in p2[:, [0, 2]]]
        ring[0], ring[-1] = (0., ring[0][1]), (0., ring[-1][1])
        lid = Polygon(ring).buffer(0)
        al = simplify_axis(p2[:, 0], tol, self, True, tol_lid)
        bl = merge(p2[:, 2], 25. if tol < 9 else 90.)
        rolled = Sheet(self.roll, box(self.u0, 0, self.u1, self.arc), ul, np.linspace(0, self.arc, rolls+1))
        out = (Sheet(self.P, wall, ul, vl), rolled, Sheet(lambda x, z: np.stack(np.broadcast_arrays(x, self.lid(x, z), z), -1), lid, al, bl))
        for s in out:
            s.tol, s.bend = tol, (.27 if tol < 9 else 1.)
        return out


def simplify_axis(x, tol, s, _, tol_lid):
    """Lines along the car on a crowned lid."""
    c = float(np.max(np.abs(s.crown(np.linspace(s.rear(s.at), s.front(s.at), 20)))))
    n = max(1, int(math.ceil(math.sqrt(c/(4*(tol_lid or tol))))))
    return np.linspace(0, s.wide*.96, n+1)


# ------------------------------------------------------------------------------------------------ loose pieces
def both(m, half):
    """A half and its mirror image."""
    m.add(half)
    return m.add(half, mirror=True)


def put(m, mat, pts, ao=1., n=None):
    name, tex = mat if isinstance(mat, tuple) else (mat, (0., 0.))
    return m.poly(np.asarray(pts, float)*MM, name, ao, np.tile(tex, (len(pts), 1)), n)


def cube(m, mat, x0, y0, z0, x1, y1, z1, skip='', bevel=0., ao=1.):
    """Mesh.box in millimetres with our colours."""
    name, tex = mat if isinstance(mat, tuple) else (mat, (0., 0.))
    q = Mesh().box(x0*MM, y0*MM, z0*MM, x1*MM, y1*MM, z1*MM, name, skip, bevel*MM, ao)
    m.f += [(p, n, k, a, np.tile(np.asarray(tex, float), (len(p), 1))) for p, n, k, a, _ in q.f]
    return m


def bar(m, mat, path, r, n=6, cap=True, ao=1.):
    name, tex = mat if isinstance(mat, tuple) else (mat, (0., 0.))
    q = Mesh().tube(np.asarray(path, float)*MM, np.asarray(r, float)*MM, name, n, ao, cap)
    m.f += [(p, nn, k, a, np.tile(np.asarray(tex, float), (len(p), 1))) for p, nn, k, a, _ in q.f]
    return m


def tub(m, mat, x, y0, z0, y1, z1, skip='', ao=.6):
    """The inside of a box, open above: x is half its width. skip: l r f b d."""
    f = {'d': [(-x, y0, z0), (-x, y0, z1), (x, y0, z1), (x, y0, z0)], 'f': [(-x, y0, z1), (-x, y1, z1), (x, y1, z1), (x, y0, z1)],
         'b': [(x, y0, z0), (x, y1, z0), (-x, y1, z0), (-x, y0, z0)], 'r': [(x, y0, z1), (x, y1, z1), (x, y1, z0), (x, y0, z0)],
         'l': [(-x, y0, z0), (-x, y1, z0), (-x, y1, z1), (-x, y0, z1)]}
    for k, q in f.items():
        if k not in skip:
            put(m, mat, q, [ao*.6 if p[1] == y0 else ao for p in q])
    return m


def prism(m, mat, profile, x0, x1, ao=1., caps=True):
    """A (z, y) outline, counted against the clock seen from the left, pulled along x."""
    p = np.asarray(profile, float)
    if Polygon(p).exterior.is_ccw:
        p = p[::-1]
    k = len(p)
    for i in range(k):
        (za, ya), (zb, yb) = p[i], p[(i+1) % k]
        put(m, mat, [(x1, ya, za), (x1, yb, zb), (x0, yb, zb), (x0, ya, za)][::-1], ao)
    if caps:
        for t in earcut.triangulate_float64(p, np.array([k], np.uint32)).reshape(-1, 3):
            q = p[t]
            a = (q[1]-q[0])[0]*(q[2]-q[0])[1]-(q[1]-q[0])[1]*(q[2]-q[0])[0]
            q = q if a > 0 else q[::-1]
            put(m, mat, [(x0, y, z) for z, y in q], ao)
            put(m, mat, [(x1, y, z) for z, y in q[::-1]], ao)
    return m


def turned(m, profile, n, mats, centre=(0, 0, 0), sharp=40., arc=(0., 1.), ao=1., inside=False, phase=0.):
    """A piece turned round x: profile is (radius, x) from the outside inwards, mats one material a ring or a function (ring, segment)."""
    q = np.asarray(profile, float)
    d = np.diff(q, axis=0)
    en = np.stack([d[:, 1], -d[:, 0]], 1)
    en /= np.maximum(np.linalg.norm(en, axis=1, keepdims=True), 1e-9)
    if inside:
        en = -en
    ang = 2*math.pi*(np.linspace(arc[0], arc[1], n+1)+phase)
    c, s = np.cos(ang), np.sin(ang)
    o = np.asarray(centre, float)
    lim = math.cos(math.radians(sharp))
    for i in range(len(d)):
        if np.abs(d[i]).sum() < 1e-6:
            continue
        a, b = en[i].copy(), en[i].copy()
        if i and en[i]@en[i-1] > lim:
            a += en[i-1]
        if i+1 < len(d) and en[i]@en[i+1] > lim:
            b += en[i+1]
        a, b = a/np.linalg.norm(a), b/np.linalg.norm(b)
        (r0, x0), (r1, x1) = q[i], q[i+1]
        for k in range(n):
            mat = mats(i, k) if callable(mats) else (mats[i] if isinstance(mats, list) else mats)
            if mat is None:
                continue
            pts, ns = [], []
            for t, r, x, e in ((k, r0, x0, a), (k+1, r0, x0, a), (k+1, r1, x1, b), (k, r1, x1, b)):
                if pts and r < 1e-6 and np.allclose(pts[-1], o+(x, 0, 0)):
                    continue
                pts.append(o+(x, r*c[t], r*s[t]))
                ns.append((e[1], e[0]*c[t], e[0]*s[t]))
            g = np.cross(np.subtract(pts[1], pts[0]), np.subtract(pts[2], pts[0]))
            if g @ np.sum(ns, 0) < 0:
                pts, ns = pts[::-1], ns[::-1]
            if len(pts) > 2:
                name, tex = mat if isinstance(mat, tuple) else (mat, (0., 0.))
                m.poly(np.array(pts)*MM, name, ao, np.tile(tex, (len(pts), 1)), np.array(ns))
    return m


def moved(m, at=(0, 0, 0), turn=0., scale=1., mirror=False):
    return Mesh().add(m, np.asarray(at, float)*MM, turn, scale, mirror)


def triangles(m):
    return sum(len(f[0])-2 for f in m.f)
