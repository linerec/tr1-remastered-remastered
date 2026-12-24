"""A small modelling kit. Local axes: x along a front, y up, z out of the wall towards the street. Level units.

Faces go in as polygons with a material and an occlusion value; finish() welds them into the renderer's vertices.
Materials below OWN are slots the building fills in (its wall, its trim, its paint).
"""
import math

import numpy as np

WALL, TRIM, PAINT, FRAME = 0, 1, 2, 3
MATS = ['wall', 'trim', 'paint', 'frame', 'glass', 'shop', 'sign', 'brick_red', 'brick_dark', 'brick_stock', 'brick_blue',
        'limestone', 'rustic', 'sandstone', 'stucco', 'concrete', 'panel', 'granite', 'faience', 'alu', 'corrugated', 'metal',
        'rust', 'wood', 'planks', 'slate', 'tiles', 'felt', 'copper', 'asphalt', 'asphalt_old', 'paving', 'setts',
        'cobbles', 'kerb', 'grass', 'gravel', 'bark', 'leaves', 'paintline', 'fabric', 'plastic', 'metro', 'soil', 'lamp',
        'steel', 'hedge', 'poster', 'water', 'chrome', 'rubber', 'flowers', 'yorkstone', 'gloss', 'weed', 'carpaint', 'livery', 'carglass', 'lens', 'plate',
        'plating', 'boards', 'mud', 'net', 'stained', 'soot', 'gilt', 'ivy', 'cloth',
        'hullplate', 'teak', 'oak', 'carpet', 'lino', 'port', 'coals', 'goods', 'wares']
MAT = {n: i for i, n in enumerate(MATS)}
VERTEX = np.dtype([('p', '<i2', 3), ('m', '<u2'), ('n', 'i1', 3), ('ao', 'u1'), ('uv', '<u2', 2)])
assert VERTEX.itemsize == 16


def mat(m):
    return MAT[m] if isinstance(m, str) else m


class Mesh:
    def __init__(self):
        self.f = []          # (points n x 3, normals n x 3, material, ao n, uv n x 2)

    def poly(self, pts, m, ao=1., uv=None, n=None):
        p = np.asarray(pts, float)
        if n is None:
            a = p-p[0]
            v = np.zeros(3)
            for i in range(1, len(p)-1):
                v += np.cross(a[i], a[i+1])
            s = np.linalg.norm(v)
            if s < 1e-9:
                return self
            n = np.tile(v/s, (len(p), 1))
        else:
            n = np.asarray(n, float)
            if n.ndim == 1:
                n = np.tile(n, (len(p), 1))
        ao = np.broadcast_to(np.asarray(ao, float), (len(p),))
        uv = np.zeros((len(p), 2)) if uv is None else np.asarray(uv, float)
        self.f.append((p, n, mat(m), ao, uv))
        return self

    def rect(self, x0, y0, x1, y1, z, m, ao=1., uv=None):
        """A pane facing the street."""
        return self.poly([(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], m, ao, uv)

    def box(self, x0, y0, z0, x1, y1, z1, m, skip='', bevel=0., ao=1.):
        """skip: letters of faces nobody sees: l r (left, right) d u (down, up) b f (back, front)."""
        if bevel > 0:
            return self._bevelled(x0, y0, z0, x1, y1, z1, m, skip, min(bevel, (x1-x0)/2.2, (y1-y0)/2.2, (z1-z0)/2.2), ao)
        faces = {'f': [(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)],
                 'b': [(x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0)],
                 'l': [(x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0)],
                 'r': [(x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1)],
                 'u': [(x0, y1, z1), (x1, y1, z1), (x1, y1, z0), (x0, y1, z0)],
                 'd': [(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)]}
        for k, q in faces.items():
            if k not in skip:
                self.poly(q, m, ao)
        return self

    def _bevelled(self, x0, y0, z0, x1, y1, z1, m, skip, c, ao):
        lo, hi = np.array([x0, y0, z0], float), np.array([x1, y1, z1], float)
        names = ('lr', 'du', 'bf')
        for a in range(3):                                  # faces, inset by the bevel
            i, j = (a+1) % 3, (a+2) % 3
            for s in (0, 1):
                if names[a][s] in skip:
                    continue
                q = []
                for u, v in ((0, 0), (1, 0), (1, 1), (0, 1)):
                    p = np.empty(3)
                    p[a] = hi[a] if s else lo[a]
                    p[i] = hi[i]-c if u else lo[i]+c
                    p[j] = hi[j]-c if v else lo[j]+c
                    q.append(p)
                self.poly(q if s else q[::-1], m, ao)
        for a in range(3):                                  # edges along axis a, shaded between their two faces
            i, j = (a+1) % 3, (a+2) % 3
            for s in (0, 1):
                for t in (0, 1):
                    if names[i][s] in skip and names[j][t] in skip:
                        continue
                    ni, nj = np.zeros(3), np.zeros(3)
                    ni[i], nj[j] = 2*s-1, 2*t-1
                    q, n = [], []
                    for end, first in ((0, 1), (1, 1), (1, 0), (0, 0)):
                        p = np.empty(3)
                        p[a] = hi[a]-c if end else lo[a]+c
                        p[i] = (hi[i] if s else lo[i]) if first else (hi[i]-c if s else lo[i]+c)
                        p[j] = (hi[j]-c if t else lo[j]+c) if first else (hi[j] if t else lo[j])
                        q.append(p)
                        n.append(ni if first else nj)
                    self._facing(q, n, m, ao)
        for s in range(8):                                  # corners
            k = [(s >> a) & 1 for a in range(3)]
            if any(names[a][k[a]] in skip for a in range(3)):
                continue
            q, n = [], []
            for a in range(3):
                q.append([(hi[b] if k[b] else lo[b]) if a == b else (hi[b]-c if k[b] else lo[b]+c) for b in range(3)])
                n.append([(2*k[b]-1)*(a == b) for b in range(3)])
            self._facing(q, n, m, ao)
        return self

    def _facing(self, q, n, m, ao):
        q, n = np.asarray(q, float), np.asarray(n, float)
        if np.cross(q[1]-q[0], q[2]-q[0]) @ n.sum(0) < 0:
            q, n = q[::-1], n[::-1]
        self.poly(q, m, ao, n=n)

    def extrude(self, profile, x0, x1, m, ao=1., smooth=False, caps=True):
        """A moulding: profile is a line of (z, y) from bottom to top, run along x."""
        q = np.asarray(profile, float)
        d = np.diff(q, axis=0)
        nz, ny = d[:, 1], -d[:, 0]
        s = np.hypot(nz, ny)
        keep = s > 1e-6
        n = np.stack([np.zeros(len(d)), ny/np.where(keep, s, 1), nz/np.where(keep, s, 1)], 1)
        for i in np.flatnonzero(keep):
            a, b = q[i], q[i+1]
            na, nb = n[i], n[i]
            if smooth:
                if i and keep[i-1]:
                    na = n[i]+n[i-1]
                if i+1 < len(n) and keep[i+1]:
                    nb = n[i]+n[i+1]
                na, nb = na/np.linalg.norm(na), nb/np.linalg.norm(nb)
            self.poly([(x0, a[1], a[0]), (x1, a[1], a[0]), (x1, b[1], b[0]), (x0, b[1], b[0])], m, ao, n=[na, na, nb, nb])
        if caps:
            ring = [(z, y) for z, y in q]+[(min(q[:, 0].min(), 0.), q[-1, 1]), (min(q[:, 0].min(), 0.), q[0, 1])]
            self.poly([(x1, y, z) for z, y in ring], m, ao)
            self.poly([(x0, y, z) for z, y in ring[::-1]], m, ao)
        return self

    def lathe(self, profile, n, m, centre=(0, 0, 0), ao=1., sharp=60., cap=True, arc=1.):
        """A turned piece round y: profile is (radius, y) upwards."""
        q = np.asarray(profile, float)
        ang = np.linspace(0, 2*math.pi*arc, n+1)
        c, s = np.cos(ang), np.sin(ang)
        d = np.diff(q, axis=0)
        en = np.stack([d[:, 1], -d[:, 0]], 1)
        en /= np.maximum(np.linalg.norm(en, axis=1, keepdims=True), 1e-9)
        o = np.asarray(centre, float)
        for i in range(len(d)):
            if np.abs(d[i]).sum() < 1e-6:
                continue
            a, b = en[i].copy(), en[i].copy()
            if i and en[i]@en[i-1] > math.cos(math.radians(sharp)):
                a += en[i-1]
            if i+1 < len(d) and en[i]@en[i+1] > math.cos(math.radians(sharp)):
                b += en[i+1]
            a /= np.linalg.norm(a)
            b /= np.linalg.norm(b)
            (r0, y0), (r1, y1) = q[i], q[i+1]
            for k in range(n):
                pts, ns = [], []
                for t, r, y, e in ((k, r0, y0, a), (k+1, r0, y0, a), (k+1, r1, y1, b), (k, r1, y1, b)):
                    if len(pts) and r < 1e-6 and np.allclose(pts[-1], o+(0, y, 0)):
                        continue
                    pts.append(o+(r*c[t], y, -r*s[t]))
                    ns.append((e[0]*c[t], e[1], -e[0]*s[t]))
                if len(pts) > 2:
                    self.poly(pts, m, ao, n=np.array(ns))
        if cap and q[-1, 0] > 1e-6:
            self.poly([o+(q[-1, 0]*c[k], q[-1, 1], -q[-1, 0]*s[k]) for k in range(n)], m, ao)
        return self

    def tube(self, path, r, m, n=6, ao=1., cap=True):
        """A round bar along points."""
        p = np.asarray(path, float)
        r = np.broadcast_to(np.asarray(r, float), (len(p),))
        t = np.gradient(p, axis=0)
        t /= np.linalg.norm(t, axis=1, keepdims=True)
        up = np.array([0., 1., 0.]) if abs(t[0] @ (0, 1, 0)) < .9 else np.array([1., 0., 0.])
        rings, norms = [], []
        a = np.cross(up, t[0])
        a /= np.linalg.norm(a)
        for i in range(len(p)):
            a = a-t[i]*(a@t[i])
            a /= np.linalg.norm(a)
            b = np.cross(t[i], a)
            w = np.linspace(0, 2*math.pi, n, endpoint=False)
            nn = np.cos(w)[:, None]*a+np.sin(w)[:, None]*b
            rings.append(p[i]+r[i]*nn)
            norms.append(nn)
        for i in range(len(p)-1):
            for k in range(n):
                j = (k+1) % n
                self.poly([rings[i][k], rings[i][j], rings[i+1][j], rings[i+1][k]], m, ao,
                          n=[norms[i][k], norms[i][j], norms[i+1][j], norms[i+1][k]])
        if cap:
            self.poly(rings[-1], m, ao)
            self.poly(rings[0][::-1], m, ao)
        return self

    def add(self, other, at=(0, 0, 0), turn=0., scale=1., mirror=False):
        """Another mesh, turned about y (degrees), scaled and placed."""
        c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        k = np.array([[c, 0, -s], [0, 1, 0], [s, 0, c]])
        sc = np.broadcast_to(np.asarray(scale, float), (3,))
        for p, n, m, ao, uv in other.f:
            q, nn = p*sc, n/sc
            if mirror:
                q, nn = q*(-1, 1, 1), nn*(-1, 1, 1)
            nn = nn/np.maximum(np.linalg.norm(nn, axis=1, keepdims=True), 1e-9)
            q, nn = q@k+np.asarray(at, float), nn@k
            if mirror:
                q, nn, ao, uv = (np.roll(a[::-1], 1, 0) for a in (q, nn, ao, uv))      # the first corner stays the first
            self.f.append((q, nn, m, ao, uv))
        return self

    def recolour(self, table):
        self.f = [(p, n, table.get(m, m), ao, uv) for p, n, m, ao, uv in self.f]
        return self

    def arrays(self):
        p, n, m, ao, uv, tri = [], [], [], [], [], []
        base = 0
        for q, nn, mm, a, t in self.f:
            k = len(q)
            p.append(q)
            n.append(nn)
            m.append(np.full(k, mm))
            ao.append(a)
            uv.append(t)
            tri.append(np.array([(base, base+i, base+i+1) for i in range(1, k-1)]))
            base += k
        if not p:
            return (np.zeros((0, 3)),)*2+(np.zeros(0, int), np.zeros(0), np.zeros((0, 2)), np.zeros((0, 3), int))
        return (np.concatenate(p), np.concatenate(n), np.concatenate(m), np.concatenate(ao), np.concatenate(uv),
                np.concatenate(tri))

    def finish(self, scale=None):
        """-> (vertices, indices, scale). Positions are whole steps of scale."""
        p, n, m, ao, uv, tri = self.arrays()
        if scale is None:
            scale = max(np.abs(p).max()/32000. if len(p) else 0., 1/16.)
        v = np.zeros(len(p), VERTEX)
        q = np.rint(p/scale)
        if len(q) and np.abs(q).max() > 32767:
            raise ValueError('mesh too large for its scale')
        v['p'], v['m'] = q, m
        v['n'], v['ao'] = np.rint(n*127), np.rint(np.clip(ao, 0, 1)*255)
        v['uv'] = np.rint(np.clip(uv/16.+.5, 0, 1)*65535)        # -8 .. 8
        raw, back = np.unique(v.view('V16'), return_inverse=True)
        # First use first, for the vertex cache.
        tri = back.ravel()[tri]
        q = raw.view(VERTEX)['p'][tri].astype(np.int64)
        flat = (np.cross(q[:, 1]-q[:, 0], q[:, 2]-q[:, 0]) == 0).all(1)
        tri = tri[~flat]
        order, first = np.unique(tri.ravel(), return_index=True)
        rank = np.empty(len(raw), np.int64)
        rank[order[np.argsort(first)]] = np.arange(len(order))
        return raw[order[np.argsort(first)]].view(VERTEX), rank[tri].astype('<u4').ravel(), float(scale)
