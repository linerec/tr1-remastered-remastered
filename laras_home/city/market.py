"""The market in the square: its stalls and what the trades lay out on them. In metres; the front, where one buys, is +z.

'stall' is what stands there all week: posts, boards, the canvas rolled up on its rail. src/city_market.cpp puts up
'stall_top' and one of the trades on the days and at the hours of trade, and somebody behind them. A trade has two states,
as at nine in the morning and, with _late, as in the afternoon; fruit and flowers also have a winter. The pictures are
market_paint.py's. python -B -I run.py market lists the models.
"""
import math
from random import Random

import numpy as np

import kit
import market_paint as paint
import trees
from kit import M, Kit, rgb

TOP = .83                                                   # of the boards
FRONT, BACK, SIDE = .87, -.78, 1.38
GREEN, WHITE, STEEL, WOOD = ('cloth', rgb(22, 66, 36)), ('gloss', rgb(232, 232, 226)), ('metal', rgb(150, 154, 156)), ('oak', rgb(214, 196, 160))
BLUE, RED, BLACK, CREAM = ('gloss', rgb(36, 74, 128)), ('gloss', rgb(160, 30, 28)), ('gloss', rgb(24, 24, 26)), ('gloss', rgb(222, 212, 182))
NEAR = 11.                                                  # blocks: up to here every apple


# ------------------------------------------------------------------------------------------------- small shapes
def domes(k, at, size, cell, n=9, rows=4, power=2., sink=118., boxy=1.):
    """Rounded things, all alike: at: rows of x y z scale turn; size: half sizes a, h, b; cell: (left, bottom, right, top) in 'goods', seen from above. power, boxy < 1: squarer, from above and from the side."""
    at = np.asarray(at, float).reshape(-1, 5)
    if not len(at):
        return
    phi, th = np.radians(np.linspace(0, sink, rows+1)), np.linspace(0, math.tau, n+1)
    square = lambda v: np.sign(v)*np.abs(v)**(2/power)
    s, c = np.sin(phi)[:, None]**boxy, (np.sign(np.cos(phi))*np.abs(np.cos(phi))**boxy)[:, None]*np.ones(n+1)
    q = np.stack([s*square(np.cos(th)), c, s*square(np.sin(th))], -1).reshape(-1, 3)
    nn = np.stack([s*np.cos(th), c, s*np.sin(th)], -1).reshape(-1, 3)/size
    u0, v0, u1, v1 = cell
    uv = np.stack([(u0+u1)/2+q[:, 0]*(u1-u0)*.47, (v0+v1)/2-q[:, 2]*(v1-v0)*.47], 1)
    i, j = np.meshgrid(np.arange(rows), np.arange(n), indexing='ij')
    e = (i*(n+1)+j).ravel()
    tri = np.concatenate([np.stack([e, e+n+2, e+n+1], 1), np.stack([e, e+1, e+n+2], 1)[n:]])
    cs, sn, zero = np.cos(at[:, 4]), np.sin(at[:, 4]), np.zeros(len(at))
    turn = np.stack([np.stack([cs, zero, sn], 1), np.stack([zero, zero+1, zero], 1), np.stack([-sn, zero, cs], 1)], 1)
    p = np.einsum('pi,kij->kpj', q*size, turn)*at[:, 3][:, None, None]+at[:, None, :3]
    k._put(p.reshape(-1, 3), np.einsum('pi,kij->kpj', nn, turn).reshape(-1, 3), 'goods', .55+.45*np.tile(np.clip(q[:, 1]*1.4+.5, 0, 1), len(at)),
           np.tile(uv, (len(at), 1)), (tri[None]+np.arange(len(at))[:, None, None]*len(q)).reshape(-1, 3))


def flat(k, x0, z0, x1, z1, y, cell, m='goods', bulge=0., n=1, ao=1.):
    """A level piece of a picture."""
    n = n if bulge else 1
    x, z = np.meshgrid(np.linspace(x0, x1, n+1), np.linspace(z0, z1, n+1), indexing='ij')
    s, t = (x-x0)/(x1-x0), (z-z0)/(z1-z0)
    g = np.stack([x, y+bulge*(1-(2*s-1)**2)*(1-(2*t-1)**2), z], -1)
    uv = np.stack([cell[0]+(cell[2]-cell[0])*s, cell[3]-(cell[3]-cell[1])*t], -1)
    k.sheet(g, m, flip=True, smooth=bool(bulge), uv=uv, ao=ao)


def pane(k, x0, y0, x1, y1, z, cell, m='wares', two=False):
    """An upright piece of a picture, facing the front."""
    k.quads([[(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)]], m, uv=[[(cell[0], cell[1]), (cell[2], cell[1]), (cell[2], cell[3]), (cell[0], cell[3])]], two=two)


def drum(k, x, y, z, r, h, side, top, n=14, arc=1., a0=0., cut=None, m='goods'):
    """A cheese: round y, with pictures on its side and its top; arc < 1: a piece is gone and shows the inside."""
    n = n if k.fine else min(n, 7)
    t = a0+np.linspace(0, math.tau*arc, n+1)
    c, s = np.cos(t), np.sin(t)
    g = np.stack([np.stack([x+r*c, np.full(n+1, y+h*v), z-r*s], -1) for v in (0, 1)], 1)
    w = np.linspace(side[0], side[2], n+1)
    k.sheet(g, m, around=arc == 1., uv=np.stack([np.stack([w, np.full(n+1, side[1+2*v])], -1) for v in (0, 1)], 1))
    ring = np.stack([x+r*c, np.full(n+1, y+h), z-r*s], -1)
    mid = ((top[0]+top[2])/2, (top[1]+top[3])/2)
    uv = np.stack([mid[0]+c*(top[2]-top[0])*.48, mid[1]+s*(top[3]-top[1])*.48], -1)
    k._put(np.concatenate([[(x, y+h, z)], ring]), np.tile((0., 1., 0.), (n+2, 1)), m, 1., np.concatenate([[mid], uv]), [(0, i+1, i+2) for i in range(n)])
    if cut is not None:
        for i, way in ((0, 1), (n, -1)):
            q = [(x, y, z), (x+r*c[i], y, z-r*s[i]), (x+r*c[i], y+h, z-r*s[i]), (x, y+h, z)]
            e = [(cut[0], cut[1]), (cut[2], cut[1]), (cut[2], cut[3]), (cut[0], cut[3])]
            k.quads([q[::way]], m, uv=[e[::way]])


def folds(k, x0, x1, y0, y1, z, m, deep=.03, wave=.23, uv=None, two=False, seed=1):
    """A cloth that hangs."""
    n = max(2, int((x1-x0)/.055)) if k.fine else 1
    x = np.linspace(x0, x1, n+1)
    r = np.random.default_rng(seed)
    w = np.sin(x/wave*math.tau+r.random()*6)*deep+np.sin(x/wave*2.7+r.random()*6)*deep*.5 if k.fine else np.zeros(n+1)
    g = np.stack([np.stack([x, np.full(n+1, y), z+w*(1 if y == y0 else .25)], -1) for y in (y0, y1)], 1)
    if uv is not None:
        u = np.linspace(uv[0], uv[2], n+1)
        uv = np.stack([np.stack([u, np.full(n+1, v)], -1) for v in (uv[1], uv[3])], 1)
    k.sheet(g, m, uv=uv, two=two)


def card(k, x, y, z, i, w=.17):
    with k.at(x, y, z, tilt=-14):
        if k.fine:
            k.box(-.006, -.10, -.008, .006, .06, -.002, WOOD, 'db')
        pane(k, -w/2, 0, w/2, w*.62, 0, paint.uv('cards', i, 2, 4))
        if k.fine:
            k.quads([[(w/2, 0, -.001), (-w/2, 0, -.001), (-w/2, w*.62, -.001), (w/2, w*.62, -.001)]], ('cloth', rgb(214, 210, 198)))


# ------------------------------------------------------------------------------------------------- what every stall has
def shelf(k, m=GREEN, tiers=3, step=.155, deep=.45, tilt=15.):
    """Boards in steps, each leaning to the front, and the cloth before them."""
    for i in range(tiers):
        with k.at(0, TOP+.02+step*i, .62-deep*i, tilt=tilt):
            k.box(-SIDE+.03, -.012, -.215, SIDE-.03, .008, .235, m, 'd')
    for i in range(1, tiers):                               # what carries them
        k.box(-SIDE+.05, TOP, .62-deep*i-.2, SIDE-.05, TOP+step*i-.04, .62-deep*i+.19, m, 'db')
    folds(k, -SIDE-.01, SIDE+.01, .16, TOP+.01, FRONT+.03, m)


# half a thing's thickness, how much longer, how much flatter it is
SIZE = {'apple': (.038, 1., .9), 'russet': (.037, 1., .9), 'orange': (.040, 1., .95), 'lemon': (.031, 1.3, .95), 'tomato': (.033, 1., .85), 'potato': (.036, 1.35, .75), 'onion': (.038, 1., .9),
        'plum': (.022, 1.25, .95), 'strawberry': (.016, 1.2, .9), 'mushroom': (.022, 1., .75), 'sprout': (.018, 1., 1.), 'cabbage': (.095, 1., .8), 'cauliflower': (.088, 1., .75), 'lettuce': (.09, 1., .6),
        'melon': (.075, 1.15, 1.)}


PHOTO_KIND = {
    'apple': 'apples_red', 'russet': 'apples_green', 'orange': 'oranges', 'banana': 'bananas',
    'tomato': 'tomatoes', 'cucumber': 'cucumbers', 'potato': 'potatoes', 'carrot': 'carrots',
    'mushroom': 'mushrooms', 'pepper': 'peppers', 'cabbage': 'cabbage_cauliflower',
    'cauliflower': 'cabbage_cauliflower', 'lettuce': 'cabbage_cauliflower', 'sprout': 'cabbage_cauliflower',
    'onion': 'onions', 'leek': 'leeks', 'pear': 'pears', 'plum': 'plums',
    'strawberry': 'strawberries', 'melon': 'apples_green',
}
PHOTO_BEDS = {'strawberry', 'mushroom', 'pepper', 'cucumber', 'carrot', 'leek', 'pear', 'plum', 'banana'}


def tray(k, x, y, z, kind, seed, w=.49, d=.42, stock=1., tilt=15.):
    """A shallow crate of one kind, more or less full: true-scale 6x4 brightness-relief bed + 3D pieces breaking the edge."""
    r = Random(seed)
    m = r.choice(('planks', 'planks', ('gloss', rgb(38, 82, 132)), ('gloss', rgb(34, 96, 60))))
    with k.at(x, y, z, tilt=tilt, turn=r.uniform(-1.5, 1.5)):
        t, h = .012, .10
        if k.fine:
            k.boxes([(-w/2, 0, d/2-t, w/2, h*.8, d/2), (-w/2, 0, -d/2, w/2, h, -d/2+t), (-w/2, 0, -d/2, -w/2+t, h*.9, d/2), (w/2-t, 0, -d/2, w/2, h*.9, d/2)], m, 'd')
        else:
            k.box(-w/2, 0, -d/2, w/2, h*.8, d/2, m, 'dbu')
        if stock < .3:
            k.box(-w/2+t, 0, -d/2+t, w/2-t, .012, d/2-t, m, 'dlrfb', ao=.6)
            return
        a, longer, tall = SIZE.get(kind, (.04, 1., 1.))
        y0 = h*(.72 if stock > .7 else .38)
        bulge = (.036 if kind in PHOTO_BEDS else .028) * stock
        relief = (.022 if a < .06 else .028) * stock
        # Distinct non-repeating sub-crop offset & rotation per crate.
        ox = ((seed * 0.371) % 1.0)
        oy = ((seed * 0.619) % 1.0)
        rot = (seed // 3) % 4 if kind not in ('tomato', 'cucumber', 'potato', 'carrot', 'mushroom', 'pepper', 'onion', 'leek', 'pear', 'plum') else (0 if (seed % 2 == 0) else 2)
        if kind in PHOTO_KIND:
            paint.relief_bed(k, -w/2+t, -d/2+t, w/2-t, d/2-t, y0, PHOTO_KIND[kind], ox=ox, oy=oy, bulge=bulge, relief=relief, nx=6, nz=4, ao=.90, rot=rot)
        else:
            flat(k, -w/2+t, -d/2+t, w/2-t, d/2-t, y0, paint.uv('lemon'), bulge=bulge, n=5 if k.fine else 1, ao=.90)
        # Single real 3D rounded pieces breaking the crate rim & crest (leaving the crisp photograph visible beneath).
        if kind in paint.SKINS and kind not in PHOTO_BEDS and (k.fine or a > .07):
            pts = []
            if a > .07:
                # 3-4 large cabbages / cauliflowers / melons sitting proud of the bed.
                for idx in range(4 if stock > .7 else 2):
                    px = (-0.11 if idx % 2 == 0 else 0.11) + r.gauss(0, .02)
                    pz = (-0.08 if idx < 2 else 0.08) + r.gauss(0, .02)
                    pts.append((px, y0 + bulge * 0.55 + a * .22, pz, r.uniform(.92, 1.06), r.random() * 6.28))
            else:
                # 5-7 individual rounded apples/oranges/tomatoes/potatoes/onions/lemons perched along front lip & crest.
                n_edge = 7 if stock > .7 else 4
                for idx in range(n_edge):
                    ang = idx * 2.39996 + seed
                    rad = 0.25 + 0.55 * (idx / max(1, n_edge - 1))
                    px = math.cos(ang) * (w * 0.36) * rad
                    pz = (d * 0.26) if idx < 3 else math.sin(ang) * (d * 0.32) * rad
                    s, e = 2 * px / w, 2 * pz / d
                    pts.append((px, y0 + bulge * max(0., (1 - s*s)*(1 - e*e)) + a * r.uniform(.05, .28), pz, r.uniform(.92, 1.06), r.random() * 6.28))
            fine = (10, 4) if a > .05 else (8, 3)
            domes(k, pts, (a*longer, a*tall, a), paint.uv('skins', paint.SKINS.index(kind), 4), *(fine if k.fine else (5, 2)))


def scales(k, x, z, y=TOP, turn=8.):
    """A shop's scale with a crisp dial on both sides, dark bezel, bold ticks and a pan."""
    iron = ('metal', rgb(52, 56, 60))
    brass = ('gilt', rgb(192, 152, 62))
    with k.at(x, y, z, turn=turn):
        k.box(-.13, 0, -.10, .13, .07, .10, CREAM, 'd', bevel=.012)
        k.box(-.045, .07, -.03, .045, .20, .03, CREAM, 'd', bevel=.01)
        for s in (0, 180):
            with k.at(0, .33, 0, turn=s):
                n_ring = 20 if k.fine else 8
                th = np.linspace(0, math.tau, n_ring+1)[:-1]
                k.poly([(.144*math.cos(a), .144*math.sin(a), .030) for a in th], iron)
                k.poly([(.130*math.cos(a), .130*math.sin(a), .033) for a in th], WHITE)
                if k.fine:
                    a = np.arange(12)*math.tau/12
                    k.bars(np.stack([.095*np.cos(a), .095*np.sin(a), a*0+.036], 1), np.stack([.124*np.cos(a), .124*np.sin(a), a*0+.036], 1), .008, BLACK, .003)
                    k.bars(np.stack([.124*np.cos(th), .124*np.sin(th), th*0+.036], 1), np.stack([.124*np.cos(np.roll(th, -1)), .124*np.sin(np.roll(th, -1)), th*0+.036], 1), .005, brass, .002)
                    k.bars([(-.018, -.022, .039)], [(.075, .092, .039)], .012, RED, .004)
                    k.poly([(.018*math.cos(q), .018*math.sin(q), .041) for q in np.linspace(0, math.tau, 9)[:-1]], brass)
                else:
                    k.bars([(0, 0, .037)], [(.07, .09, .037)], .014, RED, .005)
        if k.fine:
            with k.at(0, .33, -.032, tilt=90):
                k.lathe([(.148, 0), (.148, .064)], 18, CREAM, cap=False)
        with k.at(.24, .09, 0):
            k.lathe([(.05, 0), (.05, .02), (.12, .03), (.15, .055), (.146, .055), (.11, .036), (0, .033)], 14 if k.fine else 6, 'chrome', cap=False)
            k.box(-.12, -.05, -.02, 0, .01, .02, CREAM)


def behind(k, seed, crates='planks', stool=True):
    """The keeper's side: spare crates, a tin for the money, bags, a stool, a flask."""
    r = Random(seed)

    def crate(x, y, z, turn):
        with k.at(x, y, z, turn=turn):
            if k.fine:
                k.boxes([(-.24, 0, -.17, -.22, .24, .17), (.22, 0, -.17, .24, .24, .17), (-.22, 0, -.17, .22, .02, .17)]
                        + [(-.24, .01+.085*i, e, .24, .075+.085*i, e+.012) for i in range(3) for e in (-.182, .17)], crates)
            else:
                k.box(-.24, 0, -.18, .24, .24, .18, crates, 'd')
    for x, z in ((-.95, -1.16), (.98, -1.2)):
        for i in range(r.randint(1, 3)):
            crate(x+r.uniform(-.03, .03), .245*i, z, r.uniform(-9, 9))
    for i in range(4):                                      # under the boards
        crate(-1.0+.62*i, 0, -.25+r.uniform(-.1, .1), r.uniform(-6, 6))
    if not k.fine:
        return
    # 1990s cash register box with crisp keypad/drawer front face.
    k.box(.58, TOP, -.72, .94, TOP+.09, -.46, ('gloss', rgb(172, 166, 148)), 'd', bevel=.006)
    k.box(.60, TOP+.09, -.70, .92, TOP+.21, -.50, ('gloss', rgb(206, 194, 152)), 'd', bevel=.008)
    tm, tuv = paint.single_uv('till_1990s')
    pane(k, .60, TOP+.005, .92, TOP+.215, -.458, tuv, m=tm)
    # Flat striped butcher/grocer apron hanging cleanly against the back-left steel frame post.
    if seed in (1, 2, 3, 4, 5):
        am, auv = paint.single_uv('apron_on_hook')
        with k.at(-1.25, 1.05, -.76, turn=14):
            pane(k, -.28, -.42, .28, .44, .01, auv, m=am, two=True)
    for i in range(4):                                      # bags on a hook
        with k.at(-1.22+.008*i, 1.36-.006*i, -.72+.012*i, turn=4*i):
            k.box(-.10, -.32, -.004, .10, 0, .004, ('cloth', rgb(196, 160, 112) if i % 2 else rgb(226, 226, 220)), 'd')
    if stool:
        k.lathe([(.15, .56), (.16, .58), (.15, .60), (0, .605)], 12, WOOD, (.1, 0, -1.55))
        a = np.arange(3)*math.tau/3
        k.bars(np.stack([.1+.17*np.cos(a), a*0, -1.55+.17*np.sin(a)], 1), np.stack([.1+.09*np.cos(a), a*0+.57, -1.55+.09*np.sin(a)], 1), .026, WOOD)
    k.lathe([(.04, 0), (.04, .22), (.034, .235), (.034, .27), (0, .275)], 10, ('gloss', rgb(150, 40, 36)), (.46, TOP, -.62))


# ------------------------------------------------------------------------------------------------- the trades
def rows_of(k, kinds, seed, stock):
    r = Random(seed)
    for i, row in enumerate(kinds):
        y, z = TOP+.03+.155*i, .62-.45*i
        for j, kind in enumerate(row):
            x = -1.08+.54*j
            full = 1. if stock >= 1 else r.choice((0., .5, .5, 1.))
            tray(k, x, y, z, kind, seed*100+i*10+j, stock=full)
            if (i+j) % 2 == 0 and full > 0:
                card(k, x+r.uniform(-.1, .1), y+.10, z+.17, (i*5+j+seed) % 8)


def bananas(k, x, y, z, seed):
    """A hand of them on a hook."""
    r = Random(seed)
    t = np.linspace(0, 1, 6 if k.fine else 3)
    for i in range(13 if k.fine else 4):
        a, d = i*2.39996, .02+.075*np.sin(t*2.6)
        k.tube(np.stack([x+math.cos(a)*d, y-.19*t, z+math.sin(a)*d], 1), [.008, .016, .018, .018, .015, .006] if k.fine else [.02, .035, .01], ('gloss', rgb(214, r.randint(168, 186), 48)), 6 if k.fine else 3)
    k.bars([(x, y-.02, z)], [(x, y+.16, z)], .008, STEEL)


def fruit(k, stock=1., winter=False):
    shelf(k)
    if winter:
        rows = [['orange', 'apple', 'pear', 'russet', 'lemon'], ['russet', 'orange', 'apple', 'plum', 'banana'], ['apple', 'pear', 'russet', 'orange', 'plum']]
    else:
        rows = [['strawberry', 'apple', 'pear', 'plum', 'orange'], ['tomato', 'lemon', 'russet', 'banana', 'apple'], ['russet', 'melon', 'orange', 'pear', 'plum']]
    rows_of(k, rows, 5 if winter else 4, stock)
    for i, x in enumerate((-.9, -.35, .3, .95) if stock >= 1 else (-.35, .95)):
        bananas(k, x, 1.95, .84, i)
    scales(k, 0, -.62)
    behind(k, 1)


def leeks(k, x, y, z, n, seed):
    r = Random(seed)
    n = n if k.fine else 3
    for i in range(n):
        with k.at(x+(i/n-.5)*.38, y+r.uniform(0, .04), z, turn=r.uniform(-4, 4)):
            k.tube([(0, 0, .18), (0, 0, .01)], [.017, .015], ('gloss', rgb(226, 228, 196)), 6 if k.fine else 3)
            k.tube([(0, 0, .01), (0, .02, -.10), (0, .01, -.20)], [.016, .028, .012], ('cloth', rgb(62, 104, 52)), 5 if k.fine else 3)


def sack(k, x, z, kind, seed):
    """Hessian, slumped, its mouth rolled down."""
    r = np.random.default_rng(seed)
    n, rows = (22, 9) if k.fine else (6, 3)
    t, h = np.meshgrid(np.linspace(0, math.tau, n+1), np.linspace(0, 1, rows), indexing='ij')
    a, b = r.random(2)*6
    wide = np.interp(h, (0, .15, .55, .82, .9, 1.), (.15, .185, .195, .165, .19, .16))
    crease = .013*np.sin(t*5+a+h*2)*np.sin(h*3.1)+.009*np.sin(t*9+b-h*5) if k.fine else 0
    y = np.interp(h, (0, .15, .55, .82, .9, 1.), (0, .05, .27, .40, .43, .38))+.012*np.sin(t*2+a)*h
    d = wide+crease
    with k.at(x, 0, z, turn=float(a)*20):
        k.sheet(np.stack([d*np.cos(t), y, -d*np.sin(t)*.9], -1), ('cloth', rgb(132, 108, 78)), around=True, two=True)
        paint.relief_bed(k, -.125, -.115, .125, .115, .345, 'potatoes' if kind == 'potato' else 'carrots', ox=(seed * 0.37) % 1.0, oy=0.2, bulge=.045, relief=.018, nx=4, nz=4, ao=.86)


def vegetables(k, stock=1.):
    shelf(k)
    rows_of(k, [['potato', 'carrot', 'tomato', 'pepper', 'onion'], ['mushroom', 'cabbage', 'cauliflower', 'cucumber', 'lettuce'], ['cauliflower', 'leek', 'pepper', 'onion', 'cabbage']], 7, stock)
    leeks(k, -.82, TOP+.50, -.36, 9, 3)
    for i, x in enumerate((-1.13, -.72, 1.1)):              # sacks before the stall
        sack(k, x, 1.10+.04*i, 'potato' if i != 1 else 'carrot', i)
    scales(k, .1, -.62)
    behind(k, 2)


def fishes(k, stock=1.):
    r = Random(9)
    full = stock >= 1
    folds(k, -SIDE-.01, SIDE+.01, .16, TOP+.01, FRONT+.03, ('cloth', rgb(222, 226, 228)), deep=.014)
    with k.at(0, TOP+.03, .87, tilt=11):
        k.box(-SIDE, 0, -1.32, SIDE, .055, 0, WHITE, 'd')
        k.box(-SIDE, .055, -.022, SIDE, .115, 0, ('chrome', rgb(206, 212, 216)), 'd')
        k.box(-SIDE, .055, -1.32, -SIDE+.022, .115, 0, WHITE, 'd')
        k.box(SIDE-.022, .055, -1.32, SIDE, .115, 0, WHITE, 'd')
        k.box(-SIDE, .055, -1.32, SIDE, .125, -1.298, WHITE, 'd')
        # Five chilled stainless-divided ice bays at exact 1:1 physical scale:
        # Left 2 bays: whole fish on ice (front/back halves, zero repeat); right 3 bays: 3-tier 0.40 m shallow shellfish pans (1:1 crisp prawns/mussels/cockles/crabs!).
        fish_bays = (
            (('fish_whole', 0.00, 0.00, 0), ('fish_whole', 0.00, 1.00, 2)),
            (('fish_whole', 1.00, 0.00, 0), ('fish_whole', 1.00, 1.00, 2)),
        )
        shell_bays = (
            (('shellfish_top', 0.00, 0.00, 0), ('shellfish_bot', 0.00, 0.00, 0), ('shellfish_top', 0.95, 0.00, 2)),
            (('shellfish_bot', 0.95, 0.00, 0), ('shellfish_top', 0.45, 0.00, 2), ('shellfish_bot', 0.45, 0.00, 0)),
            (('fish_whole',    0.45, 0.15, 1), ('shellfish_top', 0.20, 0.00, 0), ('shellfish_bot', 0.70, 0.00, 2)),
        )
        for i in range(5):
            if not full and i == 4:
                continue
            x0, x1 = -SIDE+.028+i*.542, -SIDE+.028+(i+1)*.542-.014
            if i > 0:
                k.box(x0-.014, .055, -1.29, x0, .105, -.025, ('chrome', rgb(198, 204, 208)), 'd')
            if i < 2:
                for j in range(2):
                    z0, z1 = -1.28+j*.625, -1.28+(j+1)*.625-.012
                    nm, ox, oy, rot = fish_bays[i][j]
                    paint.relief_bed(k, x0, z0, x1, z1, .076 if full else .066, nm, ox=ox, oy=oy, bulge=.028 if full else .016, relief=.022 if full else .014, nx=6, nz=4, ao=.96, rot=rot)
            else:
                for j in range(3):
                    z0, z1 = -1.28+j*.418, -1.28+(j+1)*.418-.012
                    if j > 0:
                        k.box(x0, .055, z0-.010, x1, .096, z0, ('chrome', rgb(198, 204, 208)), 'd')
                    nm, ox, oy, rot = shell_bays[i - 2][j]
                    paint.relief_bed(k, x0, z0, x1, z1, .076 if full else .066, nm, ox=ox, oy=oy, bulge=.022 if full else .014, relief=.018 if full else .012, nx=5, nz=4, ao=.96, rot=rot)
        if k.fine:
            # Fresh lemon halves tucked along the crushed ice + 3D arched mackerel breaking the top crest.
            domes(k, [(-SIDE+.26+i*.54+r.gauss(0, .05), .092, -.12+r.gauss(0, .015), 1., r.random()*6) for i in range(5)], (.034, .024, .026), paint.uv('skins', 3, 4), 8, 3)
            domes(k, [(-SIDE+.32+i*.54+r.gauss(0, .05), .095, -.74+r.gauss(0, .015), .95, r.random()*6) for i in range(4)], (.032, .022, .024), paint.uv('skins', 3, 4), 8, 3)
            # Four 3D silver mackerel proud on the left two bays so the ice silhouette breaks cleanly.
            fb = paint.uv('ice')
            fc = (fb[0]+(fb[2]-fb[0])*.39, fb[1]+(fb[3]-fb[1])*.16, fb[0]+(fb[2]-fb[0])*.48, fb[1]+(fb[3]-fb[1])*.64)
            s_m, t_m = np.meshgrid(np.linspace(0, 1, 6), np.linspace(0, 1, 4), indexing='ij')
            for fx, fz, fa in ((-1.04, -.32, 72), (-.86, -.88, 102), (-.48, -.36, 84), (-.32, -.92, 68)):
                with k.at(fx, .105, fz, turn=fa):
                    y_m = .006 + .026*np.sin(np.pi*np.clip(s_m*1.12, 0, 1))*(1-(2*t_m-1)**2)
                    k.sheet(np.stack([(s_m-.5)*.29, y_m, (t_m-.5)*.095], -1), 'goods', flip=True,
                            uv=np.stack([fc[0]+(fc[2]-fc[0])*t_m, fc[3]-(fc[3]-fc[1])*s_m], -1), smooth=True)
    # Handwritten price cards cleanly clear of the front lip.
    for i, x in enumerate((-1.06, -.52, .04, .60)):
        card(k, x, TOP+.16, .82, (0, 2, 7, 3)[i], .16)
    with k.at(-.62, 1.32, -.66):                            # the chalkboard with the day's catch
        k.box(-.36, -.03, -.014, .36, .62, 0, WOOD)
        pane(k, -.33, 0, .33, .59, .003, paint.uv('slate'))
    scales(k, .55, -.62, TOP+.25)
    for i in range(3):                                      # insulated fish boxes on the ground
        k.box(.75-.32*i, 0, 1.02, 1.02-.32*i, .17, 1.38, ('cloth', rgb(236, 240, 242)), 'd', bevel=.012)
    behind(k, 3, ('cloth', rgb(226, 232, 234)))


def baker(k, stock=1.):
    r = Random(11)
    k.box(-SIDE, TOP, BACK+.1, SIDE, TOP+.006, FRONT, ('cloth', rgb(232, 226, 214)), 'd')
    for i in range(4):
        folds(k, -SIDE+.69*i, -SIDE+.69*(i+1), .42, TOP+.01, FRONT+.03, 'wares', uv=paint.uv('check'), seed=i)
    cob, tin, loaves_p, buns_p = (paint.uv('bread', i, 2) for i in range(4))

    def some(p):
        return r.random() < (1 if stock >= 1 else p)

    def basket(x, z, w, d, h, y=TOP):
        n = 5 if k.fine else 1
        for i in range(n):
            e, a, b, t = .012*(i % 2), y+h*i/n, y+h*(i+.86)/n, .012
            k.boxes([(x-w/2-e, a, z+d/2-t, x+w/2+e, b, z+d/2+t), (x-w/2-e, a, z-d/2-t, x+w/2+e, b, z-d/2+t), (x-w/2-t, a, z-d/2, x-w/2+t, b, z+d/2), (x+w/2-t, a, z-d/2, x+w/2+t, b, z+d/2)],
                    ('oak', rgb(170, 122, 70)), 'd')
    # Tin loaves in a pile, cobs & artisan loaves in wicker baskets (true-scale 25cm loaves on 6x4 relief beds), buns/cakes on trays, baguettes upright.
    n, rows = (12, 5) if k.fine else (6, 2)
    domes(k, [(-1.12+.155*(i+j*.5), TOP+.065+.118*j, -.25, 1, .04*r.gauss(0, 1)) for j in range(3) for i in range(9-j) if some(.45)], (.066, .060, .125), tin, n, rows+1, 6., 150, .42)
    for idx, x in enumerate((-.98, -.38)):
        basket(x, .52, .52, .44, .13)
        paint.relief_bed(k, x-.24, .32, x+.24, .72, TOP+.102, 'bread_loaves', ox=0.0 if idx == 0 else 0.56, oy=0.0 if idx == 0 else 0.52, bulge=.036, relief=.026, nx=6, nz=4, ao=.98, rot=0 if idx == 0 else 2)
        # Two rounded 3D loaves breaking each basket's rim cleanly.
        if idx == 0:
            domes(k, [(x-.11, TOP+.130, .60, 1.0, .4), (x+.11, TOP+.135, .46, .96, 2.2)], (.105, .068, .105), cob, n, rows)
        else:
            domes(k, [(x+.10, TOP+.130, .61, .95, .15), (x-.12, TOP+.124, .44, .98, -.2)], (.064, .058, .118), tin, n, rows, 6., 140, .42)
    k.box(.02, TOP, .30, .66, TOP+.042, .74, WHITE, 'd')
    paint.relief_bed(k, .04, .32, .64, .72, TOP+.056, 'buns_cakes', ox=0.0, oy=0.0, bulge=.028, relief=.022, nx=6, nz=4, ao=.98)
    if k.fine:
        # Four rounded 3D glazed buns / iced cakes breaking the front edge of the pastry tray.
        domes(k, [(.14, TOP+.072, .62, .95, .2), (.32, TOP+.076, .64, 1.0, 1.1), (.52, TOP+.072, .61, .92, 2.4), (.24, TOP+.082, .44, .98, .7)], (.052, .036, .052), buns_p, 8, 3)
    basket(.98, .50, .40, .34, .22)
    paint.relief_bed(k, .80, .35, 1.16, .65, TOP+.12, 'bread_loaves', ox=0.32, oy=0.68, bulge=.02, relief=.018, nx=4, nz=4, ao=.88, rot=1)
    for i in range(9 if stock >= 1 else 4):
        with k.at(.84+.035*i, TOP+.12, .44+.03*(i % 3), roll=r.uniform(-9, 9), tilt=r.uniform(-16, -6)):
            k.tube([(0, 0, 0), (0, .20, 0), (0, .40, 0), (0, .46, 0)], [.028, .032, .030, .010], ('cloth', rgb(196, 134, 68)), 7 if k.fine else 4)
    for j in range(2):                                      # tarts, cakes, iced buns & artisan loaves behind (split left/right so 0 stretch)
        with k.at(.70, TOP+.02+.16*j, -.12-.26*j, tilt=12):
            k.box(-.60, 0, -.14, .60, .016, .14, WHITE, 'd')
            if j == 0:
                paint.relief_bed(k, -.57, -.12, -.02, .12, .024, 'buns_cakes', ox=0.45, oy=0.55, bulge=.018, relief=.016, nx=5, nz=3, ao=.92)
                paint.relief_bed(k, .02, -.12, .57, .12, .024, 'buns_cakes', ox=0.05, oy=0.78, bulge=.018, relief=.016, nx=5, nz=3, ao=.92, rot=2)
            else:
                paint.relief_bed(k, -.57, -.12, -.02, .12, .024, 'bread_loaves', ox=0.02, oy=0.72, bulge=.020, relief=.018, nx=5, nz=3, ao=.92)
                paint.relief_bed(k, .02, -.12, .57, .12, .024, 'nuts_dried_fruit', ox=0.10, oy=0.10, bulge=.018, relief=.016, nx=5, nz=3, ao=.92)
    for i, x in enumerate((-1.1, -.38, .34, .98)):
        card(k, x, TOP+.16, .80, (3, 7, 6, 3)[i])
    behind(k, 4)


def cheeses(k, stock=1.):
    r = Random(13)
    k.box(-SIDE, TOP, BACK+.1, SIDE, TOP+.006, FRONT, ('cloth', rgb(228, 230, 232)), 'd')
    for i in range(3):
        folds(k, -SIDE+.92*i, -SIDE+.92*(i+1), .36, TOP+.01, FRONT+.03, 'wares', uv=paint.uv('towel'), seed=i)
    rind, pale, blue, wedges = (paint.uv('cheese', i, 2) for i in range(4))
    full = stock >= 1
    # Realistic scale-accurate British artisan cheese wheels on oak risers (no giant tree-stump drums).
    k.box(-1.24, TOP+.006, -.36, 1.24, TOP+.024, -.02, WOOD, 'd', bevel=.005)
    drum(k, -1.00, TOP+.024, -.19, .145, .115, rind, rind)
    if full:
        drum(k, -1.00, TOP+.139, -.19, .125, .095, rind, rind)
    drum(k, -.48, TOP+.024, -.20, .140, .105, rind, pale, arc=.76 if full else .52, a0=-1.2, cut=pale)
    drum(k, .04, TOP+.024, -.19, .120, .068, pale, pale, arc=.82 if full else .48, a0=-1.4, cut=pale)
    drum(k, .48, TOP+.024, -.20, .105, .125, rind, blue, arc=.78 if full else .56, a0=-1.3, cut=blue)
    drum(k, .94, TOP+.024, -.19, .135, .085, rind, pale, arc=.84, a0=-1.3, cut=pale)
    # Front wooden cutting board with 3 distinct true-scale platters (2 cheese wedge crops + dried fruit/nuts) on 6x4 relief beds & 3D cut wedges.
    k.box(-1.26, TOP+.006, .10, 1.26, TOP+.022, .74, WOOD, 'd', bevel=.006)
    paint.relief_bed(k, -1.20, .14, -.44, .70, TOP+.026, 'cheese_wedges', ox=0.0, oy=0.0, bulge=.018 if full else .010, relief=.018, nx=6, nz=4, ao=.92)
    paint.relief_bed(k, -.38,  .14,  .38, .70, TOP+.026, 'cheese_wedges', ox=0.55, oy=0.50, bulge=.018 if full else .010, relief=.018, nx=6, nz=4, ao=.92, rot=2)
    paint.relief_bed(k,  .44,  .14, 1.20, .70, TOP+.026, 'nuts_dried_fruit', ox=0.10, oy=0.15, bulge=.018 if full else .010, relief=.016, nx=6, nz=4, ao=.92)
    for i in range(6):
        if not full and i % 2:
            continue
        c = (pale, blue, rind)[i % 3]
        drum(k, -1.04+.42*i+r.gauss(0, .01), TOP+.022, .44+r.gauss(0, .04), .115, .052, c, c, 6, .16, 1.0+r.gauss(0, .2), c)
    if k.fine:
        with k.at(.42, TOP+.006, -.54):                     # cardboard trays of free-range eggs (true scale)
            tr = 3 if full else 1
            for i in range(tr):
                k.box(-.16, .050*i, -.14, .16, .050*i+.036, .14, ('cloth', rgb(164, 158, 148)), 'd')
            paint.relief_bed(k, -.155, -.135, .155, .135, .050*tr+.002, 'eggs_trays', ox=0.1, oy=0.1, bulge=.010, relief=.012, nx=4, nz=4, ao=.92)
        for i in range(9 if full else 4):                   # honey, marmalade & chutney jars
            k.lathe([(.034, 0), (.036, .01), (.036, .075), (.030, .085), (.032, .088), (.032, .105), (0, .106)], 10, ('gloss', rgb(*((176, 104, 26), (96, 40, 24), (190, 140, 60))[i % 3])), (-.72+.09*i, TOP, -.54))
    for i, x in enumerate((-1.0, -.45, .1, .55, 1.0)):
        card(k, x, TOP+.10, .74, (7, 3, 6, 7, 1)[i], .15)
    scales(k, -.98, -.64)
    behind(k, 5)


def bucket(k, x, y, z, seed, colour, size=1.):
    r = Random(seed)
    with k.at(x, y, z, turn=r.random()*90, scale=size):
        k.lathe([(.085, 0), (.115, .25), (.122, .255), (.118, .262), (.108, .25)], 12 if k.fine else 6, colour, cap=False)
        k.poly([(.105*math.cos(a), .20, .105*math.sin(a)) for a in np.linspace(math.tau, 0, 9)[:-1]], ('gloss', rgb(20, 30, 20)))
        n = 5 if k.fine else 2
        for i in range(n):
            a = math.pi*i/n+r.gauss(0, .1)
            c, s, w, lean = math.cos(a), math.sin(a), r.uniform(.19, .23), r.uniform(-.03, .03)
            t = r.choice((0., .5))
            k.quads([[(-w*c, .16, -w*s), (w*c, .16, w*s), (w*c+lean, .62, w*s), (-w*c+lean, .62, -w*s)]], 'flowers', uv=[[(t, 0.), (t+.5, 0.), (t+.5, 1.), (t, 1.)]], n=[(0, .9, .3)]*4, two=True)


def florist(k, stock=1., winter=False):
    r = Random(17)
    full = stock >= 1
    shelf(k)
    pots = [STEEL, ('gloss', rgb(40, 60, 44)), BLACK]
    for i in range(3):
        for j in range(6):
            if full or r.random() < .5:
                bucket(k, -1.12+.45*j+(i % 2)*.1, TOP+.04+.155*i, .60-.45*i, i*10+j, pots[(i+j) % 3], .9)
    for j in range(5):                                      # on the ground before it
        if (full or j % 2) and not (winter and j in (0, 4)):
            bucket(k, -1.0+.5*j, 0, 1.16+.05*(j % 2), 50+j, pots[j % 3], 1.1)
    u = trees.CELLS['small']
    for j in range(7):                                      # small plants in their pots
        if not full and j % 2:
            continue
        x = -1.2+.4*j
        k.lathe([(.05, 0), (.07, .11), (.075, .11), (.075, .13), (.06, .13)], 9 if k.fine else 5, ('cloth', rgb(170, 84, 52)), (x, TOP, -.62), cap=False)
        for a in ((0, 60, 120) if k.fine else (0,)):
            c, s = math.cos(math.radians(a))*.14, math.sin(math.radians(a))*.14
            k.quads([[(x-c, TOP+.10, -.62-s), (x+c, TOP+.10, -.62+s), (x+c, TOP+.38, -.62+s), (x-c, TOP+.38, -.62-s)]], 'leaves', uv=[[(u[0], u[1]), (u[2], u[1]), (u[2], u[3]), (u[0], u[3])]],
                    n=[(0, .9, .3)]*4, two=True)
    if winter:                                              # holly rings on the rail, small firs at the corners
        t = np.linspace(0, math.tau, 13 if k.fine else 7)
        for i in range(5 if full else 2):
            x, y, z = -1.0+.5*i, 1.86, .92
            k.tube(np.stack([x+.15*np.cos(t), y+.15*np.sin(t), np.full(len(t), z)], 1), .045, 'ivy', 6 if k.fine else 4, closed=True)
            if k.fine:
                domes(k, [(x+.15*math.cos(a), y+.15*math.sin(a), z+.04, 1, 0) for a in (.3, .5, 1.9, 2.1, 3.6, 3.8, 5.2)], (.012, .012, .012), paint.uv('skins', 4, 4), 6, 3)
                k.box(x-.035, y-.19, z+.02, x+.035, y-.13, z+.05, RED, bevel=.01)
        for x, h in ((-1.25, 1.5), (1.22, 1.75), (1.62, 1.3), (-1.66, 1.1)):
            for i in range(8):                              # a skirt of twigs above the other
                a = i/8
                k.lathe([(h*.27*(1-a*.9), h*(.12+.105*i)), (h*.16*(1-a), h*(.235+.105*i)), (0, h*(.26+.105*i))], 11 if k.fine else 6, ('wood', rgb(38, 66, 38)), (x, 0, 1.12), cap=False)
            k.lathe([(.03, 0), (.03, h*.16)], 6, 'bark', (x, 0, 1.12), cap=False)
    # Front wooden seed-packet & flower-bulb trays on low shelf edge (true size, 6x4 relief).
    if k.fine:
        for sx, nm, ox in ((-.92, 'seeds_packets', 0.0), (.92, 'seeds_packets', 0.55)):
            with k.at(sx, TOP+.035, .64, tilt=14):
                k.boxes([(-.24, 0, .14, .24, .05, .155), (-.24, 0, -.155, .24, .06, -.14), (-.24, 0, -.155, -.225, .055, .155), (.225, 0, -.155, .24, .055, .155)], 'planks', 'd')
                paint.relief_bed(k, -.225, -.14, .225, .14, .042, nm, ox=ox, oy=0.1, bulge=.016, relief=.015, nx=6, nz=4, ao=.92)
    card(k, -.6, TOP+.20, .84, 7)
    card(k, .4, TOP+.20, .84, 6)
    behind(k, 6)


def roll(k, x, y, z, r, l, cell, turn=0.):
    """A bolt of cloth lying along x."""
    n = 11 if k.fine else 5
    with k.at(x, y+r, z, turn=turn):
        t = np.linspace(0, math.tau, n+1)
        g = np.stack([np.stack([np.full(n+1, e), r*np.cos(t), r*np.sin(t)], -1) for e in (-l/2, l/2)])
        k.sheet(g, 'wares', flip=True, along=True, uv=np.stack([np.stack([np.full(n+1, u), cell[1]+(cell[3]-cell[1])*np.linspace(0, 1, n+1)], -1) for u in (cell[0], cell[2])]))
        for e in (-1, 1):
            k.poly([(e*l/2, r*math.cos(a), e*r*math.sin(a)) for a in t[:-1]], ('cloth', rgb(206, 200, 188)))


def draper(k, stock=1.):
    r = Random(19)
    dark = ('cloth', rgb(60, 58, 66))
    cells = [paint.uv(n) for n in ('floral', 'check', 'stripe', 'paisley', 'towel')]
    k.box(-SIDE, TOP, BACK+.1, SIDE, TOP+.006, FRONT, dark, 'd')
    folds(k, -SIDE-.01, SIDE+.01, .16, TOP+.01, FRONT+.03, dark)
    # Back/mid-tier fabric bolts (3D cylindrical rolls) + rear photographic fabric_rolls & handbags display.
    for c, x in ((0, -.68), (3, .08)) if stock >= 1 else ((2, -.1),):
        for row, n in ((0, 3), (1, 2)):
            for i in range(n):
                roll(k, x+r.gauss(0, .015), TOP+.135*row*.88, .10-.17*i-.085*row, .078, .66, cells[(c+i+2*row) % 5], r.gauss(0, 2.5))
    # Mid-right wooden display trays of real fabric rolls & leather handbags/belts (true size, 6x4 relief).
    with k.at(.88, TOP+.02, -.08, tilt=10):
        k.box(-.44, 0, -.26, .44, .04, .26, WOOD, 'd')
        paint.relief_bed(k, -.42, -.24, .42, .24, .045, 'fabric_rolls', ox=0.05, oy=0.1, bulge=.024, relief=.020, nx=6, nz=4, ao=.92)
    # Hanging cloth & garment lengths over the back rail using real photographic fabrics (zero procedural cartoons!).
    hang_spec = (
        ('fabric_rolls',      0.00, 0.00),
        ('towels_folded',     0.35, 0.10),
        ('jumpers_folded',    0.15, 0.25),
        ('back_clothes_rail', 0.25, 0.15),
    )
    for i, (hname, hox, hoy) in enumerate(hang_spec):
        hm, huv, _ = paint.crop_uv(hname, .54, 1.00, ox=hox, oy=hoy)
        folds(k, -1.24+.62*i, -.70+.62*i, 1.16+.1*(i % 2), 2.16, -.80, hm, uv=huv, two=True, seed=i)
    # Front-left: 3 real 3D folded knit jumper stacks breaking the front table edge, each topped with a distinct true-size jumper crop!
    piles = 5 if stock >= 1 else 2
    j_crops = ((0.0, 0.0), (0.5, 0.0), (0.5, 0.5))
    for i in range(3):
        x = -1.14 + .32 * i
        for j in range(piles):
            y = TOP+.01+.05*j
            k.box(x-.145, y, .54, x+.145, y+.046, .84, ('cloth', rgb(*((108, 34, 38), (168, 154, 122), (52, 72, 92), (60, 84, 62))[(i+j) % 4])), 'd', bevel=.016)
        ox, oy = j_crops[i]
        paint.relief_bed(k, x-.135, .55, x+.135, .83, TOP+.01+.05*piles-.002, 'jumpers_folded', ox=ox, oy=oy, bulge=.014, relief=.014, nx=4, nz=4, ao=.92)
    # Front-centre & right tilted wooden trays: folded towels, socks, and buttons/ribbons (all distinct, true size, 6x4 relief!).
    front_trays = (
        (-.08, .66, .44, .34, 'towels_folded', 0.0, 0.0),
        ( .42, .66, .44, .34, 'socks_pairs',   0.1, 0.2),
        ( .96, .66, .52, .34, 'buttons_ribbon', 0.0, 0.1),
    )
    for tx, tz, tw, td, tname, ox, oy in front_trays:
        with k.at(tx, TOP+.015, tz, tilt=11):
            if k.fine:
                k.boxes([(-tw/2, 0, td/2-.012, tw/2, .048, td/2), (-tw/2, 0, -td/2, tw/2, .056, -td/2+.012),
                         (-tw/2, 0, -td/2, -tw/2+.012, .052, td/2), (tw/2-.012, 0, -td/2, tw/2, .052, td/2)], WOOD, 'd')
            else:
                k.box(-tw/2, 0, -td/2, tw/2, .045, td/2, WOOD, 'dbu')
            paint.relief_bed(k, -tw/2+.014, -td/2+.014, tw/2-.014, td/2-.014, .048, tname, ox=ox, oy=oy, bulge=.022, relief=.018, nx=6, nz=4, ao=.97)
    # Mid-left wooden box of belts & wallets / slippers.
    with k.at(-.82, TOP+.02, -.52, tilt=10):
        k.box(-.36, 0, -.18, .36, .04, .18, WOOD, 'd')
        paint.relief_bed(k, -.34, -.16, .34, .16, .044, 'belts_wallets', ox=0.2, oy=0.2, bulge=.018, relief=.016, nx=5, nz=3, ao=.92)
    card(k, -.75, TOP+.30, .74, 6)
    card(k, .15, TOP+.14, .82, 7)
    card(k, .95, TOP+.14, .82, 3)
    behind(k, 7, ('cloth', rgb(150, 118, 80)))


def cup(k, x, y, z, m, turn=0.):
    with k.at(x, y, z, turn=turn):
        k.lathe([(.026, 0), (.036, .012), (.042, .05), (.044, .085), (.040, .085), (.036, .02), (0, .012)], 12 if k.fine else 5, m, cap=False)
        if k.fine:
            k.tube([(.040, .070, 0), (.066, .066, 0), (.068, .036, 0), (.038, .022, 0)], .006, m, 5)


def potter(k, stock=1.):
    r = Random(23)
    some = lambda p: stock >= 1 or r.random() < p
    blue = ('cloth', rgb(40, 60, 92))
    k.box(-SIDE, TOP, BACK+.1, SIDE, TOP+.006, FRONT, blue, 'd')
    folds(k, -SIDE-.01, SIDE+.01, .20, TOP+.01, FRONT+.03, blue)
    n = 18 if k.fine else 7
    t = np.linspace(0, math.tau, n+1)
    for row in range(2):                                    # a rack of plates at the back
        y = TOP+.30*row+.02
        k.box(-SIDE+.05, y-.02, -.62, SIDE-.05, y, -.40, WOOD)
        for i in range(9):
            if not some(.6):
                continue
            c, rr = paint.uv('plate', (i+row) % 4, 2), .125 if (i+row) % 4 != 2 else .135
            mid = np.array(((c[0]+c[2])/2, (c[1]+c[3])/2))
            with k.at(-1.16+.29*i, y+rr, -.50, tilt=-12):
                edge, well = np.stack([rr*np.cos(t), rr*np.sin(t), t*0+.012], -1), np.stack([rr*.62*np.cos(t), rr*.62*np.sin(t), t*0], -1)
                w = lambda q: mid+q[:, :2]/rr*((c[2]-c[0])*.48, (c[3]-c[1])*.48)
                k.sheet(np.stack([edge, well], 1), 'wares', around=True, uv=np.stack([w(edge), w(well)], 1))
                k._put(np.concatenate([[(0, 0, 0)], well]), np.tile((0., 0., 1.), (n+2, 1)), 'wares', 1., np.concatenate([[mid], w(well)]), [(0, i+1, i+2) for i in range(n)])
                if k.fine:
                    k.poly([(rr*math.cos(a), rr*math.sin(a), -.002) for a in t[:0:-1]], ('gloss', rgb(222, 222, 214)))
    glaze = [('gloss', rgb(226, 226, 218)), ('gloss', rgb(52, 84, 130)), ('gloss', rgb(120, 58, 30)), ('gloss', rgb(94, 120, 92))]
    for i in range(6):                                      # piles of plates
        for j in range((7 if stock >= 1 else 3) if k.fine else 1):
            h = .014*j if k.fine else .05
            k.lathe([(.06, h), (.115, h+.012), (.12, h+.016), (.112, h+.018), (.06, h+.006), (0, h+.006)], 14 if k.fine else 7, glaze[(i*3+j//4) % 4 if i % 2 else 0], (-1.18+.21*i, TOP+.006, .68), cap=False)
    for i in range(12):
        for j in range(3):
            if some(.5):
                cup(k, -1.2+.105*i+r.gauss(0, .006), TOP+.006, .20+.12*j, glaze[(i//3+j) % 4], r.random()*360)
    for i in range(4):                                      # teapots
        if some(.5):
            m = glaze[(i+1) % 4]
            with k.at(.28+.30*i, TOP+.006, .22+.05*(i % 2), turn=r.uniform(-60, 60)):
                k.lathe([(.05, 0), (.085, .03), (.095, .075), (.075, .125), (.045, .14), (.05, .142), (.03, .155), (.012, .158), (.016, .172), (0, .18)], 14 if k.fine else 7, m, cap=False)
                k.tube([(.085, .05, 0), (.13, .08, 0), (.155, .135, 0)], [.018, .013, .009], m, 6 if k.fine else 4)
                if k.fine:
                    k.tube([(-.082, .11, 0), (-.14, .115, 0), (-.145, .05, 0), (-.088, .04, 0)], .008, m, 5)
    for i in range(3):                                      # jugs
        k.lathe([(.05, 0), (.075, .06), (.07, .15), (.04, .20), (.055, .235), (.050, .235), (.034, .20), (0, .19)], 14 if k.fine else 7, glaze[(i+2) % 4], (.36+.34*i, TOP+.006, .62), cap=False)
    if k.fine:
        for i in range(11):                                 # mugs on hooks
            with k.at(-1.15+.23*i, 1.86, .86, turn=90, roll=70):
                cup(k, 0, 0, 0, glaze[i % 4])
    # Front wooden trays of vintage crockery & saucepans (true size 25cm plates & pots on 6x4 relief beds) beside 3D stacks & jugs.
    if k.fine:
        with k.at(-.58, TOP+.012, .12, tilt=8):
            k.box(-.48, 0, -.20, .48, .035, .20, WOOD, 'd')
            paint.relief_bed(k, -.46, -.18, .46, .18, .040, 'saucepans', ox=0.05, oy=0.15, bulge=.018, relief=.020, nx=6, nz=4, ao=.92)
    card(k, -.9, TOP+.14, .84, 6)
    card(k, .75, TOP+.05, .82, 7)
    behind(k, 8, ('cloth', rgb(170, 134, 88)))


def books(k, stock=1.):
    r = Random(29)
    red, box = ('cloth', rgb(86, 40, 40)), ('cloth', rgb(164, 126, 82))
    k.box(-SIDE, TOP, BACK+.1, SIDE, TOP+.006, FRONT, red, 'd')
    folds(k, -SIDE-.01, SIDE+.01, .16, TOP+.01, FRONT+.03, red)
    for row in range(3):                                    # shelves of them, their backs to the front (distinct true-scale rows of books_spines_up)
        y, z = TOP+.02+.245*row, -.18-.17*row
        k.box(-SIDE+.05, y-.02, z-.15, SIDE-.05, y, z+.02, WOOD)
        for i in range(5):
            if stock < 1 and r.random() < .3:
                continue
            x = -1.30+.52*i
            bm, buv, _ = paint.crop_uv('books_spines', .50, .24, ox=((i * 0.23 + row * 0.37) % 1.0), oy=((row * 0.33 + (i % 2) * 0.16) % 1.0))
            pane(k, x, y, x+.50, y+.215, z, buv, m=bm)
            k.box(x, y, z-.13, x+.50, y+.19, z-.004, ('cloth', rgb(206, 196, 172)), 'df')
    for j in range(3):                                      # flat on the table, the fronts up
        for i in range(12):
            if r.random() > (1. if stock >= 1 else .55):
                continue
            n = r.randint(1, 4) if k.fine else 2
            with k.at(-1.22+.222*i+r.gauss(0, .012), TOP+.008, .74-.225*j+r.gauss(0, .008), turn=r.gauss(0, 5)):
                k.box(-.075, 0, -.10, .075, .024*n, .10, ('cloth', rgb(214, 206, 184)), 'd')
                flat(k, -.077, -.102, .077, .102, .024*n+.002, paint.uv('covers', r.randrange(9), 3), 'wares')
    for i in range(3):                                      # boxes on the ground, all fifty pence
        x = -1.05+.55*i
        k.box(x-.22, 0, 1.02, x+.22, .20, 1.36, box, 'du')
        flat(k, x-.21, 1.03, x+.21, 1.35, .19, paint.uv('sleeves'), 'wares', ao=.8)
        if i % 2 == 0:
            card(k, x, .19, 1.38, 6)
    card(k, -.4, TOP+.11, .86, 6)
    card(k, .9, TOP+.11, .86, 3)
    behind(k, 9, box)


def records(k, stock=1.):
    r = Random(31)
    dark, case = ('cloth', rgb(34, 34, 40)), ('gloss', rgb(150, 36, 34))
    folds(k, -SIDE-.01, SIDE+.01, .16, TOP+.01, FRONT+.03, dark)
    k.box(-SIDE, TOP, BACK+.1, SIDE, TOP+.006, FRONT, dark, 'd')
    k.box(-SIDE+.05, TOP, -.16, SIDE-.05, TOP+.15, .32, dark, 'db')
    for row in range(2):
        for i in range(6):                                  # crates one leafs through
            x, z, y = -1.13+.452*i, .56-.47*row, TOP+.006+.15*row
            m = ('planks', RED, 'planks', BLUE, 'planks', ('gloss', rgb(40, 90, 60)))[(i+row) % 6]
            w, d = .19, .20
            if k.fine:
                k.boxes([(x-w, y, z+d-.014, x+w, y+.19, z+d), (x-w, y, z-d, x+w, y+.24, z-d+.014), (x-w, y, z-d, x-w+.014, y+.22, z+d), (x+w-.014, y, z-d, x+w, y+.22, z+d)], m, 'd')
            else:
                k.box(x-w, y, z-d, x+w, y+.19, z+d, m, 'dub')
            if stock < 1 and (i+row) % 4 == 0:
                continue
            with k.at(x, y+.245, z, tilt=6):
                flat(k, -.155, -.17, .155, .165, .06, paint.uv('sleeves'), 'wares')
            with k.at(x+r.gauss(0, .006), y, z+.165, tilt=-9):
                pane(k, -.157, 0, .157, .314, 0, paint.uv('records', (i*2+row*5) % 9, 3), two=k.fine)
    for i in range(6):                                      # the good ones, out of reach (all 9 distinct 12-inch LP covers!)
        if stock >= 1 or i % 3 != 1:
            with k.at(-1.05+.42*i, 1.62+.02*(i % 2), -.78, tilt=-5):
                pane(k, -.157, 0, .157, .314, 0, paint.uv('records', (i+3) % 9, 3), two=k.fine)
    with k.at(.95, TOP, -.52, turn=-14):                    # a player in its case, with something on it
        k.box(-.20, 0, -.16, .20, .11, .16, case, 'd', bevel=.012)
        k.lathe([(.145, .112), (.145, .118), (0, .118)], 20 if k.fine else 8, BLACK, (-.03, 0, 0))
        k.lathe([(.045, .1185), (0, .119)], 12, ('gloss', rgb(210, 140, 40)), (-.03, 0, 0))
        k.bars([(.16, .135, -.11)], [(.06, .128, .05)], .012, 'chrome')
        with k.at(0, .11, -.16, tilt=-105):
            k.box(-.20, 0, 0, .20, .07, .32, case)
    card(k, -.68, TOP+.27, .80, 7)
    card(k, .7, TOP+.27, .80, 6)
    behind(k, 10)


def ironmonger(k, stock=1.):
    r = Random(37)
    some = lambda p: stock >= 1 or r.random() < p
    green = ('cloth', rgb(70, 74, 60))
    k.box(-SIDE, TOP, BACK+.1, SIDE, TOP+.006, FRONT, green, 'd')
    folds(k, -SIDE-.01, SIDE+.01, .20, TOP+.01, FRONT+.03, green)
    wood = [('oak', rgb(190, 146, 88)), ('oak', rgb(160, 104, 60)), ('gloss', rgb(176, 40, 32)), ('gloss', rgb(214, 168, 40))]
    iron = ('metal', rgb(92, 94, 98))
    # Four distinct front wooden trays (no repeated picture!): tools crop A, tools crop B, batteries/torches, vintage radios/clocks.
    tool_trays = (
        ('tools_second_hand', 0.00, 0.00, 0),
        ('tools_second_hand', 0.56, 0.54, 2),
        ('batteries_torches', 0.05, 0.20, 0),
        ('radios_clocks',     0.15, 0.25, 0),
    )
    for i, (tname, ox, oy, rot) in enumerate(tool_trays):
        with k.at(-1.03+.69*i, TOP+.01, .60, tilt=9, turn=r.gauss(0, 1.5)):
            if k.fine:
                k.boxes([(-.31, 0, .205, .31, .06, .22), (-.31, 0, -.22, .31, .07, -.205), (-.31, 0, -.22, -.295, .065, .22), (.295, 0, -.22, .31, .065, .22)], 'planks', 'd')
            else:
                k.box(-.31, 0, -.22, .31, .06, .22, 'planks', 'dbu')
            paint.relief_bed(k, -.295, -.205, .295, .205, .054 if stock >= 1 else .022, tname, ox=ox, oy=oy, bulge=.026, relief=.022, nx=6, nz=4, ao=.98, rot=rot)
    if k.fine:
        # Real 3D wooden mallet & coil of hemp rope breaking the front tray rims.
        with k.at(.34, TOP+.08, .72, turn=22):
            k.tube([(0, 0, .14), (0, 0, -.12)], .014, wood[0], 7)
            k.box(-.062, -.032, -.16, .062, .032, -.09, wood[1], bevel=.006)
        k.lathe([(.075, 0), (.095, .02), (.095, .052), (.052, .052), (.048, .012)], 12, ('cloth', rgb(182, 152, 102)), (1.16, TOP+.06, .68), cap=False)
    for i in range(9):                                      # hammers side by side
        if some(.5):
            with k.at(-1.2+.13*i, TOP+.02, .12, turn=r.gauss(0, 4)):
                k.tube([(0, .02, .20), (0, .02, .02), (0, .022, -.12)], [.017, .012, .013], wood[i % 4], 7 if k.fine else 4)
                k.box(-.05, .004, -.155, .055, .038, -.120, iron, 'd', bevel=.006)
    for i in range(6):                                      # saws on the back rail
        if some(.5):
            with k.at(-1.05+.42*i, 1.50+.03*(i % 2), -.76, roll=r.gauss(0, 3)):
                k.quads([[(-.055, 0, 0), (.02, 0, 0), (.055, .46, 0), (-.055, .46, 0)]], ('metal', rgb(176, 180, 184)), two=True)
                k.box(-.065, .45, -.012, .065, .58, .012, wood[i % 2], bevel=.01)
    for i in range(5):                                      # planes
        if some(.5):
            with k.at(.18+.25*i, TOP+.006, .14, turn=90+r.gauss(0, 6)):
                k.box(-.12, 0, -.03, .12, .045, .03, wood[i % 2] if i % 2 else iron, 'd', bevel=.006)
                k.box(-.01, .03, -.024, .03, .11, .024, iron, 'd')
                k.lathe([(.012, .045), (.018, .07), (0, .085)], 8 if k.fine else 4, wood[1], (-.085, 0, 0))
                k.box(.06, .04, -.012, .085, .11, .012, wood[1], 'd')
    for i in range(14):                                     # tins of screws
        c = rgb(*((60, 96, 66), (176, 44, 36), (196, 160, 70), (90, 100, 112))[i % 4])
        k.lathe([(.042, 0), (.042, .10), (.044, .10), (.044, .115), (0, .116)], 10 if k.fine else 6, ('gloss', c), (-1.2+.185*i, TOP+.006, -.46), cap=False)
    for i in range(5):                                      # spades and forks against the front
        with k.at(-1.15+.17*i, 0, 1.16, tilt=-9):
            k.tube([(0, .28, 0), (0, 1.06, 0)], .016, wood[i % 2], 7 if k.fine else 4)
            k.bars([(-.055, 1.08, 0)], [(.055, 1.08, 0)], .028, wood[i % 2])
            if i % 2:
                k.box(-.09, 0, -.004, .09, .30, .004, iron)
            else:
                k.bars([(-.075+.05*j, .02, 0) for j in range(4)], [(-.075+.05*j, .27, 0) for j in range(4)], .010, iron)
                k.box(-.085, .26, -.008, .085, .29, .008, iron)
    for i in range(3):                                      # galvanized buckets, one in the other
        k.lathe([(.10, .06*i), (.145, .26+.06*i), (.152, .265+.06*i), (.14, .26+.06*i), (.097, .02+.06*i), (0, .02+.06*i)], 14 if k.fine else 7, STEEL, (1.05, 0, 1.18), cap=False)
    card(k, -.44, TOP+.12, .83, 6)
    card(k, .70, TOP+.12, .83, 7)
    card(k, 0, TOP+.10, .28, 3)
    behind(k, 11)


# ------------------------------------------------------------------------------------------------- the stall itself
def frame(k):
    """Tubes and boards; legs extend -0.18 m below origin to ground cleanly on cobbled slopes. Rolled canvas is separate ('stall_rolled')."""
    b = .02
    for x in (-1.29, 1.29):
        for z, h in ((-.78, 2.55), (.76, 2.27)):
            k.box(x-b, -.18, z-b, x+b, h, z+b, STEEL, 'd')
        k.bars([(x, 2.53, -.78), (x, .72, -.78)], [(x, 2.25, .78), (x, .72, .78)], .034, STEEL)
    k.bars([(-1.32, 2.53, -.78), (-1.32, 2.25, .76), (-1.29, .70, -.76), (-1.29, .70, .76), (-1.29, .10, -.78)], [(1.32, 2.53, -.78), (1.32, 2.25, .76), (1.29, .70, -.76), (1.29, .70, .76), (1.29, .10, -.78)], .034, STEEL)
    n = 7 if k.fine else 1
    w, gap = (FRONT-BACK)/n, .004 if k.fine else 0
    for i in range(n):
        k.box(-SIDE, TOP-.055, BACK+w*i+gap, SIDE, TOP, BACK+w*(i+1)-gap, 'planks', bevel=.006)


def rolled(k):
    """The awning rolled up on the back rail and tied: drawn only when Folded (src/city_market.cpp)."""
    if k.fine:
        x = np.linspace(-1.36, 1.36, 13)
        k.tube(np.stack([x, 2.46-.02*np.abs(np.sin((x+1.36)/2.72*math.pi*4)), np.full(13, -.86)], 1), .075, 'fabric', 9)
        for x in (-1.36, -.68, 0, .68, 1.36):
            k.tube([(x, 2.46+.085*math.cos(a), -.86+.085*math.sin(a)) for a in np.linspace(0, math.tau, 9)], .009, ('cloth', rgb(170, 160, 130)), 4, closed=True)
    else:
        k.box(-1.36, 2.39, -.93, 1.36, 2.53, -.79, 'fabric')


def canvas(k):
    """The awning, its flaps, and a string of bulbs for the dark months."""
    s, t = np.meshgrid(np.linspace(0, 1, 9 if k.fine else 2), np.linspace(0, 1, 5 if k.fine else 2), indexing='ij')
    sag = .045*np.abs(np.sin(s*math.pi*2))*np.sin(t*math.pi) if k.fine else 0*s
    g, uv = np.stack([-1.52+3.04*s, 2.60-.39*t-sag, -.97+2.17*t], -1), np.stack([2.6*s, 1-t], -1)
    k.sheet(g, 'fabric', flip=True, uv=uv)
    k.sheet(g-(0, .006, 0), 'fabric', uv=uv, ao=.62)
    n = 13                                                  # a scalloped edge in front, a sheet against the wind behind
    x = np.linspace(-1.52, 1.52, 4*n+1) if k.fine else np.array([-1.52, 1.52])
    low = 2.02-(.05*np.abs(np.sin(np.linspace(0, n*math.pi, len(x)))) if k.fine else 0)*np.ones(len(x))
    f = np.stack([np.stack([x, low, x*0+1.215], -1), np.stack([x, x*0+2.21, x*0+1.20], -1)], 1)
    u = (x+1.52)/3.04*2.6
    k.sheet(f, 'fabric', uv=np.stack([np.stack([u, x*0], -1), np.stack([u, x*0+.1], -1)], 1), two=True)
    folds(k, -1.36, 1.36, 1.72, 2.56, -.90, 'fabric', uv=(0., 0., 2.4, .5), two=True, deep=.018)
    if k.fine:
        x = np.linspace(-1.29, 1.29, 9)
        k.line(np.stack([x, 2.20-.05*np.sin((x+1.29)/2.58*math.pi*4)**2, x*0+.70], 1), .008, BLACK)
    for x in (-.97, -.32, .32, .97):
        k.lathe([(0, 2.075), (.030, 2.09), (.034, 2.12), (.012, 2.17)], 8 if k.fine else 4, 'lamp', (x, 0, .70), cap=False)


def sheeted(k):
    """Covered up: too wet for paper and wool, or not unpacked yet."""
    span = lambda a, b, n: np.concatenate([[a-.05], np.linspace(a, b, n), [b+.05]])         # the last strip hangs over the edge
    x, z = np.meshgrid(span(-1.41, 1.41, 14 if k.fine else 4), span(-.81, .90, 9 if k.fine else 3), indexing='ij')
    lump = sum(h*np.exp(-((x-a)/w)**2-((z-b)/d)**2) for h, a, w, b, d in ((.30, -.8, .35, -.1, .4), (.24, .1, .4, -.2, .35), (.36, .85, .3, -.15, .4)))
    out = (np.abs(x) > 1.43) | (np.abs(z-.045) > .87)
    k.sheet(np.stack([x, np.where(out, TOP-.30+.03*np.sin(x*23+z*19), TOP+.03+lump+.012*np.sin(x*17+z*9)), z], -1), ('cloth', rgb(44, 88, 116)), flip=True)
    for x, h in ((-.5, .17), (.5, .19)):
        k.line([(x, TOP+h+.08, -.8), (x, TOP+h, 0), (x, TOP+.10, .5), (x, TOP+.05, .90), (x, .52, .96)], .012, ('cloth', rgb(196, 170, 60)))
    behind(k, 12, stool=False)


def spilt(k):
    """What lies round a stall that has gone over."""
    r = Random(41)
    for kind, n in (('orange', 26), ('apple', 30), ('potato', 24), ('cabbage', 4), ('tomato', 14)):
        a, longer, tall = SIZE[kind]
        q = []
        for i in range(n):
            d, t = 1.7*math.sqrt(r.random())+.2, r.random()*math.tau
            q.append((d*math.cos(t), a*tall*.92, d*math.sin(t)+.5, r.uniform(.9, 1.05), r.random()*6.28))
        domes(k, q, (a*longer, a*tall, a), paint.uv('skins', paint.SKINS.index(kind), 4), 9 if k.fine else 5, 4 if k.fine else 2, sink=150)
    for x, z, t, over_ in ((-.9, 1.1, 20, 90), (.8, .9, -40, 0), (.2, 1.5, 70, 180)):
        with k.at(x, .18 if over_ == 90 else .13 if over_ else 0, z, turn=t, tilt=over_):
            k.boxes([(-.24, 0, -.17, -.22, .13, .17), (.22, 0, -.17, .24, .13, .17), (-.22, 0, -.17, .22, .015, .17), (-.24, .01, -.18, .24, .13, -.17), (-.24, .01, .17, .24, .13, .18)], 'planks')
    for i in range(5):
        with k.at(-1+.5*i, .004, .8+.3*(i % 2), turn=70*i, tilt=-90):
            pane(k, -.085, -.05, .085, .055, 0, paint.uv('cards', i, 2, 4))


def half(k):
    """The awning on its way down or up: its front half is rolled back over the bar."""
    s, t = np.meshgrid(np.linspace(0, 1, 9 if k.fine else 2), np.linspace(0, .5, 4 if k.fine else 2), indexing='ij')
    g = np.stack([-1.52+3.04*s, 2.60-.39*t-.07*np.sin(s*math.pi)*np.sin(t*2*math.pi), -.97+2.17*t], -1)
    uv = np.stack([2.6*s, 1-t], -1)
    k.sheet(g, 'fabric', flip=True, uv=uv)
    k.sheet(g-(0, .006, 0), 'fabric', uv=uv, ao=.62)
    k.tube([(-1.50, 2.39, .13), (0, 2.34, .16), (1.50, 2.39, .13)], .085, 'fabric', 9 if k.fine else 4)
    folds(k, -1.36, 1.36, 1.72, 2.56, -.90, 'fabric', uv=(0., 0., 2.4, .5), two=True, deep=.018)


def packed(k):
    """What stands round a stall before it opens and when it shuts: crates one on the other, a sack barrow, a broom."""
    r = Random(43)
    for x, z, n in ((-1.75, .30, 4), (-1.78, -.22, 3), (1.76, .15, 3)):
        for i in range(n):
            with k.at(x+r.uniform(-.03, .03), .25*i, z+r.uniform(-.03, .03), turn=90+r.uniform(-7, 7)):
                m = r.choice(('planks', ('gloss', rgb(38, 82, 132)), 'planks', ('gloss', rgb(34, 96, 60))))
                if k.fine:
                    k.boxes([(-.24, 0, -.17, -.22, .24, .17), (.22, 0, -.17, .24, .24, .17), (-.22, 0, -.17, .22, .02, .17), (-.24, .01, -.182, .24, .23, -.17), (-.24, .01, .17, .24, .23, .182)], m)
                else:
                    k.box(-.24, 0, -.18, .24, .24, .18, m, 'd')
    iron = ('gloss', rgb(60, 84, 120))
    with k.at(1.80, 0, -.55, turn=-70, tilt=-14):           # the barrow leans
        for s in (-.19, .19):
            k.tube([(s, .10, 0), (s, 1.05, 0), (s, 1.18, -.10)], .014, iron, 6 if k.fine else 3)
            k.tube([(s-.03, .10, 0), (s+.03, .10, 0)], .10, ('gloss', rgb(30, 30, 32)), 10 if k.fine else 5)
        k.bars([(-.19, y, 0) for y in (.12, .42, .72, 1.0)], [(.19, y, 0) for y in (.12, .42, .72, 1.0)], .02, iron)
        k.box(-.20, .02, 0, .20, .04, .22, iron)
    with k.at(-1.36, 0, .86, roll=8):
        k.tube([(0, .16, 0), (0, 1.35, 0)], .013, WOOD, 6 if k.fine else 3)
        k.box(-.17, 0, -.03, .17, .16, .03, ('cloth', rgb(120, 84, 48)))


def one(kind):
    """A single thing off a stall, its middle at the origin: what rolls away when somebody drives through."""
    def build(k):
        n, rows = (10, 6) if k.fine else (6, 3)
        if kind in SIZE:
            a, longer, tall = SIZE[kind]
            domes(k, [(0, 0, 0, 1, 0)], (a*longer, a*tall, a), paint.uv('skins', paint.SKINS.index(kind), 4), n, rows, sink=180)
        elif kind == 'loaf':
            domes(k, [(0, 0, 0, 1, 0)], (.066, .060, .125), paint.uv('bread', 1, 2), 12 if k.fine else 6, rows, 6., 180, .42)
        elif kind == 'cheese':
            c = paint.uv('cheese', 1, 2)
            drum(k, 0, -.035, 0, .145, .07, c, c, 6, .14, 1.1, c)
        elif kind == 'fish':
            b = paint.uv('ice')
            # Crop a single clean silver mackerel from the full fish_whole_on_ice photograph (no cartoon eyes).
            c = (b[0]+(b[2]-b[0])*.39, b[1]+(b[3]-b[1])*.16, b[0]+(b[2]-b[0])*.48, b[1]+(b[3]-b[1])*.64)
            s, t = np.meshgrid(np.linspace(0, 1, 6 if k.fine else 2), np.linspace(0, 1, 4 if k.fine else 2), indexing='ij')
            for way in (1, -1):
                y = way*(.004+.028*np.sin(np.pi*np.clip(s*1.12, 0, 1))*(1-(2*t-1)**2))
                k.sheet(np.stack([(s-.5)*.29, y, (t-.5)*.10], -1), 'goods', flip=way > 0, uv=np.stack([c[0]+(c[2]-c[0])*t, c[3]-(c[3]-c[1])*s], -1), smooth=k.fine)
        elif kind == 'bunch':
            for i in range(3):
                a = i*math.pi/3
                c, s = .12*math.cos(a), .12*math.sin(a)
                k.quads([[(-.22, -c, -s), (.26, -c*1.5, -s*1.5), (.26, c*1.5, s*1.5), (-.22, c, s)]], 'flowers', uv=[[(0, .5), (0, 1), (.5, 1), (.5, .5)]], two=True)
        elif kind == 'cloth':
            roll(k, 0, -.078, 0, .078, .66, paint.uv('floral'))
        elif kind == 'plate':
            c = paint.uv('plate', 0, 2)
            drum(k, 0, -.012, 0, .125, .02, (c[0], c[1], c[0]+.002, c[1]+.002), c, 16, m='wares')
        elif kind == 'book':
            k.box(-.065, -.015, -.09, .065, .013, .09, ('cloth', rgb(214, 206, 184)))
            flat(k, -.066, -.091, .066, .091, .0145, paint.uv('covers', 4, 3), 'wares')
        elif kind == 'record':
            pane(k, -.157, -.157, .157, .157, .002, paint.uv('records', 1, 3), two=True)
        elif kind == 'spanner':
            iron = ('metal', rgb(120, 122, 126))
            k.box(-.08, -.006, -.011, .08, .006, .011, iron)
            for x in (-.09, .09):
                k.box(x-.022, -.007, -.021, x+.022, .007, .021, iron)
        elif kind == 'tray':
            k.boxes([(-.24, -.05, .20, .24, .03, .212), (-.24, -.05, -.212, .24, .05, -.20), (-.245, -.05, -.21, -.233, .04, .21), (.233, -.05, -.21, .245, .04, .21), (-.24, -.05, -.21, .24, -.038, .21)], 'planks')
    return build


LOOSE = ('apple', 'orange', 'tomato', 'potato', 'cabbage', 'onion', 'loaf', 'cheese', 'fish', 'bunch', 'cloth', 'plate', 'book', 'record', 'spanner', 'tray')


# ------------------------------------------------------------------------------------------------- into the city file
def maker(build, name, near=NEAR, shade=(), **a):
    """As kit.model, but shade's builds stand over and round it while its light is worked out."""
    def make(fine):
        extra_key = repr(sorted(paint.EXTRA_MAT.items()))
        code = kit.hashlib.sha1((kit._source('market')+kit._source('market_paint')+extra_key).encode()).hexdigest()[:12]
        where = kit.CACHE/f'{name}{"" if fine else "_far"}_{code}.npz'
        if where.exists():
            with np.load(where) as z:
                return kit.Ready(tuple(z[f'a{i}'] for i in range(6)))
        k = Kit(fine, 1)
        build(k, **a)
        own = sum(len(q[0]) for q in k.parts)
        for f in shade:
            f(k)
        p, n, m, ao, uv, tri = k.arrays()
        petals = np.isin(m, [kit.mat(x) for x in ('leaves', 'flowers')])
        if len(tri) and not petals[tri[:, 0]].all():           # a bunch is petals only: nothing in it keeps the light off
            ao = kit.lighten(p/M, n, tri, ao, 3., True, 48 if fine else 24, skip=petals)
        data = (p[:own].astype(np.float32), n[:own].astype(np.float32), m[:own].astype(np.int16), ao[:own].astype(np.float32), uv[:own].astype(np.float64), tri[(tri < own).all(1)].astype(np.int32))
        kit.CACHE.mkdir(parents=True, exist_ok=True)
        tmp = where.with_suffix('.tmp.npz')
        np.savez(tmp, **{f'a{i}': q for i, q in enumerate(data)})
        tmp.replace(where)
        return kit.Ready(data)
    make.near = near
    return make


TRADES = dict(fruit=fruit, veg=vegetables, fish=fishes, bread=baker, cheese=cheeses, flowers=florist, cloth=draper, crockery=potter, books=books, records=records, tools=ironmonger)
over = (canvas, frame)
stall = maker(frame, 'stall', 16.)
PROPS = {'stall_top': (maker(canvas, 'stall_top', shade=(frame,)), 90, None), 'stall_rolled': (maker(rolled, 'stall_rolled', shade=(frame,)), 90, None),
         'market_sheeted': (maker(sheeted, 'market_sheeted', shade=over), 70, None), 'market_spilt': (maker(spilt, 'market_spilt'), 40, None),
         'stall_half': (maker(half, 'stall_half', shade=(frame,)), 90, None), 'market_packed': (maker(packed, 'market_packed'), 70, None)}
PROPS.update({f'loose_{_n}': (maker(one(_n), f'loose_{_n}', 14.), 45, None) for _n in LOOSE})
for _n, _f in TRADES.items():
    for _w in ((False, True) if _n in ('fruit', 'flowers') else (False,)):
        for _late in (False, True):
            _name = f'market_{_n}{"_winter" if _w else ""}{"_late" if _late else ""}'
            PROPS[_name] = (maker(_f, _name, shade=over, stock=.5 if _late else 1., **({'winter': True} if _w else {})), 70, None)


if __name__ == '__main__':
    for _n, (_m, _far, _) in {'stall': (stall, 0, 0), **PROPS}.items():
        print(f'{_n:26s} {len(_m(True).arrays()[5]):6d} {len(_m(False).arrays()[5]):5d}')
