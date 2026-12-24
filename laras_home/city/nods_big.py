"""Yards, gardens and odd houses with a plot of their own. nods.py gives each its ground and stands it there.

Metres (kit.py); the street lies at z = 0 and the plot behind it (z < 0) unless said otherwise. Every model has a skirt
that goes a little into the ground, for the ground is never quite level.
"""
import math
from random import Random

import numpy as np

from kit import disc, pointed, rect, rgb
from masonry import statue
from oddments import (BLACK, C, CREAM, DEAL, G, OAK, RED, W, WHITE, YELLOW, balloon, bucket, case, chair, crow, door, horn, ink, ladder, loft, rail, shelf, shoe, table, tuft,
                      window)

STONE, SAND, TIMBER = ('limestone', rgb(255, 255, 255)), ('sandstone', rgb(255, 255, 255)), ('boards', rgb(196, 186, 170))
DEEP = 1.4                                                  # how far walls go down


def walls(k, x0, z0, x1, z1, h, m, holes=(), y=-DEEP, thick=.2):
    """Four outer walls. holes: (side, Hole) with side 0 front, 1 right, 2 back, 3 left; x of a hole counts from the wall's middle."""
    cx, cz, w, d = (x0+x1)/2, (z0+z1)/2, (x1-x0)/2, (z1-z0)/2
    for side, a, b in ((0, w, d), (1, d, w), (2, w, d), (3, d, w)):
        with k.at(cx, 0, cz, side*90):
            k.wall(-a, y, a, h, b, m, [o for s, o in holes if s == side], thick, open_=True)


def on(k, x0, z0, x1, z1, side):
    """The frame of one wall's outside, x from its middle."""
    a = ((x1-x0)/2, (z1-z0)/2)
    return k.at((x0+x1)/2, 0, (z0+z1)/2, side*90), a[1] if side % 2 == 0 else a[0]


CELL = 1.75


def paths(nx, nz, seed):
    """Which walls of a grid stand: a labyrinth with a few loops and a clearing in the middle. [(x0, z0, x1, z1)] in cells."""
    r = Random(seed)
    right, up = [[True]*nz for _ in range(nx)], [[True]*nz for _ in range(nx)]
    seen, stack = {(0, 0)}, [(0, 0)]
    while stack:
        i, j = stack[-1]
        way = [(a, b) for a, b in ((i+1, j), (i-1, j), (i, j+1), (i, j-1)) if 0 <= a < nx and 0 <= b < nz and (a, b) not in seen]
        if not way:
            stack.pop()
            continue
        a, b = r.choice(way)
        if a != i:
            right[min(a, i)][j] = False
        else:
            up[i][min(b, j)] = False
        seen.add((a, b))
        stack.append((a, b))
    for _ in range(nx*nz//14):
        right[r.randrange(nx-1)][r.randrange(nz)] = False
    cx, cz = nx//2, nz//2
    for i in (cx-1, cx):
        for j in (cz-1, cz):
            if i == cx-1:
                right[i][j] = False
            if j == cz-1:
                up[i][j] = False
    out = []
    for i in range(nx-1):                                   # runs of one direction are one hedge
        j = 0
        while j < nz:
            j1 = j
            while j1 < nz and right[i][j1]:
                j1 += 1
            if j1 > j:
                out.append((i+1, j, i+1, j1))
            j = j1+1
    for j in range(nz-1):
        i = 0
        while i < nx:
            i1 = i
            while i1 < nx and up[i1][j]:
                i1 += 1
            if i1 > i:
                out.append((i, j+1, i1, j+1))
            i = i1+1
    gate = nx//2
    out += [(0, 0, 0, nz), (nx, 0, nx, nz), (0, 0, nx, 0), (0, nz, gate, nz), (gate+1, nz, nx, nz)]
    return out, gate


def maze(k, nx=10, nz=12, seed=237):
    """Hedges above a man's head; the way in is at the front."""
    rows, gate = paths(nx, nz, seed)
    x0, z0, h, t = -nx*CELL/2, -nz*CELL-1.2, 2.15, .30
    for a, b, c, d in rows:
        k.box(x0+a*CELL-t, -DEEP, z0+b*CELL-t, x0+c*CELL+t, h, z0+d*CELL+t, 'hedge', 'd')
    gx = x0+(gate+.5)*CELL
    for s in (-1, 1):                                       # a stone ball on either side of the way in
        k.box(gx+s*1.35-.24, -DEEP, -1.0, gx+s*1.35+.24, .9, -.52, SAND, bevel=.02)
        k.box(gx+s*1.35-.3, .9, -1.06, gx+s*1.35+.3, .98, -.46, SAND)
        k.lathe([(.05, .98), (.08, 1.04), (.2, 1.16), (.22, 1.26), (.2, 1.36), (.08, 1.46), (0, 1.48)], 12 if k.fine else 6, SAND, (gx+s*1.35, 0, -.76), cap=False)
    with k.at(x0+(nx//2)*CELL, 0, z0+(nz//2)*CELL):         # a bench where the middle is
        k.box(-.7, .38, -.2, .7, .46, .2, SAND, bevel=.015)
        for x in (-.5, .5):
            k.box(x-.1, -.3, -.15, x+.1, .38, .15, SAND, 'u')


def tricycle(k):
    red, chrome = (G, rgb(170, 28, 24)), 'chrome'

    def tyre(x, y, z, r, w=.03):
        with k.at(x, y, z, 0, 0, 90):
            n = 18 if k.fine else 8
            k.lathe([(r*.8, -w/2), (r, -w/2), (r*1.02, 0), (r, w/2), (r*.8, w/2)], n, ink(26, 26, 28), cap=False)
            for s in (-1, 1):
                k.lathe([(0, s*w*.3), (r*.82, s*w*.3)][::s], n, (G, WHITE), cap=False)
    tyre(0, .2, .26, .2)
    for s in (-1, 1):
        tyre(s*.21, .12, -.24, .12)
        k.box(min(s*.03, s*.09), .185, .24, max(s*.03, s*.09), .2, .3, ink(30, 30, 30))
        k.tube([(0, .52, .17), (s*.1, .56, .13), (s*.2, .56, .05)], .011, chrome, 6)
        k.tube([(s*.16, .56, .08), (s*.21, .56, .04)], .016, ink(235, 235, 235), 6)
        k.tube([(s*.035, .2, .26), (s*.035, .4, .21)], .011, chrome, 5)
    k.tube([(-.21, .12, -.24), (.21, .12, -.24)], .012, chrome, 5)
    k.tube([(0, .4, .21), (0, .53, .165)], .014, red, 6)
    k.tube([(0, .4, .2), (0, .32, .02), (0, .16, -.16), (0, .13, -.24)], .02, red, 8)
    loft(k, [(0, .36, -.16, .1, .012), (0, .365, -.09, .1, .02), (0, .37, .0, .06, .018), (0, .37, .06, .03, .012)], ink(230, 226, 216), 10)
    k.tube([(0, .24, -.06), (0, .36, -.07)], .013, chrome, 5)
    k.box(-.2, .17, -.33, .2, .185, -.17, red)


def carpet(k, w=1.5, h=2.2):
    """Over a rail to be beaten: six-sided loops in brown, orange and red. Its fold is at y = 1.5."""
    base, line, mid = (C, rgb(196, 84, 32)), (C, rgb(74, 40, 30)), (C, rgb(158, 28, 30))
    k.rail([(-1.1, 0, 0), (1.1, 0, 0)], 1.5, 'steel', 2.2, 1, .025, .03)
    for s in (1, -1):
        long = 1.25 if s > 0 else h-1.3
        k.box(-w/2, 1.5-long, min(s*.03, s*.045), w/2, 1.54, max(s*.03, s*.045), base)
        if s < 0 and not k.fine:
            continue
        with k.at(0, 0, 0, 0 if s > 0 else 180):
            u = .19
            for j in range(-1, 8):
                for i in range(-5, 6):
                    x, y = i*u*1.5, 1.62-j*u*1.732-(u*.866 if i % 2 else 0)
                    if not (-w/2+u < x < w/2-u and 1.5-long+u*.9 < y < 1.5-u*.8):
                        continue
                    for q, m, z in ((.96, line, .047), (.72, base, .049), (.42, mid, .051)):
                        k.ngon(disc(x, y, u*q, 6), z, m)
    k.box(-w/2, 1.52, -.045, w/2, 1.55, .045, base)


def stilt_house(k, drop=4.6, run=17.):
    """Stands at sea: y = 0 is its floor; the jetty runs from it to the shore at z = run. drop: down to the mud."""
    pale, trim, roof = ('boards', rgb(226, 222, 208)), (G, rgb(92, 128, 140)), ('slate', rgb(170, 176, 182))
    for x in (-3.2, 0, 3.2):
        for z in (-2.7, 2.7):
            k.tube([(x, -drop-1.5, z), (x, -.2, z)], .14, ('bark', rgb(150, 140, 126)), 8 if k.fine else 5)
        k.bars([(x, -drop+.8, -2.7)], [(x, -.5, 2.7)], .09, TIMBER)
    k.bars([(-3.2, -drop+.8, 2.7), (0, -.5, 2.7)], [(0, -.5, 2.7), (3.2, -drop+.8, 2.7)], .09, TIMBER)
    k.box(-4.4, -.28, -3.4, 4.4, 0, 4.0, 'planks')          # the deck
    hx, z0, z1, h = 3.1, -2.9, 1.7, 2.6
    holes = [(0, rect(-1.55, .75, 1.3, 1.35)), (0, rect(1.55, .75, 1.3, 1.35)), (1, rect(0, .7, 2.6, 1.5)), (3, rect(0, .7, 2.6, 1.5))]
    walls(k, -hx, z0, hx, z1, h, pale, y=0.)
    for s, o in holes:                                      # wide low windows all round: one lives here for the light
        f, d = on(k, -hx, z0, hx, z1, s)
        with f, k.at(o.c[0], o.lo[1], 0):
            window(k, o.w, o.h, d, bars=(3 if o.w > 2 else 2, 2), frame=trim)
    with k.at(0, 0, 0):
        door(k, .8, 2., z1, trim)
    k.gable(-hx, hx, z0, z1, h, 1.5, roof, .5, pale, .12)
    k.box(1.5, h+.4, -1.3, 1.95, h+2.1, -.85, 'brick_red')
    rail(k, [(-4.3, 0, 3.9), (-.8, 0, 3.9)], .9, trim)
    rail(k, [(.8, 0, 3.9), (4.3, 0, 3.9), (4.3, 0, -3.3), (-4.3, 0, -3.3), (-4.3, 0, 3.9)], .9, trim)
    with k.at(-2.6, 0, 2.7, 30):                            # a dog's bowl, a chair, lights round the door
        chair(k, ink(232, 230, 220), 'fold')
    with k.at(1.9, 0, 2.3):
        k.lathe([(.13, 0), (.15, .06), (.13, .06), (.11, .02), (0, .021)], 12, (G, RED))
    p = [(x, 2.36+.16*abs(math.sin(x*1.6)), z1+.12) for x in np.linspace(-hx, hx, 18 if k.fine else 7)]
    for q in p:
        k.lathe([(1e-3, 0), (.03, .03), (1e-3, .07)], 5, ('lamp', rgb(255, 214, 140)), q, cap=False)
    k.line(p, .012, ink(40, 40, 40))
    n = int(run-4)                                          # the jetty
    k.box(-.75, -.2, 4., .75, -.08, run, 'planks')
    for i in range(0, n, 3):
        for s in (-1, 1):
            k.tube([(s*.72, -drop*(1-.75*i/n)-1.2, 5.5+i), (s*.72, .35 if i % 2 else -.05, 5.5+i)], .075, ('bark', rgb(150, 140, 126)), 6 if k.fine else 4)
    k.line([(.72, .3, z) for z in np.arange(4.2, run, 3.)], .03, (C, rgb(196, 176, 130)))


def letter_box(k):
    """On a post, with a little flag."""
    red = (G, rgb(168, 34, 30))
    k.box(-.045, -.5, -.045, .045, 1.02, .045, TIMBER)
    k.box(-.04, .8, -.04, .04, .86, .22, TIMBER)
    k.box(-.13, 1.02, -.2, .13, 1.14, .24, red, 'u')
    t = np.linspace(0, math.pi, 9 if k.fine else 5)
    g = np.array([np.stack([.13*np.cos(t), 1.14+.13*np.sin(t), np.full(len(t), z)], 1) for z in (-.2, .24)])
    k.sheet(g, red, flip=True)
    for z, s in ((.24, 1), (-.2, -1)):
        p = [(x, y, z) for x, y, _ in g[0]]
        k.poly(p if s > 0 else p[::-1], red)
    k.box(-.09, 1.15, .24, .09, 1.165, .246, ink(30, 24, 22), 'b')
    k.box(.13, 1.08, -.05, .142, 1.36, -.03, (G, WHITE))
    k.box(.13, 1.28, -.05, .142, 1.36, .07, (G, YELLOW))


def little_house(k):
    """One and a half floors, a porch, a picket fence. The plot is 10 x 12 m."""
    body, trim, roof = ('boards', rgb(206, 214, 170)), (G, WHITE), ('tiles', rgb(255, 255, 255))
    x0, x1, z0, z1, h = -2.9, 2.9, -10.2, -4.6, 2.9
    walls(k, x0, z0, x1, z1, h, body)
    k.box(x0-.05, -DEEP, z0-.05, x1+.05, .35, z1+.05, 'brick_red', 'd')
    r = 2.6                                                 # gable to the street
    for z, s in ((z1, 1), (z0, -1)):
        p = [(x0, h, z), (x1, h, z), (0, h+r, z)]
        k.poly(p if s > 0 else p[::-1], body)
    for s in (-1, 1):
        a = [(s*(x1+.35), h-.35*r/x1, z1+.45), (s*(x1+.35), h-.35*r/x1, z0-.35), (0, h+r, z0-.35), (0, h+r, z1+.45)]
        k.poly(a if s > 0 else a[::-1], roof)
        b = [(x, y-.09, z) for x, y, z in a]
        k.poly(b[::-1] if s > 0 else b, trim)
        k.bars([(s*(x1+.35), h-.35*r/x1-.04, z1+.45)], [(0, h+r-.04, z1+.45)], .06, trim, .16)
    with k.at(0, h+.45, 0):
        window(k, .8, 1.05, z1, bars=(2, 2), frame=trim)
    with k.at(-1.75, .95, 0):
        window(k, 1.1, 1.4, z1, bars=(2, 2), frame=trim)
    with k.at(1.95, .95, 0):
        window(k, .7, 1.4, z1, bars=(1, 2), frame=trim)
    with k.at(.55, .35, 0):
        door(k, .85, 2., z1, (G, rgb(150, 44, 36)))
    for side in (1, 3):
        f, d = on(k, x0, z0, x1, z1, side)
        with f, k.at(0, .95, 0):
            window(k, 1., 1.4, d, frame=trim)
    k.box(x0, -.4, z1, x1, .35, z1+2., 'planks', 'b')      # the porch: two armchairs side by side
    k.boxes([(-.2, -.4, z1+2.+.28*i, 1.3, .35-.12*(i+1), z1+2.28+.28*i) for i in range(2)], 'planks', 'b')
    for x in (x0+.12, -.35, 1.45, x1-.12):
        k.box(x-.06, .35, z1+1.82, x+.06, h-.35, z1+1.94, trim)
    k.poly([(x0-.25, h-.45, z1+2.25), (x1+.25, h-.45, z1+2.25), (x1+.25, h+.12, z1), (x0-.25, h+.12, z1)], roof)
    k.poly([(x0-.25, h-.5, z1+2.25), (x0-.25, h+.06, z1), (x1+.25, h+.06, z1), (x1+.25, h-.5, z1+2.25)], trim)
    k.box(x0-.25, h-.52, z1+2.2, x1+.25, h-.42, z1+2.28, trim)
    for x, m in ((-2.2, (C, rgb(170, 74, 60))), (-1.1, (C, rgb(128, 150, 120)))):
        with k.at(x, .35, z1+.75, 4 if x < -2 else -5, scale=.95):
            chair(k, m, 'arm')
    with k.at(-1.65, .35, z1+.62):
        table(k, .3, .3, .5, OAK, round_=True)
    k.box(1.3, h+.5, -8.2, 1.85, h+3.3, -7.65, 'brick_red')
    k.box(1.24, h+3.3, -8.26, 1.91, h+3.42, -7.59, SAND)
    for x in np.arange(-4.8, 4.9, .19 if k.fine else .5):   # the fence
        if -.05 < x < 1.15:
            continue
        w = .045 if k.fine else .12
        k.box(x-w, -.35, -.17, x+w, .85, -.15, trim, 'd')
        k.poly([(x-w, .85, -.15), (x+w, .85, -.15), (x, .95, -.15)], trim)
    for a, b in ((-4.85, -.05), (1.15, 4.85)):
        for y in (.2, .62):
            k.box(a, y, -.21, b, y+.07, -.17, trim)
    for s in (-1, 1):
        k.box(s*4.85-.03, -.35, -11.8, s*4.85+.03, .85, -.17, trim)
    k.box(.1, -.3, -2.6, 1., .012, -.1, 'yorkstone', 'd')
    with k.at(-.35, 0, .02):
        letter_box(k)
    for x, z in ((-3.6, -1.2), (-2.4, -1.), (2.2, -1.1), (3.5, -1.3)):
        with k.at(x, 0, z):
            tuft(k, .3, .5, 12, ink(74, 112, 52), int(x*7)+30, ink(222, 90, 110) if x > 0 else ink(240, 210, 70))


def balloons(k, n=11):
    """A bunch that pulls at its knot at the origin."""
    tone = [rgb(200, 36, 32), rgb(240, 190, 40), rgb(40, 110, 180), rgb(60, 150, 80), rgb(230, 120, 40), rgb(200, 90, 150), rgb(120, 190, 220), rgb(236, 236, 228)]
    r = Random(9)
    for i in range(n):
        a, t = i*2.4, math.sqrt((i+.5)/n)
        d, y = .55*t, 2.15-.42*t*t+.2*r.random()
        k.line([(0, 0, 0), (d*math.cos(a), y, d*math.sin(a))], .006, ink(230, 230, 224))
        with k.at(d*math.cos(a), y, d*math.sin(a), 0, 14*t*math.sin(a), -14*t*math.cos(a)):
            balloon(k, (G, tone[i % 8]), .15+.02*r.random(), 0., 0.)


def guest_house(k):
    """Seven doors under one long low roof, a gravel court; the office at the near end."""
    body, trim, dark = ('stucco', rgb(214, 206, 186)), (G, rgb(196, 190, 172)), (G, rgb(64, 66, 58))
    n, w = 7, 3.1
    x0, x1, z0, z1, h = -n*w/2, n*w/2, -9., -4.6, 2.7
    walls(k, x0, z0, x1, z1, h, body)
    k.gable(x0, x1, z0, z1+1.2, h, .85, 'felt', .25, body, .14)
    k.box(x0-.2, -.6, z1, x1+.2, .12, z1+1.3, 'concrete', 'b')
    for i in range(n+1):
        k.box(x0+w*i-.05, .12, z1+1.12, x0+w*i+.05, h, z1+1.22, trim)
    for i in range(n):
        x = x0+w*(i+.5)
        with k.at(x-.75, .12, 0):
            door(k, .8, 1.95, z1, dark)
        if i < n-1:
            with k.at(x+.55, .95, 0):
                window(k, 1.1, 1.1, z1, bars=(2, 1), frame=trim)
        else:                                               # the last room: a small window, a rail with rings, no curtain on it
            with k.at(x+.55, 1.25, 0):
                window(k, .9, .8, z1, bars=(1, 1), frame=trim, lit=rgb(236, 240, 232))
                k.tube([(-.52, .72, z1+.075), (.52, .72, z1+.075)], .012, 'chrome', 6)
                t = np.linspace(0, 2*math.pi, 9)
                for j in range(9 if k.fine else 0):
                    q = -.42+.09*j+(.12 if j > 5 else 0)
                    k.tube([(q, .70+.028*math.sin(a), z1+.075+.028*math.cos(a)) for a in t], .004, 'chrome', 4, closed=True)
        k.lathe([(.05, 0), (.07, .05), (.02, .1)], 8, ('lamp', rgb(255, 220, 160)), (x-.75, 2.32, z1+.12))
    with k.at(x0+1.2, .12, z1+.7, 20):
        chair(k, ink(90, 110, 104), 'fold')
    k.box(x0-.5, -.4, .0-.6, x0-.3, 2.5, -.4, 'steel')      # the board by the road; its lamp works, two letters do not
    k.box(x0+1.3, -.4, -.6, x0+1.5, 2.5, -.4, 'steel')
    k.box(x0-.7, 1.5, -.62, x0+1.7, 2.9, -.38, (G, rgb(52, 60, 58)), bevel=.02)
    with k.at(x0+.5, 0, 0):
        k.letters('ROOMS', 0, 2.2, -.38, .42, (G, CREAM), deep=.02, neon=rgb(255, 80, 60))
        k.letters('VACANCIES', 0, 1.72, -.38, .2, (G, CREAM), deep=.02, neon=rgb(255, 80, 60))


def tall_house(k):
    """Three narrow floors of dark brick and a steep roof, alone on its rise; thirty steps lead up. The front at z = 0."""
    body, trim, roof = ('brick_dark', rgb(214, 206, 200)), (G, rgb(206, 200, 184)), ('slate', rgb(150, 150, 160))
    x0, x1, z0, z1, h = -3.2, 2.2, -7.5, 0., 7.6
    walls(k, x0, z0, x1, z1, h, body)
    for y in (3.9, h-.3):
        k.sweep([(x0, z1), (x1, z1), (x1, z0), (x0, z0)], [(0, y), (.1, y+.08), (.1, y+.2), (0, y+.24)], trim)
    q = [(x0-.35, z1+.35), (x1+.35, z1+.35), (x1+.35, z0-.35), (x0-.35, z0-.35)]
    top = [(-1.2, h+4.4, -2.4), (.2, h+4.4, -2.4), (.2, h+4.4, -5.), (-1.2, h+4.4, -5.)]
    for i in range(4):
        j = (i+1) % 4
        k.poly([(q[i][0], h, q[i][1]), (q[j][0], h, q[j][1]), top[j], top[i]], roof)
    k.poly(top, roof)
    k.slab(q, h-.02, trim, up=False)
    k.box(-3.6, -DEEP, -4.6, -3.2, 10.6, -3.8, 'brick_dark')
    k.box(-1.35, h, -.9, .35, h+2.2, .1, trim)              # a dormer
    k.poly([(-1.55, h+2.15, .3), (.55, h+2.15, .3), (-.5, h+3.1, .3)], trim)
    for a, b in (((-1.55, h+2.15, .3), (-.5, h+3.1, .3)), ((-.5, h+3.1, .3), (.55, h+2.15, .3))):
        k.poly([a, b, (b[0], b[1], -2.6), (a[0], a[1], -2.6)][::-1], roof)
    with k.at(-.5, h+.5, 0):
        window(k, .8, 1.3, .1, bars=(1, 2), frame=trim)
    for x in (-2.1, 1.1):
        with k.at(x, .9, 0):
            window(k, .85, 1.9, z1, bars=(1, 2), frame=trim)
    with k.at(1.1, 4.7, 0):
        window(k, .85, 1.8, z1, bars=(1, 2), frame=trim)
    with k.at(-2.1, 4.7, 0):                                # the one that is lit: a high-backed chair against the light
        window(k, .85, 1.8, z1, lit=rgb(255, 206, 130), bars=(1, 2), frame=trim)
        k.box(-.28, 0, z1+.012, .16, .75, z1+.02, ink(24, 20, 18), 'b')
        k.ngon(disc(-.06, .86, .15, 12), z1+.021, ink(24, 20, 18))
        k.bars([(-.34, 0, z1+.018), (.24, 0, z1+.018)], [(-.24, .5, z1+.018), (.3, .5, z1+.018)], .03, ink(24, 20, 18))
    with k.at(-.5, .5, 0):
        door(k, .95, 2.2, z1, ink(56, 40, 32))
    k.box(-1.9, -.8, z1, .9, .5, z1+1.6, 'sandstone', 'b')
    for x in (-1.75, .75):
        k.box(x-.07, .5, z1+1.4, x+.07, 3.1, z1+1.54, trim)
    k.box(-2.05, 3.1, z1, 1.05, 3.3, z1+1.75, trim)
    for i in range(4):
        k.box(-1.2, -.8, z1+1.6+.3*i, .2, .5-.13*(i+1), z1+1.9+.3*i, 'sandstone', 'b')


def mason_yard(k, seed=4):
    """A monumental mason's: rough slabs, kerbs and headstones in rows, a saw shed, a hoist. The plot is 13 x 11 m."""
    r = Random(seed)
    pale, grey, pink = ('limestone', rgb(255, 255, 250)), 'granite', ('granite', rgb(226, 170, 156))
    for s in (-1, 1):                                       # the yard's wall and its gate piers
        a, b = sorted((s*2.1, s*6.4))
        k.box(a, -DEEP, -.3, b, 1.25, 0, 'brick_red')
        k.box(a-.05, 1.25, -.36, b+.05, 1.36, .06, SAND)
        k.box(s*2.1-.28, -DEEP, -.44, s*2.1+.28, 1.8, .12, SAND, bevel=.02)
        k.box(s*2.1-.36, 1.8, -.52, s*2.1+.36, 1.94, .2, SAND)
        k.box(min(s*6.4, s*6.15), -DEEP, -10.8, max(s*6.4, s*6.15), 1.9, -.3, 'brick_red')
    k.box(-6.4, -DEEP, -10.8, 6.4, 2.4, -10.55, 'brick_red')
    for x, h, w, kind, m in ((-5.2, .95, .62, 0, pale), (-4.2, .8, .55, 1, pale), (-3.2, 1.05, .6, 0, grey), (3.1, .9, .6, 1, grey), (4.2, 1.1, .6, 0, pale), (5.2, .8, .7, 1, pink)):
        with k.at(x, 0, -1.6-.3*r.random(), r.uniform(-4, 4), -3):
            if kind:                                        # round-headed
                t = np.linspace(0, math.pi, 9)
                p = [(-w/2, 0), (w/2, 0)]+[(w/2*math.cos(a), h-w/2+w/2*math.sin(a)) for a in t]
                k.plate(p, [], -.05, .05, m, back=True, edge=True)
            else:
                k.box(-w/2, 0, -.05, w/2, h, .05, m, bevel=.02)
            k.box(-w*.65, -.3, -.16, w*.65, .1, .16, m, bevel=.01)
    for i in range(9):                                      # rough slabs leaning in a rack
        with k.at(-5.7+.17*i, 0, -5.2, 90, -8):
            k.box(-1.+.1*r.random(), 0, -.04, .95+.2*r.random(), 1.5+.5*r.random(), .05, (grey, pale, 'sandstone')[i % 3])
    k.box(-6., -.3, -6.4, -4., .1, -4.1, TIMBER)
    for i, (x, z) in enumerate(((-2.6, -8.7), (-1.5, -9.1), (4.9, -4.2))):
        with k.at(x, 0, z, r.uniform(0, 80)):
            k.box(-.5, -.2, -.35, .5, .55+.2*i, .35, (pale, SAND, grey)[i], bevel=.06)
    k.box(2.2, -.3, -10.5, 6.1, .06, -7.2, 'concrete', 'd')  # the shed over the saw
    for x in (2.3, 6.):
        for z in (-10.4, -7.3):
            k.box(x-.07, 0, z-.07, x+.07, 2.7 if z > -8 else 2.3, z+.07, TIMBER)
    k.poly([(2., 2.75, -6.9), (6.3, 2.75, -6.9), (6.3, 2.3, -10.6), (2., 2.3, -10.6)], ('corrugated', rgb(150, 140, 130)))
    k.poly([(2., 2.7, -6.9), (2., 2.25, -10.6), (6.3, 2.25, -10.6), (6.3, 2.7, -6.9)], ('corrugated', rgb(110, 104, 98)))
    k.box(3.2, 0, -9.4, 5.2, .75, -8.4, TIMBER)
    with k.at(4.2, 1.02, -8.9, 90):
        k.plate(disc(0, 0, .48, 24 if k.fine else 10), [], -.006, .006, 'alu', back=True, edge=True)
    k.box(3.5, .75, -9.3, 4.9, .95, -8.96, pale)
    k.bars([(-.9, 0, -4.6), (.9, 0, -4.6), (0, 0, -6.4)], [(0, 3.4, -5.3)]*3, .11, TIMBER)      # sheer legs
    k.line([(0, 3.35, -5.3), (0, 1.15, -5.3)], .025, 'steel')
    k.box(-.45, .55, -5.6, .45, 1.1, -5., grey, bevel=.03)
    k.box(-.6, -.2, -5.8, .6, .12, -4.8, TIMBER)


def black_slab(k):
    """One by four by nine."""
    u = .3
    k.box(-2*u, -.25, -u/2, 2*u, 9*u-.25, u/2, ink(5, 5, 7))


def bone(k):
    loft(k, [(0, .03, -.15, .028, .028), (0, .03, -.12, .02, .02), (0, .03, 0, .014, .014), (0, .03, .12, .02, .02), (0, .03, .15, .028, .028)], ink(226, 214, 188), 8)
    for s in (-1, 1):
        for q in (-1, 1):
            loft(k, [(q*.02, .03, s*.15-.02, .012, .012), (q*.024, .03, s*.15, .022, .024), (q*.02, .03, s*.15+.02, .012, .012)], ink(230, 220, 196), 6)


def stair_statues(k, n=34, wide=3.6):
    """Goes up towards z < 0 and ends in the air: the flight of a palace that burnt down. Thirty-four steps, twelve statues."""
    rise, tread = .165, .36
    top, long = n*rise, n*tread
    k.steps(-wide/2, wide/2, 0, 0, top, STONE, tread, n)
    for i in range(3):                                      # broad steps at the foot
        k.box(-wide/2-.7+.2*i, -.9, 0, wide/2+.7-.2*i, -.33+.165*(i+1)-.165, 1.2-.36*i, STONE, 'bd')
    m = 24
    for s in (-1, 1):                                       # the walls that carry it, broken off behind
        x = s*(wide/2+.35)
        p = [(0, -1.4), (0, .75), (long, top+.75), (long+.25, top-.2), (long-.15, top-1.6), (long-.9, top-2.2), (long-1.3, top-3.9), (long-2.1, top-4.4), (long-2.3, -1.4)]
        out = [(x-.35, *q) for q in p], [(x+.35, *q) for q in p]
        a, b = ([(u, y, -z) for u, z, y in side] for side in out)
        k.poly(b, SAND, n=(1., 0, 0))
        k.poly(a[::-1], SAND, n=(-1., 0, 0))
        for i in range(len(p)):
            j = (i+1) % len(p)
            k.poly([a[i], a[j], b[j], b[i]] if i else [a[0], a[1], b[1], b[0]], SAND) if i != len(p)-1 else None
        k.bars([(x, .78, 0)], [(x, top+.78, -long)], .84, STONE, .14)
        for i in range(6):
            t = (i+.35)/6
            with k.at(x, .82+t*top, -t*long, -s*90):
                k.box(-.36, -.25, -.36, .36, .55, .36, STONE, bevel=.03)
                statue(k, 0, .55, 0, (1.75, 1.9, 1.68, 1.8, 1.72, 1.85)[(i*5+s) % 6], STONE, arm=(i+s) % 3 != 0)
    k.poly([(-wide/2, -1.4, -long+2.3), (-wide/2, top-4.4, -long+2.1), (wide/2, top-4.4, -long+2.1), (wide/2, -1.4, -long+2.3)], 'rustic')
    k.poly([(-wide/2, top-.03, -long), (-wide/2, top-1.5, -long+.2), (wide/2, top-1.5, -long+.2), (wide/2, top-.03, -long)][::-1], 'rustic')
    k.poly([(-wide/2, top-4.4, -long+2.1), (-wide/2, top-1.5, -long+.2), (wide/2, top-1.5, -long+.2), (wide/2, top-4.4, -long+2.1)][::-1], 'rustic')
    q = np.random.default_rng(3)
    for i in range(m if k.fine else 6):                     # what fell off
        x, z, s = q.uniform(-4, 4), -long-q.uniform(.3, 4), q.uniform(.12, .4)
        with k.at(x, -.05, z, q.uniform(0, 90), q.uniform(-20, 20)):
            k.box(-s, -s*.4, -s*.7, s, s*.6, s*.7, (STONE, SAND)[i % 2])


def rose(k):
    k.tube([(0, .008, -.2), (.01, .012, -.05), (0, .02, .1)], .004, ink(50, 84, 40), 5)
    with k.at(0, .025, .12, 0, 80):
        for i in range(3):
            n = 5+i
            k.lathe([(.008+.006*i, 0), (.018+.012*i, .02), (.016+.012*i, .045-.006*i)], n, ink(230, 150-20*i, 160-16*i), a0=i, cap=False)
            k.lathe([(.016+.012*i, .045-.006*i), (.018+.012*i, .02), (.008+.006*i, 0)], n, ink(214, 130-20*i, 140-16*i), a0=i, cap=False)
    for s in (-1, 1):
        k.poly([(0, .012, -.02), (s*.05, .02, .02), (s*.02, .014, .05)][::s], ink(52, 90, 44))


def sky_flats(k):
    """Painted cloths on frames, fourteen metres of clouds; steps up along them to a door. They stand on a low stage, waiting for a ship."""
    k.box(-7.6, -.6, -2., 7.6, .1, 2.4, 'planks', 'd')
    n, h = 7, 6.4
    low, high = np.array([176, 208, 226]), np.array([84, 142, 200])
    for i in range(n):                                      # each flat a hand out of line with the next
        x0, x1, z = -7.+2*i+.015, -5.+2*i-.015, -1.2+.05*(i % 2)
        rows = 16 if k.fine else 6
        for b in range(rows):                               # the painter's blue, darker towards the top
            c = tuple(int(v) for v in low+(high-low)*(b+.5)/rows)
            v0, v1 = h*b/rows, h*(b+1)/rows
            if i == 5 and 2.2 < (v0+v1)/2 < 4.25:
                k.rect(x0, v0, x0+.525, v1, z, (C, rgb(*c)))
                k.rect(x0+1.445, v0, x1, v1, z, (C, rgb(*c)))
            else:
                k.rect(x0, v0, x1, v1, z, (C, rgb(*c)))
        k.poly([(x1, 0, z-.02), (x0, 0, z-.02), (x0, h, z-.02), (x1, h, z-.02)], TIMBER)
        k.boxes([(x0, 0, z-.09, x0+.07, h, z-.02), (x1-.07, 0, z-.09, x1, h, z-.02), (x0, 2.1, z-.09, x1, 2.17, z-.02), (x0, 4.3, z-.09, x1, 4.37, z-.02)], DEAL)
        k.bars([(x0+1., 3.6, z-.05)], [(x0+1., -.1, z-.75)], .06, DEAL)
    for cx, cy, w in ((-5.4, 4.9, 1.5), (-3.2, 2.6, 1.9), (-.6, 5.3, 1.7), (.6, 3.2, 1.3), (5.9, 4.7, 1.1), (-6.1, 1.6, 1.2), (2.2, 5.6, 1.2)):
        for tone, lift in ((rgb(214, 226, 234), 0), (rgb(250, 248, 242), 1)):      # clouds in two tones, puff over puff
            q = Random(int(cx*100))
            for j in range(7 if k.fine else 5):
                t = (j+.5)/(7 if k.fine else 5)*2-1
                rr = w*(.17+.17*(1-t*t)+.05*q.random())*(1-.13*lift)
                x, y = cx+w*t*.85-.05*lift, cy+.5*rr*(1-t*t)+.06*lift
                x = min(6.9-rr, max(-6.9+rr, x))
                if 3.2 < x+rr and x-rr < 4.6 and 2. < y+rr*.6 and y-rr*.6 < 4.4:
                    continue
                a = np.linspace(0, 2*math.pi, 13 if k.fine else 8)[:-1]
                k.poly([(x+rr*math.cos(u), min(h-.02, y+rr*(.62 if math.sin(u) > 0 else .3)*math.sin(u)), -1.143+.003*lift+.0004*j) for u in a], (C, tone))
    dx = 3.985
    k.box(dx-.46, 2.2, -1.2, dx+.46, 4.28, -1.17, ink(12, 12, 14))      # the door, a little open: dark behind it
    with k.at(dx-.45, 2.2, -1.14, 62):
        k.box(0, 0, -.02, .88, 2.05, .02, (C, rgb(150, 190, 220)))
    m = 13
    for i in range(m):                                      # steps in the same blue
        x = dx-.55-.28*(m-i)
        k.box(x, 0, -1.13, x+.28, 2.2*(i+1)/m, -.33, (C, rgb(196, 214, 224) if i % 2 else rgb(186, 206, 218)), 'bd')
    k.box(dx-.55, 0, -1.13, dx+.6, 2.2, -.33, (C, rgb(190, 210, 220)), 'bd')


def dinghy(k):
    """Its bow through the cloth, a rag of the cloth over the stem. Bow to -z."""
    white, wood = (G, rgb(236, 232, 220)), (W, rgb(186, 130, 78))
    secs = [(1.55, .62, .42), (.9, .7, .44), (0, .72, .45), (-.8, .6, .47), (-1.35, .34, .52), (-1.75, .03, .6)]
    t = np.linspace(0, math.pi, 9 if k.fine else 5)
    g = np.array([np.stack([w*np.cos(t), .6*(h/.45)-h*np.sin(t)**.75, np.full(len(t), z)], 1) for z, w, h in secs])
    k.sheet(g, white)
    k.sheet(g*(.95, 1, .98)+(0, .02, 0), wood, flip=True)
    k.poly([tuple(p) for p in g[0]][::-1], wood)
    k.poly([tuple(p) for p in g[0]], white)
    for z in (-.5, .5, 1.2):
        k.box(-.62 if z > -.6 else -.4, .38, z-.12, .62 if z > -.6 else .4, .41, z+.12, wood)
    for s in (-1, 1):
        k.line([(s*w, .6*(h/.45)+.01, z) for z, w, h in secs], .05, wood, .035)
    k.tube([(0, .4, -.6), (0, 3.4, -.75)], .035, wood, 7)
    k.tube([(0, .9, -.55), (.25, .85, 1.35)], .025, wood, 6)
    k.poly([(.0, 3.2, -.7), (0, .98, -.5), (.23, .95, 1.2), (.1, 1.5, .5)], (C, rgb(238, 234, 222)))
    k.poly([(.1, 1.5, .5), (.23, .95, 1.2), (0, .98, -.5), (.0, 3.2, -.7)], (C, rgb(224, 220, 208)))


def crooked_house(k):
    """Two floors and an attic that settled three different ways. The plot is 9 x 9 m, the house at its front."""
    body, trim, roof = ('brick_stock', rgb(255, 246, 236)), (G, rgb(228, 222, 206)), ('tiles', rgb(255, 255, 255))
    k.box(-3.1, -DEEP, -7.2, 3.1, .15, -1.3, 'brick_dark', 'd')
    with k.at(0, 0, 0, 0, -1.2, 2.6):
        walls(k, -2.9, -7., 2.9, -1.5, 2.9, body, y=-.3)
        with k.at(-1.5, 1., 0):
            window(k, 1., 1.3, -1.5, frame=trim)
        with k.at(1.1, .1, 0):
            door(k, .88, 2., -1.5, ink(110, 60, 44))
        k.box(.35, 2.35, -1.5, 1.85, 2.45, -.8, trim)
        f, d = on(k, -2.9, -7., 2.9, -1.5, 1)
        with f, k.at(0, 1.1, 0):
            window(k, .9, 1.2, d, frame=trim)
        with k.at(.05, 2.82, 0, 1.5, 1.6, -5.2):            # upstairs leans the other way
            walls(k, -3.05, -7.1, 3., -1.35, 2.5, body, y=-.1)
            k.sweep([(-3.05, -1.35), (3., -1.35), (3., -7.1), (-3.05, -7.1)], [(0, -.12), (.07, -.05), (.07, .1), (0, .14)], trim)
            for x in (-1.5, 1.4):
                with k.at(x, .75, 0, 0, 0, 2.4 if x > 0 else 0):
                    window(k, .85, 1.2, -1.35, frame=trim, lit=rgb(255, 210, 140) if x > 0 else None)
            with k.at(0, 2.5, 0, 0, 0, 3.4):
                k.gable(-3.1, 3.1, -7.1, -1.3, 0, 2.3, roof, .28, body, .12)
                k.box(-2.3, .8, -4.8, -1.55, 3.7, -4.1, 'brick_red')
                k.box(-2.38, 3.7, -4.88, -1.47, 3.82, -4.02, SAND)
                for z in (-4.65, -4.25):
                    k.lathe([(.12, 3.82), (.09, 4.2), (.12, 4.24)], 10 if k.fine else 5, 'tiles', (-1.92, 0, z), cap=False)
    k.bars([(-4.3, -.3, -3.), (-4.3, -.3, -5.8)], [(-2.95, 3.2, -3.), (-2.95, 3.2, -5.8)], .16, TIMBER)      # shored up
    k.box(-3.25, 2.9, -6., -2.98, 3.4, -2.8, TIMBER)
    for x in np.arange(-4.4, 4.5, .24 if k.fine else .7):   # railings and a gate that no longer shuts
        if .6 < x < 1.7:
            continue
        k.box(x-.012, -.3, -.2, x+.012, .95, -.176, (G, BLACK), 'd')
    for a, b in ((-4.45, .6), (1.7, 4.45)):
        k.box(a, .8, -.21, b, .84, -.166, (G, BLACK))
        k.box(a, -.5, -.26, b, .12, -.1, 'brick_dark', 'd')
    with k.at(1.7, 0, -.19, 128):
        k.boxes([(.1+.2*i, .06, -.01, .124+.2*i, .95, .014) for i in range(5)]+[(0, .8, -.012, 1., .84, .016), (0, .1, -.012, 1., .14, .016)], (G, BLACK))
    k.box(.7, -.3, -1.4, 1.6, .02, -.2, 'yorkstone', 'd')


def fiddle_cases(k):
    """Five players have gone in: a cello, a viola, two violins and a long flat one, by the wall."""
    def one(l, w, d, m):
        """An instrument's case standing on its broad end, its lid to z."""
        p = [(-w*.42, 0), (w*.42, 0), (w*.5, l*.1), (w*.46, l*.26), (w*.33, l*.36), (w*.38, l*.5), (w*.3, l*.6), (w*.14, l*.68), (w*.13, l*.96), (w*.08, l), (-w*.08, l), (-w*.13, l*.96), (-w*.14, l*.68),
             (-w*.3, l*.6), (-w*.38, l*.5), (-w*.33, l*.36), (-w*.46, l*.26), (-w*.5, l*.1)]
        k.plate(p, [], 0, d, m, back=True, edge=True)
        k.tube([(w*.3, l*.42, d*.5), (w*.42, l*.42, d*.5), (w*.42, l*.52, d*.5), (w*.3, l*.52, d*.5)], .012, ink(20, 18, 16), 5)
    for x, z, turn, tilt, a in ((-.75, 0, 4, -9, (1.32, .5, .24, ink(30, 28, 30))), (-.2, .02, -3, -12, (.8, .26, .12, ink(70, 44, 28))), (.12, .03, 2, -14, (.78, .25, .11, ink(28, 30, 40))),
                                (.45, .02, -5, -11, (.86, .3, .12, ink(48, 26, 22)))):
        with k.at(x, 0, z, turn, tilt):
            one(*a)
    with k.at(.9, 0, .1, 78):
        case(k, .95, .3, .12, ink(40, 40, 38))


def bird_cage(k, lit=False):
    """On its hook at the origin, .55 m high; a green parrot in it."""
    k.lathe([(.17, -.55), (.17, -.5), (.165, -.5)], 14 if k.fine else 7, 'gilt', cap=False)
    k.lathe([(0, -.549), (.17, -.55)], 14 if k.fine else 7, 'gilt', cap=False)
    for i in range(14 if k.fine else 6):
        a = 2*math.pi*i/(14 if k.fine else 6)
        c, s = math.cos(a), math.sin(a)
        k.line([(.165*c, -.5, .165*s), (.165*c, -.2, .165*s), (.11*c, -.1, .11*s), (0, -.05, 0)], .005, 'gilt')
    k.line([(0, -.05, 0), (0, 0, 0)], .008, 'gilt')
    k.bars([(-.15, -.38, 0)], [(.15, -.38, 0)], .012, OAK)
    with k.at(0, -.375, 0, 25):
        crow(k, ink(64, 140, 60), s=.62, beak=ink(60, 56, 50))


def play_yard(k):
    """Swings, a slide, a roundabout, a fence round them. The climbing frame is a model of its own. The plot is 16 x 12 m."""
    blue, yel = (G, rgb(52, 84, 120)), (G, rgb(196, 154, 50))
    for a, b in (((-8, 0), (-1, 0)), ((1, 0), (8, 0)), ((8, 0), (8, -12)), ((8, -12), (-8, -12)), ((-8, -12), (-8, 0))):
        k.rail([(a[0], -.1, a[1]), (b[0], -.1, b[1])], 1.1, blue, 2., 2, .02, .03)
        if k.fine:
            n = int(math.dist(a, b)/.42)
            t = (np.arange(n)+.5)[:, None]/n
            p = np.array(a)+(np.array(b)-np.array(a))*t
            k.bars(np.c_[p[:, 0], np.full(n, .1), p[:, 1]], np.c_[p[:, 0], np.full(n, .95), p[:, 1]], .014, blue)
    k.box(-7.6, -.4, -11.6, 7.6, .012, -.4, 'asphalt_old', 'd')
    for z in (-9.2,):                                       # swings
        for x in (-6.8, -1.8):
            k.bars([(x, 0, z-1.1), (x, 0, z+1.1)], [(x, 2.5, z), (x, 2.5, z)], .07, blue)
        k.tube([(-6.8, 2.5, z), (-1.8, 2.5, z)], .04, blue, 8 if k.fine else 5)
        for x, sway in ((-5.5, 0), (-4.3, 9), (-3.1, 0)):
            with k.at(x, 2.5, z, 0, sway):
                k.bars([(-.22, 0, 0), (.22, 0, 0)], [(-.22, -2., 0), (.22, -2., 0)], .014, 'steel')
                k.box(-.25, -2.03, -.09, .25, -1.99, .09, ink(30, 30, 30))
    with k.at(5.6, 0, -8.4):                                # the slide
        ladder(k, 2.2, .5, blue)
        k.box(-.4, 2., -.1, .4, 2.06, .8, blue)
        q = [(z, y) for z, y in ((.8, 2.05), (2.6, .75), (3.6, .35), (4.2, .32))]
        for (z0, y0), (z1, y1) in zip(q[:-1], q[1:]):
            k.poly([(-.26, y0, z0), (-.26, y1, z1), (.26, y1, z1), (.26, y0, z0)], 'alu')
            k.poly([(.26, y0-.02, z0), (.26, y1-.02, z1), (-.26, y1-.02, z1), (-.26, y0-.02, z0)], blue)
            for s in (-1, 1):
                k.bars([(s*.27, y0+.08, z0)], [(s*.27, y1+.08, z1)], .03, blue, .2)
        for z, y in ((2.6, .7), (4., .3)):
            k.box(-.2, 0, z-.03, .2, y, z+.03, blue)
    with k.at(5.2, 0, -2.6):                                # the roundabout
        k.lathe([(1.15, .16), (1.15, .22), (0, .221)], 20 if k.fine else 8, 'planks')
        k.lathe([(0, .159), (1.15, .16)], 20 if k.fine else 8, 'steel', cap=False)
        k.lathe([(.1, 0), (.08, .9), (0, .95)], 8, blue)
        for i in range(6):
            a = i*math.pi/3
            c, s = math.cos(a), math.sin(a)
            k.tube([(.08*c, .85, .08*s), (.7*c, .85, .7*s), (1.08*c, .7, 1.08*s), (1.08*c, .2, 1.08*s)], .02, yel, 5)
    k.box(-7.4, .4, -1.4, -5.6, .46, -1., 'planks')
    for x in (-7.1, -5.9):
        k.box(x-.05, 0, -1.35, x+.05, .4, -1.05, 'concrete')


FRAME = [(x, z) for x in (-1.5, -.5, .5, 1.5) for z in (-1., 0, 1.)]


def climbing(k):
    """Bars in cubes: 3 x 2 x 2 m. bars_at() says where a bird can sit."""
    m = (G, rgb(168, 58, 44))
    y = (0, .8, 1.6, 2.4)
    for x, z in FRAME:
        k.bars([(x, 0, z)], [(x, 2.4 if abs(x) < 1 else 1.6, z)], .045, m)
    for h in y[1:]:
        q = 1.5 if h < 2 else .5
        for z in (-1., 0, 1.):
            k.bars([(-q, h, z)], [(q, h, z)], .045, m)
        for x in (-1.5, -.5, .5, 1.5):
            if abs(x) <= q:
                k.bars([(x, h, -1.)], [(x, h, 1.)], .045, m)


def bars_at():
    """[(x, y, z, turn)] of perches on climbing()."""
    out = []
    for i, x in enumerate(np.arange(-.45, .5, .3)):
        for z in (-1., 0, 1.):
            out.append((x, 2.42, z, 180*((i+int(z)) % 2)))
    for x in (-1.35, -1.05, -.72, .72, 1.02, 1.34):
        for z in (-1., 0, 1.):
            out.append((x, 1.62, z, 0 if x*z > 0 else 180))
    for z in (-.7, -.35, .35, .7):
        for x in (-1.5, -.5, .5, 1.5):
            out.append((x, 2.42 if abs(x) < 1 else 1.62, z, 90 if x > 0 else -90))
    return out


def slip_way(k, long=26.):
    """Rollers and ground ways up a slope, flat in their own frame. Uphill is -z."""
    for x in (-1.15, 1.15):
        k.box(x-.13, -.35, -long, x+.13, .12, 0, TIMBER, 'd')
    q = np.random.default_rng(5)
    for i in range(int(long/1.15)):
        z = -.6-1.15*i+q.uniform(-.12, .12)
        with k.at(0, .24, z, q.uniform(-3, 3)):
            k.tube([(-1.7, 0, 0), (1.7, 0, 0)], .12, ('bark', rgb(196, 176, 150)), 9 if k.fine else 5)
    for s in (-1, 1):                                       # the windlass at the top
        k.box(s*.9-.08, -.3, -long-2.2, s*.9+.08, 1.15, -long-1.6, TIMBER)
    k.tube([(-1.5, .85, -long-1.9), (1.5, .85, -long-1.9)], .16, ('bark', rgb(200, 180, 150)), 10 if k.fine else 6)
    for s in (-1, 1):
        for a in (0, 1.57):
            c, d = .75*math.cos(a+.4), .75*math.sin(a+.4)
            k.bars([(s*1.35, .85-c, -long-1.9-d)], [(s*1.35, .85+c, -long-1.9+d)], .05, OAK)
    for i in range(5 if k.fine else 1):
        t = np.linspace(0, 2*math.pi, 11)
        k.tube([(-.35+.1*i, .85+.19*math.cos(a), -long-1.9+.19*math.sin(a)) for a in t], .04 if k.fine else .06, (C, rgb(190, 168, 120)), 5, closed=True)


def river_boat(k):
    """A small stern-wheeler's cousin: 9 m, white, two decks and a thin black funnel, her bow uphill at -z. Rests on her keel at y = 0."""
    white, green, red = (G, rgb(236, 232, 218)), (G, rgb(48, 74, 62)), ('plating', rgb(130, 52, 40))
    L = 4.6
    z = np.array([-L, -L*.86, -L*.6, -L*.2, L*.3, L*.75, L*.97])
    w = np.array([.04, .55, 1.1, 1.32, 1.35, 1.2, .95])
    keel = np.array([.55, .22, .05, 0, 0, .05, .3])
    sheer = np.array([1.75, 1.6, 1.42, 1.32, 1.3, 1.34, 1.4])
    s = np.linspace(-1, 1, 11 if k.fine else 7)

    def ring(i, lo, hi):
        f = np.abs(s)
        y = lo+(hi-lo)*np.clip((f-.35)/.65, 0, 1)**1.4
        return np.stack([np.sign(s)*w[i]*np.minimum(1, f/.55)**.8*(.8+.2*f), y, np.full(len(s), z[i])], 1)
    g = np.array([ring(i, keel[i], sheer[i]) for i in range(len(z))])
    k.sheet(g, red, two=False, flip=True)
    k.sheet(g, red, two=False)
    for q in (-1, 1):
        k.line([(q*w[i]*1.01, sheer[i]-.05, z[i]) for i in range(len(z))], .07, green, .14)
    k.poly([(0*w[0], sheer[0]-.1, z[0])]+[(w[i], sheer[i]-.12, z[i]) for i in range(len(z))]+[(-w[i], sheer[i]-.12, z[i]) for i in range(len(z)-1, -1, -1)], 'planks', n=(0, 1., 0))
    k.poly([tuple(p) for p in g[-1]], red, n=(0, 0, 1.))
    y = 1.22
    k.box(-.85, y, -2.1, .85, y+1.95, 2.9, white, 'd')
    for i in range(5):
        for q in (-1, 1):
            with k.at(0, y+.8, 0, q*90), k.at(q*(-1.4+i*.95)*-1, 0, 0):
                window(k, .5, .62, .85, bars=(1, 1), frame=green)
    with k.at(0, y+.75, -2.1, 180):
        window(k, .9, .7, 0, bars=(2, 1), frame=green)
    k.box(-1.3, y+1.95, -3., 1.3, y+2.03, 4.1, white)       # the upper deck, rails, the wheel house
    for x in (-1.22, 1.22):
        for q in (-2.8, -.9, 1.2, 3.9):
            k.box(x-.03, y+.05, q-.03, x+.03, y+1.95, q+.03, white)
        k.rail([(x, y+2.03, -2.9), (x, y+2.03, 4.)], .8, white, 1.4, 2, .014, .018)
    k.rail([(-1.22, y+2.03, 4.), (1.22, y+2.03, 4.)], .8, white, 1.2, 2, .014, .018)
    k.box(-.6, y+2.03, -1.9, .6, y+3.7, -.4, white, 'd')
    k.box(-.75, y+3.7, -2.05, .75, y+3.78, -.25, green)
    for t in (90, 180, 270):
        with k.at(0, y+2.85, -1.15, t):
            window(k, .8, .55, .75 if t == 180 else .6, bars=(2, 1), frame=green)
    k.lathe([(.17, y+2.), (.15, y+5.), (.2, y+5.06), (.2, y+5.2), (.15, y+5.2)], 12 if k.fine else 6, ink(26, 26, 28), (0, 0, .7), cap=False)
    with k.at(0, y+2.03, 2.5, 150):
        horn(k)
    for q in (-1, 1):
        k.tube([(q*.35, sheer[0]-.3, z[0]+.35), (q*.25, .9, -L-2.)], .03, (C, rgb(190, 168, 120)), 5)


def shore_statue(k):
    """What a pleasure garden once stood on its roof: a crowned head to the eyes in the shingle, a torch some way off. Verdigris."""
    m = ('copper', rgb(236, 255, 244))
    with k.at(0, -.62, 0, 0, -16, 15):
        # the head: an egg with a brow, a nose, hair in waves, a diadem and nine spikes
        a, b = (26, 18) if k.fine else (10, 7)
        t, f = np.meshgrid(np.linspace(-math.pi, math.pi, a+1), np.linspace(-1.3, math.pi/2, b+1), indexing='ij')
        r = 1.35*np.ones_like(t)
        front = np.exp(-(t/.9)**2)
        x, z = np.sin(t)*np.cos(f), np.cos(t)*np.cos(f)
        y = np.sin(f)*1.28
        nose = np.exp(-(t/.13)**2)*np.exp(-((f+.12)/.24)**2)*.30*(1.2-f)
        brow = front*np.exp(-((f-.2)/.1)**2)*.08
        eye = -(np.exp(-((np.abs(t)-.36)/.17)**2)*np.exp(-((f-.06)/.08)**2))*.13
        lips = front*(np.exp(-(t/.2)**2)*np.exp(-((f+.62)/.07)**2))*.1
        hair = (1-front)*(.07+.05*np.sin(f*26+np.abs(t)*3))*(f > -.6)
        r = r+nose+brow+eye+lips+hair
        k.sheet(np.stack([x*r, y*r, z*r], -1), m, along=False, around=True)
        q = np.linspace(-1.75, 1.75, 25 if k.fine else 9)
        lo, hi = ([(R*math.sin(u), h+.10*math.cos(u), R*math.cos(u)*.98-.1) for u in q] for R, h in ((1.50, .72), (1.62, 1.16)))
        k.sheet(np.array([lo, hi]), m, two=True)
        for u in np.linspace(-1.45, 1.45, 9):
            c, s = math.cos(u), math.sin(u)
            p = np.array([1.55*s, 1.02+.08*c, 1.55*c-.1])
            tip = p+np.array([1.55*s, 1.35, 1.0*c])*(1. if abs(u) < 1.2 else .8)
            side, deep = np.array([c, 0, -s])*.14, np.array([0, .10, 0])+np.array([s, 0, c])*-.09
            for e, g in ((side, deep), (deep, -side), (-side, -deep), (-deep, side)):
                k.poly([p+e, p+g, tip], m)
    with k.at(4.3, -.45, 1.3, 40, 8, -58):                  # the torch, on its side
        k.lathe([(.16, -.4), (.2, 1.2), (.3, 1.3), (.24, 1.4), (.34, 1.9), (.62, 2.3), (.62, 2.42), (.5, 2.44)], 14 if k.fine else 7, m, cap=False)
        n = 9 if k.fine else 5
        k.lathe([(.4, 2.4), (.46, 2.62), (.36, 2.95), (.2, 3.2), (.02, 3.5)], n, ('gilt'), sharp=20, cap=False)


def round_villa(k):
    """A white cube on thin posts, two round windows upstairs that look at the street, a bed of gravel in curves. The plot is 15 x 15 m."""
    white, grey, blue = ('stucco', rgb(250, 250, 246)), (G, rgb(120, 126, 130)), (G, rgb(70, 110, 140))
    x0, x1, z0, z1 = -3.6, 4.2, -14., -7.6
    walls(k, x0, z0, x1, z1, 2.7, ('stucco', rgb(196, 200, 198)))
    walls(k, x0-.5, z0+.2, x1-1.2, z1+1.1, 5.6, white, y=2.7)
    k.slab([(x0-.5, z1+1.1), (x1-1.2, z1+1.1), (x1-1.2, z0+.2), (x0-.5, z0+.2)], 2.7, white, up=False)
    k.slab([(x0-.5, z1+1.1), (x1-1.2, z1+1.1), (x1-1.2, z0+.2), (x0-.5, z0+.2)], 5.45, 'felt')
    k.slab([(x0, z1), (x1, z1), (x1, z0), (x0, z0)], 2.7, 'felt')
    for y, a, b, c, d in ((5.45, x0-.5, z0+.2, x1-1.2, z1+1.1), (2.6, x1-1.2, z0, x1, z1)):
        k.sweep([(a, d), (c, d), (c, b), (a, b)], [(0, y), (.06, y), (.06, y+.2), (-.1, y+.2), (-.1, y)], grey)
    n = 22 if k.fine else 10
    for x in (-2.1, 1.0):                                   # the eyes
        o = disc(x, 4.2, .62, n)
        k.around(o, .1, z1+1.1, .06, grey)
        k.ngon(o, z1+1.13, 'glass', np.tile((-7., 0.), (n, 1)))
        k.box(x-.62, 4.18, z1+1.14, x+.62, 4.22, z1+1.17, grey)
        k.box(x-.02, 3.58, z1+1.14, x+.02, 4.82, z1+1.17, grey)
        k.ngon(disc(x+.12, 4.12, .3, n), z1+1.135, ink(236, 226, 190))      # a blind half down, a lamp behind it
    for x in (x0+.1, x1-1.5):
        k.lathe([(.05, -.4), (.05, 2.7)], 8, grey, (x, 0, z1+.9), cap=False)
    with k.at(.6, .02, 0):
        door(k, .95, 2.15, z1, blue, 'chrome', panels=False)
    with k.at(-1.8, .5, 0):
        window(k, 2., 1.7, z1, bars=(4, 1), frame=grey)
    with k.at(2.8, 1.6, 0):
        window(k, 1.5, .6, z1, bars=(3, 1), frame=grey)
    # low wall, a gate of tubes, squares of coloured gravel, slabs that wind as no visitor would
    for a, b in ((-7.4, .1), (1.9, 7.4)):
        k.box(a, -DEEP, -.18, b, .75, 0, white, 'd')
    for i in range(7):
        k.box(.2+.26*i, .05, -.12, .23+.26*i, 1.3-.4*abs(math.sin(i*.9)), -.09, blue)
    k.box(.1, .1, -.13, 1.9, .14, -.08, blue)
    for s in (-1, 1):
        a, b = sorted((s*7.4, s*7.22))
        k.box(a, -DEEP, -14.6, b, .75, -.18, white, 'd')
    for x, z, w, d, m in ((-4.8, -2.9, 4.6, 5., ('gravel', rgb(255, 214, 196))), (4.6, -2.7, 5., 4.6, ('gravel', rgb(200, 220, 255))), (5.6, -9.5, 3.2, 8., ('gravel', rgb(255, 250, 220)))):
        k.box(x-w/2, -.5, z-d/2, x+w/2, .015, z+d/2, m, 'd')
    p = [(1., -.5), (.3, -1.3), (-.8, -1.9), (-1.7, -2.7), (-1.5, -3.8), (-.4, -4.3), (.8, -4.5), (1.7, -5.2), (1.6, -6.2), (.8, -7.)]
    for i, (x, z) in enumerate(p):
        with k.at(x, 0, z, 0):
            k.box(-.42, -.4, -.36, .42, .035, .36, 'concrete', 'd', bevel=.01)
    for x, z, h in ((-6.4, -4.2, 1.5), (6.4, -1.2, 1.2), (6.6, -4.6, 1.8)):      # shrubs clipped into balls on sticks
        k.tube([(x, -.2, z), (x, h, z)], .025, 'bark', 5)
        k.lathe([(.42*math.cos(a), h+.35+.42*math.sin(a)) for a in np.linspace(-1.5, 1.5, 9 if k.fine else 5)], 14 if k.fine else 7, 'hedge', (x, 0, z), cap=False)
    k.lathe([(1.15, -.4), (1.15, .3), (1., .3), (1., .1)], 24 if k.fine else 10, white, (-3.2, 0, -3.6), cap=False)
    k.lathe([(1., .16), (0, .161)], 24 if k.fine else 10, 'water', (-3.2, 0, -3.6))
    with k.at(-3.2, .1, -3.6, 20):                          # the fish stands on its tail
        fish = (G, rgb(110, 150, 168))
        w = np.linspace(0, 2*math.pi, 13 if k.fine else 7)
        g = np.array([np.stack([rx*np.cos(w)+ox, np.full(len(w), y), rz*np.sin(w)], 1) for y, ox, rx, rz in ((0, .1, .05, .05), (.25, .06, .09, .06), (.6, 0, .19, .11), (1., -.02, .22, .13), (1.3, .02, .15, .10), (1.5, .1, .06, .05), (1.56, .14, .05, .045))])
        k.sheet(g, fish, along=True)
        k.poly([(-.18, .7, 0), (-.42, 1.15, 0), (-.2, 1.2, 0)], fish)
        k.poly([(-.2, 1.2, 0), (-.42, 1.15, 0), (-.18, .7, 0)], fish)
        for s in (-1, 1):
            k.poly([(0, .3, .02), (.38*s+.05, .02, .02), (.05, .12, .02)][::s], fish)
            k.poly([(0, .3, -.02), (.38*s+.05, .02, -.02), (.05, .12, -.02)][::-s], fish)
            k.box(.04, 1.33, s*.09-.012, .08, 1.37, s*.09+.012, ink(240, 238, 228))


def spout(k):
    """Water that rises from the fish's mouth and falls into its basin."""
    m = ink(214, 230, 236)
    for i in range(7 if k.fine else 3):
        a = 2*math.pi*i/7+.3
        c, s = math.cos(a), math.sin(a)
        r = .35+.12*(i % 3)
        k.tube([(.14, 1.55, 0), (.14+c*r*.3, 2.15, s*r*.3), (.14+c*r*.65, 1.9, s*r*.65), (.14+c*r, .1, s*r)], [.012, .014, .012, .02], m, 4, cap=False)


# ---------------------------------------------------------------------------------------------------- more plots
def fallen_front(k):
    """A shed whose front lies flat in the yard: planks, a door shut for ever, and one small window without glass."""
    m = ('boards', rgb(206, 196, 176))
    x0, x1, z0, z1, h = -2.7, 2.7, -7.6, -5.2, 3.2
    k.box(x0, -.5, z0, x1, .06, z1, 'planks', 'd')
    for a, b, c, d in ((x0, z0, x0+.08, z1), (x1-.08, z0, x1, z1), (x0, z0, x1, z0+.08)):
        k.box(a, 0, b, c, h, d, m)
    k.poly([(x0-.2, h, z1+.3), (x1+.2, h, z1+.3), (x1+.2, h-.5, z0-.2), (x0-.2, h-.5, z0-.2)], 'felt')
    k.poly([(x0-.2, h-.05, z1+.3), (x0-.2, h-.55, z0-.2), (x1+.2, h-.55, z0-.2), (x1+.2, h-.05, z1+.3)], TIMBER)
    k.bars([(x0+.05, 0, z1), (x1-.05, 0, z1), (0, 0, z1)], [(x0+.05, h-.05, z1), (x1-.05, h-.05, z1), (0, h-.05, z1)], .1, TIMBER)
    with k.at(-1.9, .06, -6.6):
        shelf(k, 1., 1.6, .3, 4)
    with k.at(1.4, .06, -6.4, 20):
        chair(k, DEAL)
    with k.at(0, .1, -5.05, 0, 90):                          # the front as it fell: its foot still at the house; local y runs towards the street
        o = rect(.55, 2.55, .82, .92)
        dr = rect(-1.2, .05, .95, 2.05)
        g = [(x0, 0), (x1, 0), (x1, 3.1), (0, 4.4), (x0, 3.1)]
        k.plate(g, [o], -.05, .0, m, back=True, edge=True, open_=True)
        k.around(o, .09, 0, .035, (G, WHITE))
        k.box(dr.lo[0], dr.lo[1], 0, dr.hi[0], dr.hi[1], .03, ink(70, 96, 74), 'b')
        k.around(dr, .09, 0, .035, (G, WHITE))
        for x in (x0+.1, x1-.1):
            k.box(x-.1, 0, 0, x+.1, 3.05, .03, (G, WHITE), 'b')
        for i in range(9 if k.fine else 0):
            k.box(x0+.6*i, .02, -.055, x0+.6*i+.01, 3., .002, ink(90, 84, 74))
    with k.at(.55, 0, -2.05, 175):                          # somebody stood exactly there; his shoes still do
        for s in (-1, 1):
            with k.at(s*.075, 0, 0, s*18):
                shoe(k, 'man', ink(40, 32, 28), 1.18)
    with k.at(2.2, 0, -.9, 30):
        k.box(-.5, -.1, -.1, .5, .16, .1, TIMBER)
    for i in range(5):
        with k.at(-3.2+.3*i, 0, -4.+.2*i, 25*i):
            k.box(-.5, 0, -.06, .5, .03, .06, m)


def topiary(k):
    """A lawn of 9 x 8 m, a birdbath; and in yew a dancer, a swan, a great key and a horse that rears."""
    y = 'hedge'

    def blob(x, h, z, r, ry=None, rz=None):
        a = np.linspace(-1.5, 1.5, 9 if k.fine else 5)
        with k.at(x, h, z, scale=(1, 1, (rz or r)/r)):
            k.lathe([(r*math.cos(t), (ry or r)*math.sin(t)) for t in a], 14 if k.fine else 7, y, cap=False)
    k.box(-4.5, -.5, -.35, 4.5, .55, -.05, y, 'd', bevel=.05)
    with k.at(-2.8, 0, -4.):                                # a dancer on one foot
        k.box(-.45, -.3, -.45, .45, .35, .45, y, 'd', bevel=.06)
        k.tube([(0, .3, 0), (.02, 1.35, 0)], [.1, .13], y, 9)
        k.tube([(0, 1.35, 0), (-.5, 1.55, -.35), (-1., 1.8, -.6)], [.13, .11, .06], y, 8)
        k.lathe([(.2, 1.35), (.72, 1.42), (.7, 1.52), (.2, 1.75), (.15, 1.95), (.21, 2.2), (.12, 2.42), (.06, 2.48)], 16 if k.fine else 7, y, cap=False)
        for s in (-1, 1):
            k.tube([(s*.18, 2.3, 0), (s*.42, 2.7, .08), (s*.12, 3.15, .05)], [.085, .07, .05], y, 7)
        blob(0, 2.68, 0, .17, .21)
        blob(0, 2.92, -.06, .09)
    with k.at(.2, 0, -5.6, 35):                             # a swan
        k.box(-.55, -.3, -.8, .55, .4, .8, y, 'd', bevel=.08)
        loft(k, [(0, .75, -1.05, .05, .05), (0, .8, -.75, .28, .22), (0, .75, -.2, .46, .4), (0, .75, .3, .4, .38), (0, .85, .65, .18, .22)], y, 14)
        k.tube([(0, .9, .55), (0, 1.35, .85), (0, 1.8, .72), (0, 2.05, .8), (0, 2.02, 1.02), (0, 1.9, 1.2)], [.18, .13, .11, .12, .11, .03], y, 9)
    with k.at(2.9, 0, -3.8, -15):                           # a horse on its hind legs
        k.box(-.5, -.3, -.6, .5, .35, .6, y, 'd', bevel=.06)
        for s in (-1, 1):
            k.tube([(s*.18, .3, -.35), (s*.18, .8, -.45), (s*.18, 1.2, -.15)], [.08, .09, .17], y, 8)
            k.tube([(s*.16, 1.9, .5), (s*.18, 1.75, .95), (s*.18, 1.4, .9)], [.12, .08, .06], y, 7)
        k.tube([(0, 1.15, -.3), (0, 1.6, .1), (0, 2.05, .42)], [.27, .32, .24], y, 12)
        k.tube([(0, 2., .4), (0, 2.5, .6), (0, 2.72, .75)], [.22, .15, .13], y, 10)
        k.tube([(0, 2.74, .7), (0, 2.62, .98), (0, 2.5, 1.12)], [.13, .1, .07], y, 9)
        k.tube([(0, 1.25, -.5), (0, 1., -.95), (0, .55, -1.05)], [.09, .1, .04], y, 7)
        for s in (-1, 1):
            k.lathe([(.04, 0), (.001, .16)], 5, y, (s*.07, 2.82, .68), cap=False)
    k.lathe([(.22, -.2), (.2, .06), (.09, .12), (.08, .75), (.16, .85), (.42, .92), (.42, .97), (.36, .97), (.05, .9), (0, .9)], 16 if k.fine else 7, STONE, (-.6, 0, -2.4), cap=False)
    with k.at(1.2, 0, -2.2, 60):                            # shears and what fell
        for s in (-1, 1):
            k.bars([(s*.02, .012, 0)], [(-s*.05, .012, .28)], .022, 'steel', .006)
            k.bars([(s*.02, .014, 0)], [(s*.09, .014, -.2)], .022, OAK)


def earth_hill(k):
    """On a dust sheet: a mountain with a flat top, ribbed all round, knee-deep litter of soil, chicken wire and a shrub pulled up by its roots."""
    n, soil = 48 if k.fine else 14, ('soil', rgb(255, 236, 220))
    t = np.linspace(0, 2*math.pi, n+1)
    rib = 1+.085*np.cos(t*16)*(1 if k.fine else 0)+.05*np.sin(t*3+1)
    g = np.array([np.stack([r*q*np.cos(t)*1.12, np.full(n+1, y)+.03*np.sin(t*5)*(y < 2), r*q*np.sin(t)*.95], 1)
                  for y, r, q in ((-.15, 1.75, rib*0+1), (.18, 1.35, rib**.4), (.5, 1.02, rib**.8), (1., .74, rib), (1.6, .6, rib), (2.02, .53, rib), (2.12, .47, rib**.5), (2.13, .001, rib*0+1))])
    k.sheet(g, soil, along=True)
    r = Random(8)
    for i in range(16 if k.fine else 5):
        a, d = r.random()*6.3, r.uniform(1.6, 2.3)
        s = r.uniform(.04, .12)
        with k.at(d*math.cos(a), 0, d*math.sin(a), r.uniform(0, 90)):
            k.box(-s, -.02, -s, s, s*1.2, s, soil)
    with k.at(1.9, .0, .9, 20):                             # a roll of wire
        t = np.linspace(0, 2*math.pi, 13 if k.fine else 7)
        for y in np.linspace(0, .9, 8 if k.fine else 3):
            k.line([(.15*math.cos(a), y+.02, .15*math.sin(a)) for a in t], .006, 'steel')
        for a in t[:-1]:
            k.bars([(.15*math.cos(a), 0, .15*math.sin(a))], [(.15*math.cos(a+.5), .92, .15*math.sin(a+.5))], .006, 'steel')
    with k.at(-1.9, .12, .8, 0, 0, 78):
        k.tube([(0, 0, 0), (0, .5, 0)], .03, 'bark', 6)
        k.lathe([(.05, .45), (.34, .7), (.36, 1.), (.1, 1.3)], 10 if k.fine else 5, 'hedge', cap=False)
        for i in range(7):
            a = i*.9
            k.tube([(0, 0, 0), (.14*math.cos(a), -.14, .14*math.sin(a)), (.2*math.cos(a), -.3, .16*math.sin(a))], [.016, .01, .004], soil, 4)
    with k.at(-1.2, 0, 1.7, -40):
        k.box(-.13, .0, -.03, .13, .28, -.015, 'steel')
        k.bars([(0, .25, -.02)], [(.1, 1.15, -.35)], .035, OAK)
    with k.at(.9, 0, 2., 12):
        bucket(k, fill=soil)


def greenhouses(k, n=4, gone=2):
    """Hoops under old sheeting, 9 m deep; where the third stood there is an oblong of ash. Row spacing 3.6 m, along x."""
    film = (G, rgb(206, 212, 204))
    t = np.linspace(0, math.pi, 11 if k.fine else 6)
    for i in range(n):
        x = (i-(n-1)/2)*3.6
        if i == gone:
            r = Random(5)
            for q in range(10):                             # stumps of hoops
                s = 1 if q % 2 else -1
                k.tube([(x+s*1.35, -.1, -1.-1.8*(q//2)), (x+s*1.33, .12+.3*r.random(), -1.-1.8*(q//2))], .018, 'rust', 5)
            k.box(x-.3, 0, -5.3, x+.25, .1, -4.9, ink(26, 24, 24))
            continue
        ring = np.stack([1.35*np.cos(t), 2.0*np.sin(t)**.85], 1)
        z = np.linspace(-.4, -9.4, 7 if k.fine else 3)
        g = np.array([[(x+a*(1-.02*(j % 2)), b*(1-.03*(j % 2)), q) for a, b in ring] for j, q in enumerate(z)])
        k.sheet(g, film, two=True, flip=False)
        for q in z[::2]:
            k.tube([(x+a*1.01, b*1.01, q) for a, b in ring], .02, 'rust', 5, cap=False)
        for q, s in ((-.4, 1), (-9.4, -1)):
            p = [(x+a, b, q) for a, b in ring]
            if s > 0:                                       # the near end: a door frame, a flap half torn
                k.box(x-.45, 0, q-.03, x-.4, 1.9, q+.03, TIMBER)
                k.box(x+.4, 0, q-.03, x+.45, 1.9, q+.03, TIMBER)
                k.poly([(x-1.35, 0, q), (x-.45, 0, q), (x-.45, 1.88, q), (x-.95, 1.5, q), (x-1.3, .6, q)], film)
                k.poly([(x+.45, 0, q), (x+1.35, 0, q), (x+1.3, .6, q), (x+.95, 1.5, q), (x+.45, 1.88, q)], film)
                k.poly([(x-.4, .5, q), (x-.05, .3, q+.1), (x+.1, 1.8, q), (x-.4, 1.85, q)], film)
            else:
                k.poly(p[::-1], film)
        for q in (-.7, .7):
            k.box(x+q-.35, 0, -9., x+q+.35, .16, -1., 'soil', 'd')
        for q in range(5 if k.fine else 0):
            with k.at(x+(.7 if q % 2 else -.7), .15, -1.2-1.1*q):
                tuft(k, .22, .4, 5, ink(70, 104, 48), q+3)


def duster(k):
    """An old crop sprayer, two wings, a round nose; 8 m long, 10.6 across. She sits on her tail, nose to z."""
    yel, dark = (G, rgb(206, 164, 62)), (G, rgb(62, 66, 62))
    with k.at(0, 0, 0, 0, 0):
        with k.at(0, 1.45, 1.6, 0, -10):
            loft(k, [(0, .12, -6.2, .05, .22), (0, .08, -4.4, .2, .3), (0, .1, -2.4, .36, .46), (0, .12, -1.2, .42, .56), (0, .02, .4, .43, .5), (0, 0, 1.2, .47, .48), (0, 0, 1.3, .52, .52), (0, 0, 1.85, .54, .54), (0, 0, 1.95, .4, .4)], yel, 16)
            with k.at(0, 0, 1.96, 0, 90):
                k.lathe([(.36, 0), (.12, .02), (.12, .2), (.02, .34)], 10 if k.fine else 6, 'steel')
                if k.fine:
                    for i in range(9):
                        a = 2*math.pi*i/9
                        k.box(.26*math.cos(a)-.05, -.02, .26*math.sin(a)-.05, .26*math.cos(a)+.05, .05, .26*math.sin(a)+.05, dark)
            for a in (.5, .5+math.pi):                      # propeller
                c, s = math.cos(a), math.sin(a)
                k.poly([(-.07*s, .07*c, 2.2), (.07*s, -.07*c, 2.24), (1.15*c+.05*s, 1.15*s-.05*c, 2.24), (1.2*c-.04*s, 1.2*s+.04*c, 2.2)], OAK)
                k.poly([(1.2*c-.04*s, 1.2*s+.04*c, 2.2), (1.15*c+.05*s, 1.15*s-.05*c, 2.24), (.07*s, -.07*c, 2.24), (-.07*s, .07*c, 2.2)], OAK)

            def wing(y, z0, half, chord, inner=0.):
                q = [(z0+chord*(.5-u), .055*math.sin(math.pi*u)**.7) for u in (0, .12, .35, .7, 1.)]
                g = np.array([[(x, y+.02*abs(x)*.6+h, z) for z, h in q]+[(x, y+.02*abs(x)*.6-h*.35, z) for z, h in q[::-1]] for x in (-half, -half+.35, -inner, inner, half-.35, half)])
                g[0, :, 2] = z0+(g[0, :, 2]-z0)*.55
                g[-1, :, 2] = z0+(g[-1, :, 2]-z0)*.55
                k.sheet(g, yel, flip=True, along=False)
                k.sheet(g, yel, flip=False, along=False)
            wing(1.32, .15, 5.3, 1.5)
            wing(-.42, -.25, 5., 1.4)
            wing(.22, -5.6, 1.6, .9)
            k.poly([(.02, .2, -5.3), (.02, 1.25, -5.9), (.02, 1.25, -6.35), (.02, .1, -6.45)], yel)
            k.poly([(-.02, .1, -6.45), (-.02, 1.25, -6.35), (-.02, 1.25, -5.9), (-.02, .2, -5.3)], yel)
            for s in (-1, 1):
                a = [(s*3.6, -.38, .1), (s*3.6, -.38, -.7), (s*.35, .4, .5), (s*.35, .4, -.3)]
                b = [(s*3.7, 1.32, .5), (s*3.7, 1.32, -.3), (s*.75, 1.3, .5), (s*.75, 1.3, -.3)]
                k.bars(a, b, .05, dark, .08)
                k.bars([(s*3.6, -.36, .1), (s*.4, -.38, .2)], [(s*.8, 1.3, .4), (s*3.65, 1.3, .45)], .012, 'steel')
                k.bars([(s*.35, -.3, .5), (s*.35, -.3, -.4)], [(s*.95, -1.12, .55)]*2, .06, dark)
                with k.at(s*1.02, -1.12, .55, 0, 0, 90):
                    k.lathe([(.1, -.09), (.3, -.09), (.35, 0), (.3, .09), (.1, .09)], 14 if k.fine else 7, ink(26, 26, 26))
                    k.lathe([(0, -.091), (.18, -.092)], 10, 'alu', cap=False)
            k.box(-4.6, -.72, -1.05, 4.6, -.68, -1.01, 'steel')      # the spray bar
            for x in np.arange(-4.4, 4.5, .55):
                k.box(x-.015, -.8, -1.05, x+.015, -.7, -1.01, dark)
            k.box(-.33, .5, -1.75, .33, .55, -.95, dark)
            k.poly([(-.3, .5, -.95), (.3, .5, -.95), (.24, .85, -1.1), (-.24, .85, -1.1)], ('glass'), uv=[(-7, 0)]*4)
            with k.at(0, -.1, -5.9):
                k.bars([(0, 0, 0)], [(0, -.32, -.25)], .05, dark)


def lantern_court(k):
    """A paved court of 9 x 9 m behind an open gateway: four doors, four pairs of steps, hooks for lanterns above each."""
    wall, tile, dark = ('brick_blue', rgb(214, 214, 210)), ('slate', rgb(170, 176, 172)), (G, rgb(60, 40, 34))
    k.box(-4.5, -.5, -9., 4.5, .012, 0, 'yorkstone', 'd')

    def range_(w, d, h=2.9):
        """One side: a wall w long facing z, its roof running up away from the court."""
        k.wall(-w/2, -DEEP, w/2, h, 0, wall, [rect(0, .32, 1.3, 2.2)], .25, open_=False)
        k.box(-.65, .32, -.25, .65, 2.52, -.2, dark)
        k.box(-.02, .32, -.2, .02, 2.52, -.17, ink(30, 22, 20))
        for x in (-.75, .75):
            k.box(x-.1, .0, -.02, x+.1, 2.72, .1, dark)
        k.box(-.95, 2.52, -.02, .95, 2.75, .12, dark)
        k.box(-1.1, -.3, 0, 1.1, .16, .75, 'granite', 'd')
        k.box(-.95, -.3, 0, .95, .32, .42, 'granite', 'd')
        for s in (-1, 1):
            if w > 5:
                with k.at(s*w*.32, 1.1, 0):
                    window(k, 1.1, 1.1, 0, bars=(4, 4), frame=dark)
        k.poly([(-w/2, h-.12, .55), (w/2, h-.12, .55), (w/2, h+1.1, -d), (-w/2, h+1.1, -d)], tile)
        k.poly([(-w/2, h-.2, .55), (-w/2, h+.02, 0), (w/2, h+.02, 0), (w/2, h-.2, .55)], dark)
        k.box(-w/2, h-.22, .5, w/2, h-.1, .58, dark)
        for s in (-1, 1):
            k.box(s*1.05-.02, 2.4, 0, s*1.05+.02, 2.44, .42, 'steel')
    with k.at(0, 0, -8.4):
        range_(9., .6)
    for s in (-1, 1):
        with k.at(s*3.9, 0, -4.4, -s*90):
            range_(7.9, .6)
        a, b = sorted((s*1.3, s*4.5))
        k.box(a, -DEEP, -.3, b, 2.9, 0, wall, 'd')
        k.box(a-.1, 2.9, -.45, b+.1, 3.02, .15, tile)
    with k.at(0, 0, -.3, 180):                              # the fourth door is the gate itself, open
        for s in (-1, 1):
            k.box(s*1.3-.12, 0, -.35, s*1.3+.12, 3.1, .05, dark)
            k.box(s*1.05-.02, 2.6, .05, s*1.05+.02, 2.64, .42, 'steel')
        k.box(-1.5, 2.85, -.35, 1.5, 3.15, .05, dark)
        k.box(-1.8, 3.15, -.55, 1.8, 3.27, .25, tile)
    k.box(-.35, 0, -4.7, .35, .5, -4.1, 'granite', 'd', bevel=.03)
    k.box(-.42, .5, -4.77, .42, .58, -4.03, 'granite', bevel=.02)


def lantern(k, lit=True):
    """Hangs from the origin."""
    m = ('lamp', rgb(255, 40, 24)) if lit else (C, rgb(120, 34, 30))
    n = 14 if k.fine else 7
    k.line([(0, 0, 0), (0, -.12, 0)], .008, ink(30, 24, 22))
    k.lathe([(.07, -.42), (.15, -.38), (.19, -.27), (.15, -.17), (.07, -.13)], n, m, cap=False)
    for y in (-.13, -.44):
        k.lathe([(.075, y), (.075, y+.025), (0, y+.026)], n, 'gilt')
    k.bars([(.02*i-.02, -.44, 0) for i in range(3)], [(.02*i-.02, -.62, 0) for i in range(3)], .006, (C, rgb(190, 40, 30)))


def cinder(r, x0, z0, x1, z1):
    """Edge of a burnt place: a crooked oblong."""
    out = []
    for (ax, az), (bx, bz) in zip(((x0, z0), (x1, z0), (x1, z1), (x0, z1)), ((x1, z0), (x1, z1), (x0, z1), (x0, z0))):
        n = max(2, int(math.dist((ax, az), (bx, bz))/.7))
        out += [(ax+(bx-ax)*i/n+r.uniform(-.1, .1), az+(bz-az)*i/n+r.uniform(-.1, .1)) for i in range(n)]
    return out


def junk_yard(k):
    """Walls on three sides, a gate at the street, a lean-to at the back. The plot is 9 x 7 m."""
    for a in ((-4.5, -7., -4.3, 0), (4.3, -7., 4.5, 0), (-4.5, -7., 4.5, -6.8)):
        k.box(a[0], -DEEP, a[1], a[2], 2.3, a[3], 'brick_stock', 'd')
        k.box(a[0]-.05, 2.3, a[1]-.05, a[2]+.05, 2.38, a[3]+.05, SAND)
    for s in (-1, 1):
        a, b = sorted((s*1.7, s*4.5))
        k.box(a, -DEEP, -.2, b, 1.5, 0, 'brick_stock', 'd')
        k.box(s*1.7-.2, -DEEP, -.3, s*1.7+.2, 2.1, .1, 'brick_stock', 'd')
    tin = ('corrugated', rgb(150, 130, 116))
    k.poly([(-4.3, 2.0, -4.9), (4.3, 2.0, -4.9), (4.3, 2.45, -6.8), (-4.3, 2.45, -6.8)], tin)
    k.poly([(-4.3, 1.96, -4.9), (-4.3, 2.4, -6.8), (4.3, 2.4, -6.8), (4.3, 1.96, -4.9)], tin)
    for x in (-4.2, -1.4, 1.4, 4.2):
        k.box(x-.05, -.3, -4.98, x+.05, 2.0, -4.88, TIMBER)
    r = Random(8)
    for i in range(7):                                      # what else a dealer has
        with k.at(-3.6+.55*i, 0, -6.1+.2*r.random(), r.uniform(-30, 30)):
            k.box(-.22, -.1, -.2, .22, .5+.6*r.random(), .2, (C, (rgb(120, 84, 54), rgb(150, 150, 140), rgb(84, 96, 88))[i % 3]), 'd', bevel=.02)


def chapel(k):
    """A mission hall of flint and brick, one room under a steep roof, a bell on its gable. The plot is 6.6 x 10 m; its door is a model of its own."""
    wall, x, z0, z1, h, r = ('rustic', rgb(206, 200, 190)), 2.7, -9.4, -1., 3.4, 3.2
    holes = [(s, pointed(q, 1.2, .62, 1.7)) for s in (1, 3) for q in (-2.6, 0, 2.6)]
    walls(k, -x, z0, x, z1, h, wall, holes)
    for s, o in holes:
        f, d = on(k, -x, z0, x, z1, s)
        with f:
            k.ngon(o, d-.18, 'stained', np.tile((0., 0.), (len(o.p), 1)))
            k.around(o, .1, d, .05, SAND)
    for z, s in ((z1, 1), (z0, -1)):
        k.poly([(-x, h, z), (x, h, z), (0, h+r, z)][::s], wall)
    for s in (-1, 1):
        a = [(s*(x+.25), h-.25*r/x, z1+.12), (s*(x+.25), h-.25*r/x, z0-.12), (0, h+r, z0-.12), (0, h+r, z1+.12)]
        k.poly(a[::s], 'slate')
        k.poly([(p, q-.1, t) for p, q, t in a][::-s], TIMBER)
        for z in np.linspace(z0+.4, z1-.4, 4):
            k.box(min(s*x, s*(x+.35)), -DEEP, z-.2, max(s*x, s*(x+.35)), 2.4, z+.2, 'brick_red', 'd')
    k.ngon(disc(0, h+1., .36, 12), z1+.01, 'stained', np.tile((0., 0.), (12, 1)))
    for s in (-1, 1):
        k.box(s*.32-.07, h+r-.35, z1-.3, s*.32+.07, h+r+.75, z1+.05, SAND)
    k.box(-.45, h+r+.75, z1-.38, .45, h+r+.87, z1+.12, SAND)
    k.lathe([(.2, h+r+.12), (.17, h+r+.2), (.12, h+r+.5), (0, h+r+.56)], 10 if k.fine else 5, 'copper', (0, 0, z1-.13), cap=False)


def ruin(k, w=3., h=2.5, seed=1, thick=.55):
    """A stump of an old cloister wall, its front at z = 0."""
    r = Random(seed)
    n = 9 if k.fine else 5
    p = [(-w/2, -.6)]+[(w/2, -.6)]+[(w/2-w*i/(n-1), h*(1-.55*(2*i/(n-1)-1)**2)*r.uniform(.88, 1.)) for i in range(n)]
    k.plate(p, [], -thick, 0, ('rustic', rgb(214, 208, 192)), back=True, edge=True)
    for i in range(6 if k.fine else 2):
        s = r.uniform(.1, .24)
        with k.at(r.uniform(-w/2, w/2), 0, r.choice((-1, 1))*r.uniform(.5, .9)-.3, r.uniform(0, 90)):
            k.box(-s, -.1, -s*.7, s, s*.8, s*.7, ('rustic', rgb(200, 196, 180)), 'd', bevel=.02)


def garden_steps(k, run=12., rise=3.):
    """A flight up a slope from z = 0 to z = -run, in pairs with landings of gravel; a rail on one side."""
    n = max(4, int(round(rise/.16)))
    k.steps(-.75, .75, 0, 0, rise, SAND, run/n, n)
    k.rail([(.85, 0, 0), (.85, rise, -run)], .9, (G, rgb(40, 44, 42)), 2., 1, .02, .02)


def wire_fence(k, n=9, step=2.6):
    """Posts and three wires, x along them."""
    for i in range(n):
        x = (i-(n-1)/2)*step
        with k.at(x, 0, 0, i*9, i*5 % 7-3):
            k.box(-.05, -.4, -.05, .05, 1.1+.05*(i % 3), .05, ('bark', rgb(200, 190, 176)), 'd')
    for y in (.35, .68, 1.0):
        k.line([((i-(n-1)/2)*step, y-(.03 if j else 0), .055) for i in range(n) for j in (0,)], .008, 'steel')


def car_roof(k):
    """What shows of a small car that stands in a river: roof, pillars, a line of door tops. y = 0 is the water; its nose to z. Two men stood on it: dry prints of their shoes."""
    m, glass = (G, rgb(168, 60, 48)), 'glass'
    t = np.linspace(-1, 1, 7 if k.fine else 4)
    sill, top = [(-.70, -1.45), (.70, -1.45), (.72, .95), (-.72, .95)], [(-.54, -1.05), (.54, -1.05), (.55, .35), (-.55, .35)]
    k.box(-.78, -.5, -1.9, .78, .04, 1.9, m, 'd', bevel=.03)
    for i in range(4):
        j = (i+1) % 4
        a, b = sill[i], sill[j]
        c, d = top[j], top[i]
        k.poly([(b[0], .04, b[1]), (a[0], .04, a[1]), (d[0], .44, d[1]), (c[0], .44, c[1])], glass, uv=[(-7, 0)]*4)
        k.bars([(a[0], .04, a[1])], [(d[0], .45, d[1])], .06, m)
    x, z = np.meshgrid(t, t, indexing='ij')
    k.sheet(np.stack([.56*x, .45+.05*(1-x*x)*(1-z*z)+.0*x, -.35+.72*z], -1), m, flip=True)
    k.sheet(np.stack([.56*x, .44+0*x, -.35+.72*z], -1), ink(40, 36, 34))
    dry = ink(206, 96, 78)
    for u, v, a in ((-.24, -.62, 10), (-.1, -.6, -6), (.12, -.1, 170), (.27, -.12, 186)):
        c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
        for q in ([(-.042, -.02), (.042, -.02), (.05, .06), (.038, .14), (-.03, .145), (-.046, .06)], [(-.032, -.12), (.032, -.12), (.034, -.05), (-.034, -.05)]):
            p = [(u+x_*c+z_*s, .512, v-x_*s+z_*c) for x_, z_ in q]
            k.poly(p[::-1], dry, n=(0, 1., 0))
