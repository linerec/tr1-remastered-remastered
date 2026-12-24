"""The city file and the pieces that fill it. src/city_data.h is the reader.

Positions are city units: x east, y up from the pavement, z north, 1024 to a block, origin at the plan's corner.
"""
import math
import struct

import numpy as np

import bodies
import cars
import cars_work
import drive
import facade
import market
import materials
import plan as P
import props
from mesh import MAT, MATS, VERTEX

S = 1024.
THINGS = props.PROPS                         # one table: the vehicles, their parts, and what landmarks.py adds while it builds
for _more in (cars.CARS, drive.PARTS, market.PROPS, cars_work.PROPS):
    if (_twice := set(THINGS) & set(_more)):
        raise ValueError(f'two things of one name: {sorted(_twice)}')
    THINGS.update(_more)
CHUNK = 32                                  # blocks
CHUNKS = P.SIZE//CHUNK
MIDDLE = 26000.                             # the height a chunk's own mesh is measured from
FACADE = np.dtype([('o', '<f4', 3), ('along', '<f4', 2), ('cell', '<f4', 2), ('cols', '<u2'), ('rows', '<u2'), ('grid', '<u4'),
                   ('mats', 'u1', 4), ('wall', '<u4'), ('trim', '<u4'), ('paint', '<u4'), ('frame', '<u4'), ('seed', '<u4'),
                   ('chunk', '<u4')])
THING = np.dtype([('p', '<f4', 3), ('yaw', '<u2'), ('scale', '<u2'), ('mesh', '<u2'), ('flags', '<u2'), ('tint', '<u4'), ('seed', '<u4'),
                  ('far', '<f4')])
MESH = np.dtype([('c', '<f4', 3), ('r', '<f4'), ('scale', '<f4'), ('base', '<u4'), ('first', '<u4', 3), ('count', '<u4', 3), ('near', '<f4', 3),
                 ('flags', '<u4')])
CHNK = np.dtype([('c', '<f4', 3), ('r', '<f4'), ('mesh', '<u4'), ('things', '<u4', 2), ('cells', '<u4', 2), ('low', '<f4'), ('high', '<f4'),
                 ('pad', '<u4')])
assert (FACADE.itemsize, THING.itemsize, MESH.itemsize, CHNK.itemsize) == (64, 32, 64, 48)


def tint565(c):
    r, g, b = c & 255, c >> 8 & 255, c >> 16 & 255
    return (r >> 3) << 11 | (g >> 2) << 5 | b >> 3


class Solid:
    """Faces that belong to one chunk and are drawn at every distance: ground, roofs, chimneys."""

    def __init__(self, cx, cz):
        self.centre = np.array([(cx+.5)*CHUNK*S, MIDDLE, (cz+.5)*CHUNK*S])
        self.rows, self.tris, self.n = [], [], 0

    def face(self, pts, n, mat, tint=0xFFFFFFFF, ao=1., uv=None):
        p = np.asarray(pts, float)
        n = np.asarray(n, float)
        g = np.cross(p[1]-p[0], p[2]-p[0])
        if np.abs(g).max() < 1e-6 and len(p) > 3:
            g = np.cross(p[2]-p[0], p[3]-p[0])
        # The level's y points down, so what turns left here turns right there.
        if g @ n > 0:
            p = p[::-1]
            if uv is not None:
                uv = np.asarray(uv)[::-1]
            if np.ndim(ao):
                ao = np.asarray(ao)[::-1]
        v = np.zeros(len(p), VERTEX)
        q = np.rint((p-self.centre)/2)
        if np.abs(q).max() > 32767:
            raise ValueError('face outside its chunk')
        v['p'], v['m'] = q, MAT[mat]
        v['n'], v['ao'] = np.rint(n/np.linalg.norm(n)*127), np.rint(np.clip(ao, 0, 1)*255)
        v['uv'] = np.array([tint565(tint), 0]) if uv is None else np.rint(np.clip(np.asarray(uv, float)/16+.5, 0, 1)*65535)
        self.rows.append(v)
        self.tris.append(np.array([(0, i, i+1) for i in range(1, len(p)-1)])+self.n)
        self.n += len(p)

    @staticmethod
    def _m(m):
        return (m, 0xFFFFFFFF) if isinstance(m, str) else m

    def level(self, x0, z0, x1, z1, y, mat, ao=1., uv=None, up=1):
        mat, tint = self._m(mat)
        self.face([(x0, y, z0), (x1, y, z0), (x1, y, z1), (x0, y, z1)], (0, up, 0), mat, tint, ao, uv)

    def wall(self, x0, z0, x1, z1, y0, y1, n, mat, ao=1.):
        mat, tint = self._m(mat)
        self.face([(x0, y0, z0), (x1, y0, z1), (x1, y1, z1), (x0, y1, z0)], (n[0], 0, n[1]), mat, tint, ao)

    def block(self, x0, y0, z0, x1, y1, z1, mat, top=True):
        for a, b, c, d, n in ((x0, z0, x1, z0, (0, -1)), (x1, z0, x1, z1, (1, 0)), (x1, z1, x0, z1, (0, 1)), (x0, z1, x0, z0, (-1, 0))):
            self.wall(a, b, c, d, y0, y1, n, mat)
        if top:
            self.level(x0, z0, x1, z1, y1, mat)

    def inside(self, x0, z0, x1, z1, y0, y1, mat):
        """The back of a parapet."""
        for a, b, c, d, n in ((x0, z0, x1, z0, (0, 1)), (x1, z0, x1, z1, (-1, 0)), (x1, z1, x0, z1, (0, -1)), (x0, z1, x0, z0, (1, 0))):
            self.wall(a, b, c, d, y0, y1, n, mat, [.6, .6, 1, 1])

    def tooth(self, a, b, across, along_x, y, h, roof, light, wall):
        """One bay of a north-light roof."""
        lo, hi = across
        c = a+(b-a)*.72
        wall, tint = self._m(wall)

        def p(t, yy, w):
            return (t, yy, w) if along_x else (w, yy, t)
        n = (-h, c-a) if True else None
        self.face([p(a, y, lo), p(a, y, hi), p(c, y+h, hi), p(c, y+h, lo)], (n[0], n[1], 0) if along_x else (0, n[1], n[0]), roof)
        self.face([p(c, y+h, lo), p(c, y+h, hi), p(b, y, hi), p(b, y, lo)], (h, b-c, 0) if along_x else (0, b-c, h), light)
        for w, s in ((lo, -1), (hi, 1)):
            self.face([p(a, y, w), p(b, y, w), p(c, y+h, w)], (0, 0, s) if along_x else (s, 0, 0), wall, tint)

    def gable(self, x0, z0, x1, z1, y, along_x, pitch, mat, wall, over):
        wall, tint = self._m(wall)
        half = ((z1-z0) if along_x else (x1-x0))/2
        h = half*pitch

        def p(s, yy, t):
            return (s, yy, t) if along_x else (t, yy, s)
        s0, s1, t0, t1 = (x0, x1, z0, z1) if along_x else (z0, z1, x0, x1)
        mid = (t0+t1)/2
        o = over
        for side, t in ((-1, t0-o), (1, t1+o)):
            n = (0, half, side*h) if along_x else (side*h, half, 0)
            self.face([p(s0-30, y-o*pitch, t), p(s1+30, y-o*pitch, t), p(s1+30, y+h, mid), p(s0-30, y+h, mid)], n, mat)
            self.face([p(s0-30, y-o*pitch-26, t), p(s1+30, y-o*pitch-26, t), p(s1+30, y-o*pitch, t), p(s0-30, y-o*pitch, t)],
                      (0, 0, side) if along_x else (side, 0, 0), 'metal')
        for s, k in ((s0, -1), (s1, 1)):
            self.face([p(s, y-120, t0), p(s, y-120, t1), p(s, y, t1), p(s, y+h, mid), p(s, y, t0)], (k, 0, 0) if along_x else (0, 0, k), wall, tint)
        self.face([p(s0-30, y+h, mid-50), p(s1+30, y+h, mid-50), p(s1+30, y+h+46, mid), p(s0-30, y+h+46, mid)],
                  (0, 1, -1) if along_x else (-1, 1, 0), 'tiles')
        self.face([p(s0-30, y+h, mid+50), p(s1+30, y+h, mid+50), p(s1+30, y+h+46, mid), p(s0-30, y+h+46, mid)],
                  (0, 1, 1) if along_x else (1, 1, 0), 'tiles')

    def mansard(self, x0, z0, x1, z1, y, h, inset, mat, trim):
        a, b, c, d = x0+inset, z0+inset, x1-inset, z1-inset
        if c-a < 200 or d-b < 200:
            return
        lo = [(x0, z0), (x1, z0), (x1, z1), (x0, z1)]
        hi = [(a, b), (c, b), (c, d), (a, d)]
        for i, n in enumerate(((0, -1), (1, 0), (0, 1), (-1, 0))):
            j = (i+1) % 4
            self.face([(lo[i][0], y, lo[i][1]), (lo[j][0], y, lo[j][1]), (hi[j][0], y+h, hi[j][1]), (hi[i][0], y+h, hi[i][1])],
                      (n[0]*h, inset, n[1]*h), mat)
        for i, n in enumerate(((0, -1), (1, 0), (0, 1), (-1, 0))):      # a lead roll round the flat
            j = (i+1) % 4
            e = 40
            o = [(p[0]+(-e if p[0] < (x0+x1)/2 else e), p[1]+(-e if p[1] < (z0+z1)/2 else e)) for p in hi]
            self.face([(o[i][0], y+h-20, o[i][1]), (o[j][0], y+h-20, o[j][1]), (o[j][0], y+h+60, o[j][1]), (o[i][0], y+h+60, o[i][1])],
                      (n[0], 0, n[1]), trim)
        self.level(a-40, b-40, c+40, d+40, y+h+60, 'felt')

    def arrays(self):
        if not self.rows:
            return np.zeros(0, VERTEX), np.zeros(0, '<u4')
        v, t = np.concatenate(self.rows), np.concatenate(self.tris)
        raw, back = np.unique(v.view('V16'), return_inverse=True)
        t = back.ravel()[t]
        order, first = np.unique(t.ravel(), return_index=True)
        o = order[np.argsort(first)]
        rank = np.empty(len(raw), np.int64)
        rank[o] = np.arange(len(o))
        return raw[o].view(VERTEX), rank[t].astype('<u4').ravel()


class City:
    def __init__(self):
        self.solids = {}
        self.fronts, self.grids, self.cells = [], [], 0
        self.things = []
        self.names = list(THINGS)
        self.number = {n: i for i, n in enumerate(self.names)}
        self.lamps = []
        self.boxes = []                       # fixed things: x0 z0 x1 z1 height
        self.walls = []                       # rows of bodies.WALL

    def solid(self, u, v):
        k = (min(max(int(u)//CHUNK, 0), CHUNKS-1), min(max(int(v)//CHUNK, 0), CHUNKS-1))
        if k not in self.solids:
            self.solids[k] = Solid(*k)
        return self.solids[k]

    def facade(self, o, along, y, cw, ch, cols, rows, grid, look):
        f = np.zeros((), FACADE)
        f['o'], f['along'], f['cell'] = (o[0]*S, y, o[1]*S), along, (cw, ch)
        f['cols'], f['rows'], f['grid'] = cols, rows, self.cells
        f['mats'] = (MAT[look['wall'][0]], MAT[look['trim'][0]], MAT['gloss'], 0)
        f['wall'], f['trim'], f['paint'], f['frame'], f['seed'] = look['wall'][1], look['trim'][1], look['paint'], look['frame'], look['seed']
        mu, mv = o[0]+along[0]*cols*cw/S/2, o[1]+along[1]*cols*cw/S/2
        f['chunk'] = min(int(mu-along[1]*.5)//CHUNK, CHUNKS-1)*CHUNKS+min(int(mv+along[0]*.5)//CHUNK, CHUNKS-1)
        self.fronts.append(f)
        self.grids.append(np.array(grid, '<u2'))
        self.cells += len(grid)

    @staticmethod
    def turn(along):
        """The turn that puts a thing's front on a wall that grows this way."""
        return math.degrees(math.atan2(along[1], along[0]))

    def thing(self, name, x, y, z, yaw=0., scale=1., tint=0xFFFFFFFF, flags=0, seed=None, lean=(0., 0.)):
        """lean: the rise of the ground ahead of a vehicle and towards its x."""
        make, far, body = THINGS[name]
        t = np.zeros((), THING)
        t['p'], t['yaw'], t['scale'] = (x, y, z), int(round(yaw/360*65536)) & 65535, int(round(scale*4096))
        t['mesh'], t['flags'], t['tint'], t['far'] = self.number[name], flags, tint, far*S
        t['seed'] = (int(x)*7919 ^ int(z)*104729) & 0xFFFFFF if seed is None else seed
        if name in cars.CARS:
            t['seed'] = int(t['seed']) & 0xFFFF | cars.lean(lean) << 16
        self.things.append(t)

    def spares(self, each=8):
        """A few vehicles of every kind that stand nowhere: the game puts them where a moving one is shot, rammed or taken."""
        for n in (*drive.KINDS, *drive.TWO):
            for i in range(each):
                self.thing(n, 40., -30000., 40.)
                self.things[-1]['far'] = 0.

    def write(self, path, sky, extra=()):
        verts, index, meshes = [], [], []
        nv = ni = 0

        def store(lods, near, flags=0, centre=None):
            nonlocal nv, ni
            row = np.zeros((), MESH)
            base = nv
            pts = []
            for k, (v, t, scale) in enumerate(lods):
                row['first'][k], row['count'][k] = ni, len(t)
                index.append(t+(nv-base))
                verts.append(v)
                nv += len(v)
                ni += len(t)
                pts.append(v['p'].astype(float)*scale)
            for k in range(len(lods), 3):
                row['first'][k], row['count'][k] = row['first'][len(lods)-1], row['count'][len(lods)-1]
            p = np.concatenate(pts)
            lo, hi = (p.min(0), p.max(0)) if len(p) else (np.zeros(3), np.zeros(3))
            row['c'], row['r'], row['scale'], row['base'] = (lo+hi)/2, np.linalg.norm(hi-lo)/2, lods[0][2], base
            row['near'], row['flags'] = near, flags
            meshes.append(row)

        def pair(make):
            a, b = make(True), make(False)
            scale = max(np.abs(np.concatenate([m.arrays()[0] for m in (a, b)])).max()/32000., 1/16.)
            return [m.finish(scale) for m in (a, b)]
        sizes = []
        for n, (w, h, make) in facade.MODULES.items():
            store(pair(make), (26*S, 0, 0), 1)
            sizes.append((w, h))
        first_prop = len(meshes)
        for n, (make, far, body) in THINGS.items():
            size = make(False).arrays()[0]
            r = np.linalg.norm(size.max(0)-size.min(0))/2
            store(pair(make), (getattr(make, 'near', 0)*S or min(max(r*18, 14*S), 60*S), far*S, 0), cars.FLAGS if n in cars.CARS or n in drive.PARTS else getattr(make, 'flags', 0))
        first_chunk = len(meshes)

        # Things and cells, chunk by chunk, so one range is all a chunk needs.
        th = np.array(self.things, THING) if self.things else np.zeros(0, THING)
        th['mesh'] += first_prop
        cu = np.clip((th['p'][:, 0]/S/CHUNK).astype(int), 0, CHUNKS-1)
        cv = np.clip((th['p'][:, 2]/S/CHUNK).astype(int), 0, CHUNKS-1)
        tc = cu*CHUNKS+cv
        th, tc = th[np.argsort(tc, kind='stable')], np.sort(tc)
        fr = np.array(self.fronts, FACADE)
        order = np.argsort(fr['chunk'], kind='stable')
        fr, grids = fr[order], [self.grids[i] for i in order]
        at = np.cumsum([0]+[len(g) for g in grids])
        fr['grid'] = at[:-1]
        grid = np.concatenate(grids)
        owner = np.repeat(np.arange(len(fr)), np.diff(at)).astype('<u4')
        chunks = np.zeros(CHUNKS*CHUNKS, CHNK)
        fc = fr['chunk'][owner]
        kind = np.array(meshes, MESH)                       # where every thing's own mesh reaches to
        turn, size = th['yaw']*(math.tau/65536), th['scale']/4096.
        mc = kind['c'][th['mesh']]*size[:, None]
        at_ = th['p']+np.stack([np.cos(turn)*mc[:, 0]+np.sin(turn)*mc[:, 2], mc[:, 1], np.sin(turn)*mc[:, 0]-np.cos(turn)*mc[:, 2]], 1)
        out_ = kind['r'][th['mesh']]*size
        for i in range(CHUNKS):
            for j in range(CHUNKS):
                k = i*CHUNKS+j
                c = chunks[k]
                s = self.solids.get((i, j)) or Solid(i, j)
                v, t = s.arrays()
                c['mesh'] = len(meshes)
                store([(v, t, 2.)], (0, 0, 0), 2)
                a, b = np.searchsorted(tc, [k, k+1])
                c['things'] = a, b-a
                a, b = np.searchsorted(fc, [k, k+1])
                c['cells'] = a, b-a
                y = v['p'][:, 1]*2.+MIDDLE if len(v) else np.zeros(1)
                f = fr[fr['chunk'] == k]
                top = max(y.max(), (f['o'][:, 1]+f['cell'][:, 1]*f['rows']).max() if len(f) else 0)
                c['low'], c['high'] = y.min(), top
                c['c'] = (s.centre[0], (y.min()+top)/2, s.centre[2])
                c['r'] = math.hypot(CHUNK*S*.75, (top-y.min())/2)
                if len(v):                   # some reach over the edge of the map
                    c['r'] = max(c['r'], np.linalg.norm(v['p']*2.+s.centre-c['c'], axis=1).max())
                a, n = c['things']
                if n:                                       # how far its things stick out of it
                    c['pad'] = max(0, (np.linalg.norm(at_[a:a+n]-c['c'], axis=1)+out_[a:a+n]).max()-c['r'])
        sections = [(b'VERT', np.concatenate(verts)), (b'INDX', np.concatenate(index)), (b'MESH', np.array(meshes, MESH)),
                    (b'FACD', fr), (b'GRID', grid), (b'CELL', owner), (b'THNG', th), (b'CHNK', chunks),
                    (b'MODS', np.array(sizes, '<f4')), (b'SKYV', sky), (b'LAMP', np.array(self.lamps, '<f4').reshape(-1, 8)),
                    (b'PNAM', np.frombuffer(b''.join(n.encode()+b'\0' for n in THINGS), 'u1')), (b'MTAB', materials.table()), (b'KEYS', materials.keys(facade.NAMES.index('timber_shop'))),
                    (b'MATS', np.frombuffer(b'\0'.join(m.encode() for m in MATS)+b'\0', 'u1'))]
        sections += [(b'CARP', drive.rows(self.number)), (b'TWOS', drive.two_rows(self.number))]
        sections += list(extra)+bodies.sections(THINGS, self.walls)
        head = struct.pack('<8s6I', b'TRCITY01', len(sections), P.SIZE, CHUNK, first_prop, first_chunk, int(MIDDLE))
        table, body, pos = b'', [], len(head)+24*len(sections)
        for tag, a in sections:
            raw = a.tobytes()
            pos = (pos+15) & ~15
            table += struct.pack('<4sIQQ', tag, a.dtype.itemsize*(int(np.prod(a.shape[1:])) if a.ndim > 1 else 1), pos, len(raw))
            body.append((pos, raw))
            pos += len(raw)
        with open(path, 'wb') as f:
            f.write(head+table)
            for p, raw in body:
                f.write(b'\0'*(p-f.tell()))
                f.write(raw)
        return dict(bytes=pos, vertices=nv, triangles=ni//3, fronts=len(fr), cells=len(grid), things=len(th), meshes=len(meshes))
