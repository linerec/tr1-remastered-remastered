"""Kingsmere Central, 1869: a red brick front with a clock tower, a hall with a great stair, and platforms seven metres over
the street under one span of iron and glass. Metres; x east, z south (the front looks to +z), y from the forecourt.
"""
import math

import numpy as np

from harbour import clock
from kit import Hole, arch, disc, rgb
from masonry import (BLACK, BLUE_BRICK, CREAM, RED_BRICK, SAND, SLATE, STONE, WHITE, chimney, cornice, cresting, mansard, pediment, pinnacle, pyramid, quoins, rose, storeys, voussoirs)

G, P = 'gloss', 'plating'
RAIL, PLAT = 5.7, 6.62
L = 36.                                                     # half the length
SOUTH, NORTH = 12., -26.                                    # the shed's walls
FRONT = 26.
MID, SPAN = -7., 19.                                        # the arch of the roof
EAVES, RISE = 12.4, 13.4
TRACKS = (2.5, -.9, -11.1, -14.5)
PLATFORMS = ((4.0, 12.0), (-9.6, -2.4), (-25.6, -16.0))     # from z to z
IRON, OX = rgb(58, 92, 84), rgb(120, 38, 34)
STAIR = 5.4                                                 # half the width of the stair


def curve(n, over=0.):
    """The line of the roof across the shed: z, y."""
    t = np.linspace(0, math.pi, n+1)
    return MID+(SPAN+over)*np.cos(t), EAVES+(RISE+over)*np.sin(t)**.92


def shed(k):
    """The train shed: ribs, glass, end screens, platforms, the bridge from one to the other."""
    iron = (P, IRON)
    fine = k.fine
    n = 28 if fine else 12
    z, y = curve(n)
    zi, yi = curve(n, -1.15)
    ribs = np.linspace(-L, L, 13)
    for x in ribs:                                          # lattice ribs
        k.sheet([[(x+d, yy, zz) for d in (-.16, .16)] for zz, yy in zip(z, y)], iron, two=True, smooth=False)
        k.sheet([[(x+d, yy, zz) for d in (-.16, .16)] for zz, yy in zip(zi, yi)], iron, two=True, smooth=False)
        a = np.stack([np.full(n+1, x), y, z], 1)
        b = np.stack([np.full(n+1, x), yi, zi], 1)
        if fine:
            k.bars(np.r_[a[:-1], b[:-1]], np.r_[b[1:], a[1:]], .09, iron, up=(1, 0, 0))
            k.bars(a[1:-1], b[1:-1], .1, iron, up=(1, 0, 0))
        else:
            k.line((a+b)/2, .5, iron, .2, up=(1, 0, 0))
        for zz, s in ((NORTH, 1), (SOUTH, -1)):             # onto stone corbels and wall shafts
            k.box(x-.3, EAVES-1.3, min(zz, zz+s*.9), x+.3, EAVES+.1, max(zz, zz+s*.9), SAND)
            k.lathe([(.16, PLAT), (.16, EAVES-1.7), (.34, EAVES-1.3)], 8 if fine else 4, iron, (x, 0, zz+s*.35), cap=False)
    zz, yy = curve(n, .08)
    slate = [i for i in range(n) if not .16 < (i+.5)/n < .84]
    for i in range(n):                                      # slates low down, glass above, purlins between
        q = [(-L-.6, yy[i], zz[i]), (L+.6, yy[i], zz[i]), (L+.6, yy[i+1], zz[i+1]), (-L-.6, yy[i+1], zz[i+1])]
        m = SLATE if i in slate else 'soot'
        k.poly(q, m)
        k.poly([(a, b-.06, c) for a, b, c in q[::-1]], ('boards', CREAM) if i in slate else 'soot', uv=None if i in slate else [(1, 0)]*4)
        if fine and i:
            k.box(-L-.6, yy[i]-.22, zz[i]-.07, L+.6, yy[i]-.02, zz[i]+.07, iron)
    m = np.linspace(-L, L, 49 if fine else 1) if fine else []
    for x in m:                                             # glazing bars outside
        s = slice(int(n*.16), int(n*.84)+2)
        k.line(np.stack([np.full(len(zz[s]), x), yy[s]+.05, zz[s]], 1), .06, iron, .08)
    k.box(-L+3, EAVES+RISE+.1, MID-1.9, L-3, EAVES+RISE+1., MID+1.9, iron, 'd')               # the louvre along the ridge
    with k.at(0, 0, MID):
        k.gable(-L+3, L-3, -1.9, 1.9, EAVES+RISE+1., .9, 'soot', .25, iron)
    # ends: a fan of glass, solid below at the west where the buffers are
    for x, turn, base in ((L+.35, 90, 13.6), (-L-.35, -90, EAVES)):
        with k.at(x, 0, 0, turn):
            s = -1 if turn == 90 else 1                     # local x runs against z on the east side
            q = [(s*zz_, max(yy_, base)) for zz_, yy_ in zip(*curve(n))]
            q = [p for i, p in enumerate(q) if i == 0 or math.dist(p, q[i-1]) > .02]
            o = Hole(q)
            if (o.p[:, 0]*np.roll(o.p[:, 1], -1)-np.roll(o.p[:, 0], -1)*o.p[:, 1]).sum() < 0:
                o = Hole(o.p[::-1])
            k.ngon(o, 0, 'soot')
            k.ngon(o, -.08, 'soot', np.tile((1., 0.), (len(o.p), 1)), back=True)
            for i in range(1, 19 if fine else 9):
                xx = o.lo[0]+o.w*i/(19 if fine else 9)
                y0, y1 = o.span(xx)
                k.box(xx-.09, y0, -.2, xx+.09, y1, .14, iron, 'ud')
            for h in np.arange(base, EAVES+RISE, 3.1):
                x0, x1 = o.span(min(h+.01, o.hi[1]-.05), 1)
                k.box(x0, h-.1, -.24, x1, h+.1, .2, iron, 'lr')
            k.around(o, .55, -.3, .7, ('boards', CREAM)) if fine else None
    with k.at(-L-.35, 0, 0, -90):                           # the brick screen under the western glass
        hs = [arch(zc, PLAT+1.2, 3., 3.6) for zc in (-21.5, -16.5, -11.5, -6.5, -1.5, 3.5, 8.5)]
        k.wall(NORTH-.7, 0, SOUTH, EAVES+.2, 0, RED_BRICK, hs, .5, back=True, thick=.7)
        for h in hs:
            voussoirs(k, h, 0, .4, .06, (SAND, RED_BRICK))
            k.glaze(h, 0, .3, 4, 4, (G, CREAM), lit=False, sill=SAND)
        blind = [arch(zc, .2, 3.6, 4.4, 1.1) for zc in np.arange(-23., 11, 5.)]
        for h in blind:
            k.ngon(h, .03, BLUE_BRICK)
            voussoirs(k, h, 0, .4, .1, (SAND, RED_BRICK), foot=.2)
        k.box(NORTH-.7, PLAT-.7, 0, SOUTH, PLAT-.3, .16, SAND, 'b')
        k.box(NORTH-.7, EAVES-.2, 0, SOUTH, EAVES+.25, .2, SAND, 'b')
    # north side: arches with workshops at the street, windows over the platform
    with k.at(0, 0, NORTH-.7, 180):
        lo = [arch(-L+3+6*i, 0, 4.4, 4.7, 1.6) for i in range(12)]
        hi = [arch(-L+3+6*i+o, PLAT+1.6, 1.3, 2.9) for i in range(12) for o in (-1., 1.)]
        k.wall(-L-.35, 0, L+.35, EAVES+.6, 0, RED_BRICK, lo+hi, .6)
        for i, h in enumerate(lo):
            voussoirs(k, h, 0, .42, .07, (SAND, BLUE_BRICK), foot=0.)
            kind = i % 4
            zq = -.58 if fine else .02
            if kind == 0:
                k.ngon(h, zq, ('boards', rgb(40, 66, 58)))
                k.box(h.c[0]-1.5, 0, zq, h.c[0]+1.5, 3.3, zq+.1, 'planks', 'b')
            elif kind == 1:
                k.glaze(h, 0, .5, 4, 4, (G, CREAM), glass='shop')
            elif kind == 2:
                k.ngon(h, zq, ('corrugated', rgb(150, 160, 150)))
            else:
                k.glaze(h, 0, .5, 5, 5, (G, IRON))
            k.box(-L+6*i-.4, 0, 0, -L+6*i+.4, EAVES, .35, RED_BRICK, 'b')
            k.box(-L+6*i-.5, EAVES-.6, 0, -L+6*i+.5, EAVES-.1, .5, SAND, 'b')
        for h in hi:
            voussoirs(k, h, 0, .25, .05, (SAND, RED_BRICK))
            k.glaze(h, 0, .3, 2, 4, (G, CREAM), lit=False)
        k.box(-L-.35, PLAT-.9, 0, L+.35, PLAT-.5, .18, SAND, 'b')
        cornice(k, [(-L-.35, 0), (L+.35, 0)], EAVES+.2, .5, SAND, closed=False)
    k.wall(-L, PLAT, L, EAVES+.2, NORTH, ('stucco', CREAM), [], .2, cell=6.)                     # inner faces
    k.box(-L, PLAT, NORTH, L, PLAT+1.6, NORTH+.06, ('faience', rgb(70, 110, 92)), 'bd')
    # the floor: platforms with pale edges, ballast between
    for i, (z0, z1) in enumerate(PLATFORMS):
        x0 = -L+1. if i != 1 else -L+9.
        if i == 0:                                          # the stair comes up through the first one
            for a, b, c, d in ((x0, z0, -STAIR, z1), (STAIR, z0, L+18, z1), (-STAIR, z0, STAIR, 9.6)):
                k.floor(a, b, c, d, PLAT, 'yorkstone', cell=3.)
        else:
            k.floor(x0, z0, L+18, z1, PLAT, 'yorkstone', cell=3.6)
        for z, s in ((z0, -1), (z1, 1)):
            if (i == 0 and s > 0) or (i == 2 and s < 0):
                continue
            k.box(x0, RAIL-.3, min(z, z-s*.35), L+18, PLAT-.02, max(z, z-s*.35), 'brick_blue', 'ud')
            k.floor(x0, min(z+s*.1, z-s*.45), L+18, max(z+s*.1, z-s*.45), PLAT+.015, 'kerb')
            k.floor(x0, min(z-s*.62, z-s*.74), L+18, max(z-s*.62, z-s*.74), PLAT+.012, 'paintline')
    k.floor(-L+1., -2.4, -L+9., 4., PLAT, 'yorkstone', cell=2.7)                                 # behind the buffers
    k.floor(-L+1., -16., -L+9., -9.6, PLAT, 'yorkstone', cell=2.7)
    for z0, z1 in ((-2.4, 4.), (-16., -9.6)):
        k.box(-L+8.7, RAIL-.3, z0, -L+9., PLAT-.02, z1, 'brick_blue', 'ud')
    k.floor(-L, NORTH, L+.4, SOUTH, RAIL-.32, 'gravel', cell=9.)
    # the bridge from platform to platform
    x, w, yb = 21., 1.5, PLAT+5.1
    for d in (-w, w):
        k.lattice((x+d, yb-.2, -22.), (x+d, yb-.2, 9.), (x+d, yb+1.25, -22.), (x+d, yb+1.25, 9.), 20 if fine else 7, .12, iron, cross=fine)
    k.box(x-w, yb-.2, -22., x+w, yb, 9., 'planks')
    for zc in (8., -6., -20.8):
        for d in (-w, w):
            for e in (-1., 1.):
                k.column(x+d, zc+e, PLAT, yb-.2, .13, iron, square=False)
        with k.at(x-w-.1, 0, zc, -90):                      # flights down towards the buffers
            nst = 30
            i = np.arange(nst if fine else 8)
            h, run = (yb-PLAT)/len(i), 9.4/len(i)
            k.boxes(np.stack([0*i-1.1, PLAT+(len(i)-1-i)*h, i*run, 0*i+1.1, PLAT+(len(i)-i)*h, (i+1)*run+.03], 1), iron, 'b')
            for s in (-1.1, 1.1):
                k.bars([(s, yb-.25, 0)], [(s, PLAT-.05, 9.4)], .1, iron, .4)
                k.rail([(s, yb, 0), (s, PLAT, 9.4)], 1.05, iron, 1.2, 2)
    # signs, a clock over the middle platform, benches and lamps
    for i, (z0, z1) in enumerate(PLATFORMS):
        zc = (z0+z1)/2
        for x in (-20., 2., 34.):
            for d in (-1.3, 1.3):
                k.tube([(x+d, PLAT, zc), (x+d, PLAT+3.2, zc)], .05, iron, 6 if fine else 3)
            k.box(x-1.7, PLAT+2.35, zc-.05, x+1.7, PLAT+3.1, zc+.05, (G, rgb(28, 60, 92)))
            for t in (0, 180):
                with k.at(x, 0, zc, t):
                    k.letters('KINGSMERE CENTRAL', 0, PLAT+2.62, .05, .3, (G, WHITE), wide=3., deep=.01)
        for x in (-10., -31.) if i else (-12., 12., 28.):
            for s in (-.32, .32):
                k.box(x-1.1, PLAT+.42, zc+min(0, s)*1.6, x+1.1, PLAT+.48, zc+max(0, s)*1.6, 'planks')
            k.box(x-1.1, PLAT+.48, zc-.04, x+1.1, PLAT+1., zc+.04, 'planks')
            for d in (-.9, .9):
                k.box(x+d-.05, PLAT, zc-.45, x+d+.05, PLAT+.42, zc+.45, iron)
    for x in ribs[1::2]:                                    # lamps on long rods
        for zc in (8., -6., -20.):
            yr = np.interp(-zc, -curve(40, -1.2)[0], curve(40, -1.2)[1])
            k.bars([(x, yr, zc)], [(x, PLAT+4.6, zc)], .04, iron)
            k.lathe([(.42, PLAT+4.1), (.36, PLAT+4.35), (.08, PLAT+4.6)], 10 if fine else 5, iron, (x, 0, zc), cap=False)
            k.lathe([(0.01, PLAT+4.06), (.38, PLAT+4.14)], 10 if fine else 5, ('lamp', rgb(255, 226, 170)), (x, 0, zc), cap=False)
    with k.at(-9., PLAT+4.9, -6.):
        k.bars([(0, .9, 0)], [(0, 13.5, 0)], .1, iron)
        for t in (0, 90, 180, 270):
            with k.at(0, 0, 0, t):
                clock(k, 0, 0, .62, .82)
        k.box(-.6, -1., -.6, .6, 1., .6, iron)
    with k.at(-L+10.5, PLAT, -6., 90):                      # the departure board, facing the way one comes
        for d in (-2.2, 2.2):
            k.box(d-.08, 0, -.08, d+.08, 4.4, .08, iron)
        k.box(-2.6, 2.5, -.18, 2.6, 4.7, .18, (G, BLACK))
        k.letters('DEPARTURES', 0, 4.25, .18, .3, ('lamp', rgb(255, 220, 120)), deep=.01)
        for i, t in enumerate(('0912 MARSH END', '0927 SHIPLEY HALT', '0941 ABBEY ROAD', '0955 COAST LINE', '1010 LONDON')):
            k.letters(t, 0, 3.85-i*.31, .18, .2, ('lamp', rgb(255, 170, 40)), wide=4.4, deep=.01)


def tower(k, x, z, w=7., high=33.):
    """The clock tower, by itself: brick with stone bands, a balcony, dials all round, a steep roof with a lantern."""
    with k.at(x, 0, z):
        h = w/2
        ring = [(-h, h), (h, h), (h, -h), (-h, -h)]
        for t in range(4):
            with k.at(0, 0, 0, 90*t):
                hs = [arch(0, .2, 2.6, 4.6)] if t == 0 else []
                hs += [arch(d, 9., 1.1, 3.4) for d in (-1.2, 1.2)]+[arch(0, 15.2, 1.5, 4.4)]
                k.wall(-h, 0, h, 22., h, RED_BRICK, hs, .5)
                for i, o in enumerate(hs):
                    voussoirs(k, o, h, .34, .07, (SAND, RED_BRICK), foot=o.lo[1])
                    if t == 0 and i == 0:
                        k.rect(-1.3, .2, 1.3, 4.8, h-.45, (G, IRON))
                    else:
                        k.glaze(o, h, .4, 2, 5, (G, CREAM), sill=SAND)
                for y in (6.4, 7.3, 13.8, 21.):
                    k.box(-h-.02, y, h, h+.02, y+.32, h+.1, SAND, 'b')
                quoins(k, -h, 0, 21., h, SAND, .9, .6, .08, 1)
                quoins(k, h, 0, 21., h, SAND, .9, .6, .08, -1)
                k.wall(-h-.5, 22.6, h+.5, 30., h+.5, RED_BRICK, [], .3)
                clock(k, 0, 26.1, h+.62, 2.2)
                k.around(disc(0, 26.1, 2.35, 28), .35, h+.5, .14, SAND)
                for d in (-1, 1):
                    quoins(k, d*(h+.5), 22.6, 29.6, h+.5, SAND, .8, .55, .07, -d)
                    k.poly([(d*2.6, 23.6, h+.52), (d*2.6+.5, 24.1, h+.52), (d*2.6, 24.6, h+.52), (d*2.6-.5, 24.1, h+.52)], SAND)
                pediment(k, -2.2, 2.2, 30.6, 2.2, h+.3, .3, SAND, back=1.4)
                with k.at(0, 31.6, h-1.3):
                    k.ngon(disc(0, 0, .5, 12), 2., (G, BLACK))
        cornice(k, ring, 21.9, .8, SAND, brackets=.8)
        o = h+.5
        big = [(-o, o), (o, o), (o, -o), (-o, -o)]
        cornice(k, big, 29.8, .9, SAND, brackets=.9)
        pyramid(k, -o, o, -o, o, 30.7, high+13.-30.7, SLATE, .4, .9)
        with k.at(0, high+13., 0):
            q = [(-.95, .95), (.95, .95), (.95, -.95), (-.95, -.95)]
            k.sweep(q, [(.15, -.3), (.15, 0), (0, .05), (0, 1.9), (.25, 2.05), (.25, 2.2), (-.9, 4.6)], 'copper')
            for t in range(4):
                with k.at(0, 0, 0, 90*t):
                    k.ngon(arch(0, .3, 1., 1.4, n=6), .97, ('lamp', rgb(255, 220, 150)))
            k.tube([(0, 4.5, 0), (0, 7.4, 0)], .06, 'gilt', 5)
            k.box(-.7, 6.2, -.03, .7, 6.28, .03, 'gilt')
        for sx in (-1, 1):
            for sz in (-1, 1):
                pinnacle(k, sx*(o-.3), 30.7, sz*(o-.3), .8, 4.6, SAND)


WINGS = (-29., -13., 5), (13., 36., 7)                       # from x to x, windows
WIN = dict(kind='arch', head='wedge', w=1.5, cols=2, rows=5, m=RED_BRICK, trim=SAND)
GROUND = dict(WIN, h=6.6, sill=1., top=4.5, w=1.9, band=.5)


def ground(k, x0, x1, n):
    """A wing's ground storey: what stands there until somebody comes near enough to see inside (rooms.py)."""
    storeys(k, x0, x1, 0, [GROUND], n, RED_BRICK, FRONT, SAND, (G, CREAM))


def front(k):
    """The head building: hall in the middle, wings, the tower at the western end, a glass canopy along the pavement."""
    fine = k.fine
    zf, zb = FRONT, SOUTH
    win = WIN
    # wings: two storeys and an attic behind a parapet
    for x0, x1, n in WINGS:
        y = storeys(k, x0, x1, GROUND['h'], [dict(win, h=5.8, sill=.9, top=3.8, kind='pair', w=1., band=.5)], n, RED_BRICK, zf, SAND, (G, CREAM))
        cornice(k, [(x0, zf), (x1, zf)], y, .9, SAND, closed=False, brackets=1.1)
        for i in range(n+1):
            x = x0+(x1-x0)*i/n
            k.box(x-.32, 0, zf, x+.32, y, zf+.22, RED_BRICK, 'b')
            k.box(x-.42, 0, zf, x+.42, .9, zf+.32, SAND, 'b')
            k.box(x-.4, 6.1, zf, x+.4, 6.65, zf+.34, SAND, 'b')
        y += .9
        mansard(k, x0, x1, zb+.3, zf-.3, y, 4.6, 2.2, SLATE, dormers=(x1-x0)/n*1.5, win=1.3, trim=SAND, curve=.06, sides='f')
        cresting(k, [(x0+2.4, zf-2.5), (x1-2.4, zf-2.5)], y+4.8, .8)
        for x in (x0+1.4, (x0+x1)/2, x1-1.4):
            chimney(k, x, zb+3., y, y+7.2, 2.2, .9, RED_BRICK, 6)
    with k.at(36., 0, (zf+zb)/2, 90):                       # the eastern end
        w = (zf-zb)/2
        y = storeys(k, -w, w, 0, [dict(win, h=6.6, sill=1., top=4.5, w=1.9, band=.5), dict(win, h=5.8, sill=.9, top=3.8, kind='pair', w=1., band=.5)], 4, RED_BRICK, 0, SAND, (G, CREAM))
        cornice(k, [(-w, 0), (w, 0)], y, .9, SAND, closed=False, brackets=1.1)
    # the hall: three great arches under a gable with a clockless wheel, tall curved roof
    x0, x1, H = -13., 13., 17.
    zc = zf+1.6
    doors = [arch(x, 0, 5.6, 11.) for x in (-7.6, 0, 7.6)]
    k.wall(x0, 0, x1, H, zc, RED_BRICK, doors, .9, open_=True)
    for o in doors:
        voussoirs(k, o, zc, .75, .12, (SAND, RED_BRICK), foot=0.)
        top = Hole(np.array([(o.lo[0], 4.5), (o.hi[0], 4.5)]+[tuple(p) for p in o.p[2:]]))
        k.glaze(top, zc, .7, 6, 5, (G, IRON), .09, lit=False, through=True)
        with k.at(o.c[0], 0, zc-.7, 180):
            k.ngon(Hole((np.c_[-(top.p[:, 0]-o.c[0]), top.p[:, 1]])[::-1]), .02, 'soot', np.tile((1., 0.), (len(top.p), 1)))
        k.box(o.lo[0], 4.1, zc-.85, o.hi[0], 4.55, zc-.45, (G, IRON))
        for d in (-1.45, 1.45):                             # posts between the doors, which stand open
            k.box(o.c[0]+d-.09, 0, zc-.75, o.c[0]+d+.09, 4.1, zc-.55, (G, IRON))
    for x in (-13., -3.8, 3.8, 13.):
        k.box(x-.65, 0, zc, x+.65, H if abs(x) > 9 else 12.6, zc+.45, RED_BRICK, 'b')
        k.box(x-.65, 14.9, zc, x+.65, H, zc+.45, RED_BRICK, 'b')
        k.box(x-.8, 0, zc, x+.8, 1.3, zc+.6, SAND, 'b')
        k.box(x-.8, 11.6, zc, x+.8, 12.2, zc+.6, SAND, 'b')
    k.box(x0, 12.6, zc, x1, 14.9, zc+.1, SAND, 'b')
    k.letters('KINGSMERE CENTRAL', 0, 13.05, zc+.08, 1.35, (G, rgb(60, 44, 36)), wide=23., deep=.12)
    for s, tn in ((x0, -90), (x1, 90)):
        with k.at(s, 0, (zc+zb)/2, tn):
            k.wall(-(zc-zb)/2, 0, (zc-zb)/2, H, 0, RED_BRICK, [], .4)
    path = [(x0, zb), (x0, zc), (x1, zc), (x1, zb)]
    cornice(k, path, H, 1.1, SAND, closed=False, brackets=1.1)
    mansard(k, x0, x1, zb+.2, zc, H+1.1, 7.4, 3.6, SLATE, dormers=6.5, win=1.7, trim=SAND, curve=.10, sides='f')
    cresting(k, [(x0+3.8, zc-3.8), (x1-3.8, zc-3.8), (x1-3.8, zb+4.), (x0+3.8, zb+4.)], H+8.8, 1., closed=True)
    pediment(k, -5.4, 5.4, H+1.1, 4.4, zc-.4, .5, SAND, back=3.)
    rose(k, 0, H+2.75, zc-.02, 1.15, SAND, .3, 8)
    for s in (-1, 1):
        pinnacle(k, s*13., H+1., zc, 1.3, 7., SAND)
    pinnacle(k, 0, H+5.3, zc-.2, .6, 3., SAND)
    tower(k, -32.5, FRONT-3.)
    # the canopy
    zc2 = zf+7.4
    iron = (P, IRON)
    for a, b in ((-28.6, -14.), (14., 36.)):
        n = int((b-a)/3.65)
        for i in range(n+1):
            x = a+(b-a)*i/n
            if i % 2 == 0:
                k.column(x, zc2-1.2, 0, 4.2, .16, iron, square=False)
            k.bars([(x, 4.9, zf), (x, 4.3, zf)], [(x, 4.3, zc2), (x, 4.3, zc2)], .12, iron)
        k.poly([(a, 5., zf), (a, 4.35, zc2), (b, 4.35, zc2), (b, 5., zf)], 'soot')
        k.poly([(a, 4.96, zf), (b, 4.96, zf), (b, 4.31, zc2), (a, 4.31, zc2)], 'soot', uv=[(1, 0)]*4)
        if fine:                                            # a valance of pointed boards
            x = np.arange(a, b-.2, .28)
            q = [[(v, 4.4, zc2+.04), (v, 3.95, zc2+.04), (v+.12, 3.8, zc2+.04), (v+.24, 3.95, zc2+.04)] for v in x]
            k.quads(q, (G, CREAM), two=True)
            k.box(a, 4.3, zc2-.02, b, 4.45, zc2+.06, iron)
        else:
            k.box(a, 3.9, zc2, b, 4.4, zc2+.04, (G, CREAM))


def hall(k):
    """Inside: a chequered floor, the ways to the two rooms beside it, tiles and plaster, the stair up into the light."""
    x0, x1, z0, z1, H = -12.6, 12.6, SOUTH, FRONT+.7, 15.4
    tile, plaster = ('faience', rgb(74, 116, 98)), ('stucco', rgb(240, 226, 190))
    n = 13 if k.fine else 1
    for i in range(n):                                      # black and white squares
        for j in range(8 if k.fine else 1):
            a, b = x0+(x1-x0)*i/n, x0+(x1-x0)*(i+1)/n
            c, d = z0+(z1-z0)*j/8, z0+(z1-z0)*(j+1)/8 if k.fine else z1
            if d > 21.9 or a >= STAIR-.1 or b <= -STAIR+.1 or not k.fine:
                k.floor(a, c, b, d, .06, ('granite' if (i+j) % 2 else 'limestone'))
            elif b > STAIR or a < -STAIR:                   # what is left of a square beside the stair
                k.floor(max(a, STAIR) if a > 0 else a, c, b if a > 0 else min(b, -STAIR), d, .06, ('granite' if (i+j) % 2 else 'limestone'))
    for s in (-1, 1):
        with k.at(s*x1, 0, (z0+z1)/2, -90*s):
            w = (z1-z0)/2
            k.wall(-w, 0, w, 3.2, 0, tile, [], .2, cell=3.)
            k.box(-w, 3.2, 0, w, 3.5, .14, STONE, 'b')
            k.wall(-w, 3.5, w, H, 0, plaster, [], .2, cell=3.)
            way_in(k, s)
            for x in (-6.4, 6.4) if k.fine else ():         # pilasters
                k.box(x-.35, 0, 0, x+.35, H-1.6, .28, STONE, 'b')
                k.box(x-.5, H-1.9, 0, x+.5, H-1.4, .5, STONE, 'b')
    with k.at(0, 0, z0):                                    # to the platforms: three arches at the head of the stair
        hs = [arch(x, PLAT if x == 0 else PLAT+1., 6.6 if x == 0 else 3.6, 7. if x == 0 else 5.) for x in (-7.8, 0, 7.8)]
        o = Hole([(-STAIR, 0), (STAIR, 0), (STAIR, PLAT+3.2)]+[(STAIR*math.cos(t), PLAT+3.2+4.1*math.sin(t)) for t in np.linspace(0, math.pi, 15)[1:-1]]+[(-STAIR, PLAT+3.2)])
        k.wall(x0, 0, x1, H, 0, plaster, [o, hs[0], hs[2]], .5, open_=True)
        k.around(Hole(o.p[2:]), .5, 0, .12, STONE, PLAT)
        for h in (hs[0], hs[2]):
            k.around(h, .3, 0, .1, STONE)
            k.glaze(h, 0, .3, 3, 5, (G, IRON), lit=False, through=True)
    k.floor(x0, z0, x1, z1, H, (G, rgb(232, 222, 196)), up=False)
    for x in (-8.4, 0, 8.4):                                # a coffered ceiling with lights in it
        k.box(x-3.2, H-.14, z0+3., x+3.2, H-.02, z1-3., 'gilt', 'u')
        k.poly([(x-3., H-.16, z0+3.2), (x+3., H-.16, z0+3.2), (x+3., H-.16, z1-3.2), (x-3., H-.16, z1-3.2)], 'soot', uv=[(1, 0)]*4)
    for x in (-4.2, 4.2):
        k.box(x-.35, H-.6, z0, x+.35, H, z1, (G, rgb(232, 222, 196)), 'u')
    zt = 22.                                                # the stair: two flights with a landing
    zt = k.steps(-STAIR, STAIR, zt, .06, PLAT/2+.03, 'granite', .3, 20)
    k.box(-STAIR, 0, zt-1.4, STAIR, PLAT/2+.03, zt, 'granite', 'd')
    flight(k, zt-1.4)
    for x in (-STAIR, 0, STAIR):
        s = 0 if x == 0 else math.copysign(.16, x)
        pts = [(x+s, .06, 22.2), (x+s, PLAT/2, 16.), (x+s, PLAT/2, 14.6), (x+s, PLAT, 9.6)]
        k.rail(pts, 1., 'gilt', 1.5, 1, .04, .03)
        if x:
            for a, b in zip(pts[:-1], pts[1:]):
                q = [(a[0], 0, a[2]), (b[0], 0, b[2]), (b[0], b[1]+.35, b[2]), (a[0], a[1]+.35, a[2])]
                k.poly(q, tile)
                k.poly(q[::-1], tile)
    furniture(k)
    with k.at(0, H, 20.):                                   # a ring of lamps
        k.bars([(0, 0, 0)], [(0, -5., 0)], .06, 'gilt')
        a = np.arange(16)*math.pi/8
        k.line(np.stack([1.9*np.cos(np.r_[a, 0]), 0*np.r_[a, 0]-5., 1.9*np.sin(np.r_[a, 0])], 1), .12, 'gilt')
        k.bars(np.zeros((8, 3))-(0, 3.6, 0), np.stack([1.9*np.cos(a[::2]), 0*a[::2]-5., 1.9*np.sin(a[::2])], 1), .04, 'gilt')
        for t in a:
            k.lathe([(.05, -5.), (.16, -4.86), (.13, -4.65), (0, -4.6)], 6, ('lamp', rgb(255, 226, 170)), (1.9*math.cos(t), 0, 1.9*math.sin(t)))


ROOMS_BESIDE = {-1: ('BOOKING HALL', 'BY THE STREET, UNDER THE CLOCK TOWER'), 1: ('REFRESHMENT ROOM', 'BY THE STREET, UNDER THE CANOPY')}
WOOD, WOODD, SIGN, LAMPLIGHT = (G, rgb(128, 74, 40)), (G, rgb(84, 46, 28)), (G, rgb(28, 48, 86)), ('lamp', rgb(255, 214, 150))
# What stands about in the hall, for whoever runs into it (tracks.walls): x0 z0 x1 z1 and how high.
HALL_SOLIDS = [(-10.6, 14.0, -7.9, 16.7, 3.4), (8.8, 14.9, 9.6, 15.7, 4.9), (-10.3, 22.9, -7.3, 24.1, 1.), (7.3, 22.9, 10.3, 24.1, 1.), (-10.3, 19.2, -7.3, 20.4, 1.), (7.3, 19.2, 10.3, 20.4, 1.)]


def way_in(k, s):
    """The wall towards one of the two rooms, in its own frame: a portal with the name of what lies behind it, and lit windows
    on either hand. The doors here are for luggage; people go in from the street."""
    name, where = ROOMS_BESIDE[s]
    c = -1.4*s                                              # a little towards the stair, out of the way of the pilasters
    o = arch(c, 0, 3.4, 4.9, n=10 if k.fine else 4)
    k.box(c-2.3, 0, 0, c+2.3, 6.5, .22, STONE, 'bd')
    k.ngon(o, .23, WOODD)
    k.around(o, .34, .22, .14, SAND, 0)
    sp = 3.2
    if k.fine:
        for e in (-1, 1):                                   # two leaves: panels below, glass with light behind it above
            x0, x1 = sorted((c+e*.04, c+e*1.60))
            k.box(x0, .1, .23, x1, sp-.06, .29, WOOD, 'b')
            k.box(x0+.22, .3, .29, x1-.22, 1.1, .33, WOODD, 'b')
            for i in range(2):
                a = x0+.2+i*.60
                k.rect(a, 1.35, a+.54, sp-.3, .295, LAMPLIGHT)
            k.box(c+e*.14-.03, 1.1, .29, c+e*.14+.03, 1.5, .36, 'gilt', 'b')
        k.box(c-1.68, sp-.08, .23, c+1.68, sp+.10, .36, WOOD, 'b')
        f = arch(c, sp+.10, 3.1, 1.52, n=8)
        k.ngon(f, .245, LAMPLIGHT)
        for t in (30, 60, 90, 120, 150):
            r = math.radians(t)
            k.bars([(c+.3*math.cos(r), sp+.12+.3*math.sin(r), .27)], [(c+1.54*math.cos(r), sp+.12+1.5*math.sin(r), .27)], .05, WOOD)
        k.around(disc(c, sp+.12, .30, 10), .05, .25, .03, WOOD)
    else:
        k.rect(c-1.4, 1.3, c+1.4, 4.2, .24, LAMPLIGHT)
    k.box(c-2.1, 5.24, .22, c+2.1, 5.98, .30, SIGN, 'b')
    k.letters(name, c, 5.52, .30, .34, (G, WHITE), wide=3.7, deep=.012)
    if k.fine:
        k.letters(where, c, 5.32, .30, .11, (G, WHITE), wide=3.7, deep=.006)
    for x in (c-4.1, c+4.1):                                # windows into the room beside: warm, and nobody can quite see in
        if abs(x) > 6.1:
            continue
        q = arch(x, 1.2, 2.2, 3.9, n=8 if k.fine else 3)
        k.box(x-1.5, 0, 0, x+1.5, 1.2, .14, WOOD, 'b')
        k.ngon(q, .02, LAMPLIGHT)
        k.around(q, .20, .0, .14, SAND)
        if k.fine:
            k.box(x-1.2, 1.12, 0, x+1.2, 1.22, .24, STONE, 'b')
            for u in (-.37, .37):
                k.box(x+u-.03, 1.2, .02, x+u+.03, 4.9, .08, WOOD, 'b')
            for y in (2.1, 3.0, 3.95):
                k.box(x-1.08, y-.03, .02, x+1.08, y+.03, .07, WOOD, 'b')
            k.box(x-1.08, 1.2, .021, x+1.08, 2.1, .03, (G, rgb(196, 176, 132)), 'b')             # ground glass as high as a face
    if k.fine:                                              # sheets with the times, a frame each
        for x in (6.4*s*0+c+6.6*s, ):
            if abs(x) < 6.9:
                k.box(x-.9, 1.3, 0, x+.9, 2.7, .06, WOODD, 'b')
                for i in range(3):
                    k.box(x-.82+i*.56, 1.38, .06, x-.82+i*.56+.50, 2.62, .066, (G, rgb(240, 234, 214)), 'b')
                    k.quads([[(a, y, .068), (b, y, .068), (b, y+.03, .068), (a, y+.03, .068)] for a, b, y in ((x-.78+i*.56, x-.78+i*.56+.42-.10*(j % 3), 1.46+j*.11) for j in range(9))], (G, rgb(80, 72, 66)))


def no_hands(k, x, y, z, r):
    """A dial with a card on it where the hands were: which of the town's clocks is right is before a committee."""
    n = 24 if k.fine else 10
    k.around(disc(x, y, r, n), r*.12, z, .08, (G, BLACK))
    k.ngon(disc(x, y, r, n), z+.02, ('lamp', rgb(255, 246, 222)))
    if k.fine:
        a = np.arange(12)*math.pi/6
        s, c = np.sin(a), np.cos(a)
        k.bars(np.c_[x+s*r*.76, y+c*r*.76, 0*a+z+.04], np.c_[x+s*r*.92, y+c*r*.92, 0*a+z+.04], r*.07, (G, BLACK), .02, up=(0, 0, 1))
        k.box(x-.24, y-.14, z+.03, x+.24, y+.10, z+.045, (G, WHITE), 'b')
        k.bars([(x-.20, y+.10, z+.035), (x+.20, y+.10, z+.035)], [(x, y+.20, z+.035), (x, y+.20, z+.035)], .008, (G, BLACK))
        for t, v in (('HANDS', -.005), ('ON STRIKE', -.105)):
            k.letters(t, x, y+v, z+.045, .072, (G, BLACK), wide=.40, deep=.004, lift=.001, backs=False)


def furniture(k):
    """A kiosk, a clock on a post, four benches, and the great board over the landing."""
    fine = k.fine
    black, amber = (G, rgb(18, 18, 20)), ('lamp', rgb(255, 190, 70))
    with k.at(0, 7.7, 15.3):                                # departures, for everybody who is already running
        k.box(-3.9, 0, -.16, 3.9, 2.5, .16, black)
        k.box(-4., -.08, -.2, 4., 0, .2, 'gilt')
        k.box(-4., 2.5, -.2, 4., 2.6, .2, 'gilt')
        for x in (-3.2, 3.2):
            k.bars([(x, 2.6, 0)], [(x, 7.6, 0)], .05, 'gilt')
        k.letters('DEPARTURES', 0, 2.06, .16, .28, amber, deep=.01)
        if fine:
            for i in range(6):
                y = 1.72-i*.30
                w = (1.9, 2.6, 1.5, 2.2, 2.9, 1.7)[i]
                k.boxes([(-3.6, y, .16, -2.9, y+.16, .172), (-2.6, y, .16, -2.6+w, y+.16, .172), (1.1, y, .16, 1.3, y+.16, .172), (1.8, y, .16, 1.8+(1.5, 1.1, 1.5, .9, 1.5, 1.2)[i], y+.16, .172)], amber, 'b')
    with k.at(-9.25, .06, 15.35, 45):                       # papers, humbugs, directions
        n = 8
        p = [(1.30*math.cos(math.tau*(i+.5)/n), 1.30*math.sin(math.tau*(i+.5)/n)) for i in range(n)]
        for i in range(n):
            (ax, az), (bx, bz) = p[i], p[(i+1) % n]
            m = ((ax+bx)/2, (az+bz)/2)
            t = math.degrees(math.atan2(m[0], m[1]))
            with k.at(m[0], 0, m[1], t):
                h = math.dist(p[0], p[1])/2
                k.box(-h, 0, -.06, h, 1.0, 0, (G, rgb(34, 70, 62)), 'b')
                k.box(-h, .98, -.06, h, 1.06, .14, WOOD, 'b')
                k.box(-h, 2.35, -.06, h, 2.8, .02, (G, rgb(34, 70, 62)), 'b')
                if fine:
                    k.rect(-h+.05, 1.06, h-.05, 2.35, -.05, LAMPLIGHT if i % 2 else (G, rgb(214, 196, 150)))
                    if i % 2 == 0:                          # racks of papers
                        k.boxes([(-h+.10+(j % 3)*.28, 1.16+(j//3)*.40, -.05, -h+.10+(j % 3)*.28+.24, 1.16+(j//3)*.40+.33, -.02) for j in range(9)], (G, rgb(236, 230, 214)), 'b')
                    k.box(-h-.02, 1.06, -.08, -h+.04, 2.35, .02, WOOD)
                if fine and i % 2 == 0:
                    k.letters('COURIER', 0, 2.50, .02, .17, 'gilt', wide=.86, deep=.008)
                k.poly([(-h*1.28, 2.78, .26), (h*1.28, 2.78, .26), (0, 3.42, -1.2)], (G, rgb(24, 52, 46)))
                if fine:
                    k.poly([(h*1.28, 2.78, .26), (-h*1.28, 2.78, .26), (-h, 2.78, 0), (h, 2.78, 0)], WOOD)
        k.lathe([(.10, 3.30), (.16, 3.42), (.05, 3.52), (.09, 3.62), (0, 3.70)], 8, 'gilt', cap=False)
    with k.at(9.2, .06, 15.3):                              # under which people have agreed to meet since 1869
        k.lathe([(.38, 0), (.36, .12), (.20, .24), (.12, .60), (.085, .9), (.085, 3.3), (.16, 3.45), (.10, 3.6)], 12 if fine else 6, (P, IRON), cap=False)
        k.box(-.52, 3.55, -.52, .52, 4.62, .52, (G, rgb(34, 60, 54)), '')
        k.box(-.60, 4.62, -.60, .60, 4.72, .60, 'gilt')
        for t in range(4):
            with k.at(0, 0, 0, 90*t):
                no_hands(k, 0, 4.08, .53, .42)
        k.lathe([(.40, 4.72), (.12, 4.92), (0, 5.2)], 8, 'gilt', cap=False)
    for x in (-8.8, 8.8):
        for z in (19.8, 23.5):
            with k.at(x, .06, z):
                for e in (-1, 1):
                    k.box(-1.5, .42, min(0, e*.52), 1.5, .48, max(0, e*.52), 'planks')
                k.box(-1.5, .48, -.05, 1.5, .98, .05, 'planks')
                for d in (-1.3, 0, 1.3):
                    k.box(d-.05, 0, -.46, d+.05, .42, .46, (P, IRON))
    if fine:                                                # what waits with whoever sits there
        for x, z, w, h, c in ((-10.6, 23.2, .7, .46, rgb(120, 70, 44)), (-7.0, 20.4, .56, .38, rgb(52, 74, 92)), (10.7, 19.5, .8, .5, rgb(90, 50, 46)), (10.75, 20.25, .5, .36, rgb(170, 140, 84))):
            k.box(x-w/2, .06, z-.10, x+w/2, .06+h, z+.10, (G, c), 'd', bevel=.03)
            k.tube([(x-.07, .06+h, z), (x-.06, .11+h, z), (x+.06, .11+h, z), (x+.07, .06+h, z)], .012, (G, rgb(40, 28, 22)), 5)


def flight(k, z):
    """The upper flight, from the landing to the platform."""
    n = 20
    run = (z-9.6)/n
    i = np.arange(n if k.fine else 5)
    m = len(i)
    h, r = (PLAT-PLAT/2-.03)/m, run*n/m
    k.boxes(np.stack([0*i-STAIR, 0*i, z-(i+1)*r, 0*i+STAIR, PLAT/2+.03+(i+1)*h, z-i*r], 1), 'granite', 'bd')
    return z-n*run


def station(k):
    front(k)
    hall(k)
    shed(k)
    k.box(-L, 0, SOUTH-.1, -13., EAVES, SOUTH+.3, ('stucco', CREAM), 'd')
    k.box(13., 0, SOUTH-.1, L, EAVES, SOUTH+.3, ('stucco', CREAM), 'd')
