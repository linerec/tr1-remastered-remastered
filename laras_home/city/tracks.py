"""Lays the railway into the plan: the ground it takes, where its arches and bridges fall, the tracks as lines trains can follow.

Sections for the game (landmarks.sections):
  TRAK  one row a track: name, first point, how many, gauge, speed, which way it runs
  TRKP  its points: x y z (top of the rails) and the distance from its start, in city units
  ARCH  arches left open for a room (rooms.py), metres of the plan (x east, z south): the ends of the span, half widths,
        height of the ground, of the springing, of the crown, 1: the front is on the right of the line, -1: on its left
  STOK  vehicles: prop, prop of its bogies, half the length, pivots from the middle, in city units
Vehicles standing in the city are things with landmarks.MOVES; their row in BOBS says kind RUNS, group the track, long the
distance along it, phase the direction, period the pivots (0: a bogie, which goes with the row before it).
"""
import math

import numpy as np
import shapely
from shapely.geometry import LineString, Point, Polygon, box
from shapely.ops import unary_union

import props
import railway
import station
from growth import polygons
from kit import M, rgb
from railway import APART, HALF, Line

S = 1024.
K = M/S
RUNS = 3
TRAK = np.dtype([('name', 'S16'), ('first', '<u4'), ('count', '<u4'), ('gauge', '<f4'), ('speed', '<f4'), ('way', '<i4'), ('pad', '<u4', 3)])
STOK = np.dtype([('prop', '<i4'), ('bogie', '<i4'), ('half', '<f4'), ('pivot', '<f4')])
STATION = 260., 420., 4.
props.PROPS.update(railway.PROPS)


def halves(x):
    """Half the viaduct's width left (south) and right (north) of the line, by x in the station's frame."""
    if x > 128:
        return HALF, HALF
    if x > 54.5:
        return HALF, 24. if x < 74 else 19. if x < 88 else 13.5 if x < 104 else 8.5
    return 11.9, 27.5


class Railway:
    def __init__(self, frame):
        self.f = frame(*STATION)
        end = [self.f.uv(x, .8) for x in (70., 38., -34.)]
        self.line = Line(railway.ROUTE[:-3]+[(*q, 5.7) for q in end])
        a = self.line
        self.s0 = a.find(railway.TUNNEL)
        self.s1 = self.near(*self.f.uv(36.4, .8))
        self.frame = frame

    def near(self, u, v):
        return self.line.find(v, u)

    def x(self, s):
        """Where s lies in the station's frame."""
        u, v, _ = self.line.at(s)
        return self.f.back(float(u), float(v))[0] if v > 415 and u < 322 else 999.

    def corridor(self):
        s = np.arange(self.s0, self.s1, 2.)
        w = np.array([halves(self.x(q)) for q in s])
        l, r = (np.stack(self.line.at(s, o)[:2], 1) for o in (-(w[:, 0]+.5), w[:, 1]+.5))
        return Polygon(np.concatenate([l, r[::-1]])).buffer(.1).buffer(0)

    def knoll(self):
        u, v, _ = self.line.at(self.s0)
        d = self.line.way(self.s0)
        return self.frame(float(u), float(v), math.degrees(math.atan2(d[1], d[0]))-90.)      # x to the right of the way out, z towards the tunnel's mouth...


def claim(c, take, frame):
    r = c.rail = Railway(frame)
    way = r.corridor()
    u, v, _ = r.line.at(r.s0)
    hill = box(float(u)-32*K, 4.2, float(u)+32*K, float(v)+.2)
    take(c, hill, 'Barrow Knoll')
    built = unary_union([b.shape for b in c.blocks])
    for g in polygons(way.intersection(built), 3.):
        take(c, g, 'Arches', 'cobbles')
    greens = []
    for g, kind, name in c.greens:                          # a corner off the park
        parts = sorted(polygons(g.difference(way.buffer(.8))), key=lambda q: -q.area)
        if len(parts) == 1 and parts[0].area > g.area-.01:
            greens.append((g, kind, name))
            continue
        greens += [(q, kind if i == 0 else 'green', name) for i, q in enumerate(parts) if q.area > 25]
        for q in polygons(g.intersection(way.buffer(.8)), .5)+[q for q in parts if q.area <= 25]:
            c.sites.append((q, 'sight', 'Arches'))
            c.claimed.append((q, 'Arches', 'gravel'))
    c.greens = greens
    for g in polygons(goods_ground().intersection(unary_union([b.shape for b in c.blocks])), 10.):
        take(c, g, 'Goods yard', 'gravel')


GOODS = [(338., 313.), (348., 317.3), (358., 321.6), (367., 325.4)]


def goods_ground():
    return Polygon([(339.5, 303.), (366., 302.), (367.5, 331.), (346., 328.), (340.5, 318.)])


def spans(r, t):
    """What carries the line from the hill to the station: girders over streets, bows over the river, arches between."""
    line = r.line
    s = np.arange(r.s0+4., r.s1-20., .5)
    w = np.array([halves(r.x(q)) for q in s])
    sides = [np.stack(line.at(s, o)[:2], 1) for o in (-w[:, 0], 0*s, w[:, 1])]
    wet = t.c.wet['river'].union(t.c.wet['sea'])
    decks = unary_union([q.line.buffer(q.deck/2+1.1, cap_style=2) for q in t.c.streets if q.deck and q.line.distance(LineString(line.p)) < 6])

    tight = unary_union([q.line.buffer(q.deck/2, cap_style=2) for q in t.c.streets if q.deck]).buffer(1.7).buffer(-1.7)

    def runs(shape):
        hit = np.zeros(len(s), bool)
        for p in sides:
            hit |= shapely.contains(shape, shapely.points(p))
        out, k = [], 0
        while k < len(s):
            if hit[k]:
                j = k
                while j+1 < len(s) and hit[j+1]:
                    j += 1
                out.append([s[k]-.6, s[j]+.6])
                k = j
            k += 1
        return out
    river = runs(wet.buffer(1.4))
    road = [q for q in runs(decks) if not any(q[0] < b and q[1] > a for a, b in river)]
    marks = sorted([(a, b, 'girder') for a, b in road]+[(a, b, 'bow') for a, b in river])
    joined = []
    for a, b, kind in marks:
        if joined and a-joined[-1][1] < 5. and joined[-1][2] == kind:
            joined[-1] = (joined[-1][0], b, kind)
        elif joined and a-joined[-1][1] < 5.:
            joined.append((joined[-1][1], b, kind))
        else:
            joined.append((a, b, kind))
    cuts, at = [], r.s0
    for a, b, kind in joined+[(r.s1, None, '')]:
        gap = a-at
        if gap > .5:
            n = max(1, int(round(gap/11.6)))
            cuts += [(at+gap*i/n, at+gap*(i+1)/n, 'arch') for i in range(n)]
        if b is None:
            break
        n = 2 if kind == 'bow' else max(1, int(math.ceil((b-a)/30.)))
        mid = [a+(b-a)*i/n for i in range(n+1)]
        if kind == 'girder' and n > 1:                      # its piers keep out of the carriageway, or one girder does it
            off = lambda x: min(tight.distance(Point(*np.ravel(line.at(x, o)[:2]))) for o in (-4.4, 0., 4.4))
            mid = [a]+[max((x for x in q+np.arange(-17, 17.1, .5) if a+7 < x < b-7), key=lambda x: min(off(x), .5)-abs(x-q)*.01) for q in mid[1:-1]]+[b]
            mid = [x for x in mid if x in (a, b) or off(x) > .3]
        cuts += [(p, q, kind) for p, q in zip(mid, mid[1:])]
        at = b
    rnd = np.random.default_rng(1868)
    streets = unary_union([q.line for q in t.c.streets if q.line.length > 6])
    green = unary_union([g for g, *_ in t.c.greens]).buffer(2.)
    rows, trades = [], 0
    for i, (a, b, kind) in enumerate(cuts):
        (u0, v0, h0), (u1, v1, h1) = ([float(q) for q in line.at(x)] for x in (a, b))
        l, rr = halves(r.x((a+b)/2))
        d = dict(kind=kind, a=(round(u0/K, 3), round(-v0/K, 3)), b=(round(u1/K, 3), round(-v1/K, 3)), y0=round(h0, 3), y1=round(h1, 3),
                 g0=round(float(t.lie(u0, v0))/M, 2), g1=round(float(t.lie(u1, v1))/M, 2), l=l, r=rr, big=kind == 'arch' and i % 5 == 2, s=(a, b))
        if kind == 'girder':
            d['text'] = ('TARN ALES', 'KINGSMERE GAZETTE', '', 'MERIDIAN LINE', '', 'NIGHT STAR FERRIES')[i % 6]
            d['paint'] = (railway.IRONGREEN, railway.IRONRED, rgb(70, 78, 86))[i % 3]
            posts = []                                      # columns under a long one, where nobody drives
            for z in (-l+.7, 0., rr-.7):
                for f in (.3, .7):
                    free = [x for x in (b-a)*f+np.arange(-.2, .21, .02)*(b-a) if tight.distance(Point(*np.ravel(line.at(a+x, z)[:2]))) > .25]
                    if free and b-a > 24:
                        posts.append((round(float(min(free, key=lambda x: abs(x-(b-a)*f))), 2), round(z, 2)))
            d['posts'] = tuple(posts)
        if kind == 'arch' and l == HALF and min(h0-d['g0'], h1-d['g1']) > 6.4 and not green.contains(Point((u0+u1)/2, (v0+v1)/2)):
            lu, lv, _ = line.at((a+b)/2, -9.)
            ru, rv, _ = line.at((a+b)/2, 9.)
            near = [streets.distance(Point(*q)) for q in ((lu, lv), (ru, rv))]
            side = 1 if near[1] < near[0] else -1
            if min(near) < 11 and rnd.random() < .82:
                d.update(fill=int(rnd.choice([1, 2, 3, 4], p=[.3, .3, .15, .25])), side=side, text=railway.TRADES[trades % len(railway.TRADES)], near=min(near))
                trades += 1
            elif rnd.random() < .5:
                d.update(fill=3, side=side)
        rows.append(d)
    # One of them has a trade whose door is open: on level ground, close to a street, as wide as they get.
    fit = [d for d in rows if d.get('near') and not d['big'] and d['fill'] in (1, 2, 4) and abs(d['g0']-d['g1']) < .3 and min(d['y0'], d['y1'])-d['g0'] > 6.6]
    for d in rows:
        d.pop('near', None) if d not in fit else None
    if fit:
        best = min(fit, key=lambda d: d['near']-.8*math.dist(d['a'], d['b']))
        best.update(fill=6, text='')
        for d in fit:
            d.pop('near')
    return rows


def place(p, moves):
    """p: landmarks.Placer. moves: the flag of things the game may move."""
    t, r, line = p.t, p.c.rail, p.c.rail.line
    F = r.frame
    zero = F(0, 0, 0)                                       # metres of the whole plan: x east, z south
    rows = spans(r, t)
    keep = tuple({k: v for k, v in d.items() if k != 's'} for d in rows)
    p.arches = []
    for d in rows:
        if d.get('fill') == 6:                              # as arch_span() makes it
            g, crown = min(d['g0'], d['g1']), min(d['y0'], d['y1'])-1.25
            rise = min(4.4, (math.dist(d['a'], d['b'])-1.6)*.5, max(crown-g-1.9, 1.2))
            p.arches.append((*d['a'], *d['b'], d['l'], d['r'], g, crown-rise, crown, d['side']))
    p.big('viaduct', railway.viaduct, zero, cell=56., spans=keep, reach=4.)
    for d in rows:                                          # what stops people, what carries them
        a, b = np.array(d['a']), np.array(d['b'])
        e = (b-a)/np.linalg.norm(b-a)
        n = np.array([-e[1], e[0]])                         # to the right of the way
        low = min(d['g0'], d['g1'])

        def quad(x0, x1):
            return [tuple(a+e*x0-n*d['l']), tuple(a+e*x1-n*d['l']), tuple(a+e*x1+n*d['r']), tuple(a+e*x0+n*d['r'])]
        long = np.linalg.norm(b-a)
        if d.get('fill') or d['l'] > 6 and d['kind'] == 'arch':
            p.solid(zero, quad(0, long), low-1, d['y0']-.3, stand=d['y0']-.3)
        elif d['kind'] != 'bow':
            p.solid(zero, quad(-.85, .85), low-1, d['y0']-.3, stand=d['y0']-.3, shade=False)
        mid = (d['r']-d['l'])/2
        q0, q1 = a+n*mid, b+n*mid
        p.floor(zero, (q0[0], d['y0']-.3, q0[1]), (q1[0], d['y1']-.3, q1[1]), (d['l']+d['r'])/2, 2, 1.1)
    bows = [d for d in rows if d['kind'] == 'bow']
    if len(bows) == 2:
        c, e = np.array(bows[0]['b']), np.array(bows[1]['b'])-np.array(bows[0]['a'])
        p.one('river_pier', zero, c[0], c[1], bows[0]['y1']-9.7, turn=-math.degrees(math.atan2(e[1], e[0])))
        for d, q in ((bows[0], 'a'), (bows[1], 'b')):       # the same towers where the bridge meets the land
            f = F(*zero.uv(*d[q]), math.degrees(math.atan2(-e[1], e[0])))
            p.big('bridge_towers_'+q, lambda k, y=d['y0']: railway.towers(k, y, HALF+3.2), f, key=d['y0'])
    # The knoll and the mouth of the tunnel. Its frame: z runs with the line, out of the hill.
    u, v, h = (float(q) for q in line.at(r.s0))
    f = F(u, v, 180., 0)
    x, z = np.meshgrid(np.linspace(-32, 32, 25), np.linspace(-(v-4.4)/K, 0, 19), indexing='ij')
    lie = np.array([[float(t.lie(*f.uv(a, b)))/M-h for a, b in zip(i, j)] for i, j in zip(x, z)])
    g = F(u, v, 180., h*M)
    p.big('tunnel', railway.tunnel, g, cell=80., ground=False, land=tuple(tuple(round(q, 2) for q in w) for w in lie), deep=round((v-4.4)/K, 2), high=8.6)
    p.rect(g, -32, -.9, -4.3, 0, -6, 6.)
    p.rect(g, 4.3, -.9, 32, 0, -6, 6.)
    p.solid(g, [(27*math.cos(a), -23-19*math.sin(a)) for a in np.arange(14)*math.tau/14], -6, 5.)
    for i in range(16):
        a, b = p.r.uniform(-25, 25), p.r.uniform(-(v-6)/K, -7)
        y = float(np.interp(a, x[:, 0], lie[:, 9]))
        y = y+(8.6-y)*np.clip(1-(a/32)**2, 0, 1)**1.35*np.clip(1-((b+20)/((v-4.4)/K-20))**2*(b < -20), 0, 1)**1.2
        uu, vv = g.uv(a, b)
        p.out.thing(('tree_b', 'tree_a')[i % 2], uu*S, g.y(y-.4), vv*S, i*70, .7+.4*p.r.random())
    p.big('station', station.station, r.f, cell=40., reach=6.)
    for name, (x0, x1, n) in (('rail_west', station.WINGS[0]), ('rail_east', station.WINGS[1])):
        p.plug(name, lambda k, w=(x0, x1, n): station.ground(k, *w), r.f, (x0+x1)/2, station.FRONT, x1-x0, station.FRONT-station.SOUTH-.6, 6.5)
    walls(p, r.f)
    lay(p, r, moves)
    yard(p, r, moves)


def walls(p, f):
    """The station's collisions, floors and doors."""
    L, PL = station.L, station.PLAT
    p.rect(f, -L, station.NORTH-.7, L, station.SOUTH, 0, 13., solid=False)
    for x0, z0, x1, z1, y0, y1 in ((-L-.4, -26.7, L+.4, -26., 0, 13.), (-L-.7, -26.7, -L, 26., 0, 13.), (-29, 12, -13, 26, 0, 14.), (13, 12, 36, 26, 0, 14.), (-36, 19.5, -29, 26.5, 0, 34.),
                                   (-13, 11.4, -5.6, 12.1, 0, 17.), (5.6, 11.4, 13, 12.1, 0, 17.), (-13.2, 12, -12.6, 27.6, 0, 17.), (12.6, 12, 13.2, 27.6, 0, 17.),
                                   (-13., 26.7, -10.4, 27.7, 0, 17.), (-4.8, 26.7, -2.8, 27.7, 0, 17.), (2.8, 26.7, 4.8, 27.7, 0, 17.), (10.4, 26.7, 13., 27.7, 0, 17.)):
        p.rect(f, x0, z0, x1, z1, y0, y1, shade=False)
    for x0, z0, x1, z1, h in station.HALL_SOLIDS:            # the kiosk, the clock, the benches
        p.rect(f, x0, z0, x1, z1, 0, h, shade=False)
    p.rect(f, -13, 12, 13, 27.6, 0, 17., solid=False)
    p.rect(f, -L, -26, L, 4, 0, station.RAIL-.3, shade=False, stand=station.RAIL-.3)              # under the tracks
    for a, b in ((-L, -station.STAIR), (station.STAIR, L)):
        p.rect(f, a, 4, b, 12, 0, PL, shade=False, stand=PL)
    p.floor(f, (0, .06, 27), (0, .06, 12.3), 12.5)
    p.floor(f, (0, .06, 22.), (0, PL/2, 16.), station.STAIR, 1, 9.)
    p.floor(f, (0, PL/2, 16.), (0, PL/2, 14.6), station.STAIR, 1, 9.)
    p.floor(f, (0, PL/2, 14.6), (0, PL, 9.6), station.STAIR, 1, 9.)
    for z0, z1 in station.PLATFORMS:
        a = 12. if z1 != 12. else 9.6
        p.floor(f, (-L+1, PL, (z0+min(z1, a if z1 == 12. else z1))/2), (L+18, PL, (z0+min(z1, a if z1 == 12. else z1))/2), (min(z1, a if z1 == 12. else z1)-z0)/2)
    p.floor(f, (-L+5, PL, 12), (-L+5, PL, -25.6), 4.)
    p.floor(f, (21., PL+5.1, -22), (21., PL+5.1, 9), 1.5, 1, .3)
    for z in (8., -6., -20.8):
        p.floor(f, (19.4, PL+5.1, z), (10., PL, z), 1.1, 1, .4)
    for x in (-7.6, 0, 7.6):
        p.door(f, x, 0, 27.6, 0, 5.6, 4.1)
    for x in (-24., -12., 0, 12., 24., 36.):
        for z in (8., -6., -20.):
            p.lamp(*f.uv(x, z), f.y(PL+4.), 9000, (1., .84, .58), 1.2)
    p.lamp(*f.uv(0, 20), f.y(10.), 9000, (1., .82, .52), 1.8)
    for x in (-24, -8, 8, 26):
        p.lamp(*f.uv(x, 30), f.y(4.2), 8000, (1., .8, .5), 1.3)


def lay(p, r, moves):
    """Tracks as points, rails and sleepers to look at, signals, the trains that stand about."""
    line, f = r.line, r.f
    zero = r.frame(0, 0, 0)
    s = np.arange(2., r.near(*f.uv(-26., .8)), 2.)
    x = np.array([r.x(q) for q in s])
    tracks = []

    def points(off, rows=s, z=None):
        """Along the main line at an offset; z: a function of the station's x that takes over near the platforms."""
        u, v, h = line.at(rows, off)
        q = np.stack([u/K, h, -v/K], 1)
        if z is not None:
            for i, xx in enumerate(np.array([r.x(a) for a in rows])):
                if xx < 900:
                    uu, vv = f.uv(xx, z(xx))
                    q[i] = uu/K, h[i], -vv/K
        return q

    def ease(a):
        a = min(1., max(0., a))
        return a*a*(3-2*a)
    tracks.append(('down', points(-APART/2), 25., 1))
    tracks.append(('up', points(APART/2)[::-1], 25., 1))
    in_ = x < 118
    tracks.append(('platform 3', points(0, s[in_], lambda a: -.9-10.2*ease((116-a)/58))[::-1], 8., 0))
    near = x < 88
    tracks.append(('platform 4', points(0, s[near], lambda a: -.9-10.2*ease((116-a)/58)-3.4*ease((86-a)/34))[::-1], 8., 0))
    p.tracks += tracks
    for name, q, _, _ in tracks:
        p.big('rails_'+name.replace(' ', ''), railway.track, zero, cell=110., far=420, pts=tuple(tuple(round(float(c), 3) for c in w) for w in q), reach=1.2, ground=False)
        end = q[-1] if name == 'down' else q[0]
        uu, vv = zero.uv(end[0], end[2])
        p.out.thing('buffer_stop', uu*S, end[1]*M, vv*S, f.deg+180)

    def post(name, at, off, face=1):
        u, v, h = line.at(at, off)
        d = line.way(at)*face
        p.out.thing(name, float(u)*S, float(h-.3)*M, float(v)*S, math.degrees(math.atan2(-d[0], d[1])))
    for at, name in ((r.s0+60, 'signal_clear'), (r.s0+330, 'signal_two'), (r.s0+640, 'signal_clear'), (r.s1-190, 'signal_two'), (r.s1-92, 'signal_stop')):
        post(name, at, -3.7)
    for at, name in ((r.s0+48, 'signal_clear'), (r.s0+400, 'signal_clear'), (r.s1-60, 'signal_stop')):
        post(name, at, 3.7 if at < r.s1-100 else 22.3, -1)
    p.one('signal_box', f, 64., -20.4, station.RAIL+.8, turn=180)
    p.rect(f, 59.5, -22.4, 68.5, -18.4, 0, 9.)
    p.big('goods_shed_', railway.goods_shed, r.frame(354., 309.5, 4., p.lie(354., 309.5)))
    g = r.frame(354., 309.5, 4., p.lie(354., 309.5))
    p.rect(g, -17, -6.5, 17, 6.5, 0, 8.)
    p.train(0, 26., ('dmu_cab', 'dmu_mid', 'dmu_cab'), moves)
    p.train(2, 5., ('coach', 'coach', 'coach', 'loco'), moves, tint=rgb(116, 30, 34))
    p.train(1, r.line.long-r.s0-360., ('dmu_cab', 'dmu_mid', 'dmu_cab'), moves)


def yard(p, r, moves):
    """Rails in the setts: the goods yard and the line along the docks under the cranes."""
    import landmarks
    q = landmarks.yard_frame()
    pts = GOODS+[q.uv(-74, -12.), q.uv(-40, -12.), q.uv(10, -12.), q.uv(74, -12.)]
    dock = Line([(*a, 0.) for a in pts], ease=20)
    s = np.arange(0, dock.long, 2.)
    u, v, _ = dock.at(s)
    base = np.stack([u, v], 1)
    side = [base]
    for off, a, b in ((4.2, 0., 36.), (-4.2, 6., 44.)):     # sidings either hand, run back into the line
        m = (s >= a) & (s <= b+36)
        t = np.clip((s[m]-b)/36, 0, 1)
        o = off*(1-t*t*(3-2*t))
        uu, vv, _ = dock.at(s[m], o)
        side.append(np.stack([uu, vv], 1))
    for i, w in enumerate(side):
        h = np.array([p.lie(*c)/M for c in w])
        p.tracks.append((('dock', 'goods 1', 'goods 2')[i], np.stack([w[:, 0]/K, h+.01, -w[:, 1]/K], 1), 3., 0))
        d = np.gradient(w, axis=0)
        d /= np.linalg.norm(d, axis=1, keepdims=True)
        n = np.stack([-d[:, 1], d[:, 0]], 1)*.72*K
        p.rails += [[tuple(c) for c in w+n], [tuple(c) for c in w-n]]
        for e, k in ((w[0], 1), (w[-1], -1)) if i == 0 else ((w[0], 1),):
            dd = d[0] if k > 0 else d[-1]
            p.out.thing('buffer_stop', e[0]*S, p.lie(*e), e[1]*S, math.degrees(math.atan2(-dd[1]*k, -dd[0]*k)))
    p.train(4, 150., ('wagon_flat', 'wagon_flat', 'wagon_flat', 'shunter'), moves)
    p.train(5, 2., ('wagon_van', 'wagon_van', 'wagon_coal', 'wagon_tank'), moves)
    p.train(6, 2., ('wagon_coal', 'wagon_coal', 'wagon_coal', 'wagon_coal'), moves)


def sections(p):
    trak = np.zeros(len(p.tracks), TRAK)
    pts = []
    for row, (name, q, speed, way) in zip(trak, p.tracks):
        s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]
        row['name'], row['first'], row['count'], row['gauge'], row['speed'], row['way'] = name.encode(), sum(len(a) for a in pts), len(q), 1.435*M, speed*M, way
        pts.append(np.stack([q[:, 0], q[:, 1], -q[:, 2], s], 1)*M)
    stok = np.zeros(len(railway.STOCK), STOK)
    for row, (n, (long, pivot, bogie)) in zip(stok, railway.STOCK.items()):
        row['prop'], row['bogie'], row['half'], row['pivot'] = p.out.number[n], p.out.number.get(bogie, -1), long/2*M, pivot*M
    return [(b'TRAK', trak), (b'TRKP', np.concatenate(pts).astype('<f4')), (b'STOK', stok), (b'ARCH', np.array(p.arches, '<f4').reshape(-1, 10))]
