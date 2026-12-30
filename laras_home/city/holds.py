"""Fit Kingsmere's climbing furniture. run.py holds OLD.trc NEW.trc"""
from collections import Counter, defaultdict
from math import atan2, ceil, cos, hypot, pi, sin
from pathlib import Path
import json
import struct
import sys
import time

import numpy as np
import shapely as g
from shapely.geometry import LineString, Point, Polygon

import addcar
import bodies
import facade
from pack import FACADE, S, THING

LEDGE, PIPE, LADDER, BAR, LINE, AWNING, BEAM, ROPE = range(8)
TOP, HANDS, LOOSE, WET, SOUND, ROUTE = 1, 2, 4, 8, 16, 32
NONE, PROP = 0xffffffff, 1 << 31
HOLD = np.dtype([('a', '<3f4'), ('b', '<3f4'), ('n', '<2f4'), ('kind', '<u2'),
                 ('flags', '<u2'), ('room', '<f4'), ('owner', '<u4'), ('pad', '<u4')])
PRISM = np.dtype([('first', '<u4'), ('count', '<u4'), ('low', '<f4'), ('high', '<f4')])
assert HOLD.itemsize == 48


def right(d):
    return np.array([d[1], -d[0]])


def xyz(p, y):
    return p[0], y, p[1]


def edges(poly):
    p = np.asarray(g.orient_polygons(poly).exterior.coords)
    for a, b in zip(p, p[1:]):
        length = hypot(*(b-a))
        if length > 1:
            yield a, b, (b-a)/length, length


def zones():
    for path in sorted(Path(__file__).resolve().parents[1].joinpath('quests').glob('*.quest')):
        if '.ko.' in path.name:
            continue
        for line in path.read_text(encoding='utf-8-sig').splitlines():
            key, _, val = line.partition('=')
            if key.strip() == 'area':
                x, z, u, v = map(float, val.split()[:4])
                yield g.box((180+x)*S, (1024-v)*S, (180+u)*S, (1024-z)*S)


class Town:
    def __init__(self, head, sec):
        self.head, self.sec = head, sec
        ship = np.frombuffer(sec.get(b'SHIP', bytes(40)), '<u4')
        self.surf = np.frombuffer(sec[b'SURF'], 'u1').reshape(2048, 2048)
        self.height = np.frombuffer(sec[b'HGHT'], '<i2').reshape(1025, 1025)
        ring = np.frombuffer(sec[b'RING'], '<f4').reshape(-1, 2)
        prism = np.frombuffer(sec[b'PRSM'], PRISM)
        self.count = len(prism)-int(ship[1])
        self.houses = np.array([Polygon(ring[i:i+n]) for i, n, low, high in prism[:self.count]])
        self.roofs = g.STRtree(self.houses)
        self.wall = np.frombuffer(sec[b'WALL'], bodies.WALL)
        self.th = np.frombuffer(sec[b'THNG'], THING)
        self.names = sec[b'PNAM'].decode().split('\0')[:-1]
        self.front = np.frombuffer(sec[b'FACD'], FACADE)
        self.grid = np.frombuffer(sec[b'GRID'], '<u2')
        self.rows, self.extra = [], []
        self.faces = defaultdict(list)
        self.preference, self.shops, self.floors, self.eaves = {}, [], [], {}
        self.top = prism['high'][:self.count].astype(float)
        self.poly, self.low, self.high, self.owner = [], [], [], []

        def solid(p, lo, hi, owner=NONE):
            self.poly.append(p)
            self.low.append(lo)
            self.high.append(hi)
            self.owner.append(owner)

        for i, (q, p) in enumerate(zip(prism, self.houses)):
            solid(p if p.is_valid else p.buffer(0), q['low'], q['high'], i)
        self.walls = []
        for i, (a, b, half, lo, hi, mat) in enumerate(self.wall):
            if ship[6] <= i < int(ship[6])+int(ship[7]) or hypot(*(a-b)) < 1:
                continue
            p = LineString([a, b]).buffer(float(half), cap_style='flat')
            self.walls.append((p, float(lo), float(hi), mat, float(half)))
            solid(p, lo, hi)
        body = np.frombuffer(sec[b'BODY'], bodies.BODY)
        self.boxes = {}
        for i, t in enumerate(self.th):
            k = int(t['mesh'])-head[3]
            r, name = body[k], self.names[k]
            if not r['kind'] or t['far'] <= 0 or t['flags'] & 8192:
                continue
            x, y, z = map(float, t['p'])
            a, scale = int(t['yaw'])*pi/32768, int(t['scale'])/4096
            d = np.array([cos(a), sin(a)])
            n = right(d)
            u, v, w = r['mid'].astype(float)*scale
            l, h, b = r['half'].astype(float)*scale
            c = np.array([x, z])+u*d+w*n
            p = Polygon([c+j*l*d+m*b*n for j, m in ((-1, 1), (1, 1), (1, -1), (-1, -1))])
            if name in ('container', 'phone_box', 'skip', 'newsstand', 'shelter', 'ac_unit', 'crate'):
                self.boxes[i] = p, y+v+h, name
            solid(p, y+v-h, y+v+h, PROP+i)
        self.reserved = g.union_all(list(zones()))
        for p in zones():
            solid(p, -1e6, 1e6)
        self.low, self.high, self.owner = map(np.array, (self.low, self.high, self.owner))
        self.tree = g.STRtree(self.poly)
        self.pads = {}

    def ground(self, p):
        x, z = (min(1023.99, max(0, c/512)) for c in p)
        i, j = int(x), int(z)
        u, v = x-i, z-j
        h = self.height
        return ((1-u)*h[i, j]+u*h[i+1, j])*(1-v)+((1-u)*h[i, j+1]+u*h[i+1, j+1])*v

    def dry(self, a, b):
        # Supercover of the segment in SURF, including both sides of a pixel corner.
        lo, hi = np.minimum(a, b)//256, np.maximum(a, b)//256
        x, z = map(int, lo)
        u, v = map(int, hi)
        if min(x, z) < 0 or max(u, v) > 2047:
            return False
        m = self.surf[x:u+1, z:v+1]
        return not ((m & 7 == 6) | (m & 32 != 0)).any()

    def obstacles(self, line, lo, hi, pad, owner=NONE):
        ids = self.tree.query(line, predicate='dwithin', distance=pad)
        ok = (self.high[ids] > lo+.5) & (self.low[ids] < hi-.5)
        if owner != NONE:
            ok &= self.owner[ids] != owner
        return ids[ok]

    def clear(self, a, b, lo, hi, pad=140, owner=NONE):
        return self.dry(a, b) and not len(self.obstacles(LineString([a, b]) if hypot(*(a-b)) else Point(a), lo, hi, pad, owner))

    def put(self, a, b, n, kind, flags, owner, room=0):
        size = ceil(hypot(*(x-y for x, y in zip(a, b)))/4095)
        for i in range(size):
            p, q = (tuple(x+(y-x)*k/size for x, y in zip(a, b)) for k in (i, i+1))
            f = flags & ~TOP if kind in (PIPE, LADDER, ROPE) and i+1 < size else flags
            self.rows.append((p, q, n, kind, f, room, owner, 0))

    def edge(self, a, b, n, y, owner, flags=TOP, kind=LEDGE, depth=0, wall=None):
        length = hypot(*(b-a))
        if length < 440:
            return
        along = (b-a)/length
        line = LineString([a, b])
        blocked, room = [], 65535.
        # Cut a channel for her hanging body and another inside for the pull-up.
        for shift, low, high, pad in ((110, y-900, y+90, 132), (-260, y, y+762, 170)):
            if shift < 0 and not flags & TOP:
                continue
            side = LineString([a+n*shift, b+n*shift])
            for j in self.obstacles(side, low, high, pad, owner):
                if self.poly[j] is wall:
                    continue
                if (j, pad) not in self.pads:
                    self.pads[j, pad] = self.poly[j].buffer(pad+4, quad_segs=4)
                hit = g.get_coordinates(side.intersection(self.pads[j, pad]))
                if len(hit):
                    t = (hit-a) @ along
                    blocked.append((t.min()-20, t.max()+20))
        ids = self.tree.query(line, predicate='dwithin', distance=120)
        above = self.low[ids]
        if (above > y).any():
            room = min(room, float(above[above > y].min()-y))
        start = 0.
        for x, z in sorted(blocked)+[(length, length)]:
            if x-start >= 440:
                p, q = a+along*start, a+along*x
                if self.dry(p, q):
                    self.put(xyz(p, y), xyz(q, y), n, kind, flags, owner, depth if kind else room)
            start = max(start, z)

    def fronts(self, full):
        # All modules use the vertex shader's XY fit. Depth, even on a very narrow front, stays in city units.
        tops = dict(cornice=22, balustrade=20, gutter=130, coping=26, capping=30, deco_top=16, timber_eaves=108)
        sills = dict(sash_1=(500, 330), sash_2=(520, 330), sash_6=(520, 300), sash_arch=(520, 330),
                     house_ground=(560, 420), house_ground_arch=(560, 420), stone_hood=(500, 340),
                     stone_plain=(480, 360), stone_arch=(560, 300), brick_wedge=(480, 360),
                     brick_pair=(960, 360), deco_strip=(760, 420), mill=(760, 320))
        for f in self.front:
            a = f['o'][[0, 2]].astype(float)
            base, d = float(f['o'][1]), f['along'].astype(float)
            n = right(d)
            cols, rows, k = int(f['cols']), int(f['rows']), int(f['grid'])
            w, h = map(float, f['cell'])
            b = a+d*w*cols
            if self.grid[k] == 65535 and rows*cols == 1:
                continue
            mid = (a+b)*.5
            candidates = self.roofs.query(Point(mid-n*16), predicate='within')
            if not len(candidates):
                candidates = self.roofs.query(Point(mid-n*280), predicate='within')
            owner = min(candidates, key=lambda i: abs(self.top[i]-(base+h*rows)), default=NONE)
            owner = int(owner)
            for r in range(rows):
                y = base+h*r
                cells = [facade.NAMES[i] if i != 65535 else '' for i in self.grid[k+r*cols:k+(r+1)*cols]]
                name = cells[0]
                if name in tops:
                    depth = tops[name]
                    self.faces[owner].append((a, b, n, name))
                    self.eaves[owner, tuple(a)] = y+h
                    if name == 'cornice':
                        self.edge(a+n*200, b+n*200, n, y+214, owner, HANDS)
                    level = y+h-(14 if name == 'timber_eaves' else 0)
                    top = owner != NONE and -660 < self.top[owner]-level < 1024
                    self.edge(a+n*depth, b+n*depth, n, level, owner, (TOP if top else HANDS) | (SOUND if name=='gutter' else 0))
                    continue
                for group, depth, rise in [(('brick_wedge', 'stone_blank', 'stone_hood'), 26, 36),
                                          (('shop_door', 'shop_wood', 'shop_plate_door', 'shop_plate'), 166, h-12)]:
                    start = None
                    for j, name in enumerate(cells+['']):
                        if name in group:
                            if start is None:
                                start = j
                        elif start is not None:
                            self.edge(a+n*depth+d*w*start, a+n*depth+d*w*j, n, y+rise, owner, HANDS)
                            start = None
                for j, name in enumerate(cells):
                    if not name:
                        continue
                    width, height, _ = facade.MODULES[name]
                    p = a+d*w*(j+.5)
                    if name in ('service', 'house_pipe', 'mill_blank', 'garage'):
                        self.preference[tuple(a)] = -1
                    if name.startswith('shop_'):
                        self.preference[tuple(a)] = 1
                        if name != 'shop_awning':
                            self.shops.append((p-d*(w/2-100), y+1440, n))
                    if name in sills:
                        ow, level = sills[name]
                        centre, half = p+n*52, d*((ow/2+46)*w/width)
                        self.edge(centre-half, centre+half, n, y+(level-8)*h/height, owner, HANDS)
                    if name in ('panel_balcony', 'bay'):
                        centre, half, level = (p+n*528, d*754, 500) if name == 'panel_balcony' else (p+n*322, d*257.6, height)
                        half = half*w/width
                        self.edge(centre-half, centre+half, n, y+level*h/height, owner, HANDS)
                    if full and name == 'shop_awning':
                        centre, half = p+n*740, d*938*w/width
                        self.edge(centre-half, centre+half, n, y+1196*h/height, owner, WET, AWNING, 700)
                    if full and name in ('house_pipe', 'mill_blank', 'service'):
                        if r and self.grid[k+(r-1)*cols+j] == self.grid[k+r*cols+j]:
                            continue
                        end = r+1
                        while end < rows and self.grid[k+end*cols+j] == self.grid[k+r*cols+j]:
                            end += 1
                        c = p+n*56
                        if self.clear(c, c, y, base+end*h, 175, owner):
                            self.put(xyz(c, y), xyz(c, base+end*h), n, PIPE, SOUND | WET, owner)

    def ledges(self, full=False):
        self.fronts(full)
        self.home = {i for i in self.faces if i != NONE}
        for i, p in enumerate(self.houses):
            # Landmark masses also include invisible stops, door posts and pillars.
            if i not in self.home:
                continue
            if self.top[i]-self.low[i] < 250 or not p.is_valid:
                continue
            for a, b, d, length in edges(p):
                if length < 440 or any(hypot(*(a-u)) < 320 and hypot(*(b-v)) < 320 for u, v, n, name in self.faces[i]):
                    continue
                n = right(d)
                self.edge(a+n*4, b+n*4, n, self.top[i], i)
        for p, lo, hi, mat, half in self.walls:
            if hi-lo >= 250 and mat in (8, 9, 10, 11):
                for a, b, d, length in edges(p):
                    if length > 2*half:
                        n = right(d)
                        self.edge(a+n*4, b+n*4, n, hi, NONE, TOP if half >= 63 else HANDS, wall=p)
        for i, (p, y, name) in self.boxes.items():
            for a, b, d, length in edges(p):
                n = right(d)
                self.edge(a+n*4, b+n*4, n, y, PROP+i, TOP | (0 if name == 'crate' else SOUND))

    def floor(self, a, b, y, z, half, thick=165):
        self.floors.append(struct.pack('<8f4I', *xyz(a, y), *xyz(b, z), half, thick, 1, 0, 0, 0))

    def furnish(self, dst):
        import holds_roofs
        import holds_routes
        import holds_things
        holds_roofs.roof_walks(self)
        print('sloping walks', len(self.floors), 'crests', len(self.crest), 'flat roofs', len(self.flat), flush=True)
        self.marked = set()
        # A bare party edge follows the lowered landing. The old stand is now inside the slope.
        self.rows = [row for row in self.rows if not (row[6] in self.pitched and row[3] == LEDGE and
                     row[4] == TOP and row[0][1] > self.top[row[6]]+20)]
        holds_routes.shows(self)
        holds_routes.starts(self)
        finds = holds_routes.finds(self)

        remap = holds_things.fit(self)
        for f in finds:
            f['thing'] = int(remap[f['thing']])
        Path(dst).with_name('finds.json').write_text(json.dumps(finds, indent=2)+'\n', encoding='utf-8', newline='\n')
        print(len(finds), 'finds', len(self.floors), 'walks')
        ship = np.frombuffer(self.sec.get(b'SHIP', bytes(40)), '<u4')
        cut = len(self.sec[b'PLAT'])-int(ship[0])*48
        self.sec[b'PLAT'] = self.sec[b'PLAT'][:cut]+b''.join(self.floors)+self.sec[b'PLAT'][cut:]
        self.remap = remap

    def exposed(self, rows):
        # Recheck the final float32 segments, including their own house. A concave return
        # can mask a corner even though both the hand and pull-up corridors are clear.
        a, b = rows['a'].astype(float), rows['b'].astype(float)
        p, q = a[:, [0, 2]], b[:, [0, 2]]
        ok = np.ones(len(rows), bool)
        geom = g.linestrings(np.stack((p, q), axis=1))
        vertical = (p == q).all(axis=1)
        geom[vertical] = g.points(p[vertical])
        left, right = self.tree.query(geom, predicate='intersects')
        for k, j in zip(left, right):
            high, low = self.high[j], self.low[j]
            if min(a[k, 1], b[k, 1]) >= high or max(a[k, 1], b[k, 1]) <= low:
                continue
            if vertical[k]:
                ok[k] = False
            else:
                d = q[k]-p[k]
                u = (g.get_coordinates(geom[k].intersection(self.poly[j]))-p[k]) @ d / (d@d)
                y = a[k, 1]+u*(b[k, 1]-a[k, 1])
                if len(y) and y.max() > low and y.min() < high:
                    ok[k] = False
        for k in np.flatnonzero(rows['flags'] & ROUTE):
            if not self.dry(p[k], q[k]):
                ok[k] = False
        print('occluded', Counter(rows['kind'][~ok].tolist()))
        return rows[ok]

    def save(self, dst, order):
        a = self.exposed(np.array(self.rows, HOLD))
        prop = (a['owner'] >= PROP) & (a['owner'] != NONE)
        a['owner'][prop] = self.remap[a['owner'][prop]-PROP]+PROP
        cells = ((a['a']+a['b'])[:, [0, 2]]/8192).astype(int)
        ids = cells[:, 1]*128+cells[:, 0]
        first = np.searchsorted(np.sort(ids), np.arange(129*129)).astype('<u4')
        for tag, arr in [(b'HOLD', a[np.argsort(ids, kind='stable')]), (b'HCEL', first)]:
            if tag not in self.sec:
                order.append((tag, arr.dtype.itemsize))
            self.sec[tag] = arr.tobytes()
            print(tag, len(arr), arr.nbytes, 'bytes')
        addcar.save(dst, self.head, order, self.sec)
        print(Counter(a['kind'].tolist()), Path(dst).stat().st_size, 'bytes')


def refit(src, dst):
    start = time.monotonic()
    head, order, sec = addcar.load(src)
    if b'grip_' in sec[b'PNAM']:
        # Already fitted. Keep original THNG indices and do not double the PLAT runs.
        if b'HOLD' not in sec or b'HCEL' not in sec:
            raise ValueError('incomplete fit, use the original city')
        addcar.save(dst, head, order, sec)
        print('already fitted', len(sec[b'HOLD'])//48, 'rows', len(sec[b'HOLD']), 'bytes')
        return
    t = Town(head, sec)
    t.ledges(True)
    t.furnish(dst)
    t.save(dst, order)
    print(round(time.monotonic()-start, 2), 'seconds')


if __name__ == '__main__':
    refit(*sys.argv[1:])
