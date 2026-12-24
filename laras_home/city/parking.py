"""Where Kingsmere leaves its cars on a weekday in 1997.

    runs = parking.plan(city)                    stretches of kerb, before the ground is laid
    ground(out, city, roads, yards, bays(runs))  keeps the double yellow lines off them
    paint(surface, runs)                         white boxes where the council asks for money or a permit
    count = park(town, roads, runs)              the vehicles, as things; {zone: number}

A run is a stretch of one side of a street without junction, crossing or bridge. Main roads keep their yellow lines and
stay empty. One unit is a block (about 2.36 m), as in growth.py.
"""
import math
from collections import Counter
from dataclasses import dataclass
from random import Random

import numpy as np
import shapely
from shapely.geometry import LineString, Point, Polygon
from shapely.ops import substring, unary_union

import cars
from growth import SIZE

S = 1024.
METRE = 1/2.36
DROP = 48.                      # as in surface.py
# zone: what the kerb is, how much of it, how full, how carelessly parked (degrees)
KERB = {
    'terrace': ('free', 1., .90, 1.3), 'georgian': ('permit', 1., .84, .9), 'suburb': ('free', 1., .34, 1.4), 'village': ('free', .8, .50, 1.6),
    'old': ('free', .5, .55, 2.), 'estate': ('free', .8, .58, 1.8), 'borough': ('meter', .45, .80, 1.), 'city': ('meter', .6, .86, .8),
    'station': ('permit', .8, .93, .8), 'wharf': ('loading', .7, .66, 2.4), 'works': ('free', .55, .52, 2.4), 'port': ('free', .45, .46, 2.6),
    'docklands': ('meter', .5, .72, .8),
}
CARS = dict(hatch80=20, hatch90=19, city=13, saloon=17, executive=6, estate=8, people=3, coupe=4, van_small=4)
WHO = {      # who parks there: on top of, or instead of, the usual mix
    'terrace': {**CARS, 'milk_float': .35, 'van_small': 7, 'hatch80': 25, 'city': 17, 'executive': 2, 'van_large': 3, 'motorcycle': 2, 'hatch80_worn': 3, 'saloon_dented': 3,
                'city_bricks': .5, 'lorry_skip': .25, 'caravan': .3},
    'georgian': {**CARS, 'executive': 15, 'coupe': 8, 'estate': 12, 'hatch90': 24, 'moped': 2},
    'suburb': {**CARS, 'estate': 13, 'people': 6, 'caravan': 2.5, 'trailer': 1.},
    'village': {**CARS, 'estate': 13, 'trailer': 1, 'milk_float': .6},
    'old': {**CARS, 'van_small': 12, 'moped': 5, 'motorcycle': 4, 'taxi': 1},
    'estate': {**CARS, 'hatch80': 32, 'city': 20, 'executive': 1.5, 'hatch80_worn': 8, 'saloon_dented': 7, 'city_bricks': 2.2, 'van_large': 4, 'motorcycle': 3},
    'borough': {**CARS, 'van_small': 8, 'van_large': 5, 'taxi': 3, 'lorry_box': 1.2},
    'city': {**CARS, 'executive': 18, 'coupe': 8, 'hatch90': 23, 'taxi': 5, 'motorcycle': 4, 'moped': 4, 'van_small': 7, 'city': 6},
    'station': {**CARS, 'taxi': 12, 'moped': 4, 'motorcycle': 3},
    'wharf': {'van_large': 24, 'van_small': 20, 'lorry_box': 14, 'lorry_tipper': 4, 'lorry_skip': 3, 'hatch80': 8, 'estate': 6, 'saloon': 6, 'hatch80_worn': 3},
    'works': {'van_large': 14, 'van_small': 14, 'lorry_box': 9, 'lorry_tipper': 6, 'lorry_skip': 4, 'hatch80': 14, 'estate': 9, 'saloon': 12, 'city': 6, 'trailer': 1},
    'port': {'lorry_box': 18, 'van_large': 14, 'lorry_tipper': 9, 'hatch80': 10, 'saloon': 12, 'estate': 8, 'van_small': 10},
    'docklands': {**CARS, 'executive': 26, 'coupe': 14, 'hatch90': 24, 'motorcycle': 4},
}


BUSES = [(315.5, 312.)]         # side streets a bus comes through both ways (buses.py): yellow lines, nobody parks


@dataclass
class Run:
    street: object
    side: int                   # 1 left of the line, -1 right
    a: float
    b: float
    kind: str                   # free, permit, meter, loading, taxi
    zone: str
    full: float
    loose: float


def _frame(line, t):
    """A point on a line and the way it goes."""
    p, q = line.interpolate(max(t-.25, 0)), line.interpolate(min(t+.25, line.length))
    d = np.array([q.x-p.x, q.y-p.y])
    c = line.interpolate(t)
    return np.array([c.x, c.y]), d/max(np.linalg.norm(d), 1e-9)


def plan(c, seed=5):
    """The kerbs one may stand at."""
    r = Random(seed)
    decks = [s for s in c.streets if s.deck]
    blocks = [b.shape for b in c.blocks]
    tree = shapely.STRtree(blocks)
    wet = unary_union(list(c.wet.values())).buffer(3)
    shapely.prepare(wet)
    places = [g for g, *_ in c.places+c.sites]
    rail = next((g for g, what, _ in c.sites if what == 'station'), None)
    out = []
    for s in decks:
        if any(s.line.distance(Point(q)) < 1.5 for q in BUSES):
            continue
        infill = s.year == 0 or s.kind == 'estate'
        if s.kind in ('bridge', 'dual', 'quay') or s.deck < 3 or not infill:
            if s.name == 'Station Parade':
                out += _rank(c, s)
            continue
        near = [o.line.buffer(o.deck/2+3.4, cap_style=2) for o in decks if o is not s and o.line.distance(s.line) < 9]
        near += [Point(u, v).buffer(q+4) for u, v, q in c.circuses]
        # Where a street ends, one has to turn.
        near += [Point(e).buffer(6.5) for e in (s.line.coords[0], s.line.coords[-1]) if not any(o is not s and o.line.distance(Point(e)) < o.deck/2+3 for o in decks)]
        shut = unary_union(near) if near else Polygon()
        shapely.prepare(shut)
        sides = (1, -1) if s.deck >= 3.9 else (r.choice((1, -1)),)
        for side in sides:
            ts = np.arange(1.2, s.line.length-1.2, .4)
            ok = []
            for t in ts:
                p, d = _frame(s.line, t)
                n = np.array([-d[1], d[0]])*side
                q = Point(p+n*(s.deck/2-.4))
                ok.append(3 < q.x < SIZE-3 and 3 < q.y < SIZE-3 and not shut.contains(q) and not wet.contains(q))
            i = 0
            while i < len(ts):
                if not ok[i]:
                    i += 1
                    continue
                j = i
                while j+1 < len(ts) and ok[j+1]:
                    j += 1
                a, b = ts[i], ts[j]
                i = j+1
                if b-a < 2.6:
                    continue
                p, d = _frame(s.line, (a+b)/2)
                q = Point(p+np.array([-d[1], d[0]])*side*(s.width/2+1))
                k = tree.nearest(q)
                zone = c.blocks[k].zone if blocks[k].distance(q) < 9 else 'village'
                if any(g.distance(q) < 2 for g in places) and zone == 'old':
                    continue
                kind, share, full, loose = KERB[zone]
                if kind == 'free' and rail is not None and rail.distance(q) < 46:                    # commuters: residents only
                    kind, full = 'permit', min(full, .84)
                if r.random() > share:
                    continue
                if kind != 'free' or zone in ('works', 'port', 'estate') and s.kind == 'road':       # a box ends short of the corner
                    a, b = a+.4, b-.4
                out.append(Run(s, side, float(a), float(b), kind, zone, full, loose))
    return out


def _rank(c, s):
    """The taxis wait outside the station."""
    site = next((g for g, what, _ in c.sites if what == 'station'), None)
    if site is None:
        return []
    t = s.line.project(site.centroid)
    p, d = _frame(s.line, min(t, s.line.length-1))
    side = 1 if np.array([-d[1], d[0]]) @ (np.array(site.centroid.coords[0])-p) > 0 else -1
    b = min(t+4, s.line.length-7)
    return [Run(s, side, b-13, b, 'taxi', 'station', 1., .5)] if b > 14 else []


def bays(runs):
    """The ground on which no yellow line is drawn."""
    out = [substring(x.street.line, x.a, x.b).buffer(x.side*(x.street.deck/2+.7), cap_style=2, single_sided=True) for x in runs]
    return unary_union(out) if out else Polygon()


def paint(f, runs):
    """White boxes; loading bays and the rank get a bar at each end only."""
    y = -DROP+2.
    for x in runs:
        if x.kind == 'free' or x.b-x.a < 3:
            continue
        o = x.side*(x.street.deck/2-.90)
        ts = np.arange(x.a, x.b+.01, 1.)
        ts[-1] = x.b
        pts = [_frame(x.street.line, t) for t in ts]
        line = np.array([p+np.array([-d[1], d[0]])*o for p, d in pts])
        l = LineString(line)
        t = 0.
        while t < l.length-.2:
            a, b = l.interpolate(t), l.interpolate(min(t+.26, l.length))
            f.ribbon([(a.x, a.y), (b.x, b.y)], -.02, .02, y, y, 'paintline', step=9)
            t += .52
        for t in (x.a, x.b):
            p, d = _frame(x.street.line, t)
            n = np.array([-d[1], d[0]])*x.side
            f.ribbon([p+n*(x.street.deck/2-.90), p+n*(x.street.deck/2-.14)], -.02, .02, y, y, 'paintline', step=9)


def _pick(r, table):
    return r.choices(list(table), list(table.values()))[0]


class _Lot:
    def __init__(self, town, roads, seed):
        self.t, self.out, self.lie, self.r = town, town.out, town.lie, Random(seed)
        self.drive = roads.drive
        shapely.prepare(self.drive)
        self.count, self.kinds = Counter(), Counter()
        self.walls = shapely.STRtree(town.solid)
        self.there = []                              # what stands already, the latest last

    def put(self, name, p, d, zone, sunk=True, tint=None, room=.08):
        """A vehicle on its wheels: p its middle, d the way it looks (blocks), room: how far from any house."""
        r = self.r
        L, W, _ = cars.size(name)
        half, side = L*.3*METRE, W*.4*METRE
        x = np.array([d[1], -d[0]])*-1               # the driver's left; the plan has north up
        foot = Polygon([p+d*L*.5*METRE*a+x*W*.5*METRE*b for a, b in ((1, 1), (-1, 1), (-1, -1), (1, -1))])
        if any(self.t.solid[i].distance(foot) < room for i in self.walls.query(foot.buffer(.1))) or any(foot.distance(o) < .05 for o in self.there):
            return
        self.there.append(foot)
        at = lambda q: float(self.lie(q[0], q[1]))-(DROP if sunk and self.drive.contains(Point(q)) else 0.)
        fore, aft, left, right = at(p+d*half), at(p-d*half), at(p+x*side), at(p-x*side)
        k = ((fore-aft)/(2*half*S), (left-right)/(2*side*S))
        k = (k[0], k[1]-cars.LEAN.get(name, 0.))     # on its stand
        y = (fore+aft+left+right)/4
        self.out.thing(name, p[0]*S, y, p[1]*S, math.degrees(math.atan2(d[0], -d[1])), 1., cars.colour(r, name) if tint is None else tint, 0,
                       r.getrandbits(16), k)
        self.count[zone] += 1
        self.kinds[name] += 1

    def run(self, x):
        r = self.r
        who = {'taxi': 1} if x.kind == 'taxi' else WHO[x.zone]
        t = x.a+r.uniform(.1, .8)
        tidy = x.kind in ('permit', 'meter', 'taxi')
        gap = (lambda: r.uniform(.14, .40)) if x.zone in ('terrace', 'station') or tidy else (lambda: r.uniform(.2, 1.1))
        flow = 1 if x.side > 0 else -1                 # they drive on the left: that side looks along the line
        drive = r.uniform(5, 8)                        # between the drives of a suburb
        while True:
            name = _pick(r, who)
            L, W, _ = (v*METRE for v in cars.size(name))
            if t+L > x.b:
                break
            if r.random() > x.full:
                t += r.uniform(1.4, 2.6)
                continue
            if x.zone == 'suburb' and (t-x.a) % drive > drive-1.6-L*.5:
                t += .8
                continue
            p, d = _frame(x.street.line, t+L/2)
            n = np.array([-d[1], d[0]])*x.side
            off = r.uniform(.05, .15) if tidy else r.uniform(.04, .22)
            if x.zone in ('terrace', 'old', 'wharf', 'estate') and r.random() < .06:
                off = -r.uniform(.12, .30)             # two wheels up
            narrow = name in ('motorcycle', 'moped')
            q = p+n*(x.street.deck/2-off-W/2)
            a = math.radians(r.gauss(0, x.loose)+(x.side*flow*38 if narrow else 0))
            way = d*flow if r.random() < (.95 if x.kind in ('taxi', 'loading') else .8) else -d*flow
            way = np.array([way[0]*math.cos(a)-way[1]*math.sin(a), way[0]*math.sin(a)+way[1]*math.cos(a)])
            self.put(name, q, way, x.zone)
            t += (W*1.3 if narrow else L)+gap()

    def bicycle(self, x):
        """One against the wall of a house."""
        s, r = x.street, self.r
        p, d = _frame(s.line, r.uniform(x.a, x.b))
        n = np.array([-d[1], d[0]])*x.side
        p = p+n*(s.width/2-.4)
        house = self.t.solid[self.walls.nearest(Point(p))]
        a = shapely.ops.nearest_points(house, Point(p))[0]
        v = p-(a.x, a.y)
        l = float(np.hypot(*v))
        if .05 < l < .8:
            v /= l
            self.put('bicycle', np.array([a.x, a.y])+v*.18, np.array([v[1], -v[0]]), x.zone, False, room=.01)      # the wall on its right

    def yards(self, much):
        """Lorries, vans and skips on the open ground of works, wharf and port."""
        r = self.r
        solid = unary_union([g.buffer(.5) for g in self.t.solid]+[self.drive.buffer(.3)])      # a yard may cross a road
        taken = []
        for shape, mat in self.t.yards:
            c = shape.representative_point()
            zone = min(self.t.c.blocks, key=lambda b: b.shape.distance(c)).zone
            if zone not in much or shape.area < 60:
                continue
            room = shape.buffer(-.6).difference(solid)
            if room.is_empty:
                continue
            shapely.prepare(room)
            u0, v0, u1, v1 = room.bounds
            for _ in range(int(shape.area*much[zone]+r.random())):
                name = _pick(r, {**WHO[zone], 'trailer': 2, 'caravan': .2})
                L, W, _ = (v*METRE for v in cars.size(name))
                for _ in range(14):
                    q, a = np.array([r.uniform(u0, u1), r.uniform(v0, v1)]), r.choice((0., 0., 90., 90., 45.))+r.gauss(0, 3)
                    d = np.array([math.cos(math.radians(a)), math.sin(math.radians(a))])
                    e = np.array([-d[1], d[0]])
                    foot = Polygon([q+d*L*.55+e*W*.6, q-d*L*.55+e*W*.6, q-d*L*.55-e*W*.6, q+d*L*.55-e*W*.6])
                    if room.contains(foot) and not any(foot.intersects(o) for o in taken):
                        taken.append(foot)
                        self.put(name, q, d, zone, False)
                        break


def park(town, roads, runs, seed=11):
    lot = _Lot(town, roads, seed)
    for x in runs:
        lot.run(x)
        if x.zone not in ('suburb', 'works', 'port', 'wharf') and lot.r.random() < .3:
            lot.bicycle(x)
    lot.yards({'works': .006, 'port': .007, 'wharf': .010})
    town.parked = dict(zones=dict(lot.count), kinds=dict(lot.kinds))
    return town.parked
