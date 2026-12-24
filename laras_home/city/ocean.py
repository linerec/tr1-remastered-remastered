"""The Ocean Terminal: a long finger of quay at the open sea, a customs hall, cranes, and the berth the town has kept free.

The quay is land like the rest of the town (claim() takes it from the sea), the berth beside it is dredged deeper than the
harbour (DEEP), and the ship in it (titanic.py, titanic_in.py) can be there or not: her things carry flag SHIP, her lights
LIT, and section SHIP says which rows of LAMP, PLAT and PRSM are hers (all of them the last in their tables).
"""
import math

import numpy as np
from shapely.geometry import Polygon, box
from shapely.ops import unary_union

import bodies
import booths
import titanic as T
import titanic_in as I
from kit import M, disc, model, rect, rgb

S = 1024.
K = M/S
G, P = 'gloss', 'plating'
SHIP, LIT, INSIDE = 0x2000, 0x1000, 0x0800                  # flags of things: hers, what of hers shines, what lies under her decks (<<9: how dim)
AT = 458., 226., -90.                                       # amidships in the plan, the way her bow points: out to sea, port side to the quay
EDGE = 464.7                                                # the quay's face
QUAY = [(462.5, 303.), (EDGE, 309.), (EDGE, 162.), (466., 160.6), (479.6, 160.6), (481., 162.), (481., 315.), (475., 325.6), (466., 327.), (458., 316.)]
TIDE = 2560/M                                               # the quay over the water, metres
BED = 12.3                                                  # the dredged berth under the water, metres
DEEP = np.dtype([('x0', '<f4'), ('z0', '<f4'), ('x1', '<f4'), ('z1', '<f4'), ('y', '<f4'), ('low', '<f4'), ('dry', '<u4'), ('pad', '<u4')])   # city units, y up
BERTH = 447., 161., EDGE, 291.                              # u0, v0, u1, v1
CREAM, NAVY, GREY, RED = rgb(232, 224, 200), rgb(28, 44, 74), rgb(126, 132, 134), rgb(150, 44, 36)
HALL = -4., -21.4                                           # the customs hall's middle in the quay's frame
BOLLARDS = [x for x in np.arange(-136., 146., 17.) if x != 34.]            # none in the way of the gangway
CRANES = ((-106., 0), (-66., 1), (56., 2), (96., 1))


def claim(c):
    """Before the quays are paved: new land, no street on it but Dock Road's end."""
    q = Polygon(QUAY).buffer(1.2).buffer(-1.2)
    q = q.union(Polygon([(EDGE, 309.), (EDGE, 162.), (470., 162.), (470., 309.)]))
    c.wet['sea'] = c.wet['sea'].difference(q)
    c.land = c.land.union(q).buffer(.05).buffer(-.05)
    c.berth = box(EDGE-1.5, BERTH[1]-1., EDGE+1.5, 294.)    # no stairs, ladders or railings along here
    c.places.append((q.difference(unary_union([b.shape for b in c.blocks]+[g for g, *_ in c.places])).buffer(-.05), 'quay', 'Ocean Quay'))


# ---------------------------------------------------------------------------------------------------- models
def hall(k):
    """The customs hall of 1936: brick below, a cream band of glass above, a rounded end with the clock. 88 x 15.4 m."""
    fine = k.fine
    L, W, H, H2 = 88., 15.4, 5.4, 10.6
    brick, cream, frame = 'brick_stock', ('stucco', CREAM), (G, rgb(52, 84, 82))
    n = 11
    b = L/n
    for side in (0, 180):
        with k.at(0, 0, 0, side):
            z = W/2
            hs = [rect(-L/2+b*(i+.5), 0, 5.4, 4.4) for i in range(n)]
            wide = [i for i in range(n) if side == 0 and i in (2, 5, 8) or side and i == 5]
            k.wall(-L/2, 0, L/2, H, z, brick, [hs[i] for i in wide], .4, open_=True, back=True)
            for i, o in enumerate(hs):
                if i in wide:
                    k.around(o, .25, z, .1, cream, 0.)
                    k.box(o.lo[0]-2.7, .1, z+.02, o.lo[0]-.1, 4.3, z+.1, (P, rgb(52, 84, 82)))      # the door, slid aside
                else:
                    w = rect(-L/2+b*(i+.5), 1.5, 5.4, 2.6)
                    k.around(w, .16, z, .05, cream)
                    k.glaze(w, z, .0, 6, 3, frame, .06)
                k.box(-L/2+b*i-.3, 0, z, -L/2+b*i+.3, H, z+.14, brick) if i else None
            k.sweep([(-L/2, z), (L/2, z)], [(0, H-.2), (.3, H-.15), (.3, H+.25), (0, H+.3)], cream, closed=False)
            k.wall(-L/2, H+.3, L/2, H2, z, cream, (), .3)                                         # the upper floor: one long band of glass
            for i in range(n*2):
                k.glaze(rect(-L/2+L*(i+.5)/(n*2), H+1.5, L/(n*2)-.35, 2.3), z, 0, 4, 2, frame, .05)
            k.sweep([(-L/2, z), (L/2, z)], [(0, H2), (.7, H2+.05), (.7, H2+.3), (0, H2+.35), (0, H2+.8), (-.3, H2+.8)], cream, closed=False)
            k.box(-26, H2+.9, z-.55, 26, H2+2.6, z-.45, (G, NAVY)) if side == 0 else None
            if side == 0:
                k.letters('OCEAN  TERMINAL', 0, H2+1.15, z-.45, 1.2, (G, CREAM), deep=.05, neon=rgb(120, 200, 255))
                for x in (-24., -8., 8., 24.) if fine else ():
                    k.bars([(x, H2+.4, z-.6)], [(x, H2+2.5, z-.6)], .12, 'steel')
    with k.at(0, 0, 0):                                     # the balcony towards the ship, for waving
        z = W/2
        k.box(-L/2+4, H+.1, z, L/2-4, H+.3, z+2.6, cream)
        k.rail([(-L/2+4, H+.3, z+2.5), (L/2-4, H+.3, z+2.5)], 1.05, (G, rgb(236, 234, 226)), 1.6, 4, .02, .03)
        for i in range(n):
            x = -L/2+b*(i+.0)+(.0 if i else 4.3)
            k.bars([(x, 0, z+2.3)], [(x, H+.1, z+2.3)], .22, cream)
    for s in (-1, 1):                                       # rounded ends
        a = np.linspace(-math.pi/2, math.pi/2, 17 if fine else 7)
        path = np.stack([s*(L/2+W/2*np.cos(a)*.72), W/2*np.sin(a)*(-s)], 1)
        k.sheet(np.stack([np.c_[path[:, 0], 0*a, path[:, 1]], np.c_[path[:, 0], 0*a+H, path[:, 1]]], 1), brick, two=False, flip=False)
        k.sheet(np.stack([np.c_[path[:, 0], 0*a+H, path[:, 1]], np.c_[path[:, 0], 0*a+H2+.8, path[:, 1]]], 1), cream, flip=False)
        g = path*(1, 1)+np.stack([np.cos(a)*s*.04, np.sin(a)*(-s)*.04], 1)
        for y0, y1 in ((1.5, 4.1), (H+1.5, H+3.8)):
            q = slice(1, -1)
            k.sheet(np.stack([np.c_[g[q, 0], 0*a[q]+y0, g[q, 1]], np.c_[g[q, 0], 0*a[q]+y1, g[q, 1]]], 1), ('port', rgb(190, 160, 104)), flip=False)
            for i in range(1, len(a)-1):
                k.bars([(g[i, 0], y0, g[i, 1])], [(g[i, 0], y1, g[i, 1])], .08, frame)
        k.poly([(x, H2+.4, z) for x, z in path], 'felt', n=(0, 1, 0))
    k.box(-L/2, H2+.2, -W/2, L/2, H2+.4, W/2, 'felt', 'd')
    k.box(-L/2, 0, -W/2, L/2, .05, W/2, 'lino', 'd')
    k.box(-L/2, H-.1, -W/2+.3, L/2, H, W/2-.3, cream, 'u')
    for s in (-1, 1):
        with k.at(s*(L/2-.02), 0, 0, -90*s):
            k.wall(-W/2, 0, W/2, H, 0, cream, (), .2)
    # inside: passengers stood under the letter of their name and opened their trunks on a bench
    for x in np.arange(-L/2+b, L/2-1, b):
        for z in (-3.4, 3.4):
            k.bars([(x, 0, z)], [(x, H-.1, z)], .34, cream)
    for i, c in enumerate('ABCDEFGHIJKLMNOPQRSTUVWXYZ' if fine else ''):
        x = -37.5+(i//2)*6.2
        z = -5.4 if i % 2 else 0.
        k.box(x-2.4, .05, z-.4, x+2.4, .85, z+.4, ('oak', rgb(230, 224, 214)), 'd')
        k.box(x-2.5, .85, z-.5, x+2.5, .92, z+.5, (G, rgb(120, 78, 44)))
        k.box(x-.35, 3.4, z-.03, x+.35, 4.1, z+.03, (G, CREAM))
        k.bars([(x-.3, 4.1, z), (x+.3, 4.1, z)], [(x-.3, H-.1, z), (x+.3, H-.1, z)], .02, 'steel')
        k.letters(c, x, 3.5, z+.03, .5, (G, NAVY), deep=.01)
        with k.at(x, 0, z, 180):
            k.letters(c, 0, 3.5, .03, .5, (G, NAVY), deep=.01)
        k.boxes([(x-.1, H-.3, z+1.4, x+.1, H-.14, z+2.6)], ('lamp', rgb(255, 240, 214)))
    with k.at(-L/2-5.2, 0, 0):                              # the clock tower at the landward end
        k.box(-2.3, 0, -2.3, 2.3, 21., 2.3, cream, 'd', bevel=.3)
        k.sweep([(-2.3, 2.3), (2.3, 2.3), (2.3, -2.3), (-2.3, -2.3)], [(0, 20.6), (.35, 20.7), (.35, 21.1), (0, 21.2)], cream)
        for q in range(4):
            with k.at(0, 0, 0, 90*q):
                k.plate(rect(0, 3., 1., 13.), [], 2.3, 2.42, (P, rgb(52, 84, 82)), edge=True)
                k.ngon(disc(0, 18.4, 1.5, 24 if fine else 10), 2.36, (G, rgb(250, 246, 232)))
                k.around(disc(0, 18.4, 1.5, 24 if fine else 10), .14, 2.3, .14, (G, NAVY))
                for i in range(12 if fine else 0):
                    a = i*math.pi/6
                    k.bars([(1.15*math.cos(a), 18.4+1.15*math.sin(a), 2.4)], [(1.38*math.cos(a), 18.4+1.38*math.sin(a), 2.4)], .07, (G, NAVY), .02, up=(0, 0, 1))
                for a, l, w in ((math.radians(90-350), .85, .12), (math.radians(90-240), 1.2, .08)):       # twenty to twelve
                    k.bars([(0, 18.4, 2.42)], [(l*math.cos(a), 18.4+l*math.sin(a), 2.42)], w, (G, NAVY), .02, up=(0, 0, 1))
        k.tube([(0, 21.2, 0), (0, 29., 0)], [.09, .05], (G, rgb(236, 234, 226)), 8 if fine else 4)
        k.box(-1.5, 27.3, -.02, -.05, 28.3, .02, ('cloth', RED))


def gangway(k, run=12., rise=1.6, wide=1.7, word=''):
    """A covered gangway on wheels: from the quay (z = run) up to a door in the shell (z = 0, y = rise)."""
    m, white = (P, rgb(222, 224, 220)), (G, rgb(236, 234, 226))
    a, b = np.array([0, .12, 0.]), np.array([0, rise, -run])
    k.sheet([[(x, y, z) for y, z in ((.12, 0.), (rise, -run))] for x in (-wide/2, wide/2)], 'teak', flip=True, smooth=False)
    k.sheet([[(x, y-.18, z) for y, z in ((.12, 0.), (rise, -run))] for x in (-wide/2, wide/2)], m, smooth=False)
    n = max(3, int(run/1.4))
    f = np.linspace(0, 1, n+1)
    for s in (-1, 1):
        o = np.array([s*wide/2, 0, 0])
        k.bars([a+o-(0, .1, 0)], [b+o-(0, .1, 0)], .12, m, .3)
        k.bars([a+o+(0, 1.05, 0)], [b+o+(0, 1.05, 0)], .08, 'teak', .05)
        p = a+(b-a)*f[:, None]+o
        k.bars(p, p+(0, 1.05, 0), .06, white)
        if k.fine:
            k.bars(p[:-1], p[1:]+(0, 1.05, 0), .035, white)
            k.sheet([[tuple(q), tuple(q+(0, .8, 0))] for q in (a+o, b+o)], ('cloth', rgb(214, 214, 204)), two=True, smooth=False)
    c = a+(b-a)*.45
    for s in (-1, 1):                                       # its trestle
        k.bars([(s*wide*.7, .3, c[2]-.8), (s*wide*.7, .3, c[2]+.8)], [(s*wide/2, c[1]-.1, c[2]-.1), (s*wide/2, c[1]-.1, c[2]+.1)], .12, m)
        for q in (-.8, .8):
            with k.at(s*wide*.7, .28, c[2]+q, 90, 0, 90):
                k.lathe([(0, -.07), (.28, -.07), (.28, .07), (0, .07)], 12 if k.fine else 6, 'rubber')
    if word:
        k.box(-wide/2-.1, 2.3, -.1, wide/2+.1, 2.85, -.02, (G, NAVY))
        k.letters(word, 0, 2.45, -.02, .24, (G, CREAM), wide=wide-.1, deep=.01)
        k.bars([(-wide/2, .1, -.06), (wide/2, .1, -.06)], [(-wide/2, 2.4, -.06), (wide/2, 2.4, -.06)], .08, white)


WORDS = ('RESERVED SINCE 1912 FOR THE STEAMSHIP', 'TITANIC', 'DUE HERE ON HER SECOND VOYAGE. THE HARBOUR', 'BOARD HAS SEEN NO REASON TO LET THE BERTH', 'TO ANYONE ELSE. ON DAYS WHEN IT IS',
         'OCCUPIED VISITORS ARE KINDLY ASKED', 'NOT TO REMARK ON IT.')


def board(k):
    """The small board by the gangway."""
    wood, cream = ('oak', rgb(120, 96, 78)), (G, rgb(240, 234, 214))
    for x in (-1.15, 1.15):
        k.box(x-.06, 0, -.06, x+.06, 2.3, .06, wood, 'd')
    k.box(-1.09, .72, -.03, 1.09, 2.2, .03, (G, rgb(26, 40, 58)))
    k.around(rect(0, .72, 2.18, 1.48), .05, 0, .06, wood)
    k.box(-1.3, 2.3, -.16, 1.3, 2.36, .16, wood)
    if not k.fine:
        return
    k.letters('BERTH 1', 0, 1.96, .03, .15, 'gilt', deep=.003, lift=.002)
    y = 1.80
    for i, w in enumerate(WORDS):
        h = .125 if i == 1 else .058
        y -= h+(.045 if i in (1, 2) else .042)
        k.letters(w, 0, y, .03, h, cream, w=h*.14, deep=.002, wide=2.04, lift=.002)
    k.letters('KINGSMERE HARBOUR BOARD', 0, .82, .03, .05, 'gilt', deep=.002, lift=.002)


def camel(k):
    """What keeps a liner off a quay: a floating raft of baulks."""
    for i in range(4):
        k.box(-5.5, -.7+.0*i, -.62+i*.32, 5.5, -.1+.12*(i % 2), -.34+i*.32, ('wood', rgb(92, 100, 96)))
    for x in (-4.4, 0, 4.4):
        k.box(x-.16, -.75, -.66, x+.16, .1, .66, 'rust')


def luggage(k, kind=0):
    """A trolley of trunks, or mail bags in a heap."""
    r = np.random.default_rng(kind+3)
    if kind == 2:
        for i in range(16 if k.fine else 7):
            with k.at(r.uniform(-1.4, 1.4), .2+.28*(i//7), r.uniform(-.8, .8), r.uniform(0, 180)):
                k.box(-.5, -.18, -.28, .5, .22, .28, ('cloth', rgb(150, 140, 112)), bevel=.14)
        return
    k.box(-1.5, .5, -.7, 1.5, .6, .7, (G, rgb(120, 78, 44)))
    k.bars([(-1.5, .55, 0)], [(-2.5, .9, 0)], .06, 'steel')
    for x in (-1., 1.):
        for z in (-.6, .6):
            with k.at(x, .27, z, 0, 90):
                k.lathe([(0, -.05), (.27, -.05), (.27, .05), (0, .05)], 12 if k.fine else 6, 'rubber')
    y = .6
    for j in range(3):
        x = -1.4
        while x < 1.1:
            w, h = r.uniform(.6, 1.15), r.uniform(.3, .5)
            c = (rgb(96, 58, 34), rgb(60, 40, 30), rgb(120, 84, 50), rgb(40, 52, 44), rgb(130, 40, 34))[r.integers(5)]
            k.box(x, y, -.5+.06*j, min(x+w, 1.45), y+h, .5-.06*j, ('oak' if j % 2 else G, c))
            if k.fine:
                for q in (.2, .8):
                    k.box(x+w*q-.03, y-.002, -.52+.06*j, x+w*q+.03, y+h+.012, .52-.06*j, (G, rgb(170, 130, 70)))
            x += w+.05
        y += .48


def skirt(k, long, foot):
    """The quay's face below the harbour's own bed, on piles."""
    k.sheet([[(x, y, 0.) for y in (-foot, -3.8)] for x in np.linspace(-long/2, long/2, int(long/12)+1 if k.fine else 3)], ('concrete', rgb(110, 126, 116)), flip=False, smooth=False)
    x = np.arange(-long/2+2, long/2, 4. if k.fine else 12.)
    k.bars(np.stack([x, 0*x-foot, 0*x+.12], 1), np.stack([x, 0*x-2.2, 0*x+.12], 1), .5, ('weed', rgb(86, 100, 84)), .4)


def bed(k, x0, z0, x1, z1, foot):
    """The dredged berth: a flat bottom of mud with slopes up to the harbour's own, some of what falls overboard."""
    r = np.random.default_rng(2)
    n = (34, 9) if k.fine else (10, 4)
    x, z = np.linspace(x0-14, x1+14, n[0]), np.linspace(z0, z1+14, n[1])
    X, Z = np.meshgrid(x, z, indexing='ij')
    out = np.maximum(np.maximum(x0-X, X-x1), Z-z1)/14.
    y = -foot+(foot-3.9)*np.clip(out, 0, 1)**1.3+r.normal(0, .07, X.shape)*(out < .9)
    k.sheet(np.stack([X, y, Z], -1), 'mud', flip=True)
    for i in range(40 if k.fine else 0):
        with k.at(r.uniform(x0, x1), -foot+.05, r.uniform(z0+2, z1), r.uniform(0, 180), r.uniform(-20, 20), r.uniform(-20, 20)):
            if i % 3:
                k.box(-.5*r.random()-.2, -.2, -.3, .5*r.random()+.2, .25, .3, 'granite', bevel=.14)
            else:
                k.lathe([(.3, -.4), (.36, 0), (.3, .4)], 9, 'rust')


def light_mast(k):
    """Floodlights on a pole, for whoever loads by night."""
    k.tube([(0, 0, 0), (0, 15.4, 0)], [.17, .09], (P, GREY), 10 if k.fine else 5)
    k.box(-.4, 0, -.4, .4, .5, .4, 'concrete', 'd')
    k.box(-1.5, 15.2, -.06, 1.5, 15.34, .06, (P, GREY))
    for x in (-1.3, -.45, .45, 1.3):
        with k.at(x, 15.3, .1, 0, 35):
            k.box(-.3, 0, -.12, .3, .42, .12, (P, GREY))
            k.poly([(-.26, .04, .13), (.26, .04, .13), (.26, .38, .13), (-.26, .38, .13)], ('lamp', rgb(255, 236, 200)))


PROPS = {n: (model(b, n, key=n, **a), far, None) for n, (b, a, far) in {
    'camel': (camel, {}, 260), 'trunks_a': (luggage, {}, 90), 'trunks_b': (luggage, dict(kind=1), 90), 'mail_bags': (luggage, dict(kind=2), 90),
    'berth_board': (board, {}, 60), 'ocean_mast': (light_mast, {}, 400),
}.items()}
# Her fittings: one model each, set down many times.
PROPS.update({n: (model(b, n, key=n, ground=False), far, None) for n, (b, far) in {
    'ship_boat': (T.chocks, 900), 'ship_cutter': (T.cutter, 900), 'ship_crane': (T.crane, 700), 'ship_bench': (T.bench, 90), 'ship_hatch': (T.hatch, 400), 'ship_fan': (T.fan, 300),
    'ship_bitts': (T.bitts, 200), 'ship_capstan': (T.capstan, 200), 'ship_vent': (T.vent, 400), 'ship_cowl': (T.tall_vent, 600),
}.items()})
PROPS.update({n: (model(b, n, key=n, reach=1.2, **a), far, None) for n, (b, a, far, _) in I.SMALL.items()})
FITTINGS = {T.chocks: 'ship_boat', T.cutter: 'ship_cutter', T.crane: 'ship_crane', T.bench: 'ship_bench', T.hatch: 'ship_hatch', T.fan: 'ship_fan', T.bitts: 'ship_bitts',
            T.capstan: 'ship_capstan', T.vent: 'ship_vent', T.tall_vent: 'ship_cowl'}


# ---------------------------------------------------------------------------------------------------- in the plan
def place(p, Frame):
    """p: landmarks.Placer."""
    q = Frame(EDGE, AT[1], AT[2])                           # the quay: x out to sea, z towards the ship
    quay(p, q)
    p.ship_at = f = Frame(*AT, p.water)
    b = dict(floor=len(p.floors), mass=len(p.masses), lamp=len(p.out.lamps), door=len(p.doors), wall=len(p.out.walls))
    ship(p, f, q)
    standing(p, f)
    inner = len(p.out.lamps)
    for x, y, z, reach, colour, power in I.lights():
        p.lamp(*f.uv(x, z), f.y(y), reach*M, colour, power)
    p.ship = dict(floor=len(p.floors)-b['floor'], mass=sum(m.solid for m in p.masses[b['mass']:]), lamp=(b['lamp'], len(p.out.lamps)-b['lamp'], inner), door=len(p.doors)-b['door'],
                  wall=(b['wall'], len(p.out.walls)-b['wall']))


def quay(p, q):
    one = p.one
    p.big('ocean_hall', hall, _shift(q, *HALL), cell=50.)
    h = _shift(q, *HALL)
    for z0, z1 in ((7.3, 7.7), (-7.7, -7.3)):
        open_ = (2, 5, 8) if z0 > 0 else (5,)
        x = -44.
        for i in range(11):
            a = -44+8*i+1.3
            if i in open_:
                p.rect(h, x, z0, a, z1, 0, 11.2, shade=False)
                x = a+5.4
                p.door(h, a+2.7, 0, z0+.2 if z0 > 0 else z1-.2, 0 if z0 > 0 else 180, 5.4, 4.4)
        p.rect(h, x, z0, 44., z1, 0, 11.2, shade=False)
    for s in (-1, 1):
        p.solid(h, [(s*44, -7.7), (s*47.4, -6.6), (s*49.4, -3.), (s*49.4, 3.), (s*47.4, 6.6), (s*44, 7.7)], 0, 11.2, shade=False)
    p.rect(h, -44, -7.7, 44, 7.7, 0, 11., solid=False)
    booths.hall(p, h)
    booths.quay(p, q)
    p.rect(h, -51.5, -2.3, -46.9, 2.3, 0, 21.)
    p.floor(h, (-44, .05, 0), (44, .05, 0), 7.4)
    p.floor(h, (-40, 5.7, 9.), (40, 5.7, 9.), 1.3, 1, .25)
    for i in range(26):
        x, z = -37.5+(i//2)*6.2, -5.4 if i % 2 else 0.
        p.rect(h, x-2.5, z-.5, x+2.5, z+.5, 0, .92, shade=False)
    for x in (-32., -8., 16., 38.):
        p.lamp(*h.uv(x, 0), h.y(4.4), 9000, (1., .90, .72), 1.6)
    for x in np.arange(-40., 45., 20.):                     # under the balcony
        p.lamp(*h.uv(x, 9.), h.y(4.6), 7000, (1., .84, .56), 1.5)
    for i, (x, t) in enumerate(CRANES):
        one('luffing_c', q, x, -6.2, tint=(rgb(86, 108, 96), rgb(70, 104, 128), rgb(150, 110, 60))[t])
        p.rect(q, x-4, -9.6, x+4, -2.6, 0, 8., shade=False)
    for z in (-3., -9.4):
        p.rail_line(q, (-140., z), (140., z))
    for x in BOLLARDS:
        one('bollard_quay', q, x, -1.05, scale=1.25)
        p.posts.append(q.uv(x, -1.05))
    for x in np.arange(-128., 146., 32.):                   # lamps in two rows
        for z in (-11.2, -33.5) if not -56 < x < 48 else (-33.5,):
            one('lamp_quay', q, x, z)
            p.lamp(*q.uv(x, z), q.y(4.2), 11000)
    for x in (-120., -84., 72., 124.):                      # floodlights on masts, for the crane drivers
        one('ocean_mast', q, x, -34.5)
        p.lamp(*q.uv(x, -20.), q.y(15.), 24000, (1., .84, .6), 7.)
    for i, (x, z, t, n) in enumerate(((-38, -4.6, 8, 'trunks_a'), (-33.6, -4.2, -6, 'trunks_b'), (-29, -5., 20, 'trunks_a'), (38, -5, 95, 'trunks_b'), (61, -12, 0, 'mail_bags'), (64, -13.5, 40, 'mail_bags'),
                                      (12, -4.4, 4, 'trunks_a'), (17, -4.8, -9, 'trunks_b'))):
        one(n, q, x, z, turn=t)
        p.rect(q, x-1.5, z-.9, x+1.5, z+.9, 0, 1.6, shade=False)
    r = p.r
    for i in range(34):
        x, z = r.choice((-1, 1))*r.uniform(62, 128), r.uniform(-30, -13)
        one(('crate', 'barrel', 'pallet', 'crate')[i % 4], q, x, z, turn=r.uniform(0, 360), tint=(rgb(180, 140, 90), rgb(120, 96, 70), rgb(150, 120, 90))[i % 3])
    for i in range(5):
        one('bench', q, -44+i*20., -31.2, turn=180)
    one('berth_board', q, 20.5, -2.1, turn=180)
    # under water: the wall goes on down, the berth is dug out
    long = (BERTH[3]-BERTH[1])/K
    mid = Frame_at(q, EDGE, (BERTH[1]+BERTH[3])/2, p.water)
    p.big('ocean_skirt', skirt, mid, cell=70., far=260, long=round(long, 2), foot=BED, ground=False)
    w = (EDGE-BERTH[0])/K
    p.big('ocean_bed', bed, mid, cell=70., far=260, x0=-round(long/2, 2), z0=0., x1=round(long/2, 2), z1=round(w, 2), foot=BED, ground=False)


def Frame_at(q, u, v, level):
    return type(q)(u, v, q.deg, level)


def _shift(q, x, z):
    return type(q)(*q.uv(x, z), q.deg, q.level)


def ship(p, f, q):
    """Everything that sails away with her."""
    out = p.out
    first = len(out.things)
    p.big('titanic', T.body, f, cell=T.CELL, ground=False, reach=3.)
    p.big('titanic_tops', T.tops, f, cell=60., ground=False, reach=2.)
    p.big('titanic_screen', T.screen, f, cell=60., far=160, ground=False, panes=True)
    lit = len(out.things)
    p.big('titanic_glow', T.glow, f, cell=T.CELL, ground=False, reach=.2)
    dark = len(out.things)
    for build, rows in T.spots().items():
        for x, y, z, turn in rows:
            p.one(FITTINGS[build], f, x, z, y, turn)
    warps(p, f, q)
    # gangways: to the first class entrance on D deck, to the after well
    for n, s, deck, sill, run, name in (('gangway_first', 330., 'd', .12, 9.5, '1ST CLASS'), ('gangway_after', 742., 'c', .12, 15.5, '3RD CLASS')):
        rise = float(T.Y(deck, s))+sill-TIDE
        side = -float(T.half(s, T.Y(deck, s)+1))+.25
        g = type(f)(*f.uv(float(T.X(s)), side-run), f.deg+180., 0.)              # its foot stands on the quay
        p.register(n, model(gangway, n, key=n, run=run, rise=rise, word=name), 260)
        p.one(n, g)
        p.floor(g, (0, .12, 0), (0, rise, -run), .85, 1, .3)
        p.floor(g, (0, rise, -run), (0, rise, -run-.7), .85, 1, .3)
    for x in (-52., -18., 18., 52., 80.):
        p.one('camel', type(f)(*q.uv(x, .78), q.deg, p.water))
    inside(p, f)
    for t in out.things[first:]:
        t['flags'] = int(t['flags']) | SHIP
    for t in out.things[lit:dark]:
        t['flags'] = int(t['flags']) | LIT
    lamps(p, f)
    # the tugs that wait on her
    p.boat('tug', 435., 190., -160., 0)
    p.boat('tug', 448.8, 283.5, -72., 1)


def lamps(p, f):
    """Where her light falls: under the promenade decks, on the boat deck, out of her windows on to the quay and the water."""
    warm = (1., .80, .50)
    for i, (x, y, z, where) in enumerate(T.deck_lamps()):
        if where == 'a' and i % 4 > 1 or where == 'boat' and i % 4 > 1:
            continue
        p.lamp(*f.uv(x, z), f.y(y), 5200 if where != 'c' else 8000, warm, 1.1)
    p.lamp(*f.uv(-147., 0), f.y(8.5), 9500, warm, -.22)     # her name on the counter
    p.lamp(*f.uv(75.6, 0), f.y(21.3), 2600, warm, .5)        # the wheelhouse keeps one small light
    for x in np.arange(-105., 116., 26.):
        for z in (-15.5, 17.):
            p.lamp(*f.uv(x, z), f.y(9.5), 9000, warm, -.10)


def inside(p, f):
    """Her rooms, each a thing of its own that is drawn from near by only."""
    for n, (build, a, far, dim) in I.DRAWN.items():
        p.register(n, model(build, n, key=n, ground=False, reach=1.2, **a), far)
        p.one(n, f, flags=INSIDE | dim << 9)
    for n, x, y, z, turn in I.furniture():
        p.one(n, f, x, z, y, turn, flags=INSIDE | I.SMALL[n][3] << 9)
    for x, y, z, turn, wide, high in ((33.9, I.F['d'], -13.9, 180, 1.8, 2.05), (37.95, I.F['boat'], -5.6, 180, 1., 2.05), (37.95, I.F['boat'], 5.6, 0, 1., 2.05), (41.9, I.F['a'], -9.5, 180, 1.4, 2.15),
                                      (41.9, I.F['a'], 9.5, 0, 1.4, 2.15), (58.15, 18.86, -5.4, 180, .9, 2.), (38.7, I.F["e"], -6.2, 180, .95, 1.95)):
        p.door(f, x, y, z, turn, wide, high)


def cut(whole, holes):
    """What is left of the stretch (a, b) when the holes are taken out."""
    out, at = [], whole[0]
    for a, b in sorted(holes):
        if a > at+.08:
            out.append((at, min(a, whole[1])))
        at = max(at, b)
    if at < whole[1]-.08:
        out.append((at, whole[1]))
    return [q for q in out if q[1]-q[0] > .08]


def standing(p, f):
    """What one stands on aboard and what stops one: strips for PLAT, blocks for PRSM, rails for WALL. Hollow where a room is."""
    X, Y, half = T.X, T.Y, T.half
    D = T.DECK
    hollow = I.hollow()

    def block(ring, y0, y1):
        p.solid(f, ring, y0, y1, shade=False, floating=True)
    # the hull, deck by deck and frame by frame
    ends = np.unique(np.r_[0, 6, 14, 26, 42, 62, 90, T.FORE, 150, T.WELL, np.arange(200, 660, 30), T.WALK, 696, T.AFT, 750, T.POOP, 800, 822, 838, 850, 862, 872, 879, T.LONG,
                           [(T.STEM-x)/T.FT for h in hollow for x in (h[0], h[2])]])
    ends = ends[np.r_[True, np.diff(ends) > .3]]
    levels = [-T.DRAUGHT, I.F['tank'], -5., -1.8, 1.3, I.F['e'], I.F['d'], D['c'], I.F['c'], I.F['b'], I.F['a']]
    for s0, s1 in zip(ends[:-1], ends[1:]):
        m = (s0+s1)/2
        x0, x1 = float(X(s1)), float(X(s0))
        lift = float(min(T.sheer(s0), T.sheer(s1)))
        roof = D['b'] if m < T.FORE or m > T.POOP or T.WALK < m < T.AFT or T.WELL < m < T.HOUSE else D['c'] if m < T.WELL or m > T.AFT else I.F['a']-.02 if 250 < m < 325 else D['a']
        low = float(T.keel(m))
        for y0, y1 in zip(levels[:-1], levels[1:]):
            y0, y1 = max(y0, low), min(y1, roof)+(lift if y1 >= roof and roof != I.F['a']-.02 else 0.)
            if y1-y0 < .05:
                continue
            c = (y0+y1)/2
            w0, w1 = (max(float(half(s, c)), .03) for s in (s1, s0))
            w = (w0+w1)/2
            holes = [(h[1], h[3]) for h in hollow if h[0]-.01 <= (x0+x1)/2 <= h[2]+.01 and h[4]-.05 <= c <= h[5]+.05]
            for a, b in cut((-w, w), holes):
                za = (-w0, -w1) if a == -w else (a, a)
                zb = (w0, w1) if b == w else (b, b)
                block([(x0, za[0]), (x1, za[1]), (x1, zb[1]), (x0, zb[0])], y0, y1)

    def house(s0, s1, w, y0, y1):
        """A deckhouse, open where rooms and doorways are."""
        x0, x1 = float(X(s1)), float(X(s0))
        c = (y0+y1)/2
        xs = np.unique(np.r_[x0, x1, [x for h in hollow for x in (h[0], h[2]) if x0 < x < x1 and h[4] < c < h[5]]])
        for a, b in zip(xs[:-1], xs[1:]):
            holes = [(h[1], h[3]) for h in hollow if h[0]-.01 <= (a+b)/2 <= h[2]+.01 and h[4] < y0+1.2 < h[5]]
            for z0, z1 in cut((-w, w), holes):
                p.rect(f, a, z0, b, z1, y0, y1, shade=False, floating=True)
    a, boat = D['a'], D['boat']
    house(196., 687., 9.5, a, boat-.1)
    for s0, s1, w, h in ((199., 268., 5.4, 2.55), (276., 320., 5.6, 2.55), (320., 356., 5.6, 2.55), (430., 474., 5., 2.55), (484., 512., 5.4, 2.55), (546., 580., 4.6, 2.55), (644., 676., 5.2, 2.55),
                         (362., 422., 6.4, .95), (584., 632., 6.2, .95), (516., 540., 4.2, 1.4)):
        y = float(min(Y('boat', s0), Y('boat', s1)))-.05
        if h == .95:
            p.rect(f, float(X(s1)), -w, float(X(s0)), w, 19.2, y+h, shade=False, floating=True)
            for z in (-w, w):
                p.rect(f, float(X(s1)), z-.1, float(X(s0)), z+.1, boat, y+h, shade=False, floating=True)
        else:
            house(s0, s1, w, y, y+h)
    p.rect(f, float(X(698.)), -8.8, float(X(664.)), 8.8, float(Y('b', 690.)), a, shade=False, floating=True)
    for i, s in enumerate(T.FUNNELS):                       # funnels, masts, hatches, cranes and the rest
        x, y = float(X(s)), float(Y('boat', s))+2.5
        for j in range(4):
            q = np.arange(8)*math.pi/4
            c = x-(4.7*j+2.3)*T.RAKE
            block(list(zip(c+3.75*np.cos(q), 2.95*np.sin(q))), y+4.7*j, y+4.7*(j+1))
    for s, d in ((116., 'b'), (702., 'a')):
        x, y = float(X(s)), float(Y(d, s))
        p.rect(f, x-.8, -.4, x+.45, .4, y, y+8., shade=False, floating=True)
    sizes = {T.chocks: (4.6, 1.5, 0, 2.1), T.cutter: (3.9, 1.2, .5, 1.9), T.crane: (1.1, 1.1, 0, 3.1), T.hatch: (2.1, 2.7, 0, 1.), T.fan: (.85, .85, 0, 2.), T.bitts: (1., .36, 0, 1.),
             T.capstan: (.85, .85, 0, 1.4), T.tall_vent: (.55, .55, 0, 3.4), T.bench: (.92, .3, 0, .5)}
    for build, rows in T.spots().items():
        for x, y, z, turn in rows if build in sizes else ():
            l, b, y0, y1 = sizes[build]
            z += (1.95 if turn == 0 else -1.95) if build is T.cutter else 0
            q = math.radians(turn)
            block([(x+u*math.cos(q)+v*math.sin(q), z-u*math.sin(q)+v*math.cos(q)) for u, v in ((-l, -b), (l, -b), (l, b), (-l, b))], y+y0, y+y1)
    for x0, z0, x1, z1, y0, y1 in I.inner_solids():
        p.rect(f, x0, z0, x1, z1, y0, y1, shade=False, floating=True)
    b = T.bridge_plan()                                     # the bridge: its front, the wings' bulwarks, the wheelhouse
    y, x = b['y'], float(X(186.5))
    for x0, z0, x1, z1, h in ((x-.08, -b['wing'], x+.3, b['wing'], 1.15), (b['back'], -2.34, b['back']+2.3, -2.26, 2.6), (b['back'], 2.26, b['back']+2.3, 2.34, 2.6), (b['back']-.05, -2.3, b['back']+.05, 2.3, 2.6),
                              (b['back']+1.8, -2.3, b['back']+1.95, -.75, 2.6), (b['back']+1.8, .75, b['back']+1.95, 2.3, 2.6)):
        p.rect(f, x0, z0, x1, z1, y, y+h, shade=False, floating=True)
    p.floor(f, (b['back']-.2, y+2.72, 0), (x+.3, y+2.72, 0), b['w']+.5, 1, .2)
    # decks in the open
    for deck, s0, s1, inn in (('b', 0., T.FORE, 0), ('c', T.FORE, T.WELL, 0), ('c', T.AFT, T.POOP, 0), ('b', T.POOP, T.LONG, 0), ('b', T.WELL, 192., 0), ('b', T.WALK, T.AFT, 0), ('a', T.HOUSE-4, 196., 0),
                              ('a', 196., 687., 9.4), ('a', 687., 700., 0), ('boat', T.HOUSE-7, 199., 0), ('boat', 199., 268., 5.35), ('boat', 268., 276., 0), ('boat', 276., 320., 5.55), ('boat', 320., 688., 0)):
        q = np.linspace(s0, s1, 400)                        # a new strip whenever she has grown or shrunk by a foot
        wide = np.r_[0, np.cumsum(np.maximum(np.abs(np.diff(half(q, D['b'])))/.3, np.diff(q)/34.))]
        q = np.interp(np.linspace(0, wide[-1], int(math.ceil(wide[-1]))+1), wide, q)
        for a, b in zip(q[:-1], q[1:]):
            ya, yb = float(Y(deck, a))+.06, float(Y(deck, b))+.06
            w = min(float(half(a, D['b'])), float(half(b, D['b'])))
            if w < .4:
                continue
            for z, h in ((0., w),) if not inn else ((-(inn+w)/2, (w-inn)/2), ((inn+w)/2, (w-inn)/2)):
                p.floor(f, (float(X(a)), ya, z), (float(X(b)), yb, z), h, 1, .3)
    for s, d, z, y0, y1 in T.ways():
        x = float(X(s))
        p.floor(f, (x+d*3.4, y0, z), (x+d*.1, y1, z), .5, 1, .3)
    for a, b, h, thick in I.floors():
        p.floor(f, a, b, h, 1, thick)
    x, y = float(X(806.)), float(Y('b', 806.))+2.72         # docking bridge, compass platform
    p.floor(f, (x, y, -10.), (x, y, 10.), 1., 1, .25)
    p.floor(f, (x+4.2, y-2.7, 3.4), (x+1., y, 3.4), .4, 1, .3)
    x, y = float(X(393.)), float(Y('boat', 393.))+3.65
    p.floor(f, (x-1.7, y, 0), (x+1.7, y, 0), 1.5, 1, .25)
    p.floor(f, (x-5., y-2.7, 0), (x-1.7, y, 0), .35, 1, .3)
    # rails and bulwarks
    line = []
    for deck, s0, s1, h in (('b', 2., T.FORE, 1.1), ('c', T.FORE, T.WELL, 1.25), ('c', T.AFT, T.POOP, 1.25), ('b', T.POOP, T.LONG-1, 1.06), ('b', T.WALK, T.AFT, 1.06), ('a', T.HOUSE, T.SCREEN, 2.7),
                            ('a', T.SCREEN, 700., 1.1), ('boat', T.HOUSE-6, 688., .3)):
        q = np.linspace(s0, s1, max(2, int((s1-s0)/22)+1))
        for z in (-1, 1):
            for a, b in zip(q[:-1], q[1:]):
                if deck == 'c' and z < 0 and a < 742. < b:  # the third class gangway comes in here
                    continue
                y = min(float(Y(deck, a)), float(Y(deck, b)))
                line.append(((float(X(a)), z*(float(half(a, D['b']))-.08)), (float(X(b)), z*(float(half(b, D['b']))-.08)), y, y+h))
    w = {s: float(half(s, D['b'])) for s in (T.HOUSE, T.WELL, T.FORE, T.POOP, T.AFT, 700., 688.)}
    for s, deck, h, open_ in ((T.HOUSE, 'a', 2.7, ()), (T.WELL, 'b', 1.06, (8.6,)), (T.FORE, 'b', 1.06, (7.6,)), (T.POOP, 'b', 1.06, (7.6,)), (T.AFT, 'b', 1.06, (8.6,)), (700., 'a', 1.06, (5.4,)), (688., 'boat', 1.06, (5.4,))):
        x, y = float(X(s))+(.5 if s in (T.HOUSE, T.WELL) else 0), float(Y(deck, s))
        for a, b in cut((-w[s], w[s]), [(z*o-.55, z*o+.55) for o in open_ for z in (-1, 1)]):
            line.append(((x, a), (x, b), y, y+h))
    for a, b, y0, y1 in line:
        p.out.walls += bodies.along([f.uv(*a), f.uv(*b)], 0, .05*M/S, f.y(y0), f.y(y1), 'steel')
    x0, _, x1, _, y0, _ = I.ROOMS['stokehold']              # under the sea and dry: src and level.py ask
    u0, v0 = f.uv(x1, I.ROOMS['stokehold'][3])
    u1, v1 = f.uv(x0, I.ROOMS['stokehold'][1])
    p.holds = [(math.ceil(u0-.05)*S, math.ceil(v0-.05)*S, math.floor(u1+.05)*S, math.floor(v1+.05)*S, f.y(y0), f.y(-T.DRAUGHT-.05), 1, 0)]


def warps(p, f, q):
    """Hawsers as thick as an arm from her bitts to the quay's bollards."""
    b = [(x, q.y(.55), -1.05) for x in BOLLARDS]
    lines = []
    for s, z, deck, to in ((9., -1.0, 'b', 132.), (9., -1.0, 'b', 149.), (22., -3.4, 'b', 115.), (76., -8.2, 'b', 64.), (112., -10.2, 'b', 81.),
                           (786., -9.5, 'b', -87.), (842., -6., 'b', -119.), (868., -3.2, 'b', -136.), (876., -1.6, 'b', -136.)):
        at = min(b, key=lambda c: abs(c[0]-to))
        x, z1 = f.back(*q.uv(at[0], at[2]))
        lines.append(((float(T.X(s)), float(T.Y(deck, s))+.35, z), (x, (at[1]-f.level)/M, z1)))

    def build(k):
        for a, c in lines:
            a, c = np.array(a), np.array(c)
            t = np.linspace(0, 1, 17 if k.fine else 5)[:, None]
            sag = .045*np.linalg.norm(c-a)+.1
            for d in (0, .28) if k.fine else (0,):
                k.tube(a+(c-a)*t-np.array([0, sag+d*.4, d*.6])*4*t*(1-t)+(d, 0, 0), .055, ('cloth', rgb(196, 182, 146)), 6 if k.fine else 3, cap=False)
    build.__module__ = 'ocean'
    n = 'titanic_warps'
    p.register(n, model(build, n, key=repr(lines), ground=False, reach=1.), 700)
    p.one(n, f)


def sections(p):
    """SHIP: how many of the last rows of PLAT, PRSM and DOOR are hers; first and count of hers in LAMP and the first of those
    under her decks; first and count in WALL; the flags of her things. DEEP: beds and dry holds."""
    b = p.ship
    rows = [(BERTH[0]*S, BERTH[1]*S, math.ceil(BERTH[2])*S, BERTH[3]*S, p.water-BED*M, p.water-BED*M, 0, 0)]+p.holds
    return [(b'SHIP', np.array([[b['floor'], b['mass'], b['door'], *b['lamp'], *b['wall'], SHIP, LIT]], '<u4')), (b'DEEP', np.array(rows, DEEP))]
