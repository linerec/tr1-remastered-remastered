"""Kingsmere Garden Festival. Plans in metres east and north from each wheel
(or the centre of the bend), heights from the platform. The near model also
writes the solids, floors and handholds.
"""
import math

import numpy as np

from kit import Kit, rgb, strokes
import rope_line as line

PI = math.pi
DEG = PI/180
G = line.GAUGE/2
LANE = 1.25
CENTRE, TURN, _ = line.corner()
ORIGIN = dict(park=line.metres(line.PARK), island=CENTRE, pier=line.metres(line.PIER))
FIRST = line.leg(line.PARK, line.ISLAND)[1]
LAST = line.leg(line.ISLAND, line.PIER)[1]
RADIUS = dict(park=7.85, island=12.45, pier=7.35)
X, Y, Z = np.eye(3)


def unit(a):
    return np.array([math.cos(a), math.sin(a)])


def angle(u):
    return math.atan2(u[1], u[0])


def at(p, y=0.):
    return np.array([p[0], y, p[1]])


def circle(r, n=120, a=0, b=2*PI):
    return np.array([r*unit(t) for t in np.linspace(a, b, n+1)])


def tracks(name):
    """The two tangent runs and intervening arc. End the tyre runs where
    a departing grip has nearly reached line speed."""
    if name == 'island':
        a = angle(line.right(FIRST))
        for side in (1, -1):
            arc = circle(line.BEND+side*G, 48, a, a+TURN)
            yield np.vstack([arc[0]-FIRST*18, arc, arc[-1]+LAST*18])
    else:
        d = FIRST if name == 'park' else -LAST
        a = angle(-line.right(d))
        arc = circle(G, 64, a, a+PI)
        yield np.vstack([arc[0]+14*d, arc, arc[-1]+14*d])


# The last flight is on the boarding ring. Its inner handrail runs just
# outside the inner clearance line. Leave a through passage on the outer side.
OPEN = 17
RISERS = 41
STAIR = .82
WALK = line.BEND-.43
JOIN = angle(line.right(FIRST))+.145
CURL = 3.25
STEM = (WALK-CURL)*unit(JOIN)


def flight(i):
    u = (i-RISERS+OPEN)*.30
    if u < 0:
        n = unit(JOIN+u/CURL)
        return STEM+CURL*n, n
    n = unit(JOIN+u/WALK)
    return WALK*n, n


# Seaside's north rail, on the wider stage beside the gallopers.
ALONG = unit(-4*DEG)
NORTH = -line.right(ALONG)
MOUTH = line.metres((337.4, 87.5))-ORIGIN['pier']+125.05*ALONG+13*NORTH
GANGWAY = 11.57
GATE = MOUTH+GANGWAY*NORTH
BRIDGE = (angle(GATE+1.54*ALONG)+angle(GATE-1.54*ALONG))/2
# centre, half angle, tread count, top radius, level of the approach
STEPS = [(132, 15, 7, 7.85, .38), (177, 9, 6, 7.85, .57), (297, 15, 5, 5.68, .63)]
LEGS = [(5.85, 18), (4.55, 62), (3.9, 185), (6.6, 223), (5.65, 261), (6.35, 341)]


def radial(name, a):
    if name != 'park':
        return RADIUS[name]
    # Recess the steps by the fountain so the foot meets the path.
    t = (a/DEG) % 360
    return np.interp(t, [0, 195, 210, 260, 276, 312, 327, 348, 360],
                     [7.85, 7.85, 6.93, 6.93, 5.68, 5.68, 6.65, 7.85, 7.85])


def door(name, a):
    if name == 'pier':
        return abs(a-2*PI-BRIDGE) < .242
    return name == 'park' and any(abs(a/DEG-c) <= w for c, w, *_ in STEPS)


def bays(name):
    """Break the glazing exactly at the cabin portals."""
    from shapely.geometry import LineString, Point
    lines = [LineString(p) for p in tracks(name)]
    for i in range(120):
        a = i*3*DEG
        b = a+3*DEG
        p, q = radial(name, a)*unit(a), radial(name, b)*unit(b)
        clear = min(t.distance(Point(v)) for v in (p, q) for t in lines)
        yield i, p, q, 'lane' if clear < LANE+.256 else 'door' if door(name, (a+b)/2) else 'pane'


def paint(r, g, b, mat='gloss'):
    return mat, rgb(r, g, b)


IVORY = paint(238, 231, 207)
SHADE = paint(173, 170, 150, 'plating')
IRON = paint(61, 70, 69, 'plating')
GOLD = paint(242, 180, 44)
RED = paint(164, 47, 35)
GREEN = paint(19, 79, 63)
BLUE = paint(34, 84, 124)
COPPER = paint(122, 66, 36, 'plating')
SLATE = paint(109, 116, 111, 'plating')
BULB = paint(255, 221, 153, 'lamp')
GLASS = 'carglass'


class Hall(Kit):
    def __init__(self, name, level=0):
        super().__init__(level == 0)
        self.R[2, 2] = -1
        self.name, self.level = name, level
        self.isle, self.sea = name == 'island', name == 'pier'
        self.trim = BLUE if self.sea else GREEN
        self.radius = RADIUS[name]
        self.floor = line.DECK[name]
        self.rope = line.station(name)-self.floor
        self.eave = self.rope+1.29
        self.plats, self.walls, self.faces, self.holds, self.lights = [], [], [], [], []
        self.outline = list(bays(name))
        self.path = np.array([v[1] for v in self.outline])
        self.hole = []
        self.flights = []

    def wall(self, a, b, half, lo, hi, mat=11):
        self.walls.append((np.asarray(a), np.asarray(b), half, lo, hi, mat))

    def plat(self, a, b, half, thick):
        self.plats.append((a, b, half, thick))

    def hold(self, a, b, kind=6, n=(0, 0), width=.1):
        self.holds.append((a, b, kind, n, width))

    def top(self, points):
        for i in range(2, len(points)):
            self.faces.append([points[0], points[i-1], points[i]])

    def fence(self, path, h=1.06, mat=None, span=1.4):
        p = np.array(path)
        if self.level < 2:
            self.rail(p[::3] if len(p) > 20 and (len(p)-1)%3 == 0 else p,
                      h, mat or self.trim, span, 2, .028, .034)
        for a, b in zip(p, p[1:]):
            stops = np.linspace(a, b, 1+max(1, math.ceil(abs(a[1]-b[1])/.12)))
            for p0, p1 in zip(stops, stops[1:]):
                self.wall(p0[::2], p1[::2], .034, min(p0[1], p1[1]), max(p0[1], p1[1])+h+.03, 267)
            self.hold(a+h*Y, b+h*Y)

    def post(self, p, low, high, r, mat, n=12):
        self.lathe([(r, low), (r, high)], n if self.fine else 6, mat, at(p))
        self.wall(p-r*.76*X[::2], p+r*.76*X[::2], r*.89, low, high)

    def deck(self, deep, surface, holes=()):
        """Rectangular courses support the slab. The cutout is open all
        the way through, including at the underside of the stair."""
        import shapely as sh
        if not self.sea or self.level == 2:
            self.slab(self.path, 0, surface, holes=holes)
            self.slab(self.path, -deep, paint(183, 177, 153), up=False, holes=holes)
        for path in [self.path, *holes]:
            sides = [[at(p), at(q), at(q, -deep), at(p, -deep)] for p, q in zip(path, np.roll(path, -1, 0))]
            self.quads(sides, IVORY if self.isle else 'granite', two=True)
        if not self.fine:
            return
        poly = sh.Polygon(self.path, holes)
        n = math.ceil(2*self.radius/.108)
        dz = self.radius/n
        for z in np.linspace(-self.radius+dz, self.radius-dz, n):
            for part in sh.get_parts(poly.intersection(sh.LineString([(-20, z), (20, z)]))):
                if part.length > .01:
                    a, b = part.coords[0], part.coords[-1]
                    self.plat(at(a)-.006*X, at(b)+.006*X, dz+.003, deep)

    def steps(self, edges, levels, base=None):
        """The four corners of a tread give the mesh, STEP faces and its
        backing PLAT. Edges are pairs in order of ascent."""
        centres = []
        for i, ((a, b), (c, d), h) in enumerate(zip(edges, edges[1:], levels)):
            p = np.array([at(v, h) for v in (a, b, d, c)])
            centres.append(p.mean(0))
            low = h-.24 if base is None else base
            self.slab([a, b, d, c], h, 'yorkstone' if base is not None else 'plating')
            self.slab([a, b, d, c], low, SHADE, up=False)
            for x, y in zip(p, np.roll(p, -1, 0)):
                self.quads([[x, y, y-(h-low)*Y, x-(h-low)*Y]], IVORY, two=True)
            if self.level < 2:
                self.bars(p[0], p[1], .055, GOLD if i%5 == 0 else 'steel', .013)
            self.top(p)
            v, w = (p[0]+p[3])*.5, (p[1]+p[2])*.5
            half = max(np.linalg.norm(a-c), np.linalg.norm(b-d))*.505
            self.plat(v, w, half, h-low)
        self.flights.append(np.array(centres))


def island(k):
    start = RISERS-OPEN
    edges = [(p-STAIR*n, p+STAIR*n) for p, n in map(flight, range(RISERS+1))]
    hole = np.vstack([np.array(edges)[start:, 0], np.array(edges)[start:, 1][::-1]])
    k.hole = hole
    k.deck(.32, 'paving', [hole])
    # Forty-one rises, the last flush with the platform.
    height = (k.floor-.09)/RISERS
    levels = np.arange(1-RISERS, 1)*height
    k.steps(edges, levels)
    for side in (0, 1):
        rail = np.array([at(e[side], (i-RISERS)*height) for i, e in enumerate(edges)])
        k.fence(rail)
        k.line(rail-.085*Y, .11, GREEN, .23)
        # The upper balustrade guards the hole above the lower handrail.
        k.fence([at(e[side]) for e in edges[start:]])
    k.fence([at(v) for v in edges[start]])
    # Flared concrete capital. The stair curls about its narrowest part.
    k.post(STEM, -k.floor-.25, -.32, 1.12, IVORY, 48)
    k.lathe([(1.27, -7.4), (1.27, -6.7), (1.12, -6.57), (1.12, -2.62),
             (1.18, -2.05), (1.37, -1.43), (1.73, -.85), (2.08, -.32)], 48, IVORY, at(STEM), cap=False)
    for y in (-6.62, -2.61):
        k.lathe([(1.24, y), (1.24, y+.09)], 36, GREEN, at(STEM), cap=False)
    for r, a in LEGS:
        p = r*unit(a*DEG)
        k.post(p, -k.floor-.44, -.32, .18, IVORY)
        k.lathe([(.32, -7.53), (.32, -6.88), (.19, -6.76)], 12, IRON, at(p))
        if k.level < 2:
            k.lathe([(.19, -1.09), (.26, -.9), (.56, -.47), (.6, -.32)], 16, SHADE, at(p), cap=False)
    # Radial ribs stop at the stairs. Keep even the soffit clear of traffic.
    for a in np.arange(0, 360, 10):
        n = unit(a*DEG)
        if not 109 < a < 207:
            k.bars(at(n*1.05, -.51), at(n*12.12, -.51), .16, IVORY, .38)
        else:
            k.bars(at(n*8.04, -.51), at(n*12.12, -.51), .16, IVORY, .38)
    # A rainwater pipe climbs the southeast leg to a way out on the rim.
    r, a = LEGS[-1]
    n = unit(a*DEG)
    p = (r+.26)*n
    k.tube([at(p, -7.4), at(p, -.41)], .078, GREEN, 10)
    k.hold(at(p, -7.17), at(p, -.41), 1, n)
    for y in np.arange(-6.7, -.8, .93):
        k.lathe([(.106, y), (.106, y+.056)], 8, IRON, at(p))
    k.bars(at(p, -.61), at(n*k.radius, -.61), .11, GREEN)
    k.hold(at(p, -.61), at(n*k.radius, -.61), 3)
    k.tube([at(n*k.radius, -.61), at(n*(k.radius+.14), -.46), at(n*(k.radius+.14), 1.26)], .062, GREEN)
    k.hold(at(n*(k.radius+.14), -.61), at(n*(k.radius+.14), 1.26), 1, n)
    with k.at(*at(p+n*.18, -4.73), turn=90-a, scale=(-1, 1, 1)):
        k.box(-1, -.35, -.08, 1, .35, 0, GREEN)
        if k.level < 2:
            k.letters('ROPEWAY', 0, -.13, 0, .27, IVORY, deep=.01)
    k.wall(p+.18*n-line.right(n), p+.18*n+line.right(n), .04, -5.08, -4.38)
    k.hold(at(p+.18*n+line.right(n), -4.38), at(p+.18*n-line.right(n), -4.38), 0, n)


def face(k, p, normal, y=0):
    # X reads left to right to somebody facing in from the street.
    return k.at(*at(p, y), turn=90-angle(normal)/DEG, scale=(-1, 1, 1))


def ring(k, r, y, w, h, mat):
    k.lathe([(r-w, y), (r, y), (r, y+h), (r-w, y+h), (r-w, y)],
            120 if k.level < 2 else 40, mat, cap=False)


def brow(k, text, centre, h, r, y):
    # Wrap the actual outlines of strokes around the drum.
    paths, _ = strokes(text, h)
    ink = []
    for path in paths:
        for a, b in zip(path, path[1:]):
            d = (b-a)*(.081*h/np.linalg.norm(b-a))
            n = line.right(d)
            ink.append([at(unit(centre+x/r)*r, y+v) for x, v in (a+n-d, b+n+d, b-n+d, a-n-d)])
    k.quads(ink, RED, two=True)


def free(k, p, radius):
    from shapely.geometry import LineString, Point
    return all(LineString(t).distance(Point(p)) > LANE+radius for t in getattr(k, 'tracks', tracks(k.name)))


def pavilion(k):
    high, r = k.eave, k.radius
    panes, uprights, transoms = [], [], []
    for i, p, q, kind in k.outline:
        prev = k.outline[i-1][-1]
        if k.isle and i in (112, 113, 114):
            k.fence([at(p), at(q)], mat=GREEN)
            k.hold(at(p), at(q), 0, unit((i+.5)*3*DEG))
            continue
        if kind == 'pane':
            k.wall(p, q, .044, 0, high, 13)
            panes.append([at(p, .28), at(q, .28), at(q, high), at(p, high)])
            transoms.append([at(p), at(q)])
        if 'pane' in (prev, kind) and (i%5 == 0 or kind != prev):
            uprights.append(p)
            k.post(p, 0, high, .104, IVORY)
            if k.fine:
                k.lathe([(.162, 0), (.162, .18), (.121, .245), (.112, .32)], 10, SHADE, at(p))
                k.lathe([(.11, high-.36), (.14, high-.23), (.23, high-.09), (.23, high)], 10, IVORY, at(p))
                n = p/np.linalg.norm(p)
                # Oxidised fixing plates, with the rust running down from each head.
                with face(k, p+.108*n, n):
                    k.box(-.085, 1.05, -.039, .085, 1.35, .005, SHADE)
                    for x in (-.05, .05):
                        k.box(x-.02, 1.26, .005, x+.02, 1.30, .022, IRON)
                        k.poly([(x-.013, 1.26, .009), (x+.009, 1.26, .009), (x+.005, 1.12, .009)], COPPER)
        elif kind == prev == 'pane' and k.level < 2 and i%5 in (2, 4):
            k.bars(at(p, .18), at(p, high), .046, IVORY)
    panes = np.array(panes)
    k.quads(panes, GLASS, two=True)
    if k.fine:
        # Putty and a narrow tide mark at the feet of the panes.
        panes[:, 2:, 1] = .331
        k.quads(panes, SHADE, two=True)
    a, b = np.array(transoms).transpose(1, 0, 2)
    k.bars(a+.15*Y, b+.15*Y, .143, IVORY, .3)
    if k.level < 2:
        for y in (.32, 1.19, high-1.07):
            k.bars(a+y*Y, b+y*Y, .082, k.trim if y == .32 else IVORY, .066)
    r += .45
    cap = high+.93
    ring(k, r, high, .54, .93, IVORY)
    ring(k, r+.057, high-.03, .62, .088, k.trim)
    if k.level < 2:
        ring(k, r+.05, cap-.08, .18, .10, SHADE)
        ring(k, r+.026, high+.11, .08, .027, SHADE)
        if hasattr(k, 'title'):  # JOY hill
            for a in (0, 90, 180, 270):
                brow(k, k.title, a*DEG, .51, r+.023, high+.23)
        elif k.name == 'park':
            for a in (134, 302):
                brow(k, 'KINGSMERE GARDEN FESTIVAL 1988', a*DEG, .494, r+.019, high+.235)
        else:
            for a in ((20, 197) if k.isle else (75, 280)):
                brow(k, 'GARDEN FESTIVAL   1988', a*DEG, .46, r+.019, high+.235)
    if k.fine:
        for i in range(60):
            n = unit((i+.5)*PI/30)
            with face(k, n*(r+.002), n, high):
                for y in (.17, .8):
                    k.box(-.024, y-.019, 0, .024, y+.019, .018, SHADE)
                    k.poly([(-.012, y, .002), (.014, y, .002), (.008, y-k.r.uniform(.04, .145), .002)], COPPER)
    # Glazed fan roof on tied steel ribs, with a louvred lantern.
    lift = 1.43 if k.isle else 2.12
    hub = cap+lift
    n = 120 if k.level < 2 else 40
    k.lathe([(r, cap), (1.18, hub)], n, GLASS, cap=False)
    if k.level < 2:
        k.lathe([(1.18, hub), (r, cap)], n, GLASS, cap=False)
    ring(k, 1.26, hub-.08, .24, .21, IVORY)
    k.lathe([(1.09, hub), (1.09, hub+.83)], 36, GLASS, cap=False)
    k.lathe([(1.26, hub+.8), (1.23, hub+.92), (.38, hub+1.15), (.1, hub+1.2)], 36, k.trim)
    k.lathe([(.11, hub+1.1), (.08, hub+1.44), (.145, hub+1.54), (.04, hub+1.69)], 12, 'gilt')
    for i in range(40 if k.level < 2 else 10):
        v = unit(i*PI/(20 if k.level < 2 else 5))
        k.bars(at(v*r, cap), at(v*1.12, hub), .104, IVORY, .14)
        if i%2 == 0:
            k.bars(at(v*1.09, hub), at(v*1.09, hub+.88), .075, IVORY)
            k.bars(at(v*.43, high+.20), at(v*(r-.32), high+.20), .13, SHADE, .23)
            if k.fine:
                for j in range(4):
                    t, u = j/4, (j+1)/4
                    k.bars(at(v*(1.18+t*(r-1.18)), high+.2),
                           at(v*(1.18+u*(r-1.18)), hub-lift*u), .068, IVORY)
    if k.fine:
        for i in range(96):
            n = unit((i+.5)*PI/48)
            a, b = n*1.09, n*r
            # Divide the fan into annuli to follow the widening panes.
            for u, v in zip(np.linspace(0, 1, 8), np.linspace(0, 1, 8)[1:]):
                k.plat(at(a+u*(b-a), hub-u*lift), at(a+v*(b-a), hub-v*lift),
                       np.linalg.norm(a+v*(b-a))*PI/96+.005, .13)
            p, q = unit(i*PI/48)*r, unit((i+1)*PI/48)*r
            k.hold(at(q, cap), at(p, cap), 0, n)
            k.wall(p, q, .046, high, cap)
        k.post(np.zeros(2), hub-.08, hub, 1.09, SHADE, 24)
        for p, q in zip(circle(1.1, 24), circle(1.1, 24)[1:]):
            k.wall(p, q, .048, hub, hub+.9, 13)
        k.plat(at((-1, 0), hub+1.05), at((1, 0), hub+1.05), 1, .21)
    # Industrial green enamel pendants. Only alternate fittings cast a pool.
    for i, deg in enumerate(([6, 56, 140, 188, 254, 320] if k.isle else [15, 77, 143, 186, 300, 342])):
        n = unit(deg*DEG)
        p = (r-2.22)*n
        if not free(k, p, .34):
            continue
        y = high-1.45
        k.lathe([(.032, y+.09), (.032, high+.3)], 6, IRON, at(p))
        k.lathe([(.326, y), (.315, y+.066), (.146, y+.21), (.09, y+.31)], 14, k.trim, at(p))
        k.lathe([(.06, y-.132), (.16, y-.064), (.184, y)], 12, BULB, at(p))
        if i%2 == 0:
            k.lights.append(at(p, y-.103))


def park(k):
    k.deck(1.32, 'paving')
    for c, w, count, r, ground in STEPS:
        a, b = (c-w)*DEG, (c+w)*DEG
        levels = np.arange(-count, 0)*(k.floor-ground)/(count+1)
        radii = r+np.arange(count, -1, -1)*.30
        # Fan the treads, so a player can take either cheek of the stair.
        for i in range(round(2*w/3)):
            u, v = unit(a+i*3*DEG), unit(a+(i+1)*3*DEG)
            k.steps([(s*u, s*v) for s in radii], levels, -1.31)
            k.plat(at((r-.07)*u, levels[-1]), at((r-.07)*v, levels[-1]), .155, .26)
        for n in (unit(a), unit(b)):
            k.fence([at(n*radii[0], ground-k.floor), at(n*r)])
    for z in (1., 2.42, 3.86):
        k.fence([at((-6.1, z)), at((-4.06, z))], .97)
    # A penny mosaic in front of the box office. Petals in alternating rings.
    p = np.array([-4.91, -1.31])
    if k.level < 2:
        k.lathe([(1.01, .001), (1.01, .004)], 64, GREEN, at(p))
        for j in range(1, 7):
            n = j*8
            for i in range(n):
                a, b = (i+.04)*2*PI/n, (i+.96)*2*PI/n
                mat = (GOLD if j < 3 else RED if j == 3 or i%j < j//2 else IVORY)
                k.slab([p+r*unit(u) for r, u in ((j*.15, a), (j*.15, b), (j*.15+.132, b), (j*.15+.132, a))], .007, mat)
    # The planted date stands just north of the paths.
    if k.level < 2:
        garden(k)
    kiosk(k)
    drive(k)


def garden(k):
    x, z = 2.6, 10.52
    y = .40-k.floor
    k.box(x-2.95, y-.22, z-1.11, x+2.95, y+.16, z+1.11, 'granite')
    k.box(x-2.86, y+.16, z-1.02, x+2.86, y+.21, z+1.02, 'soil')
    k.wall((x-2.95, z), (x+2.95, z), 1.11, y-.22, y+.16, 8)
    paths, _ = strokes('1988', 1.28)
    for path in paths:
        for a, b in zip(path, path[1:]):
            for u, v in np.linspace(a, b, max(2, round(np.linalg.norm(b-a)/.104))):
                p = np.array([x+u, y+.21, z+v-.65])+k.r.uniform(-.034, .034, 3)
                k.lathe([(.113, 0), (.093, .083), (.04, .12)], 5, GREEN, p)
                k.lathe([(.087, .08), (.065, .142)], 5, GOLD if k.r.random() > .13 else IVORY, p)


def kiosk(k):
    # Green vitreous enamel, concertina shutter, brass counter and pigeonholes.
    p = np.array([-.54, 6.22])
    x, z = p
    k.wall((x-1.21, z), (x+1.21, z), .83, 0, 2.63)
    k.plat(at((x-1.28, z), 2.63), at((x+1.28, z), 2.63), .92, .14)
    k.hold(at((x-1.28, z-.92), 2.63), at((x+1.28, z-.92), 2.63), 0, (0, -1))
    with k.at(x, 0, z):
        k.box(-1.21, 0, -.83, 1.21, 1.04, .83, GREEN)
        k.box(-1.21, 1, .61, 1.21, 2.49, .83, GREEN)
        k.box(-1.29, 2.47, -.93, 1.29, 2.63, .93, GREEN)
        k.box(-1.23, 2.02, -.85, 1.23, 2.49, -.78, IVORY)
        for s in (-1, 1):
            k.box(s*1.11-.11, 1, -.83, s*1.11+.11, 2.48, .76, GREEN)
        k.box(-1.15, 1.03, -1, 1.15, 1.09, .51, 'gilt')
        k.box(-1., 1.59, -.79, 1., 2.06, -.74, SHADE)
        if k.level < 2:
            for yy in np.arange(1.59, 2.03, .061):
                k.box(-1, yy, -.812, 1, yy+.016, -.79, 'steel')
            for i in range(9):
                u = -.9+i*.218
                k.box(u, 1.09, .44, u+.035, 1.86, .61, 'wood')
                k.box(u+.043, 1.09, .48, u+.21, 1.34+.055*(i%4), .6, IVORY if i%2 else GOLD)
            with k.at(scale=(1, 1, -1)):
                k.letters('TICKETS', 0, 2.13, .86, .25, RED, deep=.01)
            k.box(-.86, 1.09, -.79, -.49, 1.37, -.6, RED)
            k.box(-.79, 1.29, -.802, -.55, 1.325, -.79, IRON)


def drive(k):
    # Enclosed machinery under the wheel, accessible to view all round.
    k.lathe([(1.04, 0), (1.04, .26)], 36, SHADE)
    k.lathe([(1.04, .26), (1.04, 1.79)], 48, GLASS, cap=False)
    k.lathe([(1.08, 1.79), (1.08, 1.91), (.48, 2.07), (.36, k.rope-.43)], 32, IVORY)
    for p, q in zip(circle(1.04, 24), circle(1.04, 24)[1:]):
        k.wall(p, q, .04, 0, 1.91, 13)
    k.plat(at((-.76, 0), 1.96), at((.76, 0), 1.96), .76, .17)
    k.wall((-.34, 0), (.34, 0), .34, 1.91, k.rope-.42)
    for a in range(8):
        p = unit(a*PI/4)*1.04
        k.bars(at(p, .26), at(p, 1.84), .054, IVORY)
    k.lathe([(.41, .26), (.41, 1.02), (.28, 1.18), (.15, 1.19), (.15, 1.82)], 24, GREEN)
    for i in range(14):
        k.lathe([(.448, .32+i*.048), (.448, .34+i*.048)], 16, IRON)
    k.lathe([(.64, 1.27), (.64, 1.37), (.23, 1.41)], 28, RED)
    k.box(.49, .29, -.31, .82, 1.07, .31, IRON, bevel=.027)
    for i in range(3):
        k.box(.82, .61+.11*i, -.22, .84, .67+.11*i, .22, BULB)
    k.tube([(-.39, .46, .07), (-.63, .44, .07), (-.73, .53, .07), (-.73, 1.8, .07)], .054, 'gilt')


def gangway(k):
    low = 1.1-k.floor
    a, b = at(MOUTH, low), at(GATE)
    side = at(ALONG)
    k.bars(a-.13*Y, b-.13*Y, 3, BLUE, .2, caps=True)
    k.plat(a-.08*at(NORTH), b, 1.5, .24)
    k.flights.append(np.linspace(a, b, 44))
    for p, q in zip(np.linspace(a, b, 48), np.linspace(a, b, 48)[1:]):
        k.bars(p, q-.007*at(NORTH), 3, 'planks', .055, caps=True)
    # Level apron. Carry each side to its own intersection with the circular edge.
    for s in (-1, 1):
        p = a+side*s*1.5
        q = b+side*s*1.5
        u = q[::2]@ALONG
        v = -math.sqrt(k.radius**2-u*u)
        end = at(u*ALONG+v*NORTH)
        k.fence([p, q, end], mat=IVORY)
        join = min((a for _, a, _, kind in k.outline if kind == 'pane'), key=lambda a: np.linalg.norm(a-end[::2]))
        if np.linalg.norm(join-end[::2]) > .05:
            k.fence([end, at(join)], mat=IVORY)
        if k.level < 2:
            k.bars(p-.24*Y, q-.24*Y, .12, IVORY, .31)
            for f in np.linspace(0, 1, 7):
                point = p+(q-p)*f
                k.bars(point, point+1.21*Y, .093, BLUE, caps=True)
                k.lathe([(.077, 1.18), (.09, 1.24), (.036, 1.31)], 8, 'gilt', point)
            for f in (.08, .92):
                u = p+(q-p)*f
                k.post(u[::2], -12, u[1]-.1, .18, BLUE)
                k.bars(u-.2*Y, u+3.9*Y, .064, BLUE, caps=True)
            if k.fine:
                for start in (.08, .5):
                    points = [p+(q-p)*(start+.42*f)+Y*(3.83-1.54*f*(1-f)) for f in np.linspace(0, 1, 11)]
                    k.tube(points, .018, IRON, 5)
                    for u in points[1:-1]:
                        k.lathe([(.039, -.17), (.081, -.103), (.03, -.04), (.025, 0)], 8, BULB, u)
                k.bars((p+q)*.5, (p+q)*.5+Y*3.89, .064, BLUE)
    finish = b+at(NORTH)*1.82
    k.bars(b-.129*Y, finish-.129*Y, 3, 'planks', .25, caps=True)
    k.plat(b-.012*at(NORTH), finish, 1.5, .26)
    k.flights.append(np.linspace(b, finish, 10))


def pier(k):
    # Through the slots one sees water between the diagonal braces.
    k.deck(.21, SHADE)
    r = k.radius
    if k.level < 2:
        for z in np.arange(-r+.08, r, .152):
            x = math.sqrt(r*r-z*z)
            k.bars((-x, -.028, z), (x, -.028, z), .119, SHADE, .067)
    ring(k, r+.078, -.46, .19, .41, BLUE)
    ring(k, r+.084, -.11, .2, .052, IVORY)
    piles = circle(r-.87, 10)
    for u, v in zip(piles, piles[1:]):
        k.post(u, -12.45, -.2, .238, BLUE)
        for lo, hi, radius, mat in [(-9, -6.58, .31, IRON), (-1.06, -.46, .38, IVORY), (-.46, -.21, .52, BLUE)]:
            k.lathe([(radius, lo), (radius, hi)], 12, mat, at(u))
        k.bars(at(u, -.52), at(v, -.52), .23, BLUE, .47)
        k.bars(at(u, -.41), at(-u, -.41), .18, BLUE, .34)
        for a, b in [(u, v), (v, u)]:
            k.bars(at(a, -.77), at(b, -6.3), .105, IVORY)
        if k.fine:
            for y in (-1.12, -1.20, -5.87):
                k.lathe([(.28, y), (.28, y+.055)], 12, COPPER, at(u))
    gangway(k)
    # A coin telescope on a heavy cast foot and a stack of striped folding chairs.
    p = np.array([5.4, -1.72])
    k.post(p, 0, 1.46, .107, BLUE)
    k.lathe([(.38, 0), (.38, .085), (.19, .25), (.112, .28)], 12, IVORY, at(p))
    k.tube([at(p, 1.39)-X*.48, at(p, 1.52)+X*.47], [.092, .195], IVORY, 18)
    k.tube([at(p, 1.52)+X*.47, at(p, 1.53)+X*.55], .204, IRON, 18)
    k.box(5.24, .94, -1.72, 5.57, 1.24, -1.48, 'gilt')
    k.box(5.34, 1.14, -1.48, 5.49, 1.16, -1.47, IRON)
    k.wall((4.92, -1.72), (5.95, -1.72), .16, 1.28, 1.64)
    k.wall((-5.78, -1.11), (-5.78, .68), .39, 0, .64, 10)
    for i in range(6):
        with k.at(-5.78, .053+i*.109, -.2, turn=(i%3-1)*3):
            for s in (-1, 1):
                k.box(s*.345-.025, -.05, -.9, s*.345+.025, .051, .9, 'wood')
                k.box(-.32, -.035, s*.76-.03, .32, .03, s*.76+.03, 'wood')
            for n in range(8):
                k.box(-.32+.08*n, -.014, -.76, -.24+.08*n, .014, .76, IVORY if n%2 else (RED if i%2 else BLUE))
    k.lathe([(.21, k.rope-.48), (.21, k.eave+.38)], 20, IVORY)


def wheel(k):
    """Revolving assembly. The rope seats in the waist of the black liner."""
    n = (104, 56, 28)[k.level]
    k.lathe([(G-.32, -.21), (G-.01, -.21), (G-.01, -.135), (G-.23, -.135),
             (G-.23, .135), (G-.01, .135), (G-.01, .21), (G-.32, .21),
             (G-.32, -.21)], n, IVORY, cap=False)
    k.lathe([(G-.22, -.135), (G+.012, -.135), (G+.012, -.063),
             (G-.022, -.02), (G-.022, .02), (G+.012, .063), (G+.012, .135),
             (G-.22, .135)], n, 'rubber', cap=False)
    k.lathe([(.19, -.51), (.25, -.46), (.25, -.36), (.49, -.33),
             (.49, -.25), (.39, -.21), (.39, .2), (.49, .21), (.49, .3),
             (.25, .32), (.25, .46)], n//2, SHADE)
    for i in range(12):
        with k.at(turn=30*i):
            k.box(.32, -.134, -.05, G-.31, .134, .05, SHADE, 'lr')
            if k.level < 2:
                for y in (-.15, .15):
                    k.box(.34, y-.021, -.102, G-.298, y+.021, .102, IVORY, 'lr')
            if k.fine:
                k.box(G-.43, -.18, -.175, G-.315, .18, .175, IVORY)
                for r in (.405, G-.19, G-.08):
                    k.lathe([(.031, -.369 if r < 1 else -.235), (.031, -.31 if r < 1 else -.205)], 6, IRON, (r, 0, 0))
                k.box(G-.33, -.207, -.016, G-.08, -.199, .025, COPPER)


def bullwheel(level):
    k = Kit(level == 0)
    k.level = level
    wheel(k)
    return k


def basket(k, point):
    # The chains and the three holes in the rim meet on the same radii.
    y = k.eave-2.22
    with k.at(*at(point, y)):
        k.lathe([(.134, -.25), (.288, -.19), (.426, .012), (.436, .108), (.41, .131)], 16, GREEN)
        k.lathe([(.441, .045), (.441, .079)], 16, 'gilt', cap=False)
        for a in range(3):
            k.bars(at(.4*unit(a*2*PI/3), .07), (0, 2.23, 0), .018, IRON)
        # Ivy falls unevenly over the lip. Lobelia, geraniums and daisies.
        colours = [paint(204, 41, 52), paint(246, 143, 165), IVORY, GOLD, paint(136, 99, 186)]
        leaves = [paint(40, 88, 39), paint(101, 135, 45), paint(61, 102, 40)]
        for i in range(18 if k.fine else 7):
            n = unit(i*2.4)
            p = at(n*k.r.uniform(.24, .46), k.r.uniform(.045, .29))
            k.lathe([(.118, -.14), (.185, -.022), (.15, .075), (.079, .142)], 6, leaves[i%3], p)
            if k.fine and i%2 == 0:
                end = at(n*.48, -k.r.uniform(.26, .78))
                k.bars(p, end, .015, GREEN)
                for s, v in enumerate(np.linspace(p, end, 6)):
                    k.lathe([(.025, -.092), (.078, .018), (.009, .07)], 4, leaves[s%3], v+.049*(-1)**s*X)
            colour = colours[i%5]
            for _ in range(3 if k.fine else 1):
                q = p+at(n*.092, .107)+k.r.uniform(-.082, .082, 3)
                k.lathe([(.034, -.055), (.087, .002), (.061, .066)], 5, colour, q)
                if k.fine:
                    k.lathe([(.023, .066), (.012, .081)], 5, GOLD, q)


def machine(k):
    from shapely.geometry import LineString, Point, Polygon
    floor = Polygon(k.path)
    if not k.isle:
        k.lathe([(.24, k.rope+.38), (.24, k.eave+.11), (.42, k.eave+.18)], 18, IVORY)
    for path in getattr(k, 'tracks', tracks(k.name)):
        curve = LineString(path)
        # Keep paint on the platform, including the very last part of the curve.
        for side in (-1, 1):
            for width, offset, mat, y in [(1.99, 0, SLATE, .006), (.135, LANE+.09, GOLD, .012)]:
                if not offset and side > 0:
                    continue
                d = np.gradient(path, axis=0)
                d /= np.linalg.norm(d, axis=1)[:, None]
                normal = np.stack([d[:, 1], -d[:, 0]], 1)
                for i in range(len(path)-1):
                    a, b = path[i:i+2], normal[i:i+2]
                    p, q = [a+b*(offset*side+s*width/2) for s in (-1, 1)]
                    piece = floor.intersection(Polygon([*p, *q[::-1]]))
                    if piece.area > .0001:
                        k.slab(np.asarray(piece.exterior.coords)[:-1], y, mat)
        # Two guide channels and the tyre drive hung clear of the grip envelope.
        # Place the end wheels on the ceiling beams instead of over open air.
        a, b = curve.intersection(floor).coords[0], curve.intersection(floor).coords[-1]
        start, end = curve.project(Point(a)), curve.project(Point(b))
        rail = np.array([curve.interpolate(s).coords[0] for s in np.linspace(start, end, 55)])
        d = np.gradient(rail, axis=0)
        d /= np.linalg.norm(d, axis=1)[:, None]
        for side in (-1, 1):
            track = rail+side*.249*np.stack([d[:, 1], -d[:, 0]], 1)
            k.line([at(p, k.rope+1.28) for p in track], .097, IRON, .131)
            if k.level < 2:
                k.line([at(p, k.rope+1.22) for p in track], .126, IVORY, .032)
        if k.level == 2:
            continue
        for j, s in enumerate(np.arange(start+.26, end-.19, .51)):
            p = np.array(curve.interpolate(s).coords[0])
            n = np.array(curve.interpolate(s+.04).coords[0])-p
            y = k.rope+1.449
            with k.at(*at(p, y), turn=-angle(n)/DEG, tilt=90):
                count = 12 if k.fine else 7
                k.lathe([(.176, -.115), (.224, -.078), (.224, .078), (.176, .115)], count, 'rubber')
                k.lathe([(.125, -.134), (.125, .134)], count, SHADE)
                if k.fine:
                    k.lathe([(.056, -.298), (.056, .298)], 8, 'steel')
                    k.lathe([(.075, -.177), (.075, -.137)], 8, RED if j%6 == 0 else IRON)
            if j%4 == 0:
                k.bars(at(p, y+.22), at(p, k.eave+.82), .09, IVORY)
            if k.fine:
                k.bars(at(p, y+.15)-.32*at(line.right(n)/np.linalg.norm(n)),
                       at(p, y+.15)+.32*at(line.right(n)/np.linalg.norm(n)), .062, SHADE)
    if k.level < 2:
        locations = [112, 152, 166, 191, 318, 42] if k.name == 'park' else [12, 59, 177, 254, 327]
        for a in locations:
            p = (k.radius-.26)*unit(a*DEG)
            if free(k, p, .74):
                basket(k, p)


def model(name, level):
    k = Hall(name, level)
    {'park': park, 'island': island, 'pier': pier}[name](k)
    pavilion(k)
    machine(k)
    return k
