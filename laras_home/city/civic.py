"""City Hall with its dome, the market hall of iron and glass, the Halcyon theatre, the Sovereign cinema.

Metres; z is the front, y from the pavement there.
"""
import math

import numpy as np

from boats import BOXES
from harbour import clock
from kit import Hole, arch, disc, rect, rgb
from masonry import (BLACK, BLUE_BRICK, CREAM, RED_BRICK, SAND, SLATE, STOCK, STONE, chimney, cornice, mansard, pediment, quoins, rose, statue, storeys, voussoirs)

G, P = 'gloss', 'plating'
PORT = ('stucco', rgb(238, 233, 218))                       # the white stone of the city hall
LEAD = ('metal', rgb(120, 130, 132))
GOLD, PINK, SKY, RUBY = rgb(255, 196, 80), rgb(255, 80, 150), rgb(110, 210, 255), rgb(255, 50, 60)


def ringed(x0, x1, z0, z1):
    return [(x0, z1), (x1, z1), (x1, z0), (x0, z0)]


def dome(k, x, y, z, r, h, m='copper', ribs=8, lantern=True, n=32, rib=STONE):
    """A dome of height h over a drum's edge, with ribs, and a stone lantern on it."""
    n = n if k.fine else 12
    t = np.linspace(0, math.pi/2-.16, 9 if k.fine else 5)
    prof = [(r*math.cos(q), y+h*math.sin(q)/math.sin(math.pi/2-.16)) for q in t]
    k.lathe(prof, n, m, (x, 0, z), cap=False)
    for i in range(ribs):
        a = 2*math.pi*(i+.5)/ribs
        p = np.array([(x+(q+.03*r)*math.cos(a), yy, z-(q+.03*r)*math.sin(a)) for q, yy in prof])
        k.line(p, r*.055, rib, r*.04, up=(math.cos(a), .3, -math.sin(a)))
    top = y+h
    if lantern:
        q = r*.17
        k.lathe([(q*1.5, top-.02*r), (q*1.5, top+.04*r), (q, top+.06*r), (q, top+.36*r), (q*1.4, top+.40*r), (q*1.35, top+.44*r), (q*.7, top+.60*r), (q*.12, top+.74*r), (q*.3, top+.80*r), (0, top+.90*r)],
                12 if k.fine else 6, rib, (x, 0, z), cap=False)
        for i in range(6 if k.fine else 0):
            with k.at(x, 0, z, i*60):
                k.ngon(arch(0, top+.1*r, q*.6, .22*r, n=4), q*1.0, ('lamp', rgb(255, 220, 150)))


# ---------------------------------------------------------------------------------------------------- City Hall
def cityhall(k):
    """1903, white stone, 58 m: a rusticated foot, an order of columns through two floors, pavilions, a tower with a dome and a gilded ship."""
    L, D = 29., 15.
    fine = k.fine
    low = dict(h=5.6, w=1.7, kind='arch', head='wedge', sill=1., top=3.7, band=.45, cols=2, rows=4, m=('stucco', rgb(214, 208, 192)), trim=PORT, deep=.35)
    mid = dict(h=6.2, w=1.6, kind='rect', head='pediment', sill=1., top=3.6, cols=2, rows=5, m=PORT, trim=PORT, deep=.3)
    up = dict(h=4.3, w=1.45, kind='rect', head='plain', sill=.9, top=2.3, band=.0, cols=2, rows=3, m=PORT, trim=PORT, deep=.3)
    H = 16.1
    faces = [(0, -22., 22., 11, D-1.2, 0), (180, -22., 22., 11, D-1.2, 0), (90, -D+1.2, D-1.2, 6, L, 0), (270, -D+1.2, D-1.2, 6, L, 0)]
    for turn, a, b, n, z, _ in faces:
        with k.at(0, 0, 0, turn):
            skip = [(j, i) for j in range(3) for i in ((4, 5, 6) if turn == 0 else ())]
            storeys(k, a, b, 0, [low, mid, up], n, PORT, z, PORT, (G, rgb(60, 66, 64)), skip=skip)
            w = (b-a)/n
            for i in range(n+1):                            # giant half columns
                x = a+w*i
                if turn == 0 and 3 < i < 8 or i in (0, n):
                    continue
                k.lathe([(.62, 5.6), (.62, 6.), (.5, 6.2), (.52, 9.), (.43, 14.6), (.46, 14.7), (.62, 15.5), (.72, 15.9)], 12 if fine else 6, PORT, (x, 0, z+.12), cap=False)
                k.box(x-.75, 5.6, z, x+.75, 5.95, z+.95, PORT, 'b')
                k.box(x-.72, 15.7, z, x+.72, H, z+.9, PORT, 'b')
    for sx in (-1, 1):                                      # corner pavilions, a little proud, with domes
        for sz in (-1, 1):
            x0, x1 = sorted((sx*21.8, sx*(L+.6)))
            z0, z1 = sorted((sz*(D-8.), sz*(D+.4)))
            c, d = (x0+x1)/2, (z0+z1)/2
            for turn, w, dd in ((0, (x1-x0)/2, z1-d), (90, (z1-z0)/2, x1-c), (180, (x1-x0)/2, d-z0), (270, (z1-z0)/2, c-x0)):
                with k.at(c, 0, d, turn):
                    if (turn == 0 and sz < 0) or (turn == 180 and sz > 0) or (turn == 90 and sx < 0) or (turn == 270 and sx > 0):
                        k.wall(-w, 0, w, H, dd, PORT, [], .3)
                        continue
                    storeys(k, -w+.7, w-.7, 0, [low, mid, up], 2, PORT, dd, PORT, (G, rgb(60, 66, 64)))
                    for s in (-1, 1):
                        a, b = sorted((s*(w-.75), s*w))
                        k.box(a, 0, dd-.3, b, H, dd+.02, PORT, 'b')
                        quoins(k, s*w, .2, H-.2, dd, PORT, .9, .5, .09, -s)
            ring = ringed(x0, x1, z0, z1)
            cornice(k, ring, H, 1.1, PORT, brackets=.9)
            k.sweep(ring, [(-.1, H+1.1), (-.1, H+3.2), (.1, H+3.3), (.1, H+3.5), (-.4, H+3.5)], PORT)
            k.slab(ring, H+3.4, 'felt')
            k.lathe([(3., H+3.4), (3., H+4.8), (3.25, H+4.9), (3.25, H+5.2)], 16 if fine else 8, PORT, (c, 0, d), cap=False)
            for i in range(8):
                with k.at(c, 0, d, i*45):
                    k.ngon(disc(0, H+4.1, .38, 10), 3.0, (G, rgb(36, 40, 40)))
            dome(k, c, H+5.2, d, 3.1, 2.9, 'copper', 8, True, 20, PORT)
            for ex in (x0+.5, x1-.5):
                for ez in (z0+.5, z1-.5):
                    k.lathe([(.35, H+3.5), (.3, H+3.8), (.5, H+4.2), (.42, H+4.6), (.1, H+4.8), (.18, H+5.), (0, H+5.2)], 8 if fine else 5, PORT, (ex, 0, ez), cap=False)
    body = ringed(-22., 22., -D+1.2, D-1.2)
    for z, s in ((D-1.2, 1.), (-D+1.2, -1.)):
        path = [(-22., z), (22., z)]
        cornice(k, path, H, 1.1, PORT, closed=False, brackets=.9, side=s)
        for a, b in ((-22., -5.6), (5.6, 22.)) if s > 0 else ((-22., 22.),):
            k.balustrade((a, z-.2), (b, z-.2), H+1.1, PORT, 1.3, .42, .34, 4.)
    for x, s in ((L, 1), (-L, -1)):
        cornice(k, [(x, D-1.2), (x, -D+1.2)][::s], H, 1.1, PORT, closed=False, brackets=.9)
    k.slab(body, H+.9, 'felt')
    k.slab([(L, 7), (22, 7), (22, -7), (L, -7)], H+.9, 'felt')
    k.slab([(-22, 7), (-L, 7), (-L, -7), (-22, -7)], H+.9, 'felt')
    mansard(k, -20.5, 20.5, -D+2.6, D-2.6, H+1., 4.6, 3.6, SLATE, 'copper', dormers=4., win=1.2, trim=PORT)
    for x in (-15., -8., 8., 15.):
        chimney(k, x, -4., H+3., H+9., 2., 1., PORT, 5)
    # the portico: steps, six columns, a pediment with figures
    zf = D-1.2
    k.boxes([(-7.4-.4*i, 0, zf, 7.4+.4*i, 1.6-.2*i, zf+5.6+.42*i) for i in range(8)] if fine else [(-7.8, 0, zf, 7.8, 1.6, zf+6.), (-9., 0, zf, 9., .8, zf+7.4)], 'granite', 'bd')
    k.wall(-6.2, 0, 6.2, H, zf, PORT, [arch(x, 1.6, 2.4, 6.6) for x in (-3.9, 0, 3.9)]+[rect(x, 10.4, 1.6, 3.2) for x in (-3.9, 0, 3.9)], .5, open_=False)
    for x in (-3.9, 0, 3.9):
        o = arch(x, 1.6, 2.4, 6.6)
        k.glaze(o, zf, .45, 4, 6, (G, rgb(58, 40, 28)), .09)
        k.around(o, .3, zf, .12, PORT, 1.6)
        k.box(x-1.2, 1.6, zf-.45, x+1.2, 4.6, zf-.3, ('planks', rgb(200, 160, 120)))
        k.glaze(rect(x, 10.4, 1.6, 3.2), zf, .4, 2, 4, (G, rgb(60, 66, 64)))
        k.around(rect(x, 10.4, 1.6, 3.2), .2, zf, .08, PORT)
    for x in np.linspace(-6., 6., 6):
        k.column(x, zf+4.4, 1.6, H-.9, .62, PORT, 20 if fine else 8)
    for x in (-6., 6.):
        k.column(x, zf+1., 1.6, H-.9, .6, PORT, 20 if fine else 8)
    k.box(-6.9, H-.9, zf, 6.9, H+.1, zf+5.2, PORT, 'b')
    k.box(-6.7, H-.95, zf, 6.7, H-.9, zf+5., PORT, 'b')
    cornice(k, [(-6.9, zf), (-6.9, zf+5.2), (6.9, zf+5.2), (6.9, zf)], H+.1, 1., PORT, closed=False, brackets=.8)
    pediment(k, -6.9, 6.9, H+1.1, 3.4, zf+5., .8, PORT, back=5.)
    for x, h in ((-3.6, 1.3), (-2.2, 1.7), (0, 2.5), (2.2, 1.7), (3.6, 1.3)):
        statue(k, x, H+1.25, zf+5.6, h, PORT, fine)
    with k.at(0, 0, zf):
        k.letters('CITY HALL', 0, H-.72, 5.2, .6, ('gilt'), deep=.05)
    for x in (-6.9, 0, 6.9):
        statue(k, x, H+1.2 if x else H+4.7, zf+4.6, 2.3, PORT)
    # the tower: a square shaft, a clock stage, a ring of columns, the dome, a ship for a weather vane
    zt = 3.
    with k.at(0, 0, zt):
        s, y0, y1 = 5., H, 30.
        ring = ringed(-s, s, -s, s)
        for t in range(4):
            with k.at(0, 0, 0, 90*t):
                o = arch(0, y0+3., 2.4, 7.)
                k.wall(-s, y0-2, s, y1, s, PORT, [o], .5)
                k.glaze(o, s, .45, 3, 6, (G, rgb(60, 66, 64)))
                k.around(o, .4, s, .15, PORT, o.lo[1])
                k.balustrade((-1.6, s+.5), (1.6, s+.5), y0+2.2, PORT, 1., .4, .25)
                k.box(-1.8, y0+1.8, s, 1.8, y0+2.2, s+.8, PORT, 'b')
                for d in (-1, 1):
                    quoins(k, d*s, y0+1, y1-.3, s, PORT, 1.3, .6, .1, -d)
                clock(k, 0, y1+4.3, s+.02, 2.15)
                k.around(disc(0, y1+4.3, 2.3, 28), .5, s-.1, .25, PORT)
                k.wall(-s+.2, y1+1.1, s-.2, y1+8., s-.1, PORT, [], .3)
                pediment(k, -2.9, 2.9, y1+7.2, 1.6, s-.05, .5, PORT, back=.5)
                k.lathe([(.6, y1+8.), (.5, y1+8.5), (.95, y1+9.3), (.8, y1+10.1), (.2, y1+10.5), (.35, y1+10.8), (0, y1+11.4)], 8 if fine else 5, PORT, (s-.8, 0, s-.8), cap=False)
        cornice(k, ring, y1, 1.1, PORT, brackets=.9)
        cornice(k, [(x*.96, z*.96) for x, z in ring], y1+7.8, .9, PORT, brackets=.8)
        y = y1+8.7
        k.lathe([(4.4, y-.1), (4.4, y+.8), (3.1, y+.8), (3.1, y+7.4)], 24 if fine else 10, PORT, cap=False)
        for i in range(12):                                 # the colonnade
            a = 2*math.pi*(i+.5)/12
            k.column(3.95*math.cos(a), 3.95*math.sin(a), y+.8, y+6.9, .36, PORT, 10 if fine else 5, square=False)
            with k.at(0, 0, 0, i*30.):
                o = arch(0, y+1.3, 1., 4.6, n=5)
                k.glaze(o, 3.06, 0, 2, 4, (G, rgb(60, 66, 64)))
        n = 32 if fine else 12
        k.lathe([(4.4, y+6.9), (4.5, y+7.3), (4.9, y+7.5), (4.9, y+7.8), (4.1, y+7.9), (4.1, y+8.8), (4.3, y+8.9), (4.3, y+9.2)], n, PORT, cap=False)
        dome(k, 0, y+9.2, 0, 4.15, 5., 'copper', 12, True, 36, 'gilt')
        yt = y+9.2+5.+4.15*.9
        k.tube([(0, yt-.3, 0), (0, yt+2.4, 0)], .06, 'gilt', 6)
        with k.at(0, yt+1.5, 0, 25):                        # the ship
            k.poly([(-1., 0, .05), (1.1, .1, .05), (.8, -.45, .05), (-.8, -.45, .05)][::-1], 'gilt')
            k.poly([(-1., 0, -.05), (1.1, .1, -.05), (.8, -.45, -.05), (-.8, -.45, -.05)], 'gilt')
            for x, h in ((-.5, .9), (.05, 1.25), (.6, .9)):
                k.box(x-.28, .1, -.04, x+.28, .1+h, .04, 'gilt')


# ---------------------------------------------------------------------------------------------------- the market
def market(k):
    """The Market Hall of 1874, 34 x 60 m, its long axis z: brick and coloured stone outside, one forest of iron within. Open at both ends."""
    W, D, H = 17., 30., 7.
    iron, red, cream = (P, rgb(40, 84, 78)), (G, rgb(160, 44, 36)), (G, CREAM)
    fine = k.fine
    for turn in (0, 180):                                   # the fronts: an arch as wide as a street between two domed towers
        with k.at(0, 0, 0, turn):
            o = arch(0, 0, 8.4, 9.2)
            side = [arch(x, 0, 2.6, 4.6) for x in (-7.2, 7.2)]
            k.wall(-9.6, 0, 9.6, 12.4, D, RED_BRICK, [o]+side, .7, open_=True, back=True)
            for h, w in [(o, .7)]+[(h, .4) for h in side]:
                voussoirs(k, h, D, w, .1, (SAND, RED_BRICK), foot=0.)
            top = Hole(np.array([(-4.2, 4.9), (4.2, 4.9)]+[tuple(p) for p in o.p[2:]]))
            k.ngon(top, D-.4, 'soot')
            k.ngon(top, D-.46, 'soot', np.tile((1., 0.), (len(top.p), 1)), back=True)
            for i in range(1, 12):
                a = math.pi*i/12
                k.bars([(.9*math.cos(a), 5.+.9*math.sin(a), D-.38)], [(4.1*math.cos(a), 5.+4.1*math.sin(a), D-.38)], .09, iron, up=(0, 0, 1))
            k.box(-4.2, 4.6, D-.6, 4.2, 5.0, D-.2, iron)
            k.letters('MARKET', 0, 10.35, D, 1.1, 'gilt', deep=.08)
            k.box(-9.6, 9.9, D, 9.6, 10.15, D+.16, SAND, 'b')
            cornice(k, [(-9.6, D), (9.6, D)], 12., .9, SAND, closed=False, brackets=.8)
            pediment(k, -5., 5., 12.9, 3.6, D-.3, .4, SAND, back=.8)
            clock(k, 0, 14.35, D+.12, 1.05)
            statue(k, 0, 16.9, D-.2, 2.2, SAND)
            for s in (-1, 1):
                with k.at(s*12.6, 0, D-3.1):                # the corner towers
                    a = 3.1
                    for t in range(4):
                        with k.at(0, 0, 0, 90*t):
                            hs = [arch(0, .9, 2.8, 3.8, .7), arch(-.9, 6.6, 1.1, 3.), arch(.9, 6.6, 1.1, 3.)]
                            k.wall(-a, 0, a, 12.4, a, RED_BRICK, hs, .4)
                            k.glaze(hs[0], a, .3, 3, 2, cream, glass='shop')
                            for h in hs[1:]:
                                voussoirs(k, h, a, .25, .06, (SAND, RED_BRICK))
                                k.glaze(h, a, .3, 2, 4, cream, sill=SAND)
                            k.box(-a, 5.2, a, a, 5.6, a+.2, SAND, 'b')
                            for q in (-1, 1):
                                quoins(k, q*a, 0, 12., a, SAND, .8, .5, .07, -q)
                            k.ngon(disc(0, 14., .62, 14), 2.62, ('lamp', rgb(255, 214, 140)))
                    cornice(k, ringed(-a, a, -a, a), 12.2, .8, SAND, brackets=.8)
                    k.lathe([(3.1, 12.9), (2.7, 13.), (2.7, 15.), (3., 15.2), (3., 15.5)], 16 if fine else 8, SAND, cap=False)
                    dome(k, 0, 15.5, 0, 2.85, 3.6, 'copper', 8, True, 20, 'gilt')
    for turn, s in ((90, 1), (270, -1)):                    # the long sides: shops let into the arches, high windows
        with k.at(0, 0, 0, turn):
            n, b = 12, (2*D-12.4)/12
            hs = [arch(-D+6.2+b*(i+.5), .0, b-1., 4.7, .9) for i in range(n)]
            k.wall(-D+6., 0, D-6., H, W-1., RED_BRICK, hs, .4)
            for i, h in enumerate(hs):
                voussoirs(k, h, W-1., .32, .07, (SAND, BLUE_BRICK), foot=0.)
                k.glaze(h, W-1., .3, 3, 1, (G, (rgb(30, 60, 50), rgb(90, 26, 26), rgb(24, 38, 74))[i % 3]), .09, glass='shop')
                k.poly([(h.lo[0]-.1, 3.5, W-.98), (h.hi[0]+.1, 3.5, W-.98), (h.hi[0]+.1, 3.1, W+.7), (h.lo[0]-.1, 3.1, W+.7)][::-1], ('cloth', BOXES[(i*3) % 8]))
                k.poly([(h.lo[0]-.1, 3.48, W-.98), (h.hi[0]+.1, 3.48, W-.98), (h.hi[0]+.1, 3.08, W+.7), (h.lo[0]-.1, 3.08, W+.7)], ('cloth', BOXES[(i*3) % 8]))
            cornice(k, [(-D+6., W-1.), (D-6., W-1.)], H-.2, .8, SAND, closed=False, brackets=.8)
    # iron: two rows of columns, a high nave with a clerestory, lean-to aisles of glass
    xs, zs = (-6.6, 6.6), np.linspace(-D+1., D-1., 11)
    yn, yr = 11.6, 16.2
    for s in xs:
        for z in zs:
            k.column(s, z, .1, 7.2, .2, iron, 10 if fine else 5, square=False)
            k.tube([(s, 7.2, z), (s, yn, z)], .12, iron, 6 if fine else 4)
            if fine:                                        # brackets with a ring in them
                for d in (-1, 1):
                    k.line([(s, 5.8, z), (s, 6.9, z+d*.8), (s, 7.2, z+d*2.1)], .12, red, up=(1, 0, 0))
                k.line([(s, 5.8, z), (s*.86, 7.6, z), (s*.62, yn-.2, z)], .1, red, up=(0, 0, 1))
        k.box(s-.12, 7.2, -D+.7, s+.12, 7.65, D-.7, iron)
        k.box(s-.12, yn-.2, -D+.7, s+.12, yn+.15, D-.7, iron)
        for m, o, uv in (('soot', .06*np.sign(s), None), ('soot', -.06*np.sign(s), [(1, 0)]*4)):              # the clerestory
            q = [(s+o, 7.7, D-.7), (s+o, 7.7, -D+.7), (s+o, yn-.2, -D+.7), (s+o, yn-.2, D-.7)]
            k.poly(q if o > 0 else q[::-1], m, uv=uv)
    for s in (-1, 1):
        for (xa, ya), (xb, yb) in (((s*7.2, yn), (0, yr)), ((s*(W-1.), H+.2), (s*6.6, 9.4))):
            nrm = np.array([yb-ya, abs(xb-xa)])
            nrm /= np.linalg.norm(nrm)
            q = [(xa, ya, -D+.6), (xa, ya, D-.6), (xb, yb, D-.6), (xb, yb, -D+.6)]
            q = q if s < 0 else q[::-1]
            k.poly(q, 'soot')
            k.poly([(x, y-.05, z) for x, y, z in q[::-1]], 'soot', uv=[(1, 0)]*4)
            n = 36 if fine else 11
            z = np.linspace(-D+.7, D-.7, n)
            k.bars(np.stack([0*z+xa, 0*z+ya, z], 1), np.stack([0*z+xb, 0*z+yb, z], 1), .07, iron, .16)
        for z in zs if fine else ():
            k.bars([(s*6.6, yn, z), (s*6.6, 7.4, z)], [(0, yr-.2, z), (s*(W-1.), H-.1, z)], .16, iron, .26)
            k.bars([(s*6.6, yn, z)], [(0, yn+1.4, z)], .06, iron)
    for t in (0, 180):                                      # the nave's gables
        with k.at(0, 0, 0, t):
            q = [(-7.2, yn, D-.62), (7.2, yn, D-.62), (0, yr, D-.62)]
            k.poly(q, 'soot')
            k.poly([(x, y, z-.06) for x, y, z in q[::-1]], 'soot', uv=[(1, 0)]*3)
    k.box(-1.6, yr-.3, -D+4, 1.6, yr+1., D-4, iron, 'd')
    with k.at(0, 0, 0, 90):
        k.gable(-D+4, D-4, -1.9, 1.9, yr+1., .9, 'soot', .1, iron)
    with k.at(0, yr-.2, 0):                                 # a cupola in the middle
        a = (np.arange(8)+.5)*math.pi/4
        ring = np.stack([3.4*np.cos(a), 3.4*np.sin(a)], 1)
        k.sweep(ring, [(0, -.8), (0, 2.6), (.4, 2.8), (.4, 3.1)], iron)
        for i in range(8):
            with k.at(0, 0, 0, i*45):
                k.glaze(rect(0, .3, 2.1, 2.), 3.15, 0, 3, 2, cream, .05, 'soot', lit=False)
        k.lathe([(3.7, 3.1), (3.1, 4.8), (1.2, 6.4), (.5, 6.9), (.5, 7.8), (.7, 7.9), (.1, 9.4), (0, 10.4)], 8, 'copper', a0=math.pi/8, cap=False)
    # inside: tiles, stalls in rows, a clock, a gallery at the far end
    k.floor(-W+1.3, -D+.6, W-1.3, D-.6, .08, 'yorkstone', cell=4.)
    if not fine:
        return
    r = np.random.default_rng(1874)
    import market_paint as mpaint
    signs = ('FRUIT', 'CHEESE', 'FISH', 'FLOWERS', 'MEAT', 'BREAD', 'EGGS', 'TEA', 'BOOKS', 'WOOL', 'SWEETS', 'POTS')
    enamel = (rgb(22, 54, 42), rgb(82, 24, 28), rgb(24, 38, 66), rgb(44, 52, 34))

    def hflat(x0, z0, x1, z1, y, cell, mat='goods', bulge=0., n=2):
        n = n if bulge else 1
        gx, gz = np.meshgrid(np.linspace(x0, x1, n+1), np.linspace(z0, z1, n+1), indexing='ij')
        s, t = (gx-x0)/(x1-x0), (gz-z0)/(z1-z0)
        g = np.stack([gx, y+bulge*(1-(2*s-1)**2)*(1-(2*t-1)**2), gz], -1)
        uv = np.stack([cell[0]+(cell[2]-cell[0])*s, cell[3]-(cell[3]-cell[1])*t], -1)
        k.sheet(g, mat, flip=True, smooth=bool(bulge), uv=uv, ao=.9)

    def hcrate(x, y, z, w, d, cell, mat='goods', tilt=8.):
        with k.at(x, y, z, tilt=tilt):
            k.boxes([(-w/2, 0, d/2-.018, w/2, .09, d/2), (-w/2, 0, -d/2, w/2, .10, -d/2+.018),
                     (-w/2, 0, -d/2, -w/2+.018, .095, d/2), (w/2-.018, 0, -d/2, w/2, .095, d/2)], 'planks', 'd')
            hflat(-w/2+.02, -d/2+.02, w/2-.02, d/2-.02, .078, cell, mat, bulge=.035, n=3)

    def dress_hall_stall(trade):
        white = (G, rgb(236, 236, 230))
        oak = ('oak', rgb(186, 148, 102))
        if trade == 'FRUIT':
            cells = [mpaint.uv('apple'), mpaint.uv('orange'), mpaint.uv('russet'), mpaint.uv('strawberry'), mpaint.uv('plum', 0, 1, 2), mpaint.uv('lemon', 1, 2)]
            for i in range(6):
                hcrate(-1.26+.505*(i % 6), 1.03, .58, .46, .52, cells[i], tilt=10.)
            for i in range(4):
                hcrate(-1.12+.75*i, 1.12, -.15, .64, .54, cells[(i+2) % 6], tilt=10.)
            k.box(-1.55, 1.02, -.92, 1.55, 1.12, -.55, ('cloth', rgb(28, 72, 42)), 'd')
        elif trade == 'CHEESE':
            k.box(-1.55, 1.02, -1.05, 1.55, 1.04, 1.05, ('cloth', rgb(234, 230, 220)), 'd')
            k.box(-1.45, 1.04, .08, 1.45, 1.07, .96, oak, 'd')
            hflat(-1.40, .12, -.06, .92, 1.076, mpaint.uv('cheese', 3, 2), bulge=.02, n=3)
            hflat(.06, .12, 1.40, .92, 1.076, mpaint.uv('cheese', 3, 2), bulge=.02, n=3)
            for i, (cx, cr, ch, cc) in enumerate(((-1.05, .17, .12, rgb(220, 186, 118)), (-.48, .15, .11, rgb(228, 142, 46)),
                                                  (.08, .13, .14, rgb(212, 206, 184)), (.62, .16, .10, rgb(232, 204, 132)), (1.12, .14, .09, rgb(238, 232, 214)))):
                k.lathe([(cr, 1.04), (cr, 1.04+ch), (0, 1.04+ch+.005)], 12, ('cloth', cc), (cx, 0, -.42), cap=False)
        elif trade == 'FISH':
            with k.at(0, 1.04, .92, tilt=9):
                k.box(-1.60, 0, -1.80, 1.60, .06, 0, white, 'd')
                k.box(-1.60, .06, -.03, 1.60, .12, 0, ('chrome', rgb(206, 212, 218)), 'd')
                for i in range(4):
                    x0 = -1.54+i*.77
                    bed = mpaint.uv('ice', 0 if i < 2 else 1, 1, 2)
                    hflat(x0, -1.72, x0+.73, -.90, .078, bed, bulge=.03, n=3)
                    hflat(x0, -.86, x0+.73, -.06, .078, bed, bulge=.03, n=3)
        elif trade == 'FLOWERS':
            pots = (('metal', rgb(156, 160, 164)), (G, rgb(34, 68, 44)), (G, rgb(30, 32, 34)))
            for j, z in enumerate((-.65, .05, .68)):
                for i in range(5):
                    x = -1.24+.62*i+(j % 2)*.08
                    k.lathe([(.09, 1.02), (.13, 1.32), (.14, 1.33), (.12, 1.32)], 8, pots[(i+j) % 3], (x, 0, z), cap=False)
                    for a in (0, 60, 120):
                        ca, sa = math.cos(math.radians(a))*.22, math.sin(math.radians(a))*.22
                        t0 = .5*((i+j) % 2)
                        k.quads([[(x-ca, 1.24, z-sa), (x+ca, 1.24, z+sa), (x+ca, 1.78, z+sa), (x-ca, 1.78, z-sa)]], 'flowers',
                                uv=[[(t0, 0.), (t0+.5, 0.), (t0+.5, 1.), (t0, 1.)]], n=[(0, .9, .3)]*4, two=True)
        elif trade == 'MEAT':
            k.box(-1.60, 1.02, -1.05, 1.60, 1.08, 1.05, white, 'd')
            k.box(-1.56, 1.08, 1.02, 1.56, 1.24, 1.06, ('chrome', rgb(202, 208, 212)), 'd')
            for i in range(4):
                x0 = -1.48+i*.74
                c_uv = mpaint.uv('fish', i % 2, 2)
                k.box(x0, 1.08, -.78, x0+.68, 1.13, .88, ('chrome', rgb(214, 218, 220)), 'd')
                hflat(x0+.03, -.74, x0+.65, .04, 1.14, c_uv, bulge=.028, n=3)
                hflat(x0+.03, .08, x0+.65, .84, 1.14, mpaint.uv('fish', (i+1) % 2, 2), bulge=.028, n=3)
        elif trade == 'BREAD':
            k.box(-1.58, 1.02, -1.05, 1.58, 1.04, 1.05, ('cloth', rgb(236, 228, 210)), 'd')
            for i in range(4):
                hcrate(-1.14+.76*i, 1.04, .46, .66, .66, mpaint.uv('bread', 2 if i % 2 == 0 else 3, 2), tilt=8.)
            for i in range(4):
                hcrate(-1.14+.76*i, 1.14, -.42, .66, .58, mpaint.uv('bread', 3 if i % 2 == 0 else 2, 2), tilt=10.)
        elif trade == 'EGGS':
            k.box(-1.55, 1.02, -1.00, 1.55, 1.04, 1.00, ('cloth', rgb(224, 214, 194)), 'd')
            for j, z in enumerate((-.42, .42)):
                for i in range(4):
                    x = -1.14+.76*i
                    st = 2+(i+j) % 3
                    k.box(x-.30, 1.04, z-.30, x+.30, 1.04+.07*st, z+.30, ('cloth', rgb(164, 158, 148)), 'd')
                    hflat(x-.29, z-.29, x+.29, z+.29, 1.04+.07*st+.004, mpaint.uv('fish', 2, 2), bulge=.014, n=2)
            for i in range(6):
                k.lathe([(.05, 1.04), (.052, 1.18), (.042, 1.21), (0, 1.22)], 8, (G, rgb(196, 134, 34) if i % 2 else rgb(118, 46, 28)), (-1.25+.50*i, 0, .92), cap=False)
        elif trade == 'TEA':
            k.box(-1.55, 1.02, -1.00, 1.55, 1.04, 1.00, ('cloth', rgb(38, 62, 50)), 'd')
            k.box(-1.50, 1.04, -.90, 1.50, 1.22, -.20, oak, 'd')
            cad = ((G, rgb(164, 32, 34)), (G, rgb(24, 68, 50)), (G, rgb(28, 46, 86)), ('gilt', rgb(206, 164, 66)))
            for row, (y, z) in enumerate(((1.22, -.55), (1.04, .22), (1.04, .72))):
                for i in range(7):
                    x = -1.26+.42*i
                    k.lathe([(.09, y), (.095, y+.24), (.085, y+.26), (.098, y+.28), (0, y+.29)], 10, cad[(i+row) % 4], (x, 0, z), cap=False)
                    k.box(x-.06, y+.08, z+.092, x+.06, y+.17, z+.098, ('gilt', rgb(228, 198, 118)))
        elif trade == 'BOOKS':
            k.box(-1.55, 1.02, -1.00, 1.55, 1.04, 1.00, ('cloth', rgb(92, 40, 42)), 'd')
            for row, (y, z) in enumerate(((1.05, -.25), (1.34, -.68))):
                k.box(-1.50, y-.02, z-.22, 1.50, y, z+.04, oak)
                for i in range(4):
                    x0 = -1.44+.73*i
                    cell = mpaint.uv('spines' if (i+row) % 2 == 0 else 'hardbacks', (i+row) % 2, 1, 2)
                    k.quads([[(x0, y, z+.02), (x0+.68, y, z+.02), (x0+.68, y+.26, z+.02), (x0, y+.26, z+.02)]], 'wares',
                            uv=[[(cell[0], cell[1]), (cell[2], cell[1]), (cell[2], cell[3]), (cell[0], cell[3])]])
                    k.box(x0, y, z-.20, x0+.68, y+.24, z+.015, ('cloth', rgb(206, 196, 174)), 'df')
            for i in range(6):
                x = -1.25+.50*i
                k.box(x-.18, 1.04, .32, x+.18, 1.15, .82, ('cloth', rgb(214, 206, 188)), 'd')
                hflat(x-.185, .315, x+.185, .825, 1.154, mpaint.uv('covers', (i*2) % 9, 3), 'wares')
        elif trade == 'WOOL':
            k.box(-1.55, 1.02, -1.00, 1.55, 1.04, 1.00, ('cloth', rgb(56, 56, 66)), 'd')
            u = mpaint.uv('knit')
            w = (u[2]-u[0])/4
            cols = (rgb(112, 36, 40), rgb(172, 158, 126), rgb(48, 72, 92), rgb(56, 86, 62))
            for i in range(6):
                x = -1.25+.50*i
                for j in range(4):
                    k.box(x-.20, 1.04+.06*j, .25, x+.20, 1.095+.06*j, .88, ('cloth', cols[(i+j) % 4]), 'd')
                e = i % 4
                hflat(x-.19, .26, x+.19, .87, 1.285, (u[0]+w*e+.002, u[1], u[0]+w*(e+1)-.002, u[3]), 'wares')
            for i in range(4):
                x = -1.05+.70*i
                hflat(x-.28, -.78, x+.28, -.08, 1.12, mpaint.uv(('floral', 'check', 'stripe', 'buttons')[i]), 'wares', bulge=.035, n=2)
                k.box(x-.29, 1.04, -.80, x+.29, 1.12, -.06, oak, 'du')
        elif trade == 'SWEETS':
            k.box(-1.58, 1.02, -1.05, 1.58, 1.05, 1.05, ('cloth', rgb(236, 224, 206)), 'd')
            for i in range(4):
                hcrate(-1.14+.76*i, 1.05, .44, .68, .72, mpaint.uv('fish', 3, 2), tilt=8.)
            jars = (rgb(214, 52, 56), rgb(238, 192, 48), rgb(64, 154, 72), rgb(196, 88, 154), rgb(228, 114, 38), rgb(78, 140, 196))
            for i in range(8):
                x = -1.30+.37*i
                k.lathe([(.095, 1.05), (.105, 1.08), (.105, 1.36), (.082, 1.40), (.092, 1.43), (0, 1.44)], 10, (G, jars[i % 6]), (x, 0, -.48), cap=False)
                k.lathe([(.086, 1.40), (.086, 1.45), (0, 1.455)], 10, (G, rgb(226, 222, 212)), (x, 0, -.48), cap=False)
        else:                                               # POTS
            k.box(-1.58, 1.02, -1.05, 1.58, 1.04, 1.05, ('cloth', rgb(42, 62, 92)), 'd')
            glz = ((G, rgb(232, 232, 224)), (G, rgb(50, 86, 134)), (G, rgb(134, 62, 34)), (G, rgb(92, 124, 96)))
            for i in range(5):
                x = -1.20+.60*i
                for j in range(4):
                    h = 1.04+.022*j
                    k.lathe([(.10, h), (.17, h+.016), (.16, h+.022), (0, h+.010)], 12, glz[(i+j) % 4], (x, 0, .54), cap=False)
                hflat(x-.14, .40, x+.14, .68, 1.132, mpaint.uv('plate', i % 4, 2), 'wares')
            for i in range(5):
                x = -1.20+.60*i
                k.lathe([(.07, 1.04), (.12, 1.12), (.13, 1.22), (.07, 1.32), (.09, 1.36), (0, 1.35)], 10, glz[(i+1) % 4], (x, 0, -.36), cap=False)

    c = 0
    for x in (-11.6, -3.3, 3.3, 11.6):
        for z in np.arange(-24., 25., 6.):
            if abs(z) < 1 and abs(x) < 5:
                continue
            col = BOXES[r.integers(8)]
            trade = signs[c % 12]
            with k.at(x, .08, z, 0 if x < 0 else 180, scale=1.):
                k.box(-1.6, 0, -1.1, 1.6, .95, 1.1, ('boards', col), 'd')
                k.box(-1.75, .95, -1.25, 1.75, 1.02, 1.25, 'planks')
                for sx in (-1.6, 1.6):
                    for sz in (-1.1, 1.1):
                        k.box(sx-.05, 1., sz-.05, sx+.05, 2.9, sz+.05, cream)
                for i in range(6):
                    a0, b0 = -1.75+3.5*i/6, -1.75+3.5*(i+1)/6
                    m = ('cloth', col if i % 2 else CREAM)
                    for q in (1, -1):
                        p = [(a0, 2.85, q*1.45), (b0, 2.85, q*1.45), (b0, 3.4, 0), (a0, 3.4, 0)]
                        k.poly(p[::q], m)
                        k.poly([(u, v-.01, w) for u, v, w in p[::-q]], m)
                        k.poly([(a0, 2.6, q*1.45), (b0, 2.6, q*1.45), (b0, 2.85, q*1.45), (a0, 2.85, q*1.45)][::q], m)
                # Heritage Victorian fascia board with gold trim and crisp lettering.
                k.box(-1.38, 3.42, -.055, 1.38, 3.98, .055, 'gilt')
                k.box(-1.32, 3.47, -.062, 1.32, 3.93, .062, (G, enamel[c % 4]))
                for t in (0, 180):
                    with k.at(0, 0, 0, t):
                        k.letters(trade, 0, 3.57, .065, .28, (G, CREAM), wide=2.3, deep=.014)
                dress_hall_stall(trade)
            c += 1
    k.column(0, 0, .08, 3.4, .2, iron, 10, square=False)
    with k.at(0, 4.1, 0):
        k.box(-.75, -.75, -.75, .75, .75, .75, iron)
        for t in range(4):
            with k.at(0, 0, 0, 90*t):
                clock(k, 0, 0, .76, .62)
        k.lathe([(1., .75), (.2, 1.3), (0, 1.9)], 4, 'copper', a0=math.pi/4, cap=False)
    for z in zs[1:-1:2]:
        k.bars([(0, yr-.3, z)], [(0, 8., z)], .04, iron)
        k.lathe([(.5, 7.4), (.42, 7.7), (.08, 8.)], 10, iron, (0, 0, z), cap=False)
        k.lathe([(.01, 7.36), (.46, 7.44)], 10, ('lamp', rgb(255, 224, 170)), (0, 0, z), cap=False)


# ---------------------------------------------------------------------------------------------------- the theatre
def theatre(k):
    """The Halcyon, 1891: stucco like icing, a loggia over the doors, a turret with a dancer on it, the fly tower behind. 27 x 40 m."""
    W, D = 13.5, 20.
    ice, tint, rose_ = ('stucco', rgb(244, 232, 206)), ('stucco', rgb(206, 128, 112)), (G, rgb(110, 34, 40))
    fine = k.fine
    zf = D-3.
    row = [dict(h=5.4, kind='arch', w=2.5, sill=0., top=4.4, head='arch', m=ice, trim=ice, band=.4, cols=4, rows=1, glass='shop', deep=.6),
           dict(h=6.6, kind='arch', w=2., sill=1., top=4.7, head='arch', m=tint, trim=ice, band=.4, cols=2, rows=5),
           dict(h=4., kind='pair', w=.8, sill=.8, top=2.4, head='arch', m=tint, trim=ice, band=0., cols=1, rows=3)]
    H = storeys(k, -W+3.6, W-.2, 0, row, 5, tint, zf, ice, (G, CREAM))
    for turn, x0, x1, n, z in ((90, -zf, 14., 5, W), (270, -14., zf, 5, W)):
        with k.at(0, 0, 0, turn):
            storeys(k, max(x0, -14.) if turn == 90 else x0, x1 if turn == 90 else x1, 0, [dict(row[0], kind='none'), row[1], row[2]], n, tint, z, ice, (G, CREAM))
    cornice(k, [(-W, -14.), (-W, zf), (W, zf), (W, -14.)], H, 1.1, ice, closed=False, brackets=.8)
    b = (2*W-3.8)/5
    for i in range(6):                                      # columns of the loggia in pairs, urns over them
        x = -W+3.6+b*i
        for d in (-.32, .32):
            k.column(x+d, zf+.62, 5.6, 11.6, .24, ice, 10 if fine else 5)
        k.box(x-.75, 5.0, zf, x+.75, 5.6, zf+1.1, ice, 'b')
        k.box(x-.75, 11.5, zf, x+.75, 12., zf+1., ice, 'b')
        k.lathe([(.4, H+1.1), (.3, H+1.4), (.5, H+1.9), (.46, H+2.3), (.12, H+2.5), (.2, H+2.7), (0, H+3.)], 8 if fine else 5, ice, (x, 0, zf-.2), cap=False)
    k.balustrade((-W+3.6, zf+.85), (W-.2, zf+.85), 5.6, ice, 1.05, .4, .26)
    k.balustrade((-W+3.6, zf-.2), (W-.2, zf-.2), H+1.1, ice, 1.2, .42, .3)
    k.box(-W+3., 11.9, zf, W, 12.35, zf+1.05, ice, 'b')
    pediment(k, -3.4+1.7, 3.4+1.7, H+1.1, 3.1, zf-.4, .5, ice, back=1.)
    rose(k, 1.7, H+2.3, zf+.05, .75, ice, .2, 8)
    for x in (-1.2, 4.6):
        statue(k, x, H+2.1, zf, 2., ice)
    with k.at(1.7, 0, zf):                                  # the canopy, bulbs along its edge
        k.box(-10.2, 5., .2, 10.2, 5.25, 5.2, rose_)
        k.box(-10.4, 4.9, 5., 10.4, 5.9, 5.3, rose_)
        k.letters('THE HALCYON THEATRE', 0, 5.05, 5.3, .66, (G, CREAM), deep=.04, neon=GOLD)
        k.poly([(-10., 4.98, .3), (10., 4.98, .3), (10., 4.98, 5.), (-10., 4.98, 5.)], (G, CREAM))
        x = np.linspace(-9.6, 9.6, 26 if fine else 9)
        for z in (.9, 2.6, 4.3):
            k.boxes(np.stack([x-.09, 0*x+4.86, 0*x+z-.09, x+.09, 0*x+4.98, 0*x+z+.09], 1), ('lamp', GOLD))
        for y in (4.92, 5.86):
            k.boxes(np.stack([x-.06, 0*x+y-.06, 0*x+5.3, x+.06, 0*x+y+.06, 0*x+5.38], 1), ('lamp', GOLD))
        for x in (-9., 0, 9.):
            k.bars([(x, 5.9, 5.)], [(x, 9.4, .4)], .06, (G, BLACK))
        for i, x in enumerate((-9.2, -4.6, 0, 4.6, 9.2)):
            k.poly([(x-.55, 1., .1), (x+.55, 1., .1), (x+.55, 2.7, .1), (x-.55, 2.7, .1)], 'poster', uv=[(i-2, 0), (i-1, 0), (i-1, 1), (i-2, 1)])
    # the corner turret
    with k.at(-W+1.2, 0, zf-1.2):
        n = 20 if fine else 10
        r = 3.3
        k.lathe([(r+.15, 0), (r+.15, .9), (r, 1.), (r, 5.2), (r+.35, 5.4), (r+.35, 5.7), (r, 5.8), (r, 11.6), (r+.3, 11.8), (r+.3, 12.2), (r, 12.3), (r, H+.1)], n, ice, cap=False)
        k.lathe([(r, H), (r+.8, H+.6), (r+.8, H+1.1), (r-.2, H+1.2), (r-.2, H+5.6), (r+.4, H+5.9), (r+.4, H+6.3)], n, ice, cap=False)
        for i in range(8):
            with k.at(0, 0, 0, i*45-45):
                for y, h, w in ((6.7, 4.2, 1.2), (13., 2.6, .8), (H+1.8, 3.2, 1.3)):
                    o = arch(0, y, w, h, n=6)
                    if i < 5 or y > H:
                        k.around(o, .18, r-.12 if y < H else r-.34, .16, ice)
                        k.glaze(o, r+.0 if y < H else r-.22, 0, 2, 4, (G, CREAM))
        o = arch(0, 0, 1.8, 3.4)
        with k.at(0, 0, 0, -45):
            k.glaze(o, r+.05, 0, 2, 1, rose_, glass='shop')
        dome(k, 0, H+6.3, 0, r+.1, 4., 'copper', 10, True, 26, 'gilt')
        statue(k, 0, H+6.3+4.+r*.92, 0, 2.6, 'gilt')
    # auditorium roof and fly tower
    k.slab(ringed(-W, W, -14., zf), H+.3, 'felt')
    with k.at(0, 0, 0, 90):
        k.gable(-zf+4., 6., -W+1.5, W-1.5, H+.3, 5., SLATE, .3, STOCK)
    y = 25.5
    for turn, w, z in ((0, W-.5, -6.), (90, 7., W-.5), (180, W-.5, 20.), (270, 7., W-.5)):
        with k.at(0, 0, -13. if turn in (90, 270) else 0, turn):
            k.wall(-w, 0, w, y, z, STOCK, [], .3)
            for x in np.arange(-w+1.6, w, 3.6):
                k.box(x-.35, 0, z, x+.35, y-.8, z+.18, STOCK, 'b')
            k.box(-w, y-.8, z, w, y-.4, z+.22, SAND, 'b')
    k.slab(ringed(-W+.5, W-.5, -20., -6.), y-.3, 'felt')
    k.box(-3., y-.3, -15., 3., y+1.6, -11., LEAD, 'd')
    with k.at(0, 0, -6.):
        k.letters('HALCYON', 0, 21.4, .0, 2.3, (G, CREAM), deep=.1, neon=PINK)


# ---------------------------------------------------------------------------------------------------- the pictures
CINEMA_WAY = 5.6                                             # half the width of the doors, all five of them


def cinema_doors(k):
    """The Sovereign's five pairs of doors, until somebody comes near enough to see the foyer (rooms.py)."""
    black = ('faience', rgb(44, 46, 50))
    w = CINEMA_WAY
    k.box(-w, 0, -.02, w, .8, .12, black, 'b')
    k.box(-w, .8, -.02, w, 5.2, 0, black, 'b')
    for x in (-4.4, -2.2, 0, 2.2, 4.4):
        k.glaze(rect(x, .1, 1.9, 3.2), .14, 0, 2, 1, 'chrome', .07, glass='shop')


def cinema(k):
    """The Sovereign, 1936: cream tiles, corners like a liner's, a fin forty metres high with its name in neon. 24 m wide, 38 deep."""
    W, D = 12., 38.
    tile, band, black = ('faience', rgb(250, 240, 212)), ('faience', rgb(140, 44, 40)), ('faience', rgb(44, 46, 50))
    fine = k.fine
    n = 10 if fine else 4
    r = 5.

    def plan(out, back=-16., rr=r):
        q = [(-W-out, back)]
        q += [(-W-out+(rr)*(1-math.cos(a)), -rr+(rr+out)*math.sin(a)) for a in np.linspace(0, math.pi/2, n)]
        q += [(W+out-(rr)*(1-math.cos(a)), -rr+(rr+out)*math.sin(a)) for a in np.linspace(math.pi/2, 0, n)]
        return q+[(W+out, back)]
    H = 14.
    path = plan(0)
    for side in ([q for q in path if q[0] < -CINEMA_WAY]+[(-CINEMA_WAY, 0.)], [(CINEMA_WAY, 0.)]+[q for q in path if q[0] > CINEMA_WAY]):      # the doors between them: cinema_doors()
        k.sweep(side, [(.12, 0), (.12, .8)], black, closed=False, corner=False)
        k.sweep(side, [(0, .8), (0, 5.2)], black, closed=False, corner=False)
    k.sweep(path, [(0, 5.2), (0, H)], tile, closed=False, corner=False)
    for y in (7.3, 8.2, 9.1):                               # speed lines round the corners
        k.sweep(path, [(0, y), (.16, y+.04), (.16, y+.28), (0, y+.32)], band, closed=False, corner=False)
    k.sweep(path, [(0, H-.2), (.3, H-.1), (.3, H+.5), (0, H+.6), (-.4, H+.6)], tile, closed=False, corner=False)
    k.sweep(path, [(.32, H+.05), (.32, H+.3)], ('lamp', SKY), closed=False, corner=False)
    k.slab(plan(-.1), H+.3, 'felt')
    k.box(-4.6, 9.9, -.1, 4.6, 13., .12, black, 'b')        # a tall window over the doors
    for i in range(7):
        k.glaze(rect(-3.9+1.3*i, 5.9, 1.05, 7.), .14, 0, 1, 7, (P, rgb(150, 156, 156)), .05)
        k.box(-4.6+1.3*i-.12, 5.7, 0, -4.6+1.3*i+.12, 13.6, .75, tile, 'b')
    k.box(4.5-.12, 5.7, 0, 4.5+.12, 13.6, .75, tile, 'b')
    # canopy: a black slab with rounded ends, white letters, lamps beneath
    c = plan(2.6, -3.4, r)
    for y0, y1, m, o in ((4.3, 5.5, black, 0.), (4.42, 4.52, ('lamp', PINK), .03), (5.28, 5.38, ('lamp', PINK), .03)):
        k.sweep(c, [(o, y0), (o, y1)], m, closed=False, corner=False)
    k.slab(c, 5.45, 'felt')
    k.slab(c, 4.3, (G, CREAM), up=False)
    k.letters('NOW SHOWING  LAST TRAM TO MARSH END  2.15  5.30  8.15', 0, 4.65, 2.62, .5, ('lamp', rgb(255, 250, 230)), wide=13., deep=.03)
    for x in np.linspace(-9., 9., 10 if fine else 4):
        for z in (.8, 1.9):
            k.lathe([(.2, 4.28), (.01, 4.27)], 8 if fine else 4, ('lamp', rgb(255, 236, 196)), (x, 0, z)) if fine else k.box(x-.2, 4.2, z-.2, x+.2, 4.29, z+.2, ('lamp', rgb(255, 236, 196)))
    for i, x in enumerate((-7., 7.)):
        k.poly([(x-.8, 1., .14), (x+.8, 1., .14), (x+.8, 3.4, .14), (x-.8, 3.4, .14)], 'poster', uv=[(i, 0), (i+1, 0), (i+1, 1), (i, 1)])
        k.around(rect(x, 1., 1.6, 2.4), .1, .1, .1, 'chrome')
    # the fin
    fx, w, top = 7.6, .8, 38.
    k.box(fx-w, 5.5, -7., fx+w, top-3., 1.6, tile, 'd')
    for i, (z0, z1, y) in enumerate(((-6., .9, top-1.4), (-5., .2, top), (-3.6, -.8, top+1.2))):
        k.box(fx-w+.12*(i+1), top-3., z0, fx+w-.12*(i+1), y, z1, tile, 'd')
    k.tube([(fx, top+1., -2.2), (fx, top+7., -2.2)], [.12, .05], 'chrome', 6)
    k.box(fx-.5, 6.5, 1.6, fx+.5, top-3.6, 1.75, band)
    for s in (-1, 1):
        with k.at(fx+s*w, 0, -2.6, 90*s):
            for i, ch in enumerate('SOVEREIGN'):
                k.letters(ch, 0, 32.6-i*2.12, .02, 1.62, (P, rgb(110, 26, 30)), deep=.12, neon=RUBY, w=.34)
            for q in (-1.9, 1.9):
                k.box(q-.06, 14.8, .02, q+.06, 35., .14, ('lamp', GOLD))
    for y in np.arange(8., top-4., 1.6):
        k.box(fx-w-.12, y, 1.2, fx+w+.12, y+.16, 1.86, ('lamp', SKY))
    # the auditorium: a plain brick box with buttresses
    y = 17.
    for turn, a, b, z in ((90, 14., D, W+.6), (270, -D, -14., W+.6), (180, -W-.6, W+.6, D), (0, -W-.6, W+.6, -14.)):
        with k.at(0, 0, 0, turn):
            k.wall(a, 0, b, y, z, STOCK, [], .3)
            if turn != 0:
                for x in np.arange(a+2., b, 4.5):
                    k.box(x-.4, 0, z, x+.4, y-1.4, z+.4, STOCK, 'b')
                k.box(a, y-.5, z, b, y, z+.18, 'concrete', 'b')
    with k.at(0, 0, 0, 90):
        k.gable(14., D, -W-.6, W+.6, y, 3.2, ('corrugated', rgb(120, 126, 126)), .2, STOCK)
    k.box(-5., y+1., -24., 5., y+4.6, -19., 'concrete', 'd')

