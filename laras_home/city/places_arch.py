"""Irene Eastwick, pianos: a workshop in one of the railway's arches, which tracks.py leaves open and tells about in the section ARCH.
Uprights from chapels and public houses, an iron frame on a chain, glue on a gas ring; every train that goes over makes
all the strings answer."""
import math
from random import Random

import numpy as np

import paint_arch  # noqa: F401
from kit import M, rgb
from lotsof import PRISM, S, Lot
from room_kit import DYE, FRONT, LIT, SHINY, WALL, Site
from room_parts import door_frame, door_leaf, frame, glazed, hole, shelf, steps_out
from things_card import hang_shut
from room_things import thing

G = 'gloss'
BULB = (1., .77, .55)
TUBE = (.86, 1., .93)
GREEN = (G, rgb(52, 74, 62), SHINY)
IRON = (G, rgb(28, 28, 30), SHINY)
WOODS = {'walnut': ('oak', rgb(104, 62, 38), SHINY), 'black': (G, rgb(20, 18, 18), SHINY), 'rosewood': ('oak', rgb(78, 34, 24), SHINY), 'oak': ('oak', rgb(158, 116, 74), SHINY)}
PALE = ('oak', rgb(226, 196, 150))
IVORY = (G, rgb(232, 224, 200), SHINY)
EBONY = (G, rgb(16, 15, 16), SHINY)


def arch_site(town, lots, taken):
    rows = np.frombuffer(town.sec[b'ARCH'][1], '<f4').reshape(-1, 10) if b'ARCH' in town.sec else ()
    if not len(rows):
        raise SystemExit('the railway has no open arch')
    ax, az, bx, bz, left, right, ground, spring, crown, side = (float(q) for q in rows[0])
    a, b = np.array([ax, -az])*M/S, np.array([bx, -bz])*M/S       # blocks: u east, v north
    e = (b-a)/np.linalg.norm(b-a)
    n = np.array([e[1], -e[0]])                                   # to the right of the line
    half, out = (right, n) if side > 0 else (left, -n)
    d = np.array([-out[1], out[0]])
    long = float(np.linalg.norm(b-a))
    mid = (a+b)/2+out*(half-.5)*M/S
    p, ring = town.get(b'PRSM', PRISM), town.get(b'RING', '<f4').reshape(-1, 2)/S
    want = a-n*left*M/S
    prism = -1
    for i, q in enumerate(p):
        if q['count'] == 4 and abs(ring[q['first']:q['first']+4]-want).sum(1).min() < .05 and q['high']-q['low'] > 2000:
            near = ring[q['first']:q['first']+4].mean(0)
            if np.linalg.norm(near-(a+b)/2) < 2.5:
                prism = i
    if prism < 0:
        raise SystemExit('the arch has lost its prism')
    q = p[prism]
    wide = long-1.6*M/S
    floor = ground*M+.12*M
    lot = Lot(-1, 0, mid-d*wide/2, d, wide, (crown-ground)*M, ground*M, ring[q['first']:q['first']+q['count']], prism, float(q['low']), float(q['high']), [], [], None, -1, 'works', 'railway', 1868)
    w = wide*S/M
    s = Site(w=long*S/M-2*1.46, d=left+right-.5-WALL-.75, h=(crown*M-floor)/M-.10, left=-w/2, right=w/2, foot=(ground*M-floor)/M, head=(crown*M-floor)/M, step=.10, door=w*.27, seed=1868)
    s.spring = (spring*M-floor)/M
    return lot, s, wide/2, floor


# ---------------------------------------------------------------------------------------------------- pianos
def upright(k, m, open_=False, lid=True, w=1.46, h=1.26, candles=False, keys='keys_whole'):
    """An upright piano, its back at z 0, the player at +z. open_: without its front, action and strings to be seen."""
    d = .60
    for s in (-1, 1):
        k.box(s*(w/2-.02)-.02, .05, .0, s*(w/2-.02)+.02, h-.03, .34, m, 'd', bevel=.006)
        k.box(s*(w/2-.03)-.03, .60, .30, s*(w/2-.03)+.03, .80, d, m, '', bevel=.012)          # cheeks
        k.box(s*(w/2-.05)-.035, .10, d-.11, s*(w/2-.05)+.035, .60, d-.05, m, 'du', bevel=.01)
        k.lathe([(.030, .22), (.042, .30), (.026, .40), (.04, .52), (.03, .58)], 12, m, (s*(w/2-.05), 0, d-.08), cap=False)
        k.box(s*(w/2-.06)-.05, .03, .02, s*(w/2-.06)+.05, .10, d-.02, m, 'd', bevel=.01)
        for z in (.06, d-.06):
            k.lathe([(.024, 0), (.024, .03)], 8, 'gilt', (s*(w/2-.06), 0, z))
    k.box(-w/2, .10, 0, w/2, h-.03, .03, ('planks', rgb(150, 116, 80)), 'd')                # one sees it over the keys, too
    k.box(-w/2+.03, .56, .28, w/2-.03, .635, d-.02, m, '', bevel=.008)                       # key bed
    k.box(-w/2+.03, .64, d-.04, w/2-.03, .665, d-.02, m, 'd')
    if lid:
        k.box(-w/2-.02, h-.03, -.005, w/2+.02, h, .37, m, '', bevel=.01)
    if not open_:
        k.box(-w/2+.04, .82, .26, w/2-.04, h-.03, .30, m, 'ud')
        for x0, x1 in ((-w/2+.10, -.27), (-.22, .22), (.27, w/2-.10)):
            k.box(x0, .90, .30, x1, h-.09, .306, m, 'b', bevel=.004)
        if candles:
            for s in (-1, 1):
                k.tube([(s*.42, 1.0, .305), (s*.42, .97, .37), (s*.42, 1.02, .40)], .007, 'gilt', 6)
                k.lathe([(.034, 1.02), (.018, 1.035), (.014, 1.06)], 10, 'gilt', (s*.42, 0, .40), cap=False)
        k.box(-w/2+.04, .12, .27, w/2-.04, .56, .30, m, 'du')
    else:
        # the iron, the strings over it, the hammers before them
        k.box(-w/2+.04, .12, .05, w/2-.04, h-.05, .07, ('planks', rgb(214, 180, 128)), 'b')
        k.picture('harp', -w/2+.05, .14, w/2-.05, h-.06, .115)
        for x0, x1 in ((-w/2+.05, -.36), (-.30, .10), (.16, .42), (.47, w/2-.06)):
            k.box(x0-.03, .16, .11, x0, h-.10, .135, 'gilt', 'b')
        k.box(-w/2+.05, h-.17, .11, w/2-.05, h-.06, .135, 'gilt', 'b', bevel=.004)
        for i in range(44):                                 # tuning pins, two rows of the four
            x = -w/2+.09+i*(w-.18)/43
            k.tube([(x, h-.10-.03*(i % 2), .135), (x, h-.10-.03*(i % 2), .165)], .0035, 'steel', 4)
        k.box(-w/2+.06, .855, .17, w/2-.06, .885, .20, PALE, 'b')                              # hammer rail
        k.box(-w/2+.06, 1.045, .215, w/2-.06, 1.065, .235, ('cloth', rgb(150, 34, 34)), 'b')
        for i in range(88):
            if i in (31, 32, 57):                           # those are on the bench
                continue
            x = (i-39)*.0137-.052
            k.box(x-.0022, .885, .200, x+.0022, 1.03, .205, PALE, 'bud')
            k.box(x-.0045, 1.015, .165, x+.0045, 1.045, .215, ('cloth', rgb(226, 220, 204)), 'd')
            k.box(x-.004, .80, .20, x+.004, .855, .235, PALE, 'bud')
        k.box(-w/2+.03, .10, .02, w/2-.03, .14, .30, m, 'd')
        k.tube([(-.10, .06, .28), (-.10, .055, .42)], .010, 'gilt', 6)
        k.tube([(.10, .06, .28), (.10, .055, .42)], .010, 'gilt', 6)
    # the keys
    x0 = -39*.0137-.055
    k.box(-w/2+.07, .635, .30, w/2-.07, .672, d-.05, (G, rgb(196, 186, 160)), 'db')
    k.lying(keys, x0-.002, .315, x0+52*.0232, d-.045, .6725, flags=SHINY)
    for i in range(88):
        if (i+9) % 12 in (1, 3, 6, 8, 10):
            x = (i-39)*.0137-.047
            k.box(x-.0050, .672, .315, x+.0050, .686, .455, EBONY, 'db', bevel=.002)
    return h


OUTLINE = [(8, 470), (504, 470), (504, 220), (430, 130), (300, 76), (170, 34), (60, 10), (8, 40)]


def cut_out(k, name, x0, y0, x1, y1, z, flags=0, flip=False):
    """The iron frame of a grand, cut out along its outline."""
    uv = np.array(OUTLINE, float)/(512, 480)
    if flip:
        uv = uv[::-1]
    p = [((x1-(x1-x0)*u) if flip else (x0+(x1-x0)*u), y1-(y1-y0)*v, z) for u, v in uv]
    n = len(p)
    k._put(p, np.tile((0, 0, 1.), (n, 1)), ('@'+name, None, flags), 1., uv, [(0, i, i+1) for i in range(1, n-1)])


@thing
def hammer_up(k):
    k.box(-.0022, 0, -.0025, .0022, .145, .0025, PALE, 'd')
    k.box(-.0045, .13, -.035, .0045, .16, .015, ('cloth', rgb(236, 230, 214)))


@thing
def gluepot(k):
    k.lathe([(.055, 0), (.075, .02), (.078, .11), (.070, .115), (.068, .09)], 14, IRON, cap=False)
    k.lathe([(.066, .10), (0, .101)], 14, (G, rgb(120, 66, 20), SHINY))
    k.tube([(0, .10, 0), (.05, .17, .03)], .006, PALE, 5)


@thing
def jar(k):
    """Screws, pins, the feet of dead castors."""
    k.lathe([(.036, 0), (.038, .008), (.038, .085), (.030, .098), (.031, .11)], 12, 'glass', cap=False)
    k.lathe([(.034, .004), (.034, .055), (0, .06)], 10, ('steel', DYE), cap=False)
    k.lathe([(.033, .108), (.033, .122), (0, .123)], 12, (G, rgb(180, 160, 90)))


@thing
def spool(k):
    """Piano wire on its ring."""
    for r_, y in ((.13, .012), (.135, .02), (.128, .028)):
        a = np.linspace(0, math.tau, 25)
        k.tube([(r_*math.cos(q), y, r_*math.sin(q)) for q in a], .006, ('steel', DYE), 4, cap=False)


@thing
def lamp_shade(k):
    """An enamelled shade on a long flex, white below."""
    k.tube([(0, 1.6, 0), (0, .16, 0)], .004, IRON, 4)
    k.lathe([(.186, .0), (.19, .0), (.10, .09), (.035, .12), (.03, .17)], 20, (G, rgb(36, 66, 54), SHINY))
    k.lathe([(0, .112), (.03, .11), (.10, .084), (.186, .0)], 20, (G, rgb(240, 238, 228), LIT), ao=.09, cap=False)
    k.lathe([(0, -.012), (.028, .012), (.03, .04), (.016, .085)], 12, (G, rgb(255, 236, 200), LIT), ao=1., cap=False)


def arched(k, w, spring, crown, z, m, n=24, y0=0., holes=(), back=False, z0=None):
    """A wall as wide as the vault, seen from +z."""
    t = np.linspace(0, math.pi, n+1)
    pts = [(-w/2, y0), (w/2, y0)]+[(w/2*math.cos(a), spring+(crown-spring)*math.sin(a)) for a in t]
    k.plate(pts, list(holes), z-.02 if z0 is None else z0, z, m)


def arch_pianos(k):
    s, r = k.site, Random(1868)
    w, d, crown = s.w, s.d, s.h
    spring = s.spring
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    rise = crown-spring
    roof = lambda x: spring+rise*math.sqrt(max(0., 1-(2*x/w)**2))
    dx = float(np.clip(s.door, 1.2, x1-1.35))
    door = hole(dx-.50, 0, dx+.50, 2.12)
    look = hole(dx-2.62, .92, dx-.78, 2.12)
    top = [hole(c-.80, 3.10, c+.80, 4.25) for c in (-1.95, 0., 1.95)]
    gate = (-x1+1.15, -x1+1.15+2.7)                          # the big doors on the left, shut: x from, to
    brick = ('brick_stock', rgb(214, 200, 182))
    # ---- the front in the arch
    with k.of(group=FRONT):
        t = np.linspace(0, math.pi, 25)
        W, C, SP = (s.right-s.left)/2, s.head, spring
        pts = [(-W, s.foot), (W, s.foot)]+[(W*math.cos(a), SP+(C-SP)*math.sin(a)) for a in t]
        k.plate(pts, [door, look]+top, -WALL+.1, 0, brick, reveal=brick)
        k.box(gate[0]-.10, s.foot, 0, gate[1]+.10, 2.86, .05, GREEN, 'b')
        mid = sum(gate)/2
        for a, b in ((gate[0], mid-.008), (mid+.008, gate[1])):
            k.box(a, s.foot+.03, .05, b, 2.76, .09, ('planks', rgb(72, 100, 84)), 'b')
            for y in (.35, 1.40, 2.45):
                k.box(a+.02, y, .09, b-.02, y+.15, .12, ('planks', rgb(64, 90, 76)), 'b')
            q = 1 if a == gate[0] else -1
            for y in (.42, 2.52):                           # strap hinges
                k.box(min(a if q > 0 else b, (a if q > 0 else b)+q*.8), y, .12, max(a if q > 0 else b, (a if q > 0 else b)+q*.8), y+.05, .128, IRON, 'b')
        k.box(mid-.05, 1.12, .12, mid+.10, 1.24, .15, 'steel', 'b')
        k.box(-2.7, 4.52, 0, 2.7, 5.06, .10, (G, rgb(26, 40, 58)), 'b')
        k.picture('eastwick_sign', -2.64, 4.55, 2.64, 5.03, .101)
        k.picture('eastwick_card', dx+.62, 1.30, dx+.98, 1.86, .006)
        for x in (-1.6, 1.6):
            k.tube([(x, 5.05, .0), (x, 5.25, .25), (x, 5.18, .52)], .013, IRON, 6)
            k.lathe([(.11, 5.04), (.03, 5.16)], 12, GREEN, (x, 0, .52), cap=False)
            k.box(x-.05, 5.05, .47, x+.05, 5.055, .57, (G, rgb(255, 240, 210), LIT), 'u', ao=1.)
            k.lamp(x, 4.98, .5, tuple(.8*c for c in BULB), .05)
    k.solid(gate[0]-.1, 0, gate[1]+.1, .13, -.2, 2.8)
    glazed(k, look, GREEN, cols=3, rows=2, z=-.15, bar=.03, sill='sandstone', board=PALE)
    for q in top:
        glazed(k, q, GREEN, cols=3, rows=3, z=-.15, bar=.028, sill='sandstone')
    door_frame(k, door, GREEN, step='sandstone')
    door_leaf(k, door, GREEN, glass=(1.0, 1.92), left=False, knob='gilt', panels=2)
    hang_shut(k, 'eastwick', dx, 1.42)
    steps_out(k, door, 'sandstone')

    # ---- the vault: whitewash over soot over brick, and what the trains have shaken off
    t = np.linspace(math.pi, 0, 41)
    with k.papered('arch_wash', 1.9):
        zs = np.linspace(zf, zb, 9)
        g = np.array([[(w/2*math.cos(a), spring+rise*math.sin(a), z) for a in t] for z in zs])
        k.sheet(g, None, flip=False, smooth=True)
        for sd in ('left', 'right'):
            with k.against(sd):
                k.rect(-d/2, 0, d/2, spring, 0, None)
        with k.at(0, 0, zb):
            arched(k, w, spring, crown, 0., None)
        with k.at(0, 0, zf, turn=180):
            arched(k, w, spring, crown, 0., None, holes=[hole(-q.hi[0], q.lo[1], -q.lo[0], q.hi[1]) for q in [door, look]+top], z0=-.12)
            k.box(-gate[1], 0, 0, -gate[0], 2.8, .05, ('planks', rgb(150, 130, 104)), 'b')
            k.box(-gate[1]-.02, 1.15, .05, -gate[0]+.02, 1.29, .11, ('planks', rgb(120, 100, 80)), 'b')
    with k.papered('arch_floor', 2.6):
        k.floor(x0, zb, x1, zf, 0, None)
    k.boundary([(dx-.5, dx+.5)])
    k.tread((0, 0, zf+.35), (0, 0, zb-.2), w/2)

    # ---- the piano with its front off, by the window where the light is: her back to the room
    px, pz = -.70, -3.05
    with k.at(px, 0, pz, turn=0):
        upright(k, WOODS['walnut'], open_=True)
        k.mark('keys', 0, .675, .47, 0)
        k.solid(-.75, -.02, .75, .60, 0, 1.3)
    k.lathe([(.17, 0), (.05, .05), (.03, .10), (.028, .40), (.05, .44)], 14, WOODS['rosewood'], (px, 0, pz+.98), cap=False)
    k.lathe([(.18, .44), (.19, .47), (.18, .52), (.14, .54), (0, .545)], 20, ('cloth', rgb(104, 40, 36)), (px, 0, pz+.98), cap=False)
    k.drum(px, pz+.98, .17, 0, .5)
    k.use('piano', px, 1.0, pz+.75, .95)
    k.use('strings', px, 1.0, pz-.1, .001)
    with k.at(px-1.12, 0, pz+.10, turn=24):                  # its front stands beside it, sun faded
        with k.at(0, .30, 0, tilt=-10):
            k.box(-.66, -.30, -.02, .66, .12, .0, WOODS['walnut'], '', bevel=.004)
        k.solid(-.68, -.12, .68, .06, 0, .5)

    # ---- waiting along the left wall: chapel, two public houses, a front room
    for i, (m, z, o) in enumerate(((WOODS['oak'], -1.55, dict(candles=True)), (WOODS['black'], -3.15, {}), (WOODS['rosewood'], -4.75, dict(candles=True)))):
        with k.at(x0+.04, 0, z, turn=90):
            upright(k, m, keys='keys_gap' if i == 1 else 'keys_whole', **o)
            k.solid(-.75, 0, .75, .60, 0, 1.3)
            k.picture(('tag_chapel', 'tag_pub', 'tag_gran')[i], .30, 1.04, .44, 1.23, .312)
            if i == 1:                                      # rings of glasses, forty years of them
                k.lying('lid_rings', -.70, .02, .70, .35, 1.2615)
            if i == 2:
                k.box(-.45, 1.261, .06, .15, 1.30, .30, ('cloth', rgb(120, 120, 96)), 'd', bevel=.01)
                k.put('jar', .32, 1.261, .18, tint=rgb(150, 130, 80))
            if i == 0:
                metronome(k, -.40, 1.261, .18)
                metronome(k, .10, 1.261, .16, small=True)
                k.box(.30, 1.261, .06, .58, 1.36, .28, ('stucco', rgb(226, 218, 196)), 'd')

    # ---- the grand on its side, a blanket under it, against the back wall
    gx = -1.75
    with k.at(gx, .10, zb+.42, tilt=0):
        pts = [(-1.0, 0), (1.05, 0), (1.05, .74), (.80, 1.02), (.30, 1.18), (-.15, 1.30), (-.55, 1.42), (-.86, 1.40), (-1.0, 1.22)]
        k.plate(pts, [], -.14, .14, WOODS['black'], back=True, edge=True)
        inner = [(p[0]*.94+.0, p[1]*.92+.05) for p in pts]
        k.plate(inner, [], .12, .146, ('planks', rgb(226, 190, 130)))
        cut_out(k, 'grand_iron', -.96, .04, 1.0, 1.36, .152)
        k.box(-1.1, -.10, -.25, 1.15, -.02, .25, ('planks', rgb(130, 100, 70)), '')
        k.box(-1.0, -.03, -.20, 1.05, .015, .20, ('cloth', rgb(96, 100, 110)), 'd', bevel=.01)
        k.tube([(-.62, 1.40, .17), (-.62, .0, .20)], .012, ('cloth', rgb(180, 60, 40)), 5)
        k.tube([(.62, 1.06, .17), (.62, .0, .20)], .012, ('cloth', rgb(180, 60, 40)), 5)
        k.solid(-1.1, -.25, 1.15, .25, -.1, 1.4)
    for i, x in enumerate((-3.95, -3.70, -3.45)):            # its legs in the corner, and a lid
        with k.at(x, 0, zb+.20, tilt=-7):
            k.lathe([(.03, 0), (.045, .05), (.035, .12), (.06, .5), (.075, .58), (.075, .66)], 8, WOODS['black'], cap=False)
    k.solid(-4.1, zb, -3.3, zb+.35, 0, .7)

    # ---- an iron frame on a chain from the crown of the vault
    cx, cz = 1.55, -4.75
    cy = roof(cx)
    k.box(cx-.10, cy-.10, cz-.06, cx+.10, cy+.02, cz+.06, IRON, 'u')
    with k.at(cx, cy-.35, cz):
        k.box(-.09, -.12, -.09, .09, .14, .09, (G, rgb(180, 140, 40), SHINY), '', bevel=.02)
        k.tube([(0, .14, 0), (0, .35, 0)], .012, 'steel', 6)
        for i in range(int((cy-2.55)/.045)):
            k.box(-.011, -.16-i*.045, -.004, .011, -.12-i*.045, .004, 'steel', 'ud') if i % 2 else k.box(-.004, -.16-i*.045, -.011, .004, -.12-i*.045, .011, 'steel', 'ud')
        for i in range(34):                                 # the hand chain, which hangs in a bight
            u = i/33*2-1
            k.box(.12+u*.05-.005, -.2-1.8*(1-u*u)*.92-.02, .06, .12+u*.05+.005, -.2-1.8*(1-u*u)*.92+.02, .068, 'steel', '')
    with k.at(cx, .92, cz, turn=-28):
        k.tube([(-.42, 1.22, 0), (0, 1.60, 0), (.42, 1.18, 0)], .010, ('cloth', rgb(190, 176, 140)), 5)
        k.tube([(0, 1.60, 0), (0, 1.72, 0)], .012, 'steel', 6)
        cut_out(k, 'grand_iron', -.68, 0, .68, 1.24, .012, SHINY)
        with k.at(0, 0, 0, turn=180):
            cut_out(k, 'grand_iron_back', -.68, 0, .68, 1.24, .012, SHINY, True)
        for x, y0, y1 in ((-.66, .02, 1.22), (-.24, .02, 1.20), (.10, .02, 1.10), (.38, .02, 1.02), (.66, .02, .70)):
            k.box(x-.018, y0, -.022, x+.018, y1, .022, 'gilt', '')
        k.box(-.68, 0, -.022, .68, .05, .022, 'gilt', '')
        k.solid(-.7, -.12, .7, .12, -.9, 1.3)

    # ---- a lid on trestles, half polished
    tx_, tz_ = -1.15, -5.35
    for q in (-.48, .48):
        k.box(tx_+q-.03, .70, tz_-.30, tx_+q+.03, .77, tz_+.30, ('planks', rgb(170, 134, 90)), '')
        for a in (-1, 1):
            for b in (-1, 1):
                k.tube([(tx_+q+a*.02, .72, tz_+b*.22), (tx_+q+a*.16, 0, tz_+b*.28)], .018, ('planks', rgb(170, 134, 90)), 4)
    k.box(tx_-.76, .77, tz_-.20, tx_+.76, .795, tz_+.20, WOODS['rosewood'], '', bevel=.006)
    k.box(tx_-.76, .796, tz_-.20, tx_-.05, .797, tz_+.20, ('oak', rgb(120, 78, 56)), 'd')
    k.box(tx_-.12, .797, tz_-.05, tx_+.02, .835, tz_+.05, ('cloth', rgb(226, 220, 204)), 'd', bevel=.02)
    k.put('bottle_mixer', tx_+.34, .797, tz_-.10, 20)
    k.solid(tx_-.76, tz_-.30, tx_+.76, tz_+.30, 0, .85)

    # ---- the bench along the right wall
    bz0, bz1 = -5.55, -1.55
    bh = .88
    wood = ('planks', rgb(168, 134, 96))
    k.box(x1-.72, bh-.07, bz0, x1-.02, bh, bz1, wood, '', bevel=.006)
    for z in (bz0+.12, (bz0+bz1)/2, bz1-.12):
        for x in (x1-.66, x1-.10):
            k.box(x-.045, 0, z-.045, x+.045, bh-.07, z+.045, wood, 'du')
        k.box(x1-.66, .22, z-.03, x1-.10, .30, z+.03, wood, '')
    k.box(x1-.68, .30, bz0+.05, x1-.06, .325, bz1-.05, wood, '')
    k.solid(x1-.74, bz0, x1, bz1, 0, .9)
    for i in range(7):                                      # under it: felts in rolls, keyboards, boxes
        c = [(150, 34, 34), (40, 92, 60), (200, 192, 170), (60, 60, 66), (150, 34, 34), (180, 160, 120), (40, 92, 60)][i]
        with k.at(x1-.36, .325+.075, bz0+.35+i*.24, turn=90):
            k.box(-.10, -.07, -.28, .10, .05, .28, ('cloth', rgb(*c)), 'd', bevel=.03)
    for i in range(3):
        k.box(x1-.62, .325, bz1-1.55+i*.48, x1-.14, .52+.06*(i % 2), bz1-1.15+i*.48, ('planks', rgb(150, 120, 86)), 'd')
    with k.at(x1-.40, bh, bz1-.62, turn=-90):                # the vice
        k.box(-.10, 0, .24, .10, .10, .34, ('steel', rgb(90, 110, 130)), '', bevel=.012)
        k.box(-.10, .0, .12, .10, .10, .20, ('steel', rgb(90, 110, 130)), '', bevel=.012)
        k.tube([(0, .05, .30), (0, .05, .46)], .012, 'steel', 7)
        k.tube([(-.10, .05, .44), (.10, .05, .44)], .006, 'steel', 6)
    # a keyboard out of its bed with half its ivories off, the three missing hammers, small tools
    with k.at(x1-.38, bh, -3.55, turn=-90):
        k.box(-.64, 0, -.17, .64, .03, .17, PALE, 'd')
        k.lying('keys_bare', -.60, -.14, .60, .15, .0315)
        for i in range(52):
            if (i*7) % 3 == 0:
                k.box(-.60+i*.0231, .031, .0, -.60+i*.0231+.0215, .034, .15, IVORY, 'd')
    for i in range(3):
        k.put('hammer_up', x1-.62, bh+.006, -2.75+i*.05, turn=70+i*12, tilt=88)
    k.put('gluepot', x1-.30, bh+.075, -4.62)
    k.lathe([(.07, 0), (.07, .012), (.02, .02), (.045, .06), (.05, .07)], 12, IRON, (x1-.30, bh, -4.62), cap=False)          # on its gas ring
    k.lathe([(.040, .071), (.052, .074)], 14, (G, rgb(90, 140, 255), LIT), (x1-.30, bh, -4.62), ao=.5, cap=False)
    k.tube([(x1-.24, bh+.03, -4.62), (x1-.10, bh+.02, -4.75), (x1-.03, bh+.2, -4.9)], .008, ('cloth', rgb(170, 90, 60)), 5)
    for i in range(9):
        k.put('jar', x1-.10, bh, -2.95-i*.095, i*40, tint=(rgb(170, 150, 90), rgb(150, 150, 156), rgb(120, 80, 50))[i % 3])
    k.put('mug', x1-.60, bh, -4.15, 40, tint=rgb(200, 190, 170))
    k.lying('bench_plan', x1-.68, -5.4, x1-.12, -4.95, bh+.002)
    # tools on the wall, each with its shadow painted behind it; wire on pegs
    with k.against('right'):
        c = WALL+d/2                                        # local x = z+c
        tx = lambda z: z+c
        k.box(tx(-4.75), 1.18, 0, tx(-2.15), 1.86, .02, ('planks', rgb(196, 176, 140)), 'b')
        k.picture('tool_wall', tx(-4.73), 1.20, tx(-2.17), 1.84, .0205)
        for i in range(12):
            x = tx(-4.55)+i*.19
            l = (.24, .30, .20, .26, .34, .22)[i % 6]
            k.box(x-.012, 1.70-l*.45, .025, x+.012, 1.72, .045, PALE if i % 3 else (G, rgb(150, 40, 30), SHINY), 'b', bevel=.004)
            k.box(x-.005, 1.70-l, .03, x+.005, 1.70-l*.45, .04, 'steel', 'b')
            if i % 3 == 0:
                k.box(x-.045, 1.70-l-.03, .024, x+.045, 1.70-l, .046, 'steel', 'b', bevel=.004)
        frame(k, 'eastwick_father', tx(-1.62), 1.72, .26, .32)
        frame(k, 'eastwick_calendar', tx(-5.15), 1.62, .30, .40, border=.004)
        shelf(k, tx(-4.75), tx(-2.15), 1.98, PALE, deep=.20)
    for i, (z, y) in enumerate(((-5.75, 1.75), (-5.75, 1.40), (-6.10, 1.62), (-6.10, 1.28))):
        if z > zb+.2:
            k.put('spool', x1-.03, y, z, roll=90, tint=(rgb(190, 192, 196), rgb(200, 140, 90))[i % 2])
    for i in range(7):
        metronome(k, x1-.12, 2.005, -4.55+i*.36, small=i % 2 == 0, turn=-90)
    # ---- a stove, coal, a kettle: back right
    sx, sz = x1-1.15, zb+.62
    k.lathe([(.20, .10), (.23, .16), (.20, .30), (.22, .62), (.25, .66), (.14, .72), (.06, .73)], 16, IRON, (sx, 0, sz))
    for a in range(3):
        q = a*math.tau/3+.4
        k.box(sx+.17*math.cos(q)-.02, 0, sz+.17*math.sin(q)-.02, sx+.17*math.cos(q)+.02, .13, sz+.17*math.sin(q)+.02, IRON, '')
    k.box(sx-.09, .30, sz+.19, sx+.09, .46, sz+.225, IRON, 'b')
    k.box(sx-.07, .33, sz+.2255, sx+.07, .43, sz+.227, ('coals', rgb(255, 255, 255), LIT), 'b', ao=.6)
    k.lamp(sx, .38, sz+.40, (.62, .23, .06), .08)
    k.tube([(sx, .72, sz), (sx, 2.45, sz), (sx, 2.75, sz-.2), (sx, 3.0, zb-.05)], .065, IRON, 12, cap=False)
    k.lathe([(.085, .73), (.095, .78), (.08, .87), (.03, .90), (.012, .925)], 14, (G, rgb(60, 96, 120), SHINY), (sx+.03, 0, sz+.02))
    k.tube([(sx+.10, .80, sz+.05), (sx+.17, .87, sz+.09)], .012, (G, rgb(60, 96, 120), SHINY), 6)
    k.solid(sx-.27, sz-.27, sx+.27, sz+.27, 0, .9)
    k.put('scuttle', sx-.55, 0, sz-.05, 30)
    # a chair nobody has finished either, with the Courier on it
    k.put('chair_plain', sx-1.05, 0, sz+.25, 30, tint=rgb(150, 110, 70))
    k.solid(sx-1.27, sz+.03, sx-.83, sz+.47, 0, .5)
    for x, z, q in ((px+.9, pz+.15, .16), (x1-1.02, -2.35, .24), (x1-1.15, -4.0, .13), (px-.35, pz+1.35, .10)):       # sawdust, swept together or not
        k.lathe([(q, .001), (q*.7, q*.10), (q*.3, q*.22), (0, q*.26)], 12, ('stucco', rgb(214, 178, 120)), (x, 0, z), cap=False)
        for i in range(9):
            a, l = r.random()*6.28, q*r.uniform(1.0, 2.2)
            with k.at(x+l*math.cos(a), .003, z+l*math.sin(a), turn=r.random()*360):
                k.box(-.02, 0, -.004, .02, .008, .004, PALE, 'd')
    with k.at(px+1.02, 0, pz-.30, turn=20):                 # a broom that has given up
        k.box(-.17, 0, -.03, .17, .07, .03, ('cloth', rgb(170, 130, 70)), 'd')
        k.tube([(0, .07, 0), (.03, 1.25, -.34)], .012, PALE, 6)

    # ---- light: three shades on long flexes, a lamp on the bench, a tube over it
    for x, z in ((px+.35, pz+.55), (-2.35, -4.35), (cx-.25, cz+.9)):
        y = 2.42
        k.put('lamp_shade', x, y, z)
        k.tube([(x, y+1.6, z), (x, roof(x), z)], .004, IRON, 4)
        k.lamp(x, y+.0, z, tuple(6.5*c for c in BULB), .05, aim=(0, -1, 0), lo=.15, hi=.55)
        k.lamp(x, y-.05, z, tuple(1.5*c for c in BULB), .09)
    with k.at(x1-.30, bh, -2.35):
        k.lathe([(.07, 0), (.07, .02), (.012, .03)], 12, IRON, cap=False)
        k.tube([(0, .02, 0), (.05, .30, .05), (-.16, .52, .0)], .008, 'chrome', 6)
        with k.at(-.18, .50, 0, roll=-28):
            k.lathe([(.075, -.07), (.03, .02), (.02, .05)], 14, (G, rgb(170, 40, 30), SHINY), cap=False)
            k.lathe([(.071, -.068), (.028, .015)][::-1], 14, (G, rgb(250, 240, 220), LIT), ao=.15, cap=False)
        k.lamp(-.24, .40, 0, tuple(1.1*c for c in BULB), .04)
    k.put('tube_light', x1-.62, 2.86, -3.5, 90)              # over the bench, on two chains
    for q in (-.55, .55):
        k.tube([(x1-.62, 2.86, -3.5+q), (x1-.62, roof(x1-.62), -3.5+q)], .004, IRON, 4)
        k.lamp(x1-.62, 2.74, -3.5+q*.7, tuple(1.15*c for c in TUBE), .10)
    # ---- Irene Eastwick
    k.mark('keeper_oldwoman', 0, 0, 0)
    k.seat('serve', x1-1.02, -3.55, 90, 'ActWork')
    k.seat('serve', x1-1.02, -4.55, 90, 'ActStand')
    k.seat('serve', px+1.25, pz+.55, -110, 'ActListen')
    k.seat('serve', x0+1.05, -3.9, -90, 'ActStand')
    k.use('eastwick', x1-1.0, 1.1, -3.5, 11.3)
    k.marks.update(eye=(.6, 1.6, -d/2), name='Eastwick, Pianos', height=crown)


def metronome(k, x, y, z, small=False, turn=0.):
    q = .62 if small else 1.
    with k.at(x, y, z, turn=turn):
        a, b, h = .058*q, .024*q, .22*q
        m = WOODS['rosewood'] if small else WOODS['walnut']
        for i in range(4):
            with k.at(0, 0, 0, turn=90*i):
                k._put([(-a, 0, a), (a, 0, a), (b, h, b), (-b, h, b)], np.tile((0, .16, .98), (4, 1)), m, 1., None, [(0, 1, 2), (0, 2, 3)])
        k.box(-b, h, -b, b, h+.012*q, b, m, 'd')
        k.tube([(0, .03*q, a*.9), (.03*q, h*.95, b*1.4)], .0022, 'steel', 4)


WEEK = [()]+[(8, 18.5)]*5+[(9, 13)]
PLACES = {'arch_pianos': dict(build=arch_pianos, site=arch_site, size=(9.6, 7.4, 5.5), kind='works', walk='shop', hours=WEEK, spare=('hammer_up', 'shut_eastwick'))}
