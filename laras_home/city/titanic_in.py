"""Inside the Titanic: what one can walk through, from the boat deck down to the stokehold.

Metres in her own frame (titanic.py): x to the bow, y from the waterline, z to starboard. ROOMS and GATES say what is
hollow; floors(), solids() and the pictures all follow from them. Drawn from memory of plans and photographs of 1911-12:
the forward grand staircase, the lounge, the dining saloon, the Marconi room, a third class cabin off the working
passage, and the stokehold of a boiler room, reached by the firemen's ladders.
"""
import math

import numpy as np

import titanic as T
from kit import arch, disc, rect, rgb
from titanic import BLACK, FT, G, HP, TEAKB, WHITE

OAK, PALE, DARK = ('oak', rgb(255, 246, 230)), ('oak', rgb(255, 255, 250)), ('oak', rgb(150, 124, 104))
IVORY, CREAM, IRON, BRONZE = (G, rgb(240, 236, 224)), (G, rgb(226, 218, 196)), (G, rgb(34, 34, 36)), 'gilt'
STEEL, SOOTY, REDLEAD = (HP, rgb(92, 92, 92)), (HP, rgb(52, 50, 50)), (HP, rgb(108, 50, 38))
GLOW, BULB = ('port', rgb(255, 214, 140)), ('port', rgb(255, 226, 168))
DAY = ('port', rgb(124, 122, 100))                          # leaded glass with a lamp behind it
F = dict(boat=18.60, a=15.72, b=12.98, c=10.24, d=7.02, e=4.30, tank=-8.90)
WELL = 41.3, 44.5, 46.2, 3.9                                # the staircase: foot, landing, its wall, half as wide

# name: x0, z0, x1, z1, floor, ceiling
ROOMS = {
    'stair_boat': (37.3, -5.35, 50.1, 5.35, F['boat'], 20.96), 'stair_a': (37.3, -9.25, 50.1, 9.25, F['a'], 18.30), 'stair_b': (37.3, -6.5, 50.1, 6.5, F['b'], 15.45),
    'stair_c': (37.3, -6.5, 50.1, 6.5, F['c'], 12.72), 'reception': (24.9, -9.3, 50.1, 9.3, F['d'], 9.96), 'corridor': (25.0, -7.8, 37.1, -6.0, F['a'], 18.20),
    'lounge': (5.6, -9.25, 24.7, 9.25, F['a'], 18.28), 'vestibule': (32.4, -13.75, 35.4, -9.5, F['d'], 9.5), 'saloon': (-5.2, -13.2, 24.7, 13.2, F['d'], 9.96),
    'marconi': (54.9, -5.25, 60.4, -1.7, 18.86, 21.12), 'companion': (37.4, -12.1, 42.5, -9.5, F['d'], 9.9), 'passage': (-8., -8.3, 46.6, -6.2, F['e'], 6.7),
    'lobby': (42.5, -12.1, 46.6, -8.3, F['e'], 6.7), 'cabin': (6.4, -13.2, 9.2, -8.45, F['e'], 6.7), 'shaft': (38.2, -6.05, 43.9, -1.9, 1.3, 6.7),
    'stokehold': (31.7, -11.75, 50.5, 11.75, F['tank'], 1.2),
}
# x0, z0, x1, z1, floor, height: openings through what stands between two rooms, or a room and a deck
GATES = [
    (37.45, -5.75, 38.45, -5.35, F['boat'], 2.05), (37.45, 5.35, 38.45, 5.75, F['boat'], 2.05), (41.2, -9.65, 42.6, -9.25, F['a'], 2.15), (41.2, 9.25, 42.6, 9.65, F['a'], 2.15),
    (37.1, -7.6, 37.3, -6.2, F['a'], 2.1), (24.7, -7.6, 25.0, -6.2, F['a'], 2.1), (32.95, -9.5, 34.85, -9.3, F['d'], 2.15), (33.0, -14.3, 34.8, -13.75, F['d'], 2.05),
    (24.7, -5.6, 24.9, -3.8, F['d'], 2.2), (24.7, 3.8, 24.9, 5.6, F['d'], 2.2), (57.7, -5.6, 58.6, -5.25, 18.86, 2.0), (37.6, -9.5, 38.7, -9.3, F['d'], 2.05),
    (42.5, -12.1, 42.5, -10.3, F['e'], 2.2), (42.9, -8.35, 45.6, -8.3, F['e'], 2.2), (7.3, -8.45, 8.2, -8.3, F['e'], 1.95), (38.2, -6.2, 39.15, -6.05, F['e'], 1.95),
]
SA, SB = 39.05, 43.1                                        # where the firemen's ladders begin and end
SHAFT = [((SA, F['e'], -4.95), (SB, 1.0, -4.95)), ((SB, 1.0, -3.0), (SA, -2.3, -3.0)), ((SA, -2.3, -4.95), (SB, -5.6, -4.95)), ((SB, -5.6, -3.0), (SA, F['tank'], -3.0))]
STEPS = (38.9, F['d']), (42.5, F['e'])                      # the companion way from D down to E, z from -12.1 to -10.3
BAYS = [T.STEM-s*FT for s in np.arange(367., 420., 8.4)]    # the lounge's windows
TABLES, CHAIRS, BOILERS = [], [], []                        # filled below: things set down many times


# ---------------------------------------------------------------------------------------------------- helpers
def sides(name):
    """The four walls of a room from inside: (frame, length, holes) with holes as (middle, width, height)."""
    x0, z0, x1, z1, y0, y1 = ROOMS[name]
    cx, cz = (x0+x1)/2, (z0+z1)/2
    out = []
    for key, at, long, line in (('port', (cx, 0, z0, 0), x1-x0, z0), ('stbd', (cx, 0, z1, 180), x1-x0, z1), ('aft', (x0, 0, cz, 90), z1-z0, x0), ('fore', (x1, 0, cz, -90), z1-z0, x1)):
        holes = []
        for a0, b0, a1, b1, y, h in GATES:
            if abs(y-y0) > .5:
                continue
            if key in ('port', 'stbd') and b0-.02 <= line <= b1+.02 and a0 >= x0-.01 and a1 <= x1+.01 and a1 > a0:
                m = (a0+a1)/2-cx
                holes.append((m if key == 'port' else -m, a1-a0, h))
            if key in ('aft', 'fore') and a0-.02 <= line <= a1+.02 and b0 >= z0-.01 and b1 <= z1+.01:
                m = (b0+b1)/2-cz
                holes.append((-m if key == 'aft' else m, b1-b0, h))
        out.append((key, at, long, holes))
    return out, y0, y1


def shell(k, name, wall, floor, ceiling, extra=None, tiles=0.):
    """Walls, floor and ceiling of a room, open at its gates. extra(k, side, length, holes, y0, y1) dresses each wall."""
    x0, z0, x1, z1, _, _ = ROOMS[name]
    rows, y0, y1 = sides(name)
    for key, at, long, holes in rows:
        with k.at(*at):
            k.wall(-long/2, y0, long/2, y1, 0, wall, [rect(x, y0, w, h) for x, w, h in holes], .1, open_=True)
            if extra:
                extra(k, key, long, holes, y0, y1)
    if floor:
        k.floor(x0, z0, x1, z1, y0, floor, cell=tiles)
    if ceiling:
        k.floor(x0, z0, x1, z1, y1, ceiling, up=False, cell=tiles)


def gates(k, *which, m=IVORY, sill='teak'):
    """The thickness of a wall round an opening."""
    for i in which:
        x0, z0, x1, z1, y, h = GATES[i]
        for a, b in (((x0, z0), (x0, z1)), ((x1, z1), (x1, z0))) if x1-x0 > z1-z0 else (((x0, z0), (x1, z0)), ((x1, z1), (x0, z1))):
            q = [(a[0], y, a[1]), (b[0], y, b[1]), (b[0], y+h, b[1]), (a[0], y+h, a[1])]
            k.sheet([[q[0], q[3]], [q[1], q[2]]], m, two=True, smooth=False)
        k.slab([(x0, z0), (x1, z0), (x1, z1), (x0, z1)], y+h, m, up=False)
        k.slab([(x0, z1), (x1, z1), (x1, z0), (x0, z0)], y+.004, sill)


def free(long, holes, margin=.12):
    """Stretches of a wall between its openings."""
    at, out = -long/2, []
    for x, w, _ in sorted(holes):
        if x-w/2-margin > at:
            out.append((at, x-w/2-margin))
        at = x+w/2+margin
    if at < long/2:
        out.append((at, long/2))
    return [(a, b) for a, b in out if b-a > .15]


def panels(m, trim, bay=1.15, dado=.92, frieze=.34, carve=None):
    """Joiner's work: skirting, dado, fields with a raised frame, a frieze and cornice; pilasters by the openings."""
    def dress(k, key, long, holes, y0, y1):
        top = y1-frieze
        for a, b in free(long, holes):
            k.box(a, y0, 0, b, y0+.18, .035, m, 'b')
            k.box(a, y0+dado, 0, b, y0+dado+.07, .05, m, 'b')
            n = max(1, int(round((b-a)/bay)))
            w = (b-a)/n
            rows = []
            for i in range(n if k.fine else 0):
                c = a+w*(i+.5)
                for p0, p1 in ((y0+.27, y0+dado-.1), (y0+dado+.2, top-.12)):
                    l, r = c-w/2+.1, c+w/2-.1
                    if r-l < .15:
                        continue
                    rows += [(l, p0, 0, r, p0+.045, .022), (l, p1-.045, 0, r, p1, .022), (l, p0, 0, l+.045, p1, .022), (r-.045, p0, 0, r, p1, .022)]
            k.boxes(rows, trim, 'b') if rows else None
            if carve and k.fine:
                for i in range(n+1):
                    x = min(max(a+w*i, a+.08), b-.08)
                    k.box(x-.075, y0+dado+.07, 0, x+.075, top, .045, m, 'b')
                    k.box(x-.1, top-.16, 0, x+.1, top, .07, carve, 'b')
        for x, w, h in holes:
            k.box(x-w/2-.12, y0, 0, x-w/2, y0+h+.12, .06, m, 'b')
            k.box(x+w/2, y0, 0, x+w/2+.12, y0+h+.12, .06, m, 'b')
            k.box(x-w/2-.18, y0+h, 0, x+w/2+.18, y0+h+.14, .08, m, 'b')
        k.box(-long/2, top, 0, long/2, top+.05, .05, m, 'b')
        k.box(-long/2, y1-.09, 0, long/2, y1, .11, m, 'b')
        k.box(-long/2, y1-.15, 0, long/2, y1-.09, .06, carve or trim, 'b')
    return dress


def ceiling_lamp(k, x, y, z, r=.2):
    """A cut-glass bowl in a gilt ring, close to the ceiling."""
    n = 14 if k.fine else 7
    k.lathe([(r*.35, y-.26*r/.2), (r*.8, y-.17*r/.2), (r, y-.03)], n, GLOW, (x, 0, z), cap=True)
    k.lathe([(r*1.02, y-.05), (r*1.3, y-.04), (r*1.3, y)], n, BRONZE, (x, 0, z), cap=False)


def sconce(k, x, y, z=0.):
    """A bracket with two candles."""
    k.box(x-.05, y-.12, z, x+.05, y+.1, z+.03, BRONZE, 'b')
    for s in (-1, 1):
        k.line([(x, y-.04, z+.03), (x+s*.07, y-.08, z+.1), (x+s*.12, y, z+.12)], .018, BRONZE)
        k.lathe([(.03, y+.02), (.045, y+.06), (.02, y+.15)], 7, BULB, (x+s*.12, 0, z+.12))


def palm(k, x, y, z, h=1.5, seed=1):
    r = np.random.default_rng(seed)
    k.lathe([(.16, y), (.22, y+.12), (.24, y+.4), (.2, y+.42)], 12, ('faience', rgb(60, 92, 74)), (x, 0, z))
    for i in range(11 if k.fine else 4):
        a, l, up = r.uniform(0, 6.28), r.uniform(.45, .8), r.uniform(.5, 1.)
        t = np.linspace(0, 1, 5)
        c = np.stack([x+math.cos(a)*l*t, y+.4+h*up*np.sin(t*2.)/1.05*.8, z+math.sin(a)*l*t], 1)
        s = np.array([-math.sin(a), 0, math.cos(a)])*.09
        w = np.sin(np.clip(t*.94+.06, 0, 1)*math.pi)[:, None]
        k.sheet(np.stack([c-s*w, c+(0, .03, 0)*w, c+s*w], 1), (G, rgb(52, 84, 44)), two=True)


# ---------------------------------------------------------------------------------------------------- the grand staircase
def flights(k, y0, y1, newel=False):
    """One storey: a broad flight forward to a landing, two narrow ones back over it to the deck above."""
    x0, x1, x2, w = WELL
    ym = (y0+y1)/2
    fine = k.fine
    n = 9 if fine else 4
    c, s0, s1 = 1.75, 2.0, w-.1

    def flight(xa, ya, xb, yb, z0, z1):
        """Treads from (xa, ya) up to (xb, yb), a closed string either side, a panelled soffit."""
        i = np.arange(n)
        d, h = (xb-xa)/n, (yb-ya)/n
        lo, hi = np.minimum(xa+d*i, xa+d*(i+1)), np.maximum(xa+d*i, xa+d*(i+1))
        nose = .03*np.sign(d)
        k.boxes(np.stack([lo-max(nose, 0), ya+h*(i+1)-.045, 0*i+z0, hi-min(nose, 0), ya+h*(i+1), 0*i+z1], 1), OAK)
        x = xa+d*i
        for a, y in zip(x, ya+h*i):                         # risers
            q = [(a, y, z0), (a, y, z1), (a, y+h, z1), (a, y+h, z0)]
            k.poly(q if d > 0 else q[::-1], PALE)
        for z in (z0, z1):
            k.sheet([[(xa, ya-.24, z), (xa, ya+.1, z)], [(xb, yb-.24, z), (xb, yb+.1, z)]], OAK, two=True, smooth=False)
        k.sheet([[(xa, ya-.24, z0), (xa, ya-.24, z1)], [(xb, yb-.24, z0), (xb, yb-.24, z1)]], IVORY, two=True, smooth=False)

    def balustrade(xa, ya, xb, yb, z):
        """Wrought iron with gilt flowers under an oak rail."""
        a, b = np.array([xa, ya+.1, z]), np.array([xb, yb+.1, z])
        k.bars([a+(0, .8, 0)], [b+(0, .8, 0)], .1, OAK, .07)
        k.bars([a+(0, .72, 0), a+(0, .06, 0)], [b+(0, .72, 0), b+(0, .06, 0)], .025, IRON)
        m = max(2, int(np.linalg.norm(b-a)/(.42 if fine else 1.2)))
        f = (np.arange(m)+.5)/m
        p = a+(b-a)*f[:, None]
        k.bars(p+(0, .06, 0), p+(0, .72, 0), .02, IRON)
        if fine:
            r = .15
            t = np.linspace(0, 2*math.pi, 11)
            for q in p:
                g = q+np.stack([r*np.cos(t), .39+.24*np.sin(t), 0*t], 1)
                k.tube(g, .011, IRON, 4, closed=True)
                k.box(q[0]-.035, q[1]+.355, z-.018, q[0]+.035, q[1]+.425, z+.018, BRONZE)
    flight(x0, y0, x1, ym, -c, c)
    for s in (-1, 1):
        flight(x1, ym, x0, y1, *sorted((s*s0, s*s1)))
        balustrade(x0+.15, y0, x1, ym, s*(c+.04))
        balustrade(x1, ym, x0+.1, y1, s*(s0-.04))
        balustrade(x1, ym, x0+.1, y1, s*(s1+.04))
        for x, y in ((x0+.05, y0), (x1+.05, ym)):           # newels with a carved finial
            z = s*(c+.08)
            k.box(x-.1, y, z-.1, x+.1, y+1.12, z+.1, OAK)
            k.lathe([(.06, y+1.12), (.12, y+1.2), (.13, y+1.3), (.05, y+1.42), (0, y+1.45)], 10 if fine else 5, OAK, (x, 0, z))
    k.box(x1, ym-.24, -w, x2, ym, w, OAK, 'du')
    k.floor(x1, -w, x2, w, ym, 'lino')
    k.floor(x1, -w, x2, w, ym-.24, IVORY, up=False)
    for s in (-1, 1):
        balustrade(x1+.05, ym, x2, ym, s*(w-.02))
    if newel:                                               # the bronze boy with his torch
        k.box(x0-.16, y0, -.16, x0+.16, y0+1.05, .16, OAK)
        n = 10 if fine else 5
        k.lathe([(.17, y0+1.05), (.14, y0+1.13)], n, BRONZE, (x0, 0, 0))
        for z in (-.045, .05):
            k.tube([(x0, y0+1.13, z), (x0+.01, y0+1.3, z*.9), (x0, y0+1.45, z*.6)], [.032, .042, .05], BRONZE, 7)
        k.lathe([(.06, y0+1.42), (.085, y0+1.52), (.075, y0+1.64), (.03, y0+1.7), (.075, y0+1.76), (.07, y0+1.86), (0, y0+1.9)], n, BRONZE, (x0, 0, 0))
        k.tube([(x0, y0+1.63, .06), (x0, y0+1.72, .16), (x0, y0+1.92, .14)], .025, BRONZE, 6)
        k.lathe([(.02, y0+1.88), (.07, y0+2.0), (.05, y0+2.02)], 8, BRONZE, (x0, 0, .14))
        k.lathe([(.05, y0+2.02), (.08, y0+2.1), (.04, y0+2.24), (0, y0+2.28)], 9, BULB, (x0, 0, .14))
        for s in (-1, 1):                                   # small wings
            k.sheet([[(x0+.05, y0+1.58, s*.03), (x0+.06, y0+1.7, s*.03)], [(x0+.16, y0+1.62, s*.2), (x0+.13, y0+1.8, s*.17)]], BRONZE, two=True)


def well_floor(k, name, m):
    """A deck with the well cut out of it, and the ceiling under the deck above."""
    x0, z0, x1, z1, y0, y1 = ROOMS[name]
    a, _, b, w = WELL
    for r in ((x0, z0, a, z1), (b, z0, x1, z1), (a, z0, b, -w), (a, w, b, z1)):
        k.floor(*r, y0, m)


def ring_rail(k, name):
    """The rail round the well on the deck that a flight comes up to."""
    y = ROOMS[name][4]
    x0, _, x2, w = WELL
    for s in (-1, 1):
        k.bars([(x0, y+.92, s*(w+.06))], [(x2, y+.92, s*(w+.06))], .1, OAK, .07)
        p = np.linspace(x0+.2, x2-.1, 12 if k.fine else 4)
        k.bars(np.stack([p, 0*p+y, 0*p+s*(w+.06)], 1), np.stack([p, 0*p+y+.9, 0*p+s*(w+.06)], 1), .02, IRON)
        k.bars([(x0, y+.12, s*(w+.06)), (x0, y+.8, s*(w+.06))], [(x2, y+.12, s*(w+.06)), (x2, y+.8, s*(w+.06))], .025, IRON)
        if k.fine:
            t = np.linspace(0, 2*math.pi, 11)
            for q in (p[1:]+p[:-1])/2:
                k.tube(np.stack([q+.15*np.cos(t), y+.46+.27*np.sin(t), 0*t+s*(w+.06)], 1), .011, IRON, 4, closed=True)
        k.box(x0-.09, y, s*(w+.06)-.09, x0+.09, y+1.08, s*(w+.06)+.09, OAK)
        k.box(x0, y-.26, min(s*w, s*(w+.02)), x2, y, max(s*w, s*(w+.02)), OAK)


def lifts(k, y0, y1):
    """Three lifts behind the stairs, their gates to the fore side."""
    a, b, w = WELL[2], 48., 2.7
    k.box(a, y0, -w, b, y1, w, OAK, 'du')
    with k.at(b, 0, 0, 90):
        for x in (-1.75, 0, 1.75):
            k.around(rect(x, y0, 1.1, 2.05), .12, 0, .06, OAK)
            k.ngon(rect(x, y0, 1.1, 2.05), .015, (G, rgb(40, 30, 24)))
            q = np.linspace(-.5, .5, 9 if k.fine else 3)
            k.bars(np.stack([x+q, 0*q+y0, 0*q+.03], 1), np.stack([x+q, 0*q+y0+2.05, 0*q+.03], 1), .022, BRONZE, up=(0, 0, 1))
            k.ngon(disc(x, y0+2.32, .13, 14), .03, (G, rgb(240, 234, 214)))
            k.around(disc(x, y0+2.32, .13, 14), .03, 0, .05, BRONZE)


def stair_wall(k, y0, y1, clock=False):
    """What one faces on the landing: carved oak; between A deck and the boat deck Honour and Glory crown Time."""
    x, w = WELL[2], WELL[3]
    with k.at(x, 0, 0, -90):
        k.wall(-w, y0, w, y1, 0, OAK, (), .1)
        ym = (y0+y1)/2
        for a, b in ((-w, -1.35), (1.35, w)):
            for i in range(2):
                l, r = a+(b-a)*i/2+.12, a+(b-a)*(i+1)/2-.12
                k.around(rect((l+r)/2, ym+.35, r-l, max(.4, y1-ym-.8)), .05, 0, .03, PALE)
        for s in (-1.3, 1.3):
            k.box(s-.13, ym, 0, s+.13, y1, .1, OAK, 'b')
            k.box(s-.17, y1-.45, 0, s+.17, y1-.2, .16, BRONZE, 'b')
            if k.fine:                                      # drops of carved fruit
                for i in range(7):
                    k.lathe([(0, -.05), (.06, 0), (0, .06)], 6, PALE, (s+.03*(-1)**i, ym+.7+.13*i, .12))
        if not clock:
            k.around(rect(0, ym+.4, 1.7, max(.5, y1-ym-.9)), .07, 0, .05, PALE)
            k.ngon(rect(0, ym+.4, 1.7, max(.5, y1-ym-.9)), .012, (G, rgb(86, 74, 52)))
            return
        c = ym+1.02
        k.plate(arch(0, ym+.25, 1.9, 1.75, .95), [], 0, .06, PALE, edge=True)
        k.around(arch(0, ym+.25, 1.9, 1.75, .95), .1, .0, .12, OAK, 0.)
        n = 28 if k.fine else 12
        k.ngon(disc(0, c, .25, n), .13, (G, rgb(246, 240, 222)))
        k.around(disc(0, c, .25, n), .07, .06, .14, BRONZE)
        for i in range(12 if k.fine else 0):
            a = i*math.pi/6
            k.bars([(.18*math.cos(a), c+.18*math.sin(a), .135)], [(.23*math.cos(a), c+.23*math.sin(a), .135)], .016, IRON, .006, up=(0, 0, 1))
        for a, l in ((math.radians(100), .14), (math.radians(-30), .2)):
            k.bars([(0, c, .14)], [(l*math.cos(a), c+l*math.sin(a), .14)], .018, IRON, .008, up=(0, 0, 1))
        for s in (-1, 1):                                   # the two figures lean in, one with a wreath
            p = [(s*.62, ym+.38, .16), (s*.56, ym+.75, .2), (s*.46, ym+1.08, .22), (s*.40, ym+1.3, .22)]
            k.tube(p, [.17, .15, .11, .07], PALE, 9 if k.fine else 5)
            k.lathe([(0, -.09), (.08, -.03), (.08, .05), (0, .1)], 9 if k.fine else 5, PALE, (s*.37, ym+1.44, .23))
            k.tube([(s*.44, ym+1.24, .24), (s*.27, ym+1.3, .28), (s*.16, ym+1.42, .24)], [.04, .035, .028], PALE, 6)
            k.sheet([[(s*.55, ym+1.2, .12), (s*.5, ym+1.36, .12)], [(s*.86, ym+1.0, .08), (s*.88, ym+1.55, .08)]], PALE, two=True)
        k.lathe([(0, 0), (.07, .02), (.05, .1), (0, .12)], 8, BRONZE, (0, c+.33, .16))
        k.box(-.75, ym+.28, 0, .75, ym+.38, .3, OAK)


def staircase(k, level):
    """One deck of the hall: its walls, floor, ceiling, and the flight that goes down from it."""
    name = 'stair_'+level
    x0, z0, x1, z1, y0, y1 = ROOMS[name]
    below = {'boat': 'a', 'a': 'b', 'b': 'c', 'c': 'd'}[level]
    shell(k, name, OAK, None, None, panels(OAK, PALE, carve=BRONZE if level in 'a boat' else None))
    well_floor(k, name, 'lino')
    ring_rail(k, name)
    flights(k, F[below], y0, newel=below in 'ad')
    stair_wall(k, F[below], y0 if level != 'boat' else y1, clock=level == 'boat')
    stair_wall(k, y0, y1) if level != 'boat' else None
    lifts(k, y0, y1) if level != 'boat' else None
    a, _, b, w = WELL
    if level == 'boat':                                     # the dome: opal glass on iron ribs with gilt flowers
        cx, ry, rz = 43.7, 3.7, 2.75
        n = 32 if k.fine else 16
        t = np.linspace(0, 2*math.pi, n+1)
        ring = np.stack([cx+ry*np.cos(t), rz*np.sin(t)], 1)
        edge = []
        for q in t:                                         # the ceiling between the hall's walls and the oval
            c, s = math.cos(q), math.sin(q)
            f = min((x1-cx if c > 0 else cx-x0)/max(abs(c), 1e-6), z1/max(abs(s), 1e-6))
            edge.append((cx+c*f, s*f))
        k.sheet([[(p[0], y1, p[1]), (e[0], y1, e[1])] for p, e in zip(ring, edge)], IVORY, two=True, smooth=False)
        f = np.linspace(0, math.pi/2, 7 if k.fine else 4)
        dome = np.array([[(cx+ry*math.cos(q)*math.cos(e), y1+.3+.95*math.sin(e), rz*math.sin(q)*math.cos(e)) for e in f] for q in t])
        k.sheet(dome, ('port', rgb(255, 238, 200)), around=True, flip=False)
        k.sheet(dome, ('port', rgb(255, 238, 200)), around=True, flip=True)
        k.sheet([[(cx+ry*math.cos(q), y, rz*math.sin(q)) for y in (y1, y1+.36)] for q in t], IVORY, two=True, smooth=True)
        for i in range(0, n, 2):
            k.line((dome[i]-(cx, y1, 0))*.985+(cx, y1, 0), .05, IRON)
            q = dome[i][1]*.97+np.array([cx, y1, 0])*.03
            k.box(q[0]-.06, q[1]-.05, q[2]-.06, q[0]+.06, q[1]+.03, q[2]+.06, BRONZE)
        for j in range(1, len(f)-1):
            k.line((dome[:, j]-(cx, y1, 0))*.985+(cx, y1, 0), .035, IRON)
        k.lathe([(.05, y1+.42), (.26, y1+.5), (.36, y1+.7), (.28, y1+.9), (.05, y1+.98)], 14 if k.fine else 7, GLOW, (cx, 0, 0))   # the great lamp under it
        k.tube([(cx, y1+.95, 0), (cx, y1+1.25, 0)], .03, BRONZE, 6)
        k.lathe([(.38, y1+.67), (.42, y1+.7), (.38, y1+.73)], 14, BRONZE, (cx, 0, 0), cap=False)
        spots = [(39.2, s*4.3) for s in (-1, 1)]+[(48.6, s*z) for s in (-1, 1) for z in (1.6, 4.3)]
    else:
        for r in ((x0, z0, a, z1), (b, z0, x1, z1), (a, z0, b, -w), (a, w, b, z1)):
            k.floor(*r, y1, IVORY, up=False)
        for r in ((x0+.5, -5.8, a-.4, -1.9), (x0+.5, -1.5, a-.4, 1.5), (x0+.5, 1.9, a-.4, 5.8), (a+.2, w+.5, b, z1-.4), (a+.2, -z1+.4, b, -w-.5)):       # ribs of plaster
            q = [(r[0], r[1]), (r[2], r[1]), (r[2], r[3]), (r[0], r[3])]
            k.line([(px, y1-.02, pz) for px, pz in q], .07, IVORY, .04, closed=True)
        for s in (-1, 1):
            k.box(a, y1, min(s*w, s*(w+.05)), b, y1+.3, max(s*w, s*(w+.05)), IVORY)
        k.box(a-.05, y1, -w, a, y1+.3, w, IVORY)
        spots = [(39.3, z) for z in (-3.8, 0, 3.8)]+[(43.7, s*(w+(z1-w)/2)) for s in (-1, 1)]+[(49.1, z) for z in (-3.8, 0, 3.8)]
    for x, z in spots:
        ceiling_lamp(k, x, y1, z, .17)
    if level in 'a boat':
        for s in (-1, 1):                                   # settees by the walls
            settee(k, 39.4 if level == 'a' else 49.4, y0, s*(z1-.55), 180 if s > 0 else 0, rgb(92, 40, 44))


def settee(k, x, y, z, turn, c, long=1.5):
    with k.at(x, y, z, turn):
        k.box(-long/2, .2, -.3, long/2, .44, .3, ('cloth', c), bevel=.05)
        k.box(-long/2, .4, -.36, long/2, .95, -.22, ('cloth', c), bevel=.05)
        for s in (-1, 1):
            k.box(s*long/2-.05, .1, -.34, s*long/2+.05, .64, .3, OAK)
        k.box(-long/2, .93, -.38, long/2, .99, -.2, OAK)
        for px in (-long/2+.08, long/2-.08):
            for pz in (-.26, .24):
                k.box(px-.03, 0, pz-.03, px+.03, .2, pz+.03, OAK, 'du')


def armchair(k, colour=0):
    """A chair of the lounge: green damask, gilt legs."""
    c = (rgb(58, 86, 66), rgb(120, 92, 50), rgb(96, 44, 48))[colour]
    k.box(-.32, .22, -.3, .32, .44, .32, ('cloth', c), bevel=.06)
    k.box(-.32, .42, -.38, .32, .98, -.24, ('cloth', c), bevel=.06)
    for s in (-1, 1):
        k.box(s*.33-.05, .42, -.32, s*.33+.05, .64, .28, ('cloth', c), bevel=.03)
        for z in (-.28, .26):
            k.tube([(s*.29, .24, z), (s*.32, .12, z*1.08), (s*.29, 0, z*1.1)], .024, OAK, 5)


def wicker(k):
    """A cane chair of the reception room."""
    c = ('cloth', rgb(196, 170, 118))
    n = 12 if k.fine else 7
    a = np.linspace(math.pi*.05, math.pi*.95, n)-math.pi
    k.lathe([(.27, 0), (.24, .2), (.3, .42), (0, .43)], n, c)
    g = [[(r*math.cos(q)*1., y, r*math.sin(q)) for r, y in ((.3, .4), (.34, .62+.0*q), (.37, .66+.26*math.sin(-q)))] for q in a]
    k.sheet(g, c, two=True)
    k.lathe([(.26, .43), (.24, .5), (0, .51)], n, ('cloth', rgb(92, 116, 84)))


def tea_table(k):
    n = 16 if k.fine else 8
    k.lathe([(.22, 0), (.05, .06), (.04, .66), (.1, .7)], n, OAK, cap=False)
    k.lathe([(.36, .7), (.38, .72), (.38, .74), (0, .745)], n, OAK)
    if k.fine:
        k.lathe([(.05, .745), (.06, .8), (.03, .84), (.0, .85)], 8, 'chrome', (.08, 0, .06))
        for q in (.8, 2.9, 4.6):
            k.lathe([(.055, .745), (.06, .75), (0, .751)], 8, IVORY, (.24*math.cos(q), 0, .24*math.sin(q)))
            k.lathe([(.02, .75), (.035, .79), (.03, .79)], 8, IVORY, (.24*math.cos(q), 0, .24*math.sin(q)), cap=False)


def dining(k, seats=6):
    """A table laid for dinner: damask to the floor's edge, silver, glasses, a lamp with a pink shade, oak armchairs."""
    long = {4: 1.1, 6: 1.9, 8: 2.6}[seats]
    fine = k.fine
    cloth = ('cloth', rgb(240, 238, 230))
    a, b = long/2, .5
    k.box(-a, .74, -b, a, .76, b, cloth)
    for s in (-1, 1):
        k.sheet([[(x, .76, s*b), (x, .45, s*(b+.03))] for x in (-a, a)], cloth, two=True, smooth=False)
        k.sheet([[(s*a, .76, z), (s*(a+.03), .45, z)] for z in (-b, b)], cloth, two=True, smooth=False)
        k.box(s*a*.6-.05, 0, -.3, s*a*.6+.05, .74, .3, OAK, 'du')
    n = 10 if fine else 5
    k.lathe([(.07, .76), (.02, .79), (.02, 1.0)], n, 'chrome', cap=False)
    k.lathe([(.11, .98), (.05, 1.14)], n, ('port', rgb(255, 176, 130)), cap=False)
    m = seats//2 if seats > 4 else 2
    for i in range(m):
        x = -a+long*(i+.5)/m
        for s in (-1, 1):
            if fine:
                k.lathe([(.11, .762), (.125, .775), (.08, .768), (0, .768)], 12, (G, rgb(248, 246, 240)), (x, 0, s*.33))
                k.boxes([(x-.17, .761, s*.33-.09, x-.155, .768, s*.33+.09), (x+.155, .761, s*.33-.09, x+.17, .768, s*.33+.09), (x+.19, .761, s*.33-.09, x+.2, .768, s*.33+.09)], 'chrome', 'd')
                for q in (.0, .07):
                    k.lathe([(.025, .762), (.006, .77), (.006, .83), (.03, .86), (.034, .91)], 6, (G, rgb(210, 220, 222)), (x+.1+q, 0, s*.17), cap=False)
                k.lathe([(.05, .762), (.0, .87)], 5, cloth, (x, 0, s*.33))
            with k.at(x, 0, s*.86, 0 if s < 0 else 180):    # the chair faces the table
                saloon_chair(k)


def saloon_chair(k):
    g = ('cloth', rgb(54, 84, 70))
    k.box(-.24, .4, -.22, .24, .47, .22, g, 'd')
    k.box(-.22, .56, -.25, .22, .98, -.2, g)
    legs = [(s*.23-.022, 0, z-.022, s*.23+.022, y, z+.022) for s in (-1, 1) for z, y in ((-.23, 1.04), (.2, .66))]
    k.boxes(legs, OAK, 'd')
    k.box(-.25, 1.0, -.26, .25, 1.06, -.2, OAK)
    for s in (-1, 1):
        k.box(s*.23-.03, .64, -.24, s*.23+.03, .68, .24, OAK)


# ---------------------------------------------------------------------------------------------------- the public rooms
def jacobean(k, key, long, holes, y0, y1):
    """The white strapwork of the D deck rooms."""
    panels(IVORY, IVORY, 1.25)(k, key, long, holes, y0, y1)
    if k.fine:
        for a, b in free(long, holes):
            n = max(1, int((b-a)/1.25))
            for i in range(n+1):
                x = min(max(a+(b-a)*i/n, a+.1), b-.1)
                k.box(x-.09, y0+.99, 0, x+.09, y1-.34, .05, IVORY, 'b')
                k.box(x-.035, y0+1.7, .05, x+.035, y0+1.77, .075, IVORY, 'b')


def strap_ceiling(k, x0, z0, x1, z1, y, step=2.15):
    """Low ribs in squares with a rose where they cross."""
    rows = []
    for x in np.arange(x0+step/2, x1, step):
        rows.append((x-.05, y-.05, z0, x+.05, y, z1))
    for z in np.arange(z0+step/2, z1, step):
        rows.append((x0, y-.05, z-.05, x1, y, z+.05))
    k.boxes(rows, IVORY, 'u')


def reception(k):
    """At the foot of the stairs: white Jacobean panels, a dark carpet, cane chairs and palms, a tapestry facing whoever comes down."""
    shell(k, 'reception', IVORY, 'carpet', None, jacobean)
    x0, z0, x1, z1, y0, y1 = ROOMS['reception']
    a, _, b, w = WELL
    for r in ((x0, z0, a, z1), (b, z0, x1, z1), (a, z0, b, -w), (a, w, b, z1)):
        k.floor(*r, y1, IVORY, up=False)
    strap_ceiling(k, x0, z0, a, z1, y1)
    for s in (-1, 1):
        k.box(a, y1, min(s*w, s*(w+.05)), b, y1+.3, max(s*w, s*(w+.05)), IVORY)
    k.box(a-.05, y1, -w, a, y1+.3, w, IVORY)
    lifts(k, y0, y1)
    k.floor(a-.5, -2.2, WELL[1], 2.2, y0+.012, 'lino')
    # the casing of the second funnel, dressed as a wall, with the tapestry
    c0, c1, cw = 26.6, 32.0, 2.7
    k.box(c0, y0, -cw, c1, y1, cw, IVORY, 'du')
    for turn, x, z, l in ((90, c1, 0, 2*cw), (-90, c0, 0, 2*cw), (0, (c0+c1)/2, cw, c1-c0), (180, (c0+c1)/2, -cw, c1-c0)):
        with k.at(x, 0, z, turn):
            panels(IVORY, IVORY, 1.35)(k, '', l, [], y0, y1)
            if turn == 90:
                k.plate(rect(0, y0+.95, 3.5, 1.75), [], .05, .09, ('cloth', rgb(120, 104, 68)), edge=True)
                r = np.random.default_rng(6)
                for i in range(120 if k.fine else 0):       # a hunt in a wood, as far as wool can tell
                    u, v = r.uniform(-1.6, 1.6), r.uniform(1.05, 2.55)
                    tone = (rgb(70, 84, 48), rgb(96, 100, 60), rgb(150, 132, 88), rgb(110, 60, 44), rgb(64, 76, 88))[int(r.integers(5)) if v < 1.8 else int(r.integers(2))]
                    q = r.uniform(.05, .17)
                    p = [(u+q*math.cos(t)*(1.6 if v < 1.4 else 1), y0+v+q*math.sin(t)*.8, .092+i*1e-5) for t in np.arange(5)*1.2566]
                    k.poly(p, ('cloth', tone), n=(0, 0, 1))
                k.around(rect(0, y0+.95, 3.5, 1.75), .07, .05, .06, ('cloth', rgb(92, 56, 40)))
    for x in (27., 35.4, 39.6):
        for s in (-1, 1):
            k.tube([(x, y0, s*5.8), (x, y1, s*5.8)], .13, IVORY, 12 if k.fine else 6)
            k.lathe([(.2, y0), (.2, y0+.2), (.14, y0+.26)], 12 if k.fine else 6, IVORY, (x, 0, s*5.8), cap=False)
            k.lathe([(.14, y1-.3), (.24, y1-.06), (.24, y1)], 12 if k.fine else 6, IVORY, (x, 0, s*5.8), cap=False)
    for x in (25.9, 29.3, 33.4, 37.2, 40.4, 43.7, 48.9):
        for z in (-7.4, -4.4, 4.4, 7.4) if x < 41 else (-6.6, 6.6):
            ceiling_lamp(k, x, y1, z, .17)
    for i, (x, z) in enumerate(((36.4, -8.6), (25.6, 8.6), (36.4, 8.6), (49.4, -8.6), (49.4, 8.6), (32.6, 3.2), (32.6, -3.2))):
        palm(k, x, y0, z, 1.5, i)
    # a grand piano to starboard
    with k.at(46.8, y0, 6.8, -30):
        p = [(-.75, .7), (.75, .7), (.75, -.1), (.35, -.9), (-.1, -1.35), (-.6, -1.35), (-.75, -1.1)]
        k.slab(p, 1.0, ('oak', rgb(96, 60, 44)))
        k.sweep(p, [(0, .68), (0, 1.0)], ('oak', rgb(96, 60, 44)))
        k.box(-.7, .66, .68, .7, .74, .95, ('oak', rgb(96, 60, 44)))
        k.box(-.62, .742, .76, .62, .752, .94, IVORY)
        for x, z in ((-.65, .6), (.65, .6), (-.35, -1.1)):
            k.tube([(x, 0, z), (x, .68, z)], [.04, .07], ('oak', rgb(96, 60, 44)), 8)
        k.box(-.4, .42, 1.15, .4, .5, 1.45, ('cloth', rgb(70, 30, 30)))
        k.boxes([(-.36, 0, 1.18, -.31, .42, 1.23), (.31, 0, 1.18, .36, .42, 1.23), (-.36, 0, 1.38, -.31, .42, 1.43), (.31, 0, 1.38, .36, .42, 1.43)], OAK, 'd')


def saloon(k):
    """The first class dining saloon, the largest room afloat: white, alcoves along the sides, leaded windows lit from behind."""
    x0, z0, x1, z1, y0, y1 = ROOMS['saloon']
    fine = k.fine
    shell(k, 'saloon', IVORY, 'lino', IVORY, jacobean, tiles=6.)
    strap_ceiling(k, x0, z0, x1, z1, y1, 2.4)
    n = 7
    bay = (x1-x0)/n
    for i in range(n):
        xm = x0+bay*(i+.5)
        for s in (-1, 1):
            if i:                                           # a wing wall between two alcoves, a pillar at its end
                x = x0+bay*i
                k.box(x-.07, y0, min(s*10.7, s*z1), x+.07, y1, max(s*10.7, s*z1), IVORY, 'du')
                k.box(x-.17, y0, min(s*10.45, s*10.8), x+.17, y1, max(s*10.45, s*10.8), IVORY, 'du')
                k.box(x-.22, y1-.3, min(s*10.38, s*10.87), x+.22, y1-.12, max(s*10.38, s*10.87), IVORY)
            with k.at(xm, 0, s*(z1-.02), 180 if s > 0 else 0):
                for d in (-.95, .95):                       # leaded glass, two and two
                    o = arch(d, y0+.85, 1.35, 1.75, .45)
                    k.ngon(o, .03, DAY)
                    k.around(o, .09, 0, .1, IVORY)
                    k.box(d-.02, y0+.85, .03, d+.02, y0+2.6, .05, IRON)
                    if fine:
                        for q in range(1, 6):
                            k.box(d-.67, y0+.85+.27*q, .03, d+.67, y0+.862+.27*q, .04, IRON, 'b')
                        for q in (-.45, -.22, .22, .45):
                            k.box(d+q-.006, y0+.85, .03, d+q+.006, y0+2.35, .04, IRON, 'b')
    for i in range(n):                                      # pillars down the room
        x = x0+bay*i+bay*.5
        for z in (-7.2, -2.6, 2.6, 7.2):
            m = 12 if fine else 6
            k.tube([(x, y0+.9, z), (x, y1-.28, z)], [.13, .115], IVORY, m)
            k.box(x-.19, y0, z-.19, x+.19, y0+.9, z+.19, IVORY, 'd', bevel=.02)
            k.lathe([(.12, y1-.32), (.22, y1-.08), (.22, y1)], m, IVORY, (x, 0, z), cap=False)
        for z in (-9., -4.9, 0, 4.9, 9.):
            if fine or z in (-4.9, 4.9):
                ceiling_lamp(k, x0+bay*(i+.5), y1, z, .16)
    for z in (-4.8, 0, 4.8):                                # sideboards at the after end
        with k.at(x0+.02, y0, z, 90):
            k.box(-1.3, 0, .05, 1.3, .95, .62, OAK, 'd')
            k.box(-1.35, .95, .02, 1.35, 1.0, .66, OAK)
            k.box(-1.2, 1.0, .05, 1.2, 1.9, .1, OAK)
            k.ngon(rect(0, 1.1, 2.1, .7), .104, (G, rgb(150, 160, 162)))
            for q in (-.8, -.3, .2, .7) if fine else ():
                k.lathe([(.12, 1.0), (.14, 1.04), (.05, 1.1), (.09, 1.2), (.02, 1.32)], 10, 'chrome', (q, 0, .34))
    TABLES.clear()
    r = np.random.default_rng(24)
    for i in range(n):
        x = x0+bay*(i+.5)
        for z, seats in ((-11.9, 4), (-9.0, 6), (-4.9, 6), (0., 8), (4.9, 6), (9.0, 6), (11.9, 4)):
            if i == n-1 and abs(z) in (4.9,) or i == 0 and abs(z) < 5.5:
                continue
            TABLES.append((x+r.uniform(-.05, .05), y0, z, 0 if seats != 4 else 90, seats))


def lounge(k):
    """The lounge, in the manner of Versailles: carved oak, a raised ceiling, bay windows with leaded glass, a marble chimney-piece, bookcase."""
    x0, z0, x1, z1, y0, y1 = ROOMS['lounge']
    fine = k.fine

    def dress(k, key, long, holes, y0, y1):
        if key in ('port', 'stbd'):
            cx = (x0+x1)/2
            holes = holes+[((b-cx)*(1 if key == 'port' else -1), 1.75, 2.3) for b in BAYS]
        panels(OAK, PALE, 1.0, carve=BRONZE)(k, key, long, holes, y0, y1)
    shell(k, 'lounge', OAK, 'carpet', None, dress)
    top = 19.15                                             # the middle of the ceiling goes up into a raised roof
    a, b, w = x0+1.0, x1-1.2, 5.9
    for r in ((x0, z0, x1, -w), (x0, w, x1, z1), (x0, -w, a, w), (b, -w, x1, w)):
        k.floor(*r, y1, IVORY, up=False)
    ring = [(a, -w), (b, -w), (b, w), (a, w)]
    q = np.array(ring+ring[:1], float)
    inner = np.array([(a+.7, -w+.7), (b-.7, -w+.7), (b-.7, w-.7), (a+.7, w-.7), (a+.7, -w+.7)])
    g = [[(p[0], y1, p[1]), (p[0], y1+.3, p[1]), (.6*p[0]+.4*i[0], y1+.62, .6*p[1]+.4*i[1]), (i[0], top, i[1])] for p, i in zip(q, inner)]
    k.sheet(g, IVORY, two=True, smooth=False)
    k.floor(a+.7, -w+.7, b-.7, w-.7, top, IVORY, up=False)
    k.line([(p[0], y1+.0, p[1]) for p in ring], .16, OAK, .08, closed=True)
    k.line([(p[0], top-.02, p[1]) for p in inner[:-1]], .12, BRONZE, .04, closed=True)
    cx = (a+b)/2
    n = 32 if fine else 14                                  # an oval of plaster round the great lamp
    t = np.linspace(0, 2*math.pi, n+1)
    for f, m in ((1., IVORY), (.72, BRONZE)):
        k.line(np.stack([cx+4.6*f*np.cos(t), 0*t+top-.02, 2.9*f*np.sin(t)], 1), .09, m, .05)
    n = 16 if fine else 8
    for r, y in ((.95, top-.42), (.72, top-.62), (.42, top-.82)):                                # tiers of cut glass
        k.lathe([(r, y), (r*.92, y-.16)], n, GLOW, (cx, 0, 0), cap=False)
        k.lathe([(r*1.04, y), (r*1.04, y+.03)], n, BRONZE, (cx, 0, 0), cap=False)
    k.lathe([(.03, top-1.12), (.16, top-1.04), (.2, top-.94)], 10, GLOW, (cx, 0, 0))
    k.tube([(cx, top-1., 0), (cx, top, 0)], .03, BRONZE, 6)
    for x in BAYS:                                          # windows
        for s in (-1, 1):
            with k.at(x, y0, s*(z1-.0), 180 if s > 0 else 0):
                o = arch(0, .5, 1.6, 1.78, .5)
                k.ngon(o, .03, DAY)
                k.around(o, .1, 0, .09, OAK)
                k.box(-.86, .4, 0, .86, .5, .28, OAK, 'b')
                for q in (-.4, 0, .4):
                    k.box(q-.02, .5, .03, q+.02, 2.2, .055, OAK, 'b')
                k.box(-.8, 1.5, .03, .8, 1.54, .055, OAK, 'b')
                if fine:
                    for q in np.arange(.62, 1.5, .16):
                        k.box(-.8, q, .03, .8, q+.01, .037, IRON, 'b')
                    k.ngon(disc(0, 1.86, .16, 14), .035, ('port', rgb(150, 60, 50)))
                    for q in (-1, 1):                       # curtains
                        k.sheet([[(q*(.62+.075*i), .08, .1+.05*(i % 2)), (q*(.7+.05*i), 2.2, .1+.05*(i % 2))] for i in range(5)],
                                ('cloth', rgb(60, 82, 62)), two=True)
    for x in (x0+4.2, x1-4.2):                              # oak columns by the raised part
        for s in (-1, 1):
            k.box(x-.17, y0, s*(w+.1)-.17, x+.17, y1, s*(w+.1)+.17, OAK, 'du')
            k.box(x-.22, y1-.35, s*(w+.1)-.22, x+.22, y1-.12, s*(w+.1)+.22, BRONZE)
    with k.at(x1-.02, y0, 0, -90):                          # the chimney-piece, a bronze huntress on it, a glass above
        k.box(-1.25, 0, 0, -.7, 1.1, .4, (G, rgb(206, 200, 190)), 'db')
        k.box(.7, 0, 0, 1.25, 1.1, .4, (G, rgb(206, 200, 190)), 'db')
        k.box(-1.25, .85, 0, 1.25, 1.1, .4, (G, rgb(206, 200, 190)), 'b')
        k.box(-1.35, 1.1, 0, 1.35, 1.17, .48, (G, rgb(214, 208, 198)), 'b')
        k.box(-.7, 0, .02, .7, .85, .04, (G, rgb(20, 18, 18)))
        k.box(-.45, .12, .06, .45, .3, .3, IRON)
        k.box(-.38, .3, .08, .38, .42, .26, 'coals')
        k.ngon(rect(0, 1.3, 2.0, 1.0), .05, (G, rgb(168, 176, 176)))
        k.around(rect(0, 1.3, 2.0, 1.0), .08, 0, .1, BRONZE)
        k.tube([(0, 1.17, .26), (.02, 1.4, .28), (0, 1.55, .27)], [.05, .06, .04], BRONZE, 7)
        k.lathe([(0, 1.55), (.045, 1.6), (0, 1.67)], 7, BRONZE, (0, 0, .27))
        k.tube([(0, 1.5, .28), (.14, 1.58, .3), (.06, 1.7, .28)], .015, BRONZE, 5)
        for s in (-1, 1):
            sconce(k, s*1.65, 1.75)
    with k.at(x0+.02, y0, 0, 90):                           # the bookcase
        k.box(-1.9, 0, 0, 1.9, 2.35, .42, OAK, 'db')
        for i in range(4):
            x = -1.42+.95*i
            k.ngon(rect(x, .55, .84, 1.6), .424, (G, rgb(30, 24, 20)))
            r = np.random.default_rng(i)
            for j in range(4 if fine else 0):
                q = x-.4
                while q < x+.36:
                    d, h = r.uniform(.03, .06), r.uniform(.24, .33)
                    k.box(q, .57+.4*j, .425, q+d*.92, .57+.4*j+h, .435, (G, (rgb(96, 40, 34), rgb(40, 58, 48), rgb(110, 84, 50), rgb(36, 42, 66))[r.integers(4)]), 'b')
                    q += d
            k.around(rect(x, .55, .84, 1.6), .05, .42, .03, BRONZE)
    CHAIRS.clear()
    r = np.random.default_rng(9)
    for i, x in enumerate(np.linspace(x0+2.4, x1-2.6, 5)):
        for z in (-7.4, -3.6, 0., 3.6, 7.4):
            if z == 0. and i in (0, 4) or z == -7.4 and i == 4:
                continue
            CHAIRS.append(('tea', x, y0, z, 0))
            for q in range(4 if abs(z) < 7 else 2):
                t = q*90+45+r.uniform(-14, 14) if abs(z) < 7 else (90 if q else -90)+r.uniform(-10, 10)
                CHAIRS.append(('chair_'+'aabc'[int(r.integers(4))], x+.85*math.sin(math.radians(t)), y0, z+.85*math.cos(math.radians(t)), t+180))
    for x in (x0+4.2, x1-4.2):
        for s in (-1, 1):
            palm(k, x, y0, s*(w-.5), 1.3, int(x*3))


def corridor(k):
    """From the staircase along the funnel's casing to the lounge."""
    shell(k, 'corridor', IVORY, 'carpet', IVORY, panels(IVORY, IVORY, 1.3))
    x0, z0, x1, z1, y0, y1 = ROOMS['corridor']
    for x in (28., 31.2, 34.4):
        ceiling_lamp(k, x, y1, (z0+z1)/2, .14)
    for x in (29.6, 33.):
        with k.at(x, y0, z0, 0):
            stateroom_door(k, 0, 'A %d' % (int(x)+4))
    gates(k, 4, 5, m=OAK, sill='carpet')


def stateroom_door(k, x, word):
    k.box(x-.42, 0, 0, x+.42, 2.0, .03, OAK, 'b')
    k.around(rect(x, 0, .84, 2.0), .08, 0, .05, IVORY)
    k.around(rect(x, 1.1, .56, .7), .03, .03, .015, PALE)
    k.around(rect(x, .2, .56, .7), .03, .03, .015, PALE)
    k.box(x+.3, .98, .03, x+.36, 1.04, .08, BRONZE)
    if k.fine:
        k.letters(word, x, 1.86, .03, .06, BRONZE, deep=.004, lift=.001)


def vestibule(k):
    """The first class entrance on D deck: iron gates, a tiled floor, a sideboard for the stewards."""
    shell(k, 'vestibule', IVORY, 'lino', IVORY, jacobean)
    x0, z0, x1, z1, y0, y1 = ROOMS['vestibule']
    ceiling_lamp(k, (x0+x1)/2, y1, -11.6, .2)
    gates(k, 6, 7, sill='lino')
    for s in (-1, 1):                                       # the wrought gates stand open
        with k.at(33.9+s*.97, y0, -9.62, 90):
            q = np.linspace(.05, .8, 7 if k.fine else 3)
            k.bars(np.stack([q, 0*q, 0*q], 1), np.stack([q, 0*q+2., 0*q], 1), .02, IRON, up=(0, 0, 1))
            k.bars([(.04, y, 0) for y in (.05, 1., 2.)], [(.82, y, 0) for y in (.05, 1., 2.)], .035, IRON)
    with k.at(33.9, y0, -13.78, 0):                         # the shell door, swung in
        k.box(-1.02, .0, .05, -.98, 2.0, .95, (HP, WHITE))


def marconi(k):
    """The wireless room: a green table with key, tuner and magnetic detector, two clocks, the discharger behind a partition."""
    x0, z0, x1, z1, y0, y1 = ROOMS['marconi']
    fine = k.fine
    shell(k, 'marconi', IVORY, 'teak', IVORY, None)
    for x in np.arange(x0+.4, x1, .55) if fine else ():     # tongue and groove
        for z in (z0+.004, z1-.004):
            if not (57.6 < x < 58.7 and z < -4):
                k.box(x-.006, y0, z-.004, x+.006, y1, z+.004, (G, rgb(196, 190, 174)), 'du')
    gates(k, 10)
    ceiling_lamp(k, 58.4, y1, -3.4, .14)
    ceiling_lamp(k, 55.7, y1, -3.4, .1)
    k.box(56.5, y0, z0, 56.56, y1, -4.2, IVORY, 'du')       # the silent room: a partition with a window and a way round it
    k.box(56.5, y0, -4.2, 56.56, y0+1., z1, IVORY, 'du')
    k.box(56.5, y0+1.75, -4.2, 56.56, y1, z1, IVORY, 'u')
    k.box(56.49, y0+1., -2.98, 56.57, y0+1.75, -2.9, IVORY)
    with k.at(58.5, y0, z1, 180):                           # the operator's table along the inner wall
        k.box(-1.55, .72, 0, 1.55, .76, .78, (G, rgb(44, 74, 60)))
        k.box(-1.57, .69, 0, 1.57, .75, .8, OAK)
        for x in (-1.45, 1.45):
            k.box(x-.05, 0, .06, x+.05, .7, .72, OAK, 'd')
        # magnetic detector: two boxwood pulleys and the moving wire band
        k.box(-1.3, .76, .12, -.62, .92, .42, OAK)
        for x in (-1.16, -.76):
            with k.at(x, .94, .27):
                k.lathe([(.1, 0), (.1, .02), (0, .025)], 14 if fine else 7, (G, rgb(206, 170, 110)))
        k.line([(-1.16, .96, .17), (-.76, .96, .17)], .012, BRONZE)
        k.line([(-1.16, .96, .37), (-.76, .96, .37)], .012, BRONZE)
        # multiple tuner: a tall box with dials
        k.box(-.45, .76, .1, .1, 1.18, .4, OAK)
        for x in (-.33, -.17, 0):
            k.around(disc(x, 1.02, .055, 12), .012, .4, .01, BRONZE)
            k.ngon(disc(x, 1.02, .055, 12), .402, IVORY)
            k.lathe([(.02, 0), (.02, .05)], 7, IRON, (x, .88, .42))
        # the key, headphones, message forms, a lamp, pneumatic tube
        k.box(.36, .76, .42, .56, .79, .56, (G, rgb(30, 28, 28)))
        k.box(.38, .82, .48, .56, .835, .5, BRONZE)
        k.lathe([(.022, .82), (.026, .86), (0, .865)], 8, IRON, (.38, 0, .49))
        k.box(.68, .76, .3, .92, .775, .6, IVORY)
        k.box(.7, .775, .32, .9, .777, .5, (G, rgb(210, 204, 180)))
        t = np.linspace(0, math.pi, 9)
        k.tube(np.stack([.2+.09*np.cos(t), .8+.13*np.sin(t), .45+0*t], 1), .01, IRON, 5)
        for x in (.11, .29):
            k.lathe([(.035, 0), (.035, .025)], 9, IRON, (x, .78, .45))
        k.lathe([(.09, .76), (.02, .78), (.015, 1.05)], 9, BRONZE, (1.15, 0, .3), cap=False)
        k.lathe([(.12, 1.03), (.05, 1.15)], 10, ('port', rgb(150, 220, 160)), (1.15, 0, .3), cap=False)
        k.tube([(1.42, 0, .08), (1.42, 2.2, .08)], .05, BRONZE, 9)
        for x, h, m in ((-.3, 2, 40), (.12, 11, 40)):       # ship's time and New York's
            k.ngon(disc(x, 1.72, .13, 18), .05, IVORY)
            k.around(disc(x, 1.72, .13, 18), .03, 0, .06, BRONZE)
            for a, l in ((90-30*(h+m/60), .07), (90-6*m, .1)):
                k.bars([(x, 1.72, .055)], [(x+l*math.cos(math.radians(a)), 1.72+l*math.sin(math.radians(a)), .055)], .012, IRON, .005, up=(0, 0, 1))
        k.box(-1.3, 1.35, .0, -.62, 1.7, .03, IVORY)        # switchboard
        k.boxes([(-1.24+.15*i, 1.42, .03, -1.18+.15*i, 1.56, .07) for i in range(4)], BRONZE)
        for i in range(3 if fine else 0):                   # messages on a hook
            k.box(.6+.02*i, 1.3-.02*i, .01+.004*i, .82+.02*i, 1.6-.02*i, .012+.004*i, (G, rgb(222, 214, 186)))
    with k.at(58.2, y0, -3.35, 160):
        saloon_chair(k)
    with k.at(55.7, y0, -2.35, 0):                          # the rotary discharger, condensers, transformer
        k.box(-.6, 0, -.35, .6, .3, .35, OAK, 'd')
        with k.at(-.1, .62, 0, 0, 90):
            k.lathe([(.05, -.2), (.3, -.02), (.3, .02), (.05, .2)], 16 if fine else 8, BRONZE)
            for i in range(8):
                a = i*math.pi/4
                k.bars([(.3*math.cos(a), 0, .3*math.sin(a))], [(.36*math.cos(a), 0, .36*math.sin(a))], .035, 'steel')
        k.box(.3, .3, -.2, .56, .85, .2, (G, rgb(40, 60, 52)))
        for i in range(6):
            k.lathe([(.05, .3), (.05, .7), (.02, .74)], 8, (G, rgb(196, 206, 204)), (-.5+.0*i, 0, -.3+.12*i))
        k.lathe([(.1, .85), (.1, 1.2)], 12, 'copper', (.43, 0, 0))
        k.tube([(.43, 1.2, 0), (.43, 1.7, 0), (0, 2.2, .1)], .015, 'copper', 5)


def companion(k):
    """The plain stairs behind the reception room, down to the working passage on E deck."""
    white = (G, rgb(232, 230, 220))
    x0, z0, x1, z1, y0, y1 = ROOMS['companion']
    (xa, ya), (xb, yb) = STEPS
    gates(k, 11)
    rows, _, _ = sides('companion')
    for key, at, long, holes in rows:
        with k.at(*at):
            low = yb if key in ('port', 'fore', 'stbd') else y0
            if key == 'fore':                               # over the lobby's ceiling only
                k.wall(-long/2, 6.7, long/2, y1, 0, white, (), .1)
                k.wall(-long/2+1.8, yb, long/2, 6.7, 0, white, (), .1)
                continue
            k.wall(-long/2, low, long/2, y1, 0, white, [rect(x, y0, w, h) for x, w, h in holes], .1, open_=True)
    k.floor(x0, z0, xa, z1, y0, 'planks')
    k.floor(xa, -10.3, x1, z1, y0, 'planks')
    k.floor(x0, z0, x1, z1, y1, white, up=False)
    n = 15 if k.fine else 6
    i = np.arange(n)
    d, h = (xb-xa)/n, (ya-yb)/n
    k.boxes(np.stack([xa+d*i, ya-h*(i+1)-.04, 0*i+z0+.02, xa+d*(i+1)+.03, ya-h*(i+1), 0*i-10.32], 1), (G, TEAKB))
    k.sheet([[(xa, ya-.3, z) for z in (z0, -10.3)], [(xb, yb-.05, z) for z in (z0, -10.3)]], white, two=True, smooth=False)
    k.rail([(xa, ya, -10.34), (xb, yb, -10.34)], .92, (G, TEAKB), 1., 2, .03, .03)
    k.rail([(xa, ya, -10.28), (x1, ya, -10.28)], .95, (G, TEAKB), 1., 3, .03, .03)
    ceiling_lamp(k, 38.6, y1, -10.8, .12)


def bulkhead_lamp(k, x, y, z):
    """A bulb in a wire cage."""
    k.lathe([(.05, y-.17), (.07, y-.1), (.05, y-.02)], 8, BULB, (x, 0, z))
    k.lathe([(.08, y-.03), (.08, y)], 8, BRONZE, (x, 0, z), cap=False)
    if k.fine:
        for a in range(4):
            q = a*math.pi/4
            k.line([(x+.08*math.cos(q), y-.02, z+.08*math.sin(q)), (x+.08*math.cos(q), y-.18, z+.08*math.sin(q)), (x-.08*math.cos(q), y-.18, z-.08*math.sin(q)), (x-.08*math.cos(q), y-.02, z-.08*math.sin(q))], .008, 'steel')


def passage(k):
    """The working passage on E deck that the crew called Scotland Road; third class walk here too. White enamel, pipes, a steel deck."""
    x0, z0, x1, z1, y0, y1 = ROOMS['passage']
    white = (HP, rgb(224, 222, 212))

    def dress(k, key, long, holes, a, b):
        for p, q in free(long, holes, .05):
            k.box(p, y0, 0, q, y0+1.1, .012, (G, rgb(150, 116, 74)), 'b') if key in ('port', 'stbd') else None
            k.box(p, y0+1.1, 0, q, y0+1.14, .02, (G, rgb(90, 64, 40)), 'b')
        for x, w, h in holes:
            k.around(rect(x, y0, w, h), .07, 0, .04, (G, rgb(210, 206, 194)))
    shell(k, 'passage', white, REDLEAD, white, dress)
    for x in np.arange(x0+1.5, x1, 3.2):                    # frames, lamps between them
        k.box(x-.05, y1-.16, z0, x+.05, y1, z1, white, 'u')
        if k.fine and not 42.7 < x < 45.8:
            k.box(x-.05, y0, z0, x+.05, y1, z0+.09, white, 'b')
    for i, x in enumerate(np.arange(x0+3.1, x1, 6.4)):
        bulkhead_lamp(k, x, y1, -7.05)
    for z, r, c in ((-6.42, .09, white), (-6.62, .06, (G, rgb(170, 60, 40))), (-6.78, .045, white), (-8.08, .05, (G, rgb(60, 80, 60))), (-8.18, .03, BRONZE)):      # pipes overhead
        k.tube([(x0, y1-.2, z), (x1, y1-.2, z)], r, c, 8 if k.fine else 4, cap=False)
    doors = [(x, s) for x in np.arange(x0+2.3, x1-2, 4.1) for s in (-1, 1)]
    for i, (x, s) in enumerate(doors):
        if s < 0 and 5.6 < x < 9.6 or s < 0 and x > 41.5 or s > 0 and 37.4 < x < 40.4:
            continue
        with k.at(x, y0, z0 if s < 0 else z1, 0 if s < 0 else 180):
            k.box(-.4, .1, 0, .4, 1.95, .03, (G, rgb(206, 200, 184)), 'b')
            k.around(rect(0, .1, .8, 1.85), .06, 0, .045, white)
            k.box(.28, 1., .03, .34, 1.05, .09, BRONZE)
            if k.fine:
                word = ('STEWARDS', 'POTATO ROOM', 'COOKS', 'E 107', 'LINEN', 'E 111', 'BAKERS', 'E 115')[i % 8]
                k.letters(word, 0, 1.62, .03, .055, (G, BLACK), wide=.7, deep=.003, lift=.001)
    gates(k, 13, 14, 15, m=white, sill=REDLEAD)
    with k.at(39.4+.35, y0, z1, 180):
        k.letters('FIREMEN ONLY', -.2, 2.03, .02, .06, (G, rgb(150, 30, 24)), deep=.003, lift=.001)
    shell(k, 'lobby', white, REDLEAD, white, None)
    bulkhead_lamp(k, 44.6, y1, -10.2)
    k.box(46.1, y0, -11.9, 46.5, y0+.5, -9., OAK, 'd')      # a bench


def cabin(k):
    """A cabin for four in the third class: two bunks a side, a wash-stand, a glass, lifebelts on top, one round window."""
    x0, z0, x1, z1, y0, y1 = ROOMS['cabin']
    white, wood, iron = (G, rgb(236, 234, 226)), (G, rgb(168, 120, 72)), (G, rgb(214, 212, 204))
    fine = k.fine
    shell(k, 'cabin', white, 'planks', white, None)
    for x in np.arange(x0+.35, x1, .35) if fine else ():
        k.box(x-.005, y0, z0+.0, x+.005, y1, z0+.006, (G, rgb(190, 186, 174)), 'du')
    for s, x in ((-1, x0), (1, x1)):
        a, b = sorted((x, x-s*.72))
        for y in (.42, 1.42):
            k.box(a, y0+y-.06, z0+.35, b, y0+y, z0+2.3, iron)
            k.box(a+.03, y0+y, z0+.4, b-.03, y0+y+.13, z0+2.25, ('cloth', rgb(222, 218, 204)), 'd', bevel=.04)
            k.box(a+.02, y0+y+.05, z0+.38, b-.02, y0+y+.15, z0+1.65, ('cloth', rgb(150, 40, 40) if y < 1 else rgb(60, 70, 100)), 'd', bevel=.03)
            k.box(a+.12, y0+y+.13, z0+1.85, b-.12, y0+y+.24, z0+2.2, ('cloth', rgb(238, 236, 228)), bevel=.05)
            k.box(b-.03 if s < 0 else a, y0+y, z0+.35, b if s < 0 else a+.03, y0+y+.2, z0+2.3, wood)
        for z in (z0+.35, z0+2.3):
            for q in (a+.03, b-.03):
                k.bars([(q, y0, z)], [(q, y0+1.9, z)], .045, iron)
        if fine:                                            # the ladder, and lifebelts of cork
            k.bars([(b if s < 0 else a, y0, z0+2.36)], [(b if s < 0 else a, y0+1.5, z0+2.36)], .035, wood)
            for i in range(2):
                c = (a+b)/2
                k.boxes([(c-.28+.15*j, y0+y1-y0-.42, z0+.6+.8*i, c-.16+.15*j, y1-.3, z0+1.0+.8*i) for j in range(4)], ('cloth', rgb(214, 206, 180)))
    with k.at((x0+x1)/2, y0, z0, 0):                        # wash-stand under the port
        k.box(-.32, 0, 0, .32, .8, .3, wood, 'd')
        k.box(-.36, .8, 0, .36, .84, .36, IVORY)
        k.lathe([(.1, .74), (.17, .845), (.19, .85)], 12, IVORY, (0, 0, .19), cap=False)
        k.ngon(rect(0, 1.0, .4, .42), .012, (G, rgb(170, 180, 182)))
        k.around(rect(0, 1.0, .4, .42), .03, 0, .03, wood)
        k.ngon(disc(0, 1.8, .15, 14), .02, ('port', rgb(150, 164, 176)))
        k.around(disc(0, 1.8, .15, 14), .05, 0, .05, BRONZE)
        if fine:
            k.lathe([(.05, .84), (.07, .92), (.03, 1.0), (.045, 1.04)], 9, IVORY, (.26, 0, .16))
            k.box(-.36, .55, .3, .36, .57, .33, BRONZE)
            k.box(-.14, .2, .31, .14, .56, .325, ('cloth', rgb(236, 234, 226)))
    bulkhead_lamp(k, (x0+x1)/2, y1, -11.)
    r = np.random.default_rng(3)
    for i, (x, z) in enumerate(((x0+.4, z1-.6), (x1-.45, z1-.75))):
        k.box(x-.3, y0, z-.42, x+.3, y0+.42, z+.42, (G, (rgb(104, 70, 42), rgb(72, 58, 44))[i]))
        k.boxes([(x-.31, y0+.0, z-.25, x+.31, y0+.43, z-.2), (x-.31, y0, z+.2, x+.31, y0+.43, z+.25)], (G, rgb(60, 40, 26)))
        k.box(x-.25, y0+.43, z-.2, x+.1, y0+.55, z+.15, ('cloth', rgb(int(r.integers(80, 150)), 90, 80)), bevel=.04)
    for z in (-9., -8.8, -8.62) if fine else ():            # coats on hooks
        k.box(x1-.14, y0+.75, z-.09, x1-.03, y0+1.75, z+.08, ('cloth', rgb(48, 46, 44) if z < -8.9 else rgb(84, 72, 54)), bevel=.04)


# ---------------------------------------------------------------------------------------------------- the stokehold
def boiler(k, seed=0):
    """One end of a double-ended boiler, 15 ft 9 in across: three furnaces, smoke box above, gauges. The front looks to z; 6.1 m deep."""
    fine = k.fine
    R, n = 2.4, 36 if fine else 14
    dark, face = SOOTY, (HP, rgb(66, 62, 60))
    a = np.linspace(0, 2*math.pi, n+1)
    ring = [[(r*math.cos(q), r*math.sin(q), z) for r, z in ((R, -6.1), (R, -.12), (R-.12, 0))] for q in a]
    k.sheet(ring, dark, around=True, flip=False)
    holes = [disc(x, y, .56, 18 if fine else 8) for x, y in ((-1.42, -.62), (0, -1.12), (1.42, -.62))]
    k.plate(disc(0, 0, R-.12, n), holes, -.3, 0, face, reveal=IRON, open_=True)
    r = np.random.default_rng(seed)
    if fine:                                                # rivets in a ring, stays
        q = np.arange(60)*2*math.pi/60
        c = np.stack([(R-.24)*np.cos(q), (R-.24)*np.sin(q), 0*q], 1)
        k.boxes(np.c_[c-(.025, .025, 0), c+(.025, .025, .025)], face, 'b')
        q = [(x, y) for x in np.arange(-1.5, 1.6, .5) for y in (.05, .3) if abs(x) < 1.7]
        k.boxes([(x-.05, y-.05, 0, x+.05, y+.05, .05) for x, y in q], face, 'b')
    for i, h in enumerate(holes):
        x, y = h.c
        k.around(h, .09, 0, .1, IRON)
        k.box(x-.56, y-.08, -.26, x+.56, y-.03, .12, IRON)  # the dead plate, coals above it, ashes glowing under it
        k.ngon(disc(x, y, .55, 18 if fine else 8), -.28, 'coals')
        open_ = r.random() < .45
        if open_:
            with k.at(x-.5, y+.24, .1, -105):               # the door swung back
                k.box(0, -.3, -.03, .98, .28, .03, IRON)
        else:
            k.box(x-.5, y-.02, .02, x+.5, y+.5, .09, IRON, 'b')
            if fine:
                k.boxes([(x-.4+.12*j, y+.14, .09, x-.36+.12*j, y+.17, .095) for j in range(7)], 'coals', 'b')
                k.box(x-.06, y+.22, .09, x+.2, y+.26, .15, 'steel')
        k.boxes([(x-.42+.17*j, y-.46, -.12, x-.37+.17*j, y-.1, -.06) for j in range(6)], IRON)                       # ash pit bars
    k.box(-1.6, .62, 0, 1.6, 1.55, .32, face, 'b', bevel=.05)                                                        # smoke box with its doors
    for x in (-1.05, 0, 1.05):
        k.box(x-.48, .7, .32, x+.48, 1.46, .36, IRON, 'b')
        k.box(x+.34, 1.04, .36, x+.42, 1.12, .42, 'steel')
    for x in (-1.9, 1.9):                                   # gauge glasses
        k.tube([(x*.98, .3, .1), (x*.98, .95, .1)], .03, BRONZE, 6)
    k.ngon(disc(1.72, 1.16, .13, 14), .1, IVORY)
    k.around(disc(1.72, 1.16, .13, 14), .03, 0, .12, BRONZE)
    k.sheet([[(-1.6, 1.55, .3), (-1.35, 4.9, -.7)], [(1.6, 1.55, .3), (1.35, 4.9, -.7)]], dark, two=True, smooth=False)   # the uptake
    for s in (-1, 1):
        k.sheet([[(s*1.6, 1.55, .3), (s*1.35, 4.9, -.7)], [(s*1.6, 1.55, -1.), (s*1.35, 4.9, -2.4)]], dark, two=True, smooth=False)


def stokehold(k):
    """Between two rows of boilers: steel floor plates, coal from the bunkers at the sides, barrows, slices and rakes, the telegraph."""
    x0, z0, x1, z1, y0, y1 = ROOMS['stokehold']
    fine = k.fine
    a, b = 38.1, 44.1                                       # the aisle
    for key, at, long, _ in sides('stokehold')[0]:
        with k.at(*at):
            k.wall(-long/2, y0, long/2, y1, 0, SOOTY, (), .1)
            for x in np.arange(-long/2+.6, long/2, 1.2) if fine else ():
                k.box(x-.05, y0, 0, x+.05, y1, .16, SOOTY, 'b')
    k.floor(x0, z0, x1, z1, y0, STEEL)
    for r in ((x0, z0, 38.2, z1), (43.9, z0, x1, z1), (38.2, z0, 43.9, -6.05), (38.2, -1.9, 43.9, z1)):
        k.floor(*r, y1, SOOTY, up=False)
    for x in np.arange(x0+1., x1, 1.9):                     # beams
        if not a-.2 < x < b:
            k.box(x-.07, y1-.3, z0, x+.07, y1, z1, SOOTY, 'u')
    BOILERS.clear()
    for i, z in enumerate((-9.6, -4.8, 0., 4.8, 9.6)):
        up = .32 if abs(z) > 9 else 0.
        BOILERS.append((a, y0+2.62+up, z, 90, i))
        BOILERS.append((b, y0+2.62+up, z, -90, i+5))
        for x in (a-1.2, a-4.6, b+1.2, b+4.6):              # cradles
            k.box(x-.15, y0, z-1.5, x+.15, y0+.75+up, z+1.5, SOOTY, 'd')
    r = np.random.default_rng(12)
    for s in (-1, 1):                                       # bunker doors and the coal that has run out of them
        with k.at((a+b)/2, y0, s*z1, 180 if s > 0 else 0):
            for x in (-1.3, 1.3):
                k.ngon(rect(x, 0, 1.1, 1.2), .012, (G, rgb(8, 8, 8)))
                k.around(rect(x, 0, 1.1, 1.2), .1, 0, .08, IRON)
                k.box(x-.6, 1.25, .02, x+.6, 2.3, .07, IRON)
                heap(k, x, 0, .75, 1.0, .62, int(r.integers(99)))
    for z, x in ((-7.2, 40.6), (2.4, 41.6), (7.4, 40.8)):
        heap(k, x, y0, z, .8, .38, int(z*7)+60)
    for x, z, t in ((40.2, 4.6, 20), (42.1, -8.3, 160), (41., 9.2, 80)):
        with k.at(x, y0, z, t):                             # a barrow
            k.sheet([[(-.3, .3, -.45), (-.42, .72, -.55)], [(.3, .3, -.45), (.42, .72, -.55)], [(.3, .3, .3), (.42, .72, .5)], [(-.3, .3, .3), (-.42, .72, .5)], [(-.3, .3, -.45), (-.42, .72, -.55)]], IRON, two=True, smooth=False)
            k.box(-.3, .29, -.45, .3, .31, .3, IRON)
            for q in (-.34, .34):
                k.bars([(q, .5, .4)], [(q, .62, 1.15)], .045, (G, TEAKB))
                k.bars([(q*.8, .3, .2)], [(q*.8, 0, .3)], .04, IRON)
            with k.at(0, .2, -.5, 0, 0, 90):
                k.lathe([(0, -.05), (.2, -.05), (.2, .05), (0, .05)], 12 if fine else 6, IRON)
            heap(k, 0, .32, -.05, .36, .4, 5)
    for i in range(10 if fine else 0):                      # slices, rakes, shovels against the boilers
        z = r.choice((-7.2, -2.4, 2.4, 7.2))+r.uniform(-.25, .25)
        s = r.choice((-1, 1))
        x = (a if s < 0 else b)
        k.bars([(x-s*.75, y0, z)], [(x-s*.02, y0+2.5, z+.1)], .03, 'steel')
        k.box(x-s*.75-.12, y0, z-.1, x-s*.75+.12, y0+.03, z+.1, 'steel')
    with k.at((a+b)/2+1.3, y0+2.2, z1-.12, 180):            # Kilroy's stoking indicator, the stokehold telegraph
        k.ngon(disc(0, 0, .24, 18), .05, IVORY)
        k.around(disc(0, 0, .24, 18), .05, -.05, .12, BRONZE)
        k.letters('3', 0, -.1, .05, .2, (G, BLACK), deep=.004, lift=.001)
    for s in (-1, 1):                                       # trunks for the forced draught, steam pipes
        k.tube([((a+b)/2+s*2.1, y1-.5, z0), ((a+b)/2+s*2.1, y1-.5, z1)]if s > 0 else [((a+b)/2+2.1, y1-1.3, z0), ((a+b)/2+2.1, y1-1.3, z1)], .3 if s > 0 else .14, (HP, rgb(120, 116, 110)), 12 if fine else 6, cap=False)
    k.tube([(a-.6, y0+5.75, z0), (a-.6, y0+5.75, z1)], .19, (HP, rgb(150, 146, 138)), 12 if fine else 6, cap=False)
    k.tube([(b+.6, y0+5.75, z0), (b+.6, y0+5.75, z1)], .19, (HP, rgb(150, 146, 138)), 12 if fine else 6, cap=False)
    for z in (-10.8, 1.6, 6.6, 10.8):
        k.bars([((a+b)/2, y1, z)], [((a+b)/2, y1-3.4, z)], .03, IRON)
        bulkhead_lamp(k, (a+b)/2, y1-3.4, z)


def heap(k, x, y, z, r, h, seed):
    """Coal: lumps on a low cone."""
    g = np.random.default_rng(seed)
    n = 11 if k.fine else 6
    k.lathe([(r, y), (r*.55, y+h*.5), (0, y+h*.92)], n, (G, rgb(20, 20, 22)), (x, 0, z), cap=False)
    for i in range(26 if k.fine else 5):
        q, f = g.uniform(0, 6.28), g.random()**.6
        s = g.uniform(.05, .13)*(.5+r*.5)
        with k.at(x+r*f*1.1*math.cos(q), y+h*(1-f)*.95+s*.3, z+r*f*1.1*math.sin(q), g.uniform(0, 360), g.uniform(-40, 40), g.uniform(-40, 40)):
            k.box(-s, -s*.7, -s*.8, s, s*.7, s*.8, (G, rgb(26, 26, 28)))


def shaft(k):
    """The firemen's way down: four steep ladders of grating in a steel trunk, open below."""
    x0, z0, x1, z1, y0, y1 = ROOMS['shaft']
    top = F['e']
    for key, at, long, holes in sides('shaft')[0]:
        with k.at(*at):
            h = [rect(38.675-(x0+x1)/2, top, .95, 1.95)] if key == 'port' else []
            k.wall(-long/2, y0, long/2, y1, 0, STEEL, h, .1, open_=True)
    k.floor(x0, z0, x1, z1, y1, STEEL, up=False)
    grate = (G, rgb(72, 72, 74))

    def landing(xa, xb, y, zs=(z0, z1)):
        k.boxes([(xa, y-.05, z, xb, y, z+.035) for z in np.arange(zs[0]+.05, zs[1], .11 if k.fine else .4)], grate)
        k.boxes([(xa, y-.1, zs[0], xa+.06, y, zs[1]), (xb-.06, y-.1, zs[0], xb, y, zs[1])], grate)
    landing(x0, SA, top)
    landing(SB, x1, 1.0)
    landing(x0, SA, -2.3)
    landing(SB, x1, -5.6)
    for (xa, ya, z), (xb, yb, _) in SHAFT:
        n = 13 if k.fine else 5
        i = np.arange(1, n)
        x, y = xa+(xb-xa)*i/n, ya+(yb-ya)*i/n
        k.boxes(np.stack([x-.12, y-.02, 0*x+z-.78, x+.12, y+.01, 0*x+z+.78], 1), grate)
        for s in (-1, 1):
            k.bars([(xa, ya-.05, z+s*.8)], [(xb, yb-.05, z+s*.8)], .05, grate, .16)
            k.rail([(xa, ya, z+s*.8), (xb, yb, z+s*.8)], .9, 'steel', 1.1, 2, .02, .02)
    for y in (-2.3,):
        k.rail([(x0+.05, y, z0+.05), (x0+.05, y, z1-.05)], .95, 'steel', 1.2, 2, .02, .02)
    for y in (1., -5.6):
        k.rail([(x1-.05, y, z0+.05), (x1-.05, y, z1-.05)], .95, 'steel', 1.2, 2, .02, .02)
    for y in (F['e']+2.35, 1.0+2.4):
        bulkhead_lamp(k, 41., y if y < y1 else y1, -4.)
        k.box(38.2, min(y, y1)-.02, -4.05, 41.1, min(y, y1)+.02, -3.95, IRON)


# name: (build, arguments, how far it is seen (blocks), dim?)
DRAWN = {
    'ship_stair_boat': (staircase, dict(level='boat'), 34, 0), 'ship_stair_a': (staircase, dict(level='a'), 34, 0), 'ship_stair_b': (staircase, dict(level='b'), 22, 0),
    'ship_stair_c': (staircase, dict(level='c'), 22, 0), 'ship_reception': (reception, {}, 24, 0), 'ship_saloon': (saloon, {}, 26, 0), 'ship_lounge': (lounge, {}, 24, 0),
    'ship_corridor': (corridor, {}, 18, 0), 'ship_vestibule': (vestibule, {}, 40, 0), 'ship_marconi': (marconi, {}, 24, 0), 'ship_companion': (companion, {}, 16, 1),
    'ship_passage': (passage, {}, 20, 1), 'ship_cabin': (cabin, {}, 12, 1), 'ship_stokehold': (stokehold, {}, 20, 2), 'ship_shaft': (shaft, {}, 16, 2),
}
SMALL = {
    'ship_table_4': (dining, dict(seats=4), 13, 0), 'ship_table_6': (dining, dict(seats=6), 14, 0), 'ship_table_8': (dining, dict(seats=8), 14, 0), 'ship_tea': (tea_table, {}, 12, 0),
    'ship_chair_a': (armchair, {}, 13, 0), 'ship_chair_b': (armchair, dict(colour=1), 13, 0), 'ship_chair_c': (armchair, dict(colour=2), 13, 0), 'ship_wicker': (wicker, {}, 12, 0),
    'ship_boiler': (boiler, {}, 20, 2), 'ship_boiler_b': (boiler, dict(seed=4), 20, 2),
}
FAR = 34                                                    # nothing of the inside is drawn from further off (blocks)


def furniture():
    """(name, x, y, z, turn) of all that is set down in the rooms."""
    from kit import Kit
    k = Kit(False)                                          # the rooms know where they want it
    saloon(k), lounge(k), stokehold(k)
    out = [(f'ship_table_{n}', x, y, z, t) for x, y, z, t, n in TABLES]
    out += [('ship_'+n, x, y, z, t) for n, x, y, z, t in CHAIRS]
    out += [('ship_boiler' if i % 2 else 'ship_boiler_b', x, y, z, t) for x, y, z, t, i in BOILERS]
    y = F['d']
    for x, z in ((34.6, -7.2), (30., -7.), (30., 7.), (35.4, 7.2), (38.6, 6.4), (35.8, 3.4), (35.8, -3.4), (48.8, -5.8), (27.6, 7.4)):
        out.append(('ship_tea', x, y, z, 0))
        for t in (30, 150, 270):
            out.append(('ship_wicker', x+.8*math.sin(math.radians(t)), y, z+.8*math.cos(math.radians(t)), t+180))
    return out


def lights():
    """Lamps that really shed light: (x, y, z, reach in metres, colour, strength). Most of the brightness inside is in the shader."""
    warm, fire = (1., .80, .52), (1., .34, .08)
    out = [(43.7, F['boat']+2.6, 0, 9., warm, 1.2), (43.7, F['a']+2.3, -6.5, 7., warm, .9), (43.7, F['a']+2.3, 6.5, 7., warm, .9), (39.3, F['b']+2.2, 0, 6., warm, .8), (39.3, F['c']+2.2, 0, 6., warm, .8)]
    out += [(x, F['a']+2.6, z, 8., warm, .8) for x in (10., 19.) for z in (-4., 4.)]
    out += [(x, F['d']+2.6, z, 8.5, warm, .7) for x in (1., 9.5, 18.) for z in (-6., 6.)]+[(35.6, F['d']+2.6, z, 8., warm, .8) for z in (-6., 6.)]
    out += [(x, F['e']+2.2, -7.05, 6., warm, .8) for x in np.arange(-4.9, 46., 6.4)]+[(7.8, F['e']+2.2, -11., 4., warm, .9), (58., 20.9, -3.4, 5., warm, .9)]
    out += [(41.1+s*2.2, F['tank']+1.5, z, 6.5, fire, 1.5) for z in (-9.6, -4.8, 0, 4.8, 9.6) for s in (-1, 1)]
    return out


# ---------------------------------------------------------------------------------------------------- what the game stands on
def floors():
    """Strips (a, b, half width, thickness) in her frame."""
    out = []
    x0, x1, x2, w = WELL
    for level in ('boat', 'a', 'b', 'c'):
        a, z0, b, z1, y, _ = ROOMS['stair_'+level]
        out += [((a, y, 0), (x0, y, 0), z1, .25), ((x2, y, 0), (b, y, 0), z1, .25)]
        out += [((x0, y, s*(w+z1)/2), (x2, y, s*(w+z1)/2), (z1-w)/2, .25) for s in (-1, 1)]
    for lo, hi in (('a', 'boat'), ('b', 'a'), ('c', 'b'), ('d', 'c')):
        y0, y1 = F[lo], F[hi]
        ym = (y0+y1)/2
        out += [((x0, y0, 0), (x1, ym, 0), 1.75, .22), (((x1+x2)/2, ym, -w), ((x1+x2)/2, ym, w), (x2-x1)/2, .22)]
        out += [((x1, ym, s*2.9), (x0, y1, s*2.9), .92, .22) for s in (-1, 1)]
    for n in ('reception', 'corridor', 'lounge', 'vestibule', 'saloon', 'marconi', 'passage', 'lobby', 'cabin', 'stokehold'):
        a, z0, b, z1, y, _ = ROOMS[n]
        out.append(((a, y, (z0+z1)/2), (b, y, (z0+z1)/2), (z1-z0)/2, .25))
    for a, z0, b, z1, y, _ in GATES:
        if b > a:
            out.append(((a, y, (z0+z1)/2), (b, y, (z0+z1)/2), (z1-z0)/2, .25))
    (xa, ya), (xb, yb) = STEPS
    out += [((37.4, ya, -10.8), (xa, ya, -10.8), 1.3, .25), ((xa, ya, -9.9), (42.5, ya, -9.9), .4, .2), ((xa, ya, -11.2), (xb, yb, -11.2), .9, .25)]
    out += [(a, b, .8, .15) for a, b in SHAFT]
    out += [(((38.2+SA)/2, y, -6.05), ((38.2+SA)/2, y, -1.9), (SA-38.2)/2, .1) for y in (F['e'], -2.3)]+[(((SB+43.9)/2, y, -6.05), ((SB+43.9)/2, y, -1.9), (43.9-SB)/2, .1) for y in (1.0, -5.6)]
    return out


def inner_solids():
    """Things in the rooms one cannot walk through: (x0, z0, x1, z1, y0, y1)."""
    x0, x1, x2, w = WELL
    out = []
    for lo, hi in (('a', 'boat'), ('b', 'a'), ('c', 'b'), ('d', 'c')):
        y0, y1 = F[lo], F[hi]
        ym = (y0+y1)/2
        out += [(x2, -w, x2+.12, w, ym, y1), (x2, -2.7, 48., 2.7, y0, y1-.3)]
        out += [(x0+.1, s*1.88-.05, x1, s*1.88+.05, y0, ym+.95) for s in (-1, 1)]                 # between the middle flight and the side ones
    for level in ('boat', 'a', 'b', 'c'):
        y = F[level]
        out += [(x0, s*(w+.06)-.05, x2, s*(w+.06)+.05, y-.3, y+.95) for s in (-1, 1)]
    out += [(x2, -w, x2+.12, w, F['boat'], 20.9)]
    d = F['d']
    out += [(26.6, -2.7, 32., 2.7, d, 9.9), (45.7, 5.6, 47.9, 8., d, d+1.)]
    n = 7
    s0, _, s1, z1 = ROOMS['saloon'][:4]
    for i in range(1, n):
        x = s0+(s1-s0)*i/n
        out += [(x-.12, min(s*10.45, s*z1), x+.12, max(s*10.45, s*z1), d, 9.9) for s in (-1, 1)]
    for i in range(n):
        x = s0+(s1-s0)*(i+.5)/n
        out += [(x-.18, z-.18, x+.18, z+.18, d, 9.9) for z in (-7.2, -2.6, 2.6, 7.2)]
    out += [(s0, z-1.35, s0+.68, z+1.35, d, d+1.9) for z in (-4.8, 0, 4.8)]
    a = F['a']
    lx0, _, lx1, _ = ROOMS['lounge'][:4]
    out += [(lx1-.5, -1.35, lx1, 1.35, a, a+1.2), (lx0, -1.9, lx0+.45, 1.9, a, a+2.3)]+[(x-.2, s*6.-.2, x+.2, s*6.+.2, a, 18.2) for x in (lx0+4.2, lx1-4.2) for s in (-1, 1)]
    m = 18.86
    out += [(56.5, -5.25, 56.56, -4.2, m, 21.1), (56.5, -3.0, 56.56, -1.7, m, 21.1), (56.95, -2.5, 60.1, -1.7, m, m+.8), (55.1, -2.7, 56.3, -2., m, m+.9)]
    e = F['e']
    out += [(6.4, -12.85, 7.12, -10.9, e, e+1.5), (8.48, -12.85, 9.2, -10.9, e, e+1.5), (7.45, -13.2, 8.15, -12.85, e, e+.85), (6.4, -9.5, 7.1, -8.62, e, e+.45), (46.1, -11.9, 46.5, -9., e, e+.5)]
    out += [(38.9, -10.35, 42.5, -10.27, e, F['d']+.95)]
    t = F['tank']
    for s, x in ((-1, 38.1), (1, 44.1)):
        out += [(min(x, x+s*6.1), z-2.35, max(x, x+s*6.1), z+2.35, t, t+5.) for z in (-9.6, -4.8, 0., 4.8, 9.6)]
    for (xa, ya, z), (xb, yb, _) in SHAFT[::2]:             # the space between the ladders is railed off
        out.append((xa, -4.03, xb, -3.92, yb, ya+.95))
    return out


def hollow():
    """Boxes that are not solid: (x0, z0, x1, z1, y0, y1)."""
    out = [tuple(r) for r in ROOMS.values()]
    out += [(a, z0, b, z1, y, y+h) for a, z0, b, z1, y, h in GATES]
    out += [(WELL[0], -WELL[3], WELL[2], WELL[3], F['d'], 20.9), (38.9, -12.1, 42.5, -10.3, F['e'], 9.9), (38.2, -6.05, 43.9, -1.9, F['tank'], 6.7)]
    return out


def whole(k):
    """For the stage: every room where it belongs."""
    for n, (b, a, _, _) in DRAWN.items():
        b(k, **a)
    for n, x, y, z, t in furniture():
        with k.at(x, y, z, t):
            b, a, *_ = SMALL[n]
            b(k, **a)


def aboard(k):
    with k.at(0, 9.2, 0):
        whole(k)


aboard.opts = dict(ground=False, reach=1.2)
aboard.flags = 0x2800
