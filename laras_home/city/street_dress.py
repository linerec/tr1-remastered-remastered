"""The High Street in metres. East and north on the ground, right and out on each shop front."""
import math
from pathlib import Path
from functools import lru_cache

import numpy as np
import shapely as sh
from shapely.geometry import LineString, Point, Polygon, box

import facade
from kit import M
from mesh import MAT, VERTEX
from pack import CHNK, FACADE, MESH, THING
from traffic import STEP, WAY
from nods import when
from street_things import model

# WHEN reserves bits 22 and 23 for the half hour at each end (city_nods.cpp).
DAY = when((8, 17)) | (3 << 22)
EVENING = when((17, 5)) | (1 << 22)
DEC = when(month=12)

B = 1024/M
ORIGIN = np.array([200., 265.])
EDGE = box(-6*B, -14*B, 9*B, 14*B)
SHOPS = (19243, 19247, 19265, 19275, 19289, 19383, 19387, 19484)


def local(q):
    return (np.asarray(q)-ORIGIN)*B


def frame(a):
    c, s = math.cos(a), math.sin(a)
    return np.array([[c, s], [s, -c]])


def patch(p, a, bounds):
    x, z, r, t = bounds
    return Polygon(np.array([[x, z], [r, z], [r, t], [x, t]])@frame(a)+p)


def mission():
    quest = Path(__file__).parents[1]/'quests'/'highstreet.quest'
    out, path = [], []
    for line in quest.read_text(encoding='utf8').splitlines():
        if line.startswith('['):
            if path:
                out.append(LineString(path) if len(path) > 1 else Point(path[0]))
            path = []
        key, _, value = line.partition('=')
        key = key.strip()
        if key not in ('area', 'way', 'at', 'cast'):
            continue
        v = value.split()
        if key in ('cast', 'at'):
            v = v[1:3] if key == 'cast' else v[:2]
        points = [local((180+float(x), 1024-float(z))) for x, z in zip(v[::2], v[1::2])]
        if key == 'area':
            out.append(box(*points[0], *points[1]))
        elif key == 'way':
            path.extend(points)
        else:
            out.append(Point(points[0]))
    if path:
        out.append(LineString(path) if len(path) > 1 else Point(path[0]))
    return sh.union_all(out).buffer(.5*B+.002)


def walk(sec):
    pts = np.frombuffer(sec[b'WPNT'], STEP)
    xy = local(np.stack((pts['x'], pts['z']), 1)/128.)
    here = np.max(abs(xy), axis=1) < 48
    lines = []
    for way in np.frombuffer(sec[b'WWAY'], WAY):
        i, n = int(way['first']), int(way['count'])
        if n > 1 and here[i:i+n].any():
            lines.append(LineString(xy[i:i+n]))
    return sh.union_all(lines)


def mix(x, shift, m, n):
    x = ((x^(x >> shift))*m)&0xffffffff
    x = ((x^(x >> 13 if shift == 15 else x >> 15))*n)&0xffffffff
    return x^(x >> 16)


def walls(sec):
    grid = np.frombuffer(sec[b'GRID'], '<u2')
    shops, doors, year = [], [], [Point(local(p)).buffer(r) for p, r in
                                 [((200.5, 262.5), .32), ((202.2, 262.8), 1.2), ((202.6, 263.5), 1.2)]]
    for i, f in enumerate(np.frombuffer(sec[b'FACD'], FACADE)):
        o = local(f['o'][[0, 2]].astype(float)/1024)
        if max(abs(o)) > 50:
            continue
        w, h = f['cell'].astype(float)/M
        a = math.atan2(*f['along'][::-1])
        for j, mod in enumerate(grid[f['grid']:][:f['cols']]):
            if mod == 65535:
                continue
            name = facade.NAMES[mod]
            p = o+frame(a)[0]*w*(j+.5)
            if 'door' in name:
                dx = w*(.5-281/2048) if 'shop' in name else 0
                doors.append(patch(p, a, (dx-.65, -.1, dx+.65, 1.24)))
            if 'shop' not in name and i != 19484:
                continue
            seed = int(f['seed'])^(j*2654435)
            sign = mix(seed, 16, 0x7feb352d, 0x846ca68b)%64
            if i in SHOPS:
                shops.append((p, a, w, float(f['o'][1])/M, h, name, sign, seed))
            # year_months.inl, stands. Allow for the slight turn of the board.
            if 'shop' in name and sign in (2, 6, 8, 9, 18, 23, 26, 31, 33, 35, 40, 43, 45, 50, 54, 58, 61, 25, 55, 19, 22) and mix((seed*7+1)&0xffffffff, 15, 2246822519, 3266489917)%5 < 3:
                year.append(Point(p+np.array([560 if seed&4 else -560, 520])@frame(a)/M).buffer(1.17))
    return shops, sh.union_all(doors), year


class Street:
    def __init__(self, head, sec):
        self.shops, doors, year = walls(sec)
        names = sec[b'PNAM'].decode().split('\0')
        old = []
        for t in np.frombuffer(sec[b'THNG'], THING):
            name = names[t['mesh']-head[3]]
            p = local(t['p'][[0, 2]]/1024.)
            if name == 'stall':
                old.append(Point(p).buffer(3.5))
            if max(abs(p)) > 39 or name.startswith('high_'):
                continue
            if name.startswith('lamp_'):
                year.append(Point(p).buffer(1.04))
            elif name == 'railing':
                old.append(patch(p, t['yaw']*(math.tau/65536), (-1.2, -.16, 1.2, .16)))
            elif name in ('bin_street', 'post_box', 'bollard'):
                old.append(Point(p).buffer(.42))
        self.lines = walk(sec)
        self.limits = dict(walk=self.lines.buffer(.804), mission=mission(), doors=doors, year=sh.union_all(year), old=sh.union_all(old))
        self.forbid = sh.union_all(list(self.limits.values()))
        sh.prepare(self.forbid)
        # Sample the very triangles that are drawn. HGHT bridges straight across some kerbs.
        kinds = np.frombuffer(sec[b'MESH'], MESH)
        vertices = np.frombuffer(sec[b'VERT'], VERTEX)
        indices = np.frombuffer(sec[b'INDX'], '<u4')
        floor = []
        for c in np.frombuffer(sec[b'CHNK'], CHNK):
            if max(abs(local(c['c'][[0, 2]]/1024.))) > 78:
                continue
            row = kinds[c['mesh']]
            q = vertices[indices[row['first'][0]:][:row['count'][0]].reshape(-1, 3)+row['base']]
            q = q[np.isin(q['m'][:, 0], [MAT['paving'], MAT['cobbles']]) & (q['n'][:, 0, 1] > 80)]
            data = (q['p'].astype(float)*row['scale']+[c['c'][0]-204800, head[5], c['c'][2]-271360])/M
            floor.extend(data)
        tri = np.array(floor)
        polys = sh.polygons(tri[:, :, [0, 2]])
        take = (sh.area(polys) > .000001)&sh.intersects(polys, EDGE.buffer(2))
        self.tri = tri[take]
        self.index = sh.STRtree(polys[take])
        self.paving = sh.union_all(polys[take]).buffer(.006).buffer(-.006)
        sh.prepare(self.paving)

    def ground(self, p):
        t = self.tri[self.index.nearest(Point(p))]
        n = np.cross(t[1]-t[0], t[2]-t[0])
        rise = -n[[0, 2]]/n[1]
        return t[0, 1]+rise@(p-t[0, [0, 2]]), rise


@lru_cache(None)
def sample(name, seed):
    k = model(name, 0, seed)
    p = k.arrays()[0]/M
    return k, np.concatenate((p.min(0), p.max(0)))


def footprint(name, seed):
    # Check what projects into a walker's space. The crown starts over 2.2 m up.
    k, bounds = sample(name, seed)
    if name not in ('tree', 'finger'):
        return bounds
    p = k.arrays()[0]/M
    p = p[p[:, 1] < 2.2]
    return np.r_[p.min(0), p.max(0)]


class Plan(Street):
    def __init__(self, head, sec):
        super().__init__(head, sec)
        self.rows = []
        self.used = []
        self.refused = []

    def put(self, name, p, a, seed=0, time=0, y=None):
        bounds = footprint(name, seed)
        lo, b, back, hi, top, front = bounds
        a = round(a/math.tau*65536)*math.tau/65536
        area = patch(p, a, (lo-.004, back-.004, hi+.004, front+.004))
        if not EDGE.covers(Point(p)):
            return False
        slope = (0., 0.)
        if y is not None and y+b < self.ground(p)[0]+2.22:
            # Low fittings by a jamb can enter the clear rectangle of the next door.
            if self.forbid.intersects(area):
                return False
            if name == 'downpipe':
                self.used.append((area, time))
        if y is None:
            if self.forbid.intersects(area) or not self.paving.covers(area) or any(q.intersects(area) and {time, t} != {DAY, EVENING} for q, t in self.used):
                return False
            y, rise = self.ground(p)
            slope = tuple(np.round(frame(a)@rise, 2))
            self.used.append((area.buffer(.025), time))
        self.rows.append((name, seed, slope, p, a, y, time))
        return True

    def shop(self, i, name, x, seed=0, time=0, turn=0):
        p, a, w, *_ = self.shops[i]
        l, b, z, r, t, f = footprint(name, seed)
        angle = math.radians(turn)
        for move in [0]+[i*j*.055 for i in range(1, 66) for j in (1, -1)]:
            if x+move+l < -w/2 or x+move+r > w/2:
                continue
            d = .125-z+max(abs(l), abs(r))*abs(math.sin(angle))
            if d+f+max(abs(l), abs(r))*abs(math.sin(angle)) > .899:
                continue
            if self.put(name, p+np.array([x+move, d])@frame(a), a+angle, seed, time):
                return True
        self.refused.append((i, name))
        return False

    def wall(self, i, name, x, y, d=0, seed=0, time=0):
        p, a, w, base, *_ = self.shops[i]
        self.put(name, p+np.array([x, d])@frame(a), a, seed, time, base+y)

    def kerb(self, side, name, north, seed=0, time=0, reach=2.2):
        l, b, z, r, t, f = footprint(name, seed)
        def edge(v):
            line = LineString([(5, v), (5+side*19, v)])
            pts = sh.get_coordinates(line.intersection(self.paving))
            return min(pts, key=lambda q:abs(q[0]-5)) if len(pts) else None
        for move in [0]+[i*j*.15 for i in range(1, int(reach/.15)+1) for j in (1, -1)]:
            v = north+move
            p, q, c = edge(v-.34), edge(v+.34), edge(v)
            if any(x is None for x in (p, q, c)) or abs(p[0]-q[0]) > .65:
                continue
            a = math.atan2(side*(q[1]-p[1]), side*(q[0]-p[0]))
            for extra in (.14, .23, .36):
                if self.put(name, c+frame(a)[1]*(extra-z), a, seed, time):
                    return True
        self.refused.append((north, name))
        return False

    def dress(self):
        for i, (p, a, w, h, r, m, sign, seed) in enumerate(self.shops[:14]):
            x = w/2-.09
            if i in (0, 2, 4, 6, 8, 10, 12, 13):
                foot = p+np.array([-x, .212])@frame(a)
                self.wall(i, 'downpipe', -x, self.ground(foot)[0]-h, .102)
                if i in (0, 6, 12):
                    self.wall(i, 'hydrant', -x, .48, .274)
            if 'door' in m:
                self.wall(i, 'wreath', w*.362, 1.57, -.741, time=DEC)
                self.wall(i, 'bell', w*.362-.38, 1.33, -.761)
                self.wall(i, 'lamp', x, 2.73, .132, i%3)
                self.wall(i, 'letterbox', w*.362, .32, -.761)
            if i in (0, 3, 5, 9, 11, 13):
                self.wall(i, 'basket', -x, 2.28, .105, seed=i%4)
            if i in (0, 2, 4, 5, 6, 8, 9, 10, 12, 13):
                self.wall(i, 'window_box', 0, r+.57, .02, seed=i%5)
            if i in (0, 3, 7, 12):
                self.wall(i, 'alarm', x, r+.63, .045)
                self.wall(i, 'cable', -x+.17, r+.62)
            if i in (1, 5, 11):
                self.wall(i, 'dish', -x, r+2.33, .06)
            if i in (0, 10, 13):
                self.wall(i, 'street_plate', -.67, r+.13, .16)
            if i in (4, 5, 8, 9):
                self.wall(i, 'vent', -.7, .37, .025)
            if i in (1, 6, 11):
                self.wall(i, 'post_slot', -x, 1, .135)
            if i in (3, 8, 10):
                self.wall(i, 'meter_box', x-.15, r+.27, .09)
        self.trade()
        self.street()
        for i, n, x, s in [(0, 'bay', -1.2, 2), (1, 'bouquet', -.7, 3), (1, 'roses', -.2, 0), (3, 'bouquet', .1, 2),
                        (4, 'bay', -.6, 0), (5, 'roses', 1, 2), (6, 'roses', -.86, 3), (7, 'bouquet', -.35, 4),
                        (8, 'bay', .7, 2), (9, 'roses', -.43, 1), (10, 'bay', .7, 3), (11, 'ash', -.8, 0), (13, 'roses', -1, 0)]:
            self.shop(i, n, x, s, DAY if n == 'bouquet' else 0)
        for side, name, v in [(-1, 'seat', 12.5), (-1, 'planter', 15.2), (-1, 'bin', 19), (-1, 'meter', 21),
                            (-1, 'seat', 24), (-1, 'planter', 26.6), (-1, 'stand', 28),
                            (1, 'fountain', 18), (1, 'seat', 20), (1, 'meter', 22), (1, 'planter', 31), (-1, 'grit', -13)]:
            self.kerb(side, name, v, int(v)%4 if name in ('planter', 'meter') else 0)
        for name, v in [('notice', -11), ('pillar', 30), ('news', 17), ('notice', 26)]:
            for side in (-1, 1):
                if self.kerb(side, name, v, reach=5):
                    if name == 'news':
                        _, _, _, p, a, y, _ = self.rows[-1]
                        for month in range(1, 13):
                            self.put('headline', p+frame(a)[1]*.167, a, month*2, when((12, 20), month), y+.2)
                    break
        self.shop(13, 'ash', .46)
        self.shop(12, 'butts', 1.15, 0, EVENING)
        self.scraps()
        print('Omitted:', sorted(set(n for i, n in self.refused)-set(t[0] for t in self.rows)), flush=True)
        return self.rows

    def trade(self):
        for i, n, colour in [(0, 'key', 1), (3, 'fish', 0), (4, 'note', 4), (6, 'clock', 1), (8, 'scissors', 0), (10, 'pretzel', 2), (12, 'fish', 4)]:
            w = self.shops[i][2]
            self.wall(i, n, w/2-.15, 3.17, .13, colour)
        for i, n in [(0, 13), (3, 6), (4, 7), (5, 14), (6, 1), (8, 2), (11, 12), (12, 11)]:
            w = self.shops[i][2]
            self.wall(i, 'plaque', -.5*w+.263, 1.38, .176, n)
        for i, n in [(0, 23), (3, 21), (4, 17), (6, 20), (8, 24), (9, 19), (10, 14), (11, 16), (12, 15), (13, 14)]:
            self.shop(i, 'chalk', -.65, n, DAY, 4 if i%2 else -6)
        # The chart shop sells used books. Next door they have been painting a shutter.
        self.shop(5, 'bouquet', -.72, 2, DAY)
        self.shop(8, 'bouquet', .47, 3, DAY)
        self.shop(5, 'wicker', .12, 0, DAY)
        for i, items in enumerate([
            'cards books bargain', 'ladder paint bucket broom gas dustbin mop', '',
            'rope floats anchor scuttle', 'singles parcel27', 'barrow carton29',
            'umbrellas parcel15 bowl', 'fruit milk cheese wicker', 'carton25 tree_sale tree_sale',
            'books bargain', 'bread chair table wicker', 'carton17', 'table chair', 'bread fruit']):
            for j, label in enumerate(items.split()):
                name = label.rstrip('0123456789')
                seed = int(label[len(name):] or 0)
                t = DAY
                if name == 'umbrellas':
                    t |= when(wet=True)
                if name == 'tree_sale':
                    t |= DEC
                x = [-1.21, .35, 1.23, -.32, 1.61, -1.44, .92][j]
                self.shop(i, name, x, seed, t)
        for i, name, x in [(10, 'stack', -.5), (12, 'barrel', 1.21), (13, 'empties', -.94), (13, 'bags', -.18), (7, 'crate', .3), (10, 'carton', -1.4)]:
            self.shop(i, name, x, 10 if name == 'carton' else 0, EVENING)

    def street(self):
        # A second set of stalls in the bays of the arcade opposite.
        for i, items in [(16, 'rail pram scooter'), (17, 'fruit bouquet roses bouquet'), (18, 'table chair chair bay'), (19, 'gas dustbin mop scuttle')]:
            for j, name in enumerate(items.split()):
                self.shop(i, name, -1.28+j*.879, j, DAY)
        for i in (16, 17, 18, 19):
            self.wall(i, 'lamp', -1.98, 2.71, .09, i%3)
            self.wall(i, 'window_box', 0, 4.71, .04, i%5)
        for i, name in [(17, 'bags'), (18, 'barrel'), (18, 'empties'), (19, 'trolley')]:
            self.shop(i, name, .7 if name == 'barrel' else -.5, 0, EVENING)
        for i in (0, 4, 7, 12):
            self.wall(i, 'flag', -.63, 5.85, .03)
        self.wall(10, 'football', -.75, 3.067, .744)
        for i in (10, 2):
            self.wall(i, 'crank', -1.81, self.shops[i][4]*1456/1792, .059)
        for i, j, kind, high in [(2, 12, 'pennants', 7.25), (3, 11, 'wire', 7.47), (4, 10, 'pennants', 7.35),
                              (6, 18, 'pennants', 7.25), (8, 16, 'wire', 7.55)]:
            p, q = self.shops[i][0], self.shops[j][0]
            dx, dz = q-p
            self.put(kind, p, math.atan2(dz, dx), round(math.hypot(dx, dz)*100)+10, 0, high)
        self.wall(5, 'washing', -1.5, 5.69, .32, 302, when((8, 18), dry=True))
        for side, name, v in [(-1, 'tree', 14.66), (1, 'tree', 19.36), (-1, 'finger', 21.6), (-1, 'bicycle', 29),
                            (-1, 'stripped', 31), (-1, 'trough', 26.5), (1, 'bicycle', 26.5),
                            (1, 'trolley', 30), (-1, 'cone', -12.3), (1, 'grit', -29)]:
            if self.kerb(side, name, v, 2 if side > 0 and name in ('tree', 'bicycle') else 0, DAY if name in ('cone', 'trolley') else 0, 3.6):
                if name == 'tree':
                    _, _, _, p, a, y, _ = self.rows[-1]
                    self.put('net', p, a, 0, DEC, y)
        # Along the railings by the post office. A pair of municipal green kiosks.
        for x in (-12.93, -11.71):
            if not any(self.put('phone', np.array([x, z]), math.pi) for z in (-4.92, -4.72, -4.49, -4.25, -4.09)):
                self.kerb(-1, 'phone', 12, reach=5)
        self.kerb(1, 'stand', 29.25)
        self.kerb(-1, 'stand', 30.21)
        self.kerb(-1, 'bay', 12.62, reach=1.7)
        for v in (-11.71, -10.33, -8.95, -7.57, -6.19, -4.81):
            self.kerb(-1, 'bollard', v, reach=.48)
        for v in (-31, -28, -25):
            self.kerb(1, 'bollard', v, reach=.68)

    def scraps(self):
        for i in (0, 1, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 16, 17, 18, 19):
            p, a, w, h, r, mod, *_ = self.shops[i]
            for name, x in [('leaves', -w/2+.42), ('wrapper', 1.11), ('paper', -.36)]:
                if name == 'wrapper' and i%2:
                    continue
                if name == 'paper' and i%3:
                    continue
                self.shop(i, name, x, i%5, when(month=10) if name == 'leaves' else when((9, 20)))
            if 'shop_' in mod and 'door' not in mod and i in (0, 1, 3, 12):
                self.wall(i, 'cup', .27, 199*r/1792, .046, time=when((9, 17)))
        for side in (-1, 1):
            for i, v in enumerate((-31, -28, -22, -13, -9, -7, 11, 13, 15, 19, 21, 23, 25, 28, 32)):
                self.kerb(side, ('drain', 'coal_hole', 'leaves', 'grating', 'wrapper')[i%5], v, i%3, reach=1.4)
        for i, x in [(12, 1.3), (11, -1.3), (13, .4), (0, -.7), (1, .2), (17, 1.3)]:
            self.shop(i, 'butts', x, 0, EVENING)
        for i, x in [(0, .7), (7, .22), (10, .38), (17, 1.)]:
            self.shop(i, 'flat_box', x, 0, EVENING)
        for p in [(-9.24, 1.12), (-11.44, 1.56), (-12.44, -8.44)]:
            if self.put('hopscotch', np.array(p), math.pi/2, 0, when((7, 20), dry=True)):
                break
