"""Models of Pennington's (places_trade.py): bread in five shapes and in ones, twos and threes, for the shelves that fill at six and are
empty at three (Dressed in src/city_rooms_trade_bakery.inl), and what it is made with."""
import math
from random import Random

import numpy as np

import paint_trade_bakery  # noqa: F401
from kit import rgb
from room_kit import ALWAYS, LIT, SHINY
from room_things import BLACK, LIGHT, STEEL, TAU, thing
from things_card import shut_card
from things_trade_video import always, pool, slab

G = 'gloss'
IRON = (G, rgb(34, 34, 38))
FLOUR = ('stucco', rgb(248, 244, 234))
WOOD = ('oak', rgb(224, 190, 142))
GOLDEN, BROWN, DEEP, PALE = rgb(236, 176, 104), rgb(206, 132, 68), rgb(160, 90, 42), rgb(250, 222, 176)
RAW, RAW2 = rgb(250, 240, 214), rgb(252, 244, 222)


def named(name, f, near=False):
    f.__name__ = name
    thing(f, near=near)


def dough(k, x, y, z, a, b, c, low, top, turn=0., seed=1, n=14, m=5, foot=.22, bump=.03, power=1., share=.42):
    """Something round that has risen: a, b, c half its length, its height, half its width. low, top: how far the oven got."""
    r = np.random.default_rng(seed)
    ph = np.linspace(0, TAU, n+1)
    th = np.linspace(-math.asin(min(.95, foot)), math.pi/2, m+1)
    wob = 1+bump*r.standard_normal((n+1, m+1))
    wob[-1] = wob[0]
    wob[:, -1] = wob[0, -1]
    ct, st = np.maximum(np.cos(th), 1e-4)**power, np.sin(th)
    h = b/(1+foot)
    with k.at(x, y, z, turn=turn):
        g = np.stack([a*np.cos(ph)[:, None]*ct*wob, h*(st+foot)*(1+.5*(wob-1)), -c*np.sin(ph)[:, None]*ct*wob], -1)
        cut = max(1, int(round(m*share)))
        for i, j, t in ((0, cut, low), (cut, m, top)):
            with k.papered('crust_pn', .22, t):
                k.sheet(g[:, i:j+1], None, around=True)


def tin(k, x, z, turn=0., seed=1, l=.125, w=.056):
    """Out of a tin: straight sides, a top that has gone over the edge."""
    r = Random(seed)
    with k.at(x, 0, z, turn=turn):
        with k.papered('crust_pn', .26, BROWN):
            k.box(-w, 0, -l, w, .088, l, None, bevel=.010)
        dough(k, 0, .078, 0, w*1.12, .062*r.uniform(.9, 1.15), l*1.05, BROWN, DEEP if r.random() < .5 else BROWN, 0, seed, 14, 4, .1, .02, .45)


def bloomer(k, x, z, turn=0., seed=1):
    dough(k, x, 0, z, .062, .088, .150, GOLDEN, BROWN, turn, seed, 14, 5, .3, .02, .7)
    with k.at(x, 0, z, turn=turn):
        for i in range(5):                                    # slashed, and opened there
            q, y = -.10+.05*i, .0905-.0048*abs(i-2)
            k.sheet([[(-.040, y-.018, q-.010), (-.040, y-.016, q+.006)], [(0, y, q-.012), (0, y+.001, q+.008)], [(.040, y-.018, q+.004), (.040, y-.016, q+.020)]], ('stucco', PALE), two=True)


def cottage(k, x, z, turn=0., seed=1):
    dough(k, x, 0, z, .098, .085, .098, GOLDEN, BROWN, turn, seed)
    dough(k, x, .072, z, .060, .066, .060, BROWN, DEEP, turn, seed+1)


def cob(k, x, z, turn=0., seed=1):
    dough(k, x, 0, z, .098, .098, .094, GOLDEN, BROWN, turn, seed, 16, 5)
    with k.at(x, 0, z, turn=turn):
        for a in (0, 90):                                     # a cross, for luck and for the crust
            with k.at(0, 0, 0, turn=a):
                k.sheet([[(q, .0181+.0803*math.sqrt(max(0, 1-(q/.097)**2))+.002, e) for e in (-.005, .005)] for q in np.linspace(-.072, .072, 7)], ('stucco', PALE), two=True)


def plait(k, x, z, turn=0., seed=1):
    with k.at(x, 0, z, turn=turn):
        for s in range(3):
            t = np.linspace(0, 1, 17)
            a = t*TAU*1.5+s*TAU/3
            fat = .030*np.sin(np.pi*np.clip(t*.92+.04, 0, 1))**.5
            p = np.stack([.034*np.sin(a)*np.sin(np.pi*np.clip(t, .001, .999))**.4, .034+.016*np.cos(2*a), -.155+.31*t], 1)
            with k.papered('crust_pn', .2, (BROWN, GOLDEN, BROWN)[s]):
                k.tube(p, fat+.004, None, 8)


KINDS = dict(tin=(tin, .125, 5), bloom=(bloomer, .142, 11), cott=(cottage, .205, 40), cob=(cob, .205, 44), plait=(plait, .125, 9))        # how, how close, how carelessly
STAY = {3: ((0, 1, 2), (0, 1, 2)), 2: ((0, 2), (0, 1)), 1: ((1,), (0,))}         # who stays where when one has been sold


def _groups():
    """On the shelf in threes, put there by hand; where one has been sold the others stay where they are, or fall over."""
    for name, (f, step, loose) in KINDS.items():
        for count in (3, 2, 1):
            for v in range(2):
                def make(k, f=f, step=step, count=count, v=v, name=name, loose=loose):
                    r = Random(count*7+v*3+len(name))
                    for i in STAY[count][v]:
                        x, z, t = (i-1)*step+r.uniform(-.005, .005), r.uniform(-.016, .016), r.uniform(-loose, loose)+(180 if i % 2 else 0)
                        if count == 2 and v == 1 and i == 1:   # nobody to lean on any more
                            if name == 'tin':
                                with k.at(x+.095, .064, z, turn=9, roll=90):
                                    f(k, 0, 0, 0, 10+i+v*5)
                            else:
                                with k.at(x+.030, .012, z, turn=t+34, roll=0 if name in ('bloom', 'plait') else -21):
                                    f(k, 0, 0, 0, 10+i+v*5)
                            continue
                        f(k, x, z, t, 10+i+v*5)
                named(f'pn_{name}{count}{"ab"[v]}', make)


_groups()


@thing
def pn_batons(k):
    """French sticks in a basket, standing like people at a bus stop."""
    r = Random(3)
    k.lathe([(.14, 0), (.17, .02), (.19, .30), (.20, .32), (.185, .31), (.165, .03), (0, .03)], 16, ('cloth', rgb(170, 120, 70)), cap=False)
    for y in np.arange(.04, .30, .035):
        k.lathe([(.172+.055*y, y), (.180+.055*y, y+.012), (.173+.055*y, y+.024)], 16, ('cloth', rgb(146, 100, 58)), cap=False)
    for i in range(9):
        a, d = i*2.4, .11*math.sqrt((i+.3)/9)
        x, z = d*math.cos(a), d*math.sin(a)
        l = r.uniform(.56, .66)
        t = np.linspace(0, 1, 8)
        p = np.stack([x*(1+.7*t), .05+l*t, z*(1+.7*t)], 1)
        with k.papered('crust_pn', .2, r.choice((GOLDEN, BROWN, BROWN))):
            k.tube(p, .029*np.sin(np.pi*np.clip(t*.94+.03, 0, 1))**.35, None, 8)


def roll(k, x, y, z, seed=1, s=1., t=BROWN):
    dough(k, x, y, z, .048*s, .046*s, .046*s, GOLDEN, t, seed*40, seed, 10, 4, .25, .015)


@thing
def pn_rolls(k):
    """Two dozen on a tray, one against the other."""
    k.box(-.30, 0, -.20, .30, .012, .20, IRON, 'd')
    for i in range(6):
        for j in range(4):
            roll(k, -.24+.096*i, .012, -.144+.096*j, i*4+j+1, 1., (BROWN, GOLDEN, BROWN, DEEP)[(i*3+j) % 4])


@thing
def pn_rolls_half(k):
    k.box(-.30, 0, -.20, .30, .012, .20, IRON, 'd')
    for i, (a, b) in enumerate(((0, 0), (0, 1), (0, 2), (1, 0), (1, 1), (0, 3), (2, 0), (1, 3), (4, 3))):
        roll(k, -.24+.096*a, .012, -.144+.096*b, i+3)


@thing
def pn_tray(k):
    """What is left of a tray: crumbs."""
    k.box(-.30, 0, -.20, .30, .012, .20, IRON, 'd')
    r = Random(2)
    for i in range(26):
        x, z, s = r.uniform(-.27, .27), r.uniform(-.17, .17), r.uniform(.002, .005)
        k.box(x-s, .012, z-s, x+s, .012+s, z+s, ('stucco', rgb(226, 180, 120)), 'd')


def _hers():
    """The roll she bought: whole on its bag, two bites later, and what is left for somebody smaller."""
    for i in range(4):
        def make(k, i=i):
            if i < 3:
                r = np.random.default_rng(5)
                n, m = 24, 7
                ph, th = np.linspace(0, TAU, n+1), np.linspace(-.22, math.pi/2, m+1)
                reach = (9., .020, -.012)[i]                  # how far along x there is still roll
                g = np.stack([.052*np.cos(ph)[:, None]*np.cos(th), .046/1.22*np.broadcast_to(np.sin(th)+.22, (n+1, m+1)), -.050*np.sin(ph)[:, None]*np.cos(th)], -1)
                edge = reach+.003*r.standard_normal((n+1, m+1))
                edge[-1] = edge[0]
                g[..., 0] = np.minimum(g[..., 0], edge)
                with k.papered('crust_pn', .16, BROWN):
                    k.sheet(g, None, around=True)
                if i:                                         # the crumb of it
                    w = .050*math.sqrt(max(.02, 1-(reach/.052)**2))
                    q = [(reach+.0045, .021+.021*math.sin(a), -w*.94*math.cos(a)) for a in np.linspace(0, TAU, 17)[:-1]]
                    k.poly(q, ('stucco', rgb(252, 242, 216)), n=(1, 0, 0))
            else:
                r = Random(4)
                for j in range(5):
                    s = r.uniform(.004, .009)
                    x, z = -.03+.015*j, r.uniform(-.02, .02)
                    with k.at(x, 0, z, turn=j*70):             # torn, not cut
                        k.lathe([(s*.7, 0), (s*r.uniform(1., 1.25), s*.5), (s*r.uniform(.7, .95), s*1.1), (s*.3, s*1.5), (0, s*1.55)], 7, ('stucco', rgb(244, 220, 176) if j % 2 else rgb(226, 178, 118)), cap=False)
        named(f'pn_roll{i}', make)


_hers()


@thing
def pn_bag(k):
    """A white paper bag, flattened for a plate."""
    r = np.random.default_rng(3)
    g = np.array([[(-.095+.19*i/5, .002+.004*r.random(), -.09+.18*j/5) for j in range(6)] for i in range(6)])
    uv = np.array([[(i/5, j/5) for j in range(6)] for i in range(6)])
    k.sheet(g, ('@pn_bag', None), flip=True, uv=uv)


@thing
def pn_steam(k):
    """A breath of it, over what is still hot."""
    for a in (0, 60, 120):
        with k.at(0, 0, 0, turn=a):
            t = np.linspace(0, 1, 7)
            for s in (-1, 1):
                p = np.stack([s*.010+.008*np.sin(t*7+a), .012+.085*t, 0*t], 1)
                k.tube(p, .0016*(1-t)+.0002, ('stucco', rgb(255, 255, 255), LIT), 4, ao=.05, cap=False)


def _sparrow():
    """A cock sparrow who has an account here. Three ways of being one: up, down, on the way."""
    back, belly, crown, black = ('cloth', rgb(150, 100, 62)), ('cloth', rgb(206, 196, 178)), ('cloth', rgb(120, 116, 112)), ('cloth', rgb(36, 30, 28))
    leg, bill = ('cloth', rgb(170, 120, 90)), ('cloth', rgb(60, 54, 52))
    for i, (lean, head, hop) in enumerate(((-28., 14., 0.), (22., 34., 0.), (-12., 10., .022))):
        def make(k, lean=lean, head=head, hop=hop):
            y = .034+hop
            for s in (-1, 1):
                k.tube([(s*.008, y-.006, .002), (s*.010, hop+.004, .006)], .0013, leg, 5)
                for a in (-.5, 0, .5):
                    k.tube([(s*.010, hop+.002, .006), (s*.010+.009*math.sin(a), hop+.0012, .006+.011*math.cos(a))], .0009, leg, 4)
            with k.at(0, y, 0, tilt=lean):
                n, m = 14, 9
                ph, u = np.linspace(0, TAU, n+1), np.linspace(0, 1, m+1)
                rad = .0245*np.sin(np.pi*np.clip(u, .02, .98))**.62*(1-.18*u)
                g = np.stack([rad*np.cos(ph)[:, None], rad*np.sin(ph)[:, None]*1.02, .038-.082*np.broadcast_to(u, (n+1, m+1))], -1)
                k.sheet(g[:n//2+1], back, flip=True)
                k.sheet(g[n//2:], belly, flip=True)
                for s in (-1, 1):                             # wings, streaked
                    for j in range(3):
                        k.sheet([[(s*(.0245-.0015*j), .012-.007*j, .020), (s*(.0262-.0015*j), .004-.007*j, .018)], [(s*(.0225-.002*j), .010-.004*j, -.030), (s*(.0235-.002*j), .003-.004*j, -.034)], [(s*.010, .007-.002*j, -.050), (s*.009, .004-.002*j, -.054)]],
                                ('cloth', (rgb(126, 80, 48), rgb(214, 190, 150), rgb(96, 62, 40))[j]), two=True)
                k.sheet([[(-.007, .004, -.040), (.007, .004, -.040)], [(-.010, .002, -.078), (.010, .002, -.078)]], ('cloth', rgb(90, 64, 46)), two=True)
                with k.at(0, .018, .034, tilt=head-lean*.6):
                    k.lathe([(.0001, -.017), (.012, -.012), (.0168, 0), (.013, .011), (.0001, .0165)], 12, back, (0, .012, 0), cap=False, sharp=80)
                    k.lathe([(.0145, .009), (.0105, .0140), (.0001, .0172)], 12, crown, (0, .012, 0), cap=False, sharp=80)
                    k.lathe([(.0001, 0), (.0068, .002), (.0001, .013)], 8, black, (0, .0, .0125), cap=False, sharp=80)
                    k.poly([(-.0045, .0105, .0145), (0, .0095, .0275), (.0045, .0105, .0145)], bill)
                    k.poly([(-.0045, .0105, .0145), (0, .0155, .0155), (0, .0095, .0275)], bill)
                    k.poly([(0, .0155, .0155), (.0045, .0105, .0145), (0, .0095, .0275)], bill)
                    for s in (-1, 1):
                        k.lathe([(.0001, -.0021), (.0021, 0), (.0001, .0021)], 6, (G, rgb(10, 8, 8), SHINY), (s*.0142, .0150, .0085), cap=False, sharp=80)
        named(f'pn_sparrow{i}', make)


_sparrow()


# ---------------------------------------------------------------------------------------------------- what stands in the glass case
@thing
def pn_cakes(k):
    """A tray of what people came in not to buy: iced fingers, Chelsea buns, jam tarts."""
    k.box(-.30, 0, -.17, .30, .008, .17, STEEL, 'd')
    for i in range(6):
        x = -.255+.046*i
        dough(k, x, .008, -.06, .0205, .036, .075, GOLDEN, GOLDEN, 0, i+1, 10, 3, .2, .01, .6)
        ice = rgb(252, 226, 230) if i % 2 else rgb(255, 252, 246)
        dough(k, x, .030, -.06, .0190, .017, .070, ice, ice, 0, i+9, 10, 3, .1, .01, .6)
    for i in range(5):                                        # rolled up, with currants
        x, z = .035+.058*i, -.09 if i % 2 else -.03
        with k.papered('crust_pn', .2, BROWN):
            t = np.linspace(0, 1, 30)
            k.tube(np.stack([x+(.028*t)*np.cos(t*15), .026+0*t, z+(.028*t)*np.sin(t*15)], 1), .016, None, 6)
    for i in range(9):
        x, z = -.25+.0625*i, .10
        k.lathe([(.018, .008), (.028, .026), (.026, .028), (.024, .022), (0, .022)], 12, ('stucco', rgb(222, 168, 98)), (x, 0, z), cap=False)
        k.lathe([(.023, .0235), (0, .0245)], 12, (G, (rgb(170, 16, 30), rgb(230, 170, 40), rgb(110, 30, 70))[i % 3], SHINY), (x, 0, z), cap=False)


@thing
def pn_pasties(k):
    k.box(-.30, 0, -.17, .30, .008, .17, STEEL, 'd')
    for i in range(8):
        with k.at(-.225+.15*(i % 4), .008, -.08+.16*(i//4), turn=8*(i % 3)-8):
            dough(k, 0, 0, 0, .062, .036, .034, GOLDEN, BROWN, 0, i+2, 14, 4, .15, .02)
            for j in range(9):                                # crimped by hand
                a = math.pi*(.06+.88*j/8)
                k.lathe([(.001, 0), (.007, .004), (.001, .010)], 6, ('stucco', rgb(214, 150, 82)), (.063*math.cos(a), .003, .035*math.sin(a)), cap=False)


# ---------------------------------------------------------------------------------------------------- behind
@thing
def pn_table(k):
    """Maple, eight foot long, scrubbed until the grain stands up. Dough waits on it, flour lies where it fell."""
    k.box(-1.25, .82, -.42, 1.25, .90, .42, WOOD, '', bevel=.012)
    for x in (-1.12, 1.12):
        for z in (-.32, .32):
            k.box(x-.045, 0, z-.045, x+.045, .82, z+.045, WOOD, 'ud')
    k.box(-1.12, .70, -.34, 1.12, .82, -.30, WOOD, 'u')
    k.box(-1.12, .70, .30, 1.12, .82, .34, WOOD, 'u')
    k.box(-1.15, .20, -.33, 1.15, .23, .33, WOOD, 'd')
    r = Random(8)
    for i in range(5):                                        # drifts
        x, z, a, b = r.uniform(-1., 1.), r.uniform(-.25, .25), r.uniform(.12, .32), r.uniform(.08, .18)
        k.poly([(x+a*(1+.25*math.sin(3*t+i))*math.cos(t), .9022+.0002*i, max(-.41, min(.41, z-b*(1+.25*math.cos(2*t+i))*math.sin(t)))) for t in np.linspace(0, TAU, 17)[:-1]], FLOUR)
    for i in range(12):                                       # weighed, rounded, resting
        dough(k, .15+.155*(i % 6), .90, -.16+.17*(i//6), .062, .066, .060, RAW, RAW2, 0, i+3, 12, 4, .2, .012)
    dough(k, -.72, .90, .02, .24, .15, .20, RAW, RAW2, 20, 2, 18, 5, .15, .03)
    k.box(-.30, .90, .18, -.18, .905, .30, STEEL, 'd')        # a scraper
    k.box(-.305, .90, .295, -.175, .925, .315, LIGHT)
    with k.at(-.22, .928, -.20, roll=90):
        k.lathe([(0, -.30), (.010, -.30), (.014, -.22), (.030, -.20), (.030, .20), (.014, .22), (.010, .30), (0, .30)], 14, LIGHT, cap=False)


@thing
def pn_mixer(k):
    """A mixer of 1934 with one arm: it does what a man does, only it does not talk about it."""
    m = (G, rgb(206, 210, 196), SHINY)
    k.box(-.42, -.04, -.55, .42, .16, .55, m, '', bevel=.03)
    k.box(-.24, .08, -.52, .24, 1.12, -.10, m, '', bevel=.06)
    k.lathe([(0, .22), (.30, .22), (.40, .30), (.46, .52), (.47, .70), (.455, .70), (.44, .52), (.385, .32), (0, .28)], 26, STEEL, (0, 0, .20), cap=False)
    k.lathe([(.43, .50), (.30, .56), (0, .585)], 24, ('stucco', rgb(248, 238, 210)), (0, 0, .20), cap=False)
    k.tube([(0, 1.02, -.12), (0, 1.12, .10), (.04, 1.02, .24), (.10, .74, .22), (.03, .52, .26), (-.10, .50, .20)], [.05, .05, .042, .034, .030, .024], STEEL, 10)
    with k.at(.24, .80, -.30, roll=-90):
        k.lathe([(0, -.004), (.17, -.004), (.17, .03), (.03, .035), (.03, .06), (0, .06)], 20, IRON, cap=False)
    k.box(-.06, .84, -.099, .06, .96, -.09, IRON, 'b')
    k.box(-.02, .92, -.09, .02, .945, -.082, (G, rgb(200, 30, 26)), 'b')


@thing
def pn_rack(k):
    """On wheels, ten trays high; the trays come with the hour."""
    for x in (-.31, .31):
        for z in (-.21, .21):
            k.box(x-.012, .08, z-.012, x+.012, 1.72, z+.012, STEEL, 'd')
            k.box(x-.012, 0, z-.03, x+.012, .07, z+.03, BLACK)
    for y in np.arange(.20, 1.66, .155):
        for x in (-.31, .31):
            k.box(x-.018, y-.006, -.21, x+.018, y, .21, STEEL)
    k.box(-.32, 1.71, -.22, .32, 1.73, .22, STEEL)


@thing
def pn_sacks(k):
    """Strong white, by the hundredweight as he says, by the thirty-two kilos as they say."""
    r = np.random.default_rng(6)
    for i, (x, y, z, t) in enumerate(((0, 0, 0, 3), (.03, .17, .01, -4), (-.01, .34, 0, 2), (.02, .51, 0, -2))):
        with k.at(x, y, z, turn=t):
            n, m = 20, 6
            ph, th = np.linspace(0, TAU, n+1), np.linspace(-1.35, 1.35, m+1)
            c = np.cos(th)**.45
            wob = 1+.02*r.standard_normal((n+1, m+1))
            wob[-1] = wob[0]
            sq = (np.abs(np.cos(ph))**4+np.abs(np.sin(ph))**4)**-.25
            g = np.stack([.36*(np.cos(ph)*sq)[:, None]*c*wob, .088+.088*np.broadcast_to(np.sin(th)/math.sin(1.35), (n+1, m+1)), -.23*(np.sin(ph)*sq)[:, None]*c*wob], -1)
            k.sheet(g, ('cloth', rgb(232, 222, 196)), around=True)
            k.poly(g[:-1, -1], ('cloth', rgb(236, 226, 200)), n=(0, 1, 0))
            k.poly(g[:-1, 0][::-1], ('cloth', rgb(210, 200, 176)), n=(0, -1, 0))
            k.picture('pn_sack', -.10, .03, .10, .15, .2355, turn=1)


@thing
def pn_peel(k):
    """A shovel for the oven, ten foot of ash; it lies along z, its blade at the origin."""
    k.box(-.15, 0, -.52, .15, .010, 0, WOOD, '', bevel=.004)
    k.tube([(0, .012, -.05), (0, .016, 2.2)], .017, WOOD, 8)


@thing
def pn_peel_loaves(k):
    """The same with what it fetches."""
    k.box(-.15, 0, -.52, .15, .010, 0, WOOD, '', bevel=.004)
    k.tube([(0, .012, -.05), (0, .016, 2.2)], .017, WOOD, 8)
    for i, (x, z) in enumerate(((-.075, -.38), (.075, -.38), (-.075, -.14), (.075, -.14))):
        dough(k, x, .010, z, .068, .080, .105, GOLDEN, BROWN, 0, i+20, 14, 4, .3, .02, .7)


@thing
def pn_ovendoor(k):
    """Cast iron, the name of its maker on it: hinged at its foot (the origin)."""
    k.box(-.62, 0, 0, .62, .36, .035, IRON, bevel=.008)
    k.box(-.56, .05, .035, .56, .31, .045, IRON, 'b', bevel=.004)
    k.tube([(-.30, .30, .045), (-.30, .30, .10), (.30, .30, .10), (.30, .30, .045)], .014, STEEL, 8)
    k.boxes([(-.20+.05*i, .15, .045, -.20+.05*i+.028, .19, .049) for i in range(9)], (G, rgb(70, 70, 76)), 'b')


@thing
def pn_embers(k):
    """What one sees when it stands open: brick, and the light of it."""
    k.box(-.58, 0, -1.1, .58, .012, 0, ('stucco', rgb(255, 170, 90), LIT), 'd', ao=.10)
    k.rect(-.58, .01, .58, .34, -1.08, ('stucco', rgb(255, 120, 40), LIT), .30)
    k.quads([[(-.574, .01, 0), (-.574, .01, -1.08), (-.574, .34, -1.08), (-.574, .34, 0)], [(.574, .01, -1.08), (.574, .01, 0), (.574, .34, 0), (.574, .34, -1.08)]], ('stucco', rgb(255, 140, 60), LIT), two=True, ao=.14)
    k.quads([[(-.58, .34, -1.08), (.58, .34, -1.08), (.58, .34, 0), (-.58, .34, 0)]], ('stucco', rgb(255, 130, 50), LIT), two=True, ao=.16)
    for i in range(8):
        dough(k, -.42+.28*(i % 4), .012, -.75+.42*(i//4), .075, .085, .11, GOLDEN, BROWN, 0, i+40, 12, 4, .3, .02, .7)


def _panes():
    """The bakehouse window: whitened glass, brighter as the day is. Its foot at the origin."""
    for i, (c, a) in enumerate(((rgb(120, 140, 190), .035), (rgb(255, 214, 170), .075), (rgb(236, 244, 255), .15))):
        def make(k, c=c, a=a):
            for x in (-.56, 0, .56):
                for y in (.02, .37):
                    k.rect(x-.26, y, x+.26, y+.32, 0, ('stucco', c, ALWAYS), a)
        named(f'pn_pane{i}', make)


_panes()


@thing(near=True)
def pn_mote(k):
    """Flour, when the sun finds it."""
    s = .0016
    for a in (0, 90):
        with k.at(0, 0, 0, turn=a):
            k.quads([[(-s, -s, 0), (s, -s, 0), (s, s, 0), (-s, s, 0)]], ('stucco', rgb(255, 246, 226), LIT), two=True, ao=.10)


@thing
def pn_lamp(k):
    """An enamel shade on a flex; the origin is the ceiling."""
    k.tube([(0, 0, 0), (0, -.52, 0)], .004, BLACK, 5)
    k.lathe([(.030, -.54), (.034, -.50), (.018, -.47)], 14, 'gilt', cap=False)
    k.lathe([(.175, -.635), (.165, -.61), (.085, -.565), (.032, -.54)], 24, (G, rgb(44, 78, 84), SHINY), cap=False)
    k.lathe([(.172, -.634), (.083, -.569), (.030, -.545)][::-1], 24, (G, rgb(246, 244, 236), SHINY), cap=False)
    k.lathe([(0, -.655), (.030, -.64), (.036, -.61), (.020, -.57)], 12, ('stucco', rgb(255, 226, 176), LIT), ao=.8, cap=False)


@thing
def pn_sold(k):
    """The card on the shelf when there is nothing else on it."""
    with k.at(0, 0, 0, tilt=-10):
        k.box(-.17, 0, -.006, .17, .235, 0, ('stucco', rgb(240, 236, 222)), 'f')
        k.picture('pn_sold', -.17, 0, .17, .232, .0005)


@thing
def pn_keptloaf(k):
    """One loaf in white paper, tied, with a word on it."""
    r = np.random.default_rng(9)
    n, m = 16, 5
    ph, th = np.linspace(0, TAU, n+1), np.linspace(-.25, math.pi/2, m+1)
    wob = 1+.045*r.standard_normal((n+1, m+1))
    wob[-1] = wob[0]
    c = np.maximum(np.cos(th), 1e-4)**.6
    g = np.stack([.13*np.cos(ph)[:, None]*c*wob, .11/1.25*(np.sin(th)+.25)*wob, -.085*np.sin(ph)[:, None]*c*wob], -1)
    k.sheet(g, ('stucco', rgb(246, 244, 236)), around=True, smooth=False)
    string = ('cloth', rgb(150, 110, 70))
    t = np.linspace(-math.pi/2, math.pi/2, 9)
    k.tube(np.stack([.134*np.sin(t), .024+.092*np.cos(t), 0*t], 1), .0016, string, 4)
    k.tube(np.stack([0*t, .024+.092*np.cos(t), .089*np.sin(t)], 1), .0016, string, 4)
    with k.at(.045, .078, .070, tilt=-50):
        k.picture('pn_kept', -.030, -.016, .030, .017, 0)


@thing
def pn_till(k):
    """A cash register of 1938 with a drawer that has to be spoken to. Its back is its best side: that is the one that faces the money."""
    m, brass = (G, rgb(110, 84, 58), SHINY), ('gilt', rgb(255, 240, 214))
    k.box(-.20, 0, -.21, .20, .13, .20, ('oak', rgb(110, 72, 46), SHINY), 'd', bevel=.008)
    k.box(-.16, .02, .20, .16, .11, .206, ('oak', rgb(130, 88, 56), SHINY), 'b')
    slab(k, [(-.16, .13), (.17, .13), (.15, .20), (.02, .30), (-.02, .42), (-.16, .42)], -.165, .165, m)
    for i in range(6):
        for j in range(4):
            with k.at(-.12+.048*i, .205+.024*j, .150-.032*j, tilt=38):
                k.lathe([(.011, 0), (.011, .012), (0, .013)], 8, (G, rgb(240, 236, 224) if j else rgb(190, 40, 36), SHINY), cap=False)
    with k.at(0, 0, -.16, turn=180):                          # pressed brass, lilies, the maker's name; polished on Saturdays
        k.box(-.166, .125, -.006, .166, .421, .0022, brass, 'b')
        k.picture('pn_tillback', -.165, .13, .165, .42, .0046, flags=SHINY)
        for a, b in ((.130, .142), (.408, .420)):
            k.box(-.170, a, 0, .170, b, .010, brass, 'b', bevel=.003)
        for x in (-.164, .164):
            k.box(x-.006, .142, 0, x+.006, .408, .010, brass, 'b', bevel=.003)
    # the glass house on top, where the sum comes up on both sides
    k.box(-.172, .42, -.155, .172, .436, -.02, brass, bevel=.004)
    k.box(-.172, .528, -.155, .172, .546, -.02, brass, bevel=.004)
    k.lathe([(.030, .546), (.022, .558), (.010, .566), (0, .568)], 12, brass, (0, 0, -.088), cap=False)
    for x in (-.164, .164):
        for z in (-.148, -.027):
            k.box(x-.005, .436, z-.005, x+.005, .528, z+.005, brass, 'ud')
    k.box(-.150, .436, -.094, .150, .444, -.081, (G, rgb(40, 36, 34)))
    for x, t in ((-.052, 'pn_tab0'), (.052, 'pn_tab1')):
        for turn in (0, 180):
            with k.at(x if turn == 0 else x, 0, -.0875, turn=turn):
                k.picture(t, -.040, .444, .040, .512, .0022)
        k.box(x-.040, .444, -.0895, x+.040, .512, -.0855, (G, rgb(236, 232, 218)), 'fb')
    k.quads([[(-.160, .436, -.150), (.160, .436, -.150), (.160, .528, -.150), (-.160, .528, -.150)][::-1], [(-.160, .436, -.025), (.160, .436, -.025), (.160, .528, -.025), (-.160, .528, -.025)]], 'glass')


@thing
def pn_night(k):
    """The lamp over the photograph of the queue: it has burned since 1974, and so has he. The origin: the middle of the picture, on the wall."""
    lamp, warm = (0, .30, .15), rgb(240, 200, 150)
    always(k, 'pn_queue', -.30, -.19, .30, .19, .0125, .055)
    k.tube([(-.13, .296, .15), (.13, .296, .15)], .0085, ('stucco', rgb(255, 214, 150), ALWAYS), 8, ao=.7)
    pool(k, lamp, (0, -1, -.35), .16, warm, (-1.1, -.435, 0), (2.2, 0, 0), (0, 1.05, 0), (22, 14), .30)
    pool(k, lamp, (0, -1, -.35), .30, rgb(230, 204, 160), (-1.1, -1.72, .006), (2.2, 0, 0), (0, 1.18, 0), (18, 10), .30)


shut_card('pn', 'pn_closed', .30, .214)
