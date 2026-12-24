"""The goods lift on the outside of Tern Tower, for before_folly.film: an open mast up the tower's low prow, from the quay to over the deck.

0 0 0: the end of a steel platform laid over the glass of the tower's crown, where that is still nearly flat; it runs to z 8.6, there the sign stands
(natla_sign.py). The mast stands before it (z -2.75 to -.15), 118 m of it; the cable runs over the sheave (spot `sheave`).
"""
import math

import numpy as np

from carpentry import Work

SIDE = 512
LOW, TOP, GANTRY = -118.3, -.10, 8.4
IRON, RAIL, DARK = (.085, .10, .11), (.26, .10, .055), (.03, .033, .036)


def platform(w):
    """Steel grating on two beams, a lip round it, a lamp at each corner. No rail: whoever works here is paid to be careful."""
    for z in np.arange(.06, 8.6, .115):                      # the grating's bars across
        w.box((-2.6, -.045, z-.012), (2.6, -.005, z+.012), 'iron', skip='d')
    for x in np.linspace(-2.6, 2.6, 9):
        w.box((x-.02, -.05, 0), (x+.02, -.004, 8.6), 'iron', skip='d')
    w.box((-2.6, -.075, 0), (2.6, -.052, 8.6), 'dark')
    for x in (-2.2, 0, 2.2):
        w.box((x-.09, -.55, -.1), (x+.09, -.06, 8.7), 'iron')
    for a, b in (((-2.68, -.12, 0), (-2.60, .10, 8.6)), ((2.60, -.12, 0), (2.68, .10, 8.6))):
        w.box(a, b, 'iron')
    for a, b in (((-2.68, -.12, -.05), (-1.25, .10, .03)), ((1.25, -.12, -.05), (2.68, .10, .03))):
        w.box(a, b, 'iron')
    for x in (-2.55, 2.55):
        for z in (.15, 8.4):
            w.lathe([(.07, .0), (.07, .16), (.05, .20), (0, .20)], 'lampglass', sides=12, at=(x, 0, z))


def build(M):
    M.material('iron', IRON, rough=.5, metal=.3)
    M.material('rail', RAIL, rough=.35, metal=.5)
    M.material('dark', DARK, rough=.6)
    M.material('lampglass', (1., .93, .78), rough=.4, emit=5.)
    M.material('redlamp', (1., .08, .04), rough=.4, emit=6.)
    M.material('glass', (.02, .03, .035), rough=.08)
    w = Work()
    for x in (-1.38, 1.38):
        for z in (-2.75, -.20):
            w.box((x-.09, LOW, z-.09), (x+.09, TOP, z+.09), 'iron', skip='ud')
    for x in (-1.22, 1.22):
        w.box((x-.035, LOW, -1.53), (x+.035, TOP+.5, -1.47), 'rail', skip='ud')
        a, b = sorted((x+math.copysign(.03, x), x+math.copysign(.06, x)))
        w.box((a, LOW, -1.60), (b, TOP+.5, -1.40), 'rail', skip='ud')
    bays = np.arange(LOW, TOP-.1, 3.9)
    for i, y in enumerate(bays):
        y1 = min(y+3.9, TOP)
        w.box((-1.47, y-.07, -2.84), (1.47, y+.07, -2.70), 'iron', skip='')
        for x in (-1.38, 1.38):
            w.box((x-.06, y-.07, -2.70), (x+.06, y+.07, -.25), 'iron', skip='fb')
            a, b = (y, y1) if i % 2 else (y1, y)
            w.bar((x, a, -2.70), (x, b, -.25), .05, .05, 'iron')
        w.box((-1.47, y-.12, -.25), (1.47, y+.05, .12), 'iron', skip='b')                # the landing against the house
        if y+2.7 < TOP:                                                                  # its doors, a lamp over them
            w.box((-.95, y+.05, -.16), (.95, y+2.4, -.10), 'dark')
            for x in (-.47, .47):
                w.box((x-.36, y+1.1, -.175), (x+.36, y+2.1, -.155), 'glass')
            w.box((1.20, y+2.55, -.30), (1.42, y+2.65, -.14), 'lampglass')
        if i % 3 == 0:                                                                   # a window cleaner's ladder has its clips here
            w.box((-1.62, y-.05, -2.2), (-1.44, y+.05, -2.1), 'iron')
    for s in (-1, 1):
        w.tube([(-1.62, LOW, -2.15+s*.2), (-1.62, TOP+1, -2.15+s*.2)], .022, 'iron', sides=6)
    for y in np.arange(LOW, TOP+1, .5):
        w.tube([(-1.62, y, -2.35), (-1.62, y, -1.95)], .014, 'iron', sides=5, cap=False)
    # The gantry over it: four legs lean together, the sheave hangs high enough for whoever comes out below.
    for x in (-1.38, 1.38):
        for z in (-2.75, -.20):
            w.bar((x, TOP-.1, z), (x*1.05, GANTRY, -1.5+(z+1.475)*.35), .12, .12, 'iron')
        w.bar((x*1.05, GANTRY, -2.1), (x*1.05, GANTRY, -.9), .14, .14, 'iron')
    w.bar((-1.6, GANTRY+.05, -1.5), (1.6, GANTRY+.05, -1.5), .16, .22, 'iron')
    ring = [(.06, -.05), (.42, -.05), (.42, -.03), (.38, -.015), (.38, .015), (.42, .03), (.42, .05), (.06, .05), (.06, -.05)]
    w.lathe(ring, 'rail', sides=28, at=(.05, GANTRY-.45, -1.92), roll=90)
    for x in (-.06, .16):
        w.box((x-.015, GANTRY-.6, -2.0), (x+.015, GANTRY, -1.84), 'iron')
    w.lathe([(0, 0), (.09, 0), (.09, .16), (.05, .20), (0, .20)], 'redlamp', sides=12, at=(1.45, GANTRY+.12, -1.5))
    platform(w)
    w.into_model(M, smooth_=25)
    M.spot('sheave', at=(0, GANTRY-.45, -1.5))
