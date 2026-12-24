"""The great sights in their places: which ground they take from the plan, where everything stands, what the game may move.

kingsmere.py calls claim(city) when the streets are laid, place(town) with the other landmarks, finish(town) when the houses
are up, and puts sections(town) into the city file. The models themselves are in boats, harbour, seaside, railway, sights.
Tables for the game:
  BOBS  what floats or turns: things carry flag MOVES and the row number as their seed
  FLOR  floors that are not the ground, in the layout of PLAT: a strip from a to b, half as wide, so thick
  DOOR  ways in: middle, the direction in, width, height
"""
import math
from random import Random

import numpy as np
import shapely
import shapely.affinity as af
from shapely.geometry import LineString, Point, Polygon, box
from shapely.ops import nearest_points, unary_union

import boats
import booths
import civic
import growth
import harbour
import industry
import kit
import minster
import modern
import ocean
import props
import railway
import seaside
import surface
import tracks
from growth import polygons
from kit import M, rgb

S = 1024.
K = M/S                                                     # blocks in a metre
MOVES = 0x4000                                              # a thing with a row in BOBS
BOBS = np.dtype([('kind', '<u4'), ('group', '<u4'), ('heave', '<f4'), ('roll', '<f4'), ('pitch', '<f4'), ('period', '<f4'), ('long', '<f4'), ('phase', '<f4')])
SGHT = np.dtype([('name', 'S16'), ('o', '<f4', 3), ('deg', '<f4'), ('wide', '<f4'), ('deep', '<f4'), ('high', '<f4')])       # where a sight can be entered: rooms.py
FLOR = np.dtype([('a', '<f4', 3), ('b', '<f4', 3), ('half', '<f4'), ('thick', '<f4'), ('surface', '<u4'), ('pad', '<u4', 3)])
DOOR = np.dtype([('p', '<f4', 3), ('yaw', '<f4'), ('wide', '<f4'), ('high', '<f4'), ('kind', '<u4'), ('pad', '<u4')])
FLOATS, TURNS, HANGS = 0, 1, 2                              # 3: tracks.RUNS
DONE = {'station', 'cityhall', 'power'}                     # sites that kingsmere.py leaves to us
DOCK, LOCK = (411., 327., 9.), (464., 333., math.degrees(math.atan2(6, 36)))    # the long dock and its lock: middle, direction
LOCK_WIDE = 30.

for _m in (boats, booths, harbour, seaside, ocean):
    props.PROPS.update(_m.PROPS)


class Frame:
    """A place in the plan to build from: metres, x along the direction deg, z to its right, y up from level."""

    def __init__(self, u, v, deg=0., level=0.):
        self.u, self.v, self.deg, self.level = u, v, deg, level
        self.c, self.s = math.cos(math.radians(deg)), math.sin(math.radians(deg))

    def uv(self, x, z):
        return self.u+K*(x*self.c+z*self.s), self.v+K*(x*self.s-z*self.c)

    def y(self, y):
        return self.level+y*M

    def shape(self, x0, z0, x1, z1):
        return Polygon([self.uv(x, z) for x, z in ((x0, z0), (x1, z0), (x1, z1), (x0, z1))])

    def ring(self, pts):
        return [self.uv(x, z) for x, z in pts]

    def back(self, u, v):
        """A point of the plan in this frame."""
        a, b = (u-self.u)/K, (v-self.v)/K
        return a*self.c+b*self.s, a*self.s-b*self.c


class Mass:
    """Something solid that is not one of houses.py's: for shade, collisions and the map."""
    ground = True

    def __init__(self, ring, base, top, stand=None, shade=True, solid=True, low=None):
        self.ring = [tuple(q) for q in ring]
        self.base, self.top, self.shade, self.solid = base, top, shade, solid
        self.stand = top if stand is None else stand
        self.ground = low is None
        if low is not None:
            self.base = low


# ---------------------------------------------------------------------------------------------------- ground
def take(c, shape, name, floor=None):
    """Ground for a sight: the blocks give it up, the streets stay as they are."""
    rest = []
    for b in c.blocks:
        if not b.shape.intersects(shape):
            rest.append(b)
            continue
        parts = sorted(polygons(b.shape.difference(shape.buffer(.35, join_style=2)).buffer(-.6).buffer(.6), 34), key=lambda g: -g.area)
        for i, g in enumerate(parts):
            rest.append(growth.Block(g.simplify(.1), b.zone, b.year, b.name, b.ident if i == 0 else 5000+len(rest)))
    c.blocks = rest
    c.sites.append((shape, 'sight', name))
    c.claimed.append((shape, name, floor))


def claim(c):
    """After the streets: the harbour's wider lock, and room for every sight."""
    c.claimed = []
    tracks.claim(c, take, Frame)
    ocean.claim(c)
    lock = af.translate(af.rotate(box(-18.5, -LOCK_WIDE*K/2, 18.5, LOCK_WIDE*K/2), LOCK[2], origin=(0, 0)), LOCK[0], LOCK[1])
    dock = af.translate(af.rotate(box(-39, -9.6, 39, 9.4), DOCK[2], origin=(0, 0)), DOCK[0], DOCK[1])
    c.wet['docks'] = unary_union([c.wet['docks'], lock, dock]).buffer(.05).buffer(-.05)
    c.land = c.land.difference(c.wet['docks'])
    built = [b.shape for b in c.blocks]
    c.boxes = unary_union([g.intersection(q) for g in built for q in (box(384, 336, 446, 362), box(440, 340, 482, 394)) if g.intersects(q)])
    for g in polygons(c.boxes, 20.):
        take(c, g, 'Container yard', 'asphalt_old')
    take(c, Frame(*FISH).shape(-31, -11, 31, 11), 'Fish Market', 'setts')
    take(c, Frame(*NETS).shape(-13, -6, 13, 8), 'Net lofts', 'cobbles')
    take(c, Frame(*FERRY).shape(-30, -26, 30, 12), 'Ferry terminal', 'asphalt_old')
    take(c, Frame(*ARCADES).shape(-27, -14, 27, .5), 'Arcades', 'paving')
    claim_sights(c)
    # Quays are paved wherever ships lie.
    wet = unary_union(list(c.wet.values()))
    rest = wet.buffer(11.).intersection(box(300, 60, 470, 372)).difference(unary_union([wet]+[b.shape for b in c.blocks]+[g for g, *_ in c.sites+c.greens+c.places]))
    c.places.append((rest.buffer(-.05), 'quay', 'The quays'))


# Where things are: u, v, the way their x runs. Fronts (z) look to the right of that way.
FISH = 340.6, 150., 81.                                     # its back to the sea
NETS = 344.2, 131.5, 81.+180
FERRY = 404., 285.5, 15.
ARCADES = 331.4, 92.4, 86.
PIER = 337.4, 87.5, -4.
WHEEL = 329.4, 74.6, 86.


def yard_frame():
    """The container quay: x along the north edge of the long dock, z to the water."""
    a = math.radians(DOCK[2])
    return Frame(DOCK[0]-math.sin(a)*9.4, DOCK[1]+math.cos(a)*9.4, DOCK[2])


# ---------------------------------------------------------------------------------------------------- the sights
# name: where one would like it (u, v, the way its x runs), the ground it covers (x0, z0, x1, z1 in metres), what lies on that ground
SIGHTS = {
    'theatre': (238.9, 347., 84.5, (-14, -20.5, 14, 17.6), 'paving'), 'market': (229., 275.5, 0., (-18.2, -31.5, 18.2, 31.5), 'yorkstone'),
    'cinema': (209.8, 178., 2., (-13.2, -38.6, 13.2, .4), 'paving'), 'football': (25.8, 183., 90., (-59.6, -47, 59.6, 48.8), 'asphalt_old'),
    'brewery': (125., 198., 80., (-18, -17, 16.5, 15), 'setts'), 'waterworks': (27., 230., -4., (-28, -9.5, 29, 28), 'gravel'),
    'grand': (335.8, 112.6, 81., (-26, -10.5, 26, 9.6), 'paving'), 'asteria': (309.4, 107., 88., (-17.4, -7, 18.8, 8.2), 'paving'),
    'gasholder': (15.5, 299., 0., (-21, -21, 21, 21), 'gravel'), 'gasholder_b': (358., 351., 0., (-21, -21, 21, 21), 'gravel'),
    'larch_a': (30., 62., 20., (-13, -9, 23, 9), 'paving'), 'larch_b': (26., 38., 48., (-13, -9, 23, 9), 'paving'), 'larch_c': (18., 80., -12., (-13, -9, 23, 9), 'paving'),
    'larch_d': (53., 104., 100., (-13, -9, 23, 9), 'paving'), 'larch_e': (20., 112., 75., (-13, -9, 23, 9), 'paving'),
    'tern': (392., 382., 32., (-22, -11, 22, 16), 'granite'), 'drum': (412., 385., 0., (-14, -14, 14, 14), 'granite'), 'wedge_a': (378., 366., 32., (-13, -9.5, 13, 9.5), 'granite'),
    'wedge_b': (420., 372., 9., (-13, -9.5, 13, 9.5), 'granite'),
}
DEEP = {'cityhall': 'granite', 'station': 'setts', 'power': 'asphalt_old'}    # ground of kingsmere.py's own sites that we build on
MINSTER = 172., 276., 14.


def fit(c, want, rect_, reach=16.):
    """The spot nearest to the one wanted where a rectangle lies wholly on building land."""
    u, v, deg = want
    land = unary_union([b.shape for b in c.blocks if b.shape.distance(Point(u, v)) < 60]).buffer(.02)
    shapely.prepare(land)
    best = None
    for q in np.arange(0, reach, .7):
        for a in np.linspace(0, math.tau, max(1, int(q*4)), endpoint=False):
            for turn in (0, -4, 4, -9, 9, -15, 15):
                f = Frame(u+q*math.cos(a), v+q*math.sin(a), deg+turn)
                g = f.shape(*rect_)
                miss = 0. if land.contains(g) else g.difference(land).area
                cost = miss*3+q+abs(turn)*.12
                if best is None or cost < best[0]:
                    best = cost, miss, f
        if best[1] < .3 and q > best[0]:
            break
    return best[1], best[2]


def claim_sights(c):
    c.spots = {}
    m = Frame(*MINSTER)
    foot = unary_union([m.shape(-36.6, -10.4, 38.2, 10.4), m.shape(8.7, -21.2, 20.3, 21.2), m.shape(-37.2, -13.8, -28.2, 13.8)])
    c.sites.append((foot, 'sight', 'The Minster'))
    h = Frame(275., 272., -12.)
    take(c, h.shape(-31, 18.95, 31, 55), 'City Hall Square', 'granite')
    for name, (u, v, deg, r, floor) in SIGHTS.items():
        miss, f = fit(c, (u, v, deg), r)
        if miss > 20:
            print(f'{name}: {miss:.1f} blocks of its ground belong to somebody else', flush=True)
        take(c, f.shape(*r), name, floor)
        c.spots[name] = f
        if name == 'cinema':                                # nothing in front of it
            for g in polygons(f.shape(-16, .4, 16, 34).intersection(unary_union([b.shape for b in c.blocks])), 1.):
                take(c, g, 'Cinema forecourt', 'paving')


class Sights:
    """The rest of Placer: one method a sight."""

    def sights(self):
        t, c = self.t, self.c
        for name in ('theatre', 'market', 'cinema', 'football', 'brewery', 'waterworks', 'grand', 'asteria'):
            f = c.spots[name]
            r = SIGHTS[name][3]
            f.level = max(self.lie(*f.uv(x, z)) for x in (r[0], 0, r[2]) for z in (0, r[3]))
            build = {'theatre': civic.theatre, 'market': civic.market, 'cinema': civic.cinema, 'football': modern.football, 'brewery': industry.brewery,
                     'waterworks': industry.waterworks, 'grand': modern.grand, 'asteria': modern.asteria}[name]
            low = min(self.lie(*f.uv(x, z)) for x in (r[0], r[2]) for z in (r[1], r[3]))
            self.big(name, build, f, cell=70. if name == 'football' else 40.)
            if f.level-low > 60:                            # it stands on a plinth where the ground falls away
                self.plinth(name, f, r, (f.level-low)/M)
        self.minster()
        g = next(s for s, what, _ in c.sites if what == 'cityhall').centroid
        h = Frame(275., 272., -12., 0)
        h = Frame(*h.uv(0, -3.6), -12., self.lie(g.x, g.y))
        self.big('cityhall', civic.cityhall, h)
        for x0, z0, x1, z1, y1 in ((-29.6, -15.4, 29.6, 15.4, 17.), (-5, -2, 5, 8, 47.), (-7, 13.8, 7, 19, 17.)):
            self.rect(h, x0, z0, x1, z1, 0, y1)
        self.door(h, 0, 1.6, 14., 0, 2.4, 3.)
        for x in (-20, 0, 20):
            self.lamp(*h.uv(x, 24), h.y(6.), 12000)
            for s in (-1, 1):
                self.out.thing('lamp_quay', *self.spot(h, x+s*7, 30), h.deg)
        self.out.thing('fountain', *self.spot(h, -17, 40), 0, 1.1)
        self.out.thing('fountain', *self.spot(h, 17, 40), 0, 1.1)
        for x in (-26, 0, 26):
            for z in (27, 50):
                self.out.thing('tree_c' if x else 'bench_stone', *self.spot(h, x, z), h.deg)
        w = next(s for s, what, _ in c.sites if what == 'power').centroid
        p = Frame(w.x, w.y, 9., self.lie(w.x, w.y))
        self.big('powerstation', industry.powerstation, p, cell=70.)
        for x0, z0, x1, z1, y1 in ((-30, 9, 30, 31, 20.), (-27.5, -14, 27.5, 9, 30.), (-15, -9.5, 15, 4.5, 46.), (-26, -28, 26, -17, 15.)):
            self.rect(p, x0, z0, x1, z1, 0, y1)
        for n, lift in (('gasholder', .66), ('gasholder_b', .36)):
            f = c.spots[n]
            f.level = self.lie(f.u, f.v)
            self.big(n, industry.gasholder, f, cell=60., r=17., high=30., lift=lift)
            self.solid(f, [(19.5*math.cos(a), 19.5*math.sin(a)) for a in np.arange(16)*math.pi/8], 0, 30*lift)
        for i, n in enumerate('abcde'):
            f = c.spots['larch_'+n]
            f.level = min(self.lie(*f.uv(x, 0)) for x in (-12, 0, 12, 19))
            tint = (rgb(214, 120, 60), rgb(80, 130, 160), rgb(120, 146, 84), rgb(196, 160, 64), rgb(170, 70, 62))[i]
            self.big('larch_'+n, modern.larch, f, cell=60., floors=(20, 17, 22, 18, 15)[i], tint=tint)
            self.rect(f, -12, -7.5, 12, 7.5, 0, 58.)
            self.rect(f, 16.4, -2.9, 21.6, 2.9, 0, 64.)
        # the castle, draped on its mound
        f = Frame(168., 317., 0., self.lie(168., 317.))
        q = np.linspace(-34, 34, 24)
        land = tuple(tuple(round((self.lie(*f.uv(x, z))-f.level)/M, 2) for z in q) for x in q)
        self.big('castle', modern.castle, f, cell=80., land=land)
        for i in range(16):
            a0, a1 = 2*math.pi*i/16, 2*math.pi*(i+1)/16
            if i != 12:
                self.solid(f, [(r*math.cos(a), r*math.sin(a)) for r, a in ((12., a0), (12., a1), (9.9, a1), (9.9, a0))], -4, 8., shade=False)
        for x0, z0, x1, z1, y1 in ((-13.5, -20.5, 13.5, 17, 24.), (-13, -20, 13, -6, 25.)):
            self.rect(c.spots['theatre'], x0, z0, x1, z1, 0, y1)
        self.door(c.spots['theatre'], 1.7, 0, 17, 0, 9., 4.)
        self.lamp(*c.spots['theatre'].uv(1.7, 20), c.spots['theatre'].y(4.6), 9000, (1., .78, .46), 2.)
        self.rect(c.spots['cinema'], -12.6, -38, 12.6, -1, 0, 15.)
        self.plug('sovereign', civic.cinema_doors, c.spots['cinema'], 0, 0, 2*civic.CINEMA_WAY, 37., 5.2)
        self.door(c.spots['cinema'], 0, 0, 0, 0, 11., 3.2)
        self.lamp(*c.spots['cinema'].uv(0, 1.6), c.spots['cinema'].y(4.1), 9000, (1., .84, .74), 2.2)
        self.lamp(*c.spots['cinema'].uv(8, 5), c.spots['cinema'].y(14.), 14000, (1., .22, .26), 1.6)
        for x0, z0, x1, z1, y1 in ((-17, -9, 15, 9, 14.), (3, -6, 15, 6, 27.), (-16.5, -16, -10.5, -9, 9.)):
            self.rect(c.spots['brewery'], x0, z0, x1, z1, 0, y1)
        for x0, z0, x1, z1, y1 in ((-26, -8, 2, 8, 14.), (7.4, -3.6, 14.6, 3.6, 45.), (16, -7, 28, 6, 8.)):
            self.rect(c.spots['waterworks'], x0, z0, x1, z1, 0, y1)
        self.rect(c.spots['grand'], -25, -9, 25, 9, 0, 27.)
        self.plug('grand', modern.grand_ground, c.spots['grand'], 0, 9, 2*modern.GRAND_WAY, 17.6, 5.3)
        self.door(c.spots['grand'], 0, 0, 9, 0, 2.6, 3.)
        self.rect(c.spots['asteria'], -17, -6.5, 17, 6.5, 0, 22.)
        for n, x in (('grand', -16), ('grand', 0), ('grand', 16), ('asteria', 1)):
            self.lamp(*c.spots[n].uv(x, 12), c.spots[n].y(4.6), 9000)
        f = c.spots['football']
        for x0, z0, x1, z1, y1 in ((-48, 35, 48, 48.6, 15.), (-46, -45.8, 46, -35, 9.), (52, -24.4, 58.8, 24.4, 8.), (-58.8, -24.4, -52, 24.4, 8.)):
            self.rect(f, x0, z0, x1, z1, 0, y1)
        for x in (-56, 56):
            for z in (-39, 39):
                self.lamp(*f.uv(x*.6, z*.6), f.y(34.), 34000, (.92, .96, 1.), 5.)
        f = c.spots['market']
        for x0, z0, x1, z1 in ((-16, -23.8, -15.4, 23.8), (15.4, -23.8, 16, 23.8)):
            self.rect(f, x0, z0, x1, z1, 0, 8., shade=False)
        for s in (-1, 1):
            for x in (-12.6, 12.6):
                self.rect(f, x-3.1, s*26.9-3.1, x+3.1, s*26.9+3.1, 0, 13., shade=False)
            for x0, x1 in ((-5.9, -4.2), (4.2, 5.9), (-9.6, -8.5), (8.5, 9.6)):
                self.rect(f, x0, s*29.6-.4, x1, s*29.6+.4, 0, 12.4, shade=False)
            self.door(f, 0, 0, s*30, 0 if s > 0 else 180, 8.4, 4.6)
        self.rect(f, -16, -30, 16, 30, 0, 12., solid=False)
        self.floor(f, (0, .08, -30), (0, .08, 30), 15.7)
        for z in (-22, -11, 0, 11, 22):
            self.lamp(*f.uv(0, z), f.y(7.3), 9000, (1., .84, .58), 1.5)
        self.towers(t)
        self.floods()

    def floods(self):
        """The town is proud of a few things and lights them up."""
        warm, white, green = (1., .74, .42), (1., .93, .80), (.62, 1., .78)
        m = Frame(*MINSTER, self.lie(*MINSTER[:2]))
        for x, z in ((-48, -14), (-48, 14), (-24, 24), (-2, 26), (30, 24), (46, 0), (30, -24), (-2, -26), (-24, -24)):
            self.lamp(*m.uv(x, z), m.y(3.), 23000, warm, -.30)
        self.lamp(*m.uv(14.5, 0), m.y(30.), 12000, warm, -.35)
        self.lamp(*m.uv(-32.6, -16), m.y(38.), 17000, warm, -.35)
        h = Frame(*Frame(275., 272., -12.).uv(0, -3.6), -12.)
        for x, z in ((-24, 27), (-8, 30), (8, 30), (24, 27), (-38, 0), (38, 0)):
            self.lamp(*h.uv(x, z), h.y(2.), 19000, white, -.2)
        for x, z in ((-9, 13), (9, 13)):
            self.lamp(*h.uv(x, z), h.y(26.), 16000, white, -.26)
        s = self.c.rail.f
        self.lamp(*s.uv(-34, 36), s.y(16.), 17000, warm, -.35)
        self.lamp(*s.uv(-44, 22), s.y(18.), 16000, warm, -.3)
        for x in (-10, 10, 28):
            self.lamp(*s.uv(x, 40), s.y(4.), 13000, warm, -.22)
        k = Frame(168., 317., 0., self.lie(168., 317.))
        for a in (.3, 1.6, 2.9, 4.2, 5.4):
            self.lamp(*k.uv(24*math.cos(a), 24*math.sin(a)), k.y(1.), 13000, (1., .66, .3), -.3)
        f = Frame(*PIER, 1.1*M)
        for x, z in ((186, 0), (208, 24), (208, -24), (242, 0)):
            self.lamp(*f.uv(x, z), f.y(3.), 15000, green, -.26)
        p = self.c.spots['grand']
        for x in (-20, 0, 20):
            self.lamp(*p.uv(x, 20), p.y(2.), 15000, white, -.22)
        g = next(q for q, what, _ in self.c.sites if what == 'power').centroid
        w = Frame(g.x, g.y, 9., self.lie(g.x, g.y))
        for x in (-20, 0, 20):
            self.lamp(*w.uv(x, 44), w.y(2.), 19000, (.8, .9, 1.), -.2)
        for u, v in ((309, 200), (315, 233), (306, 218), (318, 218)):
            self.lamp(u, v, 5*M, 12000, (1., .5, .3), -.2)
        y = yard_frame()
        for x in (-33., 17.):
            for z in (6., -12.):
                self.lamp(*y.uv(x, z), y.y(27.), 26000, white, 16.)
        for x in (-70, -8, 52):
            self.lamp(*y.uv(x, -34), y.y(16.), 20000, (1., .7, .4), 8.)

    def spot(self, f, x, z):
        u, v = f.uv(x, z)
        return u*S, self.lie(u, v), v*S

    def plinth(self, name, f, r, drop):
        def build(k):
            x0, z0, x1, z1 = r
            k.sweep([(x0, z1), (x1, z1), (x1, z0), (x0, z0)], [(0, -drop-.4), (0, -.12), (.06, -.1), (.06, 0)], 'rustic')
            k.slab([(x0, z1), (x1, z1), (x1, z0), (x0, z0)], 0., SIGHTS[name][4])
        build.__module__ = 'landmarks'
        self.big('plinth_'+name, build, f, cell=200., far=420, key=repr((r, drop)), ground=False)
        self.floor(f, (r[0], 0, (r[1]+r[3])/2), (r[2], 0, (r[1]+r[3])/2), (r[3]-r[1])/2, 1, 9.)

    def minster(self):
        f = Frame(*MINSTER)
        f.level = self.lie(*f.uv(-44, 0))+.68*M
        self.big('minster', minster.minster, f, reach=6.)
        walls = [(-27, s*10.1-.5, 9, s*10.1+.5) for s in (-1, 1)]+[(20, s*10.1-.5, 38, s*10.1+.5) for s in (-1, 1)]
        walls += [(8.4, 10.6, 9.6, 21), (19.4, 10.6, 20.6, 21), (8.4, -21, 9.6, -10.6), (19.4, -21, 20.6, -10.6), (8.4, -21.6, 20.6, -20.8), (37.8, -10.6, 38.8, 10.6)]
        walls += [(8.4, 20.8, 13.1, 21.6), (15.9, 20.8, 20.6, 21.6), (-37.4, -14, -27.6, -4.6), (-37.4, 4.6, -27.6, 14), (-37, 1.8, -35.6, 4.8), (-37, -4.8, -35.6, -1.8)]
        walls += [(x-.7, s*5.2-.7, x+.7, s*5.2+.7) for s in (-1, 1) for x in (-21, -15, -9, -3, 3, 26, 32)]+[(x-1.2, s*5.2-1.2, x+1.2, s*5.2+1.2) for s in (-1, 1) for x in (9, 20)]
        walls += [(20.2, s*2.9-1.8, 21.4, s*2.9+1.8) for s in (-1, 1)]+[(35, -2, 36.7, 2)]+[(-24, s*2.65-1.6, 3.6, s*2.65+1.6) for s in (-1, 1)]
        for w in walls:
            low = w[0] == 35 or w[0] == -24
            self.rect(f, *w, -1, 1. if low else 6. if w[0] == 20.2 else 18., shade=False)
        for r in ((-27, -10.6, 38, 10.6), (8.4, -21, 20.6, 21), (-37, -14, -27, 14)):
            self.rect(f, *r, 0, 19., solid=False)
        self.rect(f, 8.4, -6, 20.6, 6, 0, 45., solid=False)
        for z, y in ((-9.3, 60.), (9.3, 33.)):
            self.rect(f, -37.3, z-4.7, -27.9, z+4.7, 0, y, solid=False)
        self.floor(f, (-44, -.02, 0), (38, -.02, 0), 10.5, 1, 9.)
        self.floor(f, (14.5, -.02, -21), (14.5, -.02, 24), 5.6, 1, 9.)
        self.door(f, -36.4, 0, 0, -90, 3.6, 5.)
        self.door(f, 14.5, 0, 21.5, 0, 2.8, 4.)
        for x in (-21, -9, 3, 26):
            self.lamp(*f.uv(x, 0), f.y(5.4), 9000, (1., .72, .38), 1.5)
        for x, z in ((14.5, 0), (35, 0), (-32, 0)):
            self.lamp(*f.uv(x, z), f.y(7.), 10000, (1., .74, .42), 1.3)

    def towers(self, t):
        """Meridian Quay: a hull in glass with a sail on it, a drum, two wedges that lean towards each other."""
        r = Random(1986)
        spots = self.c.spots

        def shaft(f, ring, floors, tint, module, name):
            look = dict(wall=('alu', 0xFFFFFFFF), trim=('granite', rgb(150, 154, 160)), paint=tint, frame=rgb(210, 214, 214), mid=[module], back=None, seed=7)
            h = t.stand(Polygon(f.ring(ring)), 'tower', floors, r, look=look, roof='flat', name=name)
            return Frame(f.u, f.v, f.deg, h.top)
        x = np.linspace(-20, 20, 13)
        z = 9.5*(1-(x/20)**2)**.72
        hull = list(zip(x, z))+list(zip(x[::-1][1:-1], -z[::-1][1:-1]))
        g = shaft(spots['tern'], hull, 32, rgb(44, 74, 92), 'glass_fin', 'Tern Tower')
        self.big('crown_tern', modern.crown_tern, g, cell=80.)
        a = np.arange(16)*math.pi/8
        g = shaft(spots['drum'], list(zip(12.5*np.cos(a), 12.5*np.sin(a))), 21, rgb(70, 92, 88), 'glass_b', 'The Drum')
        self.big('crown_drum', modern.crown_drum, g, cell=80.)
        for n, floors, turn in (('wedge_a', 17, 0), ('wedge_b', 25, 180)):
            f = spots[n]
            g = shaft(f, [(-12, 8.5), (12, 8.5), (12, -8.5), (-12, -8.5)], floors, rgb(96, 84, 60), 'glass_dark', 'Wedge')
            g.deg += turn
            g.c, g.s = math.cos(math.radians(g.deg)), math.sin(math.radians(g.deg))
            self.big('crown_'+n, modern.crown_wedge, g, cell=80.)
        f = Frame(*spots['tern'].uv(0, 9.3), spots['tern'].deg)
        f.level = self.lie(f.u, f.v)
        self.big('lobby_tern', modern.lobby, f, cell=80., far=300)


# ---------------------------------------------------------------------------------------------------- placing
class Placer(Sights):
    def __init__(self, t):
        self.t, self.c, self.out = t, t.c, t.out
        self.r = np.random.default_rng(1897)
        self.water = surface.WATER_Y
        self.tide = -self.water/M
        self.wet = unary_union(list(self.c.wet.values()))
        self.land = box(0, 0, growth.SIZE, growth.SIZE).difference(self.wet)
        self.bobs, self.floors, self.doors, self.masses, self.tracks, self.rails = [], [], [], [], [], []
        self.named = {}
        self.posts, self.plugs = [], []

    def lie(self, u, v):
        return float(self.t.lie(u, v))

    def one(self, name, f, x=0., z=0., y=0., turn=0., tint=0xFFFFFFFF, scale=1., flags=0, seed=None):
        u, v = f.uv(x, z)
        self.out.thing(name, u*S, f.y(y), v*S, f.deg+turn, scale, tint, flags, seed)

    def register(self, name, maker, far):
        if name not in self.out.number:
            props.PROPS[name] = (maker, far, None)
            self.out.number[name] = len(self.out.names)
            self.out.names.append(name)

    def big(self, name, build, f, cell=40., far=900, tint=0xFFFFFFFF, near=0, panes=False, **k):
        """A sight of its own: one model cut into pieces on a grid, each with a near and a far version. panes: glass one sees through."""
        fine, coarse = (kit.make(build, q, name, **k) for q in (True, False))
        a = kit.split(fine, cell)
        b = kit.split(coarse, cell, set(a))
        for key, (o, piece) in a.items():
            d = piece.data                                  # detail alone: from afar a speck stands for it
            other = b[key][1] if key in b else kit.Ready(tuple(a[d[5][0]] for a in d[:5])+(np.array([[0, 1, 2]]),))

            def maker(q, x=piece, y=other):
                return x if q else y
            maker.near, maker.flags = near, 8 if panes else 0
            n = f'{name}.{key[0]}.{key[1]}'
            self.register(n, maker, far)
            u, v = f.uv(o[0]/M, o[2]/M)
            self.out.thing(n, u*S, f.level, v*S, f.deg, 1., tint)
        self.named[name] = (f, fine.triangles(), coarse.triangles(), len(a))
        return fine

    def plug(self, name, build, f, x, z, wide, deep, high):
        """The part of a sight that gives way to a room behind it (sightsof.py): x, z the middle of its foot in the frame, wide along
        the front, deep into the house, high the ground storey. build draws what stands there from afar, in the frame of the sight."""
        self.big('plug_'+name, build, f, cell=2000.)
        u, v = f.uv(x, z)
        self.plugs.append((name.encode(), (u*S, f.level, v*S), f.deg, wide, deep, high))

    def solid(self, f, ring, y0, y1, stand=None, shade=True, solid=True, floating=False):
        """A block for collisions and shade: ring in metres of the frame."""
        r = f.ring(ring)
        if not Polygon(r).exterior.is_ccw:
            r = r[::-1]
        self.masses.append(Mass(r, f.y(y0), f.y(y1), None if stand is None else f.y(stand), shade, solid, f.y(y0) if floating else None))

    def rect(self, f, x0, z0, x1, z1, y0, y1, **k):
        self.solid(f, [(x0, z0), (x1, z0), (x1, z1), (x0, z1)], y0, y1, **k)

    def floor(self, f, a, b, half, surface_=1, thick=.6):
        """A walkable strip between two points (x, y, z) of the frame, half metres to either side."""
        (ua, va), (ub, vb) = f.uv(a[0], a[2]), f.uv(b[0], b[2])
        self.floors.append((ua*S, f.y(a[1]), va*S, ub*S, f.y(b[1]), vb*S, half*M, thick*M, surface_))

    def door(self, f, x, y, z, turn, wide, high, kind=0):
        """turn: 0 leads in from the front (z), as the frame lies."""
        u, v = f.uv(x, z)
        self.doors.append((u*S, f.y(y), v*S, f.deg+turn, wide*M, high*M, kind))

    # ------------------------------------------------------------------------------------------ afloat
    def boat(self, name, u, v, deg, livery=None, scale=1.):
        b = boats.BOATS[name]
        tint = b[2][int(self.r.integers(len(b[2]))) if livery is None else livery % len(b[2])]
        flags, seed = 0, None
        if b[7]:
            flags, seed = MOVES, len(self.bobs)
            long = {'c': 160., 'f': 60., 'd': 44.}.get(name[0], 12.)
            self.bobs.append((FLOATS, 0, b[4]*M, b[5], b[6], b[7]*(.92+.16*self.r.random()), long*M, self.r.random()*6.28))
        self.out.thing(name, u*S, self.water, v*S, deg, scale, tint, flags, seed)
        return Frame(u, v, deg, self.water)

    def moor(self, name, u, v, heading, long, beam, livery=None, gap=.7, warps=True, high=2.):
        """Alongside the quay nearest to a point, bow the way of heading (degrees), as close as her sides allow."""
        edge = self.wet.boundary
        edge = max(edge.geoms, key=lambda g: -g.distance(Point(u, v))) if hasattr(edge, 'geoms') else edge
        s = edge.project(Point(u, v))
        h = long*K*.42
        a, b = (np.array(edge.interpolate((s+q) % edge.length).coords[0]) for q in (-h, h))
        d = (b-a)/np.linalg.norm(b-a)
        if d @ (math.cos(math.radians(heading)), math.sin(math.radians(heading))) < 0:
            d = -d
        m = np.array(edge.interpolate(s).coords[0])
        n = np.array([-d[1], d[0]])
        if not self.wet.contains(Point(*(m+n*2.5))):
            n = -n
        deg = math.degrees(math.atan2(d[1], d[0]))
        hull = af.rotate(box(-long*K/2*.93, -beam*K/2, long*K/2*.93, beam*K/2), deg, origin=(0, 0))
        off = beam*K/2
        while off < beam*K/2+9:
            c = m+n*(off+gap*K)
            if self.land.distance(Point(*c)) > beam*K*.4 and not self.land.intersects(af.translate(hull, *c)):
                break
            off += .15
        f = self.boat(name, *c, deg, livery)
        if warps:
            self.warps(name, f, long, beam, high, -1 if n @ (f.s, -f.c) > 0 else 1)
        return f

    def warps(self, name, f, long, beam, high, side):
        """Lines from her bitts to bollards on the quay; side: 1 when the quay lies to starboard."""
        lines, posts = [], []
        for x, lead in ((.44, .10), (.40, -.10), (-.42, -.10), (-.38, .10)):
            a = np.array([x*long, high, side*beam*.40])
            u, v = f.uv((x+lead)*long, side*beam*.5)
            q = nearest_points(self.land.buffer(-.55), Point(u, v))[0]
            bx, bz = f.back(q.x, q.y)
            if math.hypot(bx-a[0], bz-a[2]) > long*.35+14:
                continue
            posts.append((q.x, q.y))
            lines.append((tuple(a), (bx, -self.water/M+.45, bz)))
        if not lines:
            return
        n = f'warps_{len([k for k in props.PROPS if k.startswith("warps_")])}'

        def build(k):
            for a, b in lines:
                a, b = np.array(a), np.array(b)
                t = np.linspace(0, 1, 9 if k.fine else 4)[:, None]
                sag = min(1.4, .05*np.linalg.norm(b-a)+.15)
                p = a+(b-a)*t-np.array([0, sag, 0])*4*t*(1-t)
                k.tube(p, .035 if long < 40 else .06, ('cloth', rgb(190, 176, 140)), 5 if k.fine else 3, cap=False)
        build.__module__ = 'landmarks'
        self.register(n, kit.model(build, n, key=repr(lines), ground=False, reach=1.), 200 if long < 60 else 420)
        self.out.thing(n, f.u*S, f.level, f.v*S, f.deg)
        for u, v in posts:
            if not any(math.dist((u, v), q) < 1.2 for q in self.posts):
                self.posts.append((u, v))
                self.out.thing('bollard_quay', u*S, self.lie(u, v), v*S, 0)

    # ------------------------------------------------------------------------------------------ the harbour
    def harbour(self):
        r = self.r
        one, blue = self.one, rgb(52, 98, 140)
        f = yard_frame()
        ship = self.moor('container_ship', *f.uv(-4, 0), DOCK[2], 166., 25.4, gap=1.2, high=12.5)
        for x, n in ((-33., 'gantry_idle'), (17., 'gantry')):
            one(n, f, x, 0, tint=blue)
            for z in (-3., -21.):
                for q in (-8.2, 8.2):
                    self.rect(f, x+q-3, z-.8, x+q+3, z+.8, 0, 2.2, shade=False)
        for z in (-3., -21.):                               # crane rails
            self.rail_line(f, (-84., z), (76., z))
        room = self.c.boxes.buffer(-.5)                     # stacks with aisles between, wherever a block of them fits
        n = 0
        for j, z in enumerate((-31.5, -51.5, -71.5, -91.5, -111.5)):
            for x in np.arange(-70., 150., 30.):
                if not room.contains(f.shape(x-12.4, z-7.7, x+12.4, z+7.7)):
                    if room.contains(f.shape(x-5, z-2.5, x+5, z+2.5)):
                        one('straddle', f, x, z, turn=float(self.r.integers(0, 4))*45)
                    continue
                one('stack_'+'abcab'[(n*3+j*2) % 5], f, x, z, y=(self.lie(*f.uv(x, z)))/M)
                self.rect(f, x-12.3, z-7.6, x+12.3, z+7.6, 0, 9.)
                n += 1
        for x in range(-80, 80, 14):                        # bollards along the quay
            one('bollard_quay', f, x, -1.1)
        a = math.radians(DOCK[2])                           # the south quay: luffing cranes, a coaster, the tug
        g = Frame(DOCK[0]+math.sin(a)*9.6, DOCK[1]-math.cos(a)*9.6, DOCK[2]+180)
        for x, n in ((-52., 'luffing_a'), (-14., 'luffing_b'), (34., 'luffing_c')):
            one(n, g, x, -6.2, tint=(rgb(86, 108, 96), rgb(70, 104, 128), rgb(150, 110, 60))[int(x) % 3])
            self.rect(g, x-4, -9.6, x+4, -2.6, 0, 8., shade=False)
        self.rail_line(g, (-78., -3.), (70., -3.))
        self.rail_line(g, (-78., -9.4), (70., -9.4))
        self.moor('barge_lighter', *g.uv(28, 0), DOCK[2], 22., 6., 0)
        self.moor('tug', *g.uv(-36, 0), DOCK[2], 28., 9.4, 0, gap=.9)
        # The lock, both pairs of gates, the keeper's house between them.
        k = Frame(LOCK[0], LOCK[1], LOCK[2]-90.)            # x across from north to south, z towards the sea
        k = Frame(LOCK[0], LOCK[1], LOCK[2]+90.)
        for z, turn in ((30., 0), (-30., 0)):
            self.one('lock_gates', k, 0, z, 0, turn)
            for s in (-1, 1):
                a1 = (s*15., .55, z)
                self.floor(k, a1, (0, .55, z+4.9), .95, 1, .5)
        for x in (-19.5, 19.5):
            for z in (-20., 0., 20.):
                one('capstan', k, x, z)
        one('lockhouse', k, -24., 6., turn=90)
        self.rect(k, -27., 3., -21., 9., 0, 5.)
        # Beyond the lock: buoys for the way in.
        for u, v, n in ((492, 346, 'buoy_star'), (490, 327, 'buoy_port'), (505, 330, 'buoy_card'), (404, 216, 'buoy_port'), (404, 243, 'buoy_star'), (436, 224, 'buoy_port'),
                        (438, 256, 'buoy_star'), (492, 206, 'buoy_card'), (380, 250, 'buoy_star'), (452, 96, 'buoy_card')):
            self.boat(n, u, v, 20.)
        self.boat('dredger', 382., 229., 196., 0)
        self.boat('barge_hopper', 383.2, 224.0, 196., 0)
        self.fishing()
        self.old_dock()
        self.ferry()
        self.river()
        self.front()
        return ship

    def rail_line(self, f, a, b):
        """A crane rail let into the quay."""
        self.rails.append([f.uv(*a), f.uv(*b)])

    def train(self, track, start, cars, moves, tint=0xFFFFFFFF):
        """Vehicles behind one another from start metres along a track; the last one leads, a cab at the tail looks back."""
        q = self.tracks[track][1]
        s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]

        def at(x):
            return np.array([np.interp(x, s, q[:, i]) for i in range(3)])
        for i, n in enumerate(cars):
            long, pivot, bogie = railway.STOCK[n]
            mid = start+long/2
            start += long
            way = -1 if n == 'dmu_cab' and i == 0 else 1
            a, b = at(mid-(pivot or 2.)), at(mid+(pivot or 2.))
            deg = math.degrees(math.atan2(-(b[2]-a[2]), b[0]-a[0]))+(180 if way < 0 else 0)
            c = (a+b)/2
            self.out.thing(n, c[0]*M, c[1]*M, -c[2]*M, deg, 1., tint, moves, len(self.bobs))
            self.bobs.append((tracks.RUNS, track, 0, 0, 0, pivot*M, mid*M, way))
            for x in (mid-pivot, mid+pivot) if bogie else ():
                a, b = at(x-1.), at(x+1.)
                c = (a+b)/2
                self.out.thing(bogie, c[0]*M, c[1]*M, -c[2]*M, math.degrees(math.atan2(-(b[2]-a[2]), b[0]-a[0])), 1., 0xFFFFFFFF, moves, len(self.bobs))
                self.bobs.append((tracks.RUNS, track, 0, 0, 0, 0, x*M, way))

    def fishing(self):
        """The fish quay, the mole that shelters it, the lifeboat."""
        one, r = self.one, self.r
        f = Frame(*FISH)
        self.big('fish_market', harbour.fish_market, f, cell=70.)
        for side in (-1, 1):                                # arcades are open: only the pillars and the closed end bays are walls
            for i in range(11):
                self.rect(f, -30.1+6.*i-.85, side*9.5-.3, -30.1+6.*i+1.05, side*9.5+.3, 0, 7.4, shade=False)
            for x in (-27, 27):
                self.rect(f, x-3, side*9.5-.3, x+3, side*9.5+.3, 0, 7.4, shade=False)
            self.door(f, 0, 0, side*9.5, 0 if side > 0 else 180, 4.3, 4.7)
        self.rect(f, -30, -9.5, 30, 9.5, 0, 7.5, solid=False)
        self.floor(f, (-30, .12, 0), (30, .12, 0), 9.5)
        for i, z in enumerate((-9.6, -6.2, -2.6, .9, 4.4, 7.8, 11.)):           # net lofts in a crooked row
            one('net_loft_'+'abcbaca'[i], Frame(*NETS), -11+i*3.6, -1.+.6*(i % 2), turn=(-3, 2, 0, 4, -2, 1, -4)[i])
            self.rect(Frame(*NETS), -12.5+i*3.6, -2.6, -9.6+i*3.6, 1.2, 0, 9.)
            del z
        q = nearest_points(self.land, Point(360, 122))[0]   # the lifeboat house at the water's edge
        g = Frame(q.x-.6, q.y, 90.-9.)
        self.big('lifeboat_house', harbour.lifeboat_house, g, drop=self.tide)
        self.rect(g, -4.7, -18, 4.7, 0, 0, 7.)
        self.floor(g, (0, .1, -18), (0, .1, 0), 4.6)
        self.floor(g, (0, .1, 0), (0, -self.tide-.2, 33), 2.9)
        self.door(g, 0, 0, 0, 0, 5.6, 5.2)
        self.boat('lifeboat', *g.uv(0, 47), g.deg-60, 0)
        # The mole: out from the shore, then round towards the river's mouth.
        p = [(350.4, 151.5), (362, 151.5), (374, 154.5), (386, 160.5), (397, 169.5), (406, 180.5)]
        f = Frame(p[0][0], p[0][1], 0.)
        path = [f.back(*q) for q in growth.smooth(p, 3.)]
        path = [q for i, q in enumerate(path) if i == 0 or math.dist(q, path[i-1]) > 1.]
        self.big('mole', harbour.mole, f, cell=64., path=tuple((round(x, 3), round(z, 3)) for x, z in path), drop=self.tide)
        for a, b in zip(path[:-1], path[1:]):
            self.floor(f, (a[0], 0, a[1]), (b[0], 0, b[1]), 4.1, 1, 9.)
        self.mole_line = LineString([f.uv(*q) for q in path])
        e = np.subtract(path[-1], path[-2])
        e = e/np.linalg.norm(e)
        end = np.add(path[-1], e*3.)
        g = Frame(*f.uv(*end), f.deg)
        self.big('lighthouse', harbour.lighthouse, g, cell=60.)
        self.solid(g, [(4.4*math.cos(a), 4.4*math.sin(a)) for a in np.arange(12)*math.pi/6], 0, 26.)
        self.floor(g, (-7.4, 0, 0), (7.4, 0, 0), 7.4, 1, 9.)
        self.lamp(*g.uv(0, 0), 22.5*M, 60000, (1., .95, .8), 2.)
        for i in range(4, len(path)-2, 5):
            q = path[i]
            one('lamp_quay', f, q[0], q[1]+0., 0.)
            u, v = f.uv(*q)
            self.lamp(u, v, 1700., 7000)
        # The fleet: along the quay, and two deep under the mole.
        for i, (v, n, l) in enumerate(((191, 'fish_beamer', 0), (179, 'fish_trawler', 1), (170.5, 'fish_trawler', 0), (163, 'fish_crabber', 3), (158.2, 'fish_crabber', 0))):
            long, beam = dict(fish_beamer=(24.5, 8.4), fish_trawler=(17.2, 6.4), fish_crabber=(9.2, 3.9))[n]
            self.moor(n, 352, v, 80 if i % 2 else 260, long, beam, l)
        self.boat('fish_trawler', 356.6, 176.8, 262, 3)
        self.boat('fish_crabber', 355.6, 166., 84, 1)
        m = self.mole_line
        for t, n, l, side in ((13, 'fish_crabber', 2, 1), (19, 'fish_crabber', 1, 1), (28, 'fish_trawler', 2, 1), (39, 'fish_beamer', 1, 1), (52, 'pilot', 0, 1), (59, 'boat_tender', 2, 1)):
            q, w = m.interpolate(t), m.interpolate(t+.5)
            d = np.array([w.x-q.x, w.y-q.y])*2
            nrm = np.array([-d[1], d[0]])                   # left of the way: the harbour side
            off = 4.2*K+{'fish_beamer': 4.4, 'fish_trawler': 3.4, 'fish_crabber': 2.3, 'pilot': 2.7}.get(n, 1.3)*K+.4
            self.boat(n, *(np.array([q.x, q.y])+nrm*off*side), math.degrees(math.atan2(d[1], d[0]))+(180 if t % 2 else 0), l)
        for u, v, n in ((362, 160, 'boat_row'), (365, 170, 'boat_row'), (371, 163, 'boat_tender'), (377, 176, 'yacht_cruiser'), (384, 184, 'fish_crabber'), (368, 184, 'boat_row')):
            self.boat(n, u, v, r.uniform(40, 80))
        for i in range(46):                                 # what lies about on a fish quay
            u, v = 346.8+r.uniform(-1.4, 2.4), r.uniform(153, 194)
            if self.land.buffer(-.8).contains(Point(u, v)) and not any(Point(u, v).within(g) for g, *_ in self.c.claimed):
                self.out.thing(('crate', 'pallet', 'barrel', 'crate')[i % 4], u*S, self.lie(u, v), v*S, r.uniform(0, 360), 1., boats.BOXES[i % 8])

    def old_dock(self):
        """Yachts where the wool ships lay; the paddle steamer has the north quay to herself."""
        f = Frame(338.6, 253.2, 12., self.water)
        self.one('pontoon', f, 1., 1.5)
        self.floor(f, (-29, .45, 1.5), (31, .45, 1.5), 1.3, 1, .8)
        k = 0
        for i in range(7):
            x = 1.-30+60*(i+.5)/7
            for s in (-1, 1):
                for w in (-2.05, 2.05):
                    n = ('yacht_sloop', 'yacht_sloop', 'yacht_cruiser', 'yacht_sloop', 'yacht_ketch' if i in (0, 6) else 'yacht_sloop', 'yacht_sloop')[k % 6]
                    if n == 'yacht_ketch':
                        n = 'yacht_sloop'
                    k += 1
                    if k % 9 == 4:
                        continue
                    u, v = f.uv(x+w, 1.5+s*6.8)
                    self.boat(n, u, v, f.deg+(90 if s < 0 else -90)+(180 if k % 4 == 0 else 0), k)
        self.moor('paddle', *f.uv(4, -19), 12, 46., 10.2, 0, high=2.)
        self.moor('yacht_ketch', *f.uv(16, 19), 12, 14., 3.9, 0, warps=False)
        self.moor('yacht_ketch', *f.uv(-2, 19), 12, 14., 3.9, 1, warps=False)
        q = nearest_points(self.land, Point(*f.uv(-14, 25)))[0]
        del q
        self.moor('boat_tender', *f.uv(-14, 19), 12, 3.4, 1.6, 1, warps=False)
        self.moor('tug', 352., 240.5, 10, 28., 9.4, 1, gap=.9)

    def ferry(self):
        f = Frame(*FERRY)
        self.big('ferry_terminal', harbour.terminal, f)
        self.rect(f, -23, -7.5, 23, 7.5, 0, 9.)
        self.rect(f, 15.5, -11, 20.5, -7, 0, 14.)
        booths.ferry(self, f)
        s = self.moor('ferry', 414., 278.5, 11., 96., 17., 0, gap=1.5, high=6.5)
        x = s.back(*nearest_points(self.land, Point(*s.uv(-52, 0)))[0].coords[0])
        del x
        # Her ramp: from the quay behind the stern.
        u, v = s.uv(-49.5, 0)
        d = np.array([-s.c, -s.s])
        back = 0.
        while not self.land.contains(Point(u+d[0]*back, v+d[1]*back)) and back < 26:
            back += .3
        if back < 25:
            g = Frame(u+d[0]*back, v+d[1]*back, s.deg+90.)
            run = max(10., back/K-1.5)
            self.big('linkspan', harbour.linkspan, g, run=run, drop=self.tide)
            self.floor(g, (0, .1, 0), (0, -self.tide+2.4, run), 4.4, 0)

    def river(self):
        """Narrowboats above the bridges, boats by the hour at Abbey Meadows, a coaster below them."""
        kinds = ('narrow_trad', 'narrow_work', 'narrow_hire', 'narrow_trad', 'narrow_hire', 'narrow_trad', 'narrow_work')
        for i, u in enumerate((66, 74.5, 83, 91.5, 100, 108.5, 131)):
            self.moor(kinds[i], u, 222, 0 if i % 3 else 180, 17.2, 2.4, i, gap=.35, warps=i % 2 == 0, high=.8)
        for i, u in enumerate((64, 143, 152)):
            self.moor(kinds[i+2], u, 255 if u < 100 else 258, 180, 17.2, 2.4, i+1, gap=.35, warps=False)
        q = nearest_points(self.land, Point(92, 236))[0]
        a = nearest_points(self.land, Point(97, 236))[0]
        d = math.degrees(math.atan2(a.y-q.y, a.x-q.x))
        f = Frame(q.x, q.y, d, self.water)
        n = 1 if self.wet.contains(Point(*f.uv(0, 4))) else -1
        f = Frame(q.x, q.y, d if n > 0 else d+180, self.water)
        self.one('pontoon', f, 4., 13.4, 0, scale=.42)
        self.one('gangway', Frame(f.u, f.v, f.deg), -7, -.3, scale=.95 if self.tide > 4 else .4)
        for i in range(12):
            u, v = f.uv(-7+i*2., 13.4+(3.2 if i % 2 else -3.2))
            self.boat(('boat_row', 'boat_row', 'boat_punt')[i % 3], u, v, f.deg+90+self.r.uniform(-6, 6))
        g = Frame(*f.uv(6, -9), f.deg)
        g.level = self.lie(g.u, g.v)
        self.one('boat_hire', g)
        self.rect(g, -4, -5.5, 4, 5.5, 0, 5.)
        q, a = (nearest_points(self.land, Point(x, 240))[0] for x in (77, 82))                    # the boatbuilder, a little upstream
        d = math.degrees(math.atan2(a.y-q.y, a.x-q.x))
        g = Frame(q.x, q.y, d if self.wet.contains(Point(*Frame(q.x, q.y, d).uv(0, 4))) else d+180)
        for n, x, z in (('boat_shed', 0, -13.5), ('dinghies', 11.5, -6.)):
            u, v = g.uv(x, z)
            self.one(n, Frame(u, v, g.deg, self.lie(u, v)))
        g.level = self.lie(*g.uv(0, -13))
        self.rect(g, -5, -22, 5, -5.2, 0, 7.)
        self.coaster = self.moor('coaster', 331, 199, 0, 52., 9.2, 0, high=2.4)
        for u, v in ((160, 246), (182, 240), (268, 232), (289, 226)):
            self.boat('boat_row', u, v, self.r.uniform(0, 360))

    def front(self):
        """The pier and what stands at its foot; the beach; the wild shore with its wrecks."""
        one = self.one
        f = Frame(*PIER, 1.1*M)
        self.big('pier', seaside.pier, f, cell=60.)
        L, ow, hw = seaside.LONG, seaside.OUT, seaside.HEAD
        for a, b, w in ((0, L, 5.5), (ow[0]-10, ow[0]+10, ow[1]/2), (hw[0], L, hw[1]/2)):
            self.floor(f, (a, 0, 0), (b, 0, 0), w, 1, 1.)
        g = Frame(*f.uv(hw[0]+5., 0), f.deg, f.level)
        self.big('pavilion', seaside.pavilion, g, cell=50.)
        for x0, z0, x1, z1 in ((0, 1.9, .4, 16), (0, -16, .4, -1.9), (0, 15.6, 38, 16), (0, -16, 38, -15.6), (37.6, -16, 38, 16)):
            self.rect(g, x0, z0, x1, z1, 0, 7.4, shade=False, floating=True)
        self.rect(g, 0, -16, 38, 16, 0, 9., solid=False, floating=True)
        self.door(g, 0, 0, 0, -90, 3.4, 4.9)
        h = Frame(*f.uv(ow[0], 6.6), f.deg, f.level)
        one('helter', h, tint=0xFFFFFFFF, turn=180)
        self.solid(h, [(3.3*math.cos(a), 3.3*math.sin(a)) for a in np.arange(10)*math.pi/5], 0, 15., shade=False, floating=True)
        one('gallopers', Frame(*f.uv(ow[0], -6.0), f.deg, f.level), scale=.86)
        for x in np.arange(14., L, 26.):
            self.lamp(*f.uv(x, 0), f.y(4.), 9000)
        for z in (-18., 0, 18.):
            self.lamp(*g.uv(19, z), f.y(6.), 14000, (1., .78, .46))
        self.lamp(*h.uv(0, 6), f.y(5.), 9000)
        w = Frame(*WHEEL)
        w.level = self.lie(w.u, w.v)
        self.wheel(w)
        a = Frame(*ARCADES)
        a.level = self.lie(a.u, a.v)
        for x, n, wide in ((-13.4, 'arcade_a', 26.), (12.4, 'arcade_b', 20.)):
            one(n, a, x, 0)
            self.rect(a, x-wide/2, -13, x+wide/2, -12.6, 0, 7.)
            for s in (-1, 1):
                self.rect(a, x+s*wide/2-.4, -13, x+s*wide/2+.4, 0, 0, 7.)
            self.rect(a, x-wide/2, -13, x+wide/2, 0, 0, 7., solid=False)
            self.door(a, x, 0, 0, 0, wide-1.6, 3.7, 1)
            self.lamp(*a.uv(x, 1.5), a.y(4.), 9000, (1., .5, .7))
            self.lamp(*a.uv(x, -6), a.y(3.5), 7000, (1., .8, .6))
        # Huts in a row where the promenade runs out, the beach below, mud and wrecks where nobody goes.
        shore = max((e for e in surface.lines(self.land.boundary.intersection(box(318, 1, 470, 127)))), key=lambda e: e.length)
        shore = shore if shore.coords[0][1] > shore.coords[-1][1] else shapely.reverse(shore)       # southwards, the sea to its left
        hut = [rgb(200, 70, 60), rgb(240, 236, 224), rgb(70, 130, 170), rgb(236, 190, 80), rgb(110, 170, 140), rgb(230, 150, 160), rgb(60, 80, 120)]
        k = 0
        for t in np.arange(0, shore.length-1, 1.05):
            p, q = shore.interpolate(t), shore.interpolate(t+.4)
            if not 8 < p.y < 66:
                continue
            d = np.array([q.x-p.x, q.y-p.y])/.4
            c = np.array([p.x, p.y])+np.array([d[1], -d[0]])*2.6                 # inland
            k += 1
            if k % 23 > 19:
                continue
            self.out.thing('beach_hut', c[0]*S, self.lie(*c), c[1]*S, math.degrees(math.atan2(-d[1], -d[0])), 1., hut[(k*5+k//7) % 7])
        back = shapely.reverse(shore)                       # northwards: the sea to its right
        line = [back.interpolate(t).coords[0] for t in np.arange(0, back.length, 1.6)]
        south, north = [p for p in line if p[1] < 62], [p for p in line if p[1] > 56]
        o = Frame(340., 60., 0.)
        for name, part, build in (('mud', south, dict(out=62., foot=1.7, mat='mud', rough=.34)), ('beach', north, dict(out=26., foot=2.1, rough=.22))):
            path = tuple(tuple(round(q, 2) for q in o.back(*p)) for p in part)
            self.big(name, seaside.shingle, o, cell=100., path=path, drop=self.tide, ground=False, **build)
            for i in range(4, len(path)-4, 2):              # it can be walked on at low tide
                p, q = np.array(path[i-1]), np.array(path[i+1])
                d = (q-p)/np.linalg.norm(q-p)
                c, n = (p+q)/2, np.array([-d[1], d[0]])
                h = [(f, -self.tide+build['foot']*(1-f)**1.3-1.1*f**4) for f in (0, .4, .8)]
                for (f0, y0), (f1, y1) in zip(h[:-1], h[1:]):   # from behind the wall's face: on a curve straight strips leave wedges of water at its foot
                    a, b = c+n*(build['out']*f0 or -2.4), c+n*build['out']*f1
                    self.floor(o, (a[0], y0, a[1]), (b[0], y1, b[1]), math.dist(p, q)/2+.6, 3 if name == 'mud' else 2, 9.)
        for u, v, n, deg, sink in ((345.5, 22, 'wreck_ribs', 62, -.2), (352., 44, 'wreck_barge', 118, .1)):
            self.out.thing(n, u*S, self.water+sink*M, v*S, deg)
        for i in range(5):
            self.out.thing('boat_row', (337.+i*1.6)*S, self.water+1.25*M-i*60, (64.+i*2.1)*S, 10+30*i, 1., boats.BOATS['boat_row'][2][i])

    def wheel(self, f):
        r, h = seaside.WHEEL
        one = self.one
        one('wheel_frame', f)
        for x in (-8.2, 8.2):
            self.rect(f, x-1.3, -6., x+1.3, 6., 0, 4., shade=False)
        self.floor(f, (-7, 1.1, 0), (7, 1.1, 0), 5.6)
        group = len(self.bobs)
        self.bobs.append((TURNS, group, 0, 6., 0, 60., r*M, 0))                  # 6 degrees a second, about its own z
        one('wheel_rim', f, 0, 0, h, flags=MOVES, seed=group)
        for i in range(20):
            a = 2*math.pi*i/20
            self.bobs.append((HANGS, group, 0, 6., 0, 60., r*M, a))
            one('wheel_car', f, r*math.cos(a), 0, h+r*math.sin(a), tint=(boats.RED, boats.YELLOW, boats.TEAL, boats.BLUE)[i % 4], flags=MOVES, seed=len(self.bobs)-1)
        for x in (-8, 8):
            self.lamp(*f.uv(x, 6), f.y(6.), 12000, (1., .6, .75))

    def lamp(self, u, v, y, reach, colour=(1., .74, .42), power=1.4):
        self.out.lamps.append((u*S, y, v*S, reach, *colour, power))


# ---------------------------------------------------------------------------------------------------- what kingsmere.py calls
def place(t):
    p = t.sights = Placer(t)
    t.yards += [(g, DEEP[what]) for g, what, _ in t.c.sites if what in DONE]
    for shape, _, floor in t.c.claimed:
        if floor:
            t.yards.append((shape, floor))
    p.harbour()
    tracks.place(p, MOVES)
    p.sights()
    ocean.place(p, Frame)                                   # last: her rows end the tables
    t.solid += [Polygon(m.ring).buffer(0) for m in p.masses if m.solid or m.shade]
    way = t.c.rail.corridor().buffer(1.6)                   # no lamps or trees up through the railway
    t.solid.append(way)
    t.trees = [q for q in t.trees if not way.contains(Point(q[0]))]


def finish(t):
    """After the houses are built: the sights throw shade and stop people like houses do."""
    t.b.houses += t.sights.masses


def ground(t, f):
    """Rails and the like, let into the paving. f: surface.Surface."""
    for line in t.sights.rails:
        f.ribbon(line, -.03, .03, 5, 5, 'steel', step=4)
        f.ribbon(line, -.11, -.03, 3, 3, 'asphalt', step=4)
        f.ribbon(line, .03, .11, 3, 3, 'asphalt', step=4)


def sections(t):
    p = t.sights
    bobs = np.array([tuple(b) for b in p.bobs], BOBS)
    flor = np.zeros(len(p.floors), FLOR)
    for q, (ax, ay, az, bx, by, bz, half, thick, s) in zip(flor, p.floors):
        q['a'], q['b'], q['half'], q['thick'], q['surface'] = (ax, ay, az), (bx, by, bz), half, thick, s
    door = np.array([((x, y, z), yaw, w, h, kind, 0) for x, y, z, yaw, w, h, kind in p.doors], DOOR)
    return [(b'BOBS', bobs), (b'FLOR', flor), (b'DOOR', door), (b'SGHT', np.array(p.plugs, SGHT))]+tracks.sections(p)+ocean.sections(p)
