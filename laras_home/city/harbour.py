"""What stands round the water: cranes, boxes, the lock, the mole and its light, the fish market, sheds, the ferry terminal.

Metres (kit.py), y up from the quay unless said otherwise; z, the front, looks at the water.
"""
import math

import numpy as np

from boats import BLACK, BLUE, BOXES, CREAM, GREEN, GREY, NAVY, OCHRE, ORANGE, RED, TEAL, WHITE, YELLOW, Hull, boxes
from kit import arch, disc, model, rect, rgb

P, G = 'plating', 'gloss'
STONE, SAND = ('limestone', rgb(255, 255, 255)), ('sandstone', rgb(255, 255, 255))
TIDE = 5.9                                                  # how far the water lies below the quay at low tide


# ---------------------------------------------------------------------------------------------------- cranes
def gantry(k, load=True):
    """A container crane, 50 m to the top of its frame. The thing's tint is the port's blue."""
    zf, zb, w, y0, yg = -3., -21., 8.2, 1.6, 31.
    dark, white = (G, BLACK), (P, WHITE)
    for z in (zf, zb):
        for x in (-w, w):
            k.box(x-.75, y0+1., z-.75, x+.75, yg-1.2, z+.75, P, 'ud')
            for i in range(4):                              # bogies
                k.box(x-2.9+i*1.55, .45, z-.45, x-2.9+i*1.55+1.25, 1.25, z+.45, dark, 'd')
                for d in (.3, .95) if k.fine else (.6,):
                    with k.at(x-2.9+i*1.55+d, .32, z-.2):
                        k.box(-.3, -.3, 0, .3, .3, .4, 'steel')
            k.box(x-3., 1.2, z-.6, x+3., 1.75, z+.6, P)
        k.box(-w-1., y0+.2, z-.8, w+1., y0+1.7, z+.8, P)    # sill
        k.box(-w-.6, yg-2.6, z-.8, w+.6, yg-.9, z+.8, P)    # portal beam
        k.box(-w, 13.2, z-.5, w, 14.4, z+.5, P)
    for x in (-w, w):
        k.box(x-.5, 13.2, zb, x+.5, 14.4, zf, P)
        k.bars([(x, 14., zb), (x, 14., zf)], [(x, yg-1.4, (zb+zf)/2), (x, yg-1.4, (zb+zf)/2)], .8, P, .7)
        k.box(x-.5, yg-2.4, zb, x+.5, yg-1.1, zf, P)
    # boom and back reach: twin girders 5 m apart
    for x in (-2.6, 2.6):
        k.box(x-.55, yg-.9, -36., x+.55, yg+1.1, 36., P)
        k.box(x-.75, yg+1.1, -36., x+.75, yg+1.2, 36., (P, GREY))
        k.rail([(x*1.35, yg+1.2, -36.), (x*1.35, yg+1.2, 36.)], 1.05, (G, YELLOW), 2.4, 2)
    n = 13 if k.fine else 5
    z = np.linspace(-35., 35.5, n)
    k.boxes(np.stack([np.full(n, -2.6), np.full(n, yg+.1), z-.25, np.full(n, 2.6), np.full(n, yg+.8), z+.25], 1), P)
    # the frame above and its stays
    top = 50.
    for x in (-1., 1.):
        k.bars([(x*2.6, yg+1., zf+.5), (x*2.6, yg+1., zb+6.)], [(x*1., top, zf-2.), (x*1., top, zf-2.)], .85, P)
        k.bars([(x*2.6, yg+1., zb)], [(x*1., top-1., zf-2.)], .45, P)
        k.bars([(x*1., top, zf-2.)]*3, [(x*2.6, yg+1.1, 17.), (x*2.6, yg+1.1, 34.), (x*2.6, yg+1.1, -34.)], .28, P)
        k.bars([(x*2.0, 39.5, zf-.4)], [(x*2.3, 39.5, zb+4.)], .4, P)
    k.box(-1.6, top-.4, zf-2.6, 1.6, top+.5, zf-1.4, P)
    k.box(-2.2, 39.2, zf-.9, 2.2, 39.9, zf-.1, P)
    k.lathe([(.25, top+.5), (.25, top+1.2), (0, top+1.3)], 7, ('lamp', rgb(255, 40, 24)), (0, 0, zf-2.))
    # machine house, cab on the trolley, spreader and its box
    k.box(-3.4, yg+1.2, -33., 3.4, yg+5.4, -23.5, ('corrugated', rgb(214, 214, 206)), 'd')
    k.gable(-3.6, 3.6, -33.2, -23.3, yg+5.4, .8, ('corrugated', GREY), .1, ('corrugated', rgb(214, 214, 206)))
    with k.at(0, 0, -23.5):
        k.letters('KP 2', 0, yg+2.4, .02, 1.5, (G, NAVY), deep=.03)
    zt = 15.
    k.box(-3.3, yg-1.7, zt-2.6, 3.3, yg-1.1, zt+2.6, dark)
    k.box(3.4, yg-4.6, zt-1.4, 5.8, yg-1.6, zt+1.3, white)
    k.poly([(3.6, yg-4.4, zt+1.32), (5.6, yg-4.4, zt+1.32), (5.6, yg-2.2, zt+1.32), (3.6, yg-2.2, zt+1.32)], 'glass', uv=[(-7, 0)]*4)
    k.poly([(3.6, yg-4.62, zt-1.), (5.6, yg-4.62, zt-1.), (5.6, yg-4.62, zt+1.2), (3.6, yg-4.62, zt+1.2)], 'glass', uv=[(-7, 0)]*4)
    if load:
        yb = 19.4
        k.box(-3.1, yb+2.75, zt-1.2, 3.1, yb+3.2, zt+1.2, (G, YELLOW))
        k.box(-1.2, yb+3.2, zt-.9, 1.2, yb+4., zt+.9, (G, YELLOW))
        k.box(-3.03, yb, zt-1.22, 3.03, yb+2.59, zt+1.22, ('corrugated', BOXES[1]))
        a = [(x, yb+3.9, zt+d) for x in (-1., 1.) for d in (-.8, .8)]
        k.bars(a, [(x*1.2, yg-1.2, z) for x, _, z in a], .06, 'steel')
    if k.fine:                                              # stairs up the back leg, cable reel, lights
        for i in range(9):
            y = 2.4+i*3.
            s = 1 if i % 2 else -1
            k.bars([(w+1.3, y, zb-1.2*s)], [(w+1.3, y+3., zb+1.2*s)], .7, 'steel', .12, up=(1, 0, 0))
            k.box(w+.8, y+2.95, zb+1.2*s-.5, w+1.8, y+3.05, zb+1.2*s+.5, 'steel')
            k.rail([(w+1.75, y, zb-1.2*s), (w+1.75, y+3., zb+1.2*s)], .95, (G, YELLOW), 3., 1)
        with k.at(-w+2.2, 4.6, zf, tilt=90):
            k.lathe([(1.7, -.35), (1.7, -.25), (.5, -.2), (.5, .2), (1.7, .25), (1.7, .35), (0, .36)], 18, (G, OCHRE))
        for x in (-w, w):
            for y in (13., yg-3.):
                k.box(x-.35, y-.35, zf+.8, x+.35, y, zf+1.1, (G, WHITE))
                k.poly([(x-.3, y-.36, zf+.85), (x+.3, y-.36, zf+.85), (x+.3, y-.36, zf+1.1), (x-.3, y-.36, zf+1.1)], 'lamp', n=(0, -1, 0))


def luffing(k, slew=30., reach=24.):
    """A dockside crane on a four-legged portal, jib up."""
    m = P
    for x in (-3.2, 3.2):
        for z in (-3.2, 3.2):
            k.bars([(x, 0, z)], [(x*.62, 8.2, z*.62)], .62, m)
            k.box(x-.9, 0, z-.35, x+.9, .7, z+.35, (G, BLACK))
    for y, q in ((3.2, .85), (8., .64)):
        for s in (-1, 1):
            k.box(-3.2*q, y-.3, s*3.2*q-.25, 3.2*q, y+.3, s*3.2*q+.25, m)
            k.box(s*3.2*q-.25, y-.3, -3.2*q, s*3.2*q+.25, y+.3, 3.2*q, m)
    n = 18 if k.fine else 8
    k.lathe([(2.1, 8.2), (2.1, 8.8), (1.5, 8.9), (1.4, 11.)], n, (G, GREY))
    with k.at(0, 11., 0, slew):
        k.box(-1.9, 0, -4.6, 1.9, 3.4, 2., ('corrugated', rgb(186, 190, 184)), 'd')
        k.box(-1.9, .2, -6., 1.9, 2.4, -4.6, (P, rgb(70, 74, 76)))
        k.gable(-2.05, 2.05, -4.7, 2.1, 3.4, .7, ('corrugated', GREY), .1, ('corrugated', rgb(186, 190, 184)))
        k.box(-1.95, .4, 2., -.35, 3., 3.5, (G, WHITE))
        k.poly([(-1.85, .7, 3.52), (-.45, .7, 3.52), (-.45, 2.7, 3.52), (-1.85, 2.7, 3.52)], 'glass', uv=[(-7, 0)]*4)
        k.poly([(-1.97, .9, 2.2), (-1.97, .9, 3.4), (-1.97, 2.7, 3.4), (-1.97, 2.7, 2.2)], 'glass', uv=[(-7, 0)]*4)
        tip = np.array([0, 18., reach])
        c = 10 if k.fine else 5
        for s in (-1, 1):                                   # the jib: two lattice sides that run together
            a = np.array([.4+s*.9, 1.2, 2.2])
            k.lattice(a, tip+(s*.25, 0, 0), a+(0, 1.6, -.6), tip+(s*.25, .5, -.3), c, .2, m)
        for i in range(1, c):
            f = i/c
            a, b = np.array([-.5, 1.2, 2.2]), np.array([1.3, 1.2, 2.2])
            k.bars([a+(tip-a)*f], [b+(tip-b)*f], .12, m)
        k.bars([(-1.5, 3.4, -.5), (1.5, 3.4, -.5), (-1.5, 3.4, -4.), (1.5, 3.4, -4.)], [(-.3, 9.4, -1.6), (.3, 9.4, -1.6), (-.3, 9.4, -1.6), (.3, 9.4, -1.6)], .3, m)
        k.box(-.6, 9.1, -2., .6, 9.8, -1.2, m)
        k.bars([(-.3, 9.6, -1.6), (.3, 9.6, -1.6)], [tip+(-.2, .3, 0), tip+(.2, .3, 0)], .07, 'steel')
        y = -7.6
        k.bars([tip], [(0, y+1., reach)], .06, 'steel')
        k.box(-.3, y, reach-.3, .3, y+1., reach+.3, (G, YELLOW))
        with k.at(0, y-.35, reach):
            k.tube([(0, .4, 0), (.22, .1, 0), (0, -.2, 0), (-.2, 0, 0)], .07, 'steel', 6 if k.fine else 3)
        k.lathe([(.14, 18.4), (.14, 18.7), (0, 18.8)], 6, ('lamp', rgb(255, 40, 24)), (0, 0, reach))


def straddle(k):
    """A straddle carrier with a box between its legs."""
    m = (G, YELLOW)
    for x in (-3.8, 3.8):
        for z in (-1.9, 1.9):
            k.box(x-.35, 1.2, z-.3, x+.35, 9.6, z+.3, m)
    for z in (-1.9, 1.9):
        k.box(-4.6, .9, z-.4, 4.6, 1.7, z+.4, m)
        k.box(-4.2, 9., z-.4, 4.2, 9.9, z+.4, m)
        for x in (-3.6, -1.3, 1.3, 3.6):
            with k.at(x, .65, z, tilt=90):
                k.lathe([(.65, -.25), (.65, .25), (.3, .26), (0, .27)], 14 if k.fine else 7, 'rubber')
                k.lathe([(0.01, -.26), (.65, -.25)], 14 if k.fine else 7, 'rubber', cap=False)
    k.box(-4., 9.9, -2.3, 1.6, 11., 2.3, (G, rgb(60, 62, 64)))
    k.box(2.2, 9.9, -.9, 4.3, 12., 1.1, (G, WHITE))
    k.poly([(4.32, 10.2, .95), (4.32, 10.2, -.75), (4.32, 11.8, -.75), (4.32, 11.8, .95)], 'glass', uv=[(-7, 0)]*4)
    k.box(-3.03, 3.4, -1.22, 3.03, 5.99, 1.22, ('corrugated', BOXES[7]))
    k.box(-3.1, 6., -1.2, 3.1, 6.4, 1.2, (G, BLACK))


def stack(k, which=1, nx=4, nz=6, most=4):
    """One block of a container yard; aisles are left between blocks. Origin in its middle."""
    r = np.random.default_rng(which)
    high = np.clip(np.round(most-.4-np.abs(np.arange(nz)-nz/2+.5)*.15+r.normal(0, .8, (nx//2, nz))), 0, most).astype(int)
    high = np.repeat(high, 2, 0)
    boxes(k, nx, nz, high, which, -(nx*6.15)/2, 0, -(nz*2.53)/2, .6)


# ---------------------------------------------------------------------------------------------------- the lock
def gates(k, wide=30., low=-9.):
    """A pair of mitre gates across a lock. x across, y from the quay; they point to +z, the sea."""
    a = math.radians(18)
    leaf = wide/2/math.cos(a)
    top = .4
    for s in (-1, 1):
        with k.at(s*wide/2, 0, 0, (18 if s < 0 else 180-18)):
            k.box(0, low, -.55, leaf, top, .55, 'planks', 'd')
            for y in np.arange(-TIDE-.5, .3, 1.25):
                k.box(0, y, .55, leaf, y+.32, .95, 'rust')
                k.box(0, y, -.95, leaf, y+.32, -.55, 'rust')
            for x in np.linspace(.3, leaf-.3, 7 if k.fine else 3):
                for z in (.95, -1.15):
                    k.box(x-.16, low, z, x+.16, top, z+.2, 'rust')
            k.box(-.1, top, -.95, leaf, top+.12, .95, 'steel')
            for z in (-.85, .85):
                k.rail([(.2, top+.12, z), (leaf-.1, top+.12, z)], 1.05, (G, WHITE), 2.2, 2)
            k.box(leaf-.35, low, -.7, leaf+.05, top+.1, .7, ('planks', WHITE))
    for s in (-1, 1):                                       # rams, and the hollow quoins of granite
        k.box(s*(wide/2+.1)-.9, -TIDE-1, -1.6, s*(wide/2+.1)+.9, .25, 1.6, 'granite')
        k.bars([(s*(wide/2+7.), .5, 5.)], [(s*(wide/2-4.6), .5, 1.6)], .42, 'steel')
        k.box(s*(wide/2+6.5)-1.6, 0, 3.6, s*(wide/2+6.5)+1.6, 1., 6.4, (P, GREEN), bevel=.08)


def lockhouse(k, lit=True):
    """The lock keeper's: eight sides of brick under a slate hat, windows every way, the tide board."""
    n = 8
    a = np.arange(n)*2*math.pi/n+math.pi/8
    r = 3.
    ring = np.stack([r*np.cos(a), r*np.sin(a)], 1)
    k.sweep(ring, [(.14, 0), (.14, .5), (0, .56), (0, 3.1)], 'brick_red')
    k.sweep(ring, [(0, 3.1), (.12, 3.16), (.12, 3.4), (.35, 3.5), (.35, 3.62)], (G, WHITE))
    for i in range(n):
        m = 2*math.pi*i/n
        with k.at(r*math.cos(math.pi/8)*math.sin(m), 0, r*math.cos(math.pi/8)*math.cos(m), math.degrees(m)):
            if i == 0:
                k.box(-.5, 0, -.1, .5, 2.2, .06, (G, GREEN), 'b')
            else:
                k.around(rect(0, 1., 1.3, 1.7), .1, 0, .05, STONE)
                k.glaze(rect(0, 1., 1.3, 1.7), .02, 0, 3, 3)
    k.lathe([(3.4, 3.62), (.55, 5.9)], 8, 'slate', a0=math.pi/8, cap=False)
    k.lathe([(.55, 5.9), (.55, 6.7), (.8, 6.75), (0, 7.6)], 8, (G, WHITE), a0=math.pi/8)
    k.tube([(0, 7.5, 0), (0, 9.6, 0)], .04, 'steel', 5)
    with k.at(4.6, 0, 1.):                                  # signal mast with red and green
        k.tube([(0, 0, 0), (0, 8.5, 0)], [.12, .07], (G, WHITE), 8 if k.fine else 4)
        for i, c in enumerate((rgb(255, 40, 24), rgb(255, 40, 24), rgb(40, 255, 110))):
            k.box(-.3, 7.4-i*.8, .1, .3, 8.-i*.8, .3, (G, BLACK))
            k.ngon(disc(0, 7.7-i*.8, .2, 10), .32, ('lamp', c) if lit else (G, rgb(26, 24, 24)))


def capstan(k):
    k.lathe([(.5, 0), (.5, .12), (.3, .2), (.24, .7), (.36, .95), (.4, 1.), (.4, 1.12), (0, 1.16)], 16 if k.fine else 7, (G, GREEN))
    k.lathe([(.7, 0), (.7, .05), (0, .051)], 16 if k.fine else 7, 'steel')


# ---------------------------------------------------------------------------------------------------- the lifeboat, the mole, the light
def lifeboat_house(k, drop=TIDE, run=34.):
    """Weatherboards on a stone foot, big doors to the sea, a slip on piles down into the water."""
    import boats
    w, l, h = 9.4, 18., 5.6
    red, white = (G, RED), (G, WHITE)
    trim, iron = ('wood', CREAM), ('metal', rgb(72, 86, 91))
    boards = ('boards', rgb(80, 120, 150))
    door = arch(0, 0, 5.6, 5.2, .9)
    k.box(-4.8, -2., -18.1, 4.8, .08, .1, 'rustic', 'du')
    k.wall(-w/2, 0, w/2, h, 0, boards, [door], .3, open_=True, back=True)
    k.around(door, .22, 0, .08, white, 0.)
    k.box(-4.65, 0, -17.98, 4.65, .1, 0, 'planks', 'd')
    with k.at(0, 1.04, -8.7, -90, scale=.89):
        boats.lifeboat(k)
    for z in (-12., -9., -6.):
        k.box(-1.85, .16, z-.15, 1.85, .35, z+.15, 'steel')
        for s in (-1, 1):
            k.bars([(1.7*s, .29, z)], [(1.22*s, 1.22, z)], .20, 'planks', caps=True)
    for s in (-1, 1):
        k.box(s*1.64-.07, .1, -17., s*1.64+.07, .18, .06, 'steel')
        with k.at(s*w/2, 0, -l/2, 90*s):
            hs = [rect(-6.4+i*3.2, 1.5, 1.2, 1.9) for i in range(5)]
            k.wall(-l/2, 0, l/2, h, 0, boards, hs, .2, back=True)
            k.box(-9., -.05, -.22, 9., .62, .12, 'rustic')
            k.box(-9., .62, -.15, 9., .72, .16, 'sandstone')
            k.box(-9.1, 4.88, -.04, 9.1, 5.08, .53, trim)
            k.tube([(-9.43, 5.04, .54), (9.43, 5.04, .54)], .102, iron, 10)
            for x in (-8.85, 8.85):
                k.tube([(x, 5., .54), (x, 4.68, .18), (x, .32, .18), (x, .18, .35)], .077, iron, 8)
            for x in (-8.05, -4.8, -1.6, 1.6, 4.8, 8.05):
                k.box(x-.092, .72, -.29, x+.092, 4.92, .073, trim)
                k.bars([(x, 4.4, .04)], [(x, 4.91, .46)], .12, trim)
                k.bars([(x, 5.45, -.15)], [(x, 8.8, -4.7)], .18, 'planks')
                k.box(x-.083, 5.1, -4.71, x+.083, 5.29, 0, 'planks')
            for o in hs:
                k.around(o, .12, 0, .05, white)
                x = o.c[0]
                k.box(x-.81, 1.31, -.08, x+.81, 1.43, .17, trim)
                k.box(x-.83, 3.51, -.06, x+.83, 3.62, .16, trim)
                if k.fine:                                   # top lights open to the boat shed
                    k.box(x-.03, 1.49, -.12, x+.03, 3.42, -.04, white)
                    for y in (2.1, 2.77):
                        k.box(x-.61, y, -.13, x+.61, y+.064, -.05, white)
                    k.ngon(rect(x, 1.5, 1.2, .61), -.14, ('port', rgb(100, 88, 59)))
                    if s < 0 or abs(x) > 6:
                        k.box(x-.61, 2.1, -.25, x+.61, 3.41, -.19, ('boards', rgb(89, 112, 125)))
                        for y in np.arange(2.16, 3.4, .14):
                            k.box(x-.59, y, -.19, x+.59, y+.035, -.14, iron)
                else:
                    k.ngon(o, .025, (G, NAVY))
        with k.at(s*2.87, 0, .12, -s*16, scale=(s, 1, 1)):
            k.box(0, .15, 0, 2.79, 4.5, .12, ('boards', RED))
            for x in (0., 1.34, 2.69):
                k.box(x, .15, -.04, x+.1, 4.5, .17, red)
            for y in (.36, 2.18, 4.2):
                k.box(0, y, -.07, 2.79, y+.15, .19, red)
                k.box(-.10, y+.02, .18, .83, y+.12, .22, iron)
            k.bars([(.08, .46, .16), (2.72, 2.21, .16)], [(2.72, 2.21, .16), (.08, 4.3, .16)], .13, red)
    with k.at(0, 0, -l, 180):
        k.wall(-w/2, 0, w/2, h, 0, boards, [], .2, back=True)
        k.box(-4.77, -.04, -.3, 4.77, .68, .12, 'rustic')
        k.box(-.98, 0, .08, .98, 2.81, .2, trim)
        k.box(-.82, .07, .19, .82, 2.66, .24, ('boards', RED))
        for x in (-2.9, 2.9):
            k.glaze(rect(x, 1.52, 1.3, 1.86), .12, .08, 2, 3)
    with k.at(0, 0, -l/2, 90):
        k.gable(-l/2, l/2, -w/2, w/2, h, 3.4, 'slate', .5, ('boards', rgb(70, 104, 140)))
        k.tube([(-9.5, 9., 0), (9.5, 9., 0)], .13, iron, 10)
        for s in (-1, 1):
            k.poly([(-9.48, 8.84, 0), (9.48, 8.84, 0), (9.48, 5.08, s*5.2), (-9.48, 5.08, s*5.2)][::s], 'planks')
            k.poly([(s*8.94, h-.1, -4.7), (s*8.94, h-.1, 4.7), (s*8.94, 8.96, 0)][::s], boards)
            for z in (-1, 1):
                k.bars([(s*(l/2+.52), h-.35, z*(w/2+.5))], [(s*(l/2+.52), h+3.4, 0)], .1, white, .32, up=(1, 0, 0))
    k.box(-3., 5.73, -.03, 3., 6.96, .14, (G, NAVY))
    k.letters('LIFEBOAT', 0, 5.95, .15, .8, white, deep=.05)
    with k.at(0, 9., -9.):
        k.box(-.94, -.85, -.94, .94, .22, .94, boards)
        k.box(-1., .15, -1., 1., .33, 1., trim)
        k.box(-1.1, 1.84, -1.1, 1.1, 2.04, 1.1, trim)
        for turn in range(0, 360, 90):
            with k.at(turn=turn):
                k.box(.72, .29, .72, .94, 1.9, .94, trim)
                for y in (1.44, 1.62, 1.8):
                    with k.at(0, y, .83, tilt=32):
                        k.box(-.78, -.04, -.17, .78, .04, .17, white)
        k.lathe([(.47, .69), (.47, .76), (.35, .84), (.27, 1.23), (.2, 1.31), (.06, 1.34), (.06, 1.9)], 20 if k.fine else 8, 'gilt')
        k.lathe([(.055, .48), (.111, .56), (.045, .72)], 10, iron)
        k.lathe([(1.69, 2.), (1.69, 2.13), (.1, 3.24)], 4, 'slate', a0=math.pi/4)
        k.lathe([(.14, 3.15), (.18, 3.32), (.05, 3.49), (.035, 4.06)], 8, 'gilt')

    def y(z):                                               # the slip
        return -(drop+.4)*z/run
    for x in (-1.9, 1.9):
        k.bars([(x, .05, 0)], [(x, y(run+3), run+3)], .4, 'planks', .4)
    k.bars([(0, .12, 0)], [(0, y(run+3)+.1, run+3)], .24, 'steel', .2)
    n = 34 if k.fine else 9
    for i in range(n):
        z = (i+.5)*(run+2)/n
        k.box(-2.9, y(z)-.02, z-.16, 2.9, y(z)+.12, z+.16, 'planks')
    for z in np.arange(3., run, 6.):
        for x in (-2.6, 2.6):
            k.tube([(x*1.15, -drop-2.5, z), (x, y(z)-.1, z)], .2, 'rust', 7 if k.fine else 4)
        k.bars([(-2.9, -drop+.8, z), (2.9, -drop+.8, z)], [(2.6, y(z)-.3, z), (-2.6, y(z)-.3, z)], .12, 'rust')
    for x in (-2.9, 2.9):
        k.rail([(x, y(0)+.1, 1.), (x, y(run*.8)+.1, run*.8)], 1.05, 'steel', 3., 2)


def mole(k, path, drop=TIDE, width=8.):
    """Masonry from the shore to the light: a road along the harbour side, a wall with a walk on it against the sea.

    path: (x, z) in metres along its middle, the sea to the right of the way. Ends in a round head."""
    p = np.asarray(path, float)
    low = -drop-3.
    w = width/2
    k.sweep(p, [(w+1.2, low), (w+.15, -.4), (w+.15, 0.)], 'rustic', closed=False, side=-1, caps=False)
    k.sweep(p, [(w+.15, 0), (w-.5, 0)], 'granite', closed=False, side=-1, caps=False)
    k.sweep(p, [(w-.5, 0), (-w+1.9, 0)], 'setts', closed=False, side=-1, caps=False)
    # the sea wall: a step up to a walk, a parapet, then the batter with its boulders
    k.sweep(p, [(w-2.6, 0), (w-2.6, 1.7)][::-1], 'rustic', closed=False, side=1, caps=False)
    k.sweep(p, [(w-2.6, 1.7), (w-.6, 1.7)][::-1], 'yorkstone', closed=False, side=1, caps=False)
    k.sweep(p, [(w-.6, 1.65), (w-.6, 2.95)][::-1], 'rustic', closed=False, side=1, caps=False)
    k.sweep(p, [(w-.7, 2.8), (w-.7, 3.), (w+.25, 3.), (w+.25, 2.8)][::-1], 'granite', closed=False, side=1, caps=False)
    k.sweep(p, [(w+2.6, low), (w+.12, 2.95)], 'rustic', closed=False, side=1, caps=False)
    d = np.diff(p, axis=0)
    s = np.r_[0, np.cumsum(np.linalg.norm(d, axis=1))]

    def on(t):
        i = min(np.searchsorted(s, t, 'right')-1, len(d)-1)
        e = d[i]/np.linalg.norm(d[i])
        return p[i]+e*(t-s[i]), e, np.array([-e[1], e[0]])
    r = np.random.default_rng(11)
    for i in range(int(s[-1]/(.42 if k.fine else 2.2))):    # boulders on the sea side, heaped against the wall
        q, e, n = on(r.uniform(0, s[-1]))
        f = r.random()**.8
        a = r.uniform(.7, 1.5)*(1 if k.fine else 1.9)
        c = q+n*(w+1.4+6.6*f)
        with k.at(c[0], -drop+2.3*(1-f)**1.4-.9*f-.3, c[1], r.uniform(0, 180), r.uniform(-28, 28), r.uniform(-28, 28)):
            k.box(-a, -a*.6, -a*.75, a, a*.6, a*.75, 'granite', bevel=a*.28)
    for t in np.arange(8., s[-1]-4, 16.):                   # rings, ladders, bollards on the harbour side
        q, e, n = on(t)
        c = q-n*(w-.8)
        k.lathe([(.32, 0), (.24, .1), (.2, .4), (.32, .55), (.3, .66), (0, .72)], 12 if k.fine else 6, 'rust', (c[0], 0, c[1]))
        if k.fine:
            q, e, n = on(min(t+7, s[-1]))
            c = q-n*(w+.25)
            for x in (-.22, .22):
                a = c+e*x
                k.line([(a[0]-n[0]*.9, -drop-1, a[1]-n[1]*.9), (a[0], .2, a[1])], .06, 'rust')
            for j in range(16):
                f = j/16
                a, b = c-e*.22-n*.9*(1-f), c+e*.22-n*.9*(1-f)
                y = -drop-1+(drop+1.2)*f
                k.line([(a[0], y, a[1]), (b[0], y, b[1])], .04, 'rust')
    c, e = p[-1], d[-1]/np.linalg.norm(d[-1])               # the wall's end, and the round head
    k.poly([(c[0]-e[1]*o, y, c[1]+e[0]*o) for o, y in ((w-2.6, 0), (w-2.6, 1.7), (w-.6, 1.7), (w-.6, 2.95), (w+.12, 2.95), (w+.72, 0))], 'rustic')
    n = 22 if k.fine else 10
    with k.at(c[0]+e[0]*3., 0, c[1]+e[1]*3.):
        k.lathe([(9.6, low), (8.2, 0), (8.2, .5), (7.6, .5), (7.6, .02)], n, 'rustic', cap=False)
        k.lathe([(7.6, .02), (0, .03)], n, 'setts')


def lighthouse(k):
    """Twenty-six metres: white with a red waist, a gallery, a lantern that throws its light at dusk."""
    n = 32 if k.fine else 12

    def r(y):
        return 3.1-1.35*(y/20.)**.75
    k.lathe([(4.6, 0), (4.6, .5), (4.2, .5), (4.2, 1.1), (3.6, 1.15)], n, 'granite', cap=False)
    y = np.linspace(1.1, 8., 5)
    white, red = (P, WHITE), (P, rgb(170, 34, 28))
    k.lathe([(r(v), v) for v in y], n, white, cap=False)
    k.lathe([(r(v), v) for v in np.linspace(8., 13.5, 4)], n, red, cap=False)
    k.lathe([(r(v), v) for v in np.linspace(13.5, 19.6, 4)], n, white, cap=False)
    k.lathe([(1.75, 19.6), (2.0, 19.9), (2.7, 20.6), (2.7, 20.85), (0, 20.86)], n, white)
    k.rail([(2.55*math.cos(a), 20.86, 2.55*math.sin(a)) for a in np.linspace(0, 2*math.pi, 16)[:-1]], 1.05, (G, BLACK), 1., 3, closed=True)
    k.lathe([(1.5, 20.86), (1.5, 21.7)], n, red, cap=False)
    a = np.linspace(0, 2*math.pi, 13)
    q = [[(1.42*math.cos(a[i]), 21.7, -1.42*math.sin(a[i])), (1.42*math.cos(a[i+1]), 21.7, -1.42*math.sin(a[i+1])),
          (1.42*math.cos(a[i+1]), 23.7, -1.42*math.sin(a[i+1])), (1.42*math.cos(a[i]), 23.7, -1.42*math.sin(a[i]))] for i in range(12)]
    k.quads(q, 'glass', uv=np.tile((-7., 0), (48, 1)))
    k.line([(1.45*math.cos(v), 22.7, 1.45*math.sin(v)) for v in a], .05, (G, BLACK))
    k.bars([(1.45*math.cos(v), 21.7, 1.45*math.sin(v)) for v in a[:-1]], [(1.45*math.cos(v), 23.7, 1.45*math.sin(v)) for v in a[:-1]], .07, (G, BLACK))
    k.lathe([(1.7, 23.65), (1.75, 23.85), (1.3, 24.5), (.5, 25.1), (.28, 25.2), (.34, 25.5), (.1, 25.8), (.05, 27.)], n, (P, rgb(60, 64, 62)))
    k.lathe([(.55, 21.9), (.75, 22.7), (.55, 23.5), (0, 23.51)], 12, ('lamp', rgb(255, 246, 214)))
    for i, v in enumerate((3.6, 8.6, 12.4, 17.)):           # windows that climb with the stair
        with k.at(0, 0, 0, i*110):
            k.around(rect(0, v, .55, .95), .1, r(v)-.12, .16, STONE)
            k.glaze(rect(0, v, .55, .95), r(v)-.04, 0, 1, 2, rim=0)
    with k.at(0, 0, 0, 180):
        k.box(-1., 0, 3.2, 1., 3., 4.5, white)
        k.gable(-1.1, 1.1, 3.1, 4.7, 3., .5, 'slate', .1, white)
        k.box(-.5, .1, 4.5, .5, 2.2, 4.56, (G, GREEN))
    with k.at(6.2, .02, -3.):                               # fog horn on a frame
        k.mast(1., .7, 2.2, 2, .08, (G, RED))
        k.lathe([(.18, 2.3), (.2, 2.8), (.6, 3.5)], 12, (G, RED), cap=False)


# ---------------------------------------------------------------------------------------------------- the fish trade
def fish_market(k):
    """The fish market of 1934: a long arcaded shed in cream tile and brick, north lights, a clock over the middle bay. 60 x 19 m."""
    L, W, H = 60., 19., 6.2
    n = 10
    b = L/n
    tile, white = ('faience', rgb(240, 232, 206)), (G, WHITE)
    for side in (0, 180):
        with k.at(0, 0, 0, side):
            z = W/2
            hs = [arch(-L/2+b*(i+.5), .0 if (i not in (0, n-1)) else 1.1, b-1.7, 4.7-(1.1 if i in (0, n-1) else 0), 1.1) for i in range(n)]
            k.wall(-L/2, 0, L/2, H, z, tile, hs, .5, open_=True)
            for i, o in enumerate(hs):
                k.around(o, .2, z, .08, (G, TEAL), 0.)
                k.plate(rect(-L/2+b*i+.02, 0, .8, .9), [], z, z+.12, 'brick_blue', edge=True)
                if i in (0, n-1):
                    k.glaze(o, z, .3, 4, 4, white)
                elif side == 0:                             # canvas halfway down
                    k.box(o.lo[0], 3.4, z-.6, o.hi[0], 4.7, z-.55, ('cloth', rgb(60, 110, 104)))
                    k.box(o.lo[0], 3.3, z-.66, o.hi[0], 3.42, z-.5, 'steel')
                else:
                    k.box(o.lo[0]+.1, 0, z-.6, o.hi[0]-.1, 3.5, z-.5, ('corrugated', TEAL))
            k.sweep([(-L/2, z), (L/2, z)], [(0, H), (.25, H+.1), (.25, H+.35), (0, H+.4), (0, H+1.1), (.1, H+1.12), (.1, H+1.25), (-.3, H+1.25)], tile, closed=False)
            k.box(-L/2, 5.25, z, L/2, 5.45, z+.05, (G, TEAL), 'b')
        with k.at(L/2*(1 if side == 0 else -1), 0, 0, 90+side):
            o = arch(0, 0, 5., 4.8, 1.3)
            k.wall(-W/2, 0, W/2, H+1.25, 0, 'brick_red', [o, rect(-6.4, 1.2, 2.2, 2.6), rect(6.4, 1.2, 2.2, 2.6)], .5, open_=True)
            k.around(o, .4, 0, .1, tile, 0.)
            for x in (-6.4, 6.4):
                k.around(rect(x, 1.2, 2.2, 2.6), .18, 0, .06, tile)
                k.glaze(rect(x, 1.2, 2.2, 2.6), 0, .3, 3, 4)
            k.letters('FISH MARKET', 0, 5.5, .0, .95, (G, TEAL), deep=.08)
    k.box(-L/2, 0, -W/2, L/2, .12, W/2, 'concrete', 'd')
    m = 8                                                   # north lights: a saw of slate and glass
    for i in range(m):
        x0, x1 = -L/2+.3+(L-.6)*i/m, -L/2+.3+(L-.6)*(i+1)/m
        xc = x0+(x1-x0)*.28
        y0, y1 = H+.5, H+3.4
        z0 = W/2-.4
        k.poly([(xc, y1, z0), (x1, y0, z0), (x1, y0, -z0), (xc, y1, -z0)], 'slate')
        k.poly([(xc, y1-.12, -z0), (x1, y0-.12, -z0), (x1, y0-.12, z0), (xc, y1-.12, z0)], white, .7)
        k.poly([(x0, y0, -z0), (x0, y0, z0), (xc, y1, z0), (xc, y1, -z0)], 'soot')
        k.poly([(x0+.05, y0, z0), (x0+.05, y0, -z0), (xc+.05, y1, -z0), (xc+.05, y1, z0)], 'soot', uv=[(1, 0)]*4)
        zz = np.linspace(-z0, z0, 9 if k.fine else 2)
        k.bars(np.stack([np.full(len(zz), x0-.03), np.full(len(zz), y0), zz], 1), np.stack([np.full(len(zz), xc-.03), np.full(len(zz), y1), zz], 1), .08, white)
        for s in (-1, 1):
            q = [(x0, y0, s*z0), (x1, y0, s*z0), (xc, y1, s*z0)]
            k.poly(q if s > 0 else q[::-1], tile)
        for z in (-W/4, W/4):                               # columns inside
            k.tube([(x0, .1, z), (x0, y0, z)], .16, (G, TEAL), 10 if k.fine else 4)
            k.box(x0-.1, y0-.5, z-.1, x1+.1, y0-.2, z+.1, (G, TEAL)) if i < m-1 else None
    with k.at(0, H+1.2, W/2-.6):                            # the clock
        k.box(-3.2, 0, -.6, 3.2, 1.4, .7, tile, 'd')
        k.box(-1.5, 1.4, -1.2, 1.5, 5.6, .7, tile, 'd')
        k.sweep([(-1.5, .7), (1.5, .7), (1.5, -1.2), (-1.5, -1.2)], [(0, 5.4), (.25, 5.5), (.25, 5.8), (-.2, 6.), (-.5, 6.6), (-1.35, 7.2)], 'copper')
        k.tube([(0, 7., -.25), (0, 9.6, -.25)], .05, 'steel', 5)
        k.box(-.9, 8.6, -.28, .9, 8.66, -.22, 'gilt')
        for z, t in ((.7, 0), (-1.2, 180)):
            with k.at(0, 0, 0 if t == 0 else -.5, t):
                clock(k, 0, 3.6, .7, 1.05)
    r = np.random.default_rng(7)
    for i in range(70 if k.fine else 12):                   # boxes, ice, barrows
        x, z = r.uniform(-L/2+3, L/2-3), (r.integers(-3, 4))*1.9+r.uniform(-.1, .1)
        for j in range(r.integers(1, 5)):
            c = (BLUE, ORANGE, YELLOW, WHITE, TEAL)[r.integers(5)]
            k.box(x-.4, .12+j*.24, z-.28, x+.4, .34+j*.24, z+.28, (G, c), 'd')


def clock(k, x, y, z, r, face=rgb(255, 246, 222)):
    """A dial that lights up."""
    n = 28 if k.fine else 12
    k.around(disc(x, y, r, n), r*.12, z, .08, (G, BLACK))
    k.ngon(disc(x, y, r, n), z+.02, ('lamp', face))
    if k.fine:
        for i in range(12):
            a = i*math.pi/6
            s, c = math.sin(a), math.cos(a)
            k.bars([(x+s*r*.76, y+c*r*.76, z+.04)], [(x+s*r*.92, y+c*r*.92, z+.04)], r*.07, (G, BLACK), .02, up=(0, 0, 1))
    for a, l, w in ((-.95, .55, .10), (.6, .82, .07)):
        k.bars([(x, y, z+.06)], [(x+math.sin(a)*r*l, y+math.cos(a)*r*l, z+.06)], r*w, (G, BLACK), .03, up=(0, 0, 1))


def net_loft(k, kind=0):
    """Tall black sheds where the nets hang: built upwards because the ground rent went by the foot."""
    w, d, h = ((2.7, 3., 8.4), (3.1, 2.7, 9.8), (2.5, 3.2, 7.4))[kind]
    m = ('boards', (rgb(44, 42, 40), rgb(38, 40, 44), rgb(52, 44, 36))[kind])
    white = (G, (WHITE, rgb(150, 40, 34), CREAM)[kind])
    k.box(-w/2-.05, 0, -d/2-.05, w/2+.05, .35, d/2+.05, 'brick_red', 'd')
    k.box(-w/2, .35, -d/2, w/2, h, d/2, m, 'du')
    with k.at(0, 0, 0, 90):
        k.gable(-d/2, d/2, -w/2, w/2, h, w*.62, 'tiles', .16, m)
    for i, y in enumerate((.35, h*.36, h*.68)):             # a door on every floor
        k.box(-.5, y, d/2, .5, y+1.9, d/2+.06, white if i == 0 else m, 'b')
        for a, b, c, e in ((-.56, y, -.5, y+1.96), (.5, y, .56, y+1.96), (-.56, y+1.9, .56, y+1.96)):
            k.box(a, b, d/2, c, e, d/2+.09, white, 'b')
    k.bars([(0, h+w*.4, d/2)], [(0, h+w*.4, d/2+1.1)], .14, 'planks')
    k.bars([(0, h+w*.4, d/2+1.)], [(0, h*.5, d/2+1.)], .03, 'steel')
    with k.at(w/2+.02, 0, 0, 90):
        k.glaze(rect(0, h*.52, .5, .6), 0, 0, 2, 2)
    if kind == 1:
        k.sheet([[(x, 1.2+3.*(1-t)-.5*math.sin(t*3), d/2+.35+.12*math.sin(x*4)) for t in np.linspace(0, 1, 5)] for x in np.linspace(-1.5, 1.5, 7)], 'net', two=True,
                uv=[[(u, t) for t in np.linspace(.01, .99, 5)] for u in np.linspace(.01, .99, 7)])


def boat_shed(k, kind=0):
    """A boatbuilder's shed at the head of a slip; kind 1 hires out rowing boats."""
    w, l, h = (10., 17., 5.) if kind == 0 else (8., 11., 3.6)
    m = ('boards', rgb(108, 128, 108) if kind == 0 else rgb(236, 226, 196))
    o = rect(0, 0, w-3., h-.7)
    k.wall(-w/2, 0, w/2, h, l/2, m, [o], .2, open_=True, back=True)
    for s in (-1, 1):
        with k.at(s*w/2, 0, 0, 90*s):
            hs = [rect(-l/2+2.+i*2.6, 1.2, 1.5, 1.4) for i in range(int((l-2)/2.6))]
            k.wall(-l/2, 0, l/2, h, 0, m, hs, .15, back=True)
            for q in hs:
                k.glaze(q, 0, .1, 3, 2)
        q = [(s*(w/2-1.5), 0, l/2+.05), (s*(w/2-1.5)-s*2.4, 0, l/2+2.2)]
        k.sheet([[(a, y, z) for y in (.1, h-.8)] for a, _, z in q], ('boards', GREEN if kind == 0 else RED), smooth=False, two=True)
    with k.at(0, 0, -l/2, 180):
        k.wall(-w/2, 0, w/2, h, 0, m, [], .2)
    with k.at(0, 0, 0, 90):
        k.gable(-l/2, l/2, -w/2, w/2, h, w*.34, ('corrugated', rgb(140, 84, 66)) if kind == 0 else 'tiles', .35, m)
    k.letters('J. TARN BOATBUILDER' if kind == 0 else 'BOATS BY THE HOUR', 0, h+.05, l/2+.0, .55, (G, WHITE if kind == 0 else RED), wide=w-1.5, deep=.04)
    k.floor(-w/2, -l/2, w/2, l/2, .05, 'planks')
    k.box(-w/2+.4, .9, -l/2+1., -w/2+1.2, 1., l/2-2., 'planks')
    if kind == 0:                                           # a hull in frame on the stocks
        with k.at(0, 1.6, -1., 90):
            b = Hull(9., 3., 1., (1.3, 1.1, 1.9), .7, .4, .5, 1.8, 2.8, .08)
            for t in np.linspace(.05, .95, 15 if k.fine else 6):
                y = np.linspace(float(b.keel(t)), float(b.sheer(t)), 6)
                for s in (-1, 1):
                    k.line(b.at(np.full(6, t), y)*(1, 1, s), .09, (G, rgb(196, 150, 92)), .14, up=(1, 0, 0))
            t = np.linspace(0, 1, 9)
            k.line(np.stack([b.x(t), b.keel(t), 0*t], 1), .2, (G, rgb(160, 110, 64)))
            for x in (-3, 0, 3):
                k.box(x-.2, -1.6, -.6, x+.2, -.9, .6, 'planks')


# ---------------------------------------------------------------------------------------------------- the ferry
def terminal(k):
    """The ferry terminal of 1972: a concrete deck on splayed legs, a band of glass, a bridge out to the ship. 46 x 15 m."""
    L, W = 46., 15.
    con, dark = ('stucco', rgb(186, 182, 172)), (P, rgb(60, 66, 70))
    for x in np.arange(-L/2+4, L/2, 7.6):
        for z in (-W/2+2.5, W/2-2.5):
            k.bars([(x, 0, z), (x, 0, z)], [(x-1.5, 4.4, z*1.15), (x+1.5, 4.4, z*1.15)], .55, con)
    k.box(-L/2, 4.4, -W/2, L/2, 5.2, W/2, con)
    for side in (0, 180):                                   # the hall below, shopfronts of glass
        with k.at(0, 0, 0, side):
            n = 12
            for i in range(n):
                o = rect(-L/2+3+(L-6)*(i+.5)/n, .15, (L-6)/n-.12, 4.1)
                k.glaze(o, W/2-4.3, 0, 2, 2, dark, .08)
    for s in (-1, 1):
        k.box(s*(L/2-3)-.2, 0, -W/2+4.3, s*(L/2-3)+.2, 4.4, W/2-4.3, con)
    for side in (0, 180):
        with k.at(0, 5.2, 0, side):
            k.box(-L/2+.2, 0, W/2-.6, L/2-.2, .9, W/2-.2, con)
            for i in range(20):
                k.glaze(rect(-L/2+.3+(L-.6)*(i+.5)/20, .9, (L-.6)/20-.1, 1.9), W/2-.3, 0, 1, 1, dark, rim=.05)
            k.box(-L/2+.2, 2.8, W/2-.7, L/2-.2, 3.2, W/2-.2, con)
        with k.at(L/2 if side == 0 else -L/2, 5.2, 0, 90+side):
            k.box(-W/2+.2, 0, -.5, W/2-.2, .9, -.1, con)
            for i in range(6):
                k.glaze(rect(-W/2+.4+(W-.8)*(i+.5)/6, .9, (W-.8)/6-.1, 1.9), -.2, 0, 1, 1, dark, rim=.05)
            k.box(-W/2+.2, 2.8, -.6, W/2-.2, 3.2, -.1, con)
    k.box(-L/2-1.2, 8.4, -W/2-1.2, L/2+1.2, 9.1, W/2+1.2, con)
    k.box(-6, 9.1, -4, 9, 11.6, 3, ('stucco', rgb(150, 146, 138)))
    k.box(-6.2, 11.6, -4.2, 9.2, 11.8, 3.2, 'felt')
    for side in (0, 180):
        with k.at(0, 0, 0, side):
            k.box(-9.6, 9.1, W/2+.6, 9.6, 11., W/2+.9, (P, NAVY))
            k.letters('NIGHT STAR FERRIES', 0, 9.5, W/2+.9, 1.1, (G, YELLOW), deep=.06, neon=rgb(255, 210, 80))
    with k.at(L/2-5, 0, 0):                                 # a stair tower with a beacon
        k.box(-2.4, 0, -W/2-3.4, 2.4, 14., -W/2+.2, con, 'd')
        for y in np.arange(1.6, 12.5, 2.4):
            with k.at(0, y, -W/2-3.4, 180):
                k.glaze(rect(0, 0, .8, 1.7), .02, 0, 1, 2)
        k.lathe([(.25, 14), (.25, 14.5), (0, 14.6)], 7, ('lamp', rgb(255, 210, 80)), (0, 0, -W/2-1.6))


def linkspan(k, drop=TIDE, run=30.):
    """The ramp the lorries take: it hangs in a steel gate and follows the tide. z runs out to the ship's stern."""
    red, w = (P, rgb(168, 60, 40)), 4.6
    y1 = -drop+2.4
    k.poly([(-w, .1, 0), (w, .1, 0), (w, y1, run), (-w, y1, run)][::-1], 'asphalt_old')
    for s in (-1, 1):
        a, b = np.array([s*w, -.6, 0]), np.array([s*w, y1-.7, run])
        k.lattice(a, b, a+(0, 2.2, 0), b+(0, 2.2, 0), 9 if k.fine else 4, .34, red)
        k.box(s*(w+1.9)-.7, -drop-3, run-5.7, s*(w+1.9)+.7, 11., run-4.3, red, 'd')
        k.box(s*(w+1.9)-1.6, -drop-3, run-6.6, s*(w+1.9)+1.6, -drop+1.6, run-3.4, 'concrete', 'd')
        k.bars([(s*(w+.5), 10.4, run-5)], [(s*(w+.4), y1+1.6, run-5)], .12, 'steel')
    k.box(-w-2.6, 10., run-5.8, w+2.6, 11.6, run-4.2, red)
    k.box(-1.6, 11.6, run-5.9, 1.6, 13.4, run-4.1, ('corrugated', GREY))
    k.poly([(-w+.4, y1, run), (w-.4, y1, run), (w-1.2, y1+.3, run+5), (-w+1.2, y1+.3, run+5)][::-1], 'steel')
    k.poly([(-w+.4, y1-.2, run), (w-.4, y1-.2, run), (w-1.2, y1+.1, run+5), (-w+1.2, y1+.1, run+5)], 'steel')
    for s in (-1, 1):
        k.box(s*3-.3, 9.4, run-4.2, s*3+.3, 9.8, run-3.9, ('lamp', rgb(255, 60, 40) if s < 0 else rgb(60, 255, 120)))


def pontoon(k, long=60., fingers=7):
    """A floating landing: a spine and fingers, piles through both. y from the water."""
    w = 1.3
    k.box(-long/2, -.3, -w, long/2, .45, w, 'planks')
    k.box(-long/2, -.35, -w-.06, long/2, .2, w+.06, 'concrete', 'ud')
    n = fingers
    for i in range(n+1):
        x = -long/2+long*i/n
        for s in (-1, 1):
            k.box(x-.45, -.2, s*w if s > 0 else -w-8.4, x+.45, .4, w+8.4 if s > 0 else -w, 'planks')
            k.tube([(x, -5, s*(w+8.7)), (x, 7.2, s*(w+8.7))], .19, 'rust', 8 if k.fine else 4)
            k.lathe([(.24, 7.2), (0, 7.7)], 8 if k.fine else 4, (G, WHITE), (x, 0, s*(w+8.7)))
        if k.fine:
            k.box(x-.16, .45, -.16, x+.16, 1.45, .16, (G, BLUE))
            k.box(x-.17, 1.3, -.17, x+.17, 1.42, .17, ('lamp', rgb(255, 230, 170)))


def gangway(k, drop=TIDE, long=14.):
    """From the quay down to a pontoon."""
    y = -drop+.5
    for s in (-.7, .7):
        k.lattice((s, 0, 0), (s, y, long), (s, 1.1, 0), (s, y+1.1, long), 8 if k.fine else 4, .09, 'steel')
    k.poly([(-.7, .05, 0), (.7, .05, 0), (.7, y+.05, long), (-.7, y+.05, long)][::-1], 'planks')
    k.poly([(-.7, 0, 0), (.7, 0, 0), (.7, y, long), (-.7, y, long)], 'planks')


PROPS = {
    'gantry': (gantry, {}, 900), 'gantry_idle': (gantry, dict(load=False), 900), 'luffing_a': (luffing, dict(slew=28.), 800), 'luffing_b': (luffing, dict(slew=-50., reach=20.), 800),
    'luffing_c': (luffing, dict(slew=100., reach=26.), 800), 'straddle': (straddle, {}, 420),
    'stack_a': (stack, dict(which=1), 700), 'stack_b': (stack, dict(which=2, nz=5, most=5), 700), 'stack_c': (stack, dict(which=3, nx=4, nz=6, most=3), 700),
    'lock_gates': (gates, {}, 420), 'lockhouse': (lockhouse, {}, 420), 'capstan': (capstan, {}, 90),
    'net_loft_a': (net_loft, {}, 420), 'net_loft_b': (net_loft, dict(kind=1), 420), 'net_loft_c': (net_loft, dict(kind=2), 420),
    'boat_shed': (boat_shed, {}, 420), 'boat_hire': (boat_shed, dict(kind=1), 420), 'pontoon': (pontoon, {}, 420), 'gangway': (gangway, {}, 240),
}
PROPS = {n: (model(b, n, key=n, **a), far, None) for n, (b, a, far) in PROPS.items()}
