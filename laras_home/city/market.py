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


def tray(k, x, y, z, kind, seed, w=.49, d=.42, stock=1., tilt=15.):
    """A shallow crate of one kind, more or less full."""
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
        y0 = h*(.72 if stock > .7 else .35)
        flat(k, -w/2+t, -d/2+t, w/2-t, d/2-t, y0, paint.uv(kind if kind in paint.GOODS else 'sprout'), bulge=.035*stock, n=5 if k.fine else 2, ao=.8)
        if kind in paint.SKINS and (k.fine or a > .07):
            pts, step = [], a*2.15
            for row in range(int(d/step/.866)):
                for col in range(int(w/step)):
                    px, pz = -w/2+a*1.2+(col+(row % 2)*.5)*step+r.gauss(0, a*.14), -d/2+a*1.2+row*step*.866+r.gauss(0, a*.14)
                    if abs(px) < w/2-a and abs(pz) < d/2-a and r.random() < (.25 if a < .025 else .62 if a < .07 else 1.)*(1. if stock > .7 else .6):
                        s, e = 2*px/w, 2*pz/d
                        pts.append((px, y0+.035*stock*(1-s*s)*(1-e*e)+a*r.uniform(-.1, .45), pz, r.uniform(.9, 1.08), r.random()*6.28))
            fine = (12, 4) if a > .05 else (8, 3) if a > .025 else (6, 2)
            domes(k, pts, (a*longer, a*tall, a), paint.uv('skins', paint.SKINS.index(kind), 4), *(fine if k.fine else (5, 2)))


def scales(k, x, z, y=TOP, turn=8.):
    """A shop's scale with a dial on both sides and a pan."""
    with k.at(x, y, z, turn=turn):
        k.box(-.13, 0, -.10, .13, .07, .10, CREAM, 'd', bevel=.012)
        k.box(-.045, .07, -.03, .045, .20, .03, CREAM, 'd', bevel=.01)
        for s in (0, 180):
            with k.at(0, .33, 0, turn=s):
                k.poly([(.135*math.cos(a), .135*math.sin(a), .032) for a in np.linspace(0, math.tau, (18 if k.fine else 8)+1)[:-1]], WHITE)
                if k.fine:
                    k.bars([(0, 0, .036)], [(.07, .09, .036)], .008, RED, .003)
                    a = np.arange(12)*math.tau/12
                    k.bars(np.stack([.105*np.cos(a), .105*np.sin(a), a*0+.035], 1), np.stack([.122*np.cos(a), .122*np.sin(a), a*0+.035], 1), .005, BLACK, .002)
        if k.fine:
            with k.at(0, .33, -.032, tilt=90):
                k.lathe([(.145, 0), (.145, .064)], 18, CREAM, cap=False)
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
    k.box(.62, TOP, -.70, .90, TOP+.10, -.50, ('gloss', rgb(58, 74, 60)), 'd', bevel=.008)
    k.box(.66, TOP+.10, -.63, .86, TOP+.104, -.57, BLACK, 'd')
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
        rows = [['orange', 'apple', 'orange', 'russet', 'lemon'], ['russet', 'orange', 'apple', 'plum', 'orange'], ['apple', 'melon', 'russet', 'orange', 'apple']]
    else:
        rows = [['strawberry', 'apple', 'strawberry', 'plum', 'strawberry'], ['tomato', 'lemon', 'russet', 'orange', 'plum'], ['apple', 'melon', 'orange', 'russet', 'melon']]
    rows_of(k, rows, 5 if winter else 4, stock)
    for i, x in enumerate((-.9, -.35, .3, .95) if stock >= 1 else (-.35, .95)):
        bananas(k, x, 1.95, .84, i)
    scales(k, 0, -.62)
    behind(k, 1)


def leeks(k, x, y, z, n, seed):
    r = Random(seed)
    n = n if k.fine else 3
    for i in range(n):
        with k.at(x+(i/n-.5)*.42, y+r.uniform(0, .05), z, turn=r.uniform(-5, 5)):
            k.tube([(0, 0, .20), (0, 0, .02)], [.017, .015], ('gloss', rgb(226, 228, 196)), 6 if k.fine else 3)
            k.tube([(0, 0, .02), (0, .02, -.10), (0, .01, -.22)], [.016, .030, .012], ('cloth', rgb(62, 104, 52)), 5 if k.fine else 3)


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
        flat(k, -.125, -.115, .125, .115, .345, paint.uv(kind, 0, 2), bulge=.05, n=4 if k.fine else 1, ao=.8)


def vegetables(k, stock=1.):
    shelf(k)
    rows_of(k, [['potato', 'carrot', 'tomato', 'sprout', 'onion'], ['mushroom', 'cabbage', 'cauliflower', 'cabbage', 'lettuce'], ['cauliflower', 'potato', 'lettuce', 'onion', 'cabbage']], 7, stock)
    leeks(k, -1.08, TOP+.50, -.27, 11, 3)
    for i, x in enumerate((-1.13, -.72, 1.1)):              # sacks before the stall
        sack(k, x, 1.10+.04*i, 'potato' if i != 1 else 'carrot', i)
    scales(k, .1, -.62)
    behind(k, 2)


def fishes(k, stock=1.):
    r = Random(9)
    folds(k, -SIDE-.01, SIDE+.01, .16, TOP+.01, FRONT+.03, ('cloth', rgb(222, 224, 220)), deep=.012)
    with k.at(0, TOP+.03, .87, tilt=11):
        k.box(-SIDE, 0, -1.32, SIDE, .05, 0, WHITE, 'd')
        k.box(-SIDE, .05, -.02, SIDE, .10, 0, WHITE, 'd')
        for i in range(5):
            for j in range(2):
                x0, z0 = -SIDE+.02+i*.548, -1.28+j*.63
                flat(k, x0, z0, x0+.548, z0+.63, .065, paint.uv('ice'), bulge=.018, n=3 if k.fine else 1)
        for j, z in enumerate((-.18, -.50, -.80, -1.10)):   # shoulder to shoulder, a row of each kind
            n = (15, 14, 12, 14)[j]
            for i in range(n):
                if stock < 1 and r.random() < (.3 if i < n*.4 else .75):
                    continue
                x = -SIDE+.12+(2*SIDE-.24)*(i+.5)/n+r.gauss(0, .008)
                c = paint.uv('fish', (0, 1, 2, 3)[j], 1, 5)
                l, w = (.29, .115) if j != 2 else (.27, .15)
                a = math.radians(90+r.gauss(0, 7)+(12 if j % 2 else -12))
                s, t = np.meshgrid(np.linspace(0, 1, 6 if k.fine else 2), np.linspace(0, 1, 4 if k.fine else 2), indexing='ij')
                u, v = (s-.5)*l, (t-.5)*w
                up = .078+.034*np.sin(np.pi*np.clip(s*1.15, 0, 1))*(1-(2*t-1)**2) if k.fine else np.full(s.shape, .10)
                g = np.stack([x+u*math.cos(a)-v*math.sin(a), up, z+u*math.sin(a)+v*math.cos(a)], -1)
                k.sheet(g, 'goods', flip=True, uv=np.stack([c[0]+(c[2]-c[0])*s, c[3]-(c[3]-c[1])*t], -1), smooth=k.fine)
        if k.fine:                                          # lemons, and something green along the edge
            domes(k, [(-SIDE+.2+i*.55+r.gauss(0, .06), .09, -.34+r.gauss(0, .02), 1, r.random()*6) for i in range(5)], (.036, .028, .028), paint.uv('skins', 3, 4))
            domes(k, [(-SIDE+.05+i*.069, .10, -.03+r.gauss(0, .004), r.uniform(.8, 1.2), r.random()*6) for i in range(39)], (.036, .034, .026), paint.uv('skins', 11, 4), n=7, rows=3)
    with k.at(-.62, 1.32, -.66):                            # the board with the prices
        k.box(-.34, -.03, -.012, .34, .60, 0, WOOD)
        pane(k, -.31, 0, .31, .57, .002, paint.uv('slate'))
    scales(k, .55, -.62, TOP+.25)
    for i in range(3):                                      # boxes that kept it cold on the way
        k.box(.75-.32*i, 0, 1.02, 1.02-.32*i, .17, 1.38, ('cloth', rgb(236, 238, 238)), 'd', bevel=.012)
    behind(k, 3, ('cloth', rgb(226, 230, 230)))


def baker(k, stock=1.):
    r = Random(11)
    k.box(-SIDE, TOP, BACK+.1, SIDE, TOP+.006, FRONT, ('cloth', rgb(232, 226, 214)), 'd')
    for i in range(4):
        folds(k, -SIDE+.69*i, -SIDE+.69*(i+1), .42, TOP+.01, FRONT+.03, 'wares', uv=paint.uv('check'), seed=i)
    cob, tin, bap, _ = (paint.uv('bread', i, 2) for i in range(4))

    def some(p):
        return r.random() < (1 if stock >= 1 else p)

    def basket(x, z, w, d, h, y=TOP):
        n = 5 if k.fine else 1
        for i in range(n):
            e, a, b, t = .012*(i % 2), y+h*i/n, y+h*(i+.86)/n, .012
            k.boxes([(x-w/2-e, a, z+d/2-t, x+w/2+e, b, z+d/2+t), (x-w/2-e, a, z-d/2-t, x+w/2+e, b, z-d/2+t), (x-w/2-t, a, z-d/2, x-w/2+t, b, z+d/2), (x+w/2-t, a, z-d/2, x+w/2+t, b, z+d/2)],
                    ('oak', rgb(170, 122, 70)), 'd')
    # Tin loaves in a pile, cobs in baskets, baps on a tray, long ones upright.
    n, rows = (12, 5) if k.fine else (6, 2)
    domes(k, [(-1.12+.155*(i+j*.5), TOP+.065+.118*j, -.25, 1, .04*r.gauss(0, 1)) for j in range(3) for i in range(9-j) if some(.45)], (.066, .060, .125), tin, n, rows+1, 6., 150, .42)
    for x in (-.98, -.38):
        basket(x, .52, .52, .44, .13)
        domes(k, [(x+dx+r.gauss(0, .01), TOP+.10+.07*l, .52+dz+r.gauss(0, .01), r.uniform(.94, 1.05), r.random()*6) for l in (0, 1) for dx in ((0,) if l else (-.13, .13)) for dz in (-.11, .11) if some(.5)],
              (.115, .075, .115), cob, n, rows)
    k.box(.02, TOP, .30, .66, TOP+.02, .74, STEEL, 'd')
    domes(k, [(.08+.104*i, TOP+.045+.05*l, .36+.104*j, 1, r.random()*6) for l in range(2) for i in range(6-l) for j in range(4-l) if some(.4)], (.053, .034, .053), bap, 9 if k.fine else 5, 3 if k.fine else 1)
    basket(.98, .50, .40, .34, .22)
    for i in range(9 if stock >= 1 else 4):
        with k.at(.84+.035*i, TOP+.12, .44+.03*(i % 3), roll=r.uniform(-9, 9), tilt=r.uniform(-16, -6)):
            k.tube([(0, 0, 0), (0, .20, 0), (0, .40, 0), (0, .46, 0)], [.028, .032, .030, .010], ('cloth', rgb(196, 134, 68)), 7 if k.fine else 4)
    for j in range(2):                                      # tarts and buns behind
        with k.at(.70, TOP+.02+.16*j, -.12-.26*j, tilt=12):
            k.box(-.60, 0, -.14, .60, .016, .14, WHITE, 'd')
            domes(k, [(-.53+.118*i, .034, -.07+.13*q, 1, r.random()*6) for i in range(10) for q in range(2) if some(.5)], (.048, .030, .048), cob if j else bap, 8 if k.fine else 5, 3 if k.fine else 1)
    for i, x in enumerate((-1.1, -.38, .34, .98)):
        card(k, x, TOP+.16, .80, (3, 7, 6, 3)[i])
    behind(k, 4)


def cheeses(k, stock=1.):
    r = Random(13)
    k.box(-SIDE, TOP, BACK+.1, SIDE, TOP+.006, FRONT, ('cloth', rgb(228, 230, 232)), 'd')
    for i in range(3):
        folds(k, -SIDE+.92*i, -SIDE+.92*(i+1), .36, TOP+.01, FRONT+.03, 'wares', uv=paint.uv('towel'), seed=i)
    rind, pale, blue, white = (paint.uv('cheese', i, 2) for i in range(4))
    full = stock >= 1
    drum(k, -1.02, TOP, -.18, .20, .30, rind, rind)         # whole ones, on top of each other
    if full:
        drum(k, -1.02, TOP+.30, -.18, .195, .26, rind, rind)
    drum(k, -.48, TOP, -.20, .20, .26, rind, pale, arc=.75 if full else .5, a0=-1.2, cut=pale)
    drum(k, .06, TOP, -.18, .17, .13, white, white, arc=.8 if full else .4, a0=-1.4, cut=white)
    drum(k, .50, TOP, -.20, .13, .22, rind, blue, arc=.8 if full else .6, a0=-1.3, cut=blue)
    drum(k, .98, TOP, -.18, .19, .10, pale, pale, arc=.85, a0=-1.3, cut=pale)
    k.box(-1.26, TOP+.006, .10, 1.26, TOP+.02, .74, WOOD, 'd', bevel=.006)
    for i in range(9):                                      # pieces on a board
        for j in range(3):
            if not full and r.random() < .5:
                continue
            c = (pale, blue, white, pale, rind)[(i+j) % 5]
            drum(k, -1.14+.285*i+r.gauss(0, .01), TOP+.02, .22+.17*j, .145, .07, c, c, 6, .14, 1.1+r.gauss(0, .1), c)
    if k.fine:
        with k.at(.40, TOP+.006, -.50):                     # eggs
            for i in range(3 if full else 1):
                k.box(-.15, .055*i, -.13, .15, .055*i+.03, .13, ('cloth', rgb(150, 146, 140)), 'd')
            domes(k, [(-.12+.048*i, .055*(3 if full else 1), -.10+.048*j, 1, 0) for i in range(6) for j in range(5) if full or r.random() < .5], (.021, .028, .021), paint.uv('skins', 10, 4), 7, 3)
        for i in range(11 if full else 5):                  # honey and pickle
            k.lathe([(.034, 0), (.036, .01), (.036, .075), (.030, .085), (.032, .088), (.032, .105), (0, .106)], 10, ('gloss', rgb(*((176, 104, 26), (96, 40, 24), (190, 140, 60))[i % 3])), (-.72+.085*i, TOP, -.52))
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
    for c, x in ((0, -.62), (3, .10), (1, .82)) if stock >= 1 else ((2, .1),):
        for row, n in ((0, 4), (1, 3), (2, 2)):             # rolls in a heap
            for i in range(n):
                roll(k, x+r.gauss(0, .015), TOP+.135*row*.88, .40-.17*i-.085*row, .078, .66, cells[(c+i+2*row) % 5], r.gauss(0, 2.5))
    for i, c in enumerate((3, 0, 4, 2)):                    # lengths over the back rail
        folds(k, -1.24+.62*i, -.70+.62*i, 1.16+.1*(i % 2), 2.16, -.80, 'wares', uv=cells[c], two=True, seed=i)
    u = paint.uv('knit')
    w = (u[2]-u[0])/4
    piles = 5 if stock >= 1 else 2
    for i in range(4):                                      # jumpers
        x = -1.18+.29*i
        for j in range(piles):
            y = TOP+.01+.05*j
            k.box(x-.13, y, .58, x+.13, y+.046, .84, ('cloth', rgb(*((108, 34, 38), (168, 154, 122), (52, 72, 92), (60, 84, 62))[(i+j) % 4])), 'd', bevel=.016)
        e = (i+piles-1) % 4
        flat(k, x-.115, .595, x+.115, .825, TOP+.01+.05*piles-.002, (u[0]+w*e+.002, u[1], u[0]+w*(e+1)-.002, u[3]), 'wares')
    with k.at(.72, TOP+.02, .70, tilt=10):                  # buttons by the card
        k.box(-.44, 0, -.15, .44, .03, .15, WOOD, 'd')
        for i in range(2):
            flat(k, -.43+.435*i, -.14, -.005+.435*i, .14, .032, paint.uv('buttons'), 'wares')
    card(k, -.75, TOP+.30, .74, 6)
    card(k, .1, TOP+.47, .20, 7)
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
    card(k, -.9, TOP+.14, .84, 6)
    card(k, .75, TOP+.05, .82, 7)
    behind(k, 8, ('cloth', rgb(170, 134, 88)))


def books(k, stock=1.):
    r = Random(29)
    red, box = ('cloth', rgb(86, 40, 40)), ('cloth', rgb(164, 126, 82))
    k.box(-SIDE, TOP, BACK+.1, SIDE, TOP+.006, FRONT, red, 'd')
    folds(k, -SIDE-.01, SIDE+.01, .16, TOP+.01, FRONT+.03, red)
    for row in range(3):                                    # shelves of them, their backs to the front
        y, z = TOP+.02+.245*row, -.18-.17*row
        k.box(-SIDE+.05, y-.02, z-.15, SIDE-.05, y, z+.02, WOOD)
        for i in range(5):
            if stock < 1 and r.random() < .3:
                continue
            x = -1.30+.52*i
            pane(k, x, y, x+.50, y+.215, z, paint.uv('spines' if (row+i) % 3 else 'hardbacks', (row+i) % 2, 1, 2))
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
                pane(k, -.157, 0, .157, .314, 0, paint.uv('records', (i*3+row) % 4, 2), two=k.fine)
    for i in range(6):                                      # the good ones, out of reach
        if stock >= 1 or i % 3 != 1:
            with k.at(-1.05+.42*i, 1.62+.02*(i % 2), -.78, tilt=-5):
                pane(k, -.157, 0, .157, .314, 0, paint.uv('records', (i+1) % 4, 2), two=k.fine)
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
    for i in range(4):                                      # shilling trays
        with k.at(-1.03+.69*i, TOP+.01, .60, tilt=9, turn=r.gauss(0, 1.5)):
            k.boxes([(-.31, 0, .205, .31, .06, .22), (-.31, 0, -.22, .31, .07, -.205), (-.31, 0, -.22, -.295, .065, .22), (.295, 0, -.22, .31, .065, .22)], 'planks', 'd')
            flat(k, -.30, -.21, .30, .21, .035 if stock >= 1 else .015, paint.uv('tools'), 'wares', ao=.9)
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
    card(k, -.7, TOP+.10, .83, 6)
    card(k, .7, TOP+.10, .83, 7)
    card(k, 0, TOP+.10, .28, 3)
    behind(k, 11)


# ------------------------------------------------------------------------------------------------- the stall itself
def frame(k):
    """What stands there on a Monday, too: tubes, boards, the canvas rolled up on the back rail and tied."""
    b = .02
    for x in (-1.29, 1.29):
        for z, h in ((-.78, 2.55), (.76, 2.27)):
            k.box(x-b, 0, z-b, x+b, h, z+b, STEEL, 'd')
        k.bars([(x, 2.53, -.78), (x, .72, -.78)], [(x, 2.25, .78), (x, .72, .78)], .034, STEEL)
    k.bars([(-1.32, 2.53, -.78), (-1.32, 2.25, .76), (-1.29, .70, -.76), (-1.29, .70, .76), (-1.29, .10, -.78)], [(1.32, 2.53, -.78), (1.32, 2.25, .76), (1.29, .70, -.76), (1.29, .70, .76), (1.29, .10, -.78)], .034, STEEL)
    n = 7 if k.fine else 1
    w, gap = (FRONT-BACK)/n, .004 if k.fine else 0
    for i in range(n):
        k.box(-SIDE, TOP-.055, BACK+w*i+gap, SIDE, TOP, BACK+w*(i+1)-gap, 'planks', bevel=.006)
    if k.fine:                                              # the roll sags between its ties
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
            c = paint.uv('fish', 0, 1, 5)
            s, t = np.meshgrid(np.linspace(0, 1, 6 if k.fine else 2), np.linspace(0, 1, 4 if k.fine else 2), indexing='ij')
            for way in (1, -1):
                y = way*(.004+.03*np.sin(np.pi*np.clip(s*1.15, 0, 1))*(1-(2*t-1)**2))
                k.sheet(np.stack([(s-.5)*.29, y, (t-.5)*.115], -1), 'goods', flip=way > 0, uv=np.stack([c[0]+(c[2]-c[0])*s, c[3]-(c[3]-c[1])*t], -1), smooth=k.fine)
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
            pane(k, -.157, -.157, .157, .157, .002, paint.uv('records', 1, 2), two=True)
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
        code = kit.hashlib.sha1((kit._source('market')+kit._source('market_paint')).encode()).hexdigest()[:12]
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
PROPS = {'stall_top': (maker(canvas, 'stall_top', shade=(frame,)), 90, None), 'market_sheeted': (maker(sheeted, 'market_sheeted', shade=over), 70, None), 'market_spilt': (maker(spilt, 'market_spilt'), 40, None),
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
