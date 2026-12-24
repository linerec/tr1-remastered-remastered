"""Weir Lane power station, the gasholders, Tarn's brewery, the waterworks. Metres; z is the front, y from the yard."""
import math

import numpy as np

from boats import BLACK, CREAM, GREEN, WHITE
from harbour import clock
from kit import Hole, arch, rect, rgb
from masonry import (BLUE_BRICK, RED_BRICK, SAND, SLATE, STOCK, STONE, cornice, mansard, pediment, pyramid, storeys, voussoirs)

G, P = 'gloss', 'plating'
IRON = rgb(60, 88, 84)
CONC = ('stucco', rgb(196, 192, 182))


def stack(k, x, z, y0, y1, r0, r1, m=STOCK, bands=2, cap=CONC):
    """A factory chimney with a corbelled head."""
    n = 28 if k.fine else 10

    def r(y):
        t = (y-y0)/(y1-y0)
        return r0+(r1-r0)*(1-(1-t)**1.25)
    ys = np.linspace(y0, y1-3., 7)
    k.lathe([(r(y), y) for y in ys]+[(r(y1)+.12, y1-2.8), (r(y1)+.5, y1-1.9), (r(y1)+.5, y1-1.), (r(y1)+.2, y1-.8), (r(y1)+.2, y1)], n, m, (x, 0, z), cap=False)
    k.lathe([(r(y1)+.2, y1), (r(y1)-.35, y1), (r(y1)-.35, y1-1.5), (0, y1-1.6)], n, 'rubber', (x, 0, z), cap=False)
    for i in range(bands):
        y = y1-6.-i*3.2
        k.lathe([(r(y)+.04, y), (r(y)+.12, y+.1), (r(y)+.12, y+1.1), (r(y)+.04, y+1.2)], n, cap, (x, 0, z), cap=False)
    if k.fine:
        for i in range(int((y1-y0-6)/.45)):                 # rungs
            y = y0+3+i*.45
            k.box(x-.25, y, z+r(y)+.02, x+.25, y+.05, z+r(y)+.18, 'rust', 'b')
    for a in (0, 2.09, 4.19):
        k.lathe([(.16, y1-4.), (.16, y1-3.7), (0, y1-3.6)], 6, ('lamp', rgb(255, 40, 24)), (x+(r1+.3)*math.cos(a), 0, z+(r1+.3)*math.sin(a)))


# ---------------------------------------------------------------------------------------------------- power
def powerstation(k):
    """1933: a brick cathedral for boilers, stepped like an organ, three stacks in a row behind it, the turbine hall in glass before. 60 x 66 m."""
    fine = k.fine
    brick, stone = STOCK, CONC
    # turbine hall: z 8..31, twelve bays of window twelve metres high
    L, zf, zb, H = 30., 31., 9., 19.
    n = 9
    b = 2*L/n
    for turn, a, c, m, z in ((0, -L, L, n, zf), (90, -zf, -zb, 3, L), (270, zb, zf, 3, L)):
        with k.at(0, 0, 0, turn):
            w = (c-a)/m
            hs = [rect(a+w*(i+.5), 2.2, w-2.6, 12.6) for i in range(m)]
            if turn == 0:
                hs[4] = rect(0, 0, w-2.6, 14.8)
            k.wall(a, 0, c, H, z, brick, hs, .9)
            for i, h in enumerate(hs):
                k.glaze(h, z, .8, 5, 13 if fine else 5, (G, rgb(74, 96, 88)), .07)
                k.box(h.lo[0]-.3, h.hi[1], z, h.hi[0]+.3, h.hi[1]+.5, z+.2, stone, 'b')
                for d in range(3) if fine else ():           # stepped brickwork over every window
                    k.box(h.lo[0]+.4+d*.7, h.hi[1]+.5+d*.55, z, h.hi[0]-.4-d*.7, h.hi[1]+1.05+d*.55, z+.16-.04*d, brick, 'b')
            for i in range(m+1):
                x = a+w*i
                k.box(x-.75, 0, z, x+.75, H+1.2, z+.6, brick, 'b')
                k.box(x-.45, 0, z+.6, x+.45, H-.4, z+.95, brick, 'b')
                k.box(x-.85, H+1.2, z-.4, x+.85, H+1.6, z+1., stone)
            k.box(a, H-.9, z, c, H-.5, z+.3, stone, 'b')
            k.box(a, H+.5, z-.4, c, H+.9, z+.2, stone)
            k.box(a, 1.4, z, c, 1.9, z+.3, stone, 'b')
    k.wall(-L, H-2, L, H+.9, zf-.4, brick, [], .3)
    k.box(-3.4, 0, zf, 3.4, 5., zf+1.4, stone, 'b')
    k.rect(-2.4, .1, 2.4, 4.2, zf+1.42, (P, rgb(46, 70, 64)))
    with k.at(0, 0, zf):
        k.letters('KINGSMERE ELECTRIC', 0, 16.6, .32, 1.15, (P, rgb(60, 56, 50)), wide=44., w=.26, deep=.12)
    k.slab([(-L, zf-.4), (L, zf-.4), (L, zb), (-L, zb)], H+.4, 'felt')
    k.box(-L+5, H+.4, 17., L-5, H+2.4, 23., (P, rgb(110, 118, 114)), 'd')
    k.gable(-L+5, L-5, 17., 23., H+2.4, 1.4, 'soot', .1, (P, rgb(110, 118, 114)))
    # the boiler house: three steps up to the stacks
    for i, (x, z0, z1, h) in enumerate(((27.5, -14., 9., 30.), (22., -11.5, 6.5, 36.), (15., -9.5, 4.5, 41.))):
        low = (0, 30., 36.)[i]
        for turn, a, c, z in ((0, -x, x, z1), (180, -x, x, -z0), (90, -z1, -z0, x), (270, z0, z1, x)):
            with k.at(0, 0, 0, turn):
                k.wall(a, low, c, h, z, brick, [], .3)
                m = max(2, int((c-a)/4.4))
                for j in range(m+1):
                    q = a+(c-a)*j/m
                    k.box(q-.55, low, z, q+.55, h-1.1, z+.45, brick, 'b')
                for j in range(m):
                    q = a+(c-a)*(j+.5)/m
                    y0 = H+2.5 if i == 0 and turn == 0 else low+1.2
                    if h-3.2-y0 > 2:
                        o = rect(q, y0, 1.5, h-3.2-y0)
                        k.glaze(o, z+.02, 0, 2, max(2, int(o.h/1.4)), (G, rgb(74, 96, 88)), .06)
                        k.around(o, .16, z, .1, stone)
                k.box(a, h-1.1, z, c, h-.6, z+.6, stone, 'b')
                k.box(a, h, z-.4, c, h+.35, z+.3, stone)
        k.slab([(-x, z1), (x, z1), (x, z0), (-x, z0)], h-.2, 'felt')
    for x in (-13., 0., 13.):
        k.box(x-4.2, 41., -7., x+4.2, 46., 2., brick, 'd')
        for j in range(3):
            k.box(x-4.4+j*.3, 45.+j*.8, -7.2+j*.3, x+4.4-j*.3, 45.5+j*.8, 2.2-j*.3, stone)
        stack(k, x, -2.5, 45., 92. if x == 0 else 86., 3.2, 2.2, brick, 3)
    # precipitators, ducts, the switch house, coal on a belt from the river
    for x in np.arange(-22., 23., 11.):
        k.box(x-3.4, 0, -28., x+3.4, 15., -17., ('corrugated', rgb(150, 156, 150)), 'd')
        k.box(x-2.4, 15., -26., x+2.4, 17.5, -19., ('corrugated', rgb(120, 126, 120)), 'd')
        k.box(x-1.5, 10., -17., x+1.5, 13., -13.8, (P, rgb(120, 126, 124)))
        for q in (-2.8, 2.8):
            k.box(x+q-.2, 0, -28.4, x+q+.2, 15., -28., 'rust')
    a, c = np.array([-34., 4., 28.]), np.array([-27.5, 33., -4.])
    for z in (-1.4, 1.4):
        k.lattice(a+(z, 0, 0), c+(z, 0, 0), a+(z, 2.6, 0), c+(z, 2.6, 0), 12 if fine else 6, .3, 'rust')
    k.bars([a+(0, 1.3, 0)], [c+(0, 1.3, 0)], 2.7, ('corrugated', rgb(130, 90, 70)), 2.3)
    for t in (.15, .45, .75):
        q = a+(c-a)*t
        for d in (-1.3, 1.3):
            k.bars([(q[0]+d*1.6, 0, q[2])], [(q[0]+d, q[1], q[2])], .35, 'rust')
    k.box(-37., 0, 25., -31., 9., 32., ('corrugated', rgb(130, 90, 70)), 'd')


# ---------------------------------------------------------------------------------------------------- gas
def gasholder(k, r=20., high=33., lift=.62, tiers=3):
    """A frame of iron columns and girders with the bell part way up; lift: how full it is."""
    fine = k.fine
    n = 20
    col, bell = (P, rgb(96, 116, 108)), (P, rgb(126, 112, 92))
    a = np.arange(n)*2*math.pi/n
    c = np.stack([r*np.cos(a), 0*a, r*np.sin(a)], 1)
    hs = np.linspace(0, high, tiers+1)
    for i in range(n):                                      # lattice standards, two chords and a web
        o = c[i]/r
        for y0, y1 in zip(hs[:-1], hs[1:]):
            if fine:
                k.lattice(c[i]+(0, y0, 0), c[i]+(0, y1, 0), c[i]+o*1.1+(0, y0, 0), c[i]+o*1.1+(0, y1, 0), 8, .26, col, cross=True)
            else:
                k.bars([c[i]+o*.55+(0, y0, 0)], [c[i]+o*.55+(0, y1, 0)], .8, col, .5)
        k.box(c[i][0]+o[0]*.5-1., 0, c[i][2]+o[2]*.5-1., c[i][0]+o[0]*.5+1., 1.3, c[i][2]+o[2]*.5+1., BLUE_BRICK, 'd')
        k.lathe([(.5, high), (.3, high+.4), (.45, high+.8), (0, high+1.7)], 8 if fine else 4, col, tuple(c[i]+o*.55), cap=False)
    d = np.roll(c, -1, 0)
    for y in hs[1:]:                                        # girders between them, crossed ties in the panels
        if fine:
            for i in range(n):
                k.lattice(c[i]+(0, y-.9, 0), d[i]+(0, y-.9, 0), c[i]+(0, y, 0), d[i]+(0, y, 0), 6, .18, col)
        else:
            k.bars(c+(0, y-.45, 0), d+(0, y-.45, 0), .3, col, .9)
    for y0, y1 in zip(hs[:-1], hs[1:]):
        k.bars(np.r_[c+(0, y0+.3, 0), c+(0, y1-1., 0)], np.r_[d+(0, y1-1., 0), d+(0, y0+.3, 0)], .07 if fine else .12, col)
    k.lathe([(r+3.2, 0), (r+3.2, 1.5), (r+2.7, 1.5), (r+2.7, .1)], 48 if fine else 20, BLUE_BRICK, cap=False)                # the tank's wall
    m = 56 if fine else 24
    y, q = .6, r-.9
    for i in range(tiers):                                  # the lifts, telescoped
        h = high*lift/tiers
        k.lathe([(q, y), (q, y+h-.7), (q+.25, y+h-.6), (q+.25, y+h), (q-.7, y+h)], m, bell, cap=False)
        for j in range(n if fine else 0):
            k.box(*(np.array([(q+.12)*math.cos(a[j]), 0, (q+.12)*math.sin(a[j])])+(-.12, y, -.12)), *(np.array([(q+.12)*math.cos(a[j]), 0, (q+.12)*math.sin(a[j])])+(.12, y+h-.7, .12)), bell)
        y, q = y+h, q-.7
    k.lathe([(q*math.cos(t*math.pi/2), y+2.6*math.sin(t*math.pi/2)) for t in np.linspace(0, .98, 7 if fine else 4)], m, bell)
    k.line([((r+2.)*math.cos(t), t*high/5.6, (r+2.)*math.sin(t)) for t in np.linspace(0, 5.6, 60 if fine else 16)], .9, 'steel', .12)                    # a stair winds round it
    if fine:
        k.rail([((r+2.4)*math.cos(t), t*high/5.6, (r+2.4)*math.sin(t)) for t in np.linspace(0, 5.6, 60)], 1.05, 'steel', 1.6, 2)


# ---------------------------------------------------------------------------------------------------- beer
def brewery(k):
    """Tarn's, 1882: a tower brewery, the grain hoisted to the top and the beer let down floor by floor; copper hats, a tall stack. 34 x 30 m."""
    fine = k.fine
    red, trim = RED_BRICK, SAND
    seg = dict(kind='seg', w=1.5, head='wedge', cols=4, rows=5, m=red, trim=trim, deep=.25, band=.3)
    # the long store
    for turn, a, b, n, z in ((0, -17., 3., 6, 9.), (180, -3., 17., 6, 9.), (270, -9., 9., 5, 17.)):
        with k.at(0, 0, 0, turn):
            storeys(k, a, b, 0, [dict(seg, h=4.8, sill=1.2, top=2.6, w=1.8), dict(seg, h=4.), dict(seg, h=3.8, band=0.)], n, red, z, trim, (G, rgb(60, 66, 62)))
            w = (b-a)/n
            for i in range(n+1):
                k.box(a+w*i-.35, 0, z, a+w*i+.35, 12.6, z+.25, red, 'b')
            k.box(a, 12., z, b, 12.6, z+.4, trim, 'b')
    k.gable(-17., 3., -9., 0., 12.6, 4., SLATE, .4, red)
    k.gable(-17., 3., 0., 9., 12.6, 4., SLATE, .4, red)
    with k.at(0, 0, 9.3):                                   # the name in letters as tall as a man along the gutter
        x = np.linspace(-16., 2., 13)
        k.bars(np.stack([x, 0*x+12.6, 0*x], 1), np.stack([x, 0*x+15.3, 0*x], 1), .1, (G, BLACK))
        k.bars(np.stack([x, 0*x+15.1, 0*x], 1), np.stack([x, 0*x+13.4, 0*x-2.], 1), .08, (G, BLACK))
        for y in (13., 15.2):
            k.box(-16.4, y, -.05, 2.4, y+.1, .05, (G, BLACK))
        k.letters('TARN & SONS  FINE ALES', -7., 13.25, .05, 1.75, (G, rgb(236, 190, 70)), wide=18.4, deep=.1, neon=rgb(255, 170, 60))
    # the tower, 27 m, with louvres at the top and a mansard of copper
    x0, x1, z0, z1 = 3., 15., -6., 6.
    for turn, a, b, z in ((0, x0, x1, z1), (180, -x1, -x0, -z0), (90, -z1, -z0, x1), (270, z0, z1, -x0)):
        with k.at(0, 0, 0, turn):
            y = storeys(k, a, b, 0, [dict(seg, h=5.2, w=2., top=3., kind='arch'), dict(seg, h=4.4), dict(seg, h=4.4), dict(seg, h=4.4), dict(seg, h=5., kind='arch', w=1.8, top=3.6, glass='glass')], 3, red, z, trim,
                        (G, rgb(60, 66, 62)))
            for i in range(4):
                q = a+(b-a)*i/3
                k.box(q-.4, 0, z, q+.4, y, z+.3, red, 'b')
            for i in range(9):                              # corbels
                q = a+(b-a)*(i+.5)/9
                k.box(q-.25, y-.9, z, q+.25, y-.2, z+.5, trim, 'b')
            k.box(a-.4, y-.2, z, b+.4, y+.4, z+.7, trim, 'b')
    mansard(k, x0-.2, x1+.2, z0-.2, z1+.2, y+.4, 5., 2.6, SLATE, 'copper', dormers=5.4, win=1.5, trim=trim, sides='fb')
    k.box(6.2, y+5., -2.8, 11.8, y+8.4, 2.8, ('planks', rgb(210, 200, 180)), 'd')
    for t in range(4):
        with k.at(9., 0, 0, 90*t):
            for i in range(6):
                k.box(-2.4, y+5.5+i*.46, 2.8, 2.4, y+5.72+i*.46, 2.98, ('planks', rgb(180, 170, 150)), 'b')
    pyramid(k, 6., 12., -3., 3., y+8.4, 5.2, 'copper', .5)
    k.tube([(9., y+13.3, 0), (9., y+16.4, 0)], .06, 'gilt', 6)
    with k.at(9., y+15.6, 0, 20):                           # a barrel for a weather vane
        k.box(-1.3, -.05, -.04, 1.3, .05, .04, 'gilt')
        with k.at(-.35, .5, 0, roll=-90):
            k.lathe([(.25, 0), (.36, .35), (.25, .7), (0, .71)], 10, 'gilt')
    k.box(8.3, 0, z1, 9.7, y-1., z1+1.3, ('boards', rgb(90, 40, 34)), 'b')                         # the sack hoist
    k.gable(7.9, 10.1, z1, z1+1.8, y-1., .9, SLATE, .1, ('boards', rgb(90, 40, 34)))
    clock(k, 12.9, 19.2, z1+.05, .9)
    stack(k, -13.5, -13., 0, 46., 2.2, 1.35, red, 2, trim)
    with k.at(-13.5, 0, -13., 20):
        for i, c in enumerate('TARN'):
            k.letters(c, 0, 34.-i*3.1, 1.75, 2.4, (G, CREAM), deep=.14)
    k.box(-16.5, 0, -16., -10.5, 7., -9., red, 'd')
    k.gable(-16.5, -10.5, -16., -9., 7., 2.4, SLATE, .3, red)
    for x in (5.5, 9.5, 13.5):                              # tanks and casks in the yard
        k.lathe([(1.5, 0), (1.5, 6.5), (1.2, 7.1), (0, 7.4)], 20 if fine else 8, 'chrome', (x, .5, -9.), cap=False)
    r = np.random.default_rng(3)
    for i in range(18 if fine else 5):
        x, z = -15.+i % 9*1.1, 11.+i//9*1.2
        for j in range(r.integers(1, 3)):
            k.lathe([(.28, 0), (.38, .3), (.38, .5), (.28, .8), (0, .8)], 10 if fine else 5, 'planks', (x, j*.82, z))
    for x in (-6., 1.):                                     # gateposts and an arch with the name
        k.box(x-.5, 0, 13.4, x+.5, 4., 14.4, red, 'd')
        k.box(x-.65, 4., 13.25, x+.65, 4.4, 14.55, trim)
    k.line([(-6., 4.4, 13.9), (-4.6, 5.4, 13.9), (-2.5, 5.9, 13.9), (-.4, 5.4, 13.9), (1., 4.4, 13.9)], .14, (G, BLACK), up=(0, 0, 1))
    k.letters('TARN', -2.5, 4.5, 13.86, .9, (G, rgb(214, 170, 60)), deep=.08)


# ---------------------------------------------------------------------------------------------------- water
def waterworks(k):
    """1866: an engine house dressed as a palace, a tower for the standpipe that passes for a belfry, round filter beds. 60 x 30 m."""
    fine = k.fine
    poly_ = ('brick_stock', rgb(255, 240, 210))
    win = dict(kind='arch', head='wedge', w=1.9, cols=3, rows=8, m=poly_, trim=RED_BRICK, deep=.4)
    x0, x1, zb, zf, H = -26., 2., -8., 8., 13.
    for turn, a, b, n, z in ((0, x0, x1, 6, zf), (180, -x1, -x0, 6, -zb), (270, zb, zf, 3, -x0), (90, -zf, -zb, 3, x1)):
        with k.at(0, 0, 0, turn):
            storeys(k, a, b, 0, [dict(win, h=H, sill=2.2, top=8.2, band=0.)], n, poly_, z, RED_BRICK, (G, rgb(70, 90, 84)))
            w = (b-a)/n
            for i in range(n+1):
                x = a+w*i
                k.box(x-.5, 0, z, x+.5, H-.8, z+.4, poly_, 'b')
                k.box(x-.6, 1.4, z, x+.6, 1.8, z+.5, SAND, 'b')
                k.box(x-.6, H-1.4, z, x+.6, H-.8, z+.55, SAND, 'b')
            for y in (4.2, 7.4):
                k.box(a, y, z, b, y+.3, z+.05, RED_BRICK, 'b')
    ring = [(x0, zf), (x1, zf), (x1, zb), (x0, zb)]
    cornice(k, ring, H, 1., SAND, brackets=.9)
    k.gable(x0, x1, zb, zf, H+1., 5.2, SLATE, .5, poly_, hip0=5., hip1=5.)
    k.box(x0+7, H+5.4, -1.4, x1-7, H+7.4, 1.4, (P, IRON), 'd')
    k.gable(x0+7, x1-7, -1.4, 1.4, H+7.4, .9, 'soot', .15, (P, IRON))
    door = arch(-12., 0, 3.4, 5.6)
    k.box(-15.4, 0, zf, -8.6, 7.6, zf+1.2, poly_, 'b')
    k.rect(door.lo[0], 0, door.hi[0], 4., zf+1.22, ('planks', rgb(120, 160, 140)))
    k.around(door, .5, zf+1.2, .15, SAND, 0.)
    k.glaze(Hole(np.array([(door.lo[0], 4.), (door.hi[0], 4.)]+[tuple(p) for p in door.p[2:]])), zf+1.22, 0, 5, 1, (G, rgb(70, 90, 84)))
    pediment(k, -15.6, -8.4, 7.6, 2.4, zf+.8, .5, SAND, back=.9)
    # the tower: 48 m, an open belvedere on arches, a tiled hat
    tx, w = 11., 3.6
    with k.at(tx, 0, 0):
        for t in range(4):
            with k.at(0, 0, 0, 90*t):
                hs = [arch(0, 2., 1.6, 4.6)]+[rect(0, y, .7, 2.4) for y in (11., 17., 23., 29.)]
                k.wall(-w, 0, w, 35., w, poly_, hs, .4)
                for h in hs:
                    k.glaze(h, w, .35, 1, 3, (G, rgb(70, 90, 84)))
                    k.around(h, .3, w, .08, RED_BRICK)
                for y in (8.6, 9.6, 33.):
                    k.box(-w, y, w, w, y+.45, w+.18, SAND if y != 9.6 else RED_BRICK, 'b')
                for q in (-1, 1):
                    a, b = sorted((q*w, q*(w-.95)))
                    k.box(a, 0, w, b, 34.6, w+.3, poly_, 'b')
                op = [arch(x, 37.4, 1.5, 4.8) for x in (-2., 0, 2.)]
                k.wall(-w-.2, 36.2, w+.2, 43.6, w+.2, poly_, op, .6, open_=True, back=True)
                for h in op:
                    voussoirs(k, h, w+.2, .3, .08, (SAND, RED_BRICK))
                    k.lathe([(.05, 37.4), (.05, 38.4)], 4, SAND, (h.c[0], 0, w-.1), cap=False)
                k.balustrade((-w, w), (w, w), 36.3, SAND, 1.1, .4, .25)
        ring = [(-w, w), (w, w), (w, -w), (-w, -w)]
        cornice(k, ring, 35., 1.2, SAND, brackets=.7)
        big = [(q*1.06, s*1.06) for q, s in ring]
        cornice(k, big, 43.6, 1.1, SAND, brackets=.7)
        k.slab(ring, 36.25, 'yorkstone')
        k.slab(ring, 43.5, poly_, up=False)
        pyramid(k, -w-.3, w+.3, -w-.3, w+.3, 44.7, 5., 'tiles', .6)
        k.lathe([(.3, 49.2), (.5, 49.6), (.1, 50.), (.05, 52.)], 8, 'gilt', cap=False)
    # the boiler house and its stack, then the beds
    k.box(16., 0, -7., 28., 7., 6., poly_, 'd')
    k.gable(16., 28., -7., 6., 7., 3.4, SLATE, .4, poly_)
    for i in range(3):
        k.glaze(arch(18.2+i*3.8, 1.6, 2., 3.8), 6.02, 0, 3, 4, (G, rgb(70, 90, 84)))
        voussoirs(k, arch(18.2+i*3.8, 1.6, 2., 3.8), 6., .3, .06, (SAND, RED_BRICK))
    for x, z, r in ((-19., 20., 6.5), (-4., 20.5, 6.5), (11., 20., 6.5)):
        n = 40 if fine else 16
        k.lathe([(r+.5, 0), (r+.5, 1.1), (r, 1.1), (r, .1)], n, STONE, (x, 0, z), cap=False)
        k.lathe([(r, .8), (0, .801)], n, 'water', (x, 0, z))
        k.lathe([(.5, 0), (.5, 1.7), (0, 1.75)], 12, (G, GREEN), (x, 0, z))
        k.box(x-r, 1.3, z-.35, x+r, 1.45, z+.35, 'steel')
        for s in (-.35, .35):
            k.rail([(x-r, 1.45, z+s), (x+r, 1.45, z+s)], 1., (G, WHITE), 1.8, 2)

