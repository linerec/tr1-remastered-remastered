"""How Kingsmere grew: streets and building land, century by century.

A walled town on a hill above a river crossing. Roads wander from its gates to four villages. The wall comes down and
becomes a boulevard, landowners lay out their fields one at a time and never quite in line with each other, the railway
and the docks cut across, bombs and planners leave gaps, and glass rises round the old basins. Every later step takes
the ground as the earlier ones left it, so no two quarters share a direction.

One unit is a block (1024 level units, about 2.4 m). u runs east from level x -180, v north from level z 488.
Needs shapely and scipy: run it with the city environment, see README.md.
"""
import math
from dataclasses import dataclass, field
from random import Random

import numpy as np
import shapely
import shapely.affinity as af
from shapely.geometry import LineString, MultiPolygon, Point, Polygon, box
from shapely.ops import unary_union

SIZE = 512
U0, V0 = -180, 488
HEART = (198., 294.)              # the market cross


# ------------------------------------------------------------------------------------------------ small geometry
def smooth(points, step=3., closed=False):
    """A road through the points: centripetal Catmull-Rom, sampled every step."""
    p = np.asarray(points, float)
    if closed:
        p = np.concatenate([p[-1:], p, p[:2]])
    else:
        p = np.concatenate([2*p[:1]-p[1:2], p, 2*p[-1:]-p[-2:-1]])
    out = []
    for a, b, c, d in zip(p[:-3], p[1:-2], p[2:-1], p[3:]):
        t = np.cumsum([0]+[max(np.linalg.norm(y-x)**.5, 1e-3) for x, y in ((a, b), (b, c), (c, d))])
        n = max(2, int(np.linalg.norm(c-b)/step))
        for s in np.linspace(t[1], t[2], n, endpoint=False):
            q = [a, b, c, d]
            for k in range(1, 4):
                q = [((t[i+k]-s)*q[i]+(s-t[i])*q[i+1])/(t[i+k]-t[i]) for i in range(4-k)]
            out.append(q[0])
    if not closed:
        out.append(p[-2])
    return np.array(out)


def wander(points, r, much, every=24.):
    """Paths bend round things nobody remembers."""
    p = smooth(points)
    s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
    n = max(3, int(s[-1]/every)+2)
    knots = np.interp(s, np.linspace(0, s[-1], n), [0.]+[r.uniform(-much, much) for _ in range(n-2)]+[0.])
    d = np.gradient(p, axis=0)
    d /= np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-9)
    return p+np.stack([-d[:, 1], d[:, 0]], 1)*knots[:, None]


def polygons(g, least=0.):
    if g.is_empty:
        return []
    gs = g.geoms if hasattr(g, 'geoms') else [g]
    return [x for x in gs if isinstance(x, Polygon) and x.area > least]


def noise2(x, y, seed=0):
    """Smooth noise in -1..1."""
    def h(i, j):
        n = np.sin(i*127.1+j*311.7+seed*74.7)*43758.5453
        return n-np.floor(n)
    i, j = np.floor(x), np.floor(y)
    f, g = x-i, y-j
    f, g = f*f*(3-2*f), g*g*(3-2*g)
    return 2*((h(i, j)*(1-f)+h(i+1, j)*f)*(1-g)+(h(i, j+1)*(1-f)+h(i+1, j+1)*f)*g)-1


# ------------------------------------------------------------------------------------------------ water and land
RIVER = [(-14, 268), (40, 250), (92, 232), (134, 232), (170, 246), (204, 249), (240, 238), (284, 220), (322, 214), (356, 216)]
WIDTH = [17, 17, 19, 20, 20, 21, 23, 26, 32, 40]
COAST = [(330, -20), (331, 30), (336, 70), (343, 110), (350, 150), (352, 182), (351, 206), (354, 240), (366, 262), (392, 276), (424, 282),
         (452, 296), (470, 322), (482, 360), (486, 410), (484, 460), (492, 530)]


def water():
    mid = smooth(RIVER, 4.)
    s = np.linspace(0, 1, len(mid))
    w = np.interp(s, np.linspace(0, 1, len(WIDTH)), WIDTH)/2+1.1*noise2(s*31, s*0, 5)
    d = np.gradient(mid, axis=0)
    d /= np.linalg.norm(d, axis=1, keepdims=True)
    n = np.stack([-d[:, 1], d[:, 0]], 1)
    river = Polygon(np.concatenate([mid+n*w[:, None], (mid-n*w[:, None])[::-1]])).buffer(0)
    coast = smooth(COAST, 4.)
    sea = Polygon(np.concatenate([coast, [(700, 530), (700, -20)]])).buffer(0)
    # Basins dug for the trade: the old dock by the river mouth, the long one of the eighties' towers.
    old_dock = af.rotate(box(322, 246, 352, 262), 12)
    cut = LineString([(346, 250), (366, 256)]).buffer(3.2, cap_style=2)
    long_dock = af.rotate(box(372, 318, 450, 336), 9)
    lock = LineString([(446, 330), (482, 336)]).buffer(4., cap_style=2)
    return dict(river=river, sea=sea, docks=unary_union([old_dock, cut, long_dock, lock]))


class Ground:
    """The lie of the land in level units, y up from the quays."""

    def __init__(self, wet, edge=None):
        self.edge = edge if edge is not None else np.full(SIZE+1, 3200.)
        d = shapely.boundary(wet)
        g = np.arange(0, SIZE+1, 4.)
        a, b = np.meshgrid(g, g, indexing='ij')
        pts = shapely.points(a, b)
        self.far = np.where(shapely.contains(wet, pts), 0, shapely.distance(d, pts))
        self.n = len(g)

    def __call__(self, u, v):
        u, v = np.asarray(u, float), np.asarray(v, float)
        a, b = np.clip(u/4, 0, self.n-1.001), np.clip(v/4, 0, self.n-1.001)
        i, j = a.astype(int), b.astype(int)
        f, g = a-i, b-j
        F = self.far
        near = (F[i, j]*(1-f)+F[i+1, j]*f)*(1-g)+(F[i, j+1]*(1-f)+F[i+1, j+1]*f)*g

        def bump(cu, cv, ru, rv, h):
            q = ((u-cu)/ru)**2+((v-cv)/rv)**2
            return h*np.exp(-q)

        def ease(x):
            x = np.clip(x, 0, 1)
            return x*x*(3-2*x)
        h = bump(192, 300, 34, 30, 2700)+bump(169, 318, 11, 11, 2300)      # the town's hill, the castle's mound
        h += bump(40, 452, 90, 80, 5200)+bump(100, 130, 60, 50, 1100)+bump(262, 372, 60, 40, 700)
        h += 300*noise2(u/37, v/37, 1)+120*noise2(u/15, v/15, 2)
        h *= ease((near-5)/26)
        # The ridge the A37 comes over.
        e = np.interp(u, np.arange(SIZE+1), self.edge)
        t = ease(1-v/86)
        return h*(1-ease(1-v/60))+e*t*np.where(u > 318, ease((345-u)/27), 1)


# ------------------------------------------------------------------------------------------------ streets
@dataclass
class Street:
    line: LineString
    width: float               # between the houses
    deck: float                # carriageway, 0 where nobody drives
    kind: str                  # lane, old, road, avenue, dual, estate, mews, quay, walk
    year: int
    name: str = ''
    ident: int = 0


@dataclass
class Block:
    shape: Polygon
    zone: str
    year: int
    name: str = ''
    ident: int = 0


@dataclass
class City:
    wet: dict = None
    ground: Ground = None
    streets: list = field(default_factory=list)
    blocks: list = field(default_factory=list)
    greens: list = field(default_factory=list)       # (polygon, kind, name)
    places: list = field(default_factory=list)       # (polygon, kind, name): paved
    sites: list = field(default_factory=list)        # (polygon, what, name): one building or group each
    wall: LineString = None
    bridges: list = field(default_factory=list)
    circuses: list = field(default_factory=list)     # roundabouts (u, v, radius)
    land: object = None


PRIME = [
    # name, kind, width, deck, year, how much it wanders, points
    ('High Street', 'old', 8.5, 4.5, 1150, 1.2, [(203, 262), (202, 274), (196, 287), (200, 300), (196, 316), (199, 334)]),
    ('Cheap Street', 'old', 7.5, 4., 1180, 1.4, [(152, 292), (170, 288), (184, 292), (196, 289), (214, 297), (232, 293), (245, 299)]),
    ('North Road', 'road', 10.5, 6., 1300, 3., [(199, 334), (202, 356), (194, 382), (203, 414), (197, 446), (206, 480), (204, 530)]),
    ('Alder Road', 'road', 10., 6., 1320, 3.4, [(152, 292), (142, 314), (124, 338), (110, 366), (88, 394), (62, 428), (44, 470), (36, 530)]),
    ('Abbey Road', 'road', 9.5, 5., 1340, 3., [(152, 292), (128, 290), (100, 300), (66, 296), (28, 310), (-16, 306)]),
    ('Dock Road', 'road', 11., 6., 1420, 2.6, [(245, 299), (270, 292), (298, 284), (322, 290), (352, 298), (376, 304), (420, 306), (458, 318)]),
    ('Mercer Road', 'road', 10.5, 6., 1500, 3.2, [(245, 299), (262, 322), (286, 340), (318, 358), (352, 372), (392, 398), (432, 418), (468, 452), (474, 530)]),
    ('Kingsway', 'avenue', 13., 8., 1300, 2.2, [(200, 236), (201, 214), (194, 186), (202, 156), (212, 124), (206, 92), (209, 56), (204, 24), (204, -16)]),
    ('St Agnes Road', 'road', 9.5, 5., 1350, 3., [(199, 224), (176, 208), (148, 200), (118, 178), (92, 170), (56, 150), (20, 152), (-16, 146)]),
    ('Wharf Road', 'road', 10., 6., 1450, 2.4, [(200, 218), (228, 208), (258, 200), (290, 188), (316, 176), (326, 146), (318, 108), (322, 66), (318, 30), (320, -16)]),
    ('Embankment', 'quay', 9., 5., 1868, .6, [(204, 262), (226, 257), (250, 253), (284, 239), (312, 234), (334, 238), (322, 262), (322, 290)]),
    ('Bankside', 'quay', 8., 4.5, 1790, .8, [(150, 214), (176, 228), (199, 232), (232, 222), (264, 207), (300, 197), (336, 196), (341, 178), (326, 146)]),
]
BRIDGES = [('Old Bridge', 9., 5., 1190, [(200, 234), (203, 264)]), ('Victoria Bridge', 13., 8., 1871, [(243, 214), (247, 258)]),
           ('Mill Bridge', 7., 4., 1720, [(120, 216), (124, 250)])]
RINGWAY = [(209, 62), (170, 54), (126, 60), (86, 84), (62, 122), (54, 170), (56, 214), (58, 252), (52, 300), (62, 348), (84, 394), (110, 430), (150, 456),
           (200, 460), (252, 452), (300, 462), (352, 458), (400, 440), (434, 420)]
VILLAGES = [('St Agnes', (96, 170), 23), ('Alder End', (88, 394), 21), ('Northfield', (201, 418), 20), ('Shipley Wharf', (319, 118), 19)]


def nearest(streets, p, kinds=None):
    best = min((s for s in streets if not kinds or s.kind in kinds), key=lambda s: s.line.distance(p))
    return best.line.interpolate(best.line.project(p))


class Grower:
    def __init__(self, seed=1190, edge=None):
        self.r = Random(seed)
        self.c = City()
        self.c.wet = water()
        self.wet = unary_union(list(self.c.wet.values()))
        self.c.ground = Ground(self.wet, edge)
        self.c.land = box(0, 0, SIZE, SIZE).difference(self.wet)
        self.count = 0
        self.closed = Polygon()

    def street(self, pts, width, deck, kind, year, name='', clip=True):
        line = LineString(pts)
        if clip:
            line = line.intersection(box(-2, -2, SIZE+2, SIZE+2))
            if line.is_empty:
                return None
            if line.geom_type != 'LineString':
                line = max(line.geoms, key=lambda g: g.length)
        if kind in ('lane', 'old', 'road', 'estate', 'mews') and year == 0 or kind == 'estate':
            line = line.difference(self.closed)
            if line.is_empty:
                return None
            if line.geom_type != 'LineString':
                line = max(line.geoms, key=lambda g: g.length)
            if line.length < 4:
                return None
        self.count += 1
        s = Street(line, width, deck, kind, year, name, self.count)
        self.c.streets.append(s)
        return s

    # -------------------------------------------------------------------------------- the frame
    def frame(self):
        r, c = self.r, self.c
        # The wall: an oval that follows the hill and gives way to the river.
        ring = []
        for k in range(26):
            a = 2*math.pi*k/26
            q = 47+3.5*r.uniform(-1, 1)+(3 if math.cos(a-2.4) > .8 else 0)
            ring.append((HEART[0]+q*math.cos(a), HEART[1]-2+q*.86*math.sin(a)))
        wall = Polygon(smooth(ring, 3., True)).difference(self.wet.buffer(7)).buffer(-2).buffer(2)
        self.inside = max(polygons(wall), key=lambda g: g.area)
        c.wall = LineString(self.inside.exterior.coords)
        for name, kind, width, deck, year, much, pts in PRIME:
            self.street(wander(pts, r, much), width, deck, kind, year, name)
        for name, width, deck, year, pts in BRIDGES:
            s = self.street(pts, width, deck, 'bridge', year, name)
            c.bridges.append(s)
        # Victoria's straight cut: from the new bridge into the old town's side and out to the station.
        self.street(smooth([(243, 214), (236, 196), (222, 176), (206, 158)]), 12., 8., 'avenue', 1871, 'Victoria Street')
        self.street(smooth([(247, 258), (249, 280), (247, 299), (252, 330), (256, 372), (258, 402)]), 13., 8., 'avenue', 1871, 'Station Parade')
        self.street(smooth([(120, 216), (112, 198), (100, 180)]), 7.5, 4.5, 'road', 1720, 'Mill Lane')
        self.street(smooth([(124, 250), (126, 268), (130, 290)]), 7.5, 4.5, 'road', 1720, 'Tanners Hill')
        # Where the wall stood: a planted boulevard outside, open to the river.
        walk = LineString(self.inside.buffer(6.5).exterior.coords)
        walk = walk.difference(self.wet.buffer(15))
        if walk.geom_type != 'LineString':
            walk = shapely.line_merge(walk)
            if walk.geom_type != 'LineString':
                walk = max(walk.geoms, key=lambda g: g.length)
        self.street(walk.simplify(.4).coords, 13., 6., 'avenue', 1790, 'The Walls')
        self.street(wander(RINGWAY, r, .5), 15., 10., 'dual', 1964, 'Ringway')

        # Roundabouts where the Ringway meets the old roads.
        way = c.streets[-1]
        for s in list(c.streets):
            if s.kind in ('road', 'avenue') and s is not way and s.name != 'The Walls':
                hit = s.line.intersection(way.line)
                for p in (hit.geoms if hasattr(hit, 'geoms') else [hit]):
                    if not hit.is_empty and p.geom_type == 'Point' and all(p.distance(Point(x[:2])) > 30 for x in c.circuses):
                        c.circuses.append((p.x, p.y, 9.))
        c.circuses.append((*nearest([s for s in c.streets if s.name == 'Cheap Street'], Point(247, 299)).coords[0], 9.))

    def places(self):
        """Ground set aside before anyone builds on it."""
        c, r = self.c, self.r
        cross = nearest(c.streets, Point(HEART), ('old',))
        market = Polygon([(cross.x+a, cross.y+b) for a, b in ((-13, -5), (-3, -8.5), (11, -5), (14, 3), (5, 9), (-4, 12), (-8, 4))]).buffer(1.2)
        c.places.append((market, 'market', 'Market Place'))
        minster = af.rotate(box(-17, -12, 17, 12), 14)
        c.places.append((af.translate(minster, 172, 276).buffer(1.5), 'close', 'Minster Close'))
        c.greens.append((Point(168, 317).buffer(12.5), 'castle', 'Castle Mound'))
        c.greens.append((Polygon(smooth([(196+x, 414+y) for x, y in ((8, -9), (17, -3), (14, 10), (7, 13))], 2, True)).buffer(.5), 'green', 'Northfield Green'))
        c.greens.append((Polygon([(98, 172), (114, 182), (112, 162), (101, 160)]).buffer(1.), 'green', 'St Agnes Green'))
        c.greens.append((Polygon(smooth([(92, 388), (104, 384), (112, 392), (102, 402)], 2, True)), 'green', 'Alder Green'))
        park = Polygon(smooth([(282, 372), (306, 366), (332, 380), (344, 402), (330, 424), (300, 426), (280, 404)], 3, True))
        c.greens.append((park, 'park', "Queen's Park"))
        water_side = Polygon(smooth([(70, 262), (96, 246), (112, 250), (112, 276), (88, 284), (68, 280)], 3, True))
        c.greens.append((water_side, 'park', 'Abbey Meadows'))
        c.places.append((af.rotate(box(252, 330, 280, 352), -14), 'square', 'Exchange Square'))
        c.sites.append((af.rotate(box(244, 402, 276, 438), 4), 'station', 'Kingsmere Central'))
        c.sites.append((af.rotate(box(262, 264, 288, 280), -12), 'cityhall', 'City Hall'))
        c.sites.append((af.rotate(box(24, 262, 50, 292), 9), 'power', 'Weir Lane Power Station'))
        c.places.append((Polygon([(323, 74), (333, 72), (336, 104), (324, 100)]), 'fair', 'Pleasure Beach'))

    # -------------------------------------------------------------------------------- zones
    def zone(self, p):
        """What kind of quarter this is, and when it was laid out."""
        u, v = p.x, p.y
        d = math.hypot(u-HEART[0], (v-HEART[1])*1.05)
        if self.inside.buffer(1).contains(p):
            return 'old', 1250+int(d*4)
        for name, (a, b), q in VILLAGES:
            if math.hypot(u-a, v-b) < q:
                return 'village', 1500
        if u > 356 and 262 < v < 372:
            return 'docklands', 1986
        if u > 440 or (u > 392 and v > 430):
            return 'port', 1905
        if u > 262 and v < 236 and v > 126:
            return 'wharf', 1845
        if u < 58:
            return ('estate', 1966) if v < 250 else ('works', 1955) if v < 340 else ('suburb', 1932)
        if v < 66:
            return ('suburb', 1934) if u < 190 else ('estate', 1968)
        if u > 252 and v < 118:
            return 'terrace', 1896
        if v > 462:
            return ('works', 1910) if u > 230 else ('suburb', 1930)
        if u < 118 and 96 < v < 150:
            return 'estate', 1965
        if 236 < u < 330 and 292 < v < 372:
            return 'city', 1885
        if 236 < u < 292 and v >= 372:
            return 'station', 1878
        if d < 96 and v > 262:
            return 'georgian' if u < 200 else 'city', 1800
        if v < 262 and d < 120 and v > 150 and 150 < u < 262:
            return 'borough', 1860
        if v > 440 or u > 330:
            return 'works', 1890
        return 'terrace', 1875+int(d/8)

    # -------------------------------------------------------------------------------- filling in
    def infill(self):
        c = self.c
        self.closed = unary_union([g.buffer(-.6) for g, *_ in c.places+c.greens+c.sites]+[self.wet.buffer(5)])
        used = [s.line.buffer(s.width/2, cap_style=1 if s.kind in ('lane', 'old', 'road') else 2) for s in c.streets]
        used += [Point(x, y).buffer(q+5.5) for x, y, q in c.circuses]
        used += [g for g, *_ in c.places+c.greens+c.sites]
        shore = self.wet.buffer(6.5)
        rest = self.c.land.intersection(box(5, 5, SIZE-5, SIZE-5)).difference(unary_union(used)).difference(shore)
        parts = sorted(polygons(rest, 30), key=lambda g: g.representative_point().distance(Point(HEART)))
        for g in parts:
            self.quarter(g)

    def quarter(self, g):
        """A field between old roads: cut it by zone if it is large, then divide each piece its own way."""
        zones = {}
        n = max(1, int(g.area/500))
        for _ in range(n*3):
            p = self.inner_point(g)
            z = self.zone(p)
            zones[z[0]] = zones.get(z[0], 0)+1
        main = max(zones, key=zones.get)
        if len(zones) > 1 and g.area > 2600 and zones[main] < .85*sum(zones.values()):
            for q in self.cut(g, 7.5, 'road', 4.5, .12):
                self.quarter(q)
            return
        z, year = self.zone(g.representative_point())
        if z != main:
            z = main
        how = dict(old=self.old, village=self.old, georgian=self.estate_grid, terrace=self.rows, borough=self.organic, city=self.organic,
                   station=self.organic, wharf=self.organic, docklands=self.large, port=self.large, works=self.large, estate=self.large,
                   suburb=self.curves)[z]
        how(g, z, year)

    def inner_point(self, g):
        a, b, x, y = g.bounds
        for _ in range(60):
            p = Point(self.r.uniform(a, x), self.r.uniform(b, y))
            if g.contains(p):
                return p
        return g.representative_point()

    def finish(self, g, z, year):
        """A piece of building land with worn corners."""
        q = {'old': .5, 'village': .7}.get(z, 1.1)
        for part in polygons(g.buffer(-q, join_style=2).buffer(q, quad_segs=2), 14):
            self.c.blocks.append(Block(part.simplify(.12), z, year, ident=len(self.c.blocks)))

    def cut(self, g, width, kind, deck, bend, at=None, angle=None, name=''):
        """One new street straight through a field, a little crooked."""
        r = self.r
        rect = np.array(g.minimum_rotated_rectangle.exterior.coords)[:4]
        e = [rect[1]-rect[0], rect[2]-rect[1]]
        k = 0 if np.linalg.norm(e[0]) >= np.linalg.norm(e[1]) else 1
        long = e[k]
        length = np.linalg.norm(long)
        long = long/length
        across = np.array([-long[1], long[0]])
        t = (r.uniform(.4, .6) if at is None else at)
        mid = rect.mean(0)+long*length*(t-.5)
        a = math.radians(r.gauss(0, 7) if angle is None else angle)
        d = across*math.cos(a)+long*math.sin(a)
        reach = np.linalg.norm(e[1-k])*.75+6
        side = np.array([-d[1], d[0]])
        q = [mid+d*reach*s+side*reach*bend*r.uniform(-1, 1)*(abs(s) < .9) for s in (-1, -.45, 0, .45, 1)]
        line = LineString(smooth(q, 3.))
        inside = line.intersection(g.buffer(width*.6))
        if inside.is_empty:
            return [g]
        for piece in (inside.geoms if hasattr(inside, 'geoms') else [inside]):
            if piece.geom_type == 'LineString' and piece.length > 3:
                self.street(piece.coords, width, deck, kind, 0, name)
        return polygons(g.difference(line.buffer(width/2, cap_style=2)), 8)

    def side(self, g):
        rect = np.array(g.minimum_rotated_rectangle.exterior.coords)[:4]
        e = sorted((np.linalg.norm(rect[1]-rect[0]), np.linalg.norm(rect[2]-rect[1])))
        return e

    def old(self, g, z, year):
        """Lanes between crofts: narrow, crooked, now and then a court that leads nowhere."""
        lo, hi = self.side(g)
        if g.area < self.r.uniform(170, 430) or lo < 12:
            self.finish(g, z, year)
            return
        w = self.r.choice((2.6, 3.2, 3.8, 4.6, 5.6))
        for q in self.cut(g, w, 'lane' if w < 4.4 else 'old', 0 if w < 4.4 else 3., .16, angle=self.r.gauss(0, 13)):
            self.old(q, z, year)

    def organic(self, g, z, year):
        """The nineteenth century's hurry: whatever fits between two roads that are already there."""
        lo, hi = self.side(g)
        least = {'borough': 620, 'city': 800, 'station': 1050, 'wharf': 900}[z]
        if g.area < least*self.r.uniform(.8, 1.7) or lo < 24:
            if z in ('city', 'borough') and lo > 21 and self.r.random() < .5:
                for q in self.cut(g, 3., 'mews', 0, .06):        # a passage, later an arcade
                    self.finish(q, z, year)
                return
            self.finish(g, z, year)
            return
        w, deck = self.r.choice(((7., 4.), (7.5, 4.), (8.5, 4.5), (6., 3.)))
        for q in self.cut(g, w, 'road', deck, .05, angle=self.r.gauss(0, 9)):
            self.organic(q, z, year)

    def frame_of(self, g):
        """The direction a surveyor took from the longest hedge."""
        ring = np.array(g.exterior.simplify(1.5).coords)
        e = np.diff(ring, axis=0)
        k = np.argmax(np.linalg.norm(e, axis=1))
        a = math.degrees(math.atan2(e[k][1], e[k][0]))
        return a, ring.mean(0)

    def estate_grid(self, g, z, year):
        """Squares and long terraces of one landowner, all in one direction: his."""
        r = self.r
        a, o = self.frame_of(g)
        f = af.rotate(g, -a, origin=tuple(o))
        x0, y0, x1, y1 = f.bounds
        ys = self.spread(y0, y1, 25, 31)
        cuts = []
        for y in ys[1:-1]:
            cuts.append((LineString([(x0-5, y), (x1+5, y)]), 8., 4.5, 'estate'))
        for i in range(len(ys)-1):
            for x in self.spread(x0, x1, 36, 54, r.uniform(-10, 10))[1:-1]:
                cuts.append((LineString([(x, ys[i]-(4 if i else 9)), (x+r.uniform(-1, 1), ys[i+1]+(4 if i < len(ys)-2 else 9))]), 7.5, 4.5, 'estate'))
        gone = []
        for line, w, deck, kind in cuts:
            line = af.rotate(line, a, origin=tuple(o)).intersection(g.buffer(4))
            for piece in (line.geoms if hasattr(line, 'geoms') else [line]):
                if piece.geom_type == 'LineString' and piece.length > 8:
                    self.street(piece.coords, w, deck, kind, year)
                    gone.append(piece.buffer(w/2, cap_style=2))
        rest = polygons(g.difference(unary_union(gone)) if gone else g, 14)
        rest.sort(key=lambda q: -q.area)
        garden = [q for q in rest if 900 < q.area < 2300 and min(self.side(q)) > 19]
        square = r.choice(garden) if garden and g.area > 4200 else None
        for q in rest:
            if q is square:
                self.c.greens.append((q.buffer(-.4), 'garden', r.choice(('Bedford Gardens', 'Mecklen Square', 'Portman Crescent Gardens', 'Clarence Square'))))
            else:
                self.finish(q, z, year)

    def spread(self, a, b, lo, hi, shift=0.):
        n = max(1, round((b-a)/self.r.uniform(lo, hi)))
        step = (b-a)/n
        return [a]+[a+step*i+self.r.uniform(-.09, .09)*step+(shift if n > 1 else 0) for i in range(1, n)]+[b]

    def rows(self, g, z, year):
        """Speculators' terraces: parallel streets as close as the by-laws allowed."""
        r = self.r
        if g.area > 6500 or (g.area > 4200 and r.random() < .55):
            for q in self.cut(g, 8.5, 'road', 5., .10):
                self.rows(q, z, year)
            return
        a, o = self.frame_of(g)
        f = af.rotate(g, -a, origin=tuple(o))
        x0, y0, x1, y1 = f.bounds
        if (y1-y0) < 26:
            self.finish(g, z, year)
            return
        bow = r.choice((0, 0, 0, r.uniform(-.07, .07)))
        gone = []
        for y in self.spread(y0, y1, 21, 25.5)[1:-1]:
            n = 9
            xs = np.linspace(x0-4, x1+4, n)
            m = (x0+x1)/2
            pts = [(x, y+bow*((x-m)**2-((x1-x0)/2)**2)/max(x1-x0, 1)*2) for x in xs]
            gone.append((LineString(pts), 7., 4.))
        if x1-x0 > 66:
            for x in self.spread(x0, x1, 42, 62)[1:-1]:
                gone.append((LineString([(x, y0-4), (x+r.uniform(-3, 3), y1+4)]), 7.5, 4.5))
        cover = []
        for line, w, deck in gone:
            line = af.rotate(line, a, origin=tuple(o)).intersection(g.buffer(4))
            for piece in (line.geoms if hasattr(line, 'geoms') else [line]):
                if piece.geom_type == 'LineString' and piece.length > 8:
                    self.street(piece.coords, w, deck, 'estate', year)
                    cover.append(piece.buffer(w/2, cap_style=2))
        for q in polygons(g.difference(unary_union(cover)) if cover else g, 14):
            self.finish(q, z, year)

    def curves(self, g, z, year):
        """Between the wars: crescents and closes."""
        if g.area < self.r.uniform(1500, 2600) or min(self.side(g)) < 26:
            self.finish(g, z, year)
            return
        for q in self.cut(g, 8., 'estate', 4.5, .34):
            self.curves(q, z, year)

    def large(self, g, z, year):
        least = {'docklands': 1800, 'port': 3000, 'works': 1900, 'estate': 2600}[z]
        if g.area < least*self.r.uniform(.9, 1.7) or min(self.side(g)) < 30:
            self.finish(g, z, year)
            return
        for q in self.cut(g, 9.5, 'road', 6., .03 if z != 'estate' else .16):
            self.large(q, z, year)

    def grow(self):
        self.frame()
        self.places()
        self.infill()
        return self.c


def build(seed=1190, edge=None):
    return Grower(seed, edge).grow()


ZONES = {'old': (196, 120, 84), 'village': (208, 148, 96), 'georgian': (222, 200, 150), 'terrace': (184, 96, 80), 'borough': (176, 120, 110),
         'city': (150, 130, 170), 'station': (130, 120, 140), 'wharf': (140, 90, 70), 'docklands': (110, 160, 190), 'port': (150, 150, 150),
         'works': (128, 128, 118), 'estate': (170, 170, 200), 'suburb': (196, 176, 130)}


def picture(c, path, k=3):
    from PIL import Image, ImageDraw
    n = SIZE*k
    g = np.arange(0, SIZE, 1.)
    a, b = np.meshgrid(g, g, indexing='ij')
    h = c.ground(a, b)
    base = np.clip(np.stack([214+h*.006, 206+h*.004, 186+h*.0], -1), 0, 255).astype(np.uint8)
    im = Image.fromarray(np.transpose(base, (1, 0, 2))[::-1]).resize((n, n), 1)
    d = ImageDraw.Draw(im)

    def draw(p, fill, outline=None):
        for q in polygons(p):
            d.polygon([(x*k, n-y*k) for x, y in q.exterior.coords], fill=fill, outline=outline)
            for i in q.interiors:
                d.polygon([(x*k, n-y*k) for x, y in i.coords], fill=(214, 206, 186))
    for p, *_ in c.greens:
        draw(p, (126, 166, 92))
    for p, *_ in c.places:
        draw(p, (232, 220, 186))
    for b in c.blocks:
        draw(b.shape, ZONES[b.zone], (90, 70, 60))
    for p, *_ in c.sites:
        draw(p, (120, 60, 60))
    for w in c.wet.values():
        draw(w, (92, 132, 164))
    for s in c.streets:
        if s.deck:
            d.line([(x*k, n-y*k) for x, y in s.line.coords], fill=(250, 246, 236) if s.kind != 'dual' else (250, 214, 120), width=max(1, int(s.deck*k*.55)))
    for x, y, q in c.circuses:
        d.ellipse([(x-q)*k, n-(y+q)*k, (x+q)*k, n-(y-q)*k], outline=(250, 214, 120), width=4)
    im.save(path)


if __name__ == '__main__':
    import sys
    import time
    t = time.time()
    q = build(int(sys.argv[2]) if len(sys.argv) > 2 else 1190)
    print(f'{time.time()-t:.1f} s', len(q.streets), 'streets', len(q.blocks), 'blocks', round(sum(s.line.length for s in q.streets)*2.36/1000, 1), 'km')
    picture(q, sys.argv[1])
