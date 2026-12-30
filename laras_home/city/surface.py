"""The ground: carriageways, pavements, yards and greens laid over the hills, kerbs and quays along their edges, paint.

Every surface is a set of polygons. They are cut along one grid of squares, so neighbours share their corners and the
slope of the land runs through all of them without a seam.
"""
import math
from random import Random

import mapbox_earcut as earcut
import numpy as np
import shapely
from shapely.geometry import LineString, MultiLineString, Point, Polygon, box
from shapely.ops import unary_union

import bodies
from buildings import NEUTRAL, rgb
from growth import SIZE, polygons

S = 1024.
CELL = 4
DROP = 48.                      # a kerb
WATER_Y = -2560.                   # low tide: level with the sea the game draws beyond the coast
BED_Y = WATER_Y-1700.              # kBed in src/city_gl.h
YELLOW = rgb(232, 178, 40)


def flat_normal(lie, u, v):
    e = .5
    return np.array([-(lie(u+e, v)-lie(u-e, v))/(2*e*S), 1., -(lie(u, v+e)-lie(u, v-e))/(2*e*S)])


def squares(g, size=64, x=0, y=0):
    """Pieces of g square by square, down to CELL."""
    out = []

    def go(p, x, y, s):
        try:
            p = shapely.clip_by_rect(p, x, y, x+s, y+s)
        except shapely.errors.GEOSException:        # it gives up on slivers
            p = p.buffer(0).intersection(box(x, y, x+s, y+s))
        if p.is_empty:
            return
        if s <= CELL:
            out.extend(q for q in polygons(p, 1e-4))
            return
        h = s//2
        for a in (0, h):
            for b in (0, h):
                go(p, x+a, y+b, h)
    x0, y0, x1, y1 = g.bounds
    for a in range(max(0, int(x0)//size*size), min(SIZE, int(x1)+1), size):
        for b in range(max(0, int(y0)//size*size), min(SIZE, int(y1)+1), size):
            go(g, a, b, size)
    return out


class Surface:
    def __init__(self, out, lie):
        self.out, self.lie = out, lie
        self.count = 0
        self.plats, self.ladders = [], []        # stairs and landings; places to climb

    def lay(self, g, mat, lift=0., level=None):
        """Cover polygons with a material. level: a fixed height instead of the land's."""
        if g.is_empty:
            return
        for p in polygons(g):
            if p.area < .02:
                continue
            for q in squares(p):
                rings = [np.asarray(q.exterior.coords)[:-1]]+[np.asarray(i.coords)[:-1] for i in q.interiors]
                pts = np.concatenate(rings)
                if len(pts) < 3:
                    continue
                tri = earcut.triangulate_float64(pts, np.cumsum([len(x) for x in rings]).astype(np.uint32)).reshape(-1, 3)
                c = pts.mean(0)
                m = self.out.solid(min(c[0], SIZE-.01), min(c[1], SIZE-.01))
                if level is None:
                    y = self.lie(pts[:, 0], pts[:, 1])+lift
                    n = flat_normal(self.lie, c[0], c[1])
                else:
                    y, n = np.full(len(pts), level), np.array([0., 1., 0.])
                name, tint = m._m(mat)
                for t in tri:
                    m.face([(pts[i][0]*S, y[i], pts[i][1]*S) for i in t], n, name, tint)
                    self.count += 1

    def ribbon(self, line, x0, x1, y0, y1, mat, step=2., ao=1., level=None):
        """A strip along a line: x0, x1 are offsets to its left, y0, y1 heights over the land."""
        p = np.asarray(line, float)
        if len(p) < 2:
            return
        p = dense(p, step)
        d = np.gradient(p, axis=0)
        closed = np.allclose(p[0], p[-1])
        if closed:
            d[0] = d[-1] = (p[1]-p[0])/2+(p[-1]-p[-2])/2
        d /= np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-9)
        n = np.stack([-d[:, 1], d[:, 0]], 1)
        a, b = p+n*x0, p+n*x1
        h = self.lie(p[:, 0], p[:, 1]) if level is None else np.full(len(p), level)
        for i in range(len(p)-1):
            c = (p[i]+p[i+1])/2
            m = self.out.solid(*np.clip(c, 0, SIZE-.01))
            name, tint = m._m(mat)
            q = [(a[i][0]*S, h[i]+y0, a[i][1]*S), (a[i+1][0]*S, h[i+1]+y0, a[i+1][1]*S), (b[i+1][0]*S, h[i+1]+y1, b[i+1][1]*S), (b[i][0]*S, h[i]+y1, b[i][1]*S)]
            across = (n[i]+n[i+1])/2
            rise, run = y1-y0, (x1-x0)*S
            if abs(run) < 1e-6:
                nor = (-across[0]*np.sign(rise or 1), 0, -across[1]*np.sign(rise or 1))
            else:
                s = -rise/run
                nor = (across[0]*s, 1, across[1]*s)
            m.face(q, nor, name, tint, ao)


def dense(p, step):
    out = [p[0]]
    for a, b in zip(p[:-1], p[1:]):
        n = max(1, int(np.linalg.norm(b-a)/step))
        for k in range(1, n+1):
            out.append(a+(b-a)*k/n)
    return np.array(out)


def lines(g):
    if g.is_empty:
        return []
    gs = g.geoms if hasattr(g, 'geoms') else [g]
    out = []
    for x in gs:
        if x.geom_type == 'LineString' and x.length > .05:
            out.append(x)
        elif hasattr(x, 'geoms'):
            out += lines(x)
    return out


class Roads:
    """Which part of the space between the houses belongs to whom."""

    def __init__(self, c):
        self.c = c
        wet = unary_union(list(c.wet.values()))
        built = unary_union([b.shape for b in c.blocks]+[s for s, *_ in c.sites])
        green = unary_union([g for g, *_ in c.greens])
        paved = unary_union([g for g, *_ in c.places])
        self.bridges = unary_union([s.line.buffer(s.width/2, cap_style=2) for s in c.streets if s.kind == 'bridge' or s.name in ('Ringway', 'Victoria Bridge')]).intersection(wet.buffer(3))
        self.wet = wet
        frame = box(0, 0, SIZE, SIZE)
        self.open = frame.difference(built).difference(wet.difference(self.bridges))
        decks = [s.line.buffer(s.deck/2, cap_style=2, join_style=1) for s in c.streets if s.deck]
        circus = [Point(x, y).buffer(q, quad_segs=10) for x, y, q in c.circuses]
        drive = unary_union(decks+circus)
        # Kerbs run round corners in an arc.
        drive = drive.buffer(1.7, quad_segs=3).buffer(-1.7, quad_segs=3)
        self.islands = unary_union([Point(x, y).buffer(q-5., quad_segs=10) for x, y, q in c.circuses])
        room = self.open.union(box(-3, -3, SIZE+3, SIZE+3).difference(frame)).buffer(-.75)   # roads run out over the edge
        self.drive = drive.intersection(room.union(self.bridges)).difference(self.islands).difference(green.buffer(.3)).difference(paved).buffer(-.2).buffer(.2).simplify(.03).intersection(frame)
        self.green = green.intersection(self.open).difference(self.drive)
        self.paved = paved.intersection(self.open).difference(self.drive).difference(green)
        rest = self.open.difference(self.drive).difference(green).difference(paved)
        old = [s.line.buffer(s.width/2+3) for s in c.streets if s.kind in ('lane', 'old', 'mews')]
        self.old = unary_union(old)
        # Far from any street, nobody paved.
        reach = unary_union([s.line.buffer(s.width/2+2.2) for s in c.streets]+[b.shape.buffer(1.6) for b in c.blocks]+[g.buffer(1.8) for g, *_ in c.places+c.greens+c.sites]+[wet.buffer(5.)])
        self.wild = rest.difference(reach)
        rest = rest.intersection(reach)
        self.lanes = rest.intersection(self.old)
        self.walk = rest.difference(self.old)
        self.old_drive = self.drive.intersection(unary_union([s.line.buffer(s.deck/2+1.5) for s in c.streets if s.kind in ('old', 'mews')] or [Polygon()]))
        self.new_drive = self.drive.difference(self.old_drive)


def ground(out, c, roads, yards, bays=None):
    """yards: [(polygon, material)] behind the houses. bays: kerbs without yellow lines (parking.py)."""
    f = Surface(out, c.ground)
    f.lay(roads.new_drive, 'asphalt', -DROP)
    f.lay(roads.old_drive, 'setts', -DROP)
    f.lay(roads.walk, 'paving')
    f.lay(roads.lanes, 'cobbles')
    f.lay(roads.wild, 'grass')
    f.lay(roads.green, 'grass')
    f.lay(roads.islands, 'grass')
    kinds = {'market': 'setts', 'close': 'paving', 'square': 'granite', 'fair': 'planks'}
    for g, kind, _ in c.places:
        f.lay(g.intersection(roads.paved), kinds.get(kind, 'paving'))
    for g, mat in yards:
        f.lay(g, mat)
    # The open sea is the game's own; the river and the docks are ours, a hand lower where the two meet.
    for k, w in c.wet.items():
        if k != 'sea':
            w = w.intersection(box(0, 0, SIZE, SIZE)).difference(c.wet['sea'])
            f.lay(w, 'water', level=WATER_Y)
            f.lay(w, 'soil', level=BED_Y)

    # The land goes on under the country's last row, so that no gap shows between the two; not under its road, which lies lower.
    u = approach(out, f, c, roads)
    shore = c.wet['sea'].intersection(LineString([(0, 0), (SIZE, 0)])).bounds[0]
    shore = round(shore*4)/4                        # match the first wet SURF cell
    for e in ((0, u-4.6), (u+4.6, shore)):
        f.ribbon([(e[0], 0), (e[1], 0)], -1.6, .02, -14, -3, 'grass', step=1.)
    # Kerbs: the edge of everything that is driven on, unless it runs into the edge of the map.
    inner = box(.2, .2, SIZE-.2, SIZE-.2)
    for poly in polygons(roads.drive):
        for ring in [poly.exterior]+list(poly.interiors):
            r = LineString(shapely.geometry.polygon.orient(Polygon(ring)).exterior.coords if ring is poly.exterior else
                           shapely.geometry.polygon.orient(Polygon(ring), -1).exterior.coords)
            for e in lines(r.intersection(inner)):              # the carriageway lies to the left
                p = np.asarray(leftward(e, poly).coords)
                f.ribbon(p, -.13, -.014, 5, 5, 'kerb')
                f.ribbon(p, -.014, 0, 5, -10, 'kerb')
                f.ribbon(p, 0, 0, -10, -DROP, 'kerb', ao=.7)
                f.ribbon(p, .0, .11, -DROP+2.5, -DROP+2.5, 'setts', ao=.75)
    paint(f, c, roads, bays)
    quay(out, f, c, roads)
    return f


def approach(out, f, c, roads):
    """Where the A37 becomes Kingsway. The country lays its own tar and turf up to this edge and takes on our colours before
    it gets here (laras_home/shire, src/country_join.cpp); on this side the hedges of its verges go on to the first houses."""
    s = next(s for s in c.streets if s.name == 'Kingsway')
    p = np.asarray(s.line.coords)
    line = LineString(p if p[0][1] < p[-1][1] else p[::-1])
    t = line.project(Point(line.coords[0][0], .8))
    taken = unary_union([roads.walk, roads.drive]).buffer(.3)
    while t < line.length:
        a, b = (np.array(line.interpolate(q).coords[0]) for q in (t, t+.3))
        d = (b-a)/np.linalg.norm(b-a)
        if a[1] > 44:
            break
        for sg in (1, -1) if a[1] < 3.4 else (-1,):                # on the other side the gardens have hedges of their own
            q = a+np.array([-d[1], d[0]])*sg*(s.width/2+.42)
            if not taken.contains(Point(*q)):
                out.thing('hedge', q[0]*S, float(f.lie(*q)), q[1]*S, math.degrees(math.atan2(d[1], d[0])), .9)
        t += .95
    return line.interpolate(line.project(Point(line.coords[0][0], 0.))).x


def paint(f, c, roads, bays=None):
    drive = roads.new_drive.buffer(-.5)
    driven = [s for s in c.streets if s.deck and s.kind not in ('old', 'mews', 'lane')]
    y = -DROP+2.
    for s in driven:
        near = [o.line.buffer(o.deck/2+1.3, cap_style=2) for o in c.streets if o is not s and o.deck and o.line.distance(s.line) < 12]
        near += [Point(a, b).buffer(q+1.5) for a, b, q in c.circuses]
        free = s.line.intersection(drive)
        clear = free.difference(unary_union(near)) if near else free
        main = s.kind in ('road', 'avenue', 'dual', 'bridge', 'quay')
        for e in lines(clear):
            if e.length < 4:
                continue
            if s.deck >= 9.5:
                for o in (-.09, .09):
                    f.ribbon(e.coords, o-.028, o+.028, y, y, 'paintline')
                for o in (-s.deck/4, s.deck/4):
                    dashes(f, e, o, 1.6, 2.4, .022, y)
            elif s.deck >= 7.5:
                dashes(f, e, 0, 2.2, .9, .03, y)
                for o in (-s.deck/4, s.deck/4):
                    dashes(f, e, o, 1.1, 2.4, .02, y)
            elif main or s.deck >= 4.5:
                dashes(f, e, 0, 1.3, 1.9, .026, y)
        # Crossings and stop lines where the paint ends at a junction.
        for e in lines(clear):
            if e.length < 11 or not main:
                continue
            for t, way in ((1.3, 1), (e.length-1.3, -1)):
                p, q = e.interpolate(t), e.interpolate(t+way*.5)
                if min(p.x, p.y) < 6 or max(p.x, p.y) > SIZE-6 or roads.bridges.distance(p) < 1:
                    continue
                if min((Point(a, b).distance(p) for a, b, _ in c.circuses), default=99) < 14:
                    continue
                d = np.array([q.x-p.x, q.y-p.y])*2*way
                n = np.array([-d[1], d[0]])
                w = s.deck/2-.25
                k = max(3, int(w*2/.62))
                for i in range(k):
                    o = -w+2*w*(i+.5)/k
                    a = np.array([p.x, p.y])+n*o
                    f.ribbon([a-d*.55, a+d*.55], -.15, .15, y, y, 'paintline', step=9)
                stop = np.array([p.x, p.y])+d*way*1.15
                lo, hi = (0, w) if way < 0 else (-w, 0)
                f.ribbon([stop+n*lo, stop+n*hi], -.07, .07, y, y, 'paintline', step=9)
    # Double lines along the busier kerbs.
    busy = unary_union([s.line.buffer(s.deck/2+.6, cap_style=2) for s in driven if s.kind in ('avenue', 'road', 'quay', 'dual')])
    junction = unary_union([a.line.intersection(b.line).buffer(5) for i, a in enumerate(driven) for b in driven[:i] if a.line.intersects(b.line)])
    busy = busy.difference(bays) if bays is not None else busy
    for o in (.17, .25):
        edge = roads.new_drive.buffer(-o, quad_segs=2).boundary.intersection(busy).intersection(box(.4, .4, SIZE-.4, SIZE-.4)).difference(junction)
        for e in lines(shapely.line_merge(edge) if edge.geom_type == 'MultiLineString' else edge):
            if e.length > 3:
                f.ribbon(e.coords, -.018, .018, y, y, ('paintline', YELLOW))


def dashes(f, e, off, on, gap, half, y):
    t = gap/2
    while t+on < e.length:
        a, b = e.interpolate(t), e.interpolate(t+on)
        f.ribbon([(a.x, a.y), (b.x, b.y)], off-half, off+half, y, y, 'paintline', step=9)
        t += on+gap


def leftward(e, inside):
    """The line, turned so that the shape lies to its left: cutting a ring may turn its pieces round."""
    m, n = e.interpolate(.5, True), e.interpolate(min(.5+.05/e.length, 1.), True)
    d = np.array([n.x-m.x, n.y-m.y])
    d /= max(np.linalg.norm(d), 1e-9)
    return e if inside.contains(Point(m.x-d[1]*.03, m.y+d[0]*.03)) else shapely.reverse(e)


def quay(out, f, c, roads):
    """Walls where land meets water, a coping, a railing where people walk; the beach and the cliffs stay rough."""
    r = Random(1997)
    land = box(0, 0, SIZE, SIZE).difference(roads.wet)
    inner = box(.3, .3, SIZE-.3, SIZE-.3)
    bridges = roads.bridges.buffer(2.5)
    berth = c.berth.union(shapely.ops.nearest_points(land, Point(360, 122))[0].buffer(1.2))     # nor across the lifeboat's slip (landmarks.py, fishing)
    for poly in polygons(land, 30):
        for ring in [poly.exterior]+list(poly.interiors):
            q = shapely.geometry.polygon.orient(Polygon(ring), 1 if ring is poly.exterior else -1).exterior
            for e in lines(LineString(q.coords).intersection(inner)):
                e = leftward(e, poly)
                p = np.asarray(e.coords)                         # the land lies to the left, the water to the right
                rough = p[:, 1].mean() < 60 and p[:, 0].mean() > 300 or p[:, 0].mean() > 470
                for g, y in ((e.difference(roads.bridges), 0 if rough else 26), (e.intersection(roads.bridges), -60)):
                    for i in lines(g):
                        out.walls += bodies.along(i.coords, .17, .17, WATER_Y-1800, y, 'stone')
                if rough:
                    f.ribbon(p, 0, 0, BED_Y-20, 0, 'gravel', step=3, level=0., ao=[.45, .45, 1, 1])
                    continue
                f.ribbon(p, 0, 0, BED_Y-20, WATER_Y+330, ('weed', WEED), step=3, level=0., ao=[.4, .4, .8, .8])
                f.ribbon(p, 0, 0, WATER_Y+330, WATER_Y+900, ('weed', STAIN), step=3, level=0., ao=[.8, .8, .95, .95])
                f.ribbon(p, 0, 0, WATER_Y+900, 0, 'rustic', step=3, level=0.)
                for g in lines(e.difference(roads.bridges.buffer(-.1))):
                    q = np.asarray(g.coords)
                    f.ribbon(q, -.03, .34, 26, 26, 'granite', step=3, level=0.)
                    f.ribbon(q, -.03, -.03, -60, 26, 'granite', step=3, level=0.)
                    f.ribbon(q, .34, .34, 26, 0, 'granite', step=3, level=0.)
                gaps = landings(out, f, e, bridges.union(berth), r)
                t = .5
                while t < e.length:
                    a = e.interpolate(t)
                    if min(roads.bridges.distance(a), berth.distance(a)) > .8 and not any(x <= t <= y for x, y in gaps):
                        b = e.interpolate(min(t+.3, e.length))
                        d = math.degrees(math.atan2(b.y-a.y, b.x-a.x))
                        n = np.array([-(b.y-a.y), b.x-a.x])/max(math.dist((a.x, a.y), (b.x, b.y)), 1e-6)*.17
                        out.thing('railing', (a.x+n[0])*S, 26, (a.y+n[1])*S, d)
                    t += 1.
    # Parapets of the bridges.
    for s in c.streets:
        if s.kind == 'bridge' or s.name == 'Ringway':
            over = s.line.intersection(roads.wet.buffer(2.))
            for e in lines(over):
                for side in (-1, 1):
                    o = side*(s.width/2-.2)
                    f.ribbon(e.coords, o-.14, o+.14, 420, 420, 'limestone', step=2)
                    f.ribbon(e.coords, o-.14, o-.14, 420, -500, 'limestone', step=2)
                    f.ribbon(e.coords, o+.14, o+.14, -500, 420, 'limestone', step=2)
                    out.walls += bodies.along(e.coords, o, .14, -500, 420, 'stone', f.lie)
                f.ribbon(e.coords, -s.width/2, s.width/2, -420, -420, 'rustic', step=2, ao=.5)
                n = max(1, int(e.length/13))
                for i in range(1, n+1):                          # piers
                    a = e.interpolate(e.length*i/(n+1))
                    b = e.interpolate(e.length*i/(n+1)+.2)
                    d = np.array([b.x-a.x, b.y-a.y])
                    d /= np.linalg.norm(d)
                    pier(f, (a.x, a.y), d, s.width/2+.6)


LANDING = WATER_Y+140.              # where the stairs end and swimmers climb out
WEED, STAIN, WORN = 0xFF34584A, 0xFF70888A, 0xFF5C6C78


def landings(out, f, e, bridges, r):
    """Stairs down to the water about every forty blocks, iron ladders and timber fenders between them.
    Returns the stretches of the edge that stay open."""
    gaps, taken = [], []
    turn = LineString(np.asarray(e.coords))

    def straight(t, long):
        """The wall from t on as a frame: corner, along, out over the water; None where it bends or is not free."""
        if t < .6 or t+long > turn.length-.6:
            return None
        a, b = (np.array(turn.interpolate(x).coords[0]) for x in (t, t+long))
        d = (b-a)/max(np.linalg.norm(b-a), 1e-6)
        if np.linalg.norm(b-a) < long*.995 or LineString([a, b]).hausdorff_distance(shapely.ops.substring(turn, t, t+long)) > .14:
            return None
        o = np.array([d[1], -d[0]])
        if bridges.distance(Point(*(a+b)/2)) < long/2+1 or not (4 < min(*a, *b) and max(*a, *b) < SIZE-4):
            return None
        return a, d, o

    def slab(m, a, d, o, x0, x1, y0, y1, z0, z1, mat, ao=1., skip=''):
        """A box in the wall's frame: x along it, y up, z out over the water."""
        q = [[(tuple(a+d*x+o*z), y) for x in (x0, x1)] for y in (y0, y1) for z in (z0, z1)]
        v = lambda i, j: (q[i][j][0][0]*S, q[i][j][1], q[i][j][0][1]*S)  # noqa: E731
        name, tint = m._m(mat)
        for k, i, n in (('b', (0, 1), (0, -1, 0)), ('t', (2, 3), (0, 1, 0)), ('w', (0, 2), (-o[0], 0, -o[1])), ('o', (1, 3), (o[0], 0, o[1]))):
            if k not in skip:
                m.face([v(i[0], 0), v(i[0], 1), v(i[1], 1), v(i[1], 0)], n, name, tint, ao)
        for k, j, s in (('l', 0, -1), ('r', 1, 1)):
            if k not in skip:
                m.face([v(0, j), v(1, j), v(3, j), v(2, j)], (d[0]*s, 0, d[1]*s), name, tint, ao)

    top, run, steps, wide, foot = 1.1, 2.7, 17, 1.15, 1.7
    long = top+run+foot
    t = r.uniform(6, 22)
    while t < turn.length:
        w = straight(t, long)
        if w is None:
            t += 1.5
            continue
        a, d, o = w
        flip = r.random() < .5
        if flip:
            a, d = a+d*long, -d
        m = f.out.solid(*np.clip(a, 0, SIZE-.01))
        slab(m, a, d, o, 0, top, BED_Y-20, 0, -.2, wide, 'rustic', .9, 'bwt')
        slab(m, a, d, o, 0, top, -40, 0, -.2, wide+.04, 'granite', 1., 'bw')
        for k in range(steps):
            x0, x1 = top+run*k/steps, top+run*(k+1)/steps
            h = LANDING*(k+1)/steps
            slab(m, a, d, o, x0, x1, BED_Y-20, h, -.2, wide, ('weed', STAIN) if h < WATER_Y+900 else 'rustic', .9, 'bwtl')
            slab(m, a, d, o, x0-.012, x1, h-60, h, -.2, wide+.03, 'granite' if h > WATER_Y+600 else ('weed', WEED), .95, 'bwr')
        slab(m, a, d, o, top+run, long, BED_Y-20, LANDING, -.2, wide, ('weed', WEED), .85, 'bwl')
        # A rail along the open side, down to the last dry step.
        up = lambda x: 0. if x < top else LANDING*min(1., (x-top)/run)  # noqa: E731
        posts = [.06, top]+[top+run*q for q in (.25, .5, .75)]
        for x in posts:
            slab(m, a, d, o, x-.018, x+.018, up(x), up(x)+430, wide-.09, wide-.055, 'steel')
        for x0, x1 in zip(posts, posts[1:]):
            p0, p1 = (a+d*x+o*(wide-.072) for x in (x0, x1))
            out.walls += bodies.along((p0, p1), 0, .03, up(x1)-60, up(x0)+455, 'steel')
            for z in (-.016, .016):
                m.face([(q0[0]*S, y, q0[1]*S) for q0, y in ((p0+o*z, up(x0)+425), (p1+o*z, up(x1)+425), (p1+o*z, up(x1)+455), (p0+o*z, up(x0)+455))],
                       (o[0]*np.sign(z), 0, o[1]*np.sign(z)), 'steel', 0xFFFFFFFF)
        for x0, x1, h0, h1 in ((0, top, 0, 0), (top, top+run, 0, LANDING), (top+run, long, LANDING, LANDING)):
            p0, p1 = a+d*x0+o*(wide/2-.1), a+d*x1+o*(wide/2-.1)
            f.plats.append((p0[0]*S, h0, p0[1]*S, p1[0]*S, h1, p1[1]*S, (wide/2+.1)*S, 1e6, 1))
        lo = t+(long-top if flip else 0)
        gaps.append((lo-.35, lo+top+.35))
        taken.append((t-1, t+long+1))
        t += long+r.uniform(26, 58)
    t = r.uniform(3, 12)
    while t < turn.length:
        if any(x < t < y for x, y in taken):
            t += 1.
            continue
        w = straight(t, .5)
        if w is not None:
            a, d, o = w
            m = f.out.solid(*np.clip(a, 0, SIZE-.01))
            for x in (.02, .24):
                slab(m, a, d, o, x, x+.03, BED_Y+900, 330, .05, .085, 'rust')
            for k in range(int((-WATER_Y+260+60)/118)):
                y = WATER_Y-240+118*k
                slab(m, a, d, o, .05, .24, y, y+16, .058, .078, 'rust', skip='lr')
            f.ladders.append((*(a+d*.145+o*.07)*S, math.atan2(o[1], o[0]), WATER_Y, 0.))
            gaps.append((t-.4, t+.75))
        t += r.uniform(16, 30)
    t = r.uniform(1, 3)
    while t < turn.length:                                       # timber rubbed by a century of hulls
        w = straight(t, .4)
        if w is not None and not any(x < t < y for x, y in taken+gaps):
            a, d, o = w
            m = f.out.solid(*np.clip(a, 0, SIZE-.01))
            slab(m, a, d, o, 0, .19, BED_Y-20, WATER_Y+500, 0, .17, ('wood', WEED), .8, 'bw')
            slab(m, a, d, o, 0, .19, WATER_Y+500, -170, 0, .17, ('wood', WORN), .95, 'bw')
        t += r.uniform(3.2, 4.4)
    return gaps


def pier(f, c, d, half):
    n = np.array([-d[1], d[0]])
    c = np.asarray(c)
    ring = [c+n*half*1.12, c+n*half*.9-d*1.1, c-n*half*.9-d*1.1, c-n*half*1.12, c-n*half*.9+d*1.1, c+n*half*.9+d*1.1]
    m = f.out.solid(*np.clip(c, 0, SIZE-.01))
    for a, b in zip(ring, ring[1:]+ring[:1]):
        e = b-a
        o = np.array([e[1], -e[0]])
        if o @ ((a+b)/2-c) < 0:
            o = -o
        m.face([(a[0]*S, BED_Y-20, a[1]*S), (b[0]*S, BED_Y-20, b[1]*S), (b[0]*S, -400, b[1]*S), (a[0]*S, -400, a[1]*S)], (o[0], 0, o[1]), 'rustic', ao=.8)
