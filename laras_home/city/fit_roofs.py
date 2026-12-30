"""run.py fit_roofs OLD NEW. Fit the roofs to the triangles in the finished town."""
from collections import Counter, defaultdict
from math import atan2, cos, hypot, pi, sin
from pathlib import Path
import csv
import sys
import time

import numpy as np
import shapely as g

import addcar
import bodies
import facade
import harbour
import kit
import modern
from holds import PRISM, HOLD, PROP, NONE, right, xyz
from kit import M, rgb
from mesh import MAT, MATS, VERTEX
from pack import FACADE, MESH, THING, CHNK, S, tint565

LEAD = ('metal', rgb(109, 122, 131))
IRON = ('metal', rgb(55, 67, 72))
BONE = ('wood', rgb(223, 213, 191))
TAR = ('metal', rgb(50, 55, 59))
BRASS = ('gloss', rgb(201, 146, 69))
PANE = ('port', rgb(217, 168, 101))


def axis(t):
    a = int(t['yaw'])*pi/32768
    return np.array([cos(a), sin(a)])


def orient(p, d):
    return np.outer(p[:, 0], d)+np.outer(p[:, 1], right(d))


def rectangle(c, d, a, b):
    return c+orient(np.array([[-a, b], [a, b], [a, -b], [-a, -b]]), d)


def tris(m, index, lod=0):
    a, n = int(m['first'][lod]), int(m['count'][lod])
    return index[a:a+n].reshape(-1, 3)


def model(pair, near, far):
    p = np.concatenate([a.arrays()[0] for a in pair])
    scale = max(1/16, np.abs(p).max()/32000)
    row = np.zeros((), MESH)
    row['c'], row['r'] = (p.min(0)+p.max(0))*.5, np.linalg.norm(np.ptp(p, 0))*.5
    row['scale'], row['near'] = scale, (near, far, 0)
    v, ix, nv, ni = [], [], 0, 0
    for i, a in enumerate(pair):
        b, t, _ = a.finish(scale)
        row['first'][i], row['count'][i] = ni, len(t)
        v.append(b)
        ix.append(t+nv)
        nv, ni = nv+len(b), ni+len(t)
    for key in ('first', 'count'):
        row[key][2] = row[key][1]
    return row, np.concatenate(v), np.concatenate(ix)


class Town:
    def __init__(self, path):
        self.head, self.order, s = addcar.load(str(path))
        self.sec = s
        self.names = s[b'PNAM'].decode().split('\0')[:-1]
        self.number = {n: i for i, n in enumerate(self.names, self.head[3])}
        self.mesh = np.frombuffer(s[b'MESH'], MESH).copy()
        self.v = np.frombuffer(s[b'VERT'], VERTEX).copy()
        self.ix = np.frombuffer(s[b'INDX'], '<u4')
        self.ch = np.frombuffer(s[b'CHNK'], CHNK).copy()
        self.th = np.frombuffer(s[b'THNG'], THING).copy()
        self.ship = np.frombuffer(s.get(b'SHIP', bytes(40)), '<u4')
        self.ring = np.frombuffer(s[b'RING'], '<f4').reshape(-1, 2)
        self.pr = np.frombuffer(s[b'PRSM'], PRISM).copy()
        self.f = np.frombuffer(s[b'FACD'], FACADE)
        self.grid = np.frombuffer(s[b'GRID'], '<u2')
        self.change, self.patterns = {}, {}
        self.add, self.blocks = [], []
        self.count = Counter()
        self.report = []

    def rows(self, name):
        return np.flatnonzero(self.th['mesh'] == self.number[name])

    def one(self, name):
        return self.th[self.rows(name)[0]]

    def block(self, ring, low, high):
        if high > low+2:
            self.blocks.append((ring, low, high))

    def sights(self):
        for name, build, args in (('grand', modern.grand, {}), ('lifeboat_house', harbour.lifeboat_house, dict(drop=2560/M))):
            print('drawing', name, flush=True)
            cells = {tuple(map(int, n.split('.')[1:])) for n in self.names if n.startswith(name+'.')}
            pair = [kit.split(kit.make(build, fine, None, **args), 40., cells) for fine in (True, False)]
            for x, z in sorted(cells):
                i = self.number[f'{name}.{x}.{z}']
                self.change[i] = model([p[x, z][1] for p in pair], 57*S, 900*S)
            t = self.one(name+'.0.0')
            o, y, d = t['p'][[0, 2]].astype(float), float(t['p'][1]), axis(t)
            def point(x, z):
                return o+(x*d+z*right(d))*M
            def box(x, z, a, b, low, high):
                self.block(rectangle(point(x, z), d, a*M, b*M), y+low*M, y+high*M)
            if name == 'grand':
                for x in (-21.8, 21.8):
                    a = np.arange(8)*pi/4+pi/8
                    self.block(point(x, 6.6)+orient(np.stack([np.cos(a), np.sin(a)], 1), d)*4.2*M, y-100, y+26.2*M)
                    for h, r in ((28, 4.16), (30, 3.6), (31.4, 2.37), (35.25, .93)):
                        self.block(point(x, 6.6)+orient(np.stack([np.cos(a), np.sin(a)], 1), d)*r*M, y+26*M, y+h*M)
                for x in (-13., -4.5, 4.5, 13.):
                    for z in (-5., 5.):
                        box(x, z, 1.32, .62, 26., 31.1)
                box(0, 0, 3.2, 2.2, 26.8, 28.38)
            else:
                # The old solid sealed the slip doors as well as the hall.
                for p in self.pr:
                    if p['count'] == 4 and abs(p['high']-y-7*M) < 2:
                        a = int(p['first'])
                        q = self.ring[a:a+4]
                        if np.linalg.norm(q.mean(0)-point(0, -9)) < 3 and abs(g.Polygon(q).area/M**2-169.2) < .2:
                            p['high'] = y+.1*M
                            self.count['opened slip'] += 1
                for side in (-1, 1):
                    box(side*4.6, -9., .11, 9., 0, 5.6)
                    box(side*3.75, -.14, .96, .16, 0, 5.6)
                    bar = side*cos(pi*16/180)*d+sin(pi*16/180)*right(d)
                    self.block(rectangle(point(side*2.87, .22)+bar*1.39*M, bar, 1.4*M, .12*M), y+.15*M, y+4.5*M)
                box(0, -17.9, 4.7, .1, 0, 5.6)
                box(0, -.12, 2.8, .14, 4.4, 5.6)
                box(0, -8.7, 1.7, 4.05, .1, 2.22)
                box(0, -8.7, 1.2, 2.3, 2.2, 4.)
                for s in (-1, 1):
                    box(0, -8.7+s*4.6, .95, .77, .16, 2.36)
                box(0, -9., 1., 1., 8., 12.24)
                # The roof is above a walkable floor. A sloping platform on each side keeps both.
                plats = []
                for s in (-1, 1):
                    plats.append((xyz(point(s*5.2, -9.), y+5.24*M), xyz(point(0, -9.), y+9*M), 9.5*M, 68, 0, (0, 0, 0)))
                from landmarks import FLOR
                old = np.frombuffer(self.sec[b'PLAT'], FLOR)
                cut = len(old)-int(self.ship[0])
                self.sec[b'PLAT'] = np.concatenate((old[:cut], np.array(plats, FLOR), old[cut:])).tobytes()

    def save(self, path):
        s, h = self.sec, self.head
        n = len(self.ring)
        rows = []
        for p, a, b in self.blocks:
            rows.append((n, len(p), a, b))
            n += len(p)
        cut = len(self.pr)-int(self.ship[1])
        s[b'PRSM'] = np.concatenate((self.pr[:cut], np.array(rows, PRISM), self.pr[cut:])).tobytes()
        s[b'RING'] = np.concatenate([self.ring]+[p for p, a, b in self.blocks]).astype('<f4').tobytes()
        base = h[4]
        more = np.zeros(len(self.patterns), MESH)
        for j, (key, item) in enumerate(self.patterns.items()):
            self.change[base+j] = item
            s[b'PNAM'] += ('roof_'+key+'\0').encode()
        h[4] += len(more)
        s[b'BODY'] += np.zeros(len(more), bodies.BODY).tobytes()
        self.ch['mesh'] += len(more)
        # Pack only live ranges, including a possible third level. Keep every old prop number.
        old = np.concatenate((self.mesh[:base], more, self.mesh[base:]))
        vs, ix, nv, ni = [], [], 0, 0
        for i, m in enumerate(old):
            if i in self.change:
                m, v, t = self.change[i]
                old[i] = m
            else:
                spans = [tris(m, self.ix, j).ravel() for j in range(3)]
                v = self.v[m['base']:][:max((int(t.max())+1 for t in spans if len(t)), default=0)]
                spans_at, parts, size = {}, [], 0
                for j, t in enumerate(spans):
                    key = (int(m['first'][j]), len(t))
                    if key not in spans_at:
                        spans_at[key] = size
                        parts.append(t)
                        size += len(t)
                    m['first'][j] = spans_at[key]
                t = np.concatenate(parts)
            old[i]['base'] = nv
            old[i]['first'] += ni
            vs.append(v)
            ix.append(t)
            nv, ni = nv+len(v), ni+len(t)
        s[b'VERT'] = np.concatenate(vs).tobytes()
        s[b'INDX'] = np.concatenate(ix).astype('<u4', copy=False).tobytes()
        s[b'MESH'] = old.tobytes()
        s[b'CHNK'], s[b'THNG'] = self.ch.tobytes(), self.th.tobytes()
        addcar.save(str(path), h, self.order, s)
        print('new solids', len(rows), 'instances', len(self.add), self.count, flush=True)

    def stock(self, key, far):
        if key not in self.patterns:
            pair = []
            for fine in (True, False):
                k = kit.Kit(fine)
                pattern(k, *key.split('_'))
                pair.append(k)
            self.patterns[key] = model(pair, (6 if '_' in key else 12)*S, far*S)
            if key.startswith('roll_'):
                self.patterns[key][0]['flags'] = 4

    def place(self, key, c, y, d, size=1., far=33., tilt=0):
        self.stock(key, far)
        self.add.append((key, xyz(c, y), atan2(d[1], d[0]), size, far, tilt))

    def span(self, kind, a, b, y, far=38.):
        d = b-a
        l = hypot(*d)/M
        if l < .16:
            return
        # Several yards of gutter and all the brackets are one piece.
        n = max(1, int(np.ceil(l/18)))
        far = min(far, dict(ridge=29, cope=32, skirt=13, eaves=22, seam=14, lap=12, drip=15)[kind])
        for i in range(n):
            length = l/n
            w = min((1, 2, 4, 7, 11, 16), key=lambda x:abs(x-length)/x)
            self.place(kind+'_'+str(w), a+(i+.5)/n*d, y, d, length/w, far)

    def merge(self):
        s = self.sec
        names = {k: self.head[4]+i for i, k in enumerate(self.patterns)}
        fresh = np.zeros(len(self.add), THING)
        for i, (key, p, a, size, reach, tilt) in enumerate(self.add):
            t = fresh[i]
            t['p'], t['mesh'], t['yaw'] = p, names[key], round(a*32768/pi) & 65535
            t['scale'], t['far'], t['tint'] = round(size*4096), reach*S, 0xffffffff
            t['seed'] = (i+1) & 65535 | (tilt & 255) << 24
        # CHNK owns contiguous spans. Preserve spare rows, plug indices, finds and old grips.
        n = int(self.ch['things'][:, 1].sum())
        cell = np.clip((fresh['p'][:, [0, 2]]/32768).astype(int), 0, 15)
        bucket = np.r_[np.repeat(np.arange(256), self.ch['things'][:, 1]), np.full(len(self.th)-n, 256), cell[:, 0]*16+cell[:, 1]]
        perm = np.argsort(bucket, kind='stable')
        self.remap = np.argsort(perm)[:len(self.th)]
        self.th = np.concatenate((self.th, fresh))[perm]
        starts = np.searchsorted(bucket[perm], np.arange(257))
        self.ch['things'] = np.stack([starts[:-1], np.diff(starts)], 1)
        if b'ROOM' in s:
            a = np.frombuffer(s[b'ROOM'], '<i4').reshape(-1, 21).copy()
            k = a[:, -1]
            k[k >= 0] = self.remap[k[k >= 0]]
            s[b'ROOM'] = a.tobytes()
        if b'HOLD' in s:
            a = np.frombuffer(s[b'HOLD'], HOLD).copy()
            k = a['owner']
            j = (k >= PROP) & (k != NONE)
            k[j] = self.remap[k[j]-PROP]+PROP
            s[b'HOLD'] = a.tobytes()

    def planes(self):
        # Absolute triangles, even across chunk boundaries. The data is already snapped to 2 units.
        pts, ids, walls = [], [], []
        for i, m in enumerate(self.mesh[self.ch['mesh']]):
            t = tris(m, self.ix)+m['base']
            v = self.v[t[:, 0]]
            take = np.isin(v['m'], [MAT[q] for q in ('slate', 'tiles', 'felt', 'copper', 'brick_blue')]) & (v['n'][:, 1] > 0)
            o = [(i//16+.5)*32768, self.head[5], (i%16+.5)*32768]
            pts.append(self.v['p'][t[take]].astype(float)*m['scale']+o)
            ids.append(t[take])
            take = (v['n'][:, 1] == 0) & (v['m'] >= 7) & (v['m'] <= 23)
            walls.append(self.v['p'][t[take]].astype(float)*m['scale']+o)
        self.walls = np.concatenate(walls)
        self.p, self.ids = np.concatenate(pts), np.concatenate(ids)
        self.mat = self.v['m'][self.ids[:, 0]]
        self.polys = g.polygons(self.p[:, :, [0, 2]])
        self.area = g.area(self.polys)
        self.tree = g.STRtree(self.polys)
        self.lo, self.hi = self.p[:, :, 1].min(1), self.p[:, :, 1].max(1)
        self.grad = np.cross(self.p[:, 1]-self.p[:, 0], self.p[:, 2]-self.p[:, 0])
        self.grad = -self.grad[:, [0, 2]]/np.where(self.grad[:, 1:2] == 0, 1, self.grad[:, 1:2])
        self.flat = defaultdict(list)
        self.bars = defaultdict(list)
        self.stack = defaultdict(list)
        self.ridges = {}
        self.verges = {}
        self.slopes = []
        self.backs = defaultdict(list)
        for i, tri in enumerate(self.p):
            m = self.mat[i]
            if self.hi[i] == self.lo[i]:
                if m in (MAT['felt'], MAT['copper']):
                    self.flat[self.lo[i]].append(i)
                if m == MAT['brick_blue']:
                    self.stack[self.lo[i]].append(i)
                continue
            if m not in (MAT['tiles'], MAT['slate']) or self.area[i] < 20000:
                continue
            self.slopes.append(i)
            for a, b in zip(tri, tri[[1, 2, 0]]):
                if a[1] != b[1]:
                    if a[1] > b[1]:
                        a, b = b, a
                    self.bars[tuple(a), tuple(b)].append(i)
                elif a[1] == self.hi[i]:
                    self.ridges.setdefault(tuple(sorted((tuple(a), tuple(b)))), []).append(i)
                else:
                    self.backs[i] = (a[[0, 2]], b[[0, 2]])
        # Two triangles on one plane share a diagonal. The other rising edges are verges or hips.
        for edge, sides in self.bars.items():
            if len(sides) == 1 or np.linalg.norm(self.grad[sides[0]]-self.grad[sides[-1]]) > .28:
                self.verges[edge] = sides[0]

    def at(self, i, c):
        return self.p[i, 0, 1]+(c-self.p[i, 0, [0, 2]])@self.grad[i]

    def below(self, c, top, near=12):
        best, y = None, -1e6
        for i in self.tree.query(g.Point(c), predicate='dwithin', distance=near):
            if self.mat[i] == MAT['brick_blue'] or self.area[i] < 15000:
                continue
            h = self.at(i, c)
            if y < h < top:
                best, y = i, h
        return best, y

    def materials(self, texels):
        # pick() in city_shaders.h projects along the largest component of the normal.
        # Across a slope the larger singular value of the inverse projection is 1/max(abs(n)).
        mt = np.frombuffer(self.sec[b'MTAB'], '<f4').reshape(-1, 8).copy()
        for name in ('slate', 'tiles', 'felt', 'copper'):
            m = MAT[name]
            ix = self.ids[self.mat == m, 0]
            n = self.v['n'][ix].astype(float)
            stretch = np.linalg.norm(n, axis=1)/np.maximum(1, np.abs(n).max(1))
            mm = 1000/(mt[m, 1]*texels*M)
            self.count[name+' texel outliers'] += int(np.count_nonzero((mm < 2) | (mm*stretch > 6)))
            size = dict(felt=4.1, copper=2.65, slate=3.10, tiles=2.92)[name]
            mt[m, 1] = 1000/(M*size*texels)
            self.report.append((name, len(ix), round(float(mm), 3), round(float(max(stretch, default=1)*mm), 3),
                                size, round(float(max(stretch, default=1)*size), 3)))
        # Rolled sheet instead of the high-contrast verdigris map. Keep the copper slot and its specularity.
        mt[MAT['copper'], 0] = mt[MAT['metal'], 0]
        mt[MAT['copper'], 2:7] = (1.35, .14, .47, .39, .34)
        self.sec[b'MTAB'] = mt.tobytes()
        # The room shader uses the prop's +z for the entire building. On the rear and returns
        # that reflects pure sky. Use glass which reflects along the individual pane normal.
        for name, i in self.number.items():
            if '.' not in name or name.startswith(('plug_', 'ship', 'liner', 'pier', 'wheel', 'train')):
                continue
            if name.split('.')[0] not in LANDMARKS:
                continue
            if i in self.change:
                v = self.change[i][1]
            else:
                m = self.mesh[i]
                v = self.v[m['base']:][:max((int(tris(m, self.ix, j).max())+1 for j in (0, 1) if m['count'][j]), default=0)]
            use = (v['m'] == MAT['glass']) & (v['n'][:, 2] < 100) & (v['uv'][:, 0] > 8192)
            self.count['return pane vertices'] += int(use.sum())
            v['m'][use] = MAT['port']
            v['uv'][use] = (tint565(rgb(154, 124, 93)), 0)

    def pitched(self):
        # The old narrow clay bed is kept as the mortar core of the barrel tiles.
        for (p, q), sides in self.ridges.items():
            a, b = np.array(p)[[0, 2]], np.array(q)[[0, 2]]
            if len(sides) == 2 and hypot(*(a-b)) > 180:
                self.span('ridge', a, b, p[1], 56)
                self.count['ridges'] += 1
        seen = set()
        for (p, q), i in self.verges.items():
            a, b = np.array(p)[[0, 2]], np.array(q)[[0, 2]]
            d = b-a
            l = hypot(*d)
            if l < 120 or q[1]-p[1] < 90:
                continue
            slope = (q[1]-p[1])/l
            if slope > 4:
                continue
            key = tuple(np.rint(np.r_[a, b, p[1]]/90))
            if key in seen:
                continue
            seen.add(key)
            # The prop shader can incline a piece by up to atan(127/256). Two stock
            # slopes cover the range. Put the origin at midspan for culling, too.
            angle = np.arctan(slope)
            k = 22 if angle < pi/4 else 67
            tilt = round(256*np.tan(angle-np.radians(k)))
            length = hypot(l, q[1]-p[1])/M
            w = min((2, 5, 9, 15), key=lambda x:abs(x-length))
            size = length/w
            if .23 < size < 8:
                self.place(f'roll_{w}_{k}', (a+b)*.5, (p[1]+q[1])*.5, d, size, 28, tilt)
                self.count['verges'] += 1
        for i, (a, b) in self.backs.items():
            u = b-a
            if hypot(*u) < 290:
                continue
            if right(u)@self.grad[i] > 0:
                a, b = b, a
            self.span('eaves', a, b, self.lo[i])
            if self.area[i] > 8e5 and i % 3 == 0:
                slope = hypot(*self.grad[i])
                if .5 < slope < 1.25:
                    d = (b-a)/hypot(*(b-a))
                    c = a+(b-a)*(.27+.12*(i % 5))-right(d)*230
                    kind = 'moss' if right(d)[1] > 0 else 'patch'
                    self.place(kind+'_'+str(round(20*slope)), c, self.at(i, c), d, 1., 16)
                    self.count[kind] += 1
        self.count['eaves'] = len(self.backs)
        pots = self.th['p'][self.rows('chimney_pot')]
        stacks = g.STRtree(g.points(pots[:, [0, 2]]))
        for i in self.rows('rooflight'):
            t = self.th[i]
            c = t['p'][[0, 2]]
            j, y = self.below(c, t['p'][1]+240)
            if j is not None:
                t['p'][1] = y+6
                # Align the whole curb with the fall, instead of using the old fixed 38 degrees.
                slope = hypot(*self.grad[j])
                if slope > .1:
                    d = np.array([self.grad[j, 1], -self.grad[j, 0]])/slope
                    # A short rear wing may put its light under the apron of the stack
                    # on the next house. Slide the whole curb along the same course.
                    n = right(d)
                    for dx in (0, 230, -230, 440, -440, 660, -660, 880, -880, 1100, -1100):
                        q = c+d*dx
                        outline = rectangle(q-n*201, d, 226, 235)
                        near = stacks.query(g.Polygon(outline), predicate='dwithin', distance=358)
                        if np.any((pots[near, 1] > y-60) & (pots[near, 1] < y+2800)):
                            continue
                        if dx:
                            if not all(self.same_course(j, p) for p in outline):
                                continue
                            c = q
                            y = self.at(j, c)
                            t['p'] = xyz(c, y+6)
                            self.count['lights moved off stacks'] += 1
                        break
                    t['yaw'] = round(atan2(d[1], d[0])*32768/pi) & 65535
                    key = 'curb_'+str(round(20*slope))
                    self.stock(key, 50)
                    if key == 'curb_15':
                        self.change[self.number['rooflight']] = self.patterns[key]
                    else:
                        t['mesh'] = self.head[4]+list(self.patterns).index(key)
                    self.block(rectangle(c-right(d)*196, d, 193, 196), y-10, y+392*slope+65)
                    self.count['refitted lights'] += 1
        for i in self.rows('dormer'):
            t = self.th[i]
            c, y, d = t['p'][[0, 2]], float(t['p'][1]), axis(t)
            scale = float(t['scale'])/4096
            j, h = self.below(c, y+260)
            if j is not None and h < y-8:
                t['p'][1] = y = h-6
            self.place('cheeks', c, y, d, scale, 52)
            self.block(rectangle(c-right(d)*302*scale, d, 340*scale, 374*scale), y, y+900*scale)
        self.count['cheeks'] = len(self.rows('dormer'))

    def same_course(self, original, point):
        y = self.at(original, point)
        i, surface = self.below(point, y+24, 2)
        return (i is not None and self.mat[i] == self.mat[original] and abs(surface-y) < 7
                and np.linalg.norm(self.grad[i]-self.grad[original]) < .04)

    def chimneys(self):
        # Pair the two triangles of each blue-brick cap by their common diagonal.
        pots = self.rows('chimney_pot')
        centres = self.th['p'][pots].astype(float)
        pot_tree = g.STRtree(g.points(centres[:, [0, 2]]))
        caps = {}
        for y, ids in self.stack.items():
            for i in ids:
                q = self.p[i][:, [0, 2]]
                # The longest edge of the triangle is the diagonal.
                j = np.argmax(((q-q[[1, 2, 0]])**2).sum(1))
                mid = (q[j]+q[(j+1)%3])*.5
                caps[(*mid, y)] = q
        for (x, z, top), q in caps.items():
            c = np.array([x, z])
            a = q-q[[1, 2, 0]]
            l = np.linalg.norm(a, axis=1)
            j = np.argsort(l)[1]
            if not 250 < min(l) < 420:
                continue
            d = a[j]/l[j]
            half = l[j]/2-31
            pots_here = [k for k in pot_tree.query(g.Point(c), predicate='dwithin', distance=half+50)
                         if abs(centres[k, 1]-top) < 5 and abs((centres[k, [0, 2]]-c)@right(d)) < 40]
            if not pots_here:
                continue
            n = min(4, max(1, round((half/S-.05)/.11)))
            self.place(f'head_{n}', c, top, d, 1., 27)
            for k in pots_here:
                self.th['p'][pots[k], 1] = top+13
            j, h = self.below(c, top-8)
            if j is None or top-h > 2600:
                self.count['caps outside roof'] += 1
                continue
            if self.grad[j]@d < 0:
                d = -d
            slope = max(0., float(self.grad[j]@d))
            # Find a break at the crest. Round only the profile, keep the seating height.
            run = (self.hi[j]-h)/max(.1, slope)
            k = min((0, 29, 38, 45), key=lambda x: abs(x/40-slope))
            peak = 0 if run < 90 else (1 if run < half+40 else 2)
            if not k:
                peak = 2
            self.place(f'apron_{n}_{k}_{peak}', c, h, d, 1., 19)
            self.block(rectangle(c, d, half+20, 178), min(h-200, top-300), top+16)
            self.block(rectangle(c, d, max(65, half-79), 62), top+16, top+242)
            self.count['flashed stacks'] += 1

    def decks(self):
        # Join the original earcut triangles, never fill a court with a bounding rectangle.
        inner = {}
        for p in self.walls:
            if p[0, 1] == p[1, 1] and 80 < p[2, 1]-p[0, 1] < 780:
                inner[tuple(sorted((tuple(p[0]), tuple(p[1]))))] = p[2, 1]
            if p[1, 1] == p[2, 1] and 80 < p[0, 1]-p[1, 1] < 780:
                inner[tuple(sorted((tuple(p[1]), tuple(p[2]))))] = p[0, 1]
        old = [(i, self.names[int(t['mesh'])-self.head[3]]) for i, t in enumerate(self.th)
               if t['far'] > 0 and t['mesh'] < self.head[4]]
        roof_names = ('ac_unit', 'vent', 'duct', 'water_tank', 'skylight', 'aerial', 'mast')
        things = [i for i, name in old if name in roof_names or name.startswith('grip_')]
        items = g.STRtree(g.points(self.th['p'][things][:, [0, 2]]))
        for i in self.rows('grip_weathercock_0'):
            self.th['scale'][i] = 1365
        for y, ids in self.flat.items():
            for mat in (MAT['felt'], MAT['copper']):
                take = [i for i in ids if self.mat[i] == mat and self.area[i] > 100]
                if not take:
                    continue
                for poly in g.get_parts(g.union_all(self.polys[take])):
                    if poly.area < .22*S*S or poly.geom_type != 'Polygon':
                        continue
                    p = np.asarray(g.orient_polygons(poly).exterior.coords)
                    edges = p[1:]-p[:-1]
                    j = np.argmax((edges**2).sum(1))
                    d = edges[j]/hypot(*edges[j])
                    centre = np.array(poly.centroid.coords[0])
                    seed = int(centre[0]*3+centre[1]*7)
                    copper = mat == MAT['copper']
                    self.count['sheet copper' if copper else 'felt decks'] += 1
                    tone = (rgb(139, 99, 73), rgb(126, 141, 131), rgb(124, 136, 122))[seed%3] if copper else rgb(217, 214, 204)
                    sheet = []
                    for i in take:
                        if poly.covers(self.polys[i].centroid):
                            self.v['uv'][self.ids[i], 0] = tint565(tone)
                            sheet.append(i)
                    fixtures = []
                    for k in items.query(poly, predicate='covers'):
                        t = self.th[things[k]]
                        if abs(t['p'][1]-y) < 35:
                            fixtures.append(t['p'][[0, 2]].astype(float))
                    parapet = []
                    for a, b in zip(p, p[1:]):
                        v = b-a
                        l = hypot(*v)
                        if l < 140:
                            continue
                        u = v/l
                        n = right(u)
                        h = inner.get(tuple(sorted((xyz(a, y), xyz(b, y)))))
                        if h is not None:
                            self.span('cope', a+n*50, b+n*50, h)
                            self.span('skirt', a, b, y, 17.)
                            parapet.append((l, a, u, h))
                            self.block(rectangle((a+b)/2+n*50, u, l*.5, 60), y-12, h+41)
                        elif copper:
                            self.span('drip', a, b, y, 23)
                    if parapet:
                        l, a, u, high = max(parapet, key=lambda x:x[0])
                        c = a+l*.24*u
                        self.place('scupper', c, y, u, 1., 19)
                        self.count['coped edges'] += len(parapet)
                        self.landing(poly, parapet, y, fixtures)
                        # Fall to the outlet, under the welded laps. Keep the walking plate
                        # within a foot sole of the felt, even on a long run.
                        for i in sheet:
                            lift = np.rint(np.clip((self.p[i][:, [0, 2]]-a)@(-right(u))/240, 0, 3))
                            self.v['p'][self.ids[i], 1] = np.rint((y-self.head[5])/2)+lift
                        self.count['falls'] += 1
                    # Short welded laps end inside the upstand. A raised copper rib has a dark runoff at its toe.
                    n = right(d)
                    width = (p-centre)@n
                    pitch = (0.58 if copper else 1.16)*M
                    offsets = np.arange(width.min()+pitch*.68, width.max()-50, pitch)
                    if len(offsets):
                        line = centre+np.outer(offsets, n)
                        cuts = g.intersection(g.linestrings(np.stack([line-d*50000, line+d*50000], 1)), poly)
                        for cut in g.get_parts(cuts):
                            if cut.geom_type != 'LineString' or cut.length < 230:
                                continue
                            a, b = np.array(cut.coords)[[0, -1]]
                            self.span('seam' if copper else 'lap', a, b, y, 21)
                    if copper:
                        continue
                    if parapet and poly.area > 2*S*S:
                        self.furniture(poly, y, d, seed, fixtures)
        for i, name in old:
            if name not in roof_names:
                continue
            t = self.th[i]
            c, y, d = t['p'][[0, 2]], float(t['p'][1]), axis(t)
            m = self.mesh[t['mesh']]
            j, h = self.below(c, y+64)
            if j is not None and abs(y-h) < 96:
                t['p'][1] = y = h
            if name in ('ac_unit', 'water_tank', 'aerial', 'duct'):
                self.place('foot'+name.split('_')[0], c, y, d, 1., 31)
            if name == 'skylight':
                idx = {int(v) for j in range(2) for v in tris(m, self.ix, j).ravel()}
                ids = np.array(list(idx))+m['base']
                ids = ids[self.v['m'][ids] == MAT['glass']]
                self.v['m'][ids], self.v['uv'][ids] = MAT['port'], (tint565(rgb(213, 173, 108)), 0)
            if name not in ('aerial', 'mast'):
                self.block(rectangle(c, d, *dict(ac_unit=(330,260), vent=(141,141), duct=(960,150),
                                                  skylight=(520,360), water_tank=(420,420))[name]), y, y+2*m['c'][1])

    def landing(self, poly, edges, y, used):
        for l, a, u, high in sorted(edges, key=lambda item:-item[0]):
            if l < 660:
                continue
            n = right(u)
            for f in (.63, .39, .79):
                c = a+u*l*f
                j, h = self.below(c+n*380, y+1590)
                if j is None or self.mat[j] != MAT['felt'] or h-y < 120:
                    continue
                if not poly.covers(g.Polygon(rectangle(c-n*377, u, 236, 335))):
                    continue
                if any(hypot(*(c-n*310-p)) < 620 for p in used):
                    continue
                rise = h+high-2*y
                steps = max(3, round(rise/127))
                self.place('ladder_'+str(steps), c, y, u, 1., 32)
                self.block(rectangle(c-n*400, u, 224, 324), y, y+58)
                self.block(rectangle(c-n*92, u, 141, 74), y, y+steps*127)
                used.append(c-n*342)
                self.count['ladders'] += 1
                return

    def furniture(self, poly, y, d, seed, used):
        rng = np.random.default_rng(seed)
        n = right(d)
        middle = np.asarray(poly.centroid.coords[0])
        pts = np.asarray(poly.exterior.coords)-middle
        long, wide = pts@d, pts@n
        kinds = ['garden', 'rest', 'wash', 'loft']
        if y > 7400:
            kinds = ['lift', 'plant', 'stairs']
        elif poly.area > 32*S*S:
            kinds.extend(('stairs', 'plant'))
        # Occupy a margin, keeping a passage across the deck and leaving the existing finds accessible.
        for j in range(min(4, 1+int(poly.area/(26*S*S)))):
            kind = kinds[(seed+j)%len(kinds)]
            a, b, h = SIZES[kind]
            for trial in range(42):
                if trial == 25:
                    kind = 'garden'
                    a, b, h = SIZES[kind]
                c = middle+d*rng.uniform(long.min(), long.max())+n*rng.uniform(wide.min(), wide.max())
                if min((hypot(*(c-p)) for p in used), default=1e6) < M*(max(a,b)+1.28):
                    continue
                if not poly.contains(g.Polygon(rectangle(c, d, (a+.23)*M, (b+.26)*M))):
                    continue
                if min(wide.max()-c@n+middle@n, c@n-middle@n-wide.min()) > (b+2.45)*M:
                    continue
                q = -d if (c-middle)@n > 0 else d
                self.place(kind, c, y, q, far=65 if h > 2 else 34)
                if kind == 'wash':
                    for s in (-1, 1):
                        self.block(rectangle(c+q*s*1.44*M, q, 76, 90), y, y+h*M)
                else:
                    self.block(rectangle(c, q, a*M, b*M), y, y+h*M)
                used.append(c)
                self.count[kind] += 1
                break


LANDMARKS = set('grand asteria lifeboat_house lighthouse cityhall theatre cinema market brewery waterworks powerstation fish_market ferry_terminal minster station castle football'.split())
SIZES = dict(garden=(1.22, .38, .67), rest=(1., .81, .93), wash=(1.58, .32, 1.85), loft=(.93, .63, 1.74),
             lift=(1.68, 1.29, 2.73), stairs=(1.25, 1.1, 2.48), plant=(1.12, .64, 1.21))


def pattern(k, kind, *args):
    fine = k.fine
    if kind in SIZES:
        return furniture(k, kind)
    if kind == 'ladder':
        h = int(args[0])*127/M
        for x in (-.31, .31):
            k.tube([(x, .08, -.31), (x, h+.56, -.31), (x, h+.69, -.21), (x, h+.69, .15), (x, h+.5, .26), (x, h-.04, .26)], .037, IRON)
            k.box(x-.055, .34, -.32, x+.055, .43, .02, LEAD)
        for y in np.linspace(.34, h+.02, int(args[0])):
            k.tube([(-.325, y, -.31), (.325, y, -.31)], .027, 'steel', 7 if fine else 4)
        for x in (-.38, .38):
            k.box(x-.045, -.02, -1.65, x+.045, .077, -.12, 'wood')
        for z in np.linspace(-1.54, -.28, 9):
            k.box(-.516, .077, z-.06, .516, .135, z+.06, 'planks', 'd')
        return
    if kind.startswith('foot'):
        a, b = dict(footwater=(.92, .87), footac=(.68, .62), footduct=(2.18, .38), footaerial=(.31, .31))[kind]
        k.box(-a, -.03, -b, a, .059, b, LEAD, 'd')
        if kind == 'footwater':
            for turn in range(0, 360, 90):
                with k.at(turn=turn):
                    k.box(-.88, .05, .52, .88, .16, .84, 'planks')
                    k.bars([(-.68, .18, .7)], [(.68, 1.57, .7)], .075, IRON)
        if kind == 'footaerial':
            k.lathe([(.23, .05), (.18, .2), (.08, .41), (.06, .5)], 8, IRON)
            for y in (.32, .51):
                k.lathe([(.04, y), (.11, y+.02), (.1, y+.07)], 8, 'steel')
        if kind == 'footac' and fine:
            k.tube([(.56, .52, -.4), (.9, .52, -.4), (.9, .08, -.4), (1.29, .03, -.6), (1.52, 0., -.76)], .04, TAR)
            k.box(-.54, .45, .601, .54, .55, .625, IRON)
        return
    if kind == 'scupper':
        k.box(-.21, -.01, -.36, .21, .042, .035, IRON, 'd')
        k.box(-.18, .03, -.04, .18, .37, .025, TAR)
        if fine:
            for x in np.arange(-.15, .18, .06):
                k.box(x, .04, -.34, x+.021, .056, -.02, 'steel')
            for i in range(6):
                x = -.19+i*.06
                k.box(x, .005, -.52-.16*(i%3), x+.036, .013, -.2, ('weed', rgb(88, 85, 54)), 'dlr')
        return
    if kind in ('moss', 'patch'):
        with k.at(tilt=np.degrees(np.arctan(int(args[0])/20))):
            k.box(-.38, -.072, -.29, .21, .028, .19, 'slate' if kind == 'patch' else ('weed', rgb(108, 121, 63)))
            if fine:
                for i in range(4):
                    k.box(.14+i*.084, -.036, -.18+i*.055, .25+i*.083, .033, .16-i*.024, ('weed', rgb(93, 102, 60)))
        return
    if kind == 'cheeks':
        for s in (-1, 1):
            with k.at(.76*s):
                k.box(-.028, -.12, -2.72, .028, 1.79, .15, LEAD)
                k.box(-.056, 1.72, -2.62, .056, 1.82, .24, IRON)
        k.box(-.78, -.22, -.21, .78, .21, .159, LEAD)
        k.box(-.85, 1.7, -2.72, .85, 1.76, .19, IRON)
        k.box(-.76, .1, -2.7, .76, 1.73, -2.65, LEAD)
        return
    if kind == 'curb':
        a = np.degrees(np.arctan(int(args[0])/20))
        with k.at(tilt=a):
            k.box(-.51, -.14, -1.28, .51, .102, .06, LEAD)
            k.box(-.414, .1, -1.18, .414, .132, -.045, PANE)
            for x in (-.43, 0., .43):
                k.box(x-.023, .1, -1.24, x+.023, .171, .016, BONE)
            for z in (-1.22, -.04):
                k.box(-.46, .112, z, .46, .18, z+.052, BONE)
        return
    w = int(args[0])
    a = w*.5
    if kind in ('head', 'apron'):
        a, b = (.11*w+.05)*S/M, .15*S/M
        if kind == 'head':
            k.box(-a-.04, -.32, -b-.04, a+.04, -.22, b+.04, 'brick_dark', 'd')
            k.box(-a-.084, -.23, -b-.084, a+.084, -.095, b+.084, 'brick_blue')
            k.box(-a-.06, -.015, -b-.06, a+.06, .045, b+.06, ('concrete', rgb(145, 135, 119)))
            if fine:
                for x in (np.arange(w)-(w-1)/2)*.2*S/M:
                    k.lathe([(.217, .037), (.193, .079), (.123, .108)], 9, ('concrete', rgb(98, 88, 78)), (x, 0, 0))
            return
        slope, crest = int(args[1])/40, int(args[2])
        def level(x):
            peak = (0, a*.78, a+1)[crest]
            return slope*(peak-abs(x-peak))
        steps = max(1, round(a*6)) if slope and fine else 1
        for i in range(steps):
            x, z = -a+i*2*a/steps, -a+(i+1)*2*a/steps
            y = max(level(x), level(z), level((x+z)/2))
            k.box(x-.025, min(level(x), level(z))-.17, -b-.036, z+.025, y+.213, b+.036, LEAD, 'd')
            if fine:
                k.box(x-.03, y+.194, -b-.05, z+.026, y+.233, b+.05, IRON, 'd')
        for s in (-1, 1):
            x = s*(a+.078)
            k.box(x-.105, level(x)-.24, -b-.17, x+.105, level(x)+.24, b+.17, LEAD)
            for u in (-1, 1):
                k.bars([(s*a, level(s*a)+.07, u*b)], [(0, .08, u*b)], .27, LEAD, .127, caps=True)
        if slope:
            k.bars([(a-.08, level(a)+.19, 0)], [(a+.36, level(a+.36)+.04, 0)], .88, IRON, .135, caps=True)
    elif kind == 'roll':
        with k.at(roll=int(args[1])):
            k.box(-a-.025, -.104, -.133, a+.025, .071, .133, ('concrete', rgb(111, 121, 129)), 'd')
            if fine:
                k.box(-a, .06, -.033, a, .11, .033, IRON, 'd')
    elif kind == 'ridge':
        k.tube([(-a, .014, 0), (a, .014, 0)], .185, 'tiles', 9 if fine else 4)
        if fine:
            for x in np.linspace(-a, a-.044, w*2+1):
                k.tube([(x, .014, 0), (x+.044, .014, 0)], .199, 'tiles', 10)
            for x in (-a, a):
                k.lathe([(.119, .03), (.11, .23), (.065, .28), (.01, .35)], 8, 'tiles', (x, 0, 0))
    elif kind == 'eaves':
        k.box(-a, -.105, -.4, a, -.02, .02, BONE, 'ub' if fine else 'ublr')
        if fine:
            k.tube([(-a, -.055, .085), (a, -.055, .085)], .089, IRON, 7)
            for x in np.linspace(-a+.17, a-.17, w+1):
                k.box(x-.025, -.166, -.31, x+.025, -.132, .146, 'steel')
                k.box(x-.023, -.16, .133, x+.023, .005, .169, 'steel')
        else:
            k.box(-a, -.135, .02, a, .028, .17, IRON, 'blr')
    elif kind == 'cope':
        if fine:
            k.box(-a, -.041, -.164, a, .053, .164, 'granite', 'd')
        n = w if fine else 1
        for i in range(n):
            x = -a+i*w/n
            k.box(x, .027 if fine else -.03, -.19, x+w/n-.014, .114, .19, 'sandstone', 'd')
    elif kind == 'skirt':
        k.box(-a, -.014, -.164, a, .04, .02, TAR, 'd')
        k.box(-a, .02, -.045, a, .28, .02, LEAD, 'bd')
        if fine:
            k.box(-a, -.02, -.34, a, .03, -.143, ('gravel', rgb(169, 166, 151)), 'd')
            k.box(-a, -.02, -.35, a, .047, -.33, IRON, 'd')
    elif kind == 'drip':
        k.box(-a, -.095, -.04, a, .035, .034, IRON)
    elif kind == 'seam':
        k.box(-a, -.02, -.011, a, .034, .011, ('metal', rgb(79, 87, 73)), 'd')
        if fine:
            k.box(-a, .03, -.016, a, .043, .016, ('copper', rgb(143, 134, 112)), 'd')
            k.poly([(-a, .006, -.046), (-a, .006, .077), (-.24*a, .006, .02)], ('metal', rgb(97, 77, 56)))
    elif kind == 'lap':
        k.box(-a, -.009, -.03, a, .019, .031, TAR, 'd')
        if fine:
            k.box(-a, .015, -.025, a, .024, .012, ('felt', rgb(175, 168, 158)), 'd')
    else:
        raise ValueError(kind)


def furniture(k, kind):
    from holds_things import find, globe
    a, b, h = SIZES[kind]
    if kind in ('lift', 'stairs'):
        k.box(-a, -.06, -b, a, h-.15, b, 'panel' if kind == 'lift' else 'brick_stock', 'd')
        k.box(-a-.08, h-.17, -b-.08, a+.08, h, b+.08, 'felt')
        k.box(-a-.025, -.02, -b-.025, a+.025, .19, b+.025, LEAD)
        k.box(-.68, 0, b, .65, 2.17, b+.09, BONE)
        k.box(-.58, .04, b+.06, .55, 2.1, b+.13, ('boards', rgb(74, 108, 105)))
        k.box(-.42, 1.39, b+.13, .39, 1.92, b+.15, PANE)
        if k.fine:
            k.box(-.72, 2.16, b, .74, 2.24, b+.35, LEAD)
            k.tube([(.37, 1., b+.13), (.37, 1., b+.23), (.21, 1., b+.23)], .023, 'gilt')
            for x in (-.25, .01, .27):
                k.box(x, 1.36, b+.15, x+.04, 1.96, b+.18, BONE)
            for x in (-.28, .28):
                k.tube([(x, .12, -b), (x, .12, -b-.22), (x, h+.59, -b-.22), (x, h+.59, -b+.22), (x, h, -b+.22)], .041, 'steel')
            for y in np.arange(.26, h+.06, .285):
                k.tube([(-.3, y, -b-.22), (.3, y, -b-.22)], .024, 'steel')
            with k.at(a, 0, 0, turn=90):
                k.box(-.56, .74, 0, .56, 1.67, .055, IRON)
                for y in np.arange(.81, 1.72, .11):
                    k.box(-.53, y, .04, .53, y+.043, .14, LEAD)
        return
    if kind == 'plant':
        k.box(-a, -.04, -b, a, .14, b, 'concrete')
        k.box(-a+.08, .14, -b+.08, a-.08, 1., b-.08, LEAD)
        for x in (-.5, .5):
            k.lathe([(.43, 1.), (.44, 1.19), (.39, 1.21), (.35, 1.04), (0, 1.04)], 14 if k.fine else 7, IRON, (x, 0, 0))
            if k.fine:
                for t in range(0, 180, 30):
                    with k.at(x, 1.18, 0, t):
                        k.box(-.4, 0, -.015, .4, .026, .015, 'steel')
        k.tube([(.43, .77, .48), (.43, .77, .81), (.43, .08, .81), (-.61, .06, .81), (-.61, .01, .81)], .051, TAR)
        return
    if kind == 'wash':
        for x in (-1.44, 1.44):
            k.box(x-.12, -.02, -.21, x+.12, .16, .21, 'concrete')
            k.tube([(x, .12, 0), (x, 1.86, 0)], .04, IRON)
        k.tube([(-1.44, 1.76, 0), (0, 1.68, 0), (1.44, 1.76, 0)], .009, TAR, 4)
        for i, colour in enumerate((rgb(178, 166, 141), rgb(105, 128, 144), rgb(223, 217, 209))):
            x = -.84+i*.82
            for j in range(6 if k.fine else 1):
                w = .66/(6 if k.fine else 1)
                with k.at(x-.33+w*j, 1.68+abs(x-.33+w*j)*.056, 0, tilt=-4-i*4):
                    k.box(0, -.71-.16*i, -.014, w+.004, .034, .017, ('fabric', colour))
            if k.fine:
                for dx in (-.27,.27):
                    k.box(x+dx, 1.64+abs(x+dx)*.056, -.026, x+dx+.03, 1.77+abs(x+dx)*.056, .04, BONE)
        return
    if kind in ('rest', 'loft'):
        for x in (-.61, .61):
            k.box(x-.065, -.02, -.74, x+.065, .074, .74, 'wood')
        n = 9 if k.fine else 1
        for i in range(n):
            z = -.76+1.52*i/n
            k.box(-a, .074, z, a, .136, z+1.52/n-.01, 'planks')
        with k.at(-.22 if kind == 'rest' else 0, .136, 0, scale=1. if kind == 'rest' else 1.32):
            find(k, 'wireless' if kind == 'rest' else 'pigeon_loft', 0 if k.fine else 1)
        return
    for i, x in enumerate((-.78, 0, .78)):
        with k.at(x, 0, 0):
            k.lathe([(.24, 0), (.324, .46), (.36, .47), (.36, .54), (.30, .54)], 12 if k.fine else 6, 'tiles')
            k.lathe([(.3, .51), (0, .52)], 10, 'soil')
            globe(k, 0, .67, 0, .32, ('weed', rgb(104, 142, 65)), 1.+i*.45)
            if k.fine:
                for j in range(5):
                    globe(k, .22*cos(2.4*j), .82+.084*i, .22*sin(2.4*j), .096, ('cloth', rgb(194, 97+i*31, 79)))


def rays(tri, start, end):
    """Nearest intersection in the open segment. Both windings, so a back does not pass as a wall."""
    a = tri[:, 0]
    b, c = tri[:, 1]-a, tri[:, 2]-a
    n = np.cross(b, c)
    result = []
    for o, d in zip(start, end-start):
        den = n@d
        valid = np.abs(den) > 1.e-7
        inv = 1./np.where(valid, den, 1.)
        t = ((a-o)*n).sum(1)*inv
        r = np.cross(a-o, d)
        u, v = (r*c).sum(1)*inv, -(r*b).sum(1)*inv
        hit = valid & (t > 0) & (t < 1) & (u >= -1.e-6) & (v >= -1.e-6) & (u+v <= 1.000001)
        if not hit.any():
            result.append(0)
        else:
            i = np.argmin(np.where(hit, t, 2))
            result.append(1 if den[i] < 0 else -1)
    return np.array(result)


def audit(t):
    # Trace each distinct opening once in its own frame. XY fit and yaw preserve these
    # rays exactly, even where a house is narrower at the back than it is at the street.
    sizes = np.frombuffer(t.sec[b'MODS'], '<f4').reshape(-1, 2)
    misses, backs, panes = (np.zeros(65536, int) for _ in range(3))
    repairs = set()
    for i, (w, h) in enumerate(sizes):
        m = t.mesh[i]
        ix = tris(m, t.ix)+m['base']
        v = t.v[ix[:, 0]]
        tri = t.v['p'][ix].astype(float)*m['scale']
        xy = np.array([(u*w, l*h) for u in (-.481, -.31, -.141, .091, .39, .471) for l in (.014, .22, .46, .72, .974)])
        o, e = np.c_[xy, np.full(len(xy), 2100.)], np.c_[xy, np.full(len(xy), -600.)]
        hits = rays(tri, o, e)
        misses[i], backs[i] = (hits == 0).sum(), (hits == -1).sum()
        panes[i] = np.isin(v['m'], [4, 5]).sum()
        # Visible modules use glass() and the room atlas. Cap only leaks behind the window
        # wall, never an arcade, entrance or the intentional gaps between balusters.
        name = facade.NAMES[i]
        if (misses[i] or backs[i]) and panes[i] and name not in ('arcade', 'lobby', 'lobby_door') and 'door' not in name:
            repairs.add(i)
            liner(t, i, w, h)
    # Tie the reported faults to the plan by the midpoint just inside each frontage.
    f = t.f.copy()
    o, d = f['o'][:, [0, 2]].astype(float), f['along'].astype(float)
    length, height = f['cell'][:, 0]*f['cols'], f['cell'][:, 1]*f['rows']
    mid = o+d*length[:, None]*.5
    n = d[:, [1, 0]]*[1, -1]
    pr = t.pr[:len(t.pr)-int(t.ship[1])]
    plans = np.array([g.Polygon(t.ring[a:a+b]) for a, b, lo, hi in pr])
    tree = g.STRtree(plans)
    owner = np.full(len(f), -1)
    top = f['o'][:, 1]+height
    for step in (18, 280):
        a, b = tree.query(g.points(mid-n*step), predicate='within')
        ok = (owner[a] < 0) & (pr['high'][b] > f['o'][a, 1]-700)
        a, b = a[ok], b[ok]
        order = np.argsort(-np.abs(pr['high'][b]-top[a]))
        owner[a[order]] = b[order]
    heightfield = np.frombuffer(t.sec[b'HGHT'], '<i2').reshape(1025, 1025)
    ground = []
    for factor in (.07, .5, .93):
        x, z = np.clip((o+d*(length*factor)[:, None])/512, 0, 1023.99).T
        a, b = x.astype(int), z.astype(int)
        u, v = x-a, z-b
        ground.append((heightfield[a, b]*(1-u)+heightfield[a+1, b]*u)*(1-v)+(heightfield[a, b+1]*(1-u)+heightfield[a+1, b+1]*u)*v)
    low = np.min(ground, axis=0)
    cells = np.frombuffer(t.sec[b'CELL'], '<u4')
    tab = defaultdict(Counter)
    def group(i):
        return int(owner[i]) if owner[i] >= 0 else 'front '+str(i)
    for key, data in (('empty', misses), ('backs', backs), ('glass', panes), ('lined', np.isin(np.arange(65536), list(repairs)))):
        totals = np.bincount(cells, weights=data[t.grid], minlength=len(f))
        for i in np.flatnonzero(totals):
            tab[group(i)][key] += int(totals[i])
    cols = defaultdict(list)
    for i, a in enumerate(o):
        cols[tuple(np.rint(np.r_[a, a+d[i]*length[i]]))].append(i)
        tab[group(i)]['bays'] += int(f[i]['rows'])*int(f[i]['cols'])
    for col in cols.values():
        col.sort(key=lambda j:f[j]['o'][1])
        i = col[0]
        gap = float(f['o'][i, 1]-low[i])
        if 9 < gap < 550 and t.grid[f['grid'][i]] == 65535 and f['rows'][i] == 1:
            f['o'][i, 1] -= gap+6
            f['cell'][i, 1] += gap+6
            tab[group(i)]['foot mm'] += round(gap*1000/M)
            t.count['extended plinths'] += 1
        for i, j in zip(col, col[1:]):
            gap = float(f['o'][j, 1]-top[i])
            if 8 < gap < 384 and t.grid[f['grid'][i]] == 65535:
                f['cell'][i, 1] += gap/f['rows'][i]
                tab[group(i)]['join mm'] += round(gap*1000/M)
                t.count['wall joins'] += 1
        i = col[-1]
        if owner[i] < 0 or top[i] < pr['high'][owner[i]]-2600:
            continue
        j, roof = t.below(mid[i]-n[i]*86, top[i]+500, 30)
        if j is not None and 9 < roof-top[i] < 240 and abs(t.grad[j]@d[i]) < .14:
            # Lift a terminal cornice only. A gable has a separate end triangle.
            if int(t.grid[f['grid'][i]]) in range(len(sizes)-6, len(sizes)):
                f['cell'][i, 1] += roof-top[i]+4
                tab[group(i)]['head mm'] += round((roof-top[i])*1000/M)
                t.count['extended cornices'] += 1
    t.sec[b'FACD'] = f.tobytes()
    # Roof-mounted parts are checked against the actual surface at their feet, not the
    # coarse PRSM top. A pot bears on a cap, and a tower aerial may bear on the lift house.
    for key in ('ac_unit', 'aerial', 'skylight', 'duct', 'water_tank', 'vent', 'mast', 'rooflight', 'dormer'):
        for i in t.rows(key):
            row = t.th[i]
            c, y = row['p'][[0, 2]], row['p'][1]
            j, h = t.below(c, y+260, 9)
            if j is None or y-h <= .02*M:
                continue
            ids = tree.query(g.Point(c), predicate='within')
            if not len(ids):
                continue
            k = int(ids[np.argmin(abs(pr['high'][ids]-y))])
            if abs(pr['high'][k]-y) <= .02*M and y-h > 260:
                continue
            tab[k]['support mm'] += round((y-h)*1000/M)
            if key != 'rooflight' and y-h < 480:
                row['p'][1] = h
                t.count['reseated'] += 1
    t.buildings = []
    for i, row in tab.items():
        if isinstance(i, str):
            j = int(i.split()[1])
            c, area, h = mid[j], length[j]*height[j], height[j]
        else:
            p = plans[i]
            c, area, h = np.array(p.centroid.coords[0]), p.area, pr['high'][i]-pr['low'][i]
        t.buildings.append([i, *np.round(c/S, 3), round(area/M**2, 2), round(float(h)/M, 2),
                            *[row[k] for k in ('bays', 'empty', 'backs', 'glass', 'lined', 'foot mm', 'join mm', 'head mm', 'support mm')]])
    t.count['frontage groups'] = len(tab)
    t.count['lined bays'] = sum(r['lined'] for r in tab.values())
    t.count['wall samples'] = len(t.grid)*30


def liner(t, i, w, h):
    m = t.mesh[i].copy()
    vs, ts, nv, ni = [], [], 0, 0
    for j in (0, 1):
        ix = tris(t.mesh[i], t.ix, j)
        used, rank = np.unique(ix.ravel(), return_inverse=True)
        v = t.v[m['base']+used]
        q = np.zeros(4, VERTEX)
        q['p'] = np.rint(np.array([[-w/2, 0, -206], [w/2, 0, -206], [w/2, h, -206], [-w/2, h, -206]])/m['scale'])
        q['m'], q['n'], q['ao'] = MAT['rubber'], (0, 0, 127), 172
        ix = np.r_[rank.ravel(), np.array([0, 1, 2, 0, 2, 3])+len(v)].astype('<u4')
        vs.extend((v, q))
        ts.append(ix+nv)
        m['first'][j], m['count'][j] = ni, len(ix)
        nv, ni = nv+len(v)+4, ni+len(ix)
    for key in ('first', 'count'):
        m[key][2] = m[key][1]
    t.change[i] = m, np.concatenate(vs), np.concatenate(ts)


def landmarks(t):
    """Whole models, assembled across their mesh cuts. Test views from both sides of the
    street, the roof opposite, the harbour, the wheel and above. Open halls are candidates
    for inspection, not an instruction to brick them up."""
    t.sights_table = []
    for name in sorted(LANDMARKS):
        pieces = []
        for key, i in t.number.items():
            if not key.startswith(name+'.'):
                continue
            m = t.mesh[i]
            q = t.v['p'][tris(m, t.ix)+m['base']].astype(float)*m['scale']
            for j in t.rows(key):
                r = t.th[j]
                d = axis(r)
                x, z = d
                pieces.append((q[:, ::-1]@np.array([[x, 0, z], [0, 1, 0], [z, 0, -x]]))*(float(r['scale'])/4096)+r['p'])
        if not pieces:
            continue
        tri = np.concatenate(pieces)
        low, high = tri.min((0, 1)), tri.max((0, 1))
        c, radius = (high+low)/2, np.linalg.norm(high-low)
        if name == 'lifeboat_house':
            r = t.one(name+'.0.0')
            c = r['p'].astype(float)+xyz(-right(axis(r))*9*M, 3*M)
            low[1], high[1] = 0, 5.6*M
        a = np.arange(8)*pi/4
        ring = np.stack([np.cos(a), np.zeros(len(a)), np.sin(a)], 1)*radius
        origins, ends = [], []
        for level in (.23, .62):
            centre = c.copy()
            centre[1] = low[1]+level*(high[1]-low[1])
            origins.extend(centre+ring)
            ends.extend(centre-ring)
        for u, v, h in ((368, 84, 3), (329, 80, 40), (c[0]/S+.3, c[2]/S+.2, high[1]/M+52)):
            o = np.array([u*S, h*M, v*S])
            origins.append(o)
            ends.append(c+(c-o)*.6)
        # Restrict triangles to each ray's slab before projection.
        lo, hi = tri.min(1), tri.max(1)
        hits = []
        for o, e in zip(np.array(origins), np.array(ends)):
            inv = 1./np.where(abs(e-o) < 1.e-8, 1.e-8, e-o)
            a, b = (lo-o)*inv, (hi-o)*inv
            visible = np.minimum(a, b).max(1) <= np.maximum(a, b).min(1)
            hits.append(int(rays(tri[visible], o[None], e[None])[0]))
        t.sights_table.append([name, *np.round(c[[0, 2]]/S, 2), *np.round((high-low)/M, 2), len(hits), hits.count(0), hits.count(-1)])
    t.count['sight samples'] = 19*len(t.sights_table)


def duplicates(t):
    # Exact same-plane triangles with the same facing. Preserve the back of a two-sided leaf.
    t.twins = []
    for j, m in enumerate(t.mesh[t.head[4]:]):
        ix = tris(m, t.ix)
        if not len(ix):
            continue
        v = t.v[m['base']+ix[:, 0]]
        which = np.flatnonzero(np.isin(v['m'], [MAT[x] for x in ('tiles', 'slate', 'copper', 'felt', 'brick_stock', 'brick_dark', 'brick_red', 'brick_blue')]))
        if not len(which):
            continue
        p = t.v['p'][m['base']+ix[which]]
        words = np.ascontiguousarray(p).view('V6').reshape(-1, 3)
        sig = np.column_stack([np.sort(words, 1).copy().view('<i2'), v['n'][which]])
        _, first = np.unique(sig, axis=0, return_index=True)
        gone = np.setdiff1d(which, which[first])
        if not len(gone):
            continue
        for i in gone:
            q = t.v['p'][m['base']+ix[i]].astype(float)*2+[(j//16+.5)*32768, t.head[5], (j%16+.5)*32768]
            t.twins.append([*np.round(q.mean(0)/[S, M, S], 3), MATS[v['m'][i]], round(np.linalg.norm(np.cross(q[1]-q[0], q[2]-q[0]))/(2*M*M), 3)])
        keep = np.delete(ix, gone, axis=0).ravel()
        copy = m.copy()
        copy['first'], copy['count'] = 0, len(keep)
        t.change[t.head[4]+len(t.patterns)+j] = copy, t.v[m['base']:][:int(ix.max())+1], keep
    t.count['coincident triangles removed'] = len(t.twins)


def write_csv(folder, name, headings, rows):
    with (folder/name).open('w', newline='', encoding='utf-8') as f:
        w = csv.writer(f, lineterminator='\n')
        w.writerow(headings.split())
        w.writerows(rows)


def refit(old, new, report=None):
    import json
    import os
    import struct
    start = time.monotonic()
    old, new = Path(old), Path(new)
    new.mkdir(exist_ok=True, parents=True)
    src, dst = old/'city.trc', new/'city.trc'
    t = Town(src)
    if any(n.startswith('roof_ridge_') for n in t.names):
        if src.resolve() != dst.resolve():
            addcar.save(str(dst), t.head, t.order, t.sec)
            if (old/'finds.json').exists():
                temp = new/'finds.json.new'
                temp.write_bytes((old/'finds.json').read_bytes())
                os.replace(temp, new/'finds.json')
        print('already fitted')
        return
    size = src.stat().st_size
    texels = 1024
    if (old/'city.tex').exists():
        with (old/'city.tex').open('rb') as f:
            texels = struct.unpack('<4sI', f.read(8))[1]
    t.sights()
    t.planes()
    print(len(t.p), 'roof and stack triangles', flush=True)
    audit(t)
    landmarks(t)
    t.materials(texels)
    print('survey', t.count, flush=True)
    t.pitched()
    t.chimneys()
    print('pitch', len(t.patterns), len(t.add), t.count, flush=True)
    t.decks()
    duplicates(t)
    t.merge()
    t.save(dst)
    if (old/'finds.json').exists():
        data = json.loads((old/'finds.json').read_text(encoding='utf-8-sig'))
        for item in data:
            item['thing'] = int(t.remap[item['thing']])
        temp = new/'finds.json.new'
        temp.write_text(json.dumps(data, indent=2)+'\n', encoding='utf-8', newline='\n')
        os.replace(temp, new/'finds.json')
    growth = dst.stat().st_size-size
    print(len(t.patterns), 'patterns', growth, 'bytes added', round(time.monotonic()-start, 1), 's', flush=True)
    if report:
        folder = Path(report)
        folder.mkdir(exist_ok=True, parents=True)
        write_csv(folder, 'sweep.csv', 'building u v area_m2 height_m cells empty_rays back_hits pane_triangles lined_cells foot_mm join_mm head_mm support_mm', t.buildings)
        write_csv(folder, 'landmarks.csv', 'name u v width_m height_m depth_m rays clear back', t.sights_table)
        write_csv(folder, 'maps.csv', 'surface faces min_mm max_mm new_min_mm new_max_mm', t.report)
        write_csv(folder, 'twins.csv', 'u height_m v material area_m2', t.twins)
        write_csv(folder, 'counts.csv', 'item count', sorted(t.count.items()))
    if growth > 25000000:
        raise ValueError('town growth exceeds 25 MB')


if __name__ == '__main__':
    refit(*sys.argv[1:])
