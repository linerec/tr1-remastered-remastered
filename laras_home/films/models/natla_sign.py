"""The neon on the roof of Tern Tower: NATLA, TECHNOLOGIES, and a ring in three parts that do not meet. For before_folly.film.

It looks along -z; 0 its foot in the middle. The last A is a model of its own (natla_sign_a), so that it can go out. The writing is the town's own sign-writer's (city/kit.py).
"""
import math

import numpy as np

from carpentry import Work, strokes

SIDE = 512
HIGH, FOOT, SMALL = 3.0, 2.45, .72                          # the big letters, where they stand, the small ones


def materials(M):
    M.material('steel', (.05, .055, .06), rough=.55, metal=.3)
    M.material('back', (.018, .018, .024), rough=.5)
    M.material('violet', (.20, .13, 1.), rough=.4, emit=2.4)
    M.material('white', (.62, .58, 1.), rough=.4, emit=3.)
    M.material('red', (1., .03, .05), rough=.4, emit=2.2)
    M.material('amber', (1., .45, .04), rough=.4, emit=2.2)


def word():
    """The strokes of NATLA by letter: [[line ...] ...], x about the middle."""
    out, x = [], 0.
    for ch in 'NATLA':
        q, wide = strokes(ch, HIGH)
        out.append([l+(x, FOOT) for l in q])
        x += wide+.62
    mid = (x-.62)/2
    return [[l-(mid, 0) for l in q] for q in out]


def letter(w, q):
    """A box of black steel along the strokes, a violet tube round its edge, a white one in the middle."""
    from shapely.geometry import LineString
    from shapely.ops import unary_union
    from carpentry import solid
    body = unary_union([LineString(l).buffer(.27, cap_style=3, join_style=2) for l in q if len(l) > 1])
    solid(w, body, -.10, .10, 'back')
    rim = body.buffer(-.055, join_style=2)
    for g in getattr(rim, 'geoms', [rim]):
        for ring in [g.exterior]+list(g.interiors):
            p = np.asarray(ring.simplify(.01).coords)
            w.tube(np.column_stack([p, np.full(len(p), -.15)]), .026, 'violet', sides=6, cap=False)
    for l in q:
        p = LineString(l).segmentize(.5)
        w.tube(np.column_stack([np.asarray(p.coords), np.full(len(p.coords), -.17)]), .034, 'white', sides=6)


def build(M):
    materials(M)
    w = Work()
    for q in word()[:-1]:
        letter(w, q)
    small, wide = strokes('TECHNOLOGIES', SMALL)
    for l in small:
        p = np.column_stack([l-(wide/2, 0), np.full(len(l), -.08)])+(0, 1.35, 0)
        w.tube(p, .022, 'red', sides=6)
    for k in range(3):                                      # the ring: a third each, one of them a hand's breadth out of line
        a = np.radians(np.linspace(100+k*120, 100+k*120+96, 28))
        rx, ry, off = 4.6, 2.25, (.22 if k == 1 else 0)
        c = np.stack([rx*np.cos(a), FOOT+HIGH/2+ry*np.sin(a)+off, 0*a+.22], 1)
        for d in (0, .13):
            w.tube(c+(0, d, 0), .030, 'amber', sides=6)
        w.box((-.1, -.1, -.05), (.1, .1, .10), 'steel', at=c[0])
        w.box((-.1, -.1, -.05), (.1, .1, .10), 'steel', at=c[-1])
    for x in np.linspace(-6.4, 6.4, 6):                      # what holds it up
        w.box((x-.06, 0, .22), (x+.06, FOOT+HIGH+.4, .34), 'steel')
        w.bar((x, 0, 2.4), (x, FOOT+HIGH-.4, .32), .07, .07, 'steel')
    for y in (.9, FOOT-.25, FOOT+HIGH*.5, FOOT+HIGH+.3):
        w.box((-6.7, y-.04, .14), (6.7, y+.04, .24), 'steel')
    for i, x in enumerate(np.linspace(-6.4, 6.4, 6)[:-1]):
        w.bar((x, .1, .3), (x+2.56, FOOT-.3, .3), .05, .05, 'steel')
    w.box((-6.0, 0, .5), (-5.0, .8, .95), 'steel')           # the transformer, its cable
    w.tube([(-5.5, .8, .7), (-5.5, 1.3, .6), (-5.8, 1.9, .4), (-5.6, 2.4, .2)], .03, 'back', sides=6)
    w.into_model(M, smooth_=30)
    M.spot('middle', at=(0, FOOT+HIGH/2, -.3))
