"""The goods lift of Tern Tower, for before_folly.film: a bare hall on the ground floor, a steel door, the roof of the car, forty metres of shaft.

The lens stands in the hall (z > 0) and looks south into the shaft. Floor y 0; the door is 2.3 wide at z 0; the car's roof lies at y .9, the cable goes up at 0, -1.5.
Kinds that are not set down here move in the film: weight; the cable in three: cable_low (to y 1.72), cable_mid (half a metre, where the flame is; the model `strand`
takes its place), cable_high (from 2.22 up).
"""
import math

import numpy as np

from carpentry import Work, lettering, solid

SIDE = 1024
CAR = .9
HIGH = 44.
GREY, DARK, RED, CREAM, BROWN = (.42, .44, .45), (.16, .17, .18), (.42, .08, .05), (.78, .74, .62), (.40, .22, .13)


def car():
    """The car's roof and what one sees of its front: beam, hitch, hatch, a junction box, a lit slit under the roof."""
    w = Work()
    w.box((-1.02, -2.25, -2.42), (1.02, 0, -.42), 'metal', GREY, skip='u')
    w.box((-1.02, -.02, -2.42), (1.02, 0, -.42), 'metal', (.34, .35, .35))
    for z in (-2.36, -.48):
        w.box((-1.05, -.06, z-.05), (1.05, .07, z+.05), 'metal', DARK)
    for x in (-1.0, 1.0):
        w.box((x-.05, -.06, -2.42), (x+.05, .07, -.42), 'metal', DARK)
        w.box((x-.07, .07, -1.72), (x+.07, .52, -1.28), 'metal', DARK)
    w.box((-1.0, .20, -1.62), (1.0, .27, -1.38), 'metal', DARK)                        # the beam the car hangs by
    w.box((-.16, .02, -1.60), (.16, .30, -1.40), 'metal', RED)
    w.lathe([(0, .30), (.075, .30), (.075, .40), (.045, .46), (.045, .60), (.02, .66), (0, .66)], 'metal', GREY, sides=16, at=(0, 0, -1.5))
    w.box((-.88, 0, -1.12), (-.28, .05, -.60), 'metal', (.30, .31, .31))                # the hatch
    w.tube([(-.50, .05, -.62), (-.50, .11, -.62), (-.66, .11, -.62), (-.66, .05, -.62)], .010, 'chrome', sides=6)
    w.box((.42, 0, -.95), (.78, .22, -.62), 'metal', (.50, .47, .36))
    w.tube([(.60, .22, -.8), (.60, .34, -.9), (.20, .36, -1.3), (.08, .40, -1.45)], .014, 'rubber', sides=6)
    w.quad((.86, -.42, -.415), (-.86, -.42, -.415), (-.86, -.22, -.415), (.86, -.22, -.415), 'slit')
    for x in np.linspace(-.8, .8, 9):
        w.box((x-.012, -.44, -.43), (x+.012, -.20, -.405), 'metal', DARK)
    return w


def weight():
    """The counterweight: slabs of iron in a frame, 0 its middle."""
    w = Work()
    for i in range(11):
        w.box((-.62, -1.0+i*.17, -.10), (.62, -.845+i*.17, .10), 'rust', (.55, .5, .46))
    for x in (-.66, .66):
        w.box((x-.04, -1.12, -.12), (x+.04, 1.05, .12), 'metal', DARK)
    for y in (-1.12, .90):
        w.box((-.70, y, -.13), (.70, y+.15, .13), 'metal', DARK)
    w.lathe([(0, 1.05), (.05, 1.05), (.05, 1.25), (0, 1.25)], 'metal', GREY, sides=10)
    return w


def cable(a, b):
    """Six strands round a core, laid as in models/strand.py, so that the pieces meet."""
    w = Work()
    n = max(2, int((b-a)/.030)+1) if b-a < 6 else int((6.)/.030)
    y = np.linspace(a, min(b, a+6.), n)
    for k in range(6):
        t = k*math.tau/6+(y-1.72)/.5*math.tau*2.2
        w.tube(np.stack([.0125*np.cos(t), y, -1.5+.0125*np.sin(t)], 1), .0072, 'wire', sides=5, cap=False)
    if b > a+6:                                              # further up nobody counts its strands
        w.tube([(0, a+6, -1.5), (0, b, -1.5)], .019, 'wire', sides=10, cap=False)
    return w


def side(w, x, z0, z1, y0, y1, east, mat, tint):
    """A wall in the plane x that is seen from the east (or from the west)."""
    a, b = (z1, z0) if east else (z0, z1)
    # seen from the east (looking west) north, +z, is on the right
    a, b = (z0, z1) if east else (z1, z0)
    w.quad((x, y0, a), (x, y0, b), (x, y1, b), (x, y1, a), mat, tint)


def build(S):
    from shapely import affinity
    S.material('slit', colour=(1., .86, .62), rough=.4, flags=32)                      # shines (LAMP)
    S.material('fluor', colour=(.70, 1., .97), rough=.4, flags=32)
    S.material('yard', colour=np.broadcast_to(np.array([1., .56, .20], np.float32), (SIDE, SIDE, 3)), rough=.3, emit=.55)
    S.material('wire', colour=(.20, .20, .21), rough=.35, metal=.8)
    S.material('primer', colour=(.33, .115, .06), rough=.42, metal=.35)                 # rails and frame: red lead, worn bright
    S.material('girder', colour=(.045, .052, .058), rough=.5, metal=.4)
    wall, floor = (.58, .58, .57), (.62, .62, .60)
    h = Work()                                                                           # the hall
    h.box((-7., -.3, 0.), (7., 0, 15.), 'concrete', floor, skip='dlrfb')
    h.box((-7., 4.6, 0.), (7., 4.9, 15.), 'concrete', wall, skip='ulrfb')
    side(h, -7., 0, 15., 0, 4.6, True, 'concrete', wall)
    side(h, 7., 0, 15., 0, 4.6, False, 'concrete', wall)
    h.quad((-7, 0, 15.), (7, 0, 15.), (7, 4.6, 15.), (-7, 4.6, 15.), 'concrete', wall)
    for a, b, c, d in ((-7., -1.15, 0, 4.6), (1.15, 7., 0, 4.6), (-1.15, 1.15, 3.5, 4.6)):
        h.box((a, c, -.25), (b, d, 0), 'concrete', wall)
    for s in (-1, 1):                                                                    # the frame, copper-brown as it was; the leaves slid back
        a, b = sorted((s*1.15, s*1.31))
        h.box((a, 0, -.27), (b, 3.5, .05), 'primer')
    h.box((-1.31, 3.5, -.27), (1.31, 3.66, .05), 'primer')
    h.box((-1.15, -.02, -.27), (1.15, .015, .0), 'chrome')
    h.box((1.62, 1.12, 0), (1.78, 1.42, .02), 'chrome')
    for y, m, t in ((1.32, 'slit', (1, 1, 1)), (1.21, 'metal', DARK)):
        h.box((1.675, y-.025, .02), (1.725, y+.025, .032), m, t)
    for text, high, y in (('G', .55, 2.35), ('GOODS LIFT', .13, 1.95), ('8 PERSONS OR 1 PIANO', .075, 1.78)):
        q, wide = lettering(text, high, high*.17)
        m = affinity.translate(q, -2.75-wide/2, y)                                       # the lens looks south: x runs to its left
        w = Work()
        solid(w, m, 0, .012, 'gloss', CREAM)
        h.join(w, (0, 0, 0), yaw=180)
    for x in (-6.2, 6.2):                                                                # two windows to a dark yard, amber
        h.box((x-.75, 2.2, -.02), (x+.75, 3.5, .012), 'metal', DARK)
        for i in range(3):
            a, b = x+.70-i*.48, x+.30-i*.48
            h.quad((a, 2.26, .014), (b, 2.26, .014), (b, 3.44, .014), (a, 3.44, .014), 'yard')
    h.into_set(S, 'hall', smooth_=0)

    q = Work()                                                                           # the shaft
    lo, hi = -14., HIGH
    side(q, -1.36, -2.95, -.25, lo, hi, True, 'concrete', wall)
    side(q, 1.36, -2.95, -.25, lo, hi, False, 'concrete', wall)
    q.quad((1.36, lo, -2.95), (-1.36, lo, -2.95), (-1.36, hi, -2.95), (1.36, hi, -2.95), 'concrete', wall)
    for a, b in ((3.5, hi), (lo, 0)):
        q.quad((-1.36, a, -.25), (1.36, a, -.25), (1.36, b, -.25), (-1.36, b, -.25), 'concrete', wall)
    for x in (-1.22, 1.22):                                                              # the car's rails: a T of worn copper-red steel
        q.box((x-.035, lo, -1.53), (x+.035, hi, -1.47), 'primer', skip='ud')
        a, b = sorted((x+math.copysign(.03, x), x+math.copysign(.06, x)))
        q.box((a, lo, -1.60), (b, hi, -1.40), 'primer', skip='ud')
    for x in (-.78, .78):                                                                # the weight's
        q.box((x-.03, lo, -2.80), (x+.03, hi, -2.62), 'primer', skip='ud')
    for y in np.arange(-12, HIGH, 2.4):
        q.box((-1.36, y, -2.90), (1.36, y+.10, -2.82), 'girder', skip='lr')
        for x in (-1.33, 1.33):
            q.box((x-.05, y, -1.75), (x+.05, y+.16, -1.25), 'girder')
    for y in np.arange(4.8, HIGH, 4.):                                                   # a tube light at every floor, and the back of each floor's door
        q.box((1.24, y, -.62), (1.32, y+.9, -.52), 'fluor')
        q.box((-1.05, y+.5, -.30), (1.05, y+2.9, -.27), 'metal', (.30, .31, .32))
    q.into_set(S, 'shaft', smooth_=0)
    car().into_set(S, 'car', at=(0, CAR, 0))
    weight().into_set(S, 'weight', put=False)
    for name, a, b in (('cable_low', CAR+.6, 1.72), ('cable_mid', 1.72, 2.22), ('cable_high', 2.22, HIGH)):
        cable(a, b).into_set(S, name, smooth_=60, put=name == 'cable_low')

    for y, reach, power in ((4.9, 9., 1.9), (8.9, 8., 1.9), (14.9, 9., 2.), (24.9, 11., 2.)):
        S.lamp(.95, y, -.7, reach, (.32, .95, 1.), power, name='shaft')
    S.lamp(0, .75, -.30, 2.6, (1., .72, .42), .8, name='slit')
    for x in (-6.2, 6.2):
        S.lamp(x, 2.8, .5, 5., (1., .55, .2), -.35)
    S.inside(-8, -14.5, -4, 8, HIGH, 16, .02)
    S.stand_on(-8, -4, 1., np.zeros((17, 21)))
    S.mark('car', -.32, CAR, -1.42, 0)
    S.sky(hour=22.)
