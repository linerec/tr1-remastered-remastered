"""The Sovereign, 1936: a foyer with a box office like the bridge of a small liner, and behind two pairs of doors the hall,
three hundred seats in plush, where LAST TRAM TO MARSH END runs at a quarter past two, half past five and a quarter past eight.

It fills the gap in the cinema's front (landmarks.py, plug 'sovereign'): five pairs of doors, 11.2 metres. The house is wider behind
its rounded corners, so the room is too: SHAPE. The film is drawn as it runs (city_rooms_sovereign.cpp).
"""
import math
from functools import partial
from random import Random

import numpy as np
from shapely.geometry import Polygon

import paint_sovereign  # noqa: F401
import things_sovereign  # noqa: F401
from kit import rect, rgb
from room_kit import FRONT, LIT, SHINY, WALL
from room_parts import glazed, hole
from things_card import hang_shut
from sightsof import sight

NARROW, WIDE = 5.42, 10.40                                    # half widths: between the doors, behind the rounded corners
STEP, FOYER, BACK = -5.70, -11.00, -32.30                     # where it widens; the wall to the hall; the wall behind the screen. No room reaches
#                                                               further than 32.7 metres: its corners are millimetres in sixteen bits
LOW, HIGH = 4.55, 10.0
W, D = 2*WIDE, -BACK-WALL
AISLE = 4.50                                                  # doors to the hall, and the aisles that begin at them
DOORS = (-4.4, -2.2, 0., 2.2, 4.4)
ROWS, FIRST, PITCH = 11, -14.6, 1.16                          # seats: the last row first, as one comes in
SCREEN = (10.0, 7.3, 1.45, BACK+.42)                          # wide, high, its lower edge, its plane
SHAPE = [(-NARROW, -WALL), (NARROW, -WALL), (NARROW, STEP), (WIDE, STEP), (WIDE, BACK), (-WIDE, BACK), (-WIDE, STEP), (-NARROW, STEP)]

BLACK, CREAM = ('faience', rgb(44, 46, 50)), ('stucco', rgb(248, 236, 206))
BUFF, GILT = ('stucco', rgb(232, 206, 158)), ('gilt', rgb(255, 232, 190))
CHROME, WOOD = 'chrome', ('oak', rgb(128, 76, 46), SHINY)
RED, PLUSH = ('gloss', rgb(150, 34, 36), SHINY), ('cloth', rgb(150, 26, 38))
GLOW = ('stucco', rgb(255, 238, 206), LIT)
BULB, ROSE = (1.0, .82, .60), (1.0, .56, .40)


def times(c, k):
    return tuple(v*k for v in c)


# ---------------------------------------------------------------------------------------------------- the front
def front(k):
    """Five pairs of doors in black faience, chrome between; the middle pair opens."""
    s = k.site
    ground = getattr(s, 'ground', lambda x, z: -s.step)
    foot = min(s.foot, ground(s.left, .1), ground(s.right, .1))-.06
    pairs = [hole(x-.95, 0, x+.95, 2.46) for x in DOORS]
    fans = [hole(x-.95, 2.58, x+.95, 3.36) for x in DOORS]
    with k.of(group=FRONT):
        k.plate([(s.left, foot), (s.right, foot), (s.right, s.head), (s.left, s.head)], [*pairs, *fans], -WALL+.1, 0, BLACK, reveal=('gloss', rgb(30, 30, 34), SHINY))
        k.box(s.left, foot, 0, s.right, -.01, .30, ('limestone', rgb(150, 146, 142)), 'bd', bevel=.012)
        k.box(s.left, 3.62, 0, s.right, 3.70, .05, CHROME, 'b')
        k.box(-.95, -.02, -WALL+.1, .95, .003, .0, ('limestone', rgb(168, 160, 148)), 'd')       # a sill of stone: black tile looked like a hole
        for x in (-5.5, -3.3, -1.1, 1.1, 3.3, 5.5):
            k.box(x-.07, 0, 0, x+.07, 3.55, .05, CHROME, 'b', bevel=.01)
    for i, (q, f) in enumerate(zip(pairs, fans)):
        glazed(k, f, CHROME, cols=2, z=-.13, bar=.04, rim=.05, clear=.86)
        if i != 2:
            glazed(k, q, CHROME, cols=2, z=-.13, bar=.09, rim=.06, clear=.86)
            for g, z in ((FRONT, -.09), (None, -.17)):       # bars across, one leans on them and they are locked
                with k.of(group=g) if g else k.of():
                    k.box(q.lo[0]+.08, 1.02, z-.012, q.hi[0]-.08, 1.08, z+.012, CHROME)
    q = pairs[2]
    leaf(k, q.lo[0], 0., q.hi[1], 'street', True)
    hang_shut(k, 'sovereign', (q.lo[0]+.024)/2, 1.50, -.1265)
    leaf(k, 0., q.hi[0], q.hi[1], 'street2', False)
    k.marks['door'] = (0., 1.7, 2.46)
    k.use('door', 0, 1.0, -.4)
    k.solid(s.left, -WALL, -.88, 0, -.9, s.head, True)
    k.solid(.88, -WALL, s.right, 0, -.9, s.head, True)
    k.solid(-.88, -WALL, .88, 0, 2.42, s.head, True)


def leaf(k, a, b, top, name, left):
    """Half of the middle pair: chrome, one pane, a handle like half a gramophone record."""
    x0, x1, y0, y1, z = a+(.03 if left else .006), b-(.006 if left else .03), .012, top-.03, -.13
    m, w = (x0+x1)/2, (x1-x0)/2
    q = rect(m, .24, 2*w-.18, y1-.36)
    with k.leaf(name, x0 if left else x1, 0, z, 92. if left else -92.) as i:
        for turn in (0, 180):
            with k.at(m, 0, z, turn=turn):
                k.plate([(-w, y0), (w, y0), (w, y1), (-w, y1)], [q.moved(-m)], 0, .022, CHROME, edge=turn == 0)
                x = (w-.10)*(1 if (turn == 0) == left else -1)
                e = -1 if x > 0 else 1
                half = [(x+e*.26*math.sin(math.pi*j/12), 1.16-.26*math.cos(math.pi*j/12)) for j in range(13)]
                for out, way in ((.040, 1), (.034, -1)):     # a disc cut in two, seen from both sides
                    k.poly([(a, b, out) for a, b in half[::way if e > 0 else -way]], RED)
        with k.of(group=f'pane{i}', dark=True, shade=False):
            k.rect(q.lo[0], q.lo[1], q.hi[0], q.hi[1], z, 'glass', uv=[(0, 0), (q.w, 0), (q.w, q.h), (0, q.h)])
    k.window(x0, y0, x1, y1, z-.02, i, .86)


# ---------------------------------------------------------------------------------------------------- the shell
def wall(k, a, b, h, m, holes=(), y=0., deep=.2, reveal=None):
    """From a to b of the plan, seen from the left of the way: m may be a paper (name, metres)."""
    l, turn = math.dist(a, b), math.degrees(math.atan2(-(b[1]-a[1]), b[0]-a[0]))
    with k.at((a[0]+b[0])/2, 0, (a[1]+b[1])/2, turn=turn):
        c = [(-l/2, y), (l/2, y), (l/2, h), (-l/2, h)]
        if isinstance(m, tuple) and isinstance(m[1], float):
            with k.papered(*m):
                k.plate(c, holes, -deep, 0, None, reveal=reveal or CREAM)
        else:
            k.plate(c, holes, -deep, 0, m, reveal=reveal or m)


def shell(k):
    n, w = NARROW, WIDE
    k.marks.update(shape=SHAPE, height=LOW, ceiling=LOW, top=HIGH,
                   open=[(k.site.left-.02, 1.), (k.site.right+.02, 1.), (k.site.right+.02, STEP+.3), (w+.25, STEP+.3), (w+.25, BACK-.25), (-w-.25, BACK-.25), (-w-.25, STEP+.3), (k.site.left-.02, STEP+.3)])
    # ---- the foyer: terrazzo by the doors, carpet beyond
    with k.papered('sv_terrazzo', 1.8, 0xFFFFFFFF, True):
        k.floor(-n, STEP, n, -WALL, 0, None)
    with k.papered('sv_carpet', 1.6):
        k.floor(-w, FOYER, w, STEP, .008, None)
        for s in (-1, 1):                                    # the aisles, the way along the back, the way along the front
            k.floor(s*AISLE-.90, FIRST-ROWS*PITCH-.4, s*AISLE+.90, FOYER-.2, .008, None)
        k.floor(-AISLE+.90, -13.70, AISLE-.90, FOYER-.2, .008, None)
    k.floor(-w, BACK, w, FOYER-.2, 0, ('oak', rgb(66, 48, 40)))
    k.box(-n, 0, STEP-.03, n, .012, STEP+.03, GILT, 'd')
    k.box(-1.5, 0, -1.7, 1.5, .012, -WALL-.02, ('cloth', rgb(84, 34, 34)), 'd')
    k.lying('sv_mat', -1.48, -1.68, 1.48, -WALL-.04, .0145)
    k.tread((-w, 0, (BACK-WALL)/2), (w, 0, (BACK-WALL)/2), D/2+.2)
    k.floor(-n, STEP, n, -WALL, LOW, CREAM, up=False)
    k.floor(-w, FOYER, w, STEP, LOW, CREAM, up=False)
    for i, r in enumerate((3.6, 2.7, 1.8)):                  # rings in the ceiling, each lower than the last, light behind them
        k.lathe([(r-.32, LOW), (r-.32, LOW-.06-.07*i), (r, LOW-.06-.07*i), (r, LOW)], 56, CREAM, (0, 0, -8.35), cap=False)
        k.lathe([(r+.02, LOW-.004-.07*i), (r+.10, LOW-.004-.07*i)], 56, GLOW, (0, 0, -8.35), cap=False, ao=.6)
    pairs = [hole(x-.95, 0, x+.95, 2.46) for x in DOORS]+[hole(x-.95, 2.58, x+.95, 3.36) for x in DOORS]
    ribs = ('sv_ribs', 1.4)
    wall(k, (n, -WALL), (-n, -WALL), LOW, BUFF, [q.moved(-2*(q.lo[0]+q.hi[0])/2) for q in pairs], deep=.1, reveal=BUFF)
    for s in (-1, 1):
        a, b = (s*n, -WALL), (s*n, STEP)
        wall(k, *((b, a) if s < 0 else (a, b))[::-1], LOW, BUFF)
        a, b = (s*n, STEP), (s*w, STEP)
        wall(k, *((a, b) if s < 0 else (b, a)), LOW, ribs)
        a, b = (s*w, STEP), (s*w, FOYER)
        wall(k, *((b, a) if s < 0 else (a, b))[::-1], LOW, BUFF)
    ways = [hole(s*AISLE-.92, 0, s*AISLE+.92, 2.30) for s in (-1, 1)]
    wall(k, (-w, FOYER), (w, FOYER), LOW, ribs, ways, reveal=WOOD)
    with k.at(0, 0, FOYER):
        for a, b in ((-w, -AISLE-1.02), (-AISLE+1.02, AISLE-1.02), (AISLE+1.02, w)):
            band(k, a, b)
        for s in (-1, 1):
            x = s*AISLE
            k.around(ways[(s+1)//2], .12, 0, .05, CHROME)
            k.box(x-.62, 2.52, 0, x+.62, 2.86, .05, WOOD, 'b', bevel=.01)
            k.picture('sv_stalls', x-.58, 2.545, x+.58, 2.835, .053)
            for t in (-1, 1):                                # the doors stand open against the wall of the passage, portholes and all
                with k.at(x+t*.90, 0, -.10, turn=-t*96):
                    door(k, .88, 2.26)
    for s in (-1, 1):
        with k.at(s*w, 0, (STEP+FOYER)/2, turn=-90*s):
            band(k, (FOYER-STEP)/2, (STEP-FOYER)/2)
    # ---- for whoever runs into it
    for s in (-1, 1):
        x0, x1 = sorted((s*n, s*(w+.3)))
        k.solid(x0, STEP, x1, -WALL, 0, HIGH, True)
    for a, b in ((-w, -AISLE-.92), (-AISLE+.92, AISLE-.92), (AISLE+.92, w)):
        k.solid(a, FOYER-.2, b, FOYER, 0, HIGH, True)
    for s in (-1, 1):
        k.solid(s*AISLE-.92, FOYER-.2, s*AISLE+.92, FOYER, 2.30, HIGH, True)


def band(k, a, b):
    """Three lines of chrome on a red field at the height of a hand; a skirting."""
    k.box(a, 0, 0, b, .16, .03, WOOD, 'b', bevel=.008)
    k.box(a, 1.02, 0, b, 1.30, .012, RED, 'b')
    k.boxes([(a, y, .012, b, y+.022, .026) for y in (1.05, 1.149, 1.248)], CHROME, 'b')


def door(k, w, h):
    """Quilted leather, a round window. x from the hinge."""
    m = ('cloth', rgb(126, 30, 36), SHINY)
    k.box(0, .012, -.022, w, h, .022, m, bevel=.008)
    for z, t in ((.023, 0), (-.023, 180)):
        with k.at(w/2, 1.56, z, turn=t, tilt=90):
            k.lathe([(.17, 0), (.17, .008), (.13, .012), (.13, .002)], 24, CHROME, cap=False)
            k.lathe([(.13, .003), (0, .003)], 24, ('gloss', rgb(40, 46, 52), SHINY), cap=False)
        with k.at(w/2, 0, z, turn=t):
            k.box(-w/2+.02, .03, 0, w/2-.02, .26, .003, CHROME, 'b')
            k.box((w/2-.14)*(1 if t == 0 else -1)-.035, .98, 0, (w/2-.14)*(1 if t == 0 else -1)+.035, 1.20, .004, CHROME, 'b')


# ---------------------------------------------------------------------------------------------------- the foyer
def foyer(k, r):
    # ---- the box office: a round-nosed island, glass, a hood with the name
    with k.at(0, 0, -6.35):
        w, d = 1.35, .80
        p = [(-w, -d), (w, -d), (w, .0)]+[(w*math.cos(a), .55*math.sin(a)) for a in np.linspace(0, math.pi, 17)[1:-1]]+[(-w, .0)]
        p = p[::-1]
        k.sweep(p, [(0, 0), (0, .12)], ('gloss', rgb(30, 26, 26), SHINY), corner=False)
        k.sweep(p, [(.02, .12), (.02, 1.02)], RED, corner=False)
        for y in (.30, .56, .82):
            k.sweep(p, [(.02, y), (.045, y+.01), (.045, y+.04), (.02, y+.05)], CHROME, corner=False)
        k.sweep(p, [(.0, 1.02), (.09, 1.02), (.09, 1.07), (0, 1.07)], WOOD, corner=False)
        k.slab(p, 1.07, WOOD)
        k.sweep(p, [(.0, 2.12), (.12, 2.12), (.12, 2.56), (0, 2.56)], ('faience', rgb(244, 232, 200)), corner=False)
        k.slab(p, 2.56, CREAM)
        k.slab(p, 2.12, CREAM, up=False)
        for a in np.linspace(0, math.pi, 7):                 # posts of chrome, glass between
            k.tube([(w*math.cos(a), 1.07, .55*math.sin(a)), (w*math.cos(a), 2.12, .55*math.sin(a))], .013, CHROME, 7)
        g = [[(w*math.cos(a), 1.22, .55*math.sin(a)), (w*math.cos(a), 2.12, .55*math.sin(a))] for a in np.linspace(math.pi, 0, 19)]
        k.sheet(np.array(g)[::-1], 'glass', two=True)
        with k.at(0, 0, .55+.125):
            k.picture('sv_office', -.62, 2.20, .62, 2.48, 0)
        with k.at(0, 0, -d, turn=180):                        # its back, for who leaves: a door, a word
            k.box(-.42, .02, 0, .42, 1.98, .03, WOOD, 'b', bevel=.012)
            k.box(-w, 1.98, 0, w, 2.12, .02, CHROME, 'b')
            k.box(-w+.02, 1.07, -.03, w-.02, 2.12, 0, BUFF)
            with k.at(0, 0, -.03, turn=180):                 # and what whoever sells the tickets has in his back
                k.picture('sv_times', -.58, 1.24, .58, 2.02, .004)
            k.picture('sv_quiet', .50, 1.42, 1.26, 1.64, .004)
            k.picture('sv_clear', -1.26, 1.36, -.50, 1.70, .004)
        k.solid(-w-.1, -d, w+.1, .0, 0, 2.6)
        k.drum(0, .0, .62, 0, 2.6)
        k.put('sv_till', 0, 1.071, .16)
        k.mark('sv_ticket', .05, 1.126, .20)
        k.lamp(0, 2.02, -.1, times(BULB, .8), .1)
        k.lathe([(0, 2.105), (.16, 2.105)], 18, GLOW, (0, 0, -.1), cap=False)
        k.seat('serve', 0, -.48, 0, 'ActWork', post='counter')
        k.use('h_sv_ticket', 0, 1.1, -.4, 2.4)
    k.seat('queue', -.35, -5.05, 180, 'ActWait')
    k.seat('queue', .45, -4.55, 180, 'ActWait')
    # ---- sweets, to the left: a counter with rounded ends, the machine, the ices
    with k.at(-7.7, 0, -9.75):
        w = 1.75
        k.box(-w, .10, -.30, w, 1.0, .30, WOOD, 'd', bevel=.03)
        k.box(-w+.03, 0, -.27, w-.03, .10, .27, ('gloss', rgb(30, 26, 26)), 'd')
        k.boxes([(-w, y, .30, w, y+.025, .315) for y in (.25, .5, .75)], CHROME, 'b')
        k.box(-w-.04, 1.0, -.34, w+.04, 1.04, .34, ('gloss', rgb(244, 232, 200), SHINY), bevel=.012)
        k.solid(-w-.05, -.35, w+.05, .35, 0, 1.05)
        k.put('sv_popmachine', 1.18, 0, -.92)
        k.solid(.78, -1.26, 1.58, -.60, 0, 1.7)
        k.put('sv_tray', -1.15, 1.041, .02, 6)
        for i in range(7):
            k.put('sv_bag', -.10+i*.15, 1.041, -.16+.03*(i % 2), 40*i)
        k.seat('serve', -.25, -.72, 0, 'ActWork', post='counter')
        k.use('h_sv_pop', 0, 1.1, -.6, 2.6)
        k.seat('queue', -.3, .95, 180, 'ActWait')
        k.mark('sv_bag', .55, 1.041, .16)
    with k.at(-7.7, 0, FOYER):
        k.picture('sv_sweets', -1.2, 1.62, 1.2, 2.82, .02)
        k.around(rect(0, 1.62, 2.4, 1.2), .05, 0, .04, CHROME)
        k.lamp(0, 3.25, .6, times(BULB, .7), .08, (0, -.8, -.6), 0, .6)
    # ---- posters in chrome, times, clock, hats and opinions
    for x, z, t, n in ((-NARROW, -2.4, 90, 'sv_tram'), (NARROW, -2.4, -90, 'sv_fog'), (WIDE, -7.4, -90, 'sv_hat'), (WIDE, -9.4, -90, 'sv_cod')):
        with k.at(x, 0, z, turn=t):
            k.picture(n, -.62, 1.22, .62, 3.08, .02)
            k.around(rect(0, 1.22, 1.24, 1.86), .07, 0, .05, CHROME)
            k.lamp(0, 3.36, .42, times(BULB, .42), .05, (0, -.86, -.5), 0, .6)
            k.box(-.30, 3.30, .28, .30, 3.36, .40, CHROME, bevel=.01)
    with k.at(-NARROW, 0, -2.4, turn=90):
        k.mark('sv_poster', 0, 2.15, .02)
        k.use('sv_poster', 0, 1.6, .7, 1.1)
    with k.at(2.36, 0, FOYER):
        k.picture('sv_times', -.95, 1.55, .95, 2.86, .02)
        k.around(rect(0, 1.55, 1.9, 1.31), .05, 0, .04, CHROME)
        k.mark('sv_times', 0, 2.2, .02)
        k.use('sv_times', 0, 1.6, .7, 1.1)
    with k.at(0, 0, FOYER):
        with k.at(0, 4.02, .012):
            k.picture('sv_clock', -.42, -.42, .42, .42, .0)
            k.mark('sv_clock', 0, 0, .012)
    # ---- to the right: green leather, an ashtray nobody admits to, the stairs to the pigeons
    for x, z, t in ((6.35, -6.55, 20), (7.75, -6.35, -25)):
        k.put('sv_tub', x, .008, z, t+180)
        k.drum(x, z, .40, 0, .7)
        a = math.radians(t+180)
        k.seat('table', x+.02*math.sin(a), z+.02*math.cos(a), t+180, 'ActSitTalk' if t > 0 else 'ActSit', 0, 1, (x+.72*math.sin(a), z+.72*math.cos(a)))
    k.put('sv_ashstand', 7.05, .008, -6.75)
    k.drum(7.05, -6.75, .12, 0, .7)
    k.box(8.35, 0, FOYER, WIDE, 3.5, FOYER+.06, ('gloss', rgb(26, 22, 24)), 'b')          # stairs up into the dark
    for i in range(6):
        k.box(8.45, 0, FOYER+.06+i*.26, WIDE, .16*(6-i), FOYER+.06+(i+1)*.26, ('limestone', rgb(196, 186, 166), SHINY), 'bd')
    k.solid(8.35, FOYER, WIDE, FOYER+1.75, 0, 2.6)
    for z in (FOYER+1.95,):
        for x in (8.5, 10.15):
            k.put('sv_rope', x, .008, z)
        k.tube([(8.5+1.65*t, .92-.16*math.sin(math.pi*t), z) for t in np.linspace(0, 1, 11)], .018, PLUSH, 7)
        with k.at(9.32, .52, z+.02):
            k.picture('sv_circle', -.24, 0, .24, .16, .002)
            k.box(-.245, -.005, -.006, .245, .165, 0, CHROME)
        k.use('sv_circle', 9.3, .9, z+.35, 1.0)
        k.solid(8.4, z-.1, 10.3, z+.1, 0, 1.0)
    for x, z in ((-3.2, -3.0), (3.2, -3.0), (0, -3.0), (-7.7, -8.2), (7.7, -8.2)):
        k.put('sv_lamp', x, LOW, z)
        k.lamp(x, LOW-.55, z, times(BULB, 3.4), .30)
    k.lamp(0, LOW-.35, -8.6, times(BULB, 3.6), .5)


# ---------------------------------------------------------------------------------------------------- the hall
def hall(k, r):
    w = WIDE
    fabric = ('sv_fabric', 2.4)
    for s in (-1, 1):                                        # pleated cloth to the shoulder of the wall, then the coves
        a, b = (s*w, FOYER-.2), (s*w, BACK)
        wall(k, *((b, a) if s < 0 else (a, b))[::-1], 6.6, fabric)
        with k.at(s*w, 0, (FOYER-.2+BACK)/2, turn=-90*s):
            l = (FOYER-.2-BACK)/2
            k.box(-l, 0, 0, l, .9, .05, WOOD, 'b', bevel=.01)
            for y in (6.0, 6.3, 6.6):
                k.box(-l, y, 0, l, y+.10, .10+.10*(y-6.0)/.3, GILT, 'b', bevel=.02)
    wall(k, (w, FOYER-.2), (-w, FOYER-.2), HIGH, fabric, [hole(s*AISLE-.92, 0, s*AISLE+.92, 2.30) for s in (-1, 1)], reveal=WOOD)
    for i, (x, y) in enumerate(((w, 6.75), (w-1.5, 7.9), (w-3.2, 8.9), (w-5.2, HIGH))):       # the ceiling comes down in steps, light in each
        nx, ny = ((w-1.5, 7.9), (w-3.2, 8.9), (w-5.2, HIGH), (0, HIGH))[i]
        for s in (-1, 1):
            q = [(s*x, y, FOYER-.2), (s*nx, y, FOYER-.2), (s*nx, y, BACK), (s*x, y, BACK)]
            k.quads([q if s > 0 else q[::-1]], CREAM)
            if ny > y:
                q = [(s*nx, y, FOYER-.2), (s*nx, ny, FOYER-.2), (s*nx, ny, BACK), (s*nx, y, BACK)]
                k.quads([q if s > 0 else q[::-1]], ('stucco', rgb(236, 178, 132)))
                k.quads([[(s*(nx+.10), y-.005, FOYER-.2), (s*nx, y-.005, FOYER-.2), (s*nx, y-.005, BACK), (s*(nx+.10), y-.005, BACK)][::1 if s > 0 else -1]], ('stucco', rgb(255, 186, 120), LIT), ao=.35)
    for s in (-1, 1):                                        # shells of light along the walls, turned low
        for z in (-14.5, -18.8, -23.1, -27.4):
            with k.at(s*w, 3.9, z, turn=-90*s):
                k.put('sv_sconce', 0, 0, 0)
                k.lamp(0, .35, .40, times(ROSE, .55), .16)
    proscenium(k)
    seats(k, r)
    with k.at(0, 3.62, FOYER-.2, turn=180):                   # the window of the box, over the doors
        k.put('sv_projector', 0, 0, 0)
        k.mark('sv_box', 0, 0, .05)
    k.lamp(0, 6.8, -13.4, times(ROSE, 1.0), .4)
    k.solid(-WIDE, BACK, WIDE, BACK+1.35, 0, HIGH, True)


def proscenium(k):
    """Three frames of plaster one inside the other, the drapes, the stage. The screen itself is Things' (it lives)."""
    sw, sh, sy, sz = SCREEN
    for i in range(3):
        a, z = sw/2+.55+i*.95, BACK+.55+i*.38
        t = sy+sh+.30+i*.40
        m = ('stucco', (rgb(236, 196, 140), rgb(228, 178, 122), rgb(214, 160, 108))[i])
        for s in (-1, 1):
            x0, x1 = sorted((s*a, s*(a+1.1 if i < 2 else WIDE)))
            k.box(x0, 0, z-.40, x1, t+.55, z, m, 'bd', bevel=.06)
            k.box(*sorted((s*(a-.03), s*(a+.03)))[:1], .2, z, *sorted((s*(a-.03), s*(a+.03)))[1:], t, z+.02, GILT, 'b')
        k.box(-a-1.1, t, z-.40, a+1.1, t+.55 if i < 2 else HIGH, z, m, 'b')
    for s in (-1, 1):                                        # curtains at the sides, drawn
        g = []
        for j in range(33):
            x = s*(sw/2+.75-j*.045)
            z = BACK+.62+.075*math.sin(j*1.9)
            g.append([(x, .95, z), (x, sy+sh*.5, z), (x, sy+sh+.45, z)])
        k.sheet(np.array(g), PLUSH, two=True)
    g = []
    for j in range(97):                                      # the swag over it
        x = -sw/2-.7+(sw+1.4)*j/96
        z, y = BACK+.70+.055*math.sin(j*1.3), sy+sh-.10-.14*abs(math.sin(j*math.pi/16))
        g.append([(x, y, z), (x, sy+sh+.60, z)])
    k.sheet(np.array(g), PLUSH, two=True)
    k.rect(-sw/2-.4, .9, sw/2+.4, sy+sh+.6, sz-.05, ('gloss', rgb(14, 14, 16)))
    k.rect(-sw/2, sy, sw/2, sy+sh, sz-.02, ('stucco', rgb(196, 192, 184)))
    k.mark('sv_screen', 0, sy, sz)
    k.box(-WIDE+.4, 0, BACK+.2, WIDE-.4, .95, BACK+1.55, WOOD, 'bd', bevel=.03)
    k.box(-WIDE+.4, .95, BACK+.2, WIDE-.4, .98, BACK+1.62, GILT, 'b', bevel=.01)
    k.solid(-WIDE, BACK, WIDE, BACK+1.62, 0, 2.2)
    with k.at(0, 0, BACK+2.4):                                # the organ, down in its hole, under a cloth
        k.box(-.95, 0, -.55, .95, 1.05, .45, ('cloth', rgb(80, 60, 66)), 'd', bevel=.10)
        k.box(-1.15, 0, -.75, 1.15, .22, .65, GILT, 'd', bevel=.03)
        k.solid(-1.15, -.75, 1.15, .65, 0, 1.1)
        k.use('sv_organ', 0, .9, 1.0, 1.0)


def seats(k, r):
    """Three blocks, thirteen rows, a third of an evening's worth of people. They look to the screen."""
    blocks = ((-8.05, 2), (0., 4), (8.05, 2))                 # middle, how many threes
    free = []
    for j in range(ROWS):
        z = FIRST-j*PITCH
        for b, (m, n) in enumerate(blocks):
            for i in range(n):
                x = m+(i-(n-1)/2)*1.74
                k.put('sv_seat3', x, 0, z, 180)
                free += [(x+(q-1)*.58, z, b, j) for q in range(3)]
            half = n*1.74/2
            k.solid(m-half-.03, z-.18, m+half+.03, z+.24, 0, .95)
        if j in (3, 7, 11):                                   # lights at the ends of the rows, for feet
            for s in (-1, 1):
                k.box(*sorted((s*3.52, s*3.55))[:1], .14, z-.05, *sorted((s*3.52, s*3.55))[1:], .20, z+.05, ('stucco', rgb(255, 196, 120), LIT))
    hers = (.29, FIRST-6*PITCH)
    k.mark('sv_mine', hers[0], 0, hers[1], 180)
    k.use('sv_sit', hers[0], .8, hers[1], 4.6)
    taken = 0
    for x, z, b, j in sorted(free, key=lambda q: r.random()):
        if taken >= 88 or abs(z-hers[1]) < .2 and abs(x-hers[0]) < 1.3 or abs(x-hers[0]) < 1.0 and 0 < hers[1]-z < 3.:        # nobody with a hat before her
            continue
        side = -1 if x-blocks[b][0] < 0 else 1
        end = {0: -5.95, 1: side*3.95, 2: 5.95}[b]
        k.seat('bench', x, z-.05, 180, 'ActSit' if taken % 4 else 'ActSitTalk', 0, 40+j*3+b, (end, z-.40))
        taken += 1
    k.seat('work', -AISLE-.55, -12.55, 180, 'ActWait', post='usher')
    k.seat('work', AISLE+.40, -11.9, 0, 'ActWait', post='usher')


# ====================================================================================================
def sovereign(k):
    r = Random(1936)
    front(k)
    shell(k)
    foyer(k, r)
    hall(k, r)
    k.marks.update(eye=(0, 1.6, -4.2), high=False, name='The Sovereign')


def wall_up(town, lot, s, f, k):
    """The city's own cinema (civic.cinema) is a front and, 14 metres behind it, a box of brick that begins at the ground: a wall across our
    hall. It begins over our ceiling now; from the street the front hides what is gone."""
    from mesh import VERTEX
    from pack import MESH, THING
    things, meshes, v = town.get(b'THNG', THING), town.get(b'MESH', MESH), town.get(b'VERT', VERTEX).copy()
    ix, plug, done = town.get(b'INDX', '<u4'), things[s.thing], 0
    here = np.hypot(things['p'][:, 0]-plug['p'][0], things['p'][:, 2]-plug['p'][2]) < 1
    for m in sorted({int(q) for q in things['mesh'][here]}-{int(plug['mesh'])}):
        q, unit = meshes[m], 434./float(meshes[m]['scale'])
        for first, count in sorted({(int(a), int(b)) for a, b in zip(q['first'], q['count'])}):
            for t in ix[first:first+count].reshape(-1, 3)+int(q['base']):
                p = v['p'][t]/unit
                if v['n'][t[0]][2] > 120 and np.abs(p[:, 2]+14).max() < .05 and np.ptp(p[:, 0]) > 20 and p[:, 1].max() > 16:
                    top = t[int(p[:, 1].argmax())]
                    for i in t[p[:, 1] < .05]:               # its two lower corners, and the bricks stay as large as they are
                        up = (HIGH+1)*unit/float(v['p'][top][1])
                        v['uv'][i][1] = round(float(v['uv'][i][1])+(float(v['uv'][top][1])-float(v['uv'][i][1]))*up)
                        v['p'][i][1] = round((HIGH+1)*unit)
                        done += 1
    print(f'  the brick wall across the hall: {done} corners up to {HIGH+1:.0f} m', flush=True)
    assert done, 'the cinema of the city has no such wall any more: look at civic.cinema, then take this out'
    town.put(b'VERT', v)


PLACES = {'sovereign': dict(build=sovereign, site=partial(sight, 'sovereign', w=W, d=D, h=HIGH), town=wall_up, size=(W, D, HIGH), kind='works', walk='shop', hours=[(13.5, 23)]*7,
                            spare=('shut_sovereign', 'sv_seat1', 'sv_ticket', 'sv_bag', 'sv_hand_h', 'sv_hand_m'))}
