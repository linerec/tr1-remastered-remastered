"""Models of Victory Video (places_trade.py): boxes on shelves, sets, a machine for corn, a red car that rewinds."""
import math
from random import Random

import numpy as np

import paint_trade_video as paint
from kit import rgb
from room_kit import ALWAYS, LIT, SHINY
from room_things import BLACK, STEEL, TAU, THINGS, thing
from things_c import glow
from things_card import shut_card

G = 'gloss'
CASE = (G, rgb(20, 20, 24), SHINY)
BW, BH, BD = .108, .194, .027                                 # a box
STEP = .1175                                                  # from box to box on a shelf
LONG = 8                                                      # boxes on a length of shelf


def slab(k, pts, x0, x1, m, faces='lr'):
    """An outline of (z, y) drawn out from x0 to x1, every face outwards. faces: which ends are closed."""
    p = np.asarray(pts, float)
    if (p[:, 0]*np.roll(p[:, 1], -1)-np.roll(p[:, 0], -1)*p[:, 1]).sum() < 0:
        p = p[::-1]
    for (za, ya), (zb, yb) in zip(p, np.roll(p, -1, 0)):
        k.poly([(x0, ya, za), (x1, ya, za), (x1, yb, zb), (x0, yb, zb)], m)
    if 'r' in faces:
        k.poly([(x1, y, z) for z, y in p[::-1]], m)
    if 'l' in faces:
        k.poly([(x0, y, z) for z, y in p], m)


def pool(k, at, aim, power, c, o, u, v, n=(10, 10), wide=0.):
    """What one lamp left on does to a face, laid a hair above it: o a corner, u and v its sides (u x v comes towards one), c its colour.
    at: the lamp; aim: where it looks, or None; wide: how much of it goes sideways. Only for models that stand in the dark."""
    o, u, v, at = (np.asarray(q, float) for q in (o, u, v, at))
    nn = np.cross(u, v)
    nn /= np.linalg.norm(nn)
    a, b = np.meshgrid(np.linspace(0, 1, n[0]+1), np.linspace(0, 1, n[1]+1), indexing='ij')
    g = o+a[..., None]*u+b[..., None]*v+nn*.002
    l = at-g
    d = np.linalg.norm(l, axis=2)
    e = power*np.maximum(0, (l@nn)/d)/(d*d+.01)
    if aim is not None:
        f = np.asarray(aim, float)/np.linalg.norm(aim)
        e *= np.clip(wide+(1-wide)*np.maximum(0, -(l@f)/d), 0, 1)
    rim = np.minimum(np.minimum(a, 1-a), np.minimum(b, 1-b))*5
    e *= np.clip(rim, 0, 1)**1.5
    k.sheet(g, ('stucco', c, ALWAYS), smooth=False, weld=True, ao=np.clip(e/8, 0, 1))


def always(k, name, x0, y0, x1, y1, z, ao):
    """A picture that shines day and night."""
    q = np.array([(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], float)
    k._put(q, np.tile((0, 0, 1.), (4, 1)), ('@'+name, None, ALWAYS), ao, np.array([(0, 1), (1, 1), (1, 0), (0, 0)], float), [(0, 1, 2), (0, 2, 3)])


def named(name, f, near=False):
    f.__name__ = name
    thing(f, near=near)


def box(k, key, x=0., y=0., z=0., turn=0., tilt=0.):
    """A box with its face to +z, standing on y; the back of its foot at z."""
    with k.at(x, y, z, turn=turn, tilt=tilt):
        w = BW/2
        k.picture('vv_'+key, -w, 0, w, BH, BD, flags=SHINY)
        k.quads([[(-w, 0, 0), (-w, 0, BD), (-w, BH, BD), (-w, BH, 0)], [(w, 0, BD), (w, 0, 0), (w, BH, 0), (w, BH, BD)], [(-w, BH, BD), (w, BH, BD), (w, BH, 0), (-w, BH, 0)]], CASE)


def _strips():
    """Lengths of shelf, eight faces wide, by kind of film. Two of each kind, so that no two shelves above each other are the same."""
    r = Random(8)
    by = {g: [n for n in paint.STOCK if paint.FILMS[n]['genre'] == g] for g in paint.GENRES}
    more = {'NEW': ['red', 'red', 'nuns', 'red', 'pudding2', 'y1998', 'red', 'cardigan'], 'WORLD': by['WORLD'], 'FACTS': by['FACTS']}
    for g in paint.GENRES:
        for i in range(3):
            pool = list(more.get(g, by[g]))
            row = []
            while len(row) < LONG:
                r.shuffle(pool)
                row += [q for q in pool if not row or q != row[-1]]
            row = row[:LONG]
            gap = {r.randrange(LONG)} if i else set()         # what is out tonight

            def make(k, row=row, gap=gap, i=i):
                q = Random(i*7+len(row[0]))
                for j, n in enumerate(row):
                    x = (j-(LONG-1)/2)*STEP
                    if j in gap:                              # the shelf remembers it: a paddle that says OUT
                        k.box(x-.03, 0, .010, x+.03, .10, .013, (G, rgb(236, 60, 60)), 'bd')
                        continue
                    box(k, n, x+q.uniform(-.003, .003), 0, q.uniform(0, .006), q.uniform(-2.5, 2.5))
            named(f'vv_r_{g}{i}', make)


_strips()


@thing
def vv_same(k):
    """Four of the same: the end of an island."""
    for j in range(4):
        box(k, 'red', (j-1.5)*STEP)


def _singles():
    for n in ('red', 'nuns', 'pudding', 'limpets', 'cardigan', 'vicars', 'drill', 'tide', 'moonbase', 'y1998', 'beryl', 'umbrella3'):
        def make(k, n=n):
            box(k, n)
            k.rect(-BW/2, 0, BW/2, BH, 0, CASE)               # its back is seen when she turns it
            k.quads([[(BW/2, 0, -.0004), (-BW/2, 0, -.0004), (-BW/2, BH, -.0004), (BW/2, BH, -.0004)]], (G, rgb(40, 38, 48)))
            k.quads([[(BW/2-.012, .03, -.0026), (-BW/2+.012, .03, -.0026), (-BW/2+.012, BH-.02, -.0026), (BW/2-.012, BH-.02, -.0026)]], (G, rgb(214, 210, 200)))
        named(f'vv_b_{n}', make)


_singles()


@thing
def vv_cases(k):
    """Thirty-two library cases, numbers on their backs: what is really in stock stands behind the counter."""
    k.picture('vv_spines', -.48, 0, .48, .20, .125)
    k.quads([[(-.48, .20, .125), (.48, .20, .125), (.48, .20, 0), (-.48, .20, 0)]], CASE)
    for s in (-1, 1):
        k.quads([[(s*.48, 0, 0 if s < 0 else .125), (s*.48, 0, .125 if s < 0 else 0), (s*.48, .20, .125 if s < 0 else 0), (s*.48, .20, 0 if s < 0 else .125)]], CASE)


@thing
def vv_tape(k):
    """A cassette on its back: two windows, a label written by hand. Its spine to +z."""
    k.box(-.094, 0, -.0515, .094, .025, .0515, CASE, 'd', bevel=.0025)
    for x in (-.046, .046):
        k.lathe([(.022, .0270), (0, .0270)], 14, (G, rgb(60, 60, 66), SHINY), (x, 0, -.012), cap=False)
        k.lathe([(.010, .0290), (.009, .0282), (0, .0282)], 10, (G, rgb(230, 228, 220)), (x, 0, -.012), cap=False)
    k.lying('vv_label', -.052, .016, .052, .048, .0290)
    k.rect(-.075, .005, .075, .020, .0537, (G, rgb(238, 236, 226)))


def tube_set(k, w, h, deep, m):
    """A television of the time: the case, the frame of the glass, a back that grows small. Its glass is .8 of the case; middle at h/2."""
    a, b = w*.425, h*.40
    y0 = h*.555
    k.box(-w/2, .012, -deep*.45, w/2, h, 0, m, 'f', bevel=.012)
    k.box(-w*.36, .05, -deep, w*.36, h*.86, -deep*.45, m, 'f', bevel=.03)
    q = [(-w/2, .012), (w/2, .012), (w/2, h), (-w/2, h)]
    from kit import Hole
    k.plate(q, [Hole([(-a, y0-b), (a, y0-b), (a, y0+b), (-a, y0+b)])], -.018, .0, m)
    n = 8                                                     # the glass bulges
    x, y = np.meshgrid(np.linspace(-a, a, n+1), np.linspace(y0-b, y0+b, n+1), indexing='ij')
    z = -.016+.014*(1-(x/a)**2)*(1-((y-y0)/b)**2)
    k.sheet(np.stack([x, y, z], -1), (G, rgb(26, 30, 32), SHINY))
    for s in (-1, 1):
        k.box(s*w*.40-.018, 0, -deep*.35, s*w*.40+.018, .014, -.05, BLACK)
    for i in range(4):
        k.box(w*.16+i*.032, .028, 0, w*.16+i*.032+.018, .038, .004, (G, rgb(90, 90, 96)), 'b')
    k.box(-w*.40, .028, 0, -w*.40+.008, .036, .003, (G, rgb(255, 40, 30), LIT), 'b', ao=.5)


@thing
def vv_tv(k):
    """Twenty-one inches, black: Kelvin's own."""
    tube_set(k, .56, .47, .44, (G, rgb(28, 28, 32)))


@thing
def vv_tv_small(k):
    """Fourteen inches on a bracket."""
    tube_set(k, .38, .33, .34, (G, rgb(196, 194, 186)))


@thing
def vv_vcr(k):
    """The recorder: it has said twelve o'clock since the day it came."""
    k.box(-.20, .008, -.30, .20, .095, 0, (G, rgb(26, 26, 30), SHINY), 'f', bevel=.004)
    k.picture('vv_keys', -.20, .008, .20, .095, .0002)
    for x in (-.16, .16):
        k.box(x-.015, 0, -.26, x+.015, .008, -.03, BLACK)


@thing
def vv_rewind(k):
    """A sports car the length of a hand and a half, red: it swallows a cassette and gives it back at its beginning."""
    red = (G, rgb(206, 20, 26), SHINY)
    side = [(-.15, .018), (.155, .018), (.16, .036), (.13, .046), (.05, .054), (.018, .078), (-.055, .080), (-.10, .060), (-.152, .056)]
    slab(k, side, -.066, .066, red)
    slab(k, [(-.056, .060), (.036, .060), (.016, .0765), (-.050, .0785)], -.0682, .0682, (G, rgb(16, 18, 24), SHINY))
    k.quads([[(-.052, .0580, .0485), (.052, .0580, .0485), (.046, .0792, .0200), (-.046, .0792, .0200)]], (G, rgb(20, 22, 30), SHINY))
    for x in (-.060, .060):
        for z in (-.095, .100):
            with k.at(x, .022, z, roll=90):
                k.lathe([(.022, -.010), (.022, .010), (.012, .011), (0, .011)] if x < 0 else [(0, -.011), (.012, -.011), (.022, -.010), (.022, .010)], 14, (G, rgb(18, 18, 20)))
    for x in (-.045, .045):
        k.box(x-.014, .036, .150, x+.014, .044, .1605, (G, rgb(255, 230, 150), LIT), 'b', ao=.35)
        k.box(x-.016, .040, -.1535, x+.016, .050, -.150, (G, rgb(255, 40, 20)), 'f')


@thing
def vv_corn(k):
    """The machine for popcorn: a red roof, a lit case, yesterday's in the corner of it."""
    red, gold = (G, rgb(196, 26, 34), SHINY), 'gilt'
    k.box(-.24, 0, -.19, .24, .10, .19, red, bevel=.008)
    k.picture('vv_corn', -.075, .012, .075, .090, .1925)
    for x in (-.225, .225):
        for z in (-.175, .175):
            k.box(x-.010, .10, z-.010, x+.010, .52, z+.010, gold, 'ud')
    k.box(-.25, .52, -.20, .25, .56, .20, red, bevel=.008)
    slab(k, [(-.20, .56), (.20, .56), (.12, .66), (-.12, .66)], -.25, .25, red)
    glow(k, 'vv_corn', -.10, .565, .10, .645, .19, .12)
    k.quads([[(-.22, .11, .18), (.22, .11, .18), (.22, .51, .18), (-.22, .51, .18)], [(.225, .11, .17), (.225, .11, -.17), (.225, .51, -.17), (.225, .51, .17)], [(-.225, .11, -.17), (-.225, .11, .17), (-.225, .51, .17), (-.225, .51, -.17)]], 'glass')
    k.rect(-.22, .10, .22, .52, -.176, (G, rgb(236, 226, 200)))
    k.lathe([(.075, .36), (.085, .37), (.085, .45), (.075, .46), (0, .46)], 14, STEEL, (0, 0, -.03))
    k.tube([(0, .46, -.03), (0, .52, -.03)], .008, STEEL, 6)
    k.lathe([(.0, .505), (.03, .507), (.034, .515), (.02, .519)][::-1], 10, ('stucco', rgb(255, 214, 140), LIT), (.12, 0, .05), ao=.8, cap=False)
    r = Random(6)
    g = np.array([[(-.215+.43*i/12, .115+.16*math.exp(-((i-4.5)/4.)**2)*(1-.4*j/8)+.014*r.random(), .17-.34*j/8) for j in range(9)] for i in range(13)])
    k.sheet(g, ('stucco', rgb(250, 232, 170)), smooth=False)
    for i in range(110):
        x, z = r.uniform(-.21, .21), r.uniform(-.16, .165)
        u = (x+.215)/.43*12
        y = .118+.16*math.exp(-((u-4.5)/4.)**2)*(1-.4*(.17-z)/.34)+.008
        with k.at(x, y, z, r.random()*90, r.random()*60):
            s = r.uniform(.007, .012)
            k.box(-s, -s, -s, s, s, s, ('stucco', r.choice((rgb(255, 246, 216), rgb(250, 226, 150), rgb(255, 250, 232)))))


@thing
def vv_monitor(k):
    """The computer: beige, bought from a school."""
    beige = (G, rgb(206, 198, 176))
    k.box(-.17, 0, -.16, .17, .03, .16, beige, bevel=.006)
    k.box(-.06, .03, -.06, .06, .05, .06, beige)
    k.box(-.16, .05, -.14, .16, .31, .10, beige, 'f', bevel=.010)
    from kit import Hole
    k.plate([(-.16, .05), (.16, .05), (.16, .31), (-.16, .31)], [Hole([(-.125, .085), (.125, .085), (.125, .28), (-.125, .28)])], .080, .101, beige, edge=True)
    glow(k, 'vv_till', -.125, .085, .125, .28, .088, .16)
    k.box(-.20, 0, .19, .20, .022, .34, beige, bevel=.004)
    k.boxes([(-.185+.026*i, .022, .205+.026*j, -.185+.026*i+.021, .030, .205+.026*j+.020) for i in range(14) for j in range(5) if not (j == 4 and i in (0, 1, 2, 10, 11, 12, 13))], (G, rgb(226, 220, 202)), 'd')


CUT = [(.44, .010), (.58, .000), (.62, .060), (.76, .085), (.84, .165), (.95, .150), (.97, .245), (.86, .250), (.86, .352), (.80, .372), (.92, .410), (1., .520), (.985, .615), (.86, .63), (.84, .70), (.83, 1.), (.17, 1.),
       (.17, .70), (.06, .62), (0, .535), (.06, .425), (.20, .372), (.09, .350), (.10, .260), (.14, .100), (.26, .070), (.42, .058)]


@thing
def vv_standee(k):
    """The Sergeant in cardboard, a hand taller than a child, and the strut that holds him up."""
    w, h = .66, 1.44
    p = np.array(CUT)
    q = np.c_[(p[:, 0]-.5)*w, (1-p[:, 1])*h][::-1]
    with k.at(0, 0, 0, tilt=-6):
        k.poly(np.c_[q, np.zeros(len(q))], ('@vv_stand', None, 0), uv=np.stack([.5+q[:, 0]/w, 1-q[:, 1]/h], 1))
        k.poly(np.c_[q, np.full(len(q), -.006)][::-1], ('stucco', rgb(176, 140, 96)))
        e = np.roll(q, -1, 0)
        k.quads(np.stack([np.c_[q, np.zeros(len(q))], np.c_[q, np.full(len(q), -.006)], np.c_[e, np.full(len(q), -.006)], np.c_[e, np.zeros(len(q))]], 1), ('stucco', rgb(196, 160, 116)))
    k.quads([[(-.06, 0, -.34), (.06, 0, -.34), (.05, .80, -.09), (-.05, .80, -.09)]], ('stucco', rgb(176, 140, 96)), two=True)


@thing
def vv_ask(k):
    """The sign that goes up on the twenty-first of June."""
    glow(k, 'vv_s_ASK', -.45, 0, .45, .155, 0, .125)


@thing
def vv_beanbag(k):
    k.lathe([(.05, .0), (.30, .02), (.37, .12), (.34, .24), (.22, .36), (.10, .42), (0, .43)], 18, ('cloth', rgb(230, 90, 30)), cap=False)


@thing
def vv_troffer(k):
    """Four short tubes behind a grid of plastic, in the ceiling; one of them has gone pink."""
    k.box(-.60, -.012, -.30, .60, 0, .30, (G, rgb(238, 238, 234)), 'u')
    with k.at(0, -.0125, 0, tilt=90):
        for i in range(4):
            y = -.215+i*.143
            k.rect(-.56, y-.055, .56, y+.055, .0022, ('stucco', rgb(255, 214, 226) if i == 3 else rgb(236, 248, 242), LIT), .42)
        for i in range(17):
            k.rect(-.57+i*.07125-.003, -.28, -.57+i*.07125+.003, .28, .0044, (G, rgb(214, 214, 210)))
        for i in range(5):
            k.rect(-.57, -.285+i*.1425-.003, .57, -.285+i*.1425+.003, .0066, (G, rgb(214, 214, 210)))


assert TAU and THINGS


@thing
def vv_night(k):
    """The set over the counter, which nobody has ever turned off. The origin: the floor, by the wall, where the counter ends."""
    c, s = math.cos(math.radians(-38)), math.sin(math.radians(-38))
    with k.at(-.92, 2.02, .02, turn=-38, tilt=8):
        always(k, 'vv_big_limpets', -.38*.42, .33*.555-.33*.395, .38*.42, .33*.555+.33*.395, .0030, .16)
    at, aim, cold = (-.92+s*.12, 2.20, .02+c*.12), (s, -.25, c), rgb(150, 220, 226)
    pool(k, at, aim, .55, rgb(200, 236, 238), (-1.67, 1.041, 3.44), (.65, 0, 0), (0, 0, -3.48), (8, 24), .15)      # the counter
    pool(k, at, aim, .9, rgb(120, 110, 190), (0, 1.80, 3.9), (0, 0, -3.6), (0, 1.10, 0), (18, 8), .30)               # violet, by this light
    pool(k, at, aim, .9, cold, (-3.6, .002, 4.2), (1.9, 0, 0), (0, 0, -4.2), (10, 16), .15)
    pool(k, at, aim, .5, rgb(210, 224, 224), (-3.3, 2.945, -.6), (3.3, 0, 0), (0, 0, 3.0), (12, 12), .35)


shut_card('vv', 'vv_closed', .30, .20)
