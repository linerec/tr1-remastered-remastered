"""Where Kingsmere sounds like what. Sections for the city file, read by src/city_sound.cpp:

SNDH  eight numbers: version, side of the beds' grid, kinds of beds, side of the grid of places, points, 0, 0, 0
SNDN  names, a zero after each: the beds in the order of their layers, then the kinds of points
SNDB  the beds: for each kind a grid [u][v] of how loud, 0..255
SNDE  the shape of every place, four bytes on a grid [u][v]: how far one sees along the ground (1/4 metre), how much of the sky
      is houses, how hard everything round is, and what it is: 1 cobbles underfoot, 2 beach, 4 water beside it, 8 a square
SNDP  points: x y z, kind, flags, gain, reach in blocks (0: as the sound's own), seed, and where a moving one goes next

What a point does and when is city_sound.cpp's business (its table HABITS has a line for every kind here).

    python -B -I run.py soundmap IN.trc OUT.trc [edge=EDGE.npy] [picture=FILE.png]      adds or renews the sections
kingsmere.py calls add(path, city) when the rest is written.
"""
import math
import struct
import sys
import time
from random import Random

import numpy as np
import shapely
from scipy.ndimage import distance_transform_edt, gaussian_filter, map_coordinates
from shapely.geometry import LineString, Point, Polygon, box
from shapely.ops import nearest_points, unary_union

import growth
import landmarks
from growth import SIZE, polygons, smooth

S = 1024.
K = 434/1024.                                       # blocks in a metre
FINE, BED, ROOM = 512, 128, 256                     # cells of the working grid, of the beds, of the places
BEDS = ('bed_wash', 'bed_market', 'bed_shops', 'bed_homes', 'bed_lanes', 'bed_wharf', 'bed_works', 'bed_leaves', 'bed_sea', 'bed_river', 'bed_port', 'bed_station',
        'bed_crowd')
HEAD = np.dtype('<u4')
POINT = np.dtype([('p', '<f4', 3), ('kind', '<u2'), ('flags', '<u2'), ('gain', '<f4'), ('reach', '<f4'), ('seed', '<u4'), ('to', '<f4', 3), ('pad', '<u4', 2)])
assert POINT.itemsize == 48
COBBLED, BEACH, WET, SQUARE = 1, 2, 4, 8
FAR = 1                                             # flag: heard all over the town, never forgotten

# Where the great things stand (landmarks.py): u, v, the way their x runs.
MINSTER, HALL, STATION, POWER = landmarks.MINSTER, (275., 272., -12.), landmarks.tracks.STATION, (37., 277., 9.)
SIGHTS = dict(football=(25.8, 183.), brewery=(125., 198.), fish=(340.6, 150.), pier=(337.4, 87.5), wheel=(329.4, 74.6), arcades=(331.4, 92.4), ferry=(414., 278.5),
              lighthouse=(407.4, 182.), container_ship=(410., 336.), tug=(352., 240.5), coaster=(331., 199.), old_dock=(338.6, 253.2), radio=(471., 330.),
              gasholder=(358., 351.), lock=(464., 333.), dredger=(382., 229.))
BUOYS = ((492, 346), (505, 330), (436, 224), (470, 252), (380, 250), (452, 96), (404, 216))
RAIL = landmarks.railway.ROUTE[1:-1]                # from the tunnel to the buffers


# ------------------------------------------------------------------------------------------------- the city file
class File:
    def __init__(self, path):
        self.raw = open(path, 'rb').read()
        assert self.raw[:8] == b'TRCITY01', path
        self.head = struct.unpack_from('<6I', self.raw, 8)
        self.rows = [struct.unpack_from('<4sIQQ', self.raw, 32+24*i) for i in range(self.head[0])]

    def get(self, tag, kind):
        for t, stride, at, size in self.rows:
            if t == tag:
                return np.frombuffer(self.raw, kind, size//np.dtype(kind).itemsize, at)
        return np.zeros(0, kind)

    def names(self, tag):
        return [n.decode() for n in self.get(tag, 'u1').tobytes().split(b'\0')[:-1]]

    def write(self, path, more):
        """The same file with these sections at its end, instead of older ones of the same name."""
        new = {t for t, _ in more}
        keep = [(t, stride, self.raw[at:at+size]) for t, stride, at, size in self.rows if t not in new]
        keep += [(t, a.dtype.itemsize, a.tobytes()) for t, a in more]
        pos, table, body = 32+24*len(keep), b'', []
        for tag, stride, data in keep:
            pos = (pos+15) & ~15
            table += struct.pack('<4sIQQ', tag, stride, pos, len(data))
            body.append((pos, data))
            pos += len(data)
        with open(path, 'wb') as f:
            f.write(self.raw[:8]+struct.pack('<I', len(keep))+self.raw[12:32]+table)
            for p, data in body:
                f.write(b'\0'*(p-f.tell()))
                f.write(data)
        return pos


# ------------------------------------------------------------------------------------------------- fields
def paint(shapes, n=FINE):
    """Shapes with a value each on the working grid [u, v]."""
    from PIL import Image, ImageDraw
    k = n/SIZE
    im = Image.new('F', (n, n), 0.)
    d = ImageDraw.Draw(im)
    for g, v in shapes:
        for p in polygons(g):
            d.polygon([(x*k, y*k) for x, y in p.exterior.coords], fill=float(v))
    return np.asarray(im).T.copy()


def near(mask, fade):
    """1 on the mask, dying away from it over so many blocks."""
    return np.exp(-distance_transform_edt(mask <= 0)*(SIZE/len(mask))/fade)


def shrink(a, n):
    k = len(a)//n
    return a.reshape(n, k, n, k).mean((1, 3))


class Map:
    def __init__(self, c, file):
        self.c, self.f = c, file
        self.r = Random(1997)
        self.high = file.get(b'HGHT', '<i2').reshape(SIZE*2+1, -1)
        self.surf = file.get(b'SURF', 'u1').reshape(SIZE*4, -1)
        self.points = []
        self.kinds = []
        self.wet = unary_union(list(c.wet.values()))
        self.sight = {**SIGHTS, **{n: (f.u, f.v) for n, f in getattr(c, 'spots', {}).items()}}
        self.built = self.surf & 16 > 0
        names = file.names(b'PNAM')
        thing = np.dtype([('p', '<f4', 3), ('yaw', '<u2'), ('scale', '<u2'), ('mesh', '<u2'), ('flags', '<u2'), ('tint', '<u4'), ('seed', '<u4'), ('far', '<f4')])
        t = file.get(b'THNG', thing)
        self.where = {}
        for i in np.unique(t['mesh']):
            k = int(i)-file.head[3]
            if 0 <= k < len(names):
                self.where[names[k]] = t['p'][t['mesh'] == i]
        self.fronts = {}

    def lie(self, u, v):
        return float(map_coordinates(self.high.astype(float), [[u*2], [v*2]], order=1, mode='nearest')[0])

    def point(self, kind, u, v, up, gain=1., reach=0., flags=0, seed=None, to=(0, 0, 0), y=None):
        """up: metres over the ground there, or over the quays if y is given as 0."""
        if kind not in self.kinds:
            self.kinds.append(kind)
        p = np.zeros((), POINT)
        base = self.lie(u, v) if y is None else y
        p['p'], p['kind'], p['flags'], p['gain'], p['reach'] = (u*S, base+up*434, v*S), self.kinds.index(kind), flags, gain, reach
        p['seed'], p['to'] = self.r.getrandbits(32) if seed is None else seed, to
        self.points.append(p)

    def is_built(self, u, v):
        a, b = int(u*4), int(v*4)
        return 0 <= a < SIZE*4 and 0 <= b < SIZE*4 and bool(self.built[a, b])

    # --------------------------------------------------------------------------------------------- fields
    def zones(self):
        names = sorted({b.zone for b in self.c.blocks})
        a = paint([(b.shape, names.index(b.zone)+1) for b in self.c.blocks])
        i = distance_transform_edt(a == 0, return_distances=False, return_indices=True)
        a = a[tuple(i)]                             # streets belong to the houses beside them
        if 'old' in names:                          # whoever built there later: inside the wall it is the old town
            a = np.where(paint([(Polygon(self.c.wall.coords), 1)]) > 0, names.index('old')+1, a)
        land = paint([(p, 1) for p in polygons(self.wet)]) == 0
        self.zone = {n: (a == k+1) & land for k, n in enumerate(names)}
        self.zone_id, self.zone_names = np.rint(a).astype(int)-1, names
        self.land = land

    def zone_at(self, u, v):
        return self.zone_names[self.zone_id[min(max(int(u), 0), 511), min(max(int(v), 0), 511)]]

    def of(self, *names):
        z = np.zeros((FINE, FINE), bool)
        for n in names:
            z |= self.zone.get(n, False)
        return z.astype(float)

    def beds(self):
        c = self.c
        out = {}
        weight = {'dual': 3., 'avenue': 1.7, 'bridge': 1.5, 'road': 1., 'old': .5, 'quay': .7, 'estate': .12}
        g = np.zeros((FINE, FINE))
        for s in c.streets:
            if s.deck and s.kind in weight:
                n = max(2, int(s.line.length))
                for t in np.linspace(0, s.line.length, n):
                    p = s.line.interpolate(t)
                    if 0 <= p.x < SIZE and 0 <= p.y < SIZE:
                        g[int(p.x), int(p.y)] += weight[s.kind]*s.line.length/n
        wash = sum(gaussian_filter(g, q)*q*q*w for q, w in ((3, 1.), (9, .55), (28, .35), (70, .22)))
        out['bed_wash'] = np.clip(wash/np.percentile(wash, 97), .10, 1)
        market = [(g, 1) for g, kind, _ in c.places if kind == 'market']
        out['bed_market'] = near(paint(market), 7.5)
        main = [s for s in c.streets if s.name in ('High Street', 'Cheap Street', 'Kingsway', 'Victoria Street', 'Station Parade', 'Mercer Road', 'Dock Road', 'North Road')]
        rank = {'High Street': 1., 'Cheap Street': 1., 'Kingsway': .8, 'Victoria Street': .8, 'Station Parade': .8}
        inner = gaussian_filter(np.maximum(self.of('old', 'borough', 'city', 'station'), .25*self.of('village', 'georgian', 'terrace')), 6)
        shops = np.zeros((FINE, FINE))
        for s in main:
            shops = np.maximum(shops, near(paint([(s.line.buffer(s.width/2), 1)]), 5.)*rank.get(s.name, .45))
        out['bed_shops'] = shops*np.clip(inner*1.4, 0, 1)
        out['bed_homes'] = gaussian_filter(self.of('terrace', 'georgian', 'suburb', 'estate', 'village'), 3)
        lanes = paint([(s.line.buffer(s.width/2+.4), 1) for s in c.streets if s.kind in ('lane', 'mews') or s.kind == 'old' and s.width < 6.5])
        out['bed_lanes'] = np.maximum(near(lanes, 2.6), .35*gaussian_filter(self.of('old', 'village'), 3))
        u, v = np.meshgrid(np.arange(FINE)+.5, np.arange(FINE)+.5, indexing='ij')
        docks = paint([(c.wet['docks'], 1)])
        river = paint([(c.wet['river'], 1)])
        sea = paint([(c.wet['sea'], 1)])
        low = river*(u > 255)*(u < 352)
        out['bed_wharf'] = np.maximum(near(np.maximum(docks, low), 7.), near(sea*(v > 128)*(v < 300), 7.))
        out['bed_river'] = near(river*(u < 330), 6.)
        out['bed_works'] = np.maximum(gaussian_filter(self.of('works'), 5)*.9, near(paint([(Point(self.sight['brewery']).buffer(6), 1)]), 9.))
        trees = np.zeros((FINE, FINE))
        for n, p in self.where.items():
            if n.startswith('tree'):
                np.add.at(trees, (np.clip(p[:, 0]/S, 0, 511).astype(int), np.clip(p[:, 2]/S, 0, 511).astype(int)), 1.)
        t = gaussian_filter(trees, 3.)
        out['bed_leaves'] = np.clip(t/max(np.percentile(t, 98.5), 1e-6), 0, 1)
        beach = sea*(v < 132)
        far = distance_transform_edt(beach == 0)
        out['bed_sea'] = np.maximum(1/(1+(far/20.)**1.35), .42/(1+(distance_transform_edt(sea == 0)/16.)**1.4))
        out['bed_port'] = gaussian_filter(np.maximum(self.of('port'), .45*self.of('docklands')), 12)
        out['bed_port'] /= max(out['bed_port'].max(), 1e-6)
        out['bed_station'] = near(paint([(g, 1) for g, what, _ in c.sites if what == 'station']), 7.)
        crowd = np.zeros((FINE, FINE))
        for q in self.points:
            n = self.kinds[q['kind']]
            if n in ('pub', 'chip'):
                np.add.at(crowd, (int(q['p'][0]/S), int(q['p'][2]/S)), 1. if n == 'pub' else .7)
        crowd = gaussian_filter(crowd, 7.)
        out['bed_crowd'] = np.clip(crowd/max(np.percentile(crowd, 99.2), 1e-9), 0, 1)
        self.bed = {n: np.clip(shrink(out[n], BED), 0, 1) for n in BEDS}

    def places(self):
        """What a clap of the hands would find there."""
        k = 4
        n = SIZE*k
        wall = self.built
        g = (np.arange(ROOM)+.5)*n/ROOM
        a, b = np.meshgrid(g, g, indexing='ij')
        # Out of a house to the next free spot, or a cell in a wall would know nothing.
        i = distance_transform_edt(wall, return_distances=False, return_indices=True)
        a, b = i[0][a.astype(int), b.astype(int)].astype(float), i[1][a.astype(int), b.astype(int)].astype(float)
        total, blocked = np.zeros((ROOM, ROOM)), np.zeros((ROOM, ROOM))
        rays = 16
        reach = int(60*K*k)                         # sixty metres
        for q in range(rays):
            t = math.tau*q/rays
            hit = np.full((ROOM, ROOM), float(reach))
            for s in range(1, reach, 1):
                x, y = (a+math.cos(t)*s).astype(int), (b+math.sin(t)*s).astype(int)
                inside = (x >= 0) & (y >= 0) & (x < n) & (y < n)
                on = np.zeros((ROOM, ROOM), bool)
                on[inside] = wall[x[inside], y[inside]]
                hit = np.where((hit == reach) & on, s, hit)
            total += 1/(hit+1.)
            blocked += hit < reach
        free = rays/total/k/K                       # the harmonic mean: near walls count most
        sky = self.f.get(b'SKYV', 'u1')
        m = SIZE//2
        if len(sky) == 8*m*m:
            up = sky.reshape(8, m, m)[1].T/255.     # what a point 512 over the quays sees; pack.py has it [level, v, u]
            close = 1-up
        else:
            close = blocked/rays*np.clip(12/free, 0, 1)
        soft = ((self.surf & 7) == 3) & ~wall
        hard = 1-shrink(soft.astype(float), ROOM)
        hard *= .55+.45*blocked/rays
        kind = np.zeros((ROOM, ROOM), 'u1')
        u, v = np.meshgrid((np.arange(ROOM)+.5)*SIZE/ROOM, (np.arange(ROOM)+.5)*SIZE/ROOM, indexing='ij')
        z = np.zeros((ROOM, ROOM), bool)
        for q in ('old', 'village', 'wharf'):
            z |= shrink(self.of(q), ROOM) > .5
        kind |= z.astype('u1')*COBBLED
        water = paint([(p, 1) for p in polygons(self.wet)])
        d = shrink(distance_transform_edt(water == 0), ROOM)
        kind |= (d < 7).astype('u1')*WET
        kind |= ((shrink(distance_transform_edt(paint([(self.c.wet['sea'], 1)]) == 0), ROOM) < 5) & (v < 128)).astype('u1')*BEACH
        open_ = paint([(g, 1) for g, what, _ in self.c.places if what in ('market', 'square')])
        kind |= (shrink(open_, ROOM) > .5).astype('u1')*SQUARE
        self.free = free
        self.room = np.stack([np.clip(free*4, 0, 255), np.clip(close, 0, 1)*255, np.clip(hard, 0, 1)*255, kind], -1).round().astype('u1')

    # --------------------------------------------------------------------------------------------- points
    def front(self, streets, r, gap, start=0.):
        """Spots before house fronts along streets: (u, v), a hand's breadth off the wall."""
        out = []
        for s in streets:
            t = r.uniform(1, 4)+start
            side = r.choice((-1, 1))
            while t < s.line.length-1:
                p, q = s.line.interpolate(t), s.line.interpolate(min(t+.4, s.line.length))
                l = math.hypot(q.x-p.x, q.y-p.y) or 1.
                nx, ny = -(q.y-p.y)/l*side, (q.x-p.x)/l*side
                for d in np.arange(.8, s.width/2+2.6, .2):
                    if self.is_built(p.x+nx*d, p.y+ny*d):
                        if d > 1.1 and not self.wet.contains(Point(p.x, p.y)):
                            out.append((p.x+nx*(d-.45), p.y+ny*(d-.45), s))
                        break
                side = -side
                t += gap*r.uniform(.7, 1.35)
        return out

    def thin(self, spots, apart, most=10**9):
        """Keeps those that are far enough from the ones before."""
        got = []
        for q in spots:
            if len(got) < most and all((q[0]-g[0])**2+(q[1]-g[1])**2 > apart*apart for g in got):
                got.append(q)
        return got

    def shore(self, g, step, clip):
        """Points along the water's edge."""
        e = shapely.boundary(g).intersection(clip)
        out = []
        for l in (e.geoms if hasattr(e, 'geoms') else [e]):
            if l.geom_type == 'LineString':
                out += [l.interpolate(t).coords[0] for t in np.arange(step/2, l.length, step)]
        return out

    def all_points(self):
        c, r, pt = self.c, self.r, self.point
        by = {}
        for s in c.streets:
            by.setdefault(s.name, []).append(s)

        def at(f, x, z):
            a = math.radians(f[2])
            return f[0]+K*(x*math.cos(a)+z*math.sin(a)), f[1]+K*(x*math.sin(a)-z*math.cos(a))
        # The great voices.
        pt('minster_bells', *at(MINSTER, -32.6, -9.3), 34, flags=FAR)
        pt('minster_organ', *at(MINSTER, 8., 13.5), 5)
        pt('hall_clock', *at(HALL, 0, -3), 38, flags=FAR)
        for x in (-18, 18):
            pt('flag', *at(HALL, x, 12), 16, seed=int(x)+90)
        lh, y0 = self.sight['lighthouse'], 0.
        pt('fog_horn', *lh, 20, flags=FAR, y=y0)
        pt('ferry_horn', *self.sight['ferry'], 18, flags=FAR, y=y0)
        pt('ship', *self.sight['ferry'], 8, 1., y=y0)
        pt('ship', *self.sight['container_ship'], 10, 1.1, y=y0)
        pt('ship', *self.sight['dredger'], 6, .8, y=y0)
        pt('ship', *self.sight['coaster'], 4, .55, y=y0)
        pt('tug', *self.sight['tug'], 5, y=y0)
        pt('works_horn', *self.sight['brewery'], 14, flags=FAR)
        pt('plant', POWER[0], POWER[1]-9, 8)
        pt('football', *self.sight['football'], 6, flags=FAR)
        pt('radio', *self.sight['radio'], 4)
        pt('station', *STATION[:2], 15)             # it gets out through the ends of the shed and the louvres on it
        kings = self.front(by['Kingsway'], r, 6.)
        pt('burglar', *kings[len(kings)//2][:2], 5)
        for u, v in self.all_of('buoy_') or BUOYS:
            pt('buoy', u, v, -4, y=y0)
        a = growth.smooth([q[:2] for q in RAIL], 6.)
        h = np.interp(np.linspace(0, 1, len(a)), np.linspace(0, 1, len(RAIL)), [q[2] for q in RAIL])
        for i in range(len(a)-1):
            pt('rail', *a[i], h[i], y=0., seed=i, to=(a[i+1][0]*S, h[i+1]*434, a[i+1][1]*S), flags=FAR)
        # The docks.
        for u, v in ((398, 342), (424, 346), (452, 362), (380, 324)):
            pt('crane', u, v, 18, y=y0)
        for u, v in ((462, 350), (444, 380), (352, 176), (470, 410)):
            pt('bleeper', u, v, 2)
        d = self.sight['old_dock']
        masts = self.all_of('yacht_')+self.all_of('fish_') or [(d[0]+(i % 9-4)*2.6, d[1]+(4.6 if i < 9 else -3.4)) for i in range(18)]
        for i, q in enumerate(masts):               # every one with its own rope and its own note
            pt('mast', *q, 6, y=-2560., seed=i*7+r.randrange(7))
        pt('wires', *self.sight['wheel'], 22)
        pt('wires', d[0], d[1], 12, y=0.)
        pt('wires', *self.sight['pier'], 14)
        quay = self.shore(c.wet['docks'], 9., box(300, 200, 460, 350))+self.shore(c.wet['river'], 9., box(262, 150, 356, 270))+self.shore(c.wet['sea'], 9., box(300, 130, 480, 300))
        for q in quay:
            pt('slap', *q, .4)                      # it comes up over the edge
        for q in self.shore(c.wet['river'], 14., box(0, 200, 262, 290)):
            pt('slap', *q, .4, .55)
        for q in self.shore(c.wet['sea'], 8., box(300, 2, 360, 128)):
            pt('surf', q[0]+4, q[1], .4, y=0.)
        for i, q in enumerate(quay[::3]):
            pt('rope', *q, .6, gain=.8)
        # Doors that open and shut: pubs, chip shops, houses.
        old = [s for s in c.streets if s.kind in ('old', 'lane', 'mews')]
        busy = [s for s in c.streets if s.name in ('High Street', 'Cheap Street', 'Kingsway', 'Victoria Street', 'Station Parade', 'Dock Road', 'North Road', 'Mercer Road',
                                                   'St Agnes Road', 'Alder Road', 'Wharf Road', 'Abbey Road', 'Embankment', 'Bankside')]
        homes = [s for s in c.streets if s.kind == 'estate']
        spots = self.front(busy, r, 9.)+self.front(old, r, 11.)
        r.shuffle(spots)
        pubs = self.thin(spots, 27.)
        corner = self.front(homes, r, 26.)
        r.shuffle(corner)
        pubs += [q for q in self.thin(corner, 60.) if all(math.dist(q[:2], p[:2]) > 45 for p in pubs)]
        for q in pubs:
            pt('pub', q[0], q[1], 1.6)
        r.shuffle(spots)
        chips = [q for q in self.thin(spots, 58.) if all(math.dist(q[:2], p[:2]) > 5 for p in pubs)]
        for q in chips:
            pt('chip', q[0], q[1], 3.2)
        shops = [q for q in self.thin(self.front([s for s in busy if s.name in ('High Street', 'Cheap Street', 'Kingsway', 'Victoria Street', 'Station Parade')], r, 7.), 6.)]
        for q in shops:
            pt('shop', q[0], q[1], 1.4)
        for q in self.thin(self.front(old, r, 7.), 6.):
            pt('lane', q[0], q[1], 1.5)
        doors = self.front(homes, r, 12.)
        for q in doors:
            pt('house', q[0], q[1], 1.3)
        for q in self.front(homes+old+busy, r, 17.):
            pt('gutter', q[0], q[1], .3)
        for q in self.thin(self.front(homes, r, 24.), 34.):
            pt('dog', q[0], q[1], .8)
        for q in self.thin(self.front(old+busy[:2], r, 20.), 24.):
            pt('pigeons', q[0], q[1], 7.5)
        for q in self.thin(self.front(homes, r, 30.), 40.):
            pt('sparrows', q[0], q[1], 5.)
        # The town at work on itself.
        for q in self.thin(self.front([s for s in c.streets if s.kind in ('road', 'old')], r, 60.), 95.):
            pt('builders', q[0], q[1], 7.)
        # Schools and playgrounds: on estates and greens.
        yards = [b for b in c.blocks if b.zone in ('estate', 'terrace') and b.shape.area > 700]
        yards.sort(key=lambda b: b.ident)
        for q in self.thin([b.shape.representative_point().coords[0] for b in yards[::3]], 105., 6):
            pt('school', *q, 2.)
        greens = [(g, kind) for g, kind, _ in c.greens]
        for g, kind in greens:
            q = g.representative_point()
            if kind in ('park', 'green'):
                pt('swings', q.x+4, q.y-3, 1.5)
            for i in range(1+int(g.area/900)):
                w = self.inside(g)
                pt('birds', *w, 7., seed=i)
            pt('owl', *self.inside(g), 9.)
            pt('crows', *self.inside(g), 12.)
        gardens = [b for b in c.blocks if b.zone in ('suburb', 'terrace', 'georgian', 'village') and b.shape.area > 400]
        for q in self.thin([self.inside(b.shape) for b in gardens], 34.):
            pt('birds', *q, 7.)
        for q in self.thin([self.inside(b.shape) for b in gardens if b.zone in ('suburb', 'village')], 60.):
            pt('mower', *q, .6)
        for q in self.thin([self.inside(b.shape) for b in gardens], 48.):
            pt('wood_pigeon', *q, 9.)
        # Gulls sleep on warm flat roofs and live where people drop things.
        roosts = [(340.6, 156.), (338., 96.), (322., 210.), (300., 196.), (352., 282.), (404., 292.), (243., 232.), (206., 258.), (198., 296.), (444., 356.), (276., 290.),
                  (330., 40.), (262., 352.), (318., 160.)]
        for q in roosts:
            pt('gulls', *q, 17.)
        # Mains.
        for q in self.thin([self.inside(b.shape) for b in c.blocks if b.zone in ('estate', 'works', 'port', 'suburb') and b.shape.area > 500], 70.):
            pt('substation', *q, 1.4)
        pt('substation', POWER[0]+14, POWER[1]+3, 3., 1.8)
        # The market's own.
        for g, kind, _ in c.places:
            if kind == 'market':
                m = g.centroid
                for i in range(7):
                    q = self.inside(g.buffer(-1.5))
                    pt('trader', *q, 1.6, seed=i)
                pt('generator', m.x-9, m.y+6.5, .5)
                pt('traders_up', m.x, m.y, 1.)
        # Rounds: where the milk float and the ices go.
        for name in ('Alder Road', 'St Agnes Road', 'North Road', 'Wharf Road'):
            for s in by.get(name, [])[:1]:
                n = max(2, int(s.line.length/14))
                p = [s.line.interpolate(t).coords[0] for t in np.linspace(0, s.line.length, n)]
                p = [q for q in p if 4 < q[0] < SIZE-4 and 4 < q[1] < SIZE-4]
                for i, (q, w) in enumerate(zip(p[:-1], p[1:])):
                    pt('round', *q, 1.2, seed=i, to=(w[0]*S, self.lie(*w)+500, w[1]*S))
        for n, p in self.where.items():             # whatever the harbour has brought with it
            if n in ('gallopers', 'arcade_a'):
                pt('arcade', p[0][0]/S, p[0][2]/S, 2.)
        for u, v in ((self.sight['arcades'][0]-1, self.sight['arcades'][1]-5), (self.sight['arcades'][0]-1, self.sight['arcades'][1]+6)):
            if 'arcade_a' not in self.where:
                pt('arcade', u, v, 2.)
        for p in self.where.get('phone_box', np.zeros((0, 3)))[::9]:
            pt('phone', p[0]/S, p[2]/S, 1.4)
        # Planks with the sea under them: from .. to, reach is half their width. The ground's own map has them as paving.
        f = landmarks.Frame(*landmarks.PIER, 0.)
        long, out, head = landmarks.seaside.LONG, landmarks.seaside.OUT, landmarks.seaside.HEAD
        for a, b, w in ((0, long, 5.5), (out[0]-out[1]/2+3, out[0]+out[1]/2-3, out[1]/2), (head[0], long, head[1]/2)):
            p, q = f.uv(a, 0), f.uv(b, 0)
            pt('deck', *p, 0, reach=w*K, y=478., to=(q[0]*S, 478., q[1]*S))

    def all_of(self, prefix):
        """Where the things of a kind stand, in blocks."""
        return [(p[0]/S, p[2]/S) for n, q in sorted(self.where.items()) if n.startswith(prefix) for p in q.tolist()]

    def inside(self, g):
        a, b, x, y = g.bounds
        for _ in range(80):
            q = self.r.uniform(a, x), self.r.uniform(b, y)
            if g.contains(Point(q)) and not self.is_built(*q):
                return q
        q = g.representative_point()
        return q.x, q.y

    # --------------------------------------------------------------------------------------------- all of it
    def sections(self):
        self.zones()
        self.all_points()
        self.beds()
        self.places()
        p = np.array(self.points, POINT)
        beds = np.stack([np.rint(self.bed[n]*255) for n in BEDS]).astype('u1')
        names = b''.join(n.encode()+b'\0' for n in (*BEDS, *self.kinds))
        head = np.array([1, BED, len(BEDS), ROOM, len(p), 0, 0, 0], HEAD)
        check(head, names, beds, self.room, p)
        return [(b'SNDH', head), (b'SNDN', np.frombuffer(names, 'u1')), (b'SNDB', beds.reshape(-1)), (b'SNDE', self.room.reshape(-1)), (b'SNDP', p)]

    def picture(self, path):
        """Beds as colours, points as dots, names where there is room."""
        from PIL import Image, ImageDraw
        k = 3
        n = SIZE*k
        hue = dict(bed_wash=(120, 120, 120), bed_market=(230, 60, 40), bed_shops=(240, 150, 50), bed_homes=(190, 170, 140), bed_lanes=(150, 90, 60), bed_wharf=(40, 140, 170),
                   bed_works=(120, 70, 130), bed_leaves=(70, 160, 60), bed_sea=(30, 80, 200), bed_river=(80, 170, 220), bed_port=(90, 60, 200), bed_station=(200, 40, 130),
                   bed_crowd=(250, 210, 60))
        im = np.full((BED, BED, 3), 255.)
        for b in BEDS:
            a = self.bed[b][..., None]*(.45 if b in ('bed_wash', 'bed_homes') else .8)
            im = im*(1-a)+np.array(hue[b])*a
        big = np.asarray(Image.fromarray(np.transpose(im, (1, 0, 2))[::-1].astype('u1')).resize((n, n), 1)).astype(float)
        wall = np.asarray(Image.fromarray((self.built.T[::-1]*255).astype('u1')).resize((n, n), 2))/255.
        big *= 1-.35*wall[..., None]
        pic = Image.fromarray(big.astype('u1'))
        d = ImageDraw.Draw(pic)
        seen = []
        for q in self.points:
            name = self.kinds[q['kind']]
            x, y = q['p'][0]/S*k, n-q['p'][2]/S*k
            small = name in ('house', 'gutter', 'shop', 'slap', 'surf', 'rail', 'round', 'rope', 'mast', 'birds')
            w = 1 if small else 3
            d.ellipse((x-w, y-w, x+w, y+w), fill=(0, 0, 0) if not small else (60, 60, 60))
            if not small and all(abs(x-a) > 58 or abs(y-b) > 11 for a, b in seen):
                d.text((x+5, y-6), name, fill=(0, 0, 0))
                seen.append((x, y))
        strip = Image.new('RGB', (n*2, n+26), 'white')
        strip.paste(pic, (0, 26))
        q = self.room.astype(float)
        e = np.stack([255*np.exp(-q[..., 0]/50.), q[..., 1], q[..., 2]*.8], -1)
        strip.paste(Image.fromarray(np.transpose(e, (1, 0, 2))[::-1].astype('u1')).resize((n, n), 0), (n, 26))
        d = ImageDraw.Draw(strip)
        x = 4
        for b in BEDS:
            d.rectangle((x, 6, x+12, 18), fill=hue[b])
            d.text((x+16, 6), b[4:], fill=0)
            x += 26+8*len(b[4:])
        d.text((n+6, 6), 'the shape of places: red narrow, green closed above, blue hard', fill=0)
        strip.save(path)


def check(head, names, beds, room, p):
    n = names.split(b'\0')[:-1]
    assert beds.shape == (len(BEDS), BED, BED) and room.shape == (ROOM, ROOM, 4)
    assert len(n) == len(BEDS)+len(set(p['kind'])) and all(len(q) < 24 for q in n)
    assert np.isfinite(p['p']).all() and np.isfinite(p['to']).all() and (p['gain'] > 0).all()
    assert (p['p'][:, [0, 2]] > -2048).all() and (p['p'][:, [0, 2]] < (SIZE+2)*S).all() and int(head[4]) == len(p)
    assert all(beds[i].max() > 120 for i in range(len(BEDS))), [(BEDS[i], int(beds[i].max())) for i in range(len(BEDS))]


def add(path, c, out=None, picture=None):
    """Puts the sound sections into a finished city file."""
    t = time.time()
    m = Map(c, File(path))
    s = m.sections()
    size = m.f.write(out or path, s)
    count = {n: sum(int(q['kind']) == i for q in m.points) for i, n in enumerate(m.kinds)}
    print(f'sound map: {time.time()-t:.1f} s, {sum(a.nbytes for _, a in s)/1024:.0f} KB of {size/1e6:.1f} MB, {len(m.points)} points:', ', '.join(f'{n} {k}' for n, k in count.items()),
          flush=True)
    if picture:
        m.picture(picture)
    return m


def main(src, dst, *more):
    opt = dict(q.split('=', 1) for q in more)
    c = growth.build(int(opt.get('seed', 1190)), np.load(opt['edge']) if 'edge' in opt else None)
    landmarks.claim(c)
    add(src, c, dst, opt.get('picture'))


if __name__ == '__main__':
    main(*sys.argv[1:])
