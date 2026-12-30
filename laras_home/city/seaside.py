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


def pier(k):
    ring = edge()
    from pier_furniture import furniture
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
    from pavilion import join
    join(k, furniture)


def pavilion(k):
    from pavilion import join, build
    join(k, build)


from seaside_rides import helter, gallopers, wheel_frame, wheel_rim, wheel_car

WHEEL = 17.5, 21.                                           # radius and height of the axle


def arcade(k, title='SILVER STRAND', wide=26.):
    from pavilion import join
    from pier_arcade import arcade as build
    join(k, build, title=title, wide=wide)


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
