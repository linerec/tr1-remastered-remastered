"""The front: a pleasure pier with its pavilion, a helter-skelter, the big wheel, gallopers, arcades, beach huts, shingle and mud.

Metres (kit.py). The pier runs along x from the shore; y is measured from its deck.
"""
import math

import numpy as np

from boats import BLUE, CREAM, OCHRE, RED, TEAL, WHITE, YELLOW, garland
from kit import arch, model, rect, rgb

G, P = 'gloss', 'plating'
FOAM, GOLD, PINK, IRON = rgb(150, 206, 190), rgb(255, 196, 70), rgb(255, 80, 150), rgb(52, 84, 84)
LONG = 236.
OUT = 118., 26.                                             # the middle stage: where, how wide
HEAD = 188., 42.


def onion(k, x, y, z, r, m='copper', n=16):
    """A little dome with a point."""
    n = n if k.fine else 8
    k.lathe([(r*1.12, 0), (r*1.12, r*.12), (r*1.02, r*.18), (r*1.16, r*.6), (r*.92, r*1.1), (r*.45, r*1.55), (r*.14, r*1.95), (r*.09, r*2.1), (r*.16, r*2.2), (r*.05, r*2.35), (0, r*3.0)], n, m, (x, y, z), cap=False,
            sharp=70)


def edge():
    """The outline of the pier's deck, seaward side first."""
    a, b, w = OUT[0], OUT[1]/2, 5.5
    c, d = HEAD[0], HEAD[1]/2
    side = [(0, w), (a-15, w), (a-10, b), (a+10, b), (a+15, w), (c-6, w), (c, d), (LONG, d)]
    return side+[(x, -z) for x, z in side[::-1]]


def lamp(k, x, z, y=0.):
    """Cast iron, three globes."""
    m = (G, IRON)
    k.lathe([(.28, 0), (.28, .1), (.18, .2), (.15, .9), (.09, 1.), (.07, 3.9), (.12, 3.95), (.05, 4.1)], 8 if k.fine else 4, m, (x, y, z), cap=False)
    k.tube([(x, y+3.6, z-.62), (x, y+3.42, z), (x, y+3.6, z+.62)], .035, m, 5 if k.fine else 3)
    n = 8 if k.fine else 5
    for d, h in ((-.62, 3.6), (.62, 3.6), (0, 4.1)):
        k.lathe([(.05, 0), (.2, .12), (.24, .28), (.17, .44), (0, .52)], n, 'lamp', (x, y+h, z+d))


def pier(k):
    ring = edge()
    k.slab(ring, 0, 'planks')
    k.sweep(ring, [(.05, -.9), (.05, -.12), (.18, -.08), (.18, .04), (0, .05)], (G, WHITE))
    k.slab(ring, -.35, 'planks', up=False)
    iron = (G, IRON)
    xs = np.arange(6., LONG-1, 9.)
    for x in xs:                                            # bents: raking piles, braced across
        w = 5.5
        if abs(x-OUT[0]) < 11:
            w = OUT[1]/2
        if x > HEAD[0]-2:
            w = HEAD[1]/2
        n = max(2, int(round(w*2/6.5)))+1
        zs = np.linspace(-w+.8, w-.8, n)
        for i, z in enumerate(zs):
            out = 1.1*(-1 if i == 0 else 1 if i == n-1 else 0)
            k.lathe([(.42, -13.), (.42, -8.), (.24, -7.6), (.2, -1.), (.42, -.5)], 8 if k.fine else 4, iron, (x, 0, z+out*.5), cap=False)
        a, b = zs[:-1], zs[1:]
        o = np.full(len(a), x)
        for y0, y1 in ((-7., -3.9), (-3.9, -.9)) if k.fine else ((-7., -.9),):
            k.bars(np.r_[np.stack([o, 0*o+y0, a], 1), np.stack([o, 0*o+y1, a], 1)], np.r_[np.stack([o, 0*o+y1, b], 1), np.stack([o, 0*o+y0, b], 1)], .09, iron)
            k.bars([(x, y1, zs[0])], [(x, y1, zs[-1])], .16, iron)
        k.box(x-.18, -.9, -w, x+.18, -.35, w, iron)
    for z in (-4.7, -1.6, 1.6, 4.7):                        # girders with a shallow arch in each bay
        k.box(3., -.95, z-.12, HEAD[0], -.35, z+.12, iron, 'lr')
        if abs(z) > 4 and k.fine:
            for x in xs[:-1]:
                k.line([(x+.2, -2.6, z), (x+1.4, -1.5, z), (x+4.5, -1., z), (x+7.6, -1.5, z), (x+8.8, -2.6, z)], .1, iron, up=(0, 0, 1))
    # the railing all round but the entrance: posts, scrolls told by crossed bars
    p = np.array(ring[:8]+ring[8:])
    white = (G, WHITE)
    pts = np.c_[p[:, 0], np.zeros(len(p)), p[:, 1]]
    k.rail(pts, 1.12, white, 2., 2, .035, .05)
    d = np.diff(pts, axis=0)
    a, b = [], []
    for q, e in zip(pts[:-1], d):
        n = max(1, int(round(np.linalg.norm(e)/2.)))
        for i in range(n):
            s, t = q+e*i/n, q+e*(i+1)/n
            a += [s+(0, .15, 0), s+(0, .95, 0)]
            b += [t+(0, .95, 0), t+(0, .15, 0)]
    if k.fine:
        k.bars(a, b, .035, white)
    side = np.array(edge()[:8])
    for x in np.arange(14., LONG-6, 13.):                   # lamps with bulbs strung between them
        w = float(np.interp(x, side[:, 0], side[:, 1]))-.6
        for s in (-1, 1):
            lamp(k, x, s*w)
            if x < HEAD[0]-20 and abs(x+6.5-OUT[0]) > 18:
                garland(k, [(x, 3.9, s*w), (x+13, 3.9, s*w)], .7, 1.3)
    for x in np.arange(20.5, HEAD[0]-8, 13.):               # back to back benches down the middle, wind screens
        if abs(x-OUT[0]) < 14:
            continue
        k.box(x-2.4, .4, -.55, x+2.4, .47, .55, 'planks')
        k.box(x-2.4, .47, -.05, x+2.4, 1.05, .05, (G, FOAM))
        for q in (-2.2, 0, 2.2) if k.fine else ():
            k.box(x+q-.05, 0, -.5, x+q+.05, .4, .5, iron)
    for x, c in ((44., RED), (66., BLUE), (152., OCHRE), (170., TEAL)):        # kiosks at the sides
        for s in (-1, 1):
            kiosk(k, x, s*3.4, c)
    # toll houses and the gate
    for s in (-1, 1):
        with k.at(3.2, 0, s*4.):
            tower(k, 1.55, 5.2, (G, FOAM))
    k.box(2.9, 4.3, -2.5, 3.5, 5.9, 2.5, (P, rgb(20, 60, 66)))
    k.sheet([[(x, 5.9+1.5*math.sin(t), -2.4*math.cos(t)) for t in np.linspace(0, math.pi, 13)] for x in (2.95, 3.45)], (G, FOAM), smooth=False, two=True)
    with k.at(2.9, 0, 0, -90):
        k.letters('KINGSMERE PIER', 0, 4.65, 0, .75, (G, WHITE), wide=4.6, deep=.05, neon=GOLD)
    with k.at(3.5, 0, 0, 90):
        k.letters('COME AGAIN', 0, 4.65, 0, .7, (G, WHITE), wide=4., deep=.05, neon=PINK)


def tower(k, r, h, m, dome='copper', n=8):
    """An eight-sided turret with arched lights."""
    a = np.arange(n)*2*math.pi/n+math.pi/n
    ring = np.stack([r*np.cos(a), r*np.sin(a)], 1)
    white = (G, WHITE)
    k.sweep(ring, [(.1, 0), (.1, .5), (0, .55), (0, h-.5), (.14, h-.4), (.14, h-.2), (.3, h-.1), (.3, h)], white)
    ap = r*math.cos(math.pi/n)
    w = 2*r*math.sin(math.pi/n)
    for i in range(n):
        t = 2*math.pi*i/n
        with k.at(ap*math.sin(t), 0, ap*math.cos(t), math.degrees(t)):
            o = arch(0, .9, w*.62, h-1.9, n=8)
            k.around(o, .07, 0, .05, m)
            k.glaze(o, .0, 0, 2, 4, white, .035)
    onion(k, 0, h, 0, r*.95, dome)


def kiosk(k, x, z, c):
    with k.at(x, 0, z):
        n = 6
        a = np.arange(n)*2*math.pi/n+math.pi/n
        ring = np.stack([1.4*np.cos(a), 1.4*np.sin(a)], 1)
        k.sweep(ring, [(0, 0), (0, 1.05), (.18, 1.1), (.18, 1.18), (0, 1.2)], (G, c))
        k.sweep(ring*.9, [(0, 1.2), (0, 2.5)], (G, rgb(70, 60, 50)))
        k.bars(np.c_[ring[:, 0], np.full(n, 1.2), ring[:, 1]], np.c_[ring[:, 0], np.full(n, 2.55), ring[:, 1]], .1, (G, WHITE))
        k.sweep(ring, [(0, 2.4), (.7, 2.3), (.7, 2.45)], ('cloth', c))
        k.lathe([(2.15, 2.45), (1.2, 3.1), (.5, 3.7), (.2, 4.2), (.26, 4.35), (0, 4.9)], 6, (G, CREAM), a0=math.pi/6, cap=False)
        k.sweep(ring*1.02, [(0, 2.55), (0, 2.75)], ('lamp', GOLD))


def pavilion(k):
    """The hall at the pier's end, 34 x 27 m: arcades of glass, a drum and a dome over the dance floor, four turrets. Doors in the landward side (x = 0)."""
    L, W, H = 38., 32., 6.6
    white, foam = (G, WHITE), (G, FOAM)
    for turn, wide, deep in ((0, L, W), (90, W, L), (180, L, W), (270, W, L)):
        with k.at(L/2, 0, 0, turn):
            n = int(wide/3.4)
            b = (wide-5.)/n
            hs = [arch(-wide/2+2.5+b*(i+.5), .7 if turn != 270 or abs(i-n/2+.5) > 1.1 else 0., b-.7, 4.9-(.7 if turn != 270 or abs(i-n/2+.5) > 1.1 else 0)) for i in range(n)]
            k.wall(-wide/2, 0, wide/2, H, deep/2, ('boards', WHITE), hs, .3, white)
            for i, o in enumerate(hs):
                k.around(o, .14, deep/2, .08, foam)
                if not (turn == 270 and abs(i-n/2+.5) < 1.1):
                    k.glaze(o, deep/2, .2, 3, 5, white, .05)
                k.plate(rect(o.c[0]-b/2, 0, .34, H-.9), [], deep/2, deep/2+.14, foam, edge=k.fine)
            if turn == 270:
                k.letters('PAVILION', 0, H+.7, deep/2-.4, 1.5, white, deep=.12, neon=rgb(120, 230, 255))
                k.letters('DANCING NIGHTLY', 0, H-.62, deep/2+.02, .5, foam, deep=.04)
    q = [(0, W/2), (L, W/2), (L, -W/2), (0, -W/2)]
    k.sweep(q, [(0, H-.7), (.15, H-.6), (.15, H-.35), (.5, H-.2), (.5, H), (.2, H+.05), (.2, H+.7), (.3, H+.72), (.3, H+.85), (-.2, H+.85)], white)
    k.floor(0, -W/2, L, W/2, .04, 'planks', cell=4.)
    k.slab(q, H-.75, white, up=False)
    k.sweep(q, [(-.2, H+.6), (-3.4, H+2.6), (-3.4, H+3.1)], 'copper')
    k.slab([(3.4, W/2-3.4), (L-3.4, W/2-3.4), (L-3.4, -W/2+3.4), (3.4, -W/2+3.4)], H+3.05, 'felt')
    n = 40 if k.fine else 16
    c = (L/2, 0, 0)
    k.lathe([(9., H+3.), (9., H+3.5), (8.6, H+3.55), (8.6, H+6.), (9., H+6.1), (9.2, H+6.4), (9.2, H+6.6)], n, white, c, cap=False)
    m = 20
    for i in range(m):
        t = 2*math.pi*i/m
        with k.at(L/2+8.6*math.sin(t), H+3.8, 8.6*math.cos(t), math.degrees(t)):
            k.glaze(rect(0, 0, 1.7, 1.9), .03, 0, 2, 2, white)
    d = [(9.*math.cos(t), H+6.6+7.4*math.sin(t)**1.15) for t in np.linspace(0, math.pi/2-.17, 9 if k.fine else 5)]
    k.lathe(d, n, 'copper', c, cap=False)
    for i in range(20 if k.fine else 8):                    # ribs picked out in white, and in lights
        t = 2*math.pi*i/(20 if k.fine else 8)
        p = np.array([(L/2+(r+.08)*math.cos(t), y+.05, (r+.08)*math.sin(t)) for r, y in d])
        k.line(p, .22, white, .1, up=(math.cos(t), .2, math.sin(t)))
        if i % 2 == 0:
            q2 = np.concatenate([p[:-1]+(p[1:]-p[:-1])*f for f in (.15, .65)])
            k.boxes(np.c_[q2-.1, q2+.1]+(.08*math.cos(t), .1, .08*math.sin(t))*2, ('lamp', GOLD))
    y = H+6.6+7.3
    k.lathe([(1.6, y-.1), (1.6, y+.3), (1.2, y+.35), (1.2, y+2.2), (1.5, y+2.3), (1.5, y+2.5)], 10, white, c, cap=False)
    onion(k, L/2, y+2.5, 0, 1.25)
    k.tube([(L/2, y+5.8, 0), (L/2, y+10., 0)], .05, 'steel', 5)
    k.poly([(L/2, y+8.4, 0), (L/2+1.8, y+8.7, .3), (L/2+1.8, y+9.7, .3), (L/2, y+9.9, 0)], ('cloth', RED))
    k.poly([(L/2, y+8.4, 0), (L/2+1.8, y+8.7, .3), (L/2+1.8, y+9.7, .3), (L/2, y+9.9, 0)][::-1], ('cloth', RED))
    for x in (.6, L-.6):
        for z in (-W/2+.6, W/2-.6):
            with k.at(x, 0, z):
                tower(k, 2.5, H+4.6, foam)


def helter(k):
    """The helter-skelter: a striped lighthouse of boards, a slide wound round it."""
    h, n = 15., 24 if k.fine else 10

    def r(y):
        return 3.3-1.75*y/h
    for i in range(10):                                     # stripes run round with the slide
        y0, y1 = h*i/10, h*(i+1)/10
        k.lathe([(r(y0), y0), (r(y1), y1)], n, ('boards', RED if i % 2 else CREAM), cap=False)
    t = np.linspace(0, 1, 110 if k.fine else 34)
    a = t*2*math.pi*3.4
    y = 12.6*(1-t)+.55
    w = 1.05
    q = np.array([r(v) for v in y])
    c, s = np.cos(a), np.sin(a)
    inn, out = np.stack([q*c, y, q*s], 1), np.stack([(q+w)*c, y-.06, (q+w)*s], 1)
    k.sheet(np.stack([inn, out], 1), (G, YELLOW), flip=False)
    k.sheet(np.stack([inn-(0, .12, 0), out-(0, .12, 0)], 1), (G, rgb(150, 110, 40)), flip=True)
    rim = np.stack([(q+w+.04)*c, y+.34, (q+w+.04)*s], 1)
    k.sheet(np.stack([out-(0, .1, 0), rim], 1), (G, BLUE), two=True)
    if k.fine:
        j = np.arange(4, len(t), 5)
        k.boxes(np.c_[rim[j]-.06, rim[j]+.06], ('lamp', GOLD))
        k.bars(out[2::7]-(0, .1, 0), (inn*(.98, 1, .98)-(0, 1.1, 0))[2::7], .08, (G, WHITE))
    k.lathe([(2.4, h), (2.4, h+.16), (0, h+.17)], n, 'planks')
    k.rail([(2.3*math.cos(v), h+.16, 2.3*math.sin(v)) for v in np.linspace(0, 2*math.pi, 13)[:-1]], 1.1, (G, WHITE), 1., 2, closed=True)
    k.bars([(1.5*math.cos(v), h+.1, 1.5*math.sin(v)) for v in np.arange(6)*math.pi/3], [(1.5*math.cos(v), h+2.4, 1.5*math.sin(v)) for v in np.arange(6)*math.pi/3], .12, (G, WHITE))
    k.lathe([(2.3, h+2.35), (1.9, h+2.6), (.5, h+3.9), (.12, h+4.6), (0, h+5.4)], n, (G, RED), cap=False)
    k.sweep([(2.3*math.cos(v), 2.3*math.sin(v)) for v in np.linspace(0, 2*math.pi, 17)[:-1]], [(0, h+2.1), (.03, h+2.4)], ('lamp', GOLD))
    with k.at(0, 0, 0, 180):
        k.box(-.7, 0, 3., .7, 2.3, 3.5, (G, BLUE))
        k.box(-1.6, 2.4, 3.35, 1.6, 3.4, 3.5, (G, BLUE))
        k.letters('HELTER SKELTER', 0, 2.65, 3.5, .5, (G, YELLOW), wide=2.9, deep=.04)


WHEEL = 17.5, 21.                                           # radius, height of the axle


def wheel_frame(k):
    """Two A frames and the platform of the big wheel."""
    white, r, h = (P, WHITE), *WHEEL
    for z in (-3.6, 3.6):
        for s in (-1, 1):
            k.lattice((s*8.5, .6, z*1.35), (s*.4, h, z), (s*7.2, .6, z*1.35), (s*-.3, h, z), 11 if k.fine else 5, .34, white)
            k.box(s*8.-1.2, 0, z*1.35-.9, s*8.+1.2, .7, z*1.35+.9, 'concrete', 'd')
        k.bars([(-4.6, h*.46, z*1.17)], [(4.6, h*.46, z*1.17)], .35, white)
    with k.at(0, h, -4.4, tilt=90):
        k.lathe([(.9, 0), (.9, .4), (.45, .5), (.45, 8.3), (.9, 8.4), (.9, 8.8), (0, 8.81)], 14 if k.fine else 7, (G, RED))
    k.box(-7., .3, -5.6, 7., 1.1, 5.6, 'planks')
    k.rail([(-7., 1.1, 5.6), (-7., 1.1, -5.6), (7., 1.1, -5.6), (7., 1.1, 5.6)], 1.1, (G, WHITE), 1.6, 3)
    k.steps(-2., 2., 7.4, 0, 1.1, 'planks', .3)
    k.box(-6., 1.1, 3., -3.2, 3.5, 5., (G, RED))
    k.box(-6.2, 3.5, 2.8, -3., 3.7, 5.3, (G, WHITE))
    k.poly([(-5.7, 2., 5.02), (-3.5, 2., 5.02), (-3.5, 3.2, 5.02), (-5.7, 3.2, 5.02)], 'glass', uv=[(.01, .01), (.99, .01), (.99, .99), (.01, .99)])


def wheel_rim(k):
    """The turning part, its axle on the origin."""
    r, n = WHEEL[0], 20
    a = np.arange(n)*2*math.pi/n
    white = (P, WHITE)
    fine = np.linspace(0, 2*math.pi, 61 if k.fine else 21)
    for z in (-1.7, 1.7):
        for q in (r, r-1.5):
            k.line(np.stack([q*np.cos(fine), q*np.sin(fine), 0*fine+z], 1), .2, white, up=(0, 0, 1))
        c = np.stack([np.cos(a), np.sin(a), 0*a], 1)
        k.bars(c*.7+(0, 0, z*1.6), c*r+(0, 0, z), .13, white, up=(0, 0, 1))
        d = np.stack([np.cos(a+math.pi/n), np.sin(a+math.pi/n), 0*a], 1)
        k.bars(np.r_[c*(r-1.5), d*r], np.r_[d*r, np.roll(c, -1, 0)*(r-1.5)], .1, white, up=(0, 0, 1))
        for f, col in ((.42, PINK), (.62, GOLD), (.82, rgb(110, 210, 255)), (.985, rgb(255, 250, 220))):
            for b in (c, d) if f > .9 else (c,):
                p = b*r*f+(0, 0, z*1.08)
                k.boxes(np.c_[p-(.16, .16, .05), p+(.16, .16, .05)], ('lamp', col))
    k.bars(np.c_[c[:, :2]*r, np.full(n, -1.7)], np.c_[c[:, :2]*r, np.full(n, 1.7)], .16, white)


def wheel_car(k):
    """One gondola, hanging from the origin."""
    k.bars([(0, 0, -1.6)], [(0, 0, 1.6)], .1, 'steel')
    for z in (-.95, .95):
        k.line([(-.8, -2.1, z), (0, 0, z), (.8, -2.1, z)], .06, (G, WHITE), up=(0, 0, 1))
    n = 12 if k.fine else 6
    k.lathe([(.5, -2.95), (.95, -2.7), (1.05, -2.1), (1.08, -2.05), (.98, -2.05), (.9, -2.6), (0, -2.7)], n, G, cap=False)
    k.lathe([(1.25, -.75), (.7, -.4), (.1, -.15), (0, -.1)], n, G)
    k.lathe([(0.01, -.76), (1.25, -.75)], n, (G, WHITE), cap=False)
    k.box(-.8, -2.45, -.2, .8, -2.3, .2, (G, CREAM))


def gallopers(k):
    """The carousel: three rows of horses under a scalloped top, an organ in the middle."""
    n, R = 16, 6.2
    fine = 32 if k.fine else 16
    k.lathe([(R+.9, 0), (R+.9, .35), (R+.3, .4), (R+.3, .75), (0, .76)], fine, (G, RED))
    k.lathe([(1.7, .75), (1.7, 5.2)], 12, (G, CREAM), cap=False)
    for i in range(12):
        a = 2*math.pi*i/12
        with k.at(1.72*math.sin(a), 0, 1.72*math.cos(a), math.degrees(a)):
            k.box(-.36, 1.3, -.05, .36, 3., .03, ('lamp', GOLD if i % 2 else rgb(255, 240, 210)))
            k.box(-.4, 3.2, -.05, .4, 4.2, .05, 'gilt')
    r = np.random.default_rng(4)
    for i in range(n):
        a = 2*math.pi*i/n
        for q in (R-.5, R-1.7, R-2.9):
            y = .75+1.0+.32*math.sin(a*3+q*2)
            c = (WHITE, rgb(60, 50, 46), rgb(200, 180, 150), rgb(130, 84, 50))[r.integers(4)]
            with k.at(q*math.sin(a+q), 0, q*math.cos(a+q), math.degrees(a+q)):
                k.tube([(0, .75, 0), (0, 4.6, 0)], .035, 'gilt', 5 if k.fine else 3)
                k.box(-.62, y-.22, -.17, .55, y+.22, .17, (G, c), bevel=.12)          # a horse
                if k.fine:
                    k.bars([(-.5, y+.1, 0), (-.9, y+.62, 0)], [(-.86, y+.72, 0), (-1.18, y+.42, 0)], .2, (G, c), .16, up=(0, 0, 1), caps=True)
                    k.bars([(-.5, y-.1, .11), (-.5, y-.1, -.11), (.45, y-.1, .11), (.45, y-.1, -.11)], [(-.95, y-.45, .11), (-.8, y-.6, -.11), (.85, y-.5, .11), (.95, y-.35, -.11)], .1, (G, c), up=(0, 0, 1))
                    k.box(-.16, y+.2, -.2, .22, y+.34, .2, (G, (RED, BLUE, TEAL)[i % 3]))
                    k.bars([(.55, y+.15, 0)], [(.95, y-.25, 0)], .1, (G, rgb(40, 34, 30)))
    k.lathe([(.01, 4.85), (R+.6, 4.6)], fine, (G, CREAM), cap=False)
    for i in range(n):                                      # the top, striped, with a lit cornice
        a, b = 2*math.pi*i/n, 2*math.pi*(i+1)/n
        p = lambda q, y, t: (q*math.cos(t), y, -q*math.sin(t))
        m = ('cloth', RED if i % 2 else CREAM)
        k.poly([p(R+.7, 5.1, a), p(R+.7, 5.1, b), p(1.2, 7.6, b), p(1.2, 7.6, a)], m)
        k.poly([p(R+.75, 4.4, a), p(R+.75, 4.4, b), p(R+.75, 5.15, b), p(R+.75, 5.15, a)], (G, BLUE if i % 2 else RED))
        c = p(R+.85, 4.78, (a+b)/2)
        k.box(c[0]-.16, c[1]-.16, c[2]-.16, c[0]+.16, c[1]+.16, c[2]+.16, ('lamp', GOLD))
    onion(k, 0, 7.5, 0, 1.2, 'gilt')


def arcade(k, title='SILVER STRAND', wide=26.):
    """An amusement arcade: open along the pavement, light spilling out, waves of neon over it."""
    w, d, h = wide, 13., 5.
    dark = (G, rgb(28, 24, 44))
    k.floor(-w/2, -d, w/2, 0, .06, (G, rgb(90, 30, 40)))
    k.wall(-w/2, 0, w/2, 10.6, 0, (G, rgb(34, 30, 60)), [rect(0, 0, w-1.6, 3.7)], .4, open_=True)
    for s in (-1, 1):
        with k.at(s*w/2, 0, -d/2, 90*s):
            k.wall(-d/2, 0, d/2, h+1.8, 0, 'brick_stock', [], .3)
        with k.at(s*(w/2-.3), 0, -d/2, -90*s):
            k.rect(-d/2, 0, d/2, h, 0, dark)
    with k.at(0, 0, -d, 180):
        k.wall(-w/2, 0, w/2, h+1.8, 0, 'brick_stock', [], .3)
    k.rect(-w/2, 0, w/2, h, -d+.3, dark)
    k.floor(-w/2, -d, w/2, 0, h, (G, rgb(230, 226, 214)), up=False)
    k.slab([(-w/2, 0), (w/2, 0), (w/2, -d), (-w/2, -d)], h+1.8, 'felt')
    for x in np.linspace(-w/2+3, w/2-3, 5):
        for z in (-3., -7., -11.):
            k.box(x-1.5, h-.12, z-.16, x+1.5, h-.05, z+.16, ('lamp', rgb(255, 236, 200)))
    cols = [PINK, GOLD, rgb(90, 220, 255), rgb(120, 255, 130), rgb(255, 90, 60), rgb(190, 120, 255)]
    r = np.random.default_rng(int(wide))
    for z in (-3.4, -5.4, -8., -10., -12.4):                # machines back to back
        for x in np.arange(-w/2+1.6, w/2-1.4, 1.15 if k.fine else 2.3):
            if abs(x) < 1.4 or r.random() < .08:
                continue
            c = cols[r.integers(6)]
            f = 1 if z in (-3.4, -8., -12.4) else -1
            k.box(x-.36, .06, z-.36, x+.36, 1.75, z+.36, (G, rgb(60, 26, 50) if r.random() < .5 else rgb(26, 34, 70)), 'd')
            q = [(x-.3, .95, z+f*.38), (x+.3, .95, z+f*.38), (x+.3, 1.68, z+f*.38), (x-.3, 1.68, z+f*.38)]
            k.poly(q if f > 0 else q[::-1], ('lamp', c))
    k.letters(title, 0, 6.5, .0, 1.9, (G, CREAM), wide=w-4, deep=.14, neon=PINK)
    k.letters('AMUSEMENTS', 0, 4.35, .0, 1., (G, YELLOW), wide=w-8, deep=.1, neon=GOLD)
    x = np.linspace(-w/2+.8, w/2-.8, 56 if k.fine else 20)
    for i, c in enumerate((rgb(90, 220, 255), rgb(70, 130, 255), rgb(190, 120, 255))):
        k.line(np.stack([x, 9.2+i*.42+.3*np.sin(x*1.1+i), np.full(len(x), .12)], 1), .13, ('lamp', c), up=(0, 0, 1))
    x = np.arange(-w/2+.4, w/2, .55 if k.fine else 1.6)
    for y in (3.95, 5.7):
        k.boxes(np.stack([x-.08, x*0+y-.08, x*0, x+.08, x*0+y+.08, x*0+.14], 1), ('lamp', GOLD))


def beach_hut(k):
    """Boards in the thing's tint, white trim, two steps."""
    w, d, h, white = 1.9, 2.4, 2.1, (G, WHITE)
    k.box(-w/2, .2, -d/2, w/2, .2+h, d/2, 'boards', 'du')
    with k.at(0, 0, 0, 90):
        k.gable(-d/2, d/2, -w/2, w/2, .2+h, .75, ('corrugated', rgb(150, 160, 160)), .14, 'boards')
    for s in (-1, 1):
        k.bars([(s*(w/2+.1), .2+h-.12, d/2+.14)], [(0, .2+h+.76, d/2+.14)], .14, white, .04, up=(0, 0, 1))
        k.box(s*(w/2-.04)-.05, .2, d/2, s*(w/2-.04)+.05, .2+h, d/2+.04, white)
        k.box(s*.31-.29, .3, d/2, s*.31+.29, 1.95, d/2+.035, white)
        k.box(s*w/2-.1, 0, -d/2, s*w/2+.1, .2, d/2, 'planks')
    k.box(-.5, 0, d/2, .5, .18, d/2+.5, 'planks')


def shingle(k, path=(), out=40., drop=5.9, foot=.9, mat='gravel', which=1, rough=.3, back=0.):
    """A beach or a mudbank: from the wall's foot down under the water. path: (x, z) along the shore, the sea to its right."""
    p = np.asarray(path, float)
    d = np.gradient(p, axis=0)
    d /= np.linalg.norm(d, axis=1, keepdims=True)
    n = np.stack([-d[:, 1], d[:, 0]], 1)
    m = 18 if k.fine else 7
    f = np.linspace(0, 1, m)**.9
    r = np.random.default_rng(which)
    noise = r.normal(0, 1, (len(p), m))
    for _ in range(2):
        noise = (noise*2+np.roll(noise, 1, 0)+np.roll(noise, -1, 0)+np.roll(noise, 1, 1)+np.roll(noise, -1, 1))/3.4
    edge_ = np.clip(np.minimum(np.arange(len(p)), len(p)-1-np.arange(len(p)))/5., 0, 1)
    reach = out*(.35+.65*edge_)*(1+.18*np.sin(np.arange(len(p))*.55+which))
    g = np.empty((len(p), m, 3))
    g[..., 0] = p[:, None, 0]+n[:, None, 0]*(reach[:, None]*f-back)
    g[..., 2] = p[:, None, 1]+n[:, None, 1]*(reach[:, None]*f-back)
    g[..., 1] = -drop+foot*(1-f)**1.3*edge_[:, None]+noise*rough*(.3+f)*.5-1.1*f**4-.5*(1-edge_[:, None])
    k.sheet(g, mat, flip=True)


KINDS = {
    'helter': (helter, {}, 700), 'gallopers': (gallopers, {}, 420), 'wheel_frame': (wheel_frame, {}, 900), 'wheel_rim': (wheel_rim, {}, 900), 'wheel_car': (wheel_car, {}, 700),
    'beach_hut': (beach_hut, {}, 260), 'arcade_a': (arcade, {}, 500), 'arcade_b': (arcade, dict(title='LUCKY TIDE', wide=20.), 500),
}
PROPS = {n: (model(b, n, key=n, ground=n not in ('wheel_rim', 'wheel_car'), **a), far, None) for n, (b, a, far) in KINDS.items()}
