"""The Copper Kettle, corner of Kingsway and Ringway: the first cafe one comes to from the country, and Len Hobday's since 1978.

The house has two sides to the street that meet at 136 degrees. The room follows them: two arms, glass along both, the counter
round the inner corner. The frame of the room is that of the side to the crossing (x along it, the corner near x = 3.4); wing(k)
is the frame of the side to Kingsway, x from the corner along it, z out of the wall. The left arm ends in the family table,
where a certain errand is given out: the marks of its scenes must not move.
"""
import math
from random import Random

import numpy as np

import lotsof
import paint_cafe  # noqa: F401
import things_a  # noqa: F401
import things_cafe  # noqa: F401
import things_d  # noqa: F401
from kit import M, rect, rgb
from places_a import flip, walling
from room_kit import FRONT, GLASS, LIT, ROOM, SHINY, WALL, Site
from room_parts import bench, door_frame, door_leaf, frame, glazed, hole, mouldings, panels, plain_door, rail, shelf, skirting
from things_card import hang_shut

ACROSS, DEEP = 6.5, WALL+6.5                                  # both arms, from the glass to the back wall; the same from the front
LEFT, CORNER = -9.27, 3.385                                   # inside of the end wall; the corner of the house
SIDE = 8.64                                                   # two of the three shop windows on Kingsway
DOOR = 2.05
HIGH = 3.85
SILL, HEAD, TRANSOM = .56, 3.02, 2.44
FASCIA = 3.14, 3.70
SEAT = (-6.5, -3.25)                                          # where she sits, feet
TABLE = (-6.64, -5.33)

COPPER = ('chrome', rgb(232, 138, 92))
GREEN, GREEND = ('gloss', rgb(22, 58, 46), SHINY), ('gloss', rgb(16, 42, 34), SHINY)
IVORY = ('gloss', rgb(236, 228, 204), SHINY)
WALNUT, WALNUTD, MAHOG = ('oak', rgb(168, 110, 72)), ('oak', rgb(120, 76, 52), SHINY), ('oak', rgb(146, 78, 52), SHINY)
HIDE = ('cloth', rgb(34, 82, 62), SHINY)
STONE, IRON = ('limestone', rgb(236, 226, 206)), ('gloss', rgb(22, 24, 24))
TOP = ('gloss', rgb(228, 226, 222), SHINY)
BULB = (1.0, .80, .57)
TINT = rgb(116, 70, 46)


def times(c, k):
    return tuple(v*k for v in c)


# ---------------------------------------------------------------------------------------------------- where it stands
def cafe_site(town, lots, taken):
    """The house at the first crossing the A37 meets: two shop fronts that share a corner."""
    from lotsof import S
    best = None
    for q in lots:
        if q.prism in taken or len(q.names) != 3 or q.wide < 5 or not any(b >= 0 for b in q.boards):
            continue
        b = q.a+q.d*q.wide
        for r in lots:
            if r.prism == q.prism and r.front != q.front and abs(r.base-q.base) < 4 and math.dist(r.a, b) < .05 and len(r.names) == 3 and any(v >= 0 for v in r.boards):
                turn = math.degrees(math.atan2(q.d[0]*r.d[1]-q.d[1]*r.d[0], q.d@r.d))
                c = math.dist(b, (203., 70.))
                if 38 < turn < 50 and (best is None or c < best[0]):
                    best = (c, q, r, turn)
    if best is None:
        raise SystemExit('no corner house for the Copper Kettle')
    _, q, r, turn = best
    m = (q.wide*S/M-CORNER)*M/S                               # the middle of the room along the front, blocks
    n = np.array([-q.d[1], q.d[0]])
    g = float(town.height(*(q.a+q.d*(m+DOOR*M/S)-n*.12)))
    floor = max(q.base, g)+9.
    t = math.radians(turn)
    cut = (math.sin(t), math.cos(t))                          # out of the wall to Kingsway, in the room's x and z
    s = Site(w=-2*LEFT, d=0., h=HIGH, left=-m*S/M, right=CORNER, foot=(q.base-floor)/M, head=(q.base+q.tall-floor)/M, step=(floor-g)/M, door=DOOR, seed=q.seed,
             side=(r.cell, 2))
    s.turn, s.cut, s.other = turn, cut, r
    far = [wing_point(s, SIDE, -WALL), wing_point(s, SIDE, -DEEP)]
    s.d = -min(p[1] for p in far)-WALL+.02
    s.w = 2*max(-LEFT, far[0][0]+.02)
    s.ground = lambda x, z: (float(town.height(*(q.a+q.d*m+(q.d*x+np.array([q.d[1], -q.d[0]])*z)*M/S)))-floor)/M
    return q, s, m, floor


def wing_point(s, x, z):
    """From the frame of the Kingsway side to the room's: (x, z)."""
    t = math.radians(s.turn)
    return CORNER+x*math.cos(t)+z*math.sin(t), -x*math.sin(t)+z*math.cos(t)


def wing(k):
    return k.at(CORNER, 0, 0, turn=k.site.turn)


def shape(s, z=-WALL, back=-DEEP):
    """The room from above: its six corners."""
    t = math.radians(s.turn)
    q = math.tan(t/2)
    inner = (CORNER+z*q, z)                                   # where the two walls to the street meet
    knee = (CORNER+back*q, back)
    return [(LEFT, z), inner, wing_point(s, SIDE-.14, z), wing_point(s, SIDE-.14, back), knee, (LEFT, back)]


# ---------------------------------------------------------------------------------------------------- what it changes about it
def cafe_town(town, lot, s, f, k):
    """Its door, the neighbour's door on Kingsway, the chairs the city had outside, and no second Copper Kettle anywhere."""
    import facade
    import rooms
    from lotsof import S
    from pack import FACADE, THING

    def move(i, x, z):
        """A place people walk to goes somewhere else and keeps what it is."""
        p = f(x, 0, z)
        n = rooms.door_step(town, p, f(0, 0, 0)-f(0, 0, 1))
        a = town.get(b'WPLC', lotsof.PLACE).copy()
        for q in ('x', 'z', 's', 'd', 'way', 'link'):
            a[q][i] = a[q][n]
        town.put(b'WPLC', a[:n])
    r = s.other
    move(lot.place, DOOR, .95)
    grid = town.get(b'GRID', '<u2').copy()
    grid[r.cell+2] = facade.NAMES.index('shop_door')          # the third window is somebody else's, and he has a door
    town.put(b'GRID', grid)
    if r.place >= 0:
        move(r.place, *wing_point(s, r.wide*S/M*(2.5+.36)/3, 1.0))
    t, a = town.get(b'THNG', THING).copy(), town.get(b'WPLC', lotsof.PLACE).copy()
    u, v = wing_point(s, 11.9, 0)
    there = f(u, 0, v)[[0, 2]]
    chairs = [i for i, _, _, _ in town.things('cafe') if np.hypot(*(t['p'][i][[0, 2]]-there)) < 5*S]
    for j, i in enumerate(chairs[:2]):
        old = np.array([t['p'][i, 0], t['p'][i, 2]])
        x, z = wing_point(s, 5.9-3.1*j, 2.0)
        new = f(x, 0, z)
        near = [n for n in np.flatnonzero(a['kind'] == lotsof.KINDS.index('cafe')) if np.hypot(a['x'][n]-old[0], a['z'][n]-old[1]) < 700]
        d = new[[0, 2]]-old
        t['p'][i] = new[0], town.height(new[0]/S, new[2]/S), new[2]
        for n in near:
            q = np.array([a['x'][n], a['z'][n]])+d-f(0, 0, 0)[[0, 2]]
            move(n, float(q@lot.d)/M, float(q@np.array([lot.d[1], -lot.d[0]]))/M)
    town.put(b'THNG', t)
    # the name was over five other shops as well: those are tea rooms now (folk/rooms.py says the same to the citizens)
    fac = town.get(b'FACD', FACADE).copy()
    one, tea = (lotsof.BOARDS.index(n) for n in ('The Copper Kettle', 'Minster Tea Rooms'))
    for q in town.lots():
        if one in q.boards and q.front != lot.front:
            fac['seed'][q.front] = seed_for([tea if b == one else b for b in q.boards])
    fac['seed'][r.front] = seed_for([-1, -1, lotsof.BOARDS.index('The Weaver')])      # the neighbour, who had the middle window till now
    town.put(b'FACD', fac)


def seed_for(boards):
    """A seed for a front whose shops shall have these boards (index of lotsof.BOARDS, -1: any)."""
    s = np.arange(1, 4_000_000, dtype=np.uint64)
    for c, b in enumerate(boards):
        if b >= 0:
            x = s ^ np.uint64(c*2654435 & 0xffffffff)
            for shift, k in ((16, 0x7feb352d), (15, 0x846ca68b)):
                x = (x ^ x >> np.uint64(shift))*np.uint64(k) & np.uint64(0xffffffff)
            s = s[(x ^ x >> np.uint64(16)) % np.uint64(64) == b]
    if not len(s):
        raise SystemExit('no seed for these boards')
    if [lotsof.mix(int(s[0]) ^ (c*2654435 & 0xffffffff)) % 64 for c, b in enumerate(boards) if b >= 0] != [b for b in boards if b >= 0]:
        raise SystemExit('seed_for() and lotsof.mix() differ')
    return int(s[0])


# ---------------------------------------------------------------------------------------------------- the front
def skin(k, x0, x1, holes, windows, y0, y1, board, ground, sign=None):
    """One side of the shop from the pavement to the first floor, in the frame of its wall."""
    with k.of(group=FRONT):
        k.plate([(x0, y0), (x1, y0), (x1, y1), (x0, y1)], holes, -.115, 0, GREEN, reveal=GREEN)
        a, b = FASCIA
        k.box(x0, a, 0, x1, b, .10, GREEND, 'b', bevel=.012)
        wide = min(x1-x0-.30, (b-a-.06)*1024/(156 if board == 'ck_fascia2' else 116))
        tall, mid = wide*(156 if board == 'ck_fascia2' else 116)/1024, (x0+x1)/2 if sign is None else sign
        k.picture(board, mid-wide/2, (a+b-tall)/2, mid+wide/2, (a+b+tall)/2, .1025)
        for u, v, z in ((b, b+.05, .16), (b+.05, b+.12, .25), (b+.12, b+.16, .29), (a-.07, a, .15)):
            k.box(x0, u, 0, x1, v, z, GREEN, 'b', bevel=.012)
        k.box(x0, b+.16, 0, x1, y1, .02, STONE, 'bd')
        n = max(2, int((x1-x0)/.42))
        for i in range(n):                                    # small teeth under the cornice
            x = x0+(x1-x0)*(i+.5)/n
            k.box(x-.045, b-.0, .10, x+.045, b+.05, .19, GREEN, 'bu')
        k.box(x0, y0, 0, x1, .10, .05, ('granite', rgb(120, 120, 122)), 'b', bevel=.01)
        for q in windows:                                     # tiles under the glass, a copper line over them
            with k.papered('ck_glaze', .92, 0xFFFFFFFF, True):
                k.rect(q.lo[0]-.02, .10, q.hi[0]+.02, SILL-.10, .012, None)
            k.box(q.lo[0]-.07, SILL-.10, 0, q.hi[0]+.07, SILL, .12, STONE, 'b', bevel=.016)
            k.box(q.lo[0]-.02, SILL-.125, 0, q.hi[0]+.02, SILL-.10, .03, COPPER, 'b')
        posts = sorted({round(v, 3) for q in windows for v in (q.lo[0]-.10, q.hi[0]+.10)} | {round(v, 3) for q in holes if q.lo[1] < .3 for v in (q.lo[0]-.10, q.hi[0]+.10)})
        for x in posts:                                       # pilasters with a slender column on each
            if x0+.06 < x < x1-.06:
                k.box(x-.085, y0, 0, x+.085, a-.07, .055, GREEN, 'b', bevel=.012)
                k.lathe([(.040, SILL+.04), (.044, SILL+.08), (.028, SILL+.13), (.025, HEAD-.10), (.044, HEAD-.03), (.050, HEAD+.02)], 12, IVORY, (x, 0, .085), cap=False)
                k.box(x-.06, SILL-.0, .055, x+.06, SILL+.05, .15, IVORY, 'b', bevel=.008)
                k.box(x-.065, HEAD+.01, .055, x+.065, HEAD+.06, .155, IVORY, 'b', bevel=.008)


def awning(k, x0, x1, out=1.15, drop=.52, ya=3.05):
    """Striped cloth on an iron arm, green and cream; it has kept the rain off three generations of prams."""
    yb = ya-drop
    n = max(4, int(round((x1-x0)/.22)))
    with k.of(group=FRONT):
        for i in range(n):
            a, b = x0+(x1-x0)*i/n, x0+(x1-x0)*(i+1)/n
            m = ('cloth', rgb(30, 78, 60) if i % 2 else rgb(236, 228, 206))
            sag = [(ya, .16), (ya-drop*.55, .16+(out-.16)*.50), (yb, out)]
            for (y0, z0), (y1, z1) in zip(sag[:-1], sag[1:]):
                k.quads([[(a, y1, z1), (b, y1, z1), (b, y0, z0), (a, y0, z0)]], m, two=True)
            c = (a+b)/2                                       # a scallop
            k.poly([(a, yb, out), (a, yb-.13, out+.004), (c, yb-.19, out+.005), (b, yb-.13, out+.004), (b, yb, out)], m)
            k.poly([(a, yb, out), (a, yb-.13, out+.004), (c, yb-.19, out+.005), (b, yb-.13, out+.004), (b, yb, out)][::-1], m)
        k.tube([(x0-.02, yb, out), (x1+.02, yb, out)], .016, IRON, 7)
        k.tube([(x0-.02, ya, .16), (x1+.02, ya, .16)], .036, IVORY, 8)
        for x in (x0+.05, x1-.05):
            k.tube([(x, 2.05, .08), (x, 2.34, .62), (x, yb, out-.01)], .011, IRON, 6)


def lettering(k, x, words, high=.085):
    """Leaf on the inside of the glass, read from the street."""
    with k.of(group=FRONT):
        k.letters(words, x, 2.10, -.126, high, 'gilt', w=high*.13, deep=.0, lift=.0, backs=False)


def kettle_sign(k):
    """It hangs over the corner, four times as large as life, and it is somebody's job to polish it."""
    s = k.site
    with k.at(CORNER, 0, 0, turn=s.turn/2), k.of(group=FRONT):
        y = 4.52
        k.box(-.10, y-.62, -.02, .10, y+.36, .05, IRON, 'b', bevel=.01)
        k.tube([(0, y+.22, .04), (0, y+.24, .70), (0, y+.20, 1.18)], .022, IRON, 8)
        k.tube([(0, y-.50, .04), (0, y-.30, .34), (0, y+.10, .60), (0, y+.22, .74)], .016, IRON, 8)
        a = np.linspace(0, 2.4*math.tau, 40)
        k.tube([(0, y-.06+(.17-.0105*i*.40)*math.sin(t), .30+(.17-.0105*i*.40)*math.cos(t)) for i, t in enumerate(a)], .009, IRON, 6)
        for z in (.90, 1.08):
            k.tube([(0, y+.22, z), (0, y+.02, z)], .005, IRON, 5)
        k.put('ck_kettle', 0, y-1.10, .99, 90, scale=3.6)
        k.lamp(0, y+.34, 1.30, times(BULB, .7), .08, (0, -1, -.25), .2, .8)


def front(k, r):
    """Both sides, the glass in them, the door between them."""
    s = k.site
    foot = min(s.foot, min(s.ground(x, .1) for x in (s.left, CORNER)))-.06
    door, fan = hole(DOOR-.50, 0, DOOR+.50, 2.18), hole(DOOR-.50, 2.28, DOOR+.50, HEAD)
    case = hole(DOOR+.76, 1.28, CORNER-.24, 1.76)
    one = [hole(-9.02, SILL, -6.08, HEAD), hole(-5.80, SILL, -2.92, HEAD), hole(-2.64, SILL, 1.16, HEAD)]
    skin(k, s.left, CORNER, [door, fan, *one], one, foot, s.head, 'ck_fascia', s.ground, sign=-3.7)
    low = min(s.ground(*wing_point(s, x, .1)) for x in (0, SIDE))-.10
    two = [hole(.40, SILL, 4.18, HEAD), hole(4.50, SILL, 8.28, HEAD)]
    with wing(k):
        skin(k, 0, SIDE, two, two, low, s.head, 'ck_fascia2', s.ground)
        for q in two:
            window(k, q, 4)
            awning(k, q.lo[0]-.12, q.hi[0]+.12)
        lettering(k, 2.29, 'TEAS  COFFEE  ICES')
        lettering(k, 6.39, 'HOBDAY  1926')
        k.solid(-.1, -WALL, SIDE, 0, -.9, s.head, True)
    with k.at(CORNER, 0, 0, turn=s.turn/2), k.of(group=FRONT):                                       # the edge of the house
        k.box(-.13, low, -.12, .13, FASCIA[0]-.07, .085, GREEN, 'b', bevel=.03)
        k.box(-.15, low, -.12, .15, .12, .11, ('granite', rgb(120, 120, 122)), 'b', bevel=.02)
        k.box(-.17, FASCIA[0]-.07, -.12, .17, FASCIA[1]+.16, .29, GREEND, 'b', bevel=.03)
        k.box(-.15, FASCIA[1]+.16, -.12, .15, s.head, .05, STONE, 'b', bevel=.02)
    door_frame(k, door, GREEN, z=-.10, step='sandstone')
    glazed(k, fan, GREEN, cols=1, z=-.12, clear=.8)
    with k.of(group=FRONT):
        k.letters('118', DOOR, 2.52, -.116, .20, 'gilt', w=.028, deep=.0, lift=.0, backs=False)
        k.box(case.lo[0], case.lo[1], 0, case.hi[0], case.hi[1], .05, WALNUTD, 'b', bevel=.01)
        k.picture('ck_hours', case.lo[0]+.03, case.lo[1]+.03, case.hi[0]-.03, case.hi[1]-.03, .0515)
    door_leaf(k, door, GREEN, glass=(.86, 1.98), left=False, panels=1, knob=COPPER)
    hang_shut(k, 'kettle', DOOR, 1.42)
    k.use('door', DOOR, 1.0, -.4)
    for i, q in enumerate(one):
        window(k, q, 3 if i < 2 else 4)
        awning(k, q.lo[0]-.12, q.hi[0]+.12)
    lettering(k, -4.36, 'BREAKFASTS')
    lettering(k, -7.55, 'LUNCHES  TEAS')
    lettering(k, -.74, 'COFFEE  FROM  GINA')
    with k.of(group=FRONT):
        for i in range(2):                                    # lanterns by the door
            x = DOOR+(-.72 if i == 0 else .72)
            k.put('tulip', x, 2.62, .06)
            k.lamp(x, 2.72, .24, times(BULB, .75), .06)
        a, b = FASCIA
        k.picture('ck_corner', DOOR-.52, (a+b)/2-.235, DOOR+.52, (a+b)/2+.235, .1025)
    kettle_sign(k)
    # lamps under the cornice that light the board
    for f, xs in ((k.at(0, 0, 0), (-8., -5.4, -2.8, -.2)), (wing(k), (1.3, 3.3, 5.3, 7.3))):
        with f:
            for x in xs:
                with k.of(group=FRONT):
                    k.tube([(x, FASCIA[1]+.10, .28), (x, FASCIA[1]+.20, .46), (x, FASCIA[1]+.12, .56)], .010, COPPER, 6)
                    k.lathe([(.075, FASCIA[1]-.0), (.070, FASCIA[1]+.05), (.022, FASCIA[1]+.12)], 14, COPPER, (x, 0, .56), cap=False)
                    k.lathe([(0, FASCIA[1]+.012), (.066, FASCIA[1]+.012)], 14, ('stucco', rgb(255, 224, 172), LIT), (x, 0, .56), ao=.4, cap=False)
                k.lamp(x, FASCIA[1]-.02, .54, times(BULB, .62), .06, (0, -.62, -.78), .0, .55)
    solids(k, s, door)


def window(k, q, cols):
    glazed(k, q, GREEN, cols=cols, z=-.13, bar=.045, rim=.055, transoms=(TRANSOM,), clear=.86)
    with k.of(group=ROOM):
        k.box(q.lo[0]-.05, SILL-.05, -WALL-.12, q.hi[0]+.05, SILL-.01, -.14, WALNUT, 'f', bevel=.01)
    # panes of colour over the transom: sea green, amber, a drop of red
    y0, y1 = TRANSOM+.03, q.hi[1]-.06
    n = max(4, int((q.w-.12)/.31))
    w = (q.w-.11)/n
    for i in range(n):
        x = q.lo[0]+.055+i*w
        c = (rgb(128, 196, 170), rgb(246, 206, 120))[i % 2]
        for group, z, t in ((FRONT, -.126, 0), (ROOM, -.134, 180)):
            with k.of(group=group), k.at(0, 0, z, turn=t):
                a, b = (x, x+w) if t == 0 else (-x-w, -x)
                k.rect(a+.012, y0, b-.012, y1, 0, ('stucco', c, LIT if group == FRONT else 0), ao=.05 if group == FRONT else 1.)
                k.boxes([(a-.006, y0, -.002, a+.006, y1, .005)], ('metal', rgb(70, 72, 74)))


def solids(k, s, door):
    """For whoever runs into it: glass and wall on both sides, the way in left open."""
    top = s.head+.05
    a, b = door.lo[0]+.06, door.hi[0]-.06
    k.solid(s.left, -WALL, a, 0, -.9, top, True)
    k.solid(b, -WALL, CORNER+.02, 0, -.9, top, True)
    k.solid(a, -WALL, b, 0, 2.18, top, True)


# ---------------------------------------------------------------------------------------------------- the shell
def shell(k):
    """Clay under foot, tin overhead, walnut to the shoulder and above it the colour of tea with milk."""
    s = k.site
    p = shape(s)
    k.marks.update(shape=p, height=HIGH, ceiling=HIGH, open=[(s.left-.02, 1.), (CORNER+.4, 1.), wing_point(s, .4, .8), wing_point(s, SIDE, .8), wing_point(s, SIDE, -WALL),
                                                             p[2], p[3], p[4], p[5], p[0], (s.left-.02, -WALL)])
    with k.papered('ck_floor', 1.16, 0xFFFFFFFF, True):
        k.slab(inset(p, .34), 0, None)
    with k.papered('ck_border', .80, 0xFFFFFFFF, True):
        ring(k, p, inset(p, .34), 0)
    with k.papered('ck_tin', 1.24):
        k.slab(p, HIGH, None, up=False)
    k.tread((LEFT, 0, -DEEP/2), (CORNER, 0, -DEEP/2), DEEP/2+.2)
    with wing(k):
        k.tread((-1.0, 0, -DEEP/2), (SIDE, 0, -DEEP/2), DEEP/2+.2)
    k.uses.append(('cut', (s.cut[0], s.cut[0]*CORNER, s.cut[1]), -1000.))
    paper = ('ck_wall', 2.2)
    dado_, rail_ = 1.12, 3.09
    bands = [(dado_, WALNUT), (rail_, paper), (HIGH, ('stucco', rgb(240, 232, 212)))]
    door, fan = hole(DOOR-.50, 0, DOOR+.50, 2.18), hole(DOOR-.50, 2.28, DOOR+.50, HEAD)
    one = [hole(-9.02, SILL, -6.08, HEAD), hole(-5.80, SILL, -2.92, HEAD), hole(-2.64, SILL, 1.16, HEAD)]
    two = [hole(.40, SILL, 4.18, HEAD), hole(4.50, SILL, 8.28, HEAD)]
    t = math.radians(s.turn)
    join = WALL*math.tan(t/2)                                 # the inner faces meet short of the corner
    with k.at(0, 0, -WALL, turn=180):                         # to the crossing, seen from inside
        run(k, -(CORNER-join), -LEFT, bands, flip([door, fan, *one]), IVORY)
    with wing(k), k.at(0, 0, -WALL, turn=180):
        run(k, -(SIDE-.14), -join, bands, flip(two), IVORY)
    # end wall of the left arm, back walls, end wall of the right arm
    with k.at(LEFT, 0, (-WALL-DEEP)/2, turn=90):
        run(k, -ACROSS/2, ACROSS/2, bands)
        panels(k, ACROSS, .14, dado_-.05, WALNUT, .70)
        k.box(-ACROSS/2, dado_-.05, 0, ACROSS/2, dado_, .045, WALNUTD, 'b', bevel=.012)
        k.box(-ACROSS/2, 0, 0, ACROSS/2, .14, .026, WALNUTD, 'bd', bevel=.006)
    knee = p[4]
    with k.at((LEFT+knee[0])/2, 0, -DEEP):
        l = knee[0]-LEFT
        run(k, -l/2, l/2, bands)
        a, b = -l/2, -2.35-(LEFT+knee[0])/2                    # the panelling stops where the counter's business begins
        with k.at((a+b)/2, 0, 0):
            panels(k, b-a, .14, dado_-.05, WALNUT, .70)
            k.box(-(b-a)/2, dado_-.05, 0, (b-a)/2, dado_, .045, WALNUTD, 'b', bevel=.012)
            k.box(-(b-a)/2, 0, 0, (b-a)/2, .14, .026, WALNUTD, 'bd', bevel=.006)
    back = DEEP*math.tan(t/2)
    with wing(k), k.at(0, 0, -DEEP):
        run(k, back, SIDE-.14, bands)
        a, b = 6.35, SIDE-.14
        with k.at((a+b)/2, 0, 0):
            panels(k, b-a, .14, dado_-.05, WALNUT, .70)
            k.box(-(b-a)/2, dado_-.05, 0, (b-a)/2, dado_, .045, WALNUTD, 'b', bevel=.012)
    with wing(k), k.at(SIDE-.14, 0, (-WALL-DEEP)/2, turn=-90):
        run(k, -ACROSS/2, ACROSS/2, bands)
        panels(k, ACROSS, .14, dado_-.05, WALNUT, .70)
        k.box(-ACROSS/2, dado_-.05, 0, ACROSS/2, dado_, .045, WALNUTD, 'b', bevel=.012)
        k.box(-ACROSS/2, 0, 0, ACROSS/2, .14, .026, WALNUTD, 'bd', bevel=.006)
    k.sweep(p, [(0, rail_-.03), (.030, rail_-.022), (.022, rail_), (.040, rail_+.020), (0, rail_+.028)], WALNUT, side=-1.)
    for x, z, q, n in ((-1.95, -3.25, .86, 'ck_rose'),):        # a cousin's mosaic, where the two halves of the room meet
        k.lying(n, x-q, z-q, x+q, z+q, .0015, flags=SHINY)
    k.lying('ck_mat', DOOR-.46, -1.02, DOOR+.46, -.50, .006)
    k.boxes([(DOOR-.48, .0, -1.04, DOOR+.48, .005, -.48)], ('metal', rgb(150, 120, 80)), 'd')
    c = .13                                                   # plaster all round under the tin
    k.sweep(p, [(0, HIGH-c), (.02, HIGH-c), (.03, HIGH-c*.7), (c*.75, HIGH-c*.2), (c, HIGH-.012), (c, HIGH)], ('gloss', rgb(232, 222, 196)), side=-1.)


def inset(p, d):
    from shapely.geometry import Polygon
    q = Polygon(p).buffer(-d, join_style=2)
    a = list(q.exterior.coords)[:-1]
    # the same corner first, the same way round
    c = [min(a, key=lambda v: math.dist(v, w)) for w in p]
    return c


def ring(k, a, b, y):
    for i in range(len(a)):
        j = (i+1) % len(a)
        q = [(*a[i],), (*a[j],), (*b[j],), (*b[i],)]
        area = sum(q[n][0]*q[(n+1) % 4][1]-q[(n+1) % 4][0]*q[n][1] for n in range(4))
        k.slab(q if area > 0 else q[::-1], y, None)


def run(k, x0, x1, bands, holes=(), reveal=None):
    """A wall in bands from x0 to x1 of its frame (places_a.walling measures from the middle)."""
    m = (x0+x1)/2
    with k.at(m, 0, 0):
        walling(k, x1-x0, [(y, b) for y, b in bands], [q.moved(-m) for q in holes], reveal, .24)


# ---------------------------------------------------------------------------------------------------- counter and what is behind it
def bar(k, r):
    """Marble on bottle-green tiles, a copper rail for the feet; it turns the corner with the house."""
    s = k.site
    t = math.radians(s.turn)
    a, b = (-1.05, -4.55), (1.05, -4.55)
    c, d = wing_point(s, 2.50, -4.55), wing_point(s, 5.35, -4.55)
    high, deep = 1.02, .62
    for i, (p, q) in enumerate(((a, b), (b, c), (c, d))):
        p, q = np.array(p), np.array(q)
        e = (q-p)/np.linalg.norm(q-p)
        l = float(np.linalg.norm(q-p))
        turn = math.degrees(math.atan2(-e[1], e[0]))
        with k.at(*(p+q)[:1]/2, 0, (p[1]+q[1])/2, turn=turn):     # x along, +z to the customers
            with k.papered('ck_glaze', .92, 0xFFFFFFFF, True):
                k.rect(-l/2, .16, l/2, high-.10, 0, None)
            k.box(-l/2-.02, 0, -.06, l/2+.02, .16, -.03, IRON, 'bd')
            k.box(-l/2, .16, -.02, l/2, .185, .012, COPPER, 'b')
            k.box(-l/2, high-.13, -.02, l/2, high-.05, .022, MAHOG, 'b', bevel=.008)
            k.box(-l/2-.03, high-.045, -deep, l/2+.03, high, .055, TOP, '', bevel=.012)
            marble(k, -l/2-.02, -deep+.01, l/2+.02, .045, high+.0008)
            k.box(-l/2, 0, -deep+.02, l/2, high-.05, -deep+.05, MAHOG, 'd')
            k.solid(-l/2-.06, -deep, l/2+.06, .06, 0, high)
            with k.at(0, 0, .02):
                rail(k, -l/2+.04, l/2-.04, .22, .019, COPPER, None, .3)
            n = max(1, int(l/.95))
            for j in range(n+1):                              # pilasters of mahogany
                x = -l/2+l*j/n
                k.box(x-.04, .16, 0, x+.04, high-.13, .020, MAHOG, 'b', bevel=.008)
    with k.at(-1.05, 0, -4.86, turn=-90):                      # the end the room sees
        k.box(-.31, .16, 0, .31, high-.05, .02, MAHOG, 'b', bevel=.01)
        k.box(-.31, 0, 0, .31, .16, .01, IRON, 'bd')
    with wing(k), k.at(5.35, 0, -4.86, turn=90):
        k.box(-.31, .16, 0, .31, high-.05, .02, MAHOG, 'b', bevel=.01)
        k.box(-.31, 0, 0, .31, .16, .01, IRON, 'bd')
    cakes(k, -.98, .98, high, r)
    # ---- where one orders: the till, a dome, the bell nobody rings
    m = (np.array(b)+np.array(c))/2
    with k.at(m[0], high+.001, m[1], turn=s.turn/2):
        k.put('ck_till', -.16, 0, -.34, 0)
        k.put('ck_bell', .42, 0, -.09)
        k.put('ck_tips', .56, 0, -.22)
        k.put('ck_spike', .12, 0, -.44)
        k.put('ck_card', .20, 0, -.26, 8)
        k.mark('ck_tray', .14, 0, -.03, 0)                     # what she has ordered stands here
        k.solid(-.40, -.56, .04, -.12, 0, .45)
    with wing(k):                                              # Gina, her handles to Len; what waits beside her
        x = 3.35
        k.put('ck_machine', x, high+.001, -4.86, 180)
        k.solid(x-.50, -5.12, x+.50, -4.58, high, high+.75)
        k.mark('ck_gina', x, high+.001, -4.86, 180)
        k.put('ck_grinder', x+.68, high+.001, -4.92, 180)
        k.put('ck_can', x-.60, high+.001, -5.00, 30)
        for i, u in enumerate((4.42, 5.04)):                    # two stools
            k.put('ck_stool', u, 0, -4.13)
            k.drum(u, -4.13, .19, 0, .82)
            k.seat('bar', u, -4.13, 180, 'ActSitTalk' if i else 'ActSitRead', .385, 40+i, (u, -3.62), cup=(u+.10, high+.002, -4.62))
        k.put('ck_sugar', 4.72, high, -4.80)
        k.put('ck_vase', 5.12, high, -4.86, 40)
    # ---- the wall behind: cupboards, marble again, a mirror with shelves before it
    shelves(k, r)
    k.seat('serve', .20, -5.85, 0, 'ActTalk', 0, -1)
    k.seat('serve', *wing_point(s, 2.62, -5.62), math.degrees(t)/2, 'ActLean', 0, -1)
    with wing(k):
        k.seat('serve', 3.45, -5.72, 0, 'ActWork', 0, -1)
    k.seat('queue', 1.62, -3.70, 190, 'ActWait', 0, -1)                         # who has not made up his mind about the lemon loaf
    k.use('ck_len', .2, 1.1, -5.85, 11.9)
    k.use('ck_tea', m[0], 1.0, m[1]+.10, 1.25)
    with wing(k):
        k.use('ck_coffee', 3.35, 1.0, -4.62, 1.15)
    k.use('ck_cake', -.1, 1.0, -4.60, 1.05)                     # tea, coffee, cake: so they stand in the panel
    with wing(k):
        k.use('ck_papers', 6.95, 1.1, -DEEP+.45, 1.0)
        k.seat('browse', 6.72, -DEEP+.78, 180, 'ActBrowse', 0, -1)


def marble(k, x0, z0, x1, z1, y):
    """Slabs of one picture, turned about."""
    n = max(1, int(round((x1-x0)/.62)))
    for i in range(n):
        a, b = x0+(x1-x0)*i/n, x0+(x1-x0)*(i+1)/n
        k.lying('ck_marble', a, z0, b, z1, y, flags=SHINY, turn=(i*2) % 4)


def cakes(k, x0, x1, y, r):
    """The case that keeps small noses on this side of it: bent glass on copper, three boards, a lamp."""
    z0, z1, h = -5.10, -4.56, .52
    k.box(x0, y, z0, x1, y+.02, z1, COPPER, 'd', bevel=.004)
    for x in (x0+.012, x1-.012):
        k.box(x-.012, y+.02, z0, x+.012, y+h, z0+.024, COPPER, 'd')
        k.box(x-.012, y+.02, z1-.024, x+.012, y+h*.62, z1, COPPER, 'd')
        k.bars([(x, y+h*.62, z1-.012)], [(x, y+h, z1-.17)], .022, COPPER)
        k.box(x-.012, y+h-.022, z0, x+.012, y+h, z1-.16, COPPER)
    k.box(x0, y+h-.022, z0, x1, y+h, z0+.024, COPPER)
    k.box(x0, y+h-.022, z1-.18, x1, y+h, z1-.158, COPPER)
    with k.of(group=GLASS):
        k.rect(x0, y+.02, x1, y+h*.62, z1-.006, 'glass')
        k.quads([[(x0, y+h*.62, z1-.006), (x1, y+h*.62, z1-.006), (x1, y+h, z1-.165), (x0, y+h, z1-.165)]], 'glass')
        k.quads([[(x0, y+h+.001, z1-.165), (x1, y+h+.001, z1-.165), (x1, y+h+.001, z0+.01), (x0, y+h+.001, z0+.01)]], 'glass')
        for x, a in ((x0, -90), (x1, 90)):
            with k.at(x, 0, (z0+z1)/2, turn=a):
                k.rect(-(z1-z0)/2, y+.02, (z1-z0)/2, y+h*.62, 0, 'glass')
        k.rect(x0+.03, y+.262, x1-.03, y+.266, z1-.17, 'glass')
    k.box(x0+.03, y+.262, z0+.06, x1-.03, y+.270, z1-.16, ('gloss', rgb(206, 222, 214), SHINY), '')
    k.box(x0+.03, y+h-.05, z1-.20, x1-.03, y+h-.024, z1-.17, ('stucco', rgb(255, 232, 190), LIT), 'u', ao=.18)
    for x in (x0+.45, x1-.45):
        k.lamp(x, y+h-.07, z1-.20, times(BULB, .34), .12, (0, -1, -.3), -.2, .5)
    low, up = y+.021, y+.271
    for i, (n, x, z, yy, t) in enumerate((('ck_victoria', x0+.22, -4.86, low, 205), ('ck_choc', x0+.60, -4.86, low, 200), ('ck_lemon', x0+.98, -4.84, low, 4), ('ck_scones', x0+1.36, -4.84, low, 0),
                                          ('ck_teacakes', x0+1.72, -4.84, low, 0), ('ck_tarts', x0+.36, -4.90, up, 0), ('ck_eclairs', x0+.86, -4.90, up, 0), ('ck_tarts', x0+1.60, -4.90, up, 90))):
        if n in ('ck_scones', 'ck_tarts', 'ck_eclairs', 'ck_teacakes'):
            k.box(x-.16, yy, z-.11, x+.16, yy+.006, z+.11, ('gloss', rgb(244, 242, 236), SHINY), 'd', bevel=.002)
        else:
            k.lathe([(0, yy+.002), (.13, yy+.001), (.142, yy+.008), (.138, yy+.010), (0, yy+.006)], 24, ('gloss', rgb(246, 243, 234), SHINY), (x, 0, z), cap=False)
        k.put(n, x, yy+.006, z, t)
    for i, x in enumerate((.22, .60, .98, 1.36, 1.72)):
        with k.at(x0+x, low, z1-.045, tilt=-14):
            k.picture(('ck_tag0', 'ck_tag1', 'ck_tag2', 'ck_tag3', 'ck_tag6')[i], -.048, 0, .048, .042, 0)
    for i, x in enumerate((.36, .86)):
        with k.at(x0+x, up, z1-.21, tilt=-14):
            k.picture(('ck_tag4', 'ck_tag5')[i], -.044, 0, .044, .038, 0)
    k.solid(x0-.04, z0, x1+.04, z1+.02, y, y+h)
    k.mark('ck_case', (x0+x1)/2, y, z1, 0)
    k.put('ck_plate', x0+.30, y+h+.002, z0+.24)
    k.put('ck_victoria', x0+.30, y+h+.10, z0+.24, 40, scale=.95)
    k.put('ck_dome', x0+.30, y+h+.10, z0+.24)
    k.put('ck_jar', x0+.60, y+h+.002, z0+.18, 20)            # not farther to the right: there Len looks over the case
    k.put('ck_jar', x0+.79, y+h+.002, z0+.20, 80, scale=.86)


def shelves(k, r):
    """What Len has within reach, and above it four generations of kettles."""
    s = k.site
    t = math.radians(s.turn)
    back = DEEP*math.tan(t/2)
    knee = CORNER-back
    long1, long2 = 1.32, 3.28                                  # on either side of the inner corner
    for f, x0, x1 in ((k.at(knee, 0, -DEEP), -long1, .0), (None, back, back+long2)):
        with (f if f is not None else wing(k)):
            with (k.at(0, 0, 0) if f is not None else k.at(0, 0, -DEEP)):
                e0, e1 = (x0, x1-.20) if f is not None else (x0+.20, x1)
                k.box(e0, .08, 0, e1, .88, .46, MAHOG, 'bd', bevel=.008)
                k.box(e0, 0, 0, e1, .08, .42, IRON, 'bd')
                n = max(1, int(round((e1-e0)/.55)))
                for i in range(n):
                    a, b = e0+(e1-e0)*i/n, e0+(e1-e0)*(i+1)/n
                    k.box(a+.03, .13, .46, b-.03, .83, .472, MAHOG, 'b', bevel=.008)
                    k.tube([((a+b)/2-.05, .72, .478), ((a+b)/2-.04, .72, .495), ((a+b)/2+.04, .72, .495), ((a+b)/2+.05, .72, .478)], .005, COPPER, 6)
                k.box(e0-.02, .88, 0, e1+.02, .915, .49, TOP, 'b', bevel=.008)
                marble(k, e0, .005, e1, .48, .9155)
                k.solid(e0, 0, e1, .50, 0, .92)
                # a mirror from the marble to the shelf of kettles, framed
                k.box(e0, .92, 0, e1, 2.52, .012, WALNUTD, 'bd')
                m = max(1, int(round((e1-e0)/.80)))
                for i in range(m):
                    a, b = e0+(e1-e0)*i/m+.05, e0+(e1-e0)*(i+1)/m-.05
                    k.rect(a, 1.00, b, 2.40, .015, ('chrome', rgb(120, 122, 116), SHINY))
                    k.boxes([(a-.03, .97, .012, a, 2.43, .03), (b, .97, .012, b+.03, 2.43, .03), (a, 2.40, .012, b, 2.43, .03), (a, .97, .012, b, 1.0, .03)], MAHOG, 'b')
                for y in (1.36, 1.74, 2.10):
                    k.box(e0+.03, y-.008, .015, e1-.03, y, .17, ('gloss', rgb(206, 222, 214), SHINY), '')
                    k.box(e0+.03, y-.010, .168, e1-.03, y+.001, .174, COPPER, 'b')
                k.box(e0-.03, 2.52, 0, e1+.03, 2.60, .34, MAHOG, 'b', bevel=.014)
                x = e0+.16
                i = 0
                while x < e1-.10:                              # the kettles, none of which has been on a fire since the war
                    n_ = ('ck_kettle', 'ck_kettle_tall', 'ck_jug', 'ck_kettle', 'ck_kettle', 'ck_jug')[i % 6]
                    q = r.uniform(.78, 1.12)
                    k.put(n_, x+.02, 2.602, .17+r.uniform(-.02, .02), r.uniform(-25, 25)+(180 if i % 4 == 3 else 0), scale=q)
                    x += (.36 if 'kettle' in n_ and 'tall' not in n_ else .24)*q+.04
                    i += 1
                for y, kind in ((1.36, 'cups'), (1.74, 'pots'), (2.10, 'tins')):
                    x = e0+.12
                    j = 0
                    while x < e1-.08:
                        if kind == 'cups':
                            k.put('ck_coffee0', x, y, .10, r.uniform(-30, 30))
                            x += .165
                        elif kind == 'pots':
                            k.put('ck_teapot' if j % 3 else 'ck_milk', x, y, .095, r.uniform(-20, 20))
                            x += .235 if j % 3 else .11
                        else:
                            k.lathe([(.052, y), (.052, y+.17), (.045, y+.175), (.045, y+.195), (0, y+.196)], 16, (COPPER, ('gloss', rgb(30, 74, 58), SHINY), ('gloss', rgb(150, 46, 34), SHINY))[j % 3], (x, 0, .10),
                                    cap=False)
                            k.picture('ck_label_tea', x-.036, y+.05, x+.036, y+.105, .1535)
                            x += .145
                        j += 1
    with k.at(knee, 0, -DEEP):                                  # in the inner corner nothing fits but the radio
        with k.at(0, 0, 0, turn=s.turn/2):
            k.box(-.30, .88, .0, .30, .915, .52, TOP, 'b', bevel=.008)
            k.box(-.30, 0, .0, .30, .88, .46, MAHOG, 'bd')
            k.put('ck_radio', 0, .917, .30, 0)
            k.mark('radio', 0, 1.02, .34, 0)
            k.box(-.34, 2.52, 0, .34, 2.60, .36, MAHOG, 'b', bevel=.014)
            k.put('ck_kettle', 0, 2.602, .20, 30, scale=1.35)
            k.box(-.32, .92, .0, .32, 2.52, .10, WALNUTD, 'bd')
    with wing(k), k.at(0, 0, -DEEP):
        # the board over the passage and beside it: he writes it on Mondays
        with k.of(shade=False):
            frame(k, 'ck_menu', back+1.72, 3.24, 1.50, .86, WALNUTD, z=.20, border=.035, deep=.03, tilt=7)
            for x in (back+1.12, back+2.32):
                k.tube([(x, HIGH, .20), (x, 3.70, .245)], .004, IRON, 5)
        k.put('ck_bell', back+.62, .917, .30)
        k.put('ck_tub', back+long2-.30, .917, .26, 0, scale=.62)
        for i in range(4):
            k.put('ck_cup_done', back+1.0+.17*i, .917, .25+(i % 2)*.10, 50*i)
        k.put('ck_tray', back+1.95, .93, .10, 0, tilt=78)
    for x in (-.35, .95):                                        # light on the work
        k.put('ck_dish', x, HIGH, -4.95)
        k.lamp(x, HIGH-1.97, -4.95, times(BULB, .92), .05, (0, -1, 0), -.35, .35)
        k.lamp(x, HIGH-1.90, -4.95, times(BULB, .10), .10)
    with wing(k):
        for x in (3.35, 4.75):
            k.put('ck_dish', x, HIGH, -4.80)
            k.lamp(x, HIGH-1.97, -4.80, times(BULB, .92), .05, (0, -1, 0), -.35, .35)
            k.lamp(x, HIGH-1.90, -4.80, times(BULB, .10), .10)


# ---------------------------------------------------------------------------------------------------- the left arm: windows, and the family table
def left_arm(k, r):
    s = k.site
    # ---- the family table: marble, 2.15 by .95, as high as the actors know it
    x, z = TABLE
    w, d, h = 2.15, .95, 380/M
    k.box(x-w/2, h-.034, z-d/2, x+w/2, h-.0006, z+d/2, TOP, '', bevel=.008)
    marble(k, x-w/2+.006, z-d/2+.006, x+w/2-.006, z+d/2-.006, h)
    k.box(x-w/2+.10, h-.11, z-d/2+.10, x+w/2-.10, h-.034, z+d/2-.10, WALNUTD, 'u', bevel=.008)
    for sx in (-1, 1):                                          # two pedestals of iron and the bar between them
        cx = x+sx*(w/2-.36)
        k.box(cx-.03, .10, z-.05, cx+.03, h-.11, z+.05, IRON, 'ud', bevel=.012)
        for sz in (-1, 1):
            k.tube([(cx, .24, z+sz*.04), (cx, .16, z+sz*.20), (cx, .05, z+sz*.33), (cx, .018, z+sz*.40)], [.026, .024, .020, .026], IRON, 8)
            k.tube([(cx, h-.30, z+sz*.04), (cx, h-.16, z+sz*.16), (cx, h-.115, z+sz*.33)], .014, IRON, 7)
        k.solid(cx-.05, z-.42, cx+.05, z+.42, 0, .3)
    k.box(x-w/2+.38, .30, z-.016, x+w/2-.38, .345, z+.016, IRON)
    k.solid(x-w/2, z-d/2, x+w/2, z+d/2, h-.15, h)
    for i, (n, u, v, t) in enumerate((('ck_card', .86, .10, 12), ('ck_vase', .96, -.14, 0), ('ck_sugar', .80, -.22, 0))):     # clear of the laptop, the telephone, the cheque
        k.put(n, x+u, h+.0008, z+v, t)
    settle(k)
    k.mark('ck_table', x, h, z, 180)
    # ---- the wall bench behind it, a mirror over the bench
    with k.at(0, 0, -DEEP):
        bench(k, LEFT+.34, -5.02, WALNUT, HIDE, deep=.46, high=.47, back=.96, ends=True, role='work', gap=9.)
        k.seats.pop()                                           # nobody of the house sits here: the table is spoken for
        gilt_mirror(k, TABLE[0], 1.92, 1.50, 1.06)
        for u in (TABLE[0]-1.18, TABLE[0]+1.18):
            k.put('tulip', u, 1.80, .02)
            k.lamp(u, 1.92, .15, times(BULB, .55), .05)
        frame(k, 'ck_shop1926', -4.42, 1.72, .56, .39, WALNUTD, border=.03)
        frame(k, 'ck_len1961', -4.42, 2.30, .44, .314, WALNUTD, border=.024)
        frame(k, 'ck_letter', -3.72, 1.62, .235, .305, IRON, border=.014)
        k.use('ck_letter', -3.72, 1.62, .01, 1.25)
        frame(k, 'ck_mind', -3.72, 2.12, .36, .19, IVORY, border=.010)
        k.put('ck_barometer', -3.16, 1.50, .001)
        for i, (u, n, q) in enumerate(((-8.72, 'ck_pan', 1.), (-8.46, 'ck_pan', .82), (-8.25, 'ck_pan', .66))):
            k.put(n, u, 2.30, .006, 0, scale=q)
    leak(k)
    # ---- the end wall: a poster for a boat, the clock, a shelf
    with k.at(LEFT, 0, (-WALL-DEEP)/2, turn=90):
        frame(k, 'ck_steamer', 1.35, 2.02, .82, 1.23, WALNUTD, border=.035)
        k.put('ck_clockface', -.35, 2.42, .001, 0)
        k.mark('dclock_c', -.35, 2.42, .050, 0)
        frame(k, 'ck_regatta', -1.62, 2.06, .78, 1.10, WALNUTD, border=.032)
        frame(k, 'photo_ship0', -2.52, 2.32, .60, .42, WALNUTD, border=.028)
        frame(k, 'photo_ship2', -2.52, 1.74, .60, .42, WALNUTD, border=.028)
        frame(k, 'ck_team', -.70+.35, 1.70, .72, .50, WALNUTD, border=.028)
        frame(k, 'ck_tides', 2.62, 1.92, .40, .545, IRON, border=.014)
        for u in (.52, 2.18):
            k.put('tulip', u, 1.86, .02)
            k.lamp(u, 1.98, .15, times(BULB, .50), .05)
    k.uses.append(('dclock', (LEFT, 2.42, (-WALL-DEEP)/2), -400.))
    k.put('ck_tub', -8.86, 0, -.80, 0, scale=1.5)
    k.drum(-8.86, -.80, .24, 0, 1.1)
    # ---- tables for two along the glass
    for i, (tx, seats) in enumerate(((-7.75, (-1, 1)), (-2.60, (-1, 1)), (-.70, (-1, 1)))):
        k.put('ck_marble_long', tx, 0, -1.0)
        k.solid(tx-.33, -1.28, tx+.33, -.72, 0, .74)
        for n, u, v, t in (('ck_card', .0, -.20, 180), ('ck_sugar', .10, -.19, 0), ('ck_vase' if i else 'ck_ash', -.10, -.19, 0)):
            k.put(n, tx+u, .7405, -1.0-v, t)
        for sx in seats:
            k.put('ck_chair', tx+sx*.65, 0, -1.0+(.03 if sx > 0 else -.02), -90*sx+(6 if i == 1 else -4), tint=TINT)
            if i == 2:                                          # hers, when she wants it: nobody else is put there
                continue
            k.seat('table', tx+sx*.60, -1.0, -90*sx, 'ActSitTalk' if i else 'ActSit', .02, 90+i, (tx+sx*.62, -1.52), cup=(tx+sx*.17, .742, -1.06))
        if i == 2:
            k.mark('ck_spot', tx, .7412, -1.0, 0)
            k.use('ck_window', tx+.40, 1.0, -1.15, .85)
    k.put('ck_cup_done', -7.70, .741, -.92, 200)
    k.put('ck_slice_done', -7.92, .741, -1.05, 30)
    with k.at(0, 0, -WALL, turn=180):                           # cakes and a fern look out of the window
        for u, n, q in ((8.55, 'ck_kettle', 1.), (5.0, 'ck_kettle_tall', 1.), (4.6, 'ck_jug', 1.), (3.5, 'ck_kettle', .9)):
            k.put(n, u, SILL-.009, -.02, r.uniform(-30, 30), scale=q)
    for x, z, q in ((-6.45, -4.35, 1.55), (-3.5, -3.2, 1.35), (.1, -2.5, 1.25)):      # globes; the first over the family table
        k.put('ck_globe', x, HIGH, z)
        k.lamp(x, HIGH-1.38, z, times(BULB, q), .16)
    # ---- a door that swings, to the kitchen; a stand for hats
    with k.at(0, 0, -DEEP):
        swing_door(k, -1.86)
    k.put('ck_hatstand', -2.90, 0, -6.42, 0)
    k.drum(-2.90, -6.42, .24, 0, 1.8)
    for i, (a, n, t) in enumerate(((17, 'coat', rgb(64, 74, 58)), (107, 'coat', rgb(120, 92, 62)))):
        u, v = -2.90+.165*math.cos(math.radians(a)), -6.42+.165*math.sin(math.radians(a))
        k.put(n, u, 1.66, v, a+20, scale=.86, tint=t)
    k.put('ck_hat', -2.90, 1.86, -6.42, 20, tint=rgb(96, 74, 52))


def settle(k):
    """The best seat in the house: for two, its back to the windows. Cushion .52 high and .795 deep, as the actors know it."""
    x, z0, z1 = SEAT[0], SEAT[1]+.124, SEAT[1]+.919
    w = .72
    k.box(x-w, .13, z0+.03, x+w, .36, z1, WALNUT, '', bevel=.010)
    for sx in (-1, 1):
        for z in (z0+.07, z1-.04):
            k.lathe([(.020, 0), (.026, .02), (.032, .11), (.030, .13)], 12, WALNUTD, (x+sx*(w-.08), 0, z), cap=False)
        k.box(x+sx*w-.028, .13, z1-.10, x+sx*w+.028, 1.02, z1+.10, WALNUTD, 'd', bevel=.012)
    for i in range(2):
        k.box(x-w+.012+i*w, .36, z0, x-.012+i*w, .52, z1, HIDE, 'd', bevel=.045)
        with k.at(x-w/2+i*w, .50, z1+.01, tilt=9):                  # two cushions that lean back
            k.box(-w/2+.022, 0, -.06, w/2-.022, .46, .035, HIDE, '', bevel=.040)
            k.boxes([(-.21+.21*a-.007, .14+.17*b, -.066, -.21+.21*a+.007, .154+.17*b, -.058) for a in range(3) for b in range(2)], HIDE)
    with k.at(x, .36, z1+.055, tilt=9):
        k.box(-w, -.24, -.012, w, .67, .012, WALNUT, 'd', bevel=.004)
    k.box(x-w-.05, 1.00, z1+.03, x+w+.05, 1.045, z1+.19, WALNUTD, '', bevel=.014)
    k.solid(x-w-.03, z0, x+w+.03, z1+.16, 0, 1.02)


def gilt_mirror(k, x, y, w, h):
    """Over the bench: gilt that has been to a sale, glass that has seen more than it says."""
    with k.at(x, y, .004):
        k.plate(rect(0, -h/2-.09, w+.18, h+.18), [rect(0, -h/2, w, h)], 0, .05, ('gilt', rgb(206, 170, 110)), edge=True)
        k.plate(rect(0, -h/2-.045, w+.09, h+.09), [rect(0, -h/2, w, h)], .05, .066, 'gilt', edge=True)
        k.rect(-w/2, -h/2, w/2, h/2, .012, ('chrome', rgb(206, 208, 202), SHINY))
        for sx in (-1, 1):
            for sy in (-1, 1):
                k.lathe([(.045, 0), (.030, .016), (0, .022)], 12, 'gilt', (sx*(w/2+.045), sy*(h/2+.045), .06), cap=False)


def swing_door(k, x, w=.86, h=2.06):
    """To the kitchen: a round window, a copper plate where the foot goes. It is always just closing."""
    for sx in (-1, 1):
        k.box(x+sx*(w/2+.035)-.05, 0, 0, x+sx*(w/2+.035)+.05, h+.03, .04, WALNUTD, 'bd', bevel=.008)
    k.box(x-w/2-.10, h, 0, x+w/2+.10, h+.12, .05, WALNUTD, 'b', bevel=.012)
    k.rect(x-w/2, 0, x+w/2, h, .010, GREEN)
    k.box(x-w/2+.04, .06, .010, x+w/2-.04, .30, .014, COPPER, 'b')
    k.box(x+w/2-.16, .98, .010, x+w/2-.07, 1.24, .014, COPPER, 'b')
    with k.at(x, 1.52, .010, tilt=90):
        k.lathe([(.17, 0), (.17, .012), (.145, .020), (.14, .004)], 28, COPPER, cap=False)
        k.lathe([(.14, .002), (0, .002)], 26, ('stucco', rgb(255, 214, 150), LIT), ao=.06, cap=False)


def leak(k):
    """A square of boards in the ceiling, a brown map round it, a bucket under it. It has been reported."""
    x, z = -4.35, -5.0
    with k.at(x, HIGH-.004, z, tilt=90):                        # face down
        k.picture('ck_stain', -.78, -.70, .78, .74, 0)
    b = ('boards', rgb(196, 176, 140))
    for i in range(5):
        k.box(x-.40+.16*i+.004, HIGH-.030, z-.36, x-.40+.16*(i+1)-.004, HIGH-.010, z+.36, b, 'u', bevel=.003)
    for v in (-.26, .26):
        k.box(x-.42, HIGH-.052, z+v-.035, x+.42, HIGH-.030, z+v+.035, b, 'u', bevel=.003)
    k.put('ck_bucket', x, 0, z, 35)
    k.drum(x, z, .17, 0, .30)
    k.mark('ck_leak0', x+.05, HIGH-.055, z+.02, 0)
    k.mark('ck_leak1', x+.05, .136, z+.02, 0)
    k.uses.append(('ck_leak', (x, .14, z), -400.))          # not a use: it goes on by itself
    k.put('cloth_bar', x+.22, .004, z+.12, 30)


# ---------------------------------------------------------------------------------------------------- the right arm: booths along Kingsway
def right_arm(k, r):
    with wing(k):
        n = 3
        for i in range(n):
            x = 2.72+i*1.98
            booth(k, x, -1.18, i, r)
        for x in (2.05, 4.9, 7.4):
            k.put('ck_globe', x, HIGH, -2.95)
            k.lamp(x, HIGH-1.38, -2.95, times(BULB, 1.25), .16)
        with k.at(0, 0, -DEEP):                                  # papers on sticks, umbrellas, the door one asks for
            k.box(6.60, 1.62, 0, 7.30, 1.66, .02, WALNUTD, 'b')
            k.put('ck_rack', 6.95, 1.62, .02)
            k.mark('paper_top', 6.95, 1.35, .10, 0)
            plain_door(k, 8.02, GREEN, .74, 2.02, frame_m=WALNUTD, panels_=1, knob=COPPER)
            frame(k, 'photo_ship1', 6.95, 2.42, .62, .434, WALNUTD, border=.028)
            k.put('tulip', 7.48, 1.86, .02)
            k.lamp(7.48, 1.98, .15, times(BULB, .5), .05)
        k.put('ck_brollies', 7.42, 0, -DEEP+.22)
        k.drum(7.42, -DEEP+.22, .14, 0, .5)
        # ---- the last table: whoever has been coming longest
        k.put('ck_marble', 7.30, 0, -4.75)
        k.drum(7.30, -4.75, .30, 0, .74)
        for a, act in ((205, 'ActSitRead'), (75, 'ActSit')):
            u, v = 7.30+.66*math.sin(math.radians(a)), -4.75+.66*math.cos(math.radians(a))
            k.put('ck_chair', u, 0, v, a+180, tint=TINT)
            k.seat('table', u-.05*math.sin(math.radians(a)), v-.05*math.cos(math.radians(a)), a+180, act, .02, 60, (u+.45*math.cos(math.radians(a)), v-.45*math.sin(math.radians(a))),
                   cup=(7.30+.20*math.sin(math.radians(a)), .742, -4.75+.20*math.cos(math.radians(a))))
        k.put('paper', 7.18, .741, -4.90, 200)
        k.put('ck_teapot', 7.44, .741, -4.62, 120)
        k.put('ck_ash', 7.32, .741, -4.60)
        with k.at(SIDE-.14, 0, (-WALL-DEEP)/2, turn=-90):
            frame(k, 'photo_strike1', -2.25, 1.88, .62, .434, WALNUTD, border=.028)
            frame(k, 'photo_ship1', -1.35, 1.88, .62, .434, WALNUTD, border=.028)
            gilt_mirror(k, 1.05, 1.98, 1.16, 1.16)
            for u in (.18, 1.92):
                k.put('tulip', u, 1.80, .02)
                k.lamp(u, 1.92, .15, times(BULB, .5), .05)


def booth(k, x, z, i, r):
    """Two high benches face to face, a table fixed to the wall, a hook for each coat."""
    d, high = 1.42, 1.42
    for sx in (-1, 1):
        b = x+sx*.93                                             # the back between two booths
        k.box(b-.030, .0, z-d/2, b+.030, high, z+d/2, WALNUT, 'd', bevel=.010)
        k.box(b-.045, high, z-d/2-.01, b+.045, high+.05, z+d/2+.01, WALNUTD, 'd', bevel=.012)
        k.box(b-.05, 0, z-d/2-.05, b+.05, high+.10, z-d/2+.05, WALNUTD, 'd', bevel=.014)
        ball_(k, b, high+.15, z-d/2, .045)
        with k.at(b, high+.05, z), k.of(group=GLASS):
            k.box(-.004, 0, -d/2+.05, .004, .26, d/2-.02, 'glass', 'd')
        k.box(b-.012, high+.31, z-d/2+.03, b+.012, high+.335, z+d/2, COPPER)
        s0, s1 = sorted((b-sx*.03, b-sx*.50))
        k.box(s0, .08, z-d/2+.03, s1, .39, z+d/2, WALNUT, 'd', bevel=.006)
        k.box(s0, .39, z-d/2+.02, s1, .475, z+d/2, HIDE, 'd', bevel=.030)
        p0, p1 = sorted((b-sx*.03, b-sx*.095))
        for j in range(2):
            a0 = z-d/2+.05+j*(d-.08)/2
            k.box(p0, .56, a0, p1, 1.22, a0+(d-.08)/2-.015, HIDE, '', bevel=.030)
            k.boxes([(b-sx*.099-.006, .70+.20*n, a0+.10+m*.22, b-sx*.099+.006, .712+.20*n, a0+.112+m*.22) for n in range(3) for m in range(3)], HIDE)
        k.solid(min(b-.03, s0), z-d/2-.05, max(b+.03, s1), z+d/2, 0, high)
        for j, v in enumerate((-.30, .32)):
            act = ('ActSitTalk', 'ActSit', 'ActEat')[(i+j+(sx > 0)) % 3]
            k.seat('table', b-sx*.40, z+v, -90*sx, act, .035, i, (b-sx*.62, z-d/2-.42), cup=(x+sx*.17, .742, z+v*.72))
        k.tube([(b-sx*.03, 1.36, z-d/2+.03), (b-sx*.09, 1.35, z-d/2+.0), (b-sx*.10, 1.39, z-d/2+.0)], .006, COPPER, 6)
    k.box(x-.34, .706, z-d/2+.10, x+.34, .7395, z+d/2, TOP, '', bevel=.006)
    marble(k, x-.335, z-d/2+.105, x+.335, z+d/2, .741)
    k.lathe([(.16, 0), (.165, .012), (.05, .04), (.03, .10), (.028, .62), (.09, .70)], 14, IRON, (x, 0, z-.22), cap=False)
    k.solid(x-.34, z-d/2+.10, x+.34, z+d/2, 0, .74)
    for n, u, v, t in (('ck_card', -.05, .52, 0), ('ck_sugar', .08, .50, 0), ('ck_vase' if i == 1 else 'ck_ash', .20, .44, 0)):
        k.put(n, x+u, .741, z+v, t)
    if i == 0:
        k.put('ck_teapot', x-.12, .741, z-.12, 40)
        k.put('ck_milk', x+.02, .741, z-.24)
    if i == 2:
        k.put('ck_cup_done', x+.16, .741, z-.1, 70)
        k.put('ck_slice_done', x-.15, .741, z-.16)
    k.put('ck_dish', x, HIGH, z+.05)
    k.lamp(x, HIGH-1.97, z+.05, times(BULB, .80), .05, (0, -1, 0), -.35, .35)
    k.lamp(x, HIGH-1.90, z+.05, times(BULB, .09), .10)


def ball_(k, x, y, z, r):
    k.lathe([(r*math.sin(math.pi*i/8), y-r*math.cos(math.pi*i/8)) for i in range(9)], 12, COPPER, (x, 0, z), sharp=179, cap=False)


# ---------------------------------------------------------------------------------------------------- outside
def pavement(k, r):
    """A strip of old flags, two green tables, a bay tree on either side of the door, the board everybody walks round."""
    s = k.site

    def g(x, z):
        return s.ground(x, z)
    xs, zs = np.linspace(-9.43, 3.60, 15), (0., .62, 1.24, 1.86, 2.48)
    with k.of(group=FRONT):                                     # the city had a bit of lawn here
        y = [[g(x, z)+.02 for z in zs] for x in xs]
        for i in range(len(xs)-1):
            for j in range(len(zs)-1):
                (a, b), (c, d) = xs[i:i+2], zs[j:j+2]
                k.quads([[(a, y[i][j+1], d), (b, y[i+1][j+1], d), (b, y[i+1][j], c), (a, y[i][j], c)]], ('yorkstone', rgb(214, 210, 200)))
        for i in range(len(xs)-1):
            k.quads([[(xs[i], y[i][-1]-.06, zs[-1]), (xs[i+1], y[i+1][-1]-.06, zs[-1]), (xs[i+1], y[i+1][-1], zs[-1]), (xs[i], y[i][-1], zs[-1])]], ('yorkstone', rgb(170, 166, 158)))
        for i, (x, z) in enumerate(((-7.6, 1.55), (-4.55, 1.55))):
            y = g(x, z)
            k.put('ck_pavement', x, y, z, 20*i)
            k.drum(x, z, .27, y, y+.72)
            for a in ((100, 250) if i == 0 else (80, 275)):
                u, v = x+.62*math.sin(math.radians(a)), z+.62*math.cos(math.radians(a))
                k.put('ck_folding', u, g(u, v), v, a+180)
                k.drum(u, v, .20, g(u, v), g(u, v)+.44)
            k.put('ck_ash', x+.05, y+.726, z-.08)
        for x in (DOOR-.98, CORNER-.12):
            y = g(x, .52)
            k.put('ck_bay', x, y, .52, 40*x)
            k.drum(x, .52, .20, y, y+1.5)
        x, z = -.25, 2.05
        k.put('ck_aboard', x, g(x, z), z, 18)
        k.solid(x-.30, z-.18, x+.30, z+.18, g(x, z), g(x, z)+.95)


def cafe(k):
    s = k.site
    r = Random(1926)
    front(k, r)
    shell(k)
    bar(k, r)
    left_arm(k, r)
    right_arm(k, r)
    pavement(k, r)
    k.mark('keeper_man', 0, 0, 0)
    k.mark('steam', 0, 0, 0)
    k.marks.update(eye=(-1.2, 1.5, -3.0), high=True, name='The Copper Kettle')      # high: across the road is only the crossing and sky


PLACES = {'copper_kettle': dict(build=cafe, site=cafe_site, town=cafe_town, size=(18.5, 10.5, HIGH), kind='cafe',
                                hours=[(9, 18)]+[(7, 20)]*5+[(8, 20)],
                                spare=('shut_kettle', 'ck_lever', 'ck_coffee0', 'ck_coffee1', 'ck_coffee2', 'ck_coffee3', 'ck_stream', 'ck_can', 'ck_cup', 'ck_cup_done', 'ck_slice', 'ck_slice_done', 'ck_drop', 'ck_ripple',
                                       'ck_crown', 'ck_teapot', 'ck_milk', 'd_hand_h', 'd_hand_m'))}
