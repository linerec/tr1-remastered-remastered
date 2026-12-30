"""Dropped kerbs, and quay walls that stop below the road (used by fit_s_ground.py).

A dropped kerb is the kerb itself, let down: over the width of the crossing its stones stand 6 mm above the road, one sloping
stone on either side takes the height up again, and the paving behind falls towards them. So nothing is laid onto the road. The
triangles which lie there already are cut along the lines of the slope and lowered; every one keeps its stone, its shade and
its place in the picture. Plan distances in blocks, heights in units.
"""
import numpy as np
import shapely as sh
from scipy.spatial import cKDTree

from mesh import MAT, VERTEX

S = 1024.
STONE = .131                                # kerb stones are 31 cm wide
FLANK = .38                                 # the sloping stone, 90 cm
DROP = 45.                                  # of the 48 between road and pavement
LOW = 1024                                  # flag of PLAT: this floor lies in the ground, the ground over it does not count


class Landing:
    def __init__(self, line, at, inland, half, deep, kind):
        self.line, self.half, self.deep, self.kind = line, half, deep, kind
        self.t0 = line.project(sh.Point(at))
        p = self.along([-.02, 0., .02])
        d = p[2]-p[0]
        self.d = d/np.linalg.norm(d)
        n = np.array([-self.d[1], self.d[0]])
        self.sign = 1. if n@inland > 0 else -1.
        self.n, self.c = n*self.sign, p[1]
        run = self.along(np.linspace(-half-FLANK, half+FLANK, 9))
        side = np.array([self.normal(t) for t in np.linspace(-half-FLANK, half+FLANK, 9)])
        self.region = sh.make_valid(sh.Polygon(np.vstack([run-.02*side, (run+(STONE+deep+.01)*side)[::-1]])))

    def along(self, t):
        t = np.atleast_1d(np.asarray(t, float))+self.t0
        t = t % self.line.length if self.line.is_closed else t.clip(0, self.line.length)
        return sh.get_coordinates(self.line.interpolate(t))

    def normal(self, t):
        p = self.along([t-.03, t+.03])
        d = p[1]-p[0]
        d /= max(np.linalg.norm(d), 1e-9)
        return np.array([-d[1], d[0]])*self.sign

    def level(self, town):
        """The road's own mesh is not everywhere 48 below: the stones come down to the road that is there."""
        self.at = np.linspace(-self.half-FLANK, self.half+FLANK, 9)
        p = self.along(self.at)
        out = p-.03*np.array([self.normal(t) for t in self.at])
        self.more = np.clip(town.land(p)-48-town.tar.height(out), -12, 30)

    def fall(self, q):
        """How far the ground is let down at the plan points q, in units."""
        pt = sh.points(q)
        s = sh.distance(pt, self.line)
        t = sh.line_locate_point(self.line, pt)
        n = self.line.length
        p0 = sh.get_coordinates(sh.line_interpolate_point(self.line, np.clip(t-.01, 0, n)))
        p1 = sh.get_coordinates(sh.line_interpolate_point(self.line, np.clip(t+.01, 0, n)))
        d = p1-p0
        side = (d[:, 0]*(q[:, 1]-p0[:, 1])-d[:, 1]*(q[:, 0]-p0[:, 0]))*self.sign
        t = t-self.t0
        if self.line.is_closed:
            t = (t+n/2) % n-n/2
        a = np.clip((self.half+FLANK-abs(t))/FLANK, 0, 1)
        b = np.clip((STONE+self.deep-s)/self.deep, 0, 1)
        return np.where((s < .004) | (side > 0), a*b*(DROP+np.interp(t, self.at, self.more)), 0.)


def cut(p, who, axis, off):
    """Triangles p (n, 3, 6: x y z and what goes with them) cut where axis . (x, z) = off. Winding kept."""
    g = p[:, :, 0]*axis[0]+p[:, :, 2]*axis[1]-off
    g[abs(g) < .8] = 0
    pos, neg = (g > 0).sum(1), (g < 0).sum(1)
    hit = (pos > 0) & (neg > 0)
    if not hit.any():
        return p, who
    q, h, w = p[hit], g[hit], who[hit]
    up = pos[hit] == 1
    alone = np.where(up, np.argmax(h > 0, 1), np.argmax(h < 0, 1))
    r = (alone[:, None]+np.arange(3)) % 3
    i = np.arange(len(q))[:, None]
    q, h = q[i, r], h[i, r]
    A, B, C = q[:, 0], q[:, 1], q[:, 2]
    ab = A+(B-A)*(h[:, 0]/(h[:, 0]-h[:, 1]))[:, None]
    ac = A+(C-A)*(h[:, 0]/(h[:, 0]-h[:, 2]))[:, None]
    ab[h[:, 1] == 0], ac[h[:, 2] == 0] = B[h[:, 1] == 0], C[h[:, 2] == 0]
    b, c = h[:, 1] != 0, h[:, 2] != 0
    out = [p[~hit], np.stack([A, ab, ac], 1), np.stack([ab, B, C], 1)[b], np.stack([ab, C, ac], 1)[c]]
    return np.concatenate(out), np.concatenate([who[~hit], w, w[b], w[c]])


class Soup:
    """All triangles of the town that may still change: those kept from before and those laid by the step itself."""

    def __init__(self, town):
        self.t = town
        many = [int(town.mesh[c['mesh']]['count'][0])//3 for c in town.chunk]
        own = np.repeat(np.arange(len(many)), many)
        a = np.flatnonzero(town.keep)
        rows, chunk, src = [town.vert[town.ids[a]]], [own[a]], [a]
        self.first = len(a)
        for k, solid in enumerate(town.solids):
            if not solid.rows:
                continue
            v, t = solid.arrays()
            t = np.asarray(t).reshape(-1, 3)
            rows.append(v[t])
            chunk.append(np.full(len(t), k))
            src.append(np.full(len(t), -1))
            solid.rows, solid.tris, solid.n = [], [], 0
        self.v = np.concatenate(rows)
        self.chunk, self.src = np.concatenate(chunk), np.concatenate(src)
        self.centre = np.array([s.centre for s in town.solids])
        self.p = self.v['p']*2.+self.centre[self.chunk][:, None]
        self.gone = np.zeros(len(self.p), bool)
        self.new = []

    def take(self, i):
        self.gone[i] = True
        w = self.v[i]
        return np.concatenate([self.p[i], w['uv'].astype(float), w['ao'][:, :, None].astype(float)], 2), np.asarray(i)

    def give(self, p, who, n=None):
        if len(p):
            self.new.append((p, who, self.v['n'][who][:, 0].astype(float) if n is None else n))

    def back(self):
        """Everything back into the chunks."""
        t = self.t
        a = self.src >= 0
        t.keep[self.src[a & self.gone]] = False
        parts = [(self.v[~a & ~self.gone], self.chunk[~a & ~self.gone])]
        for p, who, n in self.new:
            k = self.chunk[who]
            v = self.v[who].copy()
            v['p'] = np.rint((p[:, :, :3]-self.centre[k][:, None])/2)
            v['uv'] = np.rint(p[:, :, 3:5]).clip(0, 65535)
            v['ao'] = np.rint(p[:, :, 5]).clip(0, 255)
            v['n'] = np.rint(n)[:, None]
            q = v['p'].astype(int)
            flat = np.all(np.cross(q[:, 1]-q[:, 0], q[:, 2]-q[:, 0]) == 0, axis=1)
            parts.append((v[~flat], k[~flat]))
        v, k = np.concatenate([q for q, _ in parts]), np.concatenate([q for _, q in parts])
        order = np.argsort(k, kind='stable')
        v, k = v[order], k[order]
        for c in np.unique(k):
            w = v[np.searchsorted(k, c):np.searchsorted(k, c, 'right')].ravel()
            u, inv = np.unique(w.view('V16'), return_inverse=True)
            s = t.solids[c]
            s.rows, s.tris, s.n = [u.view(VERTEX)], [inv.reshape(-1, 3)], len(u)


def lower(town, soup, landings):
    """The ground let down at every landing; the things that stand on it follow. Returns the height of the ground there."""
    for L in landings:
        L.level(town)
    tree = sh.STRtree([L.region for L in landings])
    mids = cKDTree([L.c for L in landings])
    near = [mids.query_ball_point(L.c, 3.6) for L in landings]

    def fall(q, of):
        f = np.zeros(len(q))
        for j in of:
            f = np.maximum(f, landings[j].fall(q))
        return f
    p = soup.p
    lo, hi = p[:, :, ::2].min(1)/S, p[:, :, ::2].max(1)/S
    small = np.flatnonzero((hi-lo).max(1) < 40)
    i, j = tree.query(sh.box(*lo[small].T, *hi[small].T))
    i = small[i]
    rel = p[i][:, :, 1]-town.land(p[i][:, :, ::2].reshape(-1, 2)/S).reshape(-1, 3)
    ok = (rel.max(1) < 40) & (rel.min(1) > -75) & (rel.max(1) > -47)
    i, j = i[ok], j[ok]
    q = p[i][:, :, ::2]/S
    area = abs((q[:, 1, 0]-q[:, 0, 0])*(q[:, 2, 1]-q[:, 0, 1])-(q[:, 1, 1]-q[:, 0, 1])*(q[:, 2, 0]-q[:, 0, 0]))
    shape = np.where(area > 1e-6, sh.polygons(q), sh.linestrings(q))
    ok = sh.intersects(shape, np.array([L.region for L in landings])[j])
    i, j = i[ok], j[ok]
    tris, first = np.unique(i, return_inverse=True)
    P, who = soup.take(tris)
    # every landing cuts what lies in it; a triangle in two of them is cut by both
    todo = [[] for _ in landings]
    for a, b in zip(first, j):
        todo[b].append(a)
    pieces = {a: (P[a:a+1], who[a:a+1]) for a in range(len(tris))}
    for b, L in enumerate(landings):
        if not todo[b]:
            continue
        keys = sorted(set(todo[b]))
        parts = [pieces[a] for a in keys]
        q, w = np.concatenate([x for x, _ in parts]), np.concatenate([np.full(len(x), a) for a, (x, _) in zip(keys, parts)])
        c = L.c*S
        aside = []

        def within(q, w, axis, lo_, hi_):
            """Cut at both ends and lay aside what is outside: a long slab is not cut to bits for a slope at its corner."""
            for off in (lo_, hi_):
                q, w = cut(q, w, axis, axis@c+off*S)
            at = (q[:, :, 0].mean(1)-c[0])*axis[0]+(q[:, :, 2].mean(1)-c[1])*axis[1]
            into = (at > lo_*S) & (at < hi_*S)
            aside.append((q[~into], w[~into]))
            return q[into], w[into]
        bend = max(sh.distance(sh.points(L.along([-L.half-FLANK, L.half+FLANK])), sh.LineString([L.c-L.d, L.c+L.d])).max(), .02)
        q, w = within(q, w, L.d, -L.half-FLANK, L.half+FLANK)
        q, w = within(q, w, L.n, -bend, STONE+L.deep+(bend if bend > .021 else 0))
        curved = bend > .04
        for off in (-L.half, L.half)+((-L.half-FLANK/2, 0, L.half+FLANK/2) if curved else ()):
            q, w = cut(q, w, L.d, L.d@c+off*S)
        for off in (STONE,)+((STONE+L.deep/2, STONE+L.deep) if curved else ()):
            q, w = cut(q, w, L.n, L.n@c+off*S)
        q, w = np.concatenate([q]+[x for x, _ in aside]), np.concatenate([w]+[x for _, x in aside])
        for a in keys:
            pieces[a] = (q[w == a], who[a:a+1].repeat((w == a).sum()))
    of = {}
    for a, b in zip(first, j):
        of.setdefault(a, set()).update(near[b])
    count = 0
    groups = {}
    for a in pieces:
        groups.setdefault(frozenset(of[a]), []).append(a)
    for g, keys in groups.items():
        q, w = np.concatenate([pieces[a][0] for a in keys]), np.concatenate([pieces[a][1] for a in keys])
        flat = q[:, :, 0:3:2].reshape(-1, 2)/S
        f = fall(flat, g)
        r = q[:, :, 1].ravel()-town.land(flat)
        r2 = np.where(r < -30, r, np.maximum(r-f, -47-np.maximum(f-DROP, 0)))
        q[:, :, 1] += (r2-r).reshape(-1, 3)
        n = soup.v['n'][w][:, 0].astype(float)
        mid = q[:, :, 0:3:2].mean(1)/S
        e = .012
        slope = [(fall(mid+d, g)-fall(mid-d, g))/(2*e*S) for d in (np.array([e, 0]), np.array([0, e]))]
        up = n[:, 1] > 60
        up &= r.reshape(-1, 3).mean(1) > -30
        n[up, 0] += slope[0][up]*n[up, 1]
        n[up, 2] += slope[1][up]*n[up, 1]
        n *= 127/np.linalg.norm(n, axis=1, keepdims=True)
        soup.give(q, w, n)
        count += len(q)
    town.stats['kerb triangles let down'] = count
    # what stands there
    th = town.th
    at = th['p'][:, ::2].astype(float)/S
    i, j = tree.query(sh.points(at), 'intersects')
    for a in np.unique(i):
        if th['far'][a] > 0 and abs(th['p'][a, 1]-town.land(at[a:a+1])[0]) < 40:
            th['p'][a, 1] -= fall(at[a:a+1], near[j[i == a][0]])[0]
            town.stats['things let down with the pavement'] += 1

    def floor(b, q):
        q = np.atleast_2d(q)
        return town.land(q)-fall(q, near[b])
    rows = []
    for b, L in enumerate(landings):
        def strip(t, s0, s1, half, flat=None):
            c, n = L.along([t])[0], L.normal(t)
            p0, p1 = c+n*s0, c+n*s1
            y = floor(b, [p0, p1])+1 if flat is None else town.land(np.array([p0, p1]))+flat
            rows.append([p0[0]*S, y[0], p0[1]*S, p1[0]*S, y[1], p1[1]*S, half*S, 320., 1 | 64 | LOW, 900., 0, 0])
        end = STONE+L.deep
        strip(0, .004, STONE, L.half)
        strip(0, STONE, end, L.half)
        for sg in (-1, 1):
            for k in (.25, .75):
                strip(sg*(L.half+k*FLANK), .004, end, FLANK/4+.004)
        for t, half in ((0, L.half+.05), (-L.half-FLANK/2, FLANK/2+.02), (L.half+FLANK/2, FLANK/2+.02)):
            strip(t, -.30, .004, half, -47)
    return rows


ROADS = [MAT[k] for k in 'asphalt asphalt_old kerb paintline grass paving setts cobbles gravel granite steel'.split()]


def walls_under(town, soup):
    """A quay wall runs on under the head of a bridge up to the height of the pavement: there it ends 12 below the road."""
    p = soup.p
    lo, hi = p[:, :, 1].min(1), p[:, :, 1].max(1)
    q = p[:, :, ::2]/S
    side = np.flatnonzero((soup.v['n'][:, 0, 1] == 0) & ~np.isin(soup.v['m'][:, 0], ROADS) & (hi-lo > 200) & ~soup.gone)
    r = hi[side]-town.land(q[side][:, 0])
    side = side[(r > -47) & (r < 30)]
    line = sh.linestrings(np.concatenate([q[side], q[side][:, :1]], 1))
    i, j = town.tar.index.query(line, 'intersects')
    long_ = np.bincount(i, sh.length(sh.intersection(line[i], town.tar.shape[j])), len(side))
    side = side[long_ > .12]
    if not len(side):
        return
    P, who = soup.take(side)
    road = sh.union_all(sh.buffer(town.tar.shape[np.unique(j)], .004, join_style='mitre'))
    done = 0
    for k in range(len(side)):
        t, w = P[k:k+1], who[k:k+1]
        a = t[0, :, 0:3:2]/S
        b = [a[0], a[np.argmax(np.linalg.norm(a-a[0], axis=1))]]
        d = (b[1]-b[0])/np.linalg.norm(b[1]-b[0])
        ends = sh.get_coordinates(sh.intersection(sh.LineString(b), road))
        for e in ends:
            t, w = cut(t, w, d, d@e*S)
        mid = t[:, :, 0:3:2].mean(1)/S
        under = sh.contains_xy(road, mid[:, 0], mid[:, 1])
        top = t[:, :, 1]-town.land(t[:, :, 0:3:2].reshape(-1, 2)/S).reshape(-1, 3) > -47
        t[:, :, 1] = np.where(top & under[:, None], town.land(t[:, :, 0:3:2].reshape(-1, 2)/S).reshape(-1, 3)-60, t[:, :, 1])
        done += int(under.sum())
        soup.give(t, w)
    town.stats['quay wall faces ended below the road'] = done
