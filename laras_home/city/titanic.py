"""The Titanic as she left Southampton on 10 April 1912: hull, decks, houses, funnels, boats and gear at their real size.

Metres. x towards the bow from amidships, y up from the waterline, z to starboard. Lengths along her are quoted as on the plans,
in feet from the stem: X(s). Sources: general arrangement and the figures everybody quotes: 882 ft 9 in over all, 92 ft 6 in
broad, 34 ft 7 in deep in the water, boat deck 60 ft 6 in over it, funnel tops 175 ft over the keel.
What she carries on board: titanic_in.py. Where she lies: ocean.py.
"""
import math

import numpy as np
from scipy.interpolate import PchipInterpolator as Curve

from kit import Hole, arch, disc, rect, rgb, strokes

FT = .3048
LONG, STEM = 882.75, 134.53
G, HP = 'gloss', 'hullplate'
BLACK, WHITE, RED, BUFF = rgb(25, 25, 28), rgb(238, 236, 228), rgb(128, 46, 38), rgb(222, 164, 92)
GOLD, TEAKB, MAST, STEELC = rgb(226, 180, 74), rgb(140, 88, 48), rgb(196, 138, 78), rgb(120, 122, 122)
WARM = [rgb(255, 214, 140), rgb(255, 224, 164), rgb(255, 198, 116), rgb(255, 208, 128)]
DRAUGHT = 34.58*FT
ENTRANCE = (STEM-34.8)/FT, (STEM-33.0)/FT, 7.02, 9.07        # the open shell door: from, to (feet), sill, head
# Heights over the water amidships
DECK = dict(top=21.0, boat=18.44, a=15.54, b=12.80, c=10.06, d=6.86, e=4.11, f=1.37, g=-1.07, orlop=-3.5, tank=-8.94)
# Feet from the stem
FORE, WELL, HOUSE, WALK, AFT, POOP = 128., 178., 190., 664., 728., 776.
FUNNELS = (224., 338., 452., 562.)
RAKE = math.tan(math.radians(9.5))


CELL = 34.                                                  # her pieces along x (ocean.py): both versions of the skin are cut there
CUTS = (STEM-CELL*(np.arange(-4, 4)+.5))/FT


def cut(s):
    """Stations with the ends of the pieces among them, so that a near piece meets a far one edge to edge."""
    s = np.asarray(s, float)
    c = CUTS[(CUTS > s.min()+.01) & (CUTS < s.max()-.01)]
    s = np.array([q for q in s if q in (s.min(), s.max()) or np.abs(c-q).min(initial=99.) > 2.])
    return np.unique(np.r_[s, c])


def X(s):
    return STEM-np.asarray(s, float)*FT


def sheer(s):
    """How much higher than amidships a deck lies."""
    t = (np.asarray(s, float)-441.)/441.
    return np.where(t < 0, 3.35, 1.6)*np.abs(t)**2.4


def Y(deck, s=441.):
    return DECK[deck]+sheer(s)


# Half breadths in feet (rows: feet over the keel; columns: feet from the stem). Drawn after the body plan of the class.
_S = np.array([0., 8, 20, 50, 90, 130, 180, 240, 320, 425, 530, 600, 660, 710, 750, 790, 820, 845, 862, 876, 882.75])
_Y = np.array([.4, 3, 6, 10, 20, 34.6, 48, 64, 75.])
_H = np.array([
    [.2, .2, .2, .6, 2.4, 7, 15.5, 27, 36, 39, 33.5, 18, 6.5, 1.6, .5, .3, .3, .3, 0, 0, 0],
    [.2, .3, .6, 2., 5.6, 11.5, 21., 32.5, 40.5, 42.8, 38.8, 24.5, 11., 3.8, 1.2, .5, .4, .4, 0, 0, 0],
    [.2, .4, .9, 3., 8., 14.8, 25., 36., 43., 44.8, 41.8, 29.6, 15.5, 6.6, 2.4, .8, .5, .5, 0, 0, 0],
    [.2, .5, 1.2, 4.2, 10.4, 18., 28.8, 39., 44.8, 45.8, 44., 34.6, 21.4, 10.8, 4.6, 1.3, .6, .5, 0, 0, 0],
    [.25, .7, 1.8, 6.4, 14.2, 23., 34., 42.6, 46., 46.2, 45.6, 41., 31.6, 20.6, 11.4, 4.2, 1.4, .6, .2, 0, 0],
    [.3, 1.2, 3.1, 9.4, 18.8, 28., 37.8, 44.4, 46.2, 46.25, 46.2, 44.9, 40.4, 33.4, 25.4, 14.8, 7., 1.2, .4, .1, 0],
    [.4, 2., 4.8, 12.6, 23., 31.8, 40.4, 45.4, 46.25, 46.25, 46.25, 45.8, 43.6, 39.8, 34.8, 26.6, 18.6, 11., 5.4, 1.4, .2],
    [.6, 3.6, 8.2, 17.8, 28.8, 36.4, 43., 46., 46.25, 46.25, 46.25, 46.1, 44.8, 42.4, 39.2, 34., 28.4, 21.6, 15.2, 8.2, .3],
    [.8, 5., 10.6, 21.4, 32., 38.6, 44.2, 46.2, 46.25, 46.25, 46.25, 46.1, 44.9, 42.6, 39.6, 34.8, 29.6, 23.2, 17., 10., .4]])
_rows = [Curve(_S, h) for h in _H]
_low = Curve([0, 6, 14, 40, 770, 800, 826, 838, 851, 864, 876, 882.75], [16., 5., 1.2, 0, 0, 1.4, 9., 30., 41.5, 47., 53.5, 60.])


def keel(s):
    return _low(np.asarray(s, float))*FT-DRAUGHT


def half(s, y):
    """Half her breadth at a point: s feet from the stem, y metres over the water."""
    s, y = np.broadcast_arrays(np.asarray(s, float), np.asarray(y, float))
    shape = s.shape
    s, f = s.ravel(), (y.ravel()-sheer(s.ravel())*np.clip(y.ravel()/10., 0, 1)+DRAUGHT)/FT
    t = np.stack([r(s) for r in _rows])
    f = np.clip(f, _Y[0], _Y[-1])
    i = np.clip(np.searchsorted(_Y, f, 'right')-1, 0, len(_Y)-2)
    k = np.arange(len(f))
    m = np.gradient(t, _Y, axis=0)                          # Hermite from row to row
    h = _Y[i+1]-_Y[i]
    q = (f-_Y[i])/h
    z = (1+2*q)*(1-q)**2*t[i, k]+q*(1-q)**2*h*m[i, k]+q*q*(3-2*q)*t[i+1, k]+q*q*(q-1)*h*m[i+1, k]
    return (np.clip(z, 0, 46.25)*FT).reshape(shape)


def black_top(s):
    return DECK['c']-.12+sheer(s)


def shell_top(s):
    """The upper edge of the plating: forecastle, well, bridge deck, well, poop."""
    s = np.asarray(s, float)
    y = np.where((s <= FORE) | (s >= POOP), DECK['b'], np.where((s >= WELL) & (s <= AFT), DECK['a'], DECK['c']+1.25))
    y = np.where((s > WALK) & (s <= AFT), DECK['b'], y)+sheer(s)      # second class walk in the open here
    return y+np.where(s < 34, 1.1, 0)                       # a bulwark round the stem


def stations(fine):
    if fine:
        a = np.r_[np.linspace(0, 40, 11), np.linspace(40, 240, 21)[1:], np.linspace(240, 600, 19)[1:], np.linspace(600, 790, 17)[1:], np.linspace(790, 862, 13)[1:], 882.75-20.75*np.linspace(1, 0, 13)[1:]**1.6]
    else:
        a = np.r_[0, 6, 18, 50, 90, 130, 180, 240, 330, 425, 530, 600, 660, 710, 750, 785, 805, 822, 834, 846, 858, 868, 877, 882.75]
    return a


# ---------------------------------------------------------------------------------------------------- the hull
def hull(k):
    fine = k.fine
    s = stations(fine)
    s = np.unique(np.r_[cut(s), 32., 34., FORE, WELL, WALK, AFT, POOP, *(ENTRANCE[:2] if fine else ())])
    low, bt = keel(s), black_top(s)
    boot = np.full(len(s), .28)

    def skin(m, y0, y1, rows, at=slice(None), ease=1., hands=(1, -1)):
        q = np.linspace(0, 1, rows+1)**ease
        y = y0[at][:, None]+(y1[at]-y0[at])[:, None]*q
        g = np.stack([np.repeat(X(s[at])[:, None], rows+1, 1), y, half(s[at][:, None], y)], -1)
        for z in hands:
            k.sheet(g*(1, 1, z), m, flip=z > 0)
    wet = low < boot-.05
    skin((HP, RED), low, np.maximum(boot, low), 16 if fine else 6, wet, 1.35)
    foot, top = np.maximum(boot, low), bt-.42
    if fine:                                                # the first class entrance stands open on her port side
        skin((HP, BLACK), foot, top, 7, hands=(1,))
        a, b, lo, hi = ENTRANCE
        i, j = np.searchsorted(s, (a-.01, b-.01))
        skin((HP, BLACK), foot, top, 7, slice(0, i+1), hands=(-1,))
        skin((HP, BLACK), foot, top, 7, slice(j, None), hands=(-1,))
        skin((HP, BLACK), foot, 0*s+lo, 5, slice(i, j+1), hands=(-1,))
        skin((HP, BLACK), 0*s+hi, top, 1, slice(i, j+1), hands=(-1,))
    else:
        skin((HP, BLACK), foot, top, 3)
    skin((G, GOLD), bt-.42, bt-.24, 1)
    skin((HP, BLACK), bt-.24, bt, 1)
    for m, c in ((s <= s[wet][-1], RED), (s >= s[wet][-1], BLACK)):
        k.sheet(np.stack([np.stack([X(s[m]), low[m], z*half(s[m], low[m])], 1) for z in (-1, 1)], 1), (HP, c), smooth=False, flip=False)
    # the white strake above: broken where the wells begin
    e = 1e-6
    for a, b in ((0, FORE), (FORE, WELL), (WELL, WALK), (WALK, AFT), (AFT, POOP), (POOP, LONG)):
        m = (s >= a) & (s <= b)
        top = shell_top(np.clip(s, a+e, b-e))
        if a == 0:                                          # the bulwark at the stem steps down
            m2 = m & (s <= 34)
            skin((HP, WHITE), bt, top, 2, m2)
            skin((HP, WHITE), bt, DECK['b']+sheer(s), 2, m & (s >= 34))
            continue
        skin((HP, WHITE), bt, top, 3 if fine and b == WALK else 2, m)
    for y0, y1, m in ((low[-1], bt[-1]-.42, BLACK), (bt[-1]-.42, bt[-1]-.24, GOLD), (bt[-1]-.24, bt[-1], BLACK), (bt[-1], float(shell_top(LONG)), WHITE)):
        y = np.linspace(y0, y1, 5)
        w = half(LONG, y)+.01
        k.sheet(np.stack([np.stack([X(LONG)+0*y, y, w], 1), np.stack([X(LONG)+0*y, y, -w], 1)], 1), (HP, m), flip=False, smooth=False, two=True)
    # the stem bar, bilge keels
    y = np.linspace(-DRAUGHT+2.2, float(shell_top(0.)), 8)
    k.line(np.stack([np.full(8, X(0.)+.04), y, 0*y], 1), .22, (G, BLACK), .16)
    t = np.linspace(292, 592, 24 if fine else 8)
    yb = -DRAUGHT+1.35
    zb = half(t, yb)
    for z in (1, -1):
        a = np.stack([X(t), 0*t+yb, z*(zb-.05)], 1)
        b = np.stack([X(t), 0*t+yb-.42, z*(zb+.42)], 1)
        k.sheet(np.stack([a, b], 1), (HP, RED), two=True, smooth=False)
    names(k)
    stern_gear(k)
    gangway_doors(k)
    # hawse pipes and the two bower anchors
    for z in (1, -1):
        p = np.array([X(38.), float(black_top(38.))-4.1, 0])
        w = float(half(38., p[1]))
        a = math.degrees(math.atan2(float(half(44., p[1])-half(32., p[1])), 12*FT))
        with k.at(p[0], p[1], z*w, (a if z > 0 else 180-a), 10):
            k.around(disc(0, 0, .5, 16 if fine else 8), .2, 0, .16, (HP, BLACK))
            k.ngon(disc(0, 0, .5, 16 if fine else 8), .02, (G, rgb(8, 8, 9)))
            k.box(-.16, -1.7, .1, .16, .4, .34, (HP, BLACK))                                    # a stockless anchor: shank, crown, arms
            k.box(-1.05, -2.0, .06, 1.05, -1.55, .5, (HP, BLACK))
            for q in (-1, 1):
                k.poly([(q*1.05, -2., .5), (q*1.05, -1.55, .5), (q*.62, -.55, .42), (q*.72, -1.55, .5)][::q], (HP, BLACK))
                k.poly([(q*1.05, -2., .06), (q*1.05, -1.55, .06), (q*.62, -.55, .1), (q*.72, -1.55, .06)][::-q], (HP, BLACK))
                k.bars([(q*.84, -1.7, .3)], [(q*.66, -.6, .3)], .26, (HP, BLACK))


def skin_text(k, word, high, y0, place, m, w):
    """Letters laid on the shell: place(d, y) gives the point and the way out at d metres along the skin."""
    lines_, _ = strokes(word, high)
    q = []
    for l in lines_:
        for a, b in zip(l[:-1], l[1:]):
            a, b = np.asarray(a, float), np.asarray(b, float)
            d = (b-a)/max(np.linalg.norm(b-a), 1e-9)*w*.5
            n = np.array([-d[1], d[0]])
            q.append([a-d-n, b+d-n, b+d+n, a-d+n])
    for c in q:
        p = []
        for d, h in c:
            o, n = place(d, y0+h)
            p.append(o+n*.035)
        k.poly(p, m, n=n)


def names(k):
    """Cut into the bow on both sides, and across the counter with her port under it."""
    def out(s, y, z):
        e = .4
        a = float(half(s+e, y)-half(s-e, y))/(2*e*FT)       # wider aft
        b = float(half(s, y+.15)-half(s, y-.15))/.3
        n = np.array([a, -b, z])
        return n/np.linalg.norm(n)
    for z in (1, -1):
        s0 = 38.
        y0 = float(black_top(s0))-1.2

        def bow(d, y, z=z, s0=s0, y0=y0):                   # d runs as one reads: towards the stern to port, towards the stem to starboard
            s = s0+(d if z < 0 else -d)/FT*.97
            y = y+float(sheer(s)-sheer(s0))
            return np.array([float(X(s)), y, z*float(half(s, y))]), out(s, y, z)
        for i, c in enumerate('TITANIC'):
            def one(d, y, i=i):
                return bow(d+(i-3)*.78, y)
            skin_text(k, c, .48, y0, one, (G, GOLD), .085)
    for word, y1, high, gap in (('TITANIC', 1.5, .62, .95), ('LIVERPOOL', 2.45, .5, .78)):
        n = len(word)
        y0 = float(black_top(872.))-y1
        t = LONG-(LONG-790)*np.linspace(0, 1, 500)**2

        def counter(d, y):
            h = half(t, y)
            p = np.r_[[[float(X(LONG)), 0.]], np.stack([X(t), h], 1)]
            l = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
            z = 1 if d >= 0 else -1                         # seen from astern, starboard is on the right
            s = float(STEM-np.interp(abs(d), l, p[:, 0]))/FT
            v = out(min(s, LONG-1.), y, z) if abs(d) > .25 else np.array([-1., 0, 0])
            return np.array([float(np.interp(abs(d), l, p[:, 0])), y, z*float(np.interp(abs(d), l, p[:, 1]))]), v
        for i, c in enumerate(word):
            def one(d, y, i=i, n=n, gap=gap):
                return counter(d+(i-(n-1)/2)*gap, y)
            skin_text(k, c, high, y0, one, (G, GOLD), high*.17)


def blade(k, r, wide, pitch, m, n=7):
    """One blade of a screw along y, a skewed oval of bronze."""
    t = np.linspace(.16, 1, n)
    w = wide*np.sin(np.clip(t*1.12, 0, 1)*math.pi*.92+.2)**.8*(1-.25*t)
    w[-1] = .12*wide
    a = np.radians(68-pitch*t)
    c = np.stack([0*t, r*t, .10*r*t*t], 1)
    d = np.stack([np.cos(a), 0*t, np.sin(a)], 1)
    g = np.stack([c-d*w[:, None]/2, c+(np.stack([-np.sin(a), 0*t, np.cos(a)], 1))*.05*wide*(1-t)[:, None], c+d*w[:, None]/2], 1)
    k.sheet(g, m, two=True)


def screw(k, x, y, z, r, blades, hand=1, a0=0.):
    bronze = 'gilt'
    with k.at(x, y, z, 90):
        n = 16 if k.fine else 8
        with k.at(0, 0, 0, 0, 90):                          # hub and cone, pointing aft
            k.lathe([(.0, -1.15), (.34*r*.5, -.9), (.17*r, -.35), (.18*r, .55), (.13*r, .75)], n, bronze, cap=False)
        for i in range(blades):
            with k.at(0, 0, 0, 0, 0, a0+360*i/blades):
                blade(k, r, r*(.62 if blades == 3 else .56), 34*hand, bronze, 8 if k.fine else 5)


def stern_gear(k):
    fine = k.fine
    base = -DRAUGHT
    m = (HP, RED)
    # rudder post, sole piece, the great rudder in one plane
    k.box(X(846.5), base+.1, -.24, X(844.), 2.4, .24, m)
    k.box(X(846.5), base-.05, -.26, X(808.), base+.42, .26, m)
    prof = np.array([(-10.2, 2.4), (-9.2, 3.7), (-7.6, 4.55), (-5.4, 4.66), (-3., 4.2), (-1., 3.4), (.6, 2.6), (2., 2.2), (3.0, 2.0)])
    y = np.linspace(-10.2, 3., 15 if fine else 7)
    w = np.interp(y, prof[:, 0], prof[:, 1])
    x0 = X(847.)
    for z in (1, -1):
        g = np.stack([np.stack([0*y+x0, y, 0*y+z*.2], 1), np.stack([x0-w*.5, y, 0*y+z*.17], 1), np.stack([x0-w, y, 0*y+z*.03], 1)], 1)
        dry = y > .2
        for part, mm in ((~dry | np.roll(dry, -1) & ~dry, m), (dry | np.roll(~dry, 1) & dry, (HP, BLACK))):
            i = np.flatnonzero(part)
            if len(i) > 1:
                k.sheet(g[i.min():i.max()+1], mm, flip=z < 0)
        i = np.searchsorted(y, .2)
        k.sheet(g[i-1:i+1], m, flip=z < 0)
        for yy in (-8.6, -6.2, -3.8, -1.4) if fine else ():  # straps
            ww = float(np.interp(yy, prof[:, 0], prof[:, 1]))
            k.box(x0-ww*.9, yy-.14, min(z*.05, z*.24), x0+.1, yy+.14, max(z*.05, z*.24), m)
    k.poly([(x0, -10.2, .2), (x0-2.4, -10.2, .03), (x0-2.4, -10.2, -.03), (x0, -10.2, -.2)], m)
    screw(k, X(831.), base+4.45, 0, 2.55, 4, 1, 20.)
    k.tube([(X(812.), base+4.45, 0), (X(828.6), base+4.45, 0)], [.95, .62], m, 14 if fine else 7)
    for z in (1, -1):                                       # the wing shafts in their fins
        path = np.array([(X(690.), -5.3, z*4.5), (X(740.), -5.75, z*5.2), (X(780.), -6.1, z*5.75), (X(801.), -6.22, z*5.95)])
        k.tube(path, [1.9, 1.55, 1.2, .86], m, 16 if fine else 8)
        t = np.linspace(700, 799, 9 if fine else 4)
        c = np.stack([np.interp(X(t)[::-1], path[::-1, 0], path[::-1, i])[::-1] for i in range(3)], 1)
        inn = np.stack([X(t), c[:, 1], z*np.maximum(half(t, c[:, 1])-.3, 0)], 1)
        inn = np.where((np.abs(inn[:, 2:]) > np.abs(c[:, 2:])), c, inn)
        for o, f in ((.5, z < 0), (-.5, z > 0)):
            k.sheet(np.stack([inn+(0, o*1.5, 0), c+(0, o, 0)], 1), m, flip=f)
        screw(k, X(804.6), -6.22, z*5.95, 3.58, 3, z, 40.)


def gangway_doors(k):
    """Doors in the shell: where the gangways land."""
    for s, deck, h in ((316, 'b', 2.1), (330, 'd', 2.1), (246, 'd', 2.), (640, 'c', 2.), (300, 'e', 2.), (560, 'e', 2.)):
        y = float(Y(deck, s))+.1
        for z in (1, -1) if s != 330 or not k.fine else (1,):
            w = float(half(s, y+1))
            m = (HP, WHITE if deck in 'bc' else BLACK)
            for o in (-.75, .75):
                k.box(X(s)+o-.7, y, min(z*w, z*(w+.05)), X(s)+o+.7, y+h, max(z*w, z*(w+.05)), m)


def sidelights():
    """Every round window in the shell: (s, y, radius), for one side."""
    r = np.random.default_rng(401)
    out = []

    def row(deck, s0, s1, step, pair, rad, up=1.55, skip=.06, gaps=()):
        s = s0
        while s < s1:
            if r.random() > skip and not any(a <= s <= b for a, b in gaps):
                for d in ((-pair/2, pair/2) if pair else (0.,)):
                    out.append((s+d, float(Y(deck, s))+up, rad))
            s += step*r.choice((1., 1., 1., 1.25, .85))
    row('c', 26, 122, 9.5, 0, .17, 1.5)                     # crew's galley and mess under the forecastle
    row('c', 186, 724, 8.8, 2.6, .19, 1.45, .04, ((632, 648),))
    row('c', 784, 872, 9.5, 0, .17, 1.4)
    row('d', 20, 236, 8.6, 0, .17, 1.5, .08)
    row('d', 262, 322, 7.4, 2.7, .2, 1.45, 0, ((322, 338),))
    for s in np.arange(352., 470., 8.6):                    # the saloon: four together, two over two
        for d in (-1.35, 1.35):
            out.append((s+d, float(Y('d', s))+1.2, .235))
            out.append((s+d, float(Y('d', s))+2.0, .19))
    row('d', 482, 560, 8.2, 2.6, .19, 1.45)
    for s in np.arange(566., 632., 8.6):                    # the second class saloon
        for d in (-1.3, 1.3):
            out.append((s+d, float(Y('d', s))+1.45, .21))
    row('d', 640, 866, 8.8, 0, .17, 1.45, .06)
    row('e', 34, 292, 9.2, 0, .17, 1.45, .10)
    row('e', 308, 552, 9.0, 2.8, .18, 1.45, .06)
    row('e', 568, 846, 9.0, 0, .17, 1.45, .08)
    row('f', 60, 300, 9.6, 0, .16, 1.4, .10)
    row('f', 312, 560, 10.4, 0, .16, 1.4, .22)
    row('f', 580, 800, 9.4, 0, .16, 1.4, .10)
    row('g', 90, 214, 9.8, 0, .15, 1.65, .10)
    row('g', 640, 744, 9.8, 0, .15, 1.75, .12)
    return out


def b_windows():
    """The windows of B deck, set as the suites inside wanted them, never evenly: what tells her from her sister."""
    pattern = [3.4, 3.4, 6.2, 3.4, 4.6, 3.2, 3.2, 7.0, 3.4, 5.4, 3.4, 3.4, 3.4, 6.6, 4.4, 3.4, 5.8, 3.2]
    s, i, out = 196., 0, []
    while s < 604:
        if not 306 < s < 326:
            out.append((s, .66, 1.02))
        s += pattern[(i*7+i//5) % len(pattern)]
        i += 1
    for q in np.arange(612., 664., 5.6):                    # the restaurant's, wide
        out.append((q, 1.15, 1.2))
    return out


def on_side(k, s, y, z, turn_only=False):
    """A frame lying on the shell, x forward or aft as the side wants, z outwards."""
    w = float(half(s, y))
    a = math.degrees(math.atan2(float(half(s+3, y)-half(s-3, y)), 6*FT))
    lean = math.degrees(math.atan2(float(half(s, y+.6)-half(s, y)), .6))
    return k.at(float(X(s)), y, z*w, a if z > 0 else 180-a, 0 if turn_only else lean)


def shell_windows(k, light=False):
    """light: only what shines out of them by night, a hair in front of the dark glass."""
    fine = k.fine
    r = np.random.default_rng(1912)
    side = sidelights()
    for z in (1, -1):
        for s, y, rad in side:
            lit = r.random() < .80
            if light and not lit:
                continue
            w = float(half(s, y))
            a = math.atan2(float(half(s+3, y)-half(s-3, y)), 6*FT)
            b = float(half(s, y+.2)-half(s, y-.2))/.4       # how the side flares
            t = np.array([math.cos(a), 0, -math.sin(a)*z])
            u = np.array([0, 1., z*b])
            u = (u-t*(t@u))/np.linalg.norm(u-t*(t@u))
            n = np.cross(t, u)*z
            c = np.array([float(X(s)), y, z*w])+n*(.014 if not light else .024)
            tone = WARM[r.integers(4)]
            if fine:
                e = np.linspace(0, 2*math.pi, 9)[:-1]*(1 if z > 0 else -1)
                p = c+rad*(np.cos(e)[:, None]*t+np.sin(e)[:, None]*u)
                k.poly(p, ('port', tone) if light else 'port', n=n)
                if not light:                               # brass rim, a brow over it
                    o = c+(rad+.045)*(np.cos(e)[:, None]*t+np.sin(e)[:, None]*u)
                    g = np.stack([p, o], 1)
                    k.sheet(np.concatenate([g, g[:1]]), 'steel', smooth=False)
            elif light:
                rr = .30
                k.poly([c-t*rr*z-u*rr, c+t*rr*z-u*rr, c+t*rr*z+u*rr, c-t*rr*z+u*rr], ('port', dim(tone, .42)), n=n)
            else:
                rr = rad*.95
                k.poly([c-t*rr*z-u*rr, c+t*rr*z-u*rr, c+t*rr*z+u*rr, c-t*rr*z+u*rr], 'port', n=n)
        for s, w, h in b_windows():
            y = float(Y('b', s))+.95
            lit = r.random() < .82
            if light and not lit:
                continue
            with on_side(k, s, y, z):
                o = rect(0, 0, w, h)
                k.ngon(o, .012 if not light else .022, ('port', WARM[r.integers(4)]) if light else 'port')
                if not light:
                    if fine:
                        k.around(o, .06, 0, .035, (G, WHITE))
                    k.box(-w/2, h*.62, .012, w/2, h*.62+.045, .03, (G, TEAKB), 'b')


def dim(c, f):
    return rgb(*(int((c >> i & 255)*f) for i in (0, 8, 16)))


# ---------------------------------------------------------------------------------------------------- decks and rails
def deck_edge(a, b, y, n, inset=.0):
    s = cut(np.linspace(a, b, n))
    yy = DECK[y]+sheer(s) if isinstance(y, str) else np.full(n, y)
    return s, yy, np.maximum(half(s, np.minimum(yy, DECK['b']+sheer(s)))-inset, .02)


def lay(k, a, b, deck, m='teak', n=None, hole=(), lift=0.):
    """A deck from side to side between two points of her length, cambered, open over hole: (s0, s1, half width)."""
    n = n or (max(2, int(abs(b-a)/14)) if k.fine else max(2, int(abs(b-a)/60)))
    cuts = np.unique(np.r_[cut(np.linspace(a, b, n+1)), [q for h in hole for q in h[:2]]])
    for s0, s1 in zip(cuts[:-1], cuts[1:]):
        s = np.array([s0, s1])
        y = DECK[deck]+sheer(s)
        w = np.maximum(half(s, np.minimum(y, DECK['b']+sheer(s))), .02)
        inn = max([h[2] for h in hole if h[0] <= (s0+s1)/2 <= h[1]] or [0.])
        for z in (1, -1):
            cam = .10
            p = [(X(s[0]), y[0]+cam*(1-inn/14)+lift, z*inn), (X(s[1]), y[1]+cam*(1-inn/14)+lift, z*inn), (X(s[1]), y[1]+lift, z*w[1]), (X(s[0]), y[0]+lift, z*w[0])]
            k.poly(p if z > 0 else p[::-1], m)


def rails(k, a, b, deck, inset=.12, z=(1, -1), n=None, h=1.06, bars=4, across=False):
    n = n or max(2, int(abs(b-a)/18)+1)
    s, y, w = deck_edge(a, b, deck, n, inset)
    for q in z:
        p = np.stack([X(s), y, q*w], 1)
        k.rail(p, h, (G, WHITE), 1.45, bars, .014, .02)
        if k.fine:
            k.line(p+(0, h, 0), .07, (G, TEAKB), .045)


def bulwark(k, a, b, deck, h, n, m=(HP, WHITE), inner=True):
    """The inside of plating that stands over a deck, and its rail."""
    s, y, w = deck_edge(a, b, deck, n)
    for z in (1, -1):
        g = np.stack([np.stack([X(s), y, z*(w-.06)], 1), np.stack([X(s), y+h, z*(w-.06)], 1)], 1)
        k.sheet(g, m, flip=z < 0, smooth=False)
        k.line(np.stack([X(s), y+h+.03, z*(w-.02)], 1), .16, (G, TEAKB), .07)


def decks(k):
    """Everything one walks on in the open, and the rails round it."""
    fine = k.fine
    lay(k, 0.6, FORE, 'b', n=14 if fine else 5)
    lay(k, FORE, WELL, 'c', hole=())
    lay(k, AFT, POOP, 'c')
    lay(k, POOP, LONG-.4, 'b', n=12 if fine else 5)
    lay(k, WALK, AFT, 'b', lift=.01)
    rails(k, WALK, AFT, 'b')
    lay(k, HOUSE, 700, 'a', hole=[(196., 687., 9.5)])
    lay(k, HOUSE-6, 688, 'boat', hole=[(199., 268., 5.4), (276., 320., 5.6), (362., 422., 6.4)])
    for a, b, deck, inn in ((HOUSE, 688, 'boat', 9.5), (WALK, 700, 'a', 8.8)):
        s, y, w = deck_edge(a, b, deck, 40 if fine else 10)
        for z in (1, -1):
            k.sheet(np.stack([np.stack([X(s), y-.12, 0*s+z*inn], 1), np.stack([X(s), y-.12, z*w], 1)], 1), (G, WHITE), flip=z > 0, smooth=False)
    bulwark(k, 1.5, 34, 'b', 1.1, 9 if fine else 4)
    bulwark(k, FORE, WELL, 'c', 1.25, 6 if fine else 2)
    bulwark(k, AFT, POOP, 'c', 1.25, 6 if fine else 2)
    rails(k, 34, FORE, 'b')
    rails(k, POOP, LONG-1.2, 'b', n=16)
    for deck, s, z in (('b', FORE, 1), ('b', POOP, -1)):    # breaks of forecastle and poop
        y0, y1, w = float(Y('c', s)), float(Y('b', s)), float(half(s, Y('b', s)))
        x = float(X(s))
        q = [(x, y0, w), (x, y0, -w), (x, y1, -w), (x, y1, w)]
        k.poly(q if z < 0 else q[::-1], (HP, WHITE))
        k.rail([(x+.1*z, y1, w-.2), (x+.1*z, y1, -w+.2)], 1.06, (G, WHITE), 1.4, 4, .014, .02)
        for zz in (-w*.45, w*.45):
            with k.at(x, y0, zz, 90 if z < 0 else -90):
                door(k, 0, 0)
    ladder_ways(k)


def door(k, x, z, lit=True):
    """A teak door with a round light in a white house; the frame's z looks out."""
    k.box(x-.42, .16, z, x+.42, 2.02, z+.05, (G, TEAKB), 'b')
    if k.fine:
        k.around(rect(x, .16, .84, 1.86), .07, z, .07, (G, WHITE))
        k.ngon(disc(x, 1.55, .14, 9), z+.056, 'port')
        k.box(x+.28, 1.0, z+.05, x+.35, 1.06, z+.1, 'gilt')
    k.box(x-.5, 0, z, x+.5, .16, z+.1, (G, TEAKB), 'b')


def stairs(k, x, y0, y1, z0, run, wide=.95, steep=1.):
    """An outside companion way: teak treads, white strings, brass rails. It climbs away from +z of the frame."""
    n = max(3, int(round((y1-y0)/.21)))
    i = np.arange(n if k.fine else 5)
    m = len(i)
    h, r = (y1-y0)/m, run/m
    k.boxes(np.stack([0*i+x-wide/2, y0+(i+1)*h-.05, z0-(i+1)*r, 0*i+x+wide/2, y0+(i+1)*h, z0-i*r+.04], 1), (G, TEAKB))
    for s in (-1, 1):
        k.bars([(x+s*wide/2, y0+.05, z0)], [(x+s*wide/2, y1-.05, z0-run)], .05, (G, WHITE), .26)
        k.rail([(x+s*wide/2, y0, z0), (x+s*wide/2, y1, z0-run)], .95, 'gilt' if k.fine else (G, WHITE), 1.2, 1, .02, .02)


def ladder_ways(k):
    for s, out, z, y0, y1 in ways():
        with k.at(float(X(s)), 0, z, 90*out):
            stairs(k, 0, y0, y1, 3.4, 3.25)


def ways():
    """The outside stairs: (feet, which way the foot lies: 1 forward, across, from, to)."""
    out = []
    for z in (-1, 1):
        for s, d, a, b, w in ((FORE, -1, 'c', 'b', 7.6), (POOP, 1, 'c', 'b', 7.6), (WELL, 1, 'c', 'b', 8.6), (AFT, -1, 'c', 'b', 8.6), (700., -1, 'b', 'a', 5.4), (688., -1, 'a', 'boat', 5.4)):
            out.append((s, d, z*w, float(Y(a, s-d*3.4/FT))+.03, float(Y(b, s))+.05))
    return out


# ---------------------------------------------------------------------------------------------------- the white houses
def walls(k, a, b, w, y0, y1, windows=(), doors=(), m=(G, WHITE), light=False, roof=None, over=.12, ends=True, sides=(1, -1), gaps=(), hole=None):
    """A deckhouse from a to b (feet), w metres to either hand. windows: rows of (first, last, every (feet), width, height, sill).

    gaps: doorways that stand open: (feet, width, height, side). hole: an opening in the roof."""
    xa, xb = float(X(a)), float(X(b))
    r = np.random.default_rng(int(a*7+b))
    tops, y1 = (y1 if isinstance(y1, tuple) else (y1, y1)), np.max(y1)          # under a deck with sheer a wall is higher at one end
    for z in sides:
        with k.at(0, 0, 0, 0 if z > 0 else 180):
            l, h = (xb, xa) if z > 0 else (-xa, -xb)
            zz = w
            ways = [(float(X(s))*(1 if z > 0 else -1), ww, hh) for s, ww, hh, side in gaps if side == z]
            if not light:
                k.plate([(l, y0), (h, y0), (h, tops[z < 0]), (l, tops[z > 0])], [rect(x, y0+.002, ww, hh) for x, ww, hh in ways], zz-.1, zz, m)
            for x, ww, hh in ways if not light else ():
                if k.fine:                                  # its leaf laid back against the wall
                    k.around(rect(x, y0, ww, hh), .07, zz, .06, (G, TEAKB))
                    k.box(x+ww/2+.08, y0+.12, zz+.06, x+ww/2+.08+min(ww, 1.), y0+hh, zz+.11, (G, TEAKB))
                    k.ngon(disc(x+ww/2+.08+min(ww, 1.)/2, y0+1.55, .14, 9), zz+.116, 'port')
                else:
                    k.box(x-ww/2, y0, zz, x+ww/2, y0+hh, zz+.05, (G, TEAKB), 'b')
            for s0, s1, step, ww, hh, sill in windows:
                for s in np.arange(s0, s1+.01, step):
                    x = float(X(s))*(1 if z > 0 else -1)
                    if any(abs(s-d) < 3. for d in doors):
                        continue
                    lit = r.random() < .85
                    o = disc(x, y0+sill+hh/2, ww/2, 10 if k.fine else 6) if hh == ww else rect(x, y0+sill, ww, hh)
                    if light:
                        if lit:
                            k.ngon(o, zz+.026, ('port', WARM[r.integers(4)]))
                        continue
                    k.ngon(o, zz+.014, 'port')
                    if k.fine:
                        k.around(o, .055, zz, .035, (G, TEAKB) if hh != ww else 'steel')
                        if hh > 1.1:
                            k.box(x-ww/2, y0+sill+hh*.68, zz+.014, x+ww/2, y0+sill+hh*.68+.05, zz+.035, (G, TEAKB), 'b')
                            if ww > 1.2:
                                k.box(x-.025, y0+sill, zz+.014, x+.025, y0+sill+hh, zz+.035, (G, TEAKB), 'b')
            for d in doors if not light else ():
                with k.at(float(X(d))*(1 if z > 0 else -1), y0, 0):
                    door(k, 0, zz)
    if light:
        return
    if ends:
        k.poly([(xa, y0, w), (xa, y0, -w), (xa, y1, -w), (xa, y1, w)], m)
        k.poly([(xb, y0, -w), (xb, y0, w), (xb, y1, w), (xb, y1, -w)], m)
    if roof:
        q = [(xb-over, w+over), (xa+over, w+over), (xa+over, -w-over), (xb-over, -w-over)]
        k.slab(q, y1+.08, roof, holes=[hole] if hole else ())
        k.sweep(q, [(0, y1-.06), (0, y1+.09)], (G, WHITE))
        k.slab(q, y1-.06, (G, WHITE), up=False, holes=[hole] if hole else ())


def dome(k, s, y, a, b, h, light=False):
    """The glass over a grand staircase: iron ribs, opal panes; outside it a plain weather skylight."""
    n = 32 if k.fine else 14
    t = np.linspace(0, 2*math.pi, n+1)
    f = np.linspace(0, math.pi/2, 6 if k.fine else 4)
    x = float(X(s))
    g = np.array([[(x+a*math.cos(q)*math.cos(e), y+h*math.sin(e), -b*math.sin(q)*math.cos(e)) for e in f] for q in t])
    if light:
        k.sheet(g+(0, .02, 0), ('port', rgb(255, 230, 176)), around=True)
        return
    k.sheet(g, 'port', around=True)
    for i in range(0, n, 2):
        k.line(g[i]+(0, .02, 0), .06, (G, WHITE))
    for j in range(0, len(f)-1):
        k.line(g[:, j]+(0, .02, 0), .06, (G, WHITE))
    k.sheet([[(x+(a+o)*math.cos(q), yy, -(b+o)*math.sin(q)) for o, yy in ((.25, y-.5), (.25, y+.05), (0, y+.05))] for q in t], (G, WHITE), smooth=False)


HATCHES = [('1', 80., 92., 2.6), ('2', 140., 156., 3.2), ('3', 162., 172., 2.6), ('4', 733., 746., 2.7), ('5', 754., 768., 2.7), ('6', 786., 797., 2.3)]


def houses(k, light=False):
    """Boat deck, A deck and B deck: what stands on them. light: only the glow of their windows."""
    fine = k.fine
    boat, a, b = (float(Y(d)) for d in ('boat', 'a', 'b'))
    # The houses keep level; the decks under them rise a hand's breadth towards the ends.
    small, tall, bay = (.52, .74, 1.05), (.8, 1.25, .8), (1.5, 1.55, .62)
    H = 2.55
    grey = (HP, rgb(196, 194, 186))
    houses_ = [
        (199., 268., 5.4, [(207., 243., 7.2, *small), (258., 262., 7., *small)], (203., 232., 266.), H),                  # officers' quarters
        (276., 320., 5.6, [(283., 316., 6.6, .9, 1.2, .8)], (279.,), H),                         # the grand staircase
        (320., 356., 5.6, [(326., 352., 6.4, .9, 1.2, .8)], (354.,), H),                         # gymnasium, No. 2 casing
        (430., 474., 5.0, [(436., 470., 8.4, *small)], (433., 472.), H),                         # tank room, No. 3 casing
        (484., 512., 5.4, [(490., 508., 6.6, .9, 1.2, .8)], (487.,), H),                         # the after staircase
        (546., 580., 4.6, [(552., 576., 8., *small)], (549., 578.), H),                          # No. 4 casing
        (644., 676., 5.2, [(650., 672., 7.2, *small)], (647., 674.), H)]                         # second class entrance
    for s0, s1, w, win, doors, h in houses_:
        y = float(min(Y('boat', s0), Y('boat', s1)))-.05
        gaps = {199.: ((250.6, .9, 2.0, -1),), 276.: ((317., 1., 2.1, 1), (317., 1., 2.1, -1))}.get(s0, ())
        oval = [(X(298.)+3.75*math.cos(a), 2.8*math.sin(a)) for a in np.linspace(0, 2*math.pi, 25)[:-1]] if s0 == 276. and fine else None
        walls(k, s0, s1, w, y, y+h, win, doors, light=light, roof=grey, over=.18, gaps=gaps, hole=oval)
    for s0, s1, w, h in ((362., 422., 6.4, .95), (584., 632., 6.2, .95), (516., 540., 4.2, .7)):     # raised roofs of lounge, smoking room; engine light
        y = float(Y('boat', (s0+s1)/2))-.05
        if s0 == 516.:
            for z in (1, -1):
                q = [(X(s1), y+h, z*w), (X(s0), y+h, z*w), (X(s0), y+h+1.5, 0), (X(s1), y+h+1.5, 0)]
                if light:
                    k.poly([(px, py+.03, pz) for px, py, pz in (q if z > 0 else q[::-1])], ('port', rgb(190, 150, 90)))
                    continue
                k.poly(q if z > 0 else q[::-1], 'port')
                for i in range(9 if fine else 4):
                    x = X(s0)+(X(s1)-X(s0))*i/(8 if fine else 3)
                    k.bars([(x, y+h+.02, z*w)], [(x, y+h+1.52, 0)], .09, (G, WHITE))
            if not light:
                walls(k, s0, s1, w, y, y+h, roof=None)
                for x, sg in ((X(s0), 1), (X(s1), -1)):
                    p = [(x, y+h, w), (x, y+h, -w), (x, y+h+1.5, 0)]
                    k.poly(p if sg > 0 else p[::-1], (HP, WHITE))
            continue
        walls(k, s0, s1, w, y, y+h, [(s0+5, s1-5, 6.2, .9, .42, .36)], (), light=light, roof=grey, over=.1)
    for s, q in ((298., 1.), (498., .8)):
        y = float(Y('boat', s))-.05+H
        dome(k, s, y+.45, 4.0*q, 3.0*q, 1.15*q, light)
    # A deck: a long house, its walls set in behind the promenade; great bronze windows by the lounge and the smoking room
    y = float(Y('a'))
    A = [(196., 282., [(202., 276., 7., .72, 1.1, .8)], (199., 279.)), (282., 326., [(288., 298., 8., .9, 1.3, .7), (312., 322., 8., .9, 1.3, .7)], ()),
         (326., 360., [(332., 356., 7.6, *bay)], (358.,)), (360., 424., [(367., 419., 8.4, 1.75, 1.75, .5)], ()), (424., 478., [(430., 474., 7.4, .72, 1.1, .8)], (427.,)),
         (478., 520., [(484., 516., 7.6, .9, 1.3, .7)], (501.,)), (520., 580., [(526., 576., 9., .72, 1.1, .8)], (578.,)), (580., 640., [(588., 634., 8.6, 1.75, 1.75, .5)], (637.,))]
    for s0, s1, win, doors in A:
        walls(k, s0, s1, 9.5, y+.02, (float(Y('boat', s0))-.11, float(Y('boat', s1))-.11), win, doors, light=light, ends=False, gaps=((303.7, 1.4, 2.35, 1), (303.7, 1.4, 2.35, -1)) if s0 == 282. else ())
    if not light:
        for s, sg in ((196., 1), (640., -1)):
            x = float(X(s))
            h = float(Y('boat', s))-.11
            q = [(x, y, 9.5), (x, y, -9.5), (x, h, -9.5), (x, h, 9.5)]
            k.poly(q if sg > 0 else q[::-1], (HP, WHITE))
    walls(k, 640., 687., 9.5, y+.02, (float(Y('boat', 640.))-.11, float(Y('boat', 687.))-.11), [(645., 683., 5.6, 1.25, 1.75, .45)], (), light=light)           # the palm courts
    # B deck aft, open: second class walk under A deck
    walls(k, 664., 698., 8.8, float(Y('b')), (float(Y('a', 664.))-.1, float(Y('a', 698.))-.1), [(674., 690., 7.2, .8, 1.1, .8)], (669., 694.), light=light, ends=True)


def promenade(k):
    """A deck between the shell and its house: posts, a panelled front, sliding windows forward of the second funnel's after side."""
    fine = k.fine
    s, y, w = deck_edge(HOUSE, 700, 'a', 60 if fine else 20)
    top = DECK['boat']+sheer(s)-.14
    for z in (1, -1):
        for m, d, f in (((HP, WHITE), 0., z < 0), ((G, WHITE), -.08, z > 0)):                    # the side's lower part, outside and in
            g = np.stack([np.stack([X(s), y-.02, z*(w+d)], 1), np.stack([X(s), y+1.08, z*(w+d)], 1)], 1)
            k.sheet(g, m, flip=not f, smooth=False)
            g = np.stack([np.stack([X(s), top-.28, z*(w+d)], 1), np.stack([X(s), top+.16, z*(w+d)], 1)], 1)
            k.sheet(g, m, flip=not f, smooth=False)
        k.line(np.stack([X(s), y+1.1, z*(w-.04)], 1), .17, (G, TEAKB), .06)
        k.line(np.stack([X(s), top-.28, z*(w-.04)], 1), .1, (G, WHITE), .06)
        t = np.arange(HOUSE+4, 700, 9. if fine else 18.)
        yy, ww, tt = DECK['a']+sheer(t), half(t, 12.8), DECK['boat']+sheer(t)-.4
        k.bars(np.stack([X(t), yy+1.05, z*(ww-.05)], 1), np.stack([X(t), tt, z*(ww-.05)], 1), .13, (G, WHITE), .1)
        t = np.arange(HOUSE+4, SCREEN+.1, 4.5)              # the screen's frames
        yy, ww, tt = DECK['a']+sheer(t), half(t, 12.8), DECK['boat']+sheer(t)-.4
        if fine:
            k.bars(np.stack([X(t), yy+1.05, z*(ww-.03)], 1), np.stack([X(t), tt, z*(ww-.03)], 1), .09, (G, WHITE), .08)
            m = yy+1.05+(tt-yy-1.05)*.5
            k.line(np.stack([X(t), m, z*(ww-.03)], 1), .05, (G, WHITE), .05)
    # the front: the same windows across her, a little curved
    x = float(X(HOUSE))
    w0 = float(half(HOUSE, 12.8))
    zz = np.linspace(-w0, w0, 17 if fine else 9)
    c = x+.9*(1-(zz/w0)**2)
    y0, y1 = float(Y('a', HOUSE)), float(Y('boat', HOUSE))-.14
    for a, b in ((y0-.05, y0+1.08), (y1-.28, y1+.16)):
        for d, f in ((0., True), (-.08, False)):
            k.sheet(np.stack([np.stack([c+d, 0*c+a, zz], 1), np.stack([c+d, 0*c+b, zz], 1)], 1), (HP, WHITE), flip=f, smooth=False)
    k.bars(np.stack([c, 0*c+y0+1., zz], 1), np.stack([c, 0*c+y1-.2, zz], 1), .1, (G, WHITE))
    k.line(np.stack([c, 0*c+y0+1.1, zz], 1), .17, (G, TEAKB), .06)
    # B deck's front over the well: a plain bulkhead with doors and lights
    x = float(X(WELL))
    w0 = float(half(WELL, 12.8))
    zz = np.linspace(-w0, w0, 11 if fine else 5)
    c = x+.5*(1-(zz/w0)**2)
    ya, yb = float(Y('c', WELL)), float(Y('a', WELL))
    k.sheet(np.stack([np.stack([c, 0*c+ya, zz], 1), np.stack([c, 0*c+yb+.02, zz], 1)], 1), (HP, WHITE), flip=True, smooth=False)
    q = np.r_[np.c_[c, zz], [(X(HOUSE), w0), (X(HOUSE), -w0)]]
    k.slab(q, yb+.03, 'teak')
    k.rail(np.stack([c, 0*c+yb, zz], 1), 1.06, (G, WHITE), 1.4, 4, .014, .02)
    for z in np.linspace(-w0+2, w0-2, 9):
        for y in (float(Y('c', WELL))+1.5, float(Y('b', WELL))+1.35):
            with k.at(x+.5*(1-(z/w0)**2), y, z, 90):
                k.ngon(disc(0, 0, .19, 9 if fine else 5), .02, 'port')
                if fine:
                    k.around(disc(0, 0, .19, 9), .05, 0, .03, 'steel')
    for z in (-6., 6.):
        with k.at(x+.42, float(Y('c', WELL)), z, 90):
            door(k, 0, 0)
    x = float(X(AFT))                                       # and her after end on B and C
    w0 = float(half(AFT, 12.8))
    k.poly([(x, float(Y('c', AFT)), -w0), (x, float(Y('c', AFT)), w0), (x, float(Y('b', AFT)), w0), (x, float(Y('b', AFT)), -w0)], (HP, WHITE))
    k.rail([(x, float(Y('b', AFT)), -w0), (x, float(Y('b', AFT)), w0)], 1.06, (G, WHITE), 1.4, 4, .014, .02)
    for s0, d in ((700., 'a'), (688., 'boat')):
        w0 = float(half(s0, 12.8))
        k.rail([(X(s0), float(Y(d, s0)), -w0+.1), (X(s0), float(Y(d, s0)), w0-.1)], 1.06, (G, WHITE), 1.4, 4, .014, .02)
    # posts of B deck's open walk
    x, w0, y = float(X(WALK)), float(half(WALK, 12.8)), float(Y('b', WALK))
    for z in (1, -1):
        q = [(x, y, z*8.8), (x, y, z*w0), (x, y+2.72, z*w0), (x, y+2.72, z*8.8)]
        k.poly(q if z < 0 else q[::-1], (G, WHITE))
        with k.at(x, y, z*10.6, -90):
            door(k, 0, 0)
    s, y, w = deck_edge(WALK+4, 700., 'b', 5)
    for z in (1, -1):
        k.bars(np.stack([X(s), y, z*(w-.05)], 1), np.stack([X(s), y+2.7, z*(w-.05)], 1), .12, (G, WHITE))


SCREEN = 392.                                               # where the glass of A deck ends


def screen(k):
    """The panes themselves: one sees through them (mesh flag 8)."""
    t = np.arange(HOUSE+4, SCREEN+.1, 4.5 if k.fine else 18.)
    y0, y1, w = DECK['a']+sheer(t)+1.1, DECK['boat']+sheer(t)-.42, half(t, 12.8)-.03
    for z in (1, -1):
        k.sheet(np.stack([np.stack([X(t), y0, z*w], 1), np.stack([X(t), y1, z*w], 1)], 1), 'carglass', smooth=False, two=True)
    x, w0 = float(X(HOUSE)), float(half(HOUSE, 12.8))
    zz = np.linspace(-w0, w0, 17 if k.fine else 5)
    c = x+.9*(1-(zz/w0)**2)
    k.sheet(np.stack([np.stack([c, 0*c+float(Y('a', HOUSE))+1.1, zz], 1), np.stack([c, 0*c+float(Y('boat', HOUSE))-.42, zz], 1)], 1), 'carglass', smooth=False, two=True)
    b = bridge_plan()
    k.sheet([[(px, b['y']+h, pz) for h in (1.12, 2.1)] for px, pz in b['front']], 'carglass', smooth=False, two=True)


def bridge_plan():
    y = float(Y('boat', 190.))
    w = 4.6                                                 # the closed middle; the wings are open
    zz = np.linspace(-w, w, 10)
    x = float(X(186.5))+.35*(1-(zz/w)**2)
    return dict(y=y, w=w, front=list(zip(x, zz)), back=float(X(198.)), wing=float(half(192., 12.8))+.35)


def bridge(k):
    """The navigating bridge: glass in the middle, open wings to a cab on either side, the wheelhouse behind it."""
    fine = k.fine
    b = bridge_plan()
    y, w = b['y'], b['w']
    white, teak_ = (G, WHITE), (G, TEAKB)
    f = np.array(b['front'])
    for h0, h1 in ((0., 1.12), (2.1, 2.62)):
        g = [[(px, y+h, pz) for h in (h0, h1)] for px, pz in f]
        k.sheet(g, white, flip=True, smooth=False)
        k.sheet([[(px-.07, a, c) for px, a, c in q] for q in g], teak_ if h0 == 0 else white, smooth=False)
    k.bars([(px, y+1.1, pz) for px, pz in f], [(px, y+2.12, pz) for px, pz in f], .1, white)
    k.line([(px, y+1.12, pz) for px, pz in f], .16, teak_, .06)
    # wings: a bulwark along the front, a weather cloth, the cabs
    x0 = float(X(186.5))
    for z in (1, -1):
        k.box(x0-.06, y, min(z*w, z*(b['wing']-1.7)), x0+.06, y+1.2, max(z*w, z*(b['wing']-1.7)), white, 'd')
        k.box(x0-.09, y+1.2, min(z*w, z*(b['wing']-1.7)), x0+.1, y+1.26, max(z*w, z*(b['wing']-1.7)), teak_)
        c = z*(b['wing']-.85)
        xm = x0-.95
        k.box(xm-1.05, y-.02, c-.95, xm+1.05, y+.04, c+.95, teak_)
        for a0, a1, turn in ((1.05, .95, 0), (.95, 1.05, 90), (1.05, .95, 180), (.95, 1.05, 270)):
            if turn == 180 and z > 0 or turn == 0 and z < 0:  # open towards the bridge
                continue
            with k.at(xm, y, c, turn):
                k.plate(rect(0, 0, 2*a0, 2.4), [rect(q, 1.12, a0*.84, .86) for q in (-a0*.48, a0*.48)], a1-.06, a1, white, back=True, open_=True, edge=True)
        k.box(xm-1.2, y+2.4, c-1.1, xm+1.2, y+2.5, c+1.1, white)
        k.box(xm-.2, y+2.5, c-.2, xm+.2, y+2.95, c+.2, white)                                    # the Morse lamp on top
        k.lathe([(.12, y+2.95), (.12, y+3.2), (0, y+3.26)], 7, 'port', (xm, 0, c))
        if z > 0:
            k.box(xm+1.05, y+.9, c+.95-.4, xm+1.35, y+1.4, c+.95, (G, rgb(30, 110, 50)))          # side lights in their screens
        else:
            k.box(xm+1.05, y+.9, c-.95, xm+1.35, y+1.4, c-.95+.4, (G, rgb(150, 26, 24)))
    # the roof over bridge and wheelhouse, rails, a standard compass's stand further aft
    q = [(b['back']-.2, w+.5), (x0+.15, w+.5)]+[(px+.35, -pz) for px, pz in f[1:-1]]+[(x0+.15, -w-.5), (b['back']-.2, -w-.5)]
    k.slab(q, y+2.72, (HP, rgb(196, 194, 186)))
    k.slab(q, y+2.6, white, up=False)
    k.sweep(q, [(0, y+2.6), (0, y+2.73)], white)
    k.rail([(px, y+2.72, pz) for px, pz in q], 1., (G, WHITE), 1.5, 3, .014, .02, closed=True)
    for z in (1, -1):
        k.bars([(x0-.1, y, z*w), (b['back'], y, z*w)], [(x0-.1, y+2.62, z*w), (b['back'], y+2.62, z*w)], .12, white)
    if fine:
        gear_bridge(k, b)


def telegraph(k, x, z, y, turn=0.):
    """An engine telegraph: brass pillar, a drum with dials, a handle."""
    with k.at(x, y, z, turn):
        n = 14 if k.fine else 7
        k.lathe([(.22, 0), (.22, .04), (.09, .12), (.065, .3), (.065, .92), (.1, .96)], n, 'gilt', cap=False)
        with k.at(0, 1.13, -.09, 0, 90):
            k.lathe([(.21, 0), (.235, .02), (.235, .16), (.21, .18), (0, .181)], n, 'gilt')
        k.ngon(disc(0, 1.13, .19, n), .096, (G, rgb(240, 236, 220)))
        for i in range(8):
            a = i*math.pi/4
            k.bars([(.06*math.cos(a), 1.13+.06*math.sin(a), .1)], [(.18*math.cos(a), 1.13+.18*math.sin(a), .1)], .012, (G, BLACK), .004, up=(0, 0, 1))
        k.bars([(0, 1.13, .12)], [(.1, 1.42, .12)], .026, 'gilt', .02)


def gear_bridge(k, b):
    y, x0 = b['y'], float(X(186.5))
    for z in (-3.6, -2.3, 2.3, 3.6):
        telegraph(k, x0-1.15, z, y+.04, 90)
    with k.at(x0-1.0, y+.04, 0, 90):                        # the binnacle and the small wheel before the wheelhouse
        k.lathe([(.26, 0), (.2, .1), (.2, .95), (.27, 1.), (.27, 1.12), (.16, 1.34), (0, 1.4)], 12, 'gilt')
    k.box(x0-.4, y+1.0, -2., x0-.12, y+1.06, 2., (G, TEAKB))
    # wheelhouse: teak, windows to the bridge, the great wheel in it
    xw = float(X(191.8))
    k.box(b['back'], y+.02, -2.3, xw, y+.05, 2.3, 'lino', 'd')
    for z0, z1 in ((-2.3, -.75), (.75, 2.3)):
        k.box(xw-.08, y, z0, xw, y+1.05, z1, (G, WHITE))
        k.box(xw-.08, y+2.05, z0, xw, y+2.6, z1, (G, WHITE))
        for z in np.linspace(z0, z1, 3):
            k.box(xw-.08, y+1.05, z-.04, xw, y+2.05, z+.04, (G, TEAKB))
    k.box(xw-.08, y+2.05, -.75, xw, y+2.6, .75, (G, WHITE))
    for z in (-2.3, 2.3):
        k.box(b['back'], y, z-.04, xw, y+2.6, z+.04, ('oak', rgb(255, 250, 240)))
    k.box(b['back']-.04, y, -2.3, b['back']+.04, y+2.6, 2.3, ('oak', rgb(255, 250, 240)))
    with k.at(xw-1.1, y+.04, 0, 90):                        # telemotor pedestal
        k.lathe([(.3, 0), (.24, .1), (.18, .3), (.18, .95), (.26, 1.05), (.2, 1.2), (0, 1.24)], 12, 'gilt')
    wheel(k, xw-1.3, y+1.12, 0)


def wheel(k, x, y, z, r=.52):
    with k.at(x, y, z, 90):
        a = np.linspace(0, 2*math.pi, 25)
        k.tube(np.stack([r*np.cos(a), r*np.sin(a), 0*a], 1), .035, (G, TEAKB), 7, closed=True)
        k.tube(np.stack([r*.62*np.cos(a), r*.62*np.sin(a), 0*a], 1), .02, 'gilt', 5, closed=True)
        a = np.arange(10)*math.pi/5
        c = np.stack([np.cos(a), np.sin(a), 0*a], 1)
        k.bars(c*.06, c*r*1.32, .032, (G, TEAKB), up=(0, 0, 1))
        k.lathe([(.09, -.06), (.09, .06), (0, .07)], 10, 'gilt')


# ---------------------------------------------------------------------------------------------------- funnels, masts, wires
def funnel(k, i):
    """An oval stack of 24 ft 6 in by 19 ft, raked: buff, black at the top, pipes before and behind. The fourth only breathes air."""
    s = FUNNELS[i]
    fine = k.fine
    n = 44 if fine else 16
    y0, top = float(Y('boat', s))+2.6, 42.75+float(sheer(s))*.4
    a, b = 24.5*FT/2, 19.*FT/2
    t = np.linspace(0, 2*math.pi, n+1)

    def ring(y, f=1., o=0.):
        c = float(X(s))-(y-y0)*RAKE
        return np.stack([c+(a*f+o)*np.cos(t), 0*t+y, -(b*f+o)*np.sin(t)], 1)
    cut = top-5.4
    ys = np.linspace(y0, cut, 9 if fine else 2)
    k.sheet(np.stack([ring(y) for y in ys], 1), (HP, BUFF), around=True)
    k.sheet(np.stack([ring(y) for y in np.linspace(cut, top, 4 if fine else 2)], 1), (HP, BLACK), around=True)
    k.sheet(np.stack([ring(top), ring(top, .955)], 1), (HP, BLACK), around=True, smooth=False)
    k.sheet(np.stack([ring(top, .955), ring(top-3.2, .955)], 1), (G, rgb(16, 15, 15)), around=True)
    k.poly(ring(top-3.1, .955)[:-1], 'rubber')
    for y, m in [(q, BUFF) for q in ys[2:-1:2]]+[(top-.5, BLACK), (cut, BLACK)] if fine else [(cut, BLACK)]:                        # hoops
        k.sheet(np.stack([ring(y-.06, 1, .0), ring(y-.06, 1, .025), ring(y+.06, 1, .025), ring(y+.06, 1, .0)], 1), (HP, m), around=True)
    k.sheet(np.stack([ring(y0-.6, 1.12), ring(y0+.55, 1.12), ring(y0+.7, 1.)], 1), (HP, WHITE), around=True, smooth=False)       # the casing's collar
    x = float(X(s))
    if i < 3:                                               # waste steam pipes, two before and one behind; whistles on the first two
        for dx, zz, h in ((a+.28, .45, top-1.2), (a+.28, -.45, top-1.2), (-a-.28, 0, top-1.2)):
            y = np.array([y0-.3, h])
            k.tube(np.stack([x+dx*np.array([1, 1])-(y-y0)*RAKE, y, [zz, zz]], 1), .17, (HP, BUFF), 9 if fine else 5)
            k.tube([(x+dx-(h-5.2-y0)*RAKE, h-5.2+.0, zz), (x+dx-(h-y0)*RAKE, h, zz)], .175, (HP, BLACK), 9 if fine else 5)
    else:
        for q in np.arange(8)*math.pi/4 if fine else ():    # cowls crowd round the last
            cowl(k, x+(a+1.1)*math.cos(q), y0-.1, (b+1.2)*math.sin(q), .3, 1.5, 180 if math.cos(q) < 0 else 0)
    if i < 2:
        c = x+a-(top-7.-y0)*RAKE
        k.box(c, top-7.6, -1.2, c+.95, top-7.5, 1.2, (G, BLACK))
        for zz, h in ((-.5, 1.1), (0, 1.35), (.5, 1.1)):
            k.lathe([(.12, 0), (.12, .3), (.2, .36), (.2, h), (.06, h+.1), (0, h+.12)], 10 if fine else 5, 'gilt', (c+.6, top-7.5, zz))
    if fine:                                                # rungs up the after side
        y = np.arange(y0+.4, top-.3, .42)
        c = x-a-(y-y0)*RAKE-.12
        k.boxes(np.stack([c-.02, y, 0*y-.9, c+.02, y+.03, 0*y-.5], 1), 'steel')
    # stays
    e = np.array([.42, .95, 1.55, 2.1, 2.7])
    e = np.r_[e, -e]
    yy = top-6.2
    c = x-(yy-y0)*RAKE
    p = np.stack([c+a*np.cos(e), 0*e+yy, b*np.sin(e)], 1)
    q = np.stack([x+(a+6.5)*np.cos(e)*.9, 0*e+float(Y('boat', s))+.1, np.sign(e)*np.minimum(np.abs((b+7.)*np.sin(e))+1.5, 12.4)], 1)
    k.bars(p, q, .035 if fine else .05, (G, STEELC))


def cowl(k, x, y, z, r, h, turn=0., m=(G, WHITE)):
    """A ventilator with its mouth to z turned by turn, red inside."""
    n = 14 if k.fine else 7
    with k.at(x, y, z, turn+90):
        k.lathe([(r*1.15, 0), (r, .1), (r, h)], n, m, cap=False)
        a = np.linspace(0, math.pi/2, 5 if k.fine else 3)
        c = np.stack([0*a, h+r*1.1*np.sin(a), r*1.1*(1-np.cos(a))], 1)
        k.tube(c, r*(1+.55*a/(math.pi/2)), m, n, cap=False)
        e = c[-1]
        k.ngon(disc(0, e[1], r*1.5, n), e[2]-.0, (G, rgb(120, 30, 26)))


def masts(k):
    """Steel to the hounds, teak above; crow's nest, cargo boom, stays and the wires of the wireless between them."""
    fine = k.fine
    n = 14 if fine else 6
    top = {}
    for s, y0, h in ((116., float(Y('b', 116.)), 62.2), (702., float(Y('a', 702.)), 62.2)):
        x = float(X(s))
        k.tube([(x-(y-y0)*.125, y, 0) for y in (y0-.3, 31.)], [.46, .36], (G, MAST), n)
        k.tube([(x-(y-y0)*.125, y, 0) for y in (31., 47., h)], [.33, .24, .09], (G, MAST), n)
        k.lathe([(.14, h), (.14, h+.12), (0, h+.2)], 8, 'gilt', (x-(h-y0)*.125, 0, 0))
        top[s] = (x-(h-y0)*.125, h)

        def at(y, x=x, y0=y0):
            return np.array([x-(y-y0)*.125, y, 0])
        a, b = [], []
        for z in (1, -1):                                   # shrouds with ratlines on the fore mast
            for i in range(6):
                a.append(at(38.5)+(0, 0, z*.2))
                q = s+4+i*3.2
                b.append((float(X(q)), float(Y('b', q)) if s < 400 else float(Y('a', q)), z*(float(half(q, 12.8))-.25)))
            if s < 400 and fine:
                p, r = np.array(a[-6:]), np.array(b[-6:])
                for f in np.arange(.04, .62, .022):
                    c = r+(p-r)*f
                    k.line(c[[0, 2, 4, 5]], .016, 'steel')
        k.bars(a, b, .04 if fine else .06, (G, STEELC))
        for y in (31., 38.5, 47.):
            c = at(y)
            k.lathe([(.4, y-.12), (.42, y), (.4, y+.12)], n, (G, BLACK), (c[0], 0, 0), cap=False)
    x = float(X(116.))
    y0 = float(Y('b', 116.))
    c = x-(28.6-y0)*.125                                    # the nest, 29 m up on the fore side
    k.lathe([(.35, 28.1), (.72, 28.5), (.75, 29.7), (.8, 29.75), (.8, 29.82), (.7, 29.82), (.7, 28.6), (0, 28.6)], 16 if fine else 8, (G, WHITE), (c+.95, 0, 0), cap=False)
    k.lathe([(.05, 30.6), (.17, 30.65), (.16, 30.9), (.05, 31.)], 10, 'gilt', (c+.55, 0, 0))    # the bell over it
    k.tube([(x+.5-.3, y0+3.4, 0), (float(X(156.)), y0+9.5, 0)], [.2, .13], (G, MAST), 10 if fine else 5)                      # the boom for motor cars
    k.bars([(float(X(156.)), y0+9.5, 0), (float(X(156.)), y0+9.5, 0)], [(x-(36.-y0)*.125, 36., 0), (float(X(150.)), y0+1.5, 0)], .04, (G, STEELC))
    f, m = top[116.], top[702.]
    stays = [((f[0], f[1]-9, 0), (X(4.), float(Y('b', 4.))+1.2, 0)), ((f[0]+2, 38.5, 0), (X(30.), float(Y('b', 30.)), 0)), ((f[0]+3, 38.5, 0), (X(200.), 21.3, 0)),
             ((m[0]+4, 38.5, 0), (X(640.), 21.2, 0)), ((m[0], m[1]-8, 0), (X(868.), float(Y('b', 868.))+.2, 3.)), ((m[0], m[1]-8, 0), (X(868.), float(Y('b', 868.))+.2, -3.))]
    k.bars([p for p, _ in stays], [q for _, q in stays], .045, (G, STEELC))
    # the aerial: two wires on spreaders from mast head to mast head, two leads down to the wireless room
    ya = 60.6
    for z in (-1., 1.):
        a, b = np.array([f[0]-1.2, ya, z]), np.array([m[0]+1.2, ya, z])
        t = np.linspace(0, 1, 26 if fine else 7)[:, None]
        k.line(a+(b-a)*t-np.array([0, 2.3, 0])*4*t*(1-t), .02 if fine else .05, (G, STEELC))
        q = a+(b-a)*.34-np.array([0, 2.05, 0])
        k.bars([q], [(X(262.), 21.4, z*.4)], .02 if fine else .04, (G, STEELC))
    for p in (f, m):
        c = p[0]+(-1.2 if p is f else 1.2)
        k.bars([(c, ya, -1.4)], [(c, ya, 1.4)], .08, (G, MAST))
        k.bars([(p[0], ya+.9, 0)]*2, [(c, ya, -1.1), (c, ya, 1.1)], .02, (G, STEELC))
    # signal halyards from the after end of the bridge, the ensign staff with its flag, one red ensign's worth of cloth in blue
    x = float(X(880.))
    y = float(Y('b', 880.))
    k.tube([(x, y, 0), (x-1.7, y+8.6, 0)], [.09, .05], (G, WHITE), 8 if fine else 4)
    flag(k, x-1.65, y+8.3, 0, 3.6, 1.9)


def flag(k, x, y, z, long, high):
    """The blue ensign, hanging in a light air."""
    n = 12 if k.fine else 5

    def patch(u0, u1, v0, v1, m, lift=0.):
        t = np.linspace(u0, u1, max(2, int(n*(u1-u0))+1))
        g = [[(x-long*q*.86, y-high*(1-v)-long*q*q*.34, z+.16*math.sin(q*7.5)*q) for v in (v0, v1)] for q in t]
        for s in (1, -1):
            k.sheet([[(a, b, c+lift*s) for a, b, c in w] for w in g], ('cloth', m), flip=s < 0, smooth=True)
    patch(0, 1, 0, 1, rgb(26, 40, 96))
    white, red = rgb(232, 230, 222), rgb(186, 28, 36)
    patch(0, .5, .69, .81, white, .012)
    patch(.21, .29, .5, 1., white, .012)
    patch(0, .5, .715, .785, red, .02)
    patch(.23, .27, .5, 1., red, .02)


# ---------------------------------------------------------------------------------------------------- what stands on deck
def lifeboat(k, kind='boat'):
    """boat: 30 ft, one of fourteen; cutter: 25 ft; folding: an Engelhardt, a raft with canvas sides. White, clinker built, under a cover."""
    from boats import Hull, shell, strake
    white, wood = (G, rgb(236, 234, 226)), (G, rgb(150, 98, 56))
    if kind == 'folding':
        h = Hull(8.36, 2.44, .28, (.34, .28, .34), .1, .5, .5, 1.6, 3., .04, .04, .7, .6)
        shell(k, h, [(wood, None)], 0, ('cloth', rgb(206, 200, 180)), n=16 if k.fine else 7)
        strake(k, h, -.06, ('cloth', rgb(206, 200, 180)), .1, None, .16)
        return
    l, b, d = (9.14, 2.77, 1.22) if kind == 'boat' else (7.67, 2.18, .91)
    h = Hull(l, b, d*.42, (d*.86, d*.62, d*.9), .06, .5, .5, 1.7, 2.3, .05, .05, .8, .55)
    shell(k, h, [(white, -.12), (wood, None)], 0, None, n=20 if k.fine else 8, stem=wood)
    if k.fine:
        for q in np.linspace(.16, d*.95, 8):
            strake(k, h, q, white, .02, 14, .02)
    t = np.linspace(0, 1, 15 if k.fine else 6)              # canvas over a ridge spar
    w, y = h.half(t), h.sheer(t)
    x = h.x(t)
    ridge = y+.42*np.sin(math.pi*np.clip(t*1.02, 0, 1))**.5
    g = np.stack([np.stack([x, y+.02, -w-.02], 1), np.stack([x, ridge*.75+y*.25+.05, -w*.5], 1), np.stack([x, ridge+.05, 0*x], 1), np.stack([x, ridge*.75+y*.25+.05, w*.5], 1),
                  np.stack([x, y+.02, w+.02], 1)], 1)
    k.sheet(g, ('cloth', rgb(214, 208, 190)), flip=True)
    if k.fine:
        for q in (.2, .35, .5, .65, .8):                    # the gripes' ropes round it
            p = [h.at(q, float(h.sheer(q))-.5)*(1, 1, s) for s in (1, -1)]
            k.bars(p, [(float(h.x(q)), float(h.sheer(q))+.3, 0)]*2, .025, ('cloth', rgb(170, 150, 110)))
        a = np.linspace(.04, .96, 16)                       # the grab line in its loops
        for s in (1, -1):
            k.line([h.at(q, float(h.sheer(q))-.26-.09*(i % 2))*(1, 1, s)+(0, 0, s*.03) for i, q in enumerate(a)], .018, ('cloth', rgb(200, 190, 160)))


def davits(k, gap=7.3, out=0.):
    """A pair of Welin's quadrant davits, with the falls; x along the ship, z outboard. out: degrees swung."""
    white = (HP, WHITE)
    for x in (-gap/2, gap/2):
        with k.at(x, 0, 0):
            k.box(-.32, 0, -1.15, .32, .16, .55, white, 'd')
            for q in (-.26, .26):
                k.poly([(q, .16, .5), (q, .16, -1.1), (q, .75, -.7), (q, .95, -.15), (q, .75, .3)], white)
                k.poly([(q, .16, .5), (q, .16, -1.1), (q, .75, -.7), (q, .95, -.15), (q, .75, .3)][::-1], white)
            with k.at(0, .62, -.2, 0, out):
                a = np.linspace(0, 1, 9 if k.fine else 4)
                p = np.stack([0*a, .1+3.0*a-.35*a**4, -.35*np.sin(a*math.pi)*.8+1.15*a**2.6], 1)
                k.line(p, .15, white, .2, up=(1, 0, 0))
                e = p[-1]
                k.box(-.14, e[1]-.42, e[2]-.1, .14, e[1]-.06, e[2]+.1, (G, TEAKB))
                k.bars([(-.05, e[1]-.4, e[2]), (.05, e[1]-.4, e[2])], [(-.05, e[1]-1.35, e[2]), (.05, e[1]-1.35, e[2])], .025, ('cloth', rgb(190, 170, 120)))
            k.lathe([(.1, .16), (.06, .24), (.06, .62), (.12, .68)], 8 if k.fine else 4, (G, TEAKB), (.5, 0, -.75))
            k.lathe([(.32, 0), (.34, .02), (.3, .3), (.05, .34)], 12 if k.fine else 6, ('cloth', rgb(196, 178, 134)), (.62, 0, -.1), cap=False)


def chocks(k):
    """A boat on its keel blocks at the deck's edge, with its davits."""
    for x in (-2.2, 2.2):
        k.box(x-.18, 0, -1.0, x+.18, .3, 1.0, (G, TEAKB), 'd')
        for s in (-1, 1):
            k.box(x-.1, .3, s*.72-.12, x+.1, .66, s*.72+.12, (G, TEAKB))
    with k.at(0, .82, 0):
        lifeboat(k)
    with k.at(0, 0, .1):
        davits(k)


def cutter(k):
    """The emergency boat, slung out over the side day and night."""
    with k.at(0, .75, 1.95):
        lifeboat(k, 'cutter')
    with k.at(0, 0, .1):
        davits(k, 6.2, 20.)


def crane(k):
    """An electric deck crane, two and a half tons."""
    m = (G, WHITE)
    n = 16 if k.fine else 8
    k.lathe([(1.05, 0), (1.05, .18), (.8, .24), (.7, 1.6), (.95, 1.7), (.95, 1.85)], n, m, cap=False)
    k.box(-.75, 1.85, -1.3, .75, 3.1, .9, m, 'd', bevel=.08)
    for x in (-.45, .45):
        k.bars([(x, 2.1, .8)], [(x*.25, 7.6, 5.4)], .16, m, .24)
    f = np.linspace(.12, .9, 7)
    a, b = np.array([-.45, 2.1, .8]), np.array([-.11, 7.6, 5.4])
    c, d = a*(-1, 1, 1), b*(-1, 1, 1)
    k.bars(a+(b-a)*f[:, None], c+(d-c)*f[:, None], .08, m)
    k.bars([(0, 3.1, -.9)], [(0, 7.6, 5.4)], .04, 'steel')
    k.bars([(0, 7.55, 5.4)], [(0, 2.6, 5.4)], .035, 'steel')
    k.lathe([(.12, 2.2), (.16, 2.45), (.05, 2.62)], 8, (G, BLACK), (0, 0, 5.4))


def bench(k):
    """A slatted deck bench on iron feet."""
    for x in (-.75, .75):
        k.line([(x, 0, .25), (x, .42, .2), (x, .42, -.2), (x, 0, -.28)], .05, (G, BLACK), .05, up=(1, 0, 0))
        k.line([(x, .42, -.2), (x, .92, -.36)], .05, (G, BLACK), .05, up=(1, 0, 0))
    for z in np.linspace(-.17, .2, 5):
        k.box(-.92, .42, z-.035, .92, .455, z+.035, (G, rgb(170, 116, 66)))
    for i in range(4):
        y, z = .52+.11*i, -.24-.035*i
        k.box(-.92, y, z-.015, .92, y+.075, z+.015, (G, rgb(170, 116, 66)))


def chair(k):
    """A steamer chair in cane and teak, a rug on it."""
    m = (G, rgb(150, 100, 58))
    for x in (-.27, .27):
        k.line([(x, .32, .95), (x, .34, .1), (x, .86, -.52)], .045, m, .05, up=(1, 0, 0))
        k.bars([(x, 0, .55), (x, 0, -.45), (x, .55, .15)], [(x, .34, .1), (x, .55, -.05), (x, .56, -.3)], .04, m)
        k.bars([(x, 0, .55)], [(x, .33, .75)], .04, m)
    k.sheet([[(x, y, z) for y, z in ((.33, .95), (.35, .1), (.85, -.51))] for x in (-.25, .25)], ('cloth', rgb(196, 170, 120)), two=True, smooth=False)
    k.sheet([[(x, y+.02, z) for y, z in ((.18, 1.0), (.36, .85), (.38, .12))] for x in (-.3, .3)], ('cloth', rgb(120, 36, 40)), two=True, smooth=False)


def capstan(k):
    n = 18 if k.fine else 8
    k.lathe([(.85, 0), (.85, .1), (.55, .16), (.42, .4), (.4, .95), (.62, 1.1), (.66, 1.16), (.66, 1.3), (.3, 1.36), (0, 1.37)], n, (G, BLACK))
    for i in range(8 if k.fine else 0):
        with k.at(0, 0, 0, i*45):
            k.box(-.04, .3, .38, .04, 1.05, .5, (G, BLACK))


def bitts(k):
    """A pair of bollards on one bed."""
    k.box(-1.0, 0, -.36, 1.0, .1, .36, (G, BLACK), 'd')
    for x in (-.55, .55):
        k.lathe([(.24, .1), (.22, .2), (.22, .8), (.3, .86), (.3, .95), (0, 1.)], 14 if k.fine else 7, (G, BLACK), (x, 0, 0))


def hatch(k, long=4., wide=5.2):
    """A cargo hatch: coaming, boards, tarpaulin, battens."""
    a, b = long/2, wide/2
    k.box(-a, 0, -b, a, .8, b, (G, WHITE), 'du')
    k.box(-a-.05, .74, -b-.05, a+.05, .98, b+.05, ('cloth', rgb(78, 84, 74)), 'd')
    for z in np.linspace(-b+.4, b-.4, 4) if k.fine else ():
        k.box(-a-.08, .98, z-.05, a+.08, 1.02, z+.05, 'steel')
    for x in (-a-.06, a+.03):
        k.box(x, .5, -b, x+.03, .62, b, 'steel')


def fan(k):
    """One of the electric fan houses: a steel box with a mushroom on it."""
    k.box(-.8, 0, -.8, .8, 1.5, .8, (G, WHITE), 'd', bevel=.05)
    k.lathe([(.5, 1.5), (.5, 1.75), (.85, 1.85), (.8, 2.05), (0, 2.2)], 14 if k.fine else 7, (G, WHITE))


def forecastle(k):
    """Anchor crane, the spare anchor, capstans, chains, breakwater, the bell on its mast."""
    fine = k.fine
    y = lambda s: float(Y('b', s))+.1                       # noqa: E731
    with k.at(float(X(14.)), y(14.), 0, 90):                # the crane at the stem
        k.lathe([(.7, 0), (.7, .15), (.45, .3), (.4, 2.4), (.2, 2.6)], 14 if fine else 7, (HP, WHITE))
        for x in (-.22, .22):
            k.bars([(x, 1.2, .3)], [(x*.3, 4.4, 4.3)], .16, (HP, WHITE), .26)
        k.bars([(0, 2.6, 0)], [(0, 4.4, 4.3)], .06, 'steel')
    with k.at(float(X(29.)), y(29.), 0):                    # fifteen and a half tons, lying on deck
        k.box(-2.4, .25, -.22, 1.4, .65, .22, (HP, BLACK))
        k.box(-3.0, .1, -1.7, -2.3, .8, 1.7, (HP, BLACK))
        for z in (-1, 1):
            k.poly([(-2.3, .45, z*1.7), (-2.3, .45, z*1.05), (-.9, .4, z*1.3)][::-z], (HP, BLACK))
            k.bars([(-2.6, .45, z*1.4)], [(-1., .42, z*1.3)], .4, (HP, BLACK))
        k.boxes([(-1.4, 0, -.8, -1.1, .25, .8), (.8, 0, -.8, 1.1, .25, .8)], (G, TEAKB))
    for z in (-1, 1):
        with k.at(float(X(50.)), y(50.), z*3.0):
            capstan(k)
        with k.at(float(X(66.)), y(66.), z*2.2):            # cable holder
            k.lathe([(1.05, 0), (1.05, .12), (.8, .2), (.78, .5), (1.0, .62), (1., .7), (.4, .8), (0, .82)], 20 if fine else 8, (HP, BLACK))
        a, b = np.array([X(40.), y(40.)+.12, z*1.9]), np.array([X(64.), y(64.)+.35, z*1.5])     # the cable, link by link
        n = int(np.linalg.norm(b-a)/.42) if fine else 4
        for i in range(n):
            c, e = a+(b-a)*i/n, a+(b-a)*(i+1)/n
            if i % 2:
                k.bars([c], [e+(e-c)*.25], .34, (HP, BLACK), .1)
            else:
                k.bars([c], [e+(e-c)*.25], .1, (HP, BLACK), .3)
        with k.at(float(X(40.)), y(40.), z*1.9):
            k.lathe([(.6, 0), (.55, .2), (.3, .22), (.3, .05)], 14 if fine else 7, (HP, BLACK), cap=False)
        for s, w in ((20., 2.6), (74., 7.2), (112., 8.9)):
            with k.at(float(X(s)), y(s), z*w, 8*z):
                bitts(k)
        for s in (58., 100.):
            cowl(k, float(X(s)), y(s), z*(5.4 if s < 80 else 4.4), .32, 1.3, 0)
        q = [(X(76.), y(76.), 0), (X(84.5), y(84.), z*8.4)]
        g = [[(p[0]+d*.25, p[1]+d, p[2]) for d in (-.2, 1.05)] for p in q]
        k.sheet(g, (HP, WHITE), two=True, smooth=False)     # breakwater
        for f in (.15, .4, .65, .9) if fine else ():
            p = np.array(q[0])+(np.array(q[1])-q[0])*f
            k.bars([p+(-.9, 0, 0)], [p+(.2, .85, 0)], .06, (HP, WHITE), .05)
    with k.at(float(X(121.)), y(121.), 3.2):
        fan(k)
    with k.at(float(X(121.)), y(121.), -3.2):
        fan(k)


def docking_bridge(k):
    """Across the poop on stilts, open but for a rail: from here an officer brings her stern in."""
    s = 806.
    x, y = float(X(s)), float(Y('b', s))
    w = float(half(s, 12.8))+.3
    k.box(x-1., y+2.6, -w, x+1., y+2.7, w, 'teak')
    k.box(x-1.05, y+2.45, -w, x+1.05, y+2.6, w, (HP, WHITE), 'u')
    for z in (-w+.6, -w*.5, 0, w*.5, w-.6):
        for d in (-.9, .9):
            k.bars([(x+d, y, z)], [(x+d, y+2.5, z)], .12, (HP, WHITE))
    k.rail([(x-1., y+2.7, -w), (x+1., y+2.7, -w), (x+1., y+2.7, w), (x-1., y+2.7, w)], 1.06, (G, WHITE), 1.4, 3, .014, .02, closed=True)
    if k.fine:
        telegraph(k, x+.4, 1.6, y+2.7, -90)
        telegraph(k, x+.4, -1.6, y+2.7, -90)
        with k.at(x+.3, y+2.7, 0, -90):
            k.lathe([(.26, 0), (.2, .1), (.2, .95), (.27, 1.), (.27, 1.12), (.16, 1.34), (0, 1.4)], 12, 'gilt')
        wheel(k, x-.4, y+3.75, 0, .55)
    with k.at(x, 0, 3.4, 90):
        stairs(k, 0, y, y+2.7, 4.2, 3.2, .8)


def compass_platform(k):
    """Amidships, as far from iron as they could get: a railed square on legs over the lounge."""
    s = 393.
    x, y = float(X(s)), float(Y('boat', s))+.95
    k.box(x-1.7, y+2.6, -1.5, x+1.7, y+2.7, 1.5, 'teak')
    for a in (-1.5, 1.5):
        for z in (-1.3, 1.3):
            k.bars([(x+a, y, z)], [(x+a, y+2.6, z)], .11, 'gilt')
    k.rail([(x-1.7, y+2.7, -1.5), (x+1.7, y+2.7, -1.5), (x+1.7, y+2.7, 1.5), (x-1.7, y+2.7, 1.5)], 1.0, 'gilt', 1.2, 3, .014, .02, closed=True)
    with k.at(x, y+2.7, 0, 90):
        k.lathe([(.3, 0), (.22, .1), (.22, .95), (.3, 1.), (.3, 1.12), (.18, 1.34), (0, 1.42)], 14 if k.fine else 7, 'gilt')
    with k.at(x-1.7, 0, 0, -90):
        stairs(k, 0, y, y+2.7, 3.3, 3.2, .7)


# x (feet), side, how many
BOATS = [(213., 'cutter'), (249., 'boat'), (283., 'boat'), (317., 'boat'), (537., 'boat'), (572., 'boat'), (607., 'boat'), (642., 'boat')]


def deck_lamps():
    """(x, y, z) of the lamps under the decks and on the houses, and what they are there for: also where LAMP puts light."""
    out = []
    for s in np.arange(200., 690., 26.):
        for z in (1, -1):
            out.append((float(X(s)), float(Y('boat', s))-.22, z*11.8, 'a'))
    for s in (205., 236., 270., 300., 332., 360., 438., 470., 492., 552., 578., 650., 672.):
        for z in (1, -1):
            out.append((float(X(s)), float(Y('boat', s))+2.3, z*5.75, 'boat'))
    for s in (672., 694., 716.):
        for z in (1, -1):
            out.append((float(X(s)), float(Y('a', s))-.24, z*11., 'b'))
    for s, d in ((132., 'c'), (174., 'c'), (732., 'c'), (772., 'c'), (108., 'b'), (822., 'b'), (806., 'b'), (850., 'b')):
        out.append((float(X(s)), float(Y(d, s))+2.4, 0. if s in (108., 822., 850.) else 4., 'c'))
    return out


def lamps(k):
    """Bulbs in their cages, the masthead light, red and green on the bridge, white at the stern."""
    p = np.array([q[:3] for q in deck_lamps()])
    r = .08 if k.fine else .16
    k.boxes(np.c_[p-r, p+r], ('port', rgb(255, 226, 160)))
    b = bridge_plan()
    x = float(X(186.5))+.42
    for z, c in ((1, rgb(60, 255, 130)), (-1, rgb(255, 50, 36))):
        k.box(x-.1, b['y']+1., z*(b['wing']+.1)-.12, x+.14, b['y']+1.3, z*(b['wing']+.1)+.12, ('port', c))
    y0 = float(Y('b', 116.))
    k.box(float(X(116.))-(36.-y0)*.125+.35, 35.8, -.16, float(X(116.))-(36.-y0)*.125+.65, 36.2, .16, ('port', rgb(255, 244, 214)))
    k.box(float(X(882.))-.1, float(Y('b', 880.))+1.1, -.12, float(X(882.))+.1, float(Y('b', 880.))+1.35, .12, ('port', rgb(255, 244, 214)))


def fittings(k):
    """Everything that is set down on her decks many times over; in the city these are things of their own."""
    for build, rows in spots().items():
        for x, y, z, turn in rows:
            with k.at(x, y, z, turn):
                build(k)


def spots():
    """build function: [(x, y, z, turn)]."""
    out = {f: [] for f in (chocks, cutter, crane, bench, hatch, fan, bitts, capstan, vent, tall_vent)}
    for s, kind in BOATS:
        for z in (1, -1):
            w = float(half(s, 12.8))
            y = float(Y('boat', s))+.02
            out[cutter if kind == 'cutter' else chocks].append((float(X(s)), y, z*(w-(1.0 if kind == 'cutter' else 1.45)), 0 if z > 0 else 180))
    for n, a, b, w in HATCHES:
        s = (a+b)/2
        out[hatch].append((float(X(s)), float(Y('c' if n in '2345' else 'b', s))+.08, 0, 0))
    for s, z, d, turn in ((154., 9.2, 'c', 60), (154., -9.2, 'c', 120), (690., 10., 'a', 60), (690., -10., 'a', 120), (750., 8.2, 'c', -60), (750., -8.2, 'c', -120), (781., 3.9, 'b', -60), (781., -3.9, 'b', -120)):
        out[crane].append((float(X(s)), float(Y(d, s))+.05, z, turn))
    for s in (272., 330., 350., 372., 400., 420., 486., 508., 590., 620., 660., 680.):
        for z in (1, -1):
            out[bench].append((float(X(s)), float(Y('boat', s))+.06, z*(7.3 if s < 640 else 6.2), 0 if z > 0 else 180))
    for s in (800., 818., 832., 846.):
        for z in (1, -1):
            out[bench].append((float(X(s)), float(Y('b', s))+.1, z*1.2, 0 if z > 0 else 180))
    for s, z in ((348., 3.4), (348., -3.4), (440., 7.2), (468., -7.2), (520., 6.8), (536., -6.8), (640., 0.)):
        out[fan].append((float(X(s)), float(Y('boat', s))+(2.6 if s == 348. else .05), z, 0))
    for s, z in ((206., 0.), (216., 2.6), (216., -2.6), (256., 2.8), (256., -2.8), (324., 3.6), (324., -3.6), (432., 3.4), (432., -3.4), (472., 3.2), (472., -3.2), (548., 3.), (548., -3.), (578., 3.), (578., -3.)):
        out[vent].append((float(X(s)), float(Y('boat', s))+2.58, z, 180))
    for s, z in ((362., 7.4), (362., -7.4), (424., 7.2), (424., -7.2), (514., 5.4), (514., -5.4), (542., 5.4), (542., -5.4)):
        out[tall_vent].append((float(X(s)), float(Y('boat', s))+.05, z, 0 if s < 500 else 180))
    for s, d in ((790., 'b'), (842., 'b'), (866., 'b')):
        for z in (1, -1):
            out[bitts].append((float(X(s)), float(Y(d, s))+.08, z*(float(half(s, 12.8))-1.1), 0))
    for s, z in ((836., 0.), (856., 0.), (740., 5.8), (740., -5.8)):
        out[capstan].append((float(X(s)), float(Y('b' if s > 776 else 'c', s))+.1, z, 0))
    return out


def vent(k):
    cowl(k, 0, 0, 0, .3, .9)


def tall_vent(k):
    cowl(k, 0, 0, 0, .52, 2.9)


def body(k):
    """All of her that stands still and is one of a kind."""
    hull(k)
    shell_windows(k)
    decks(k)
    houses(k)
    promenade(k)
    bridge(k)
    forecastle(k)
    docking_bridge(k)
    compass_platform(k)


def tops(k):
    for i in range(4):
        funnel(k, i)
    masts(k)


def glow(k):
    """Her lights by night, all of them: taken away when she lies dark."""
    shell_windows(k, True)
    houses(k, True)
    lamps(k)


def whole(k):
    """For the stage."""
    body(k)
    tops(k)
    glow(k)
    screen(k)
    fittings(k)


whole.opts = dict(ground=False)
_ = (Hole, arch)


def docked(k):
    """For the stage: out of the water."""
    with k.at(0, 10.7, 0):
        whole(k)


docked.opts = dict(ground=False)
