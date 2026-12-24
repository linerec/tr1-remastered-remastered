"""Small scenes about the town: things somebody left, built, lost or is waiting for, each where a town would have it.

kingsmere.py calls claim(city) once the sights have their ground (a few plots of our own, some with a hill) and
place(town, roads, surface) when streets, cars and lamps stand. A place is asked for by what it is: "a bench on Station
Parade", "the drain nearest to the playground", "a wall between two windows in the old town". The search then keeps clear
of doors, crossings, carriageways, walls and whatever stands there already, and leaves room to walk past. What finds no
place says so when the city is generated.

The models are in nods_big (plots), nods_sets and nods_bits. What moves, or shows only at some hour, day or weather,
carries flag WHEN or a name src/city_nods.cpp knows.
"""
import hashlib
import math
from pathlib import Path
from random import Random

import numpy as np
import shapely
import shapely.affinity as af
from shapely.geometry import LineString, Point, Polygon, box
from shapely.ops import unary_union

import bodies
import facade
import kit
import landmarks
import props
import surface
from growth import SIZE, polygons
from kit import M, rgb
from landmarks import Frame, Mass, take
from oddments import thrift

S = 1024.
K = M/S                                                     # blocks in a metre
WHEN = 0x2000                                               # shown only when its seed says so: when()
SEA, BED = surface.WATER_Y, surface.BED_Y
APART = 15.                                                 # blocks between two scenes
SRC = hashlib.sha1(b''.join((Path(__file__).parent/n).read_bytes() for n in ('oddments.py', 'nods_big.py', 'nods_sets.py', 'nods_bits.py'))).hexdigest()[:10]


def when(hours=(0, 0), month=0, day=0, wet=False, snow=False, dry=False):
    """The seed of a thing with flag WHEN: hours (from, to) round the clock, a date, a weather; nothing given: always."""
    return hours[0] | hours[1] << 5 | month << 10 | day << 14 | wet << 19 | snow << 20 | dry << 21


# ---------------------------------------------------------------------------------------------------- plots
# name: whereabouts (u, v), the ground in metres (x0, z0, x1, z1; the street at z = 0), zones, floor, how far it may lie from there
PLOTS = {
    'guest_house': ((316., 36.), (-12.6, -32, 12.6, .2), ('estate',), None, 40), 'mason_yard': ((214., 204.), (-6.8, -11.2, 6.8, .2), ('borough', 'terrace'), 'gravel', 40),
    'crooked_house': ((292., 84.), (-4.7, -8.4, 4.7, .2), ('terrace', 'estate'), 'grass', 40), 'crow_ground': ((56., 92.), (-8.3, -12.4, 8.3, .2), ('estate',), 'grass', 40),
    'boat_hill': ((62., 484.), (-6., -36, 6., .2), ('suburb',), None, 60), 'round_villa': ((128., 26.), (-7.7, -15, 7.7, .2), ('suburb',), 'grass', 60),
    'fallen_front': ((158., 138.), (-3.9, -8, 3.9, .2), ('terrace',), 'gravel', 50), 'greenhouses': ((36., 352.), (-7.4, -10.4, 7.4, .2), ('suburb', 'works'), 'grass', 60),
    'earth_hill': ((172., 482.), (-3.8, -6, 3.8, .2), ('suburb',), 'grass', 60), 'topiary': ((74., 28.), (-4.8, -8, 4.8, .2), ('suburb',), 'grass', 50),
    'duster': ((236., 488.), (-8.5, -16, 8.5, .2), ('works', 'suburb'), 'grass', 60), 'wicker_legs': ((120., 158.), (-3.9, -5, 3.9, .2), ('terrace', 'village'), 'cobbles', 40),
    'lantern_court': ((292., 296.), (-4.8, -9.4, 4.8, .2), ('city', 'terrace'), 'yorkstone', 50), 'bell_pit': ((158., 208.), (-3., -5.6, 3., .2), ('terrace', 'borough'), 'gravel', 40),
    'junk_yard': ((226., 418.), (-4.7, -7.2, 4.7, .2), ('terrace', 'village'), 'cobbles', 40), 'chapel': ((86., 206.), (-3.6, -10, 3.6, .2), ('terrace',), 'grass', 50),
    'torn_fence': ((44., 222.), (-6.6, -8, 6.6, .2), ('estate',), 'grass', 40), 'trolley': ((300., 474.), (-6., -7, 6., .2), ('works',), 'grass', 60),
    'long_wall': ((150., 480.), (-7, -5, 7, .2), ('suburb',), 'grass', 60),
}
# whereabouts, direction, ground: not on a street
FIELDS = {'little_house': ((402., 370., 20.), (-5.2, -12.2, 5.2, .6), 'grass'), 'zigzag': ((26., 480., 0.), (-22, -22, 22, 22), None)}
HILLS = {'guest_house': 1., 'boat_hill': 1., 'zigzag': .85}  # plots with a hill: how fine their turf is laid, blocks


MARGIN = .9                                                 # metres left free beside and behind a plot: neighbours have doors


class Rise:
    """The land with a few small hills of ours on it."""

    def __init__(self, ground):
        self.ground, self.humps = ground, []

    def __getattr__(self, name):
        return getattr(self.ground, name)

    def __call__(self, u, v):
        h = self.ground(u, v)
        for (a, b, c, d), f in self.humps:
            near = (np.asarray(u) > a) & (np.asarray(u) < c) & (np.asarray(v) > b) & (np.asarray(v) < d)
            if np.any(near):
                h = h+np.where(near, f(np.asarray(u, float), np.asarray(v, float)), 0.)
        return h


def ease(x):
    x = np.clip(x, 0, 1)
    return x*x*(3-2*x)


def local(f, u, v):
    a, b = (u-f.u)/K, (v-f.v)/K
    return a*f.c+b*f.s, a*f.s-b*f.c


def frontage(c, near, r, zones, reach, taken):
    """A plot on a street: its rectangle wholly on building land of these zones, its z towards the pavement."""
    land = unary_union([b.shape for b in c.blocks if b.zone in zones and b.shape.distance(Point(near)) < reach+30]).buffer(.05)
    shapely.prepare(land)
    best = None
    for s in c.streets:
        if s.kind in ('bridge', 'lane', 'mews') or s.line.distance(Point(near)) > reach+s.width:
            continue
        for t in np.arange(1.5, s.line.length-1.5, 1.2):
            p, q = s.line.interpolate(t-.5), s.line.interpolate(t+.5)
            d = np.array([q.x-p.x, q.y-p.y])
            d /= max(np.linalg.norm(d), 1e-9)
            for side in (1, -1):
                n = np.array([-d[1], d[0]])*side            # away from the street
                at = np.array([(p.x+q.x)/2, (p.y+q.y)/2])+n*(s.width/2+.25)
                far = math.dist(at, near)
                if far > reach or best and far > best[0]:
                    continue
                f = Frame(*at, math.degrees(math.atan2(-n[0], n[1])))
                g = f.shape(*r)
                miss = 0. if land.contains(g) else g.difference(land).area
                if miss > .03*g.area+.4 or any(g.distance(o) < 2. for o in taken):
                    continue
                cost = far+miss*6
                if best is None or cost < best[0]:
                    best = cost, f
    return best[1] if best else None


def claim(c):
    """Our plots, taken from the blocks before anybody builds on them."""
    c.nods, c.nod_ground, taken = {}, {}, []
    c.ground = Rise(c.ground)
    want = dict(maze=None)
    g = c.spots['grand']                                    # the hotel's garden, at its north end
    r = (-9.6, -23.4, 9.6, .8)
    miss, f = landmarks.fit(c, (*g.uv(41., 1.), g.deg-90.), r, 12.)
    if miss < 5:
        want['maze'] = f, r, 'grass'
    for name, ((u, v, deg), r, floor) in FIELDS.items():
        miss, f = landmarks.fit(c, (u, v, deg), r, 24.)
        want[name] = (f, r, floor) if miss < .1*(r[2]-r[0])*(r[3]-r[1])*K*K else None
    for name, (near, r, zones, floor, reach) in PLOTS.items():
        r = (r[0]-MARGIN, r[1]-MARGIN, r[2]+MARGIN, r[3])
        f = frontage(c, near, r, zones, reach, taken+[q[0].shape(*q[1]) for q in want.values() if q])
        want[name] = (f, r, floor) if f else None
    for name, q in want.items():
        if q is None:
            print(f'nods: no ground for {name}', flush=True)
            continue
        f, r, floor = q
        take(c, f.shape(*r), name, floor)
        taken.append(f.shape(*r))
        c.nods[name], c.nod_ground[name] = f, r

    def hump(name, r, high):
        """high(x, z) in metres over the plot."""
        f = c.nods.get(name)
        if f:
            c.ground.humps.append((f.shape(*r).bounds, lambda u, v, f=f: high(*local(f, u, v))*M))
    hump('guest_house', PLOTS['guest_house'][1], lambda x, z: 3.2*ease((12.4-np.abs(x-2))/6)*ease((-z-10.5)/7.5)*ease((z+32)/3.))
    hump('boat_hill', PLOTS['boat_hill'][1], lambda x, z: 4.2*ease((5.9-np.abs(x))/2.2)*np.clip((-z-2.)/27, 0, 1)*ease((z+36)/4.))
    hump('zigzag', FIELDS['zigzag'][1], lambda x, z: 5.4*ease((21.6-np.hypot(x, z))/19.)**1.1)


# ---------------------------------------------------------------------------------------------------- where
class Finder:
    """What stands where, and free places by meaning. Everything in blocks; sizes in metres."""

    def __init__(self, t, roads, f):
        self.t, self.c, self.out, self.roads, self.f, self.lie = t, t.c, t.out, roads, f, t.lie
        self.solid = [Polygon(h.ring) for h in t.b.houses if getattr(h, 'solid', True) or getattr(h, 'shade', True)]
        self.solid = [g if g.is_valid else g.buffer(0) for g in self.solid]
        self.houses = shapely.STRtree(self.solid)
        self.walk = unary_union([roads.walk, roads.lanes, roads.paved]).buffer(.01)
        self.lawn = unary_union([g for g, m in t.yards if m == 'grass']).buffer(.01)
        self.yard = unary_union([g for g, m in t.yards if m != 'grass']).buffer(.01)
        self.green, self.drive = roads.green, roads.drive.buffer(.12)
        for g in (self.walk, self.lawn, self.yard, self.green, self.drive):
            shapely.prepare(g)
        # Where one can get to on foot from the streets.
        shut = [g.buffer(.05) for g in self.solid]+[LineString([(a[0]/S, a[1]/S), (b[0]/S, b[1]/S)]).buffer(.08) for a, b, _, _, _, m in t.out.walls if m == bodies.MATTER['brick']]
        free = box(0, 0, SIZE, SIZE).difference(unary_union(shut)).difference(roads.wet.difference(roads.bridges))
        self.outside = max(polygons(free), key=lambda g: g.area)
        shapely.prepare(self.outside)
        self.fronts()
        self.stand()
        import lanes
        self.zebra = shapely.STRtree([Point(p+n*(half+.5)*s).buffer(1.1) for p, d, half, _ in lanes.painted(t.c, roads) for s in (-1, 1) for n in (np.array([-d[1], d[0]]),)] or [Point(-9, -9)])
        self.mine, self.scenes = [], []

    def fronts(self):
        """Ground floors, cell by cell: (module, middle, along, outward, its wall's foot, width)."""
        names, ground = facade.NAMES, {'timber_door', 'timber_ground', 'timber_shop', 'house_door', 'house_ground', 'house_ground_arch', 'mill_door', 'mill_blank', 'shop_wood', 'shop_door', 'shop_awning', 'shop_plate',
                                       'shop_plate_door', 'grand_door', 'garage', 'service', 'lobby', 'lobby_door', 'arcade', 'mill', 'panel_blank', 'panel'}
        self.cells = []
        for q, grid in zip(self.out.fronts, self.out.grids):
            if q['rows'] != 1:
                continue
            along, o, w = q['along'].astype(float), np.array([q['o'][0], q['o'][2]])/S, q['cell'][0]/S
            row = [names[c] if c < len(names) and names[c] in ground else None for c in grid]
            for i, n in enumerate(row):
                if n:
                    self.cells.append((n, o+along*w*(i+.5), along, np.array([along[1], -along[0]]), float(q['o'][1]), w, row[i+1] if i+1 < len(row) else None, int(q['wall']), facade_mat(q)))
        doors = [c for c in self.cells if 'door' in c[0] or c[0] in ('garage', 'lobby', 'arcade')]
        self.doors = shapely.STRtree([Point(c[1]+c[2]*(.36*c[5] if c[0] in ('shop_door', 'shop_plate_door') else 0)+c[3]*.3).buffer(.75) for c in doors])

    def stand(self):
        """Footprints of what stands about already."""
        rows, _ = bodies.tables(props.PROPS)
        names, soft = self.out.names, {'hedge': (.5, .17), 'fence_park': (.5, .06), 'railing': (.5, .05), 'beach_hut': (.55, .55), 'boat_row': (.8, .35), 'net_loft_a': (.8, .9), 'boat_hire': (1.8, 2.4),
                                       'boat_shed': (2.2, 3.7), 'dinghies': (2., 2.), 'lockhouse': (1.6, 1.6)}
        self.foot = {}
        for n, r in zip(props.PROPS, rows):
            if n in soft:
                self.foot[n] = (*soft[n], 0., 0.)
            elif n.startswith('tree_'):
                self.foot[n] = (.16, .16, 0., 0.)
            elif r['kind']:
                self.foot[n] = (r['half'][0]/S, r['half'][2]/S, r['mid'][0]/S, r['mid'][2]/S)
        self.things = {}
        shapes, self.who = [], []
        for i, th in enumerate(self.out.things):
            n = names[th['mesh']]
            if n in self.foot and th['far'] > 0:
                shapes.append(self.print(n, th))
                self.who.append(i)
                self.things.setdefault(n, []).append(i)
        self.there = shapely.STRtree(shapes)
        self.gone = set()

    def print(self, n, th):
        hx, hz, mx, mz = self.foot[n]
        k, a = th['scale']/4096., th['yaw']*math.tau/65536
        c, s = math.cos(a), math.sin(a)
        return af.affine_transform(box(mx-hx, mz-hz, mx+hx, mz+hz), [c*k, s*k, s*k, -c*k, th['p'][0]/S, th['p'][2]/S])

    # ------------------------------------------------------------------------------------------ is there room
    def clear(self, g, gap=.08, door=True):
        """Nothing stands in this shape: no house, no thing, no door or crossing, none of ours."""
        if not (3 < g.bounds[0] and g.bounds[2] < SIZE-3 and 3 < g.bounds[1] and g.bounds[3] < SIZE-3):
            return False
        b = g.buffer(gap)
        if len(self.houses.query(g, 'intersects')) or any(self.who[i] not in self.gone for i in self.there.query(b, 'intersects')):
            return False
        if door and (len(self.doors.query(g, 'intersects')) or len(self.zebra.query(g, 'intersects'))):
            return False
        return not any(b.intersects(o) for o in self.mine)

    def far_enough(self, u, v, apart):
        return all(math.dist((u, v), q[1]) > apart for q in self.scenes)

    def level(self, f, r, flat):
        """The ground's middle height under a rectangle; None where it slopes more than flat metres."""
        y = [float(self.lie(*f.uv(x, z))) for x in (r[0], (r[0]+r[2])/2, r[2]) for z in (r[1], (r[1]+r[3])/2, r[3])]
        return None if max(y)-min(y) > flat*M else (max(y)+min(y))/2

    def best(self, tries, r, on, flat=.14, gap=.08, apart=APART, door=True, side=None, reach=1e9):
        """tries: (cost, u, v, deg), cheapest first. r: the ground needed; on: the region it must lie in; side: room to walk past, blocks."""
        for cost, u, v, deg in sorted(tries, key=lambda q: q[0]):
            if cost > reach:
                break
            if not self.far_enough(u, v, apart):
                continue
            f = Frame(u, v, deg)
            g = f.shape(*r)
            if on is not None and not on.contains(g) or not self.clear(g, gap, door):
                continue
            if side is not None and not side(g):
                continue
            y = self.level(f, r, flat)
            if y is None:
                continue
            f.level = y
            return f
        return None

    # ------------------------------------------------------------------------------------------ kinds of places
    def around(self, near, reach, step=.8, deg=None):
        """Points round a middle in rings; deg: a direction, or None for eight."""
        out = []
        for q in np.arange(0, reach, step):
            n = max(1, int(q*math.tau/step/1.6))
            for i in range(n):
                a = math.tau*i/n+q
                for d in ((deg,) if deg is not None else (0, 45, 90, 135, 180, 225, 270, 315)[i % 2::2]):
                    out.append((q, near[0]+q*math.cos(a), near[1]+q*math.sin(a), d))
        return out

    def field(self, near, r, on, reach=40., deg=None, **k):
        """A free spot of open ground nearest to a point, one that can be walked to."""
        near_ = on is self.walk                             # on pavements there must be a way past
        k.setdefault('side', lambda g: self.outside.contains(g.representative_point()) and not (near_ and (self.drive.distance(g) < .4 or len(self.houses.query(g.buffer(.45), 'intersects')))))
        return self.best(self.around(near, reach, .8 if reach < 45 else 1.3, deg), r, on, **k)

    def kerb(self, near, r, reach=40., look='road', streets=None, back=0., **k):
        """On the pavement by the kerb. look: 'road' or 'wall', where its front points."""
        tries = []
        for s in self.c.streets:
            if not s.deck or s.kind == 'bridge' or streets and s.name not in streets and s.kind not in streets or s.line.distance(Point(near)) > reach+5:
                continue
            for t in np.arange(1., s.line.length-1, .7):
                p, q = s.line.interpolate(t-.3), s.line.interpolate(t+.3)
                d = np.array([q.x-p.x, q.y-p.y])/.6
                for side in (1, -1):
                    n = np.array([-d[1], d[0]])*side
                    deep = (r[3] if look == 'road' else -r[1])*K
                    at = np.array([(p.x+q.x)/2, (p.y+q.y)/2])+n*(s.deck/2+.2+deep+back)
                    z = -n if look == 'road' else n
                    tries.append((math.dist(at, near), *at, math.degrees(math.atan2(z[0], -z[1]))))
        room = lambda g: not len(self.houses.query(g.buffer(.45), 'intersects'))  # noqa: E731
        return self.best(tries, r, self.walk, reach=reach, side=room, **k)

    def wall(self, near, r, reach=60., cells=('house_ground', 'house_ground_arch'), between=True, mats=None, street=True, off=0., on=None, **k):
        """Against a house: in front of a ground-floor cell (off: share of its width beside its middle), or (between) of the bare wall between two of them."""
        tries = []
        for n, at, along, out, _, w, after, _, mat in self.cells:
            far = math.dist(at, near)
            if n not in cells or far > reach or mats and mat not in mats or between and after not in cells:
                continue
            p = at+along*w*(.5 if between else off)+out*.004
            tries.append((far, *p, math.degrees(math.atan2(along[1], along[0]))))
        on = on or (self.walk if street else None)
        q = (r[0], max(r[1], .06), r[2], r[3])
        def room(g):  # noqa: E306
            o = g.representative_point()
            return self.drive.distance(g) > (.42 if street else .15) and self.outside.contains(o)
        return self.best(tries, q, on, reach=reach, side=room, gap=.03, **k)

    def edge(self, near, r, reach=60., wet=None, over=0., quay=True, **k):
        """By the water, z out over it: r's far side stands over metres beyond the edge."""
        w = wet if wet is not None else self.roads.wet.difference(self.roads.bridges)
        tries = []
        for e in surface.lines(w.boundary.intersection(Point(near).buffer(reach))):
            for t in np.arange(.5, e.length-.5, .7):
                p, a, b = e.interpolate(t), e.interpolate(t-.4), e.interpolate(t+.4)
                d = np.array([b.x-a.x, b.y-a.y])
                d /= max(np.linalg.norm(d), 1e-9)
                n = np.array([-d[1], d[0]])
                if not w.contains(Point(p.x+n[0]*.3, p.y+n[1]*.3)):
                    n = -n
                at = np.array([p.x, p.y])+n*(over-r[3])*K
                tries.append((math.dist(at, near), *at, math.degrees(math.atan2(n[0], -n[1]))))
        sea = self.roads.wet.difference(self.roads.bridges)
        land = (lambda g: True) if over > 0 else (lambda g: not g.intersects(sea))
        rail = {i for i in range(len(self.who)) if self.out.names[self.out.things[self.who[i]]['mesh']] == 'railing'} if quay and not hasattr(self, 'rails') else getattr(self, 'rails', set())
        self.rails = rail
        keep = set(self.gone)
        self.gone |= {self.who[i] for i in rail} if quay else set()       # railings are no obstacle: we take them out below
        f = self.best(tries, r, None, reach=reach, side=land, door=False, **k)
        self.gone = keep
        return f

    def thing(self, near, name, reach=80., apart=APART, want=lambda th: True):
        """One of the things that stand there already, nearest to a point."""
        best = None
        for n in ((name,) if isinstance(name, str) else name):
            for i in self.things.get(n, ()):
                th = self.out.things[i]
                u, v = th['p'][0]/S, th['p'][2]/S
                d = math.dist((u, v), near)
                if i not in self.gone and d < reach and (best is None or d < best[0]) and self.far_enough(u, v, apart) and want(th):
                    best = d, i
        return None if best is None else best[1]

    def of(self, i):
        """The frame a thing stands in."""
        th = self.out.things[i]
        return Frame(th['p'][0]/S, th['p'][2]/S, th['yaw']*360/65536, float(th['p'][1]))

    def drop(self, i):
        self.gone.add(i)

    def weed(self, g, names=('tree', 'railing', 'bench', 'bed')):
        """Takes trees and the like out of a shape."""
        for i in self.there.query(g, 'intersects'):
            j = self.who[i]
            if self.out.names[self.out.things[j]['mesh']].startswith(names):
                self.gone.add(j)

    def street(self, name, t=.5):
        s = max((s for s in self.c.streets if s.name == name), key=lambda s: s.line.length)
        p = s.line.interpolate(t, True)
        return p.x, p.y

    def park(self, name):
        g = max((g for g, _, n in self.c.greens if n == name), key=lambda g: g.area)
        p = g.representative_point()
        return p.x, p.y


def facade_mat(q):
    from mesh import MATS
    return MATS[q['mats'][0]]


# ---------------------------------------------------------------------------------------------------- the props
def outline(m):
    """A finished model's box in level units, and whether it has panes one sees through."""
    from mesh import mat
    p, _, mm, *_ = m.arrays()
    return p.min(0), p.max(0), bool((mm == mat('carglass')).any())


class Nods(Finder):
    def register(self, name, build, far, body=None, near=0, reach=2., ground=True, **a):
        """body: None, 'fixed', or ('loose', matter, kg[, flags]); the box round the model is the body."""
        full = 'nod_'+name
        if full in self.out.number:
            return full
        o = dict(reach=reach, ground=ground, **a)
        fine = kit.make(thrift(build), True, full, SRC, **o)
        lo, hi, clear = outline(fine)
        change = near or min(max(np.linalg.norm(hi-lo)/2*18/S, 14), 60)      # blocks: where pack.py puts the far version
        far_ = kit.make(thrift(build, change/K*.0013), False, full, f'{SRC} {change:.1f}', **o) if far > 100 else None
        if far_ is None or far_.triangles() < 8:            # out of sight before a second version would pay: a speck stands for it
            d, near = fine.data, far+1
            far_ = kit.Ready(tuple(a[d[5][0]] for a in d[:5])+(np.array([[0, 1, 2]]),))

        def maker(q):
            return fine if q else far_
        if clear:
            maker.flags = 8
        if near:
            maker.near = near
        spec = None
        lo[1] = max(lo[1], 0.)
        if body == 'fixed':
            spec, bodies.TABLE[full] = ('fixed', 0), bodies.fixed('stone', bodies.box(*lo, *hi))
        elif body:
            _, matter, kg, *flags = body
            spec = ('loose', 'box', kg)
            part = bodies.drum((hi[0]-lo[0])/2, lo[1], hi[1]) if flags and flags[0] & bodies.ROLLS else bodies.box(*lo, *hi)
            bodies.TABLE[full] = bodies.loose(matter, kg, part, flags=flags[0] if flags else bodies.FLOATS if matter in ('wood', 'plastic', 'paper') else 0)
        else:
            bodies.TABLE[full] = None
        props.PROPS[full] = (maker, far, spec)
        self.out.number[full] = len(self.out.names)
        self.out.names.append(full)

        self.weight = getattr(self, 'weight', 0)+fine.triangles()+maker(False).triangles()
        return full

    def one(self, name, f, x=0., y=0., z=0., turn=0., scale=1., tint=0xFFFFFFFF, flags=0, seed=None, lie=False):
        """A registered prop (or one of the town's) in a frame; lie: on the ground there."""
        full = 'nod_'+name if 'nod_'+name in self.out.number else name
        u, v = f.uv(x, z)
        h = float(self.lie(u, v))+y*M if lie else f.y(y)
        self.out.thing(full, u*S, h, v*S, f.deg+turn, scale, tint, flags, seed)

    def scene(self, name, f, r=None):
        """Remembers that a scene stands here; r: ground nobody else may use."""
        self.scenes.append((name, (f.u, f.v), f))
        if r:
            self.mine.append(f.shape(*r))

    def miss(self, name):
        print(f'nods: no place for {name}', flush=True)

    def put(self, name, f, build, far, r=None, body=None, y=0., turn=0., scale=1., flags=0, seed=None, scene=True, **a):
        """The usual case: one model where the search found room."""
        if f is None:
            self.miss(name)
            return None
        self.register(name, build, far, body, **a)
        self.one(name, f, 0, y, 0, turn, scale, flags=flags, seed=seed)
        if scene:
            self.scene(name, f, r)
        return f

    # ------------------------------------------------------------------------------------------ marks on the ground
    def mark(self, f, pts, mat, tint=None, lift=3., level=None):
        """A flat shape on the land: corners (x, z) in metres of a frame."""
        g = Polygon([f.uv(x, z) for x, z in pts])
        self.f.lay(g if g.is_valid else g.buffer(0), (mat, tint) if tint is not None else mat, lift, level)

    def turf(self, shape, mat, cell, lift=0.):
        """Ground laid fine enough for a small hill: whatever lies on it later follows the same triangles."""
        a, b, c, d = shape.bounds
        shapely.prepare(shape)
        for i in range(int(a//cell), int(c//cell)+1):
            for j in range(int(b//cell), int(d//cell)+1):
                x, y = i*cell, j*cell
                if not shape.intersects(box(x, y, x+cell, y+cell)):
                    continue
                n = surface.flat_normal(self.lie, x+cell/2, y+cell/2)
                q = [(x, y), (x+cell, y), (x+cell, y+cell), (x, y+cell)]
                h = [float(self.lie(*p)) for p in q]
                for t in ((0, 1, 2), (0, 2, 3)):
                    tri = Polygon([q[s] for s in t])
                    e = np.linalg.solve(np.array([[*q[s], 1.] for s in t]), [h[s] for s in t])
                    for g in polygons(shape.intersection(tri), 1e-4):
                        p = np.asarray(g.exterior.coords)[:-1]
                        m = self.out.solid(min(max(p[:, 0].mean(), 0), SIZE-.01), min(max(p[:, 1].mean(), 0), SIZE-.01))
                        name, tint = m._m(mat)
                        for s in range(1, len(p)-1):
                            m.face([(u*S, e[0]*u+e[1]*v+e[2]+lift, v*S) for u, v in (p[0], p[s], p[s+1])], n, name, tint)

    def strip(self, f, pts, wide, mat, tint=None, lift=3.):
        self.f.ribbon([f.uv(x, z) for x, z in pts], -wide*K/2, wide*K/2, lift, lift, (mat, tint) if tint is not None else mat, step=.6)

    def puddle(self, f, x, z, a, b, seed=1, lift=4.):
        r = Random(seed)
        t = np.linspace(0, math.tau, 17)[:-1]
        q = [1+.22*math.sin(2*w+seed)+.10*r.uniform(-1, 1) for w in t]
        self.mark(f, [(x+a*k*math.cos(w), z+b*k*math.sin(w)) for w, k in zip(t, q)], 'glass', lift=lift)

    def sole(self, f, x, z, turn, left, tint=rgb(70, 72, 76), lift=3., long=1.):
        """A wet print of a shoe."""
        c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        k = -1 if left else 1
        for part in ([(-.036, -.01), (.036, -.01), (.046, .06), (.034, .135), (-.02, .145), (-.042, .07)], [(-.03, -.12), (.03, -.12), (.034, -.045), (-.034, -.045)]):
            q = [(k*a*long, b*long) for a, b in part]
            self.mark(f, [(x+a*c+b*s, z-a*s+b*c) for a, b in q][::k], 'paintline', tint, lift)

    def solids(self, f, rects, stand=None):
        """Walls for whoever runs into them: (x0, z0, x1, z1, foot, top) in metres."""
        for x0, z0, x1, z1, y0, y1 in rects:
            ring = f.ring([(x0, z0), (x1, z0), (x1, z1), (x0, z1)])
            if not Polygon(ring).exterior.is_ccw:
                ring = ring[::-1]
            self.t.b.houses.append(Mass(ring, f.y(y0), f.y(y1), None if stand is None else f.y(stand)))

    def bar(self, f, pts, half, high, matter='stone', low=-.3):
        """A thin wall along points (x, z)."""
        self.out.walls += bodies.along([f.uv(x, z) for x, z in pts], 0, half*K, low*M, high*M, matter, self.lie)

    def lamp(self, f, x, y, z, reach, colour=(1., .74, .42), power=1.2):
        u, v = f.uv(x, z)
        self.out.lamps.append((u*S, f.y(y), v*S, reach*M, *colour, power))

    def plot(self, name, flat=False):
        """The frame of a plot, level with the highest ground at its front (or everywhere)."""
        f = self.c.nods.get(name)
        if f is None:
            return None
        r = self.c.nod_ground[name]
        zs = (0, r[1]/2, r[1]+1) if not flat else (0,)
        f.level = max(float(self.lie(*f.uv(x, z))) for x in (r[0]*.8, 0, r[2]*.8) for z in zs)
        self.mine.append(f.shape(*r))
        self.scenes.append((name, f.uv(0, r[1]/3), f))
        return f


def place(t, roads, f):
    import nods_plan
    for name, cell in HILLS.items():
        if name in t.c.nods:
            t.yards.append((t.c.nods[name].shape(*t.c.nod_ground[name]), 'grass'))
    t.nods = n = Nods(t, roads, f)
    for name, cell in HILLS.items():
        if name in t.c.nods:
            n.turf(t.c.nods[name].shape(*t.c.nod_ground[name]), 'grass', cell)
    nods_plan.run(n)
    if n.gone:
        t.out.things = [th for i, th in enumerate(t.out.things) if i not in n.gone]
    return f'nods: {len(n.scenes)} scenes, {n.weight} triangles in their models'

