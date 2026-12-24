"""Where Kingsmere goes when something has happened: the front desk of the police in Mercer Road, and casualty in Fever Hospital Road.

The station of 1936: a hall with a bowed counter, the office behind it, a store for what gets lost, three cells. Casualty: the
cottage hospital of 1897 in front, what 1985 thought of cubicles behind. src/city_rooms_care.cpp is what Lara can do in them.
"""
import math
from functools import partial
from random import Random

import numpy as np

import paint_care  # noqa: F401
import things_a  # noqa: F401
import things_b  # noqa: F401
import things_b_books  # noqa: F401
import things_b_news  # noqa: F401
import things_c  # noqa: F401
import things_care  # noqa: F401
import things_d  # noqa: F401
from kit import Hole, M, arch, rect, rgb
from places_a import flip, walling
from places_d import shaped_window
from room_kit import ALWAYS, FRONT, GLASS, LIT, ROOM, SHINY, WALL
from room_parts import bench, door_frame, door_leaf, frame, glazed, hole, plain_door, radiator, steps_out

BRASS, STEEL = 'gilt', 'chrome'
G = 'gloss'
WARM, TUBE, COOL = (1.0, .80, .57), (.86, 1.0, .93), (.90, .97, 1.0)


def times(c, k):
    return tuple(v*k for v in c)


# ==================================================================================================== what both need
def near_site(u, v, size, least, kinds=('office',)):
    """The house of the right kind nearest to a point of the plan that has room for it."""
    def find(town, lots, taken):
        import rooms
        best = None
        for q in lots:
            e = math.dist(q.a+q.d*q.wide/2, (u, v))
            if q.prism in taken or q.place < 0 or q.kind not in kinds or e > 40:
                continue
            got = rooms.site(town, q, dict(size=size, least=least))
            if got and (best is None or 3*got[0]+e/4 < best[0]):
                best = (3*got[0]+e/4, q, *got[1:])
        if best is None:
            raise SystemExit(f'no house near {u} {v}')
        return best[1:]
    return find


def door_moved(x, town, lot, s, f, k):
    """People walk to the door where it is now."""
    import lotsof
    import rooms
    p = f(x, 0, .95)
    n = rooms.door_step(town, p, f(0, 0, 0)-f(0, 0, 1))
    a = town.get(b'WPLC', lotsof.PLACE).copy()
    for q in ('x', 'z', 's', 'd', 'way', 'link'):
        a[q][lot.place] = a[q][n]
    town.put(b'WPLC', a[:n])


def post_moved(town, lot, s, f, k):
    """The city had put a street lamp right before the door people are carried in by. It stands between two windows now, its light with it."""
    from lotsof import S
    from pack import THING
    t, light = town.get(b'THNG', THING).copy(), town.get(b'LAMP', '<f4').reshape(-1, 8).copy()
    rows = [i for i, *_ in town.things('lamp_tall')]
    door, by = f(WAY, 0, 2.8), f(1.10, 0, 0)-f(WAY, 0, 0)
    d = [math.hypot(*(t['p'][i]-door)[[0, 2]]) for i in rows]
    i = rows[int(np.argmin(d))]
    if min(d) > 1.6*M:
        return
    old = t['p'][i].copy()
    new = old+by
    new[1] = town.height(new[0]/S, new[2]/S)
    n = np.flatnonzero(np.hypot(light[:, 0]-old[0], light[:, 2]-old[2]) < 4*M)
    t['p'][i] = new
    light[n, :3] += new-old
    town.put(b'THNG', t)
    town.put(b'LAMP', light)
    print(f'  a street lamp and {len(n)} light moved by {np.hypot(by[0], by[2])/M:.1f} m')


def partition(k, a, b, high, one, two, holes=(), thick=.14, reveal=None, y0=0., solid=True):
    """A wall between two points (x, z). one: the bands (places_a.walling) of the side on the left of the way from a to b, two: of the other.

    holes in metres from its middle, as the side one sees them when its x runs the way."""
    ax, az, bx, bz = *a, *b
    long, turn = math.hypot(bx-ax, bz-az), math.degrees(math.atan2(-(bz-az), bx-ax))
    reveal = reveal or (one or two)[0][1]
    with k.at((ax+bx)/2, y0, (az+bz)/2, turn=turn):
        if one:
            with k.at(0, 0, thick/2):
                walling(k, long, one, holes, reveal, thick)
        if two:
            with k.at(0, 0, -thick/2, turn=180):
                walling(k, long, two, flip(holes), reveal, 0. if one else thick)      # one of them lines the openings
        for q in holes:                                     # the sill, which walling leaves out
            if q.lo[1] > .02:
                k.quads([[(q.lo[0], q.lo[1], thick/2), (q.hi[0], q.lo[1], thick/2), (q.hi[0], q.lo[1], -thick/2), (q.lo[0], q.lo[1], -thick/2)]], reveal)
        if solid:
            x = -long/2
            for u, v in sorted((q.lo[0], q.hi[0]) for q in holes if q.lo[1] < .3):
                if u-x > .02:
                    k.solid(x, -thick/2, u, thick/2, 0, high, True)
                x = v
            if long/2-x > .02:
                k.solid(x, -thick/2, long/2, thick/2, 0, high, True)


def open_leaf(k, x, z, turn, w, m, dark, glass=None, word=None, knob=STEEL, h=2.05):
    """A door that stands open: hung at x z, going the way turn says (0 along x, 90 into the house). Nobody shuts it."""
    with k.at(x, 0, z, turn=turn):
        k.box(0, .012, -.021, w, h, .021, m, bevel=.004)
        for t in (0, 180):
            with k.at(w/2, 0, 0, turn=t), k.at(0, 0, .021):
                k.box(-w/2+.10, .16, 0, w/2-.10, .96, .010, dark, 'b', bevel=.007)
                if glass:
                    k.box(-w/2+.10, glass[0], 0, w/2-.10, glass[1], .004, (G, rgb(206, 214, 206), SHINY), 'b')
                    k.boxes([(-w/2+.07, glass[0]-.03, 0, -w/2+.10, glass[1]+.03, .012), (w/2-.10, glass[0]-.03, 0, w/2-.07, glass[1]+.03, .012), (-w/2+.10, glass[0]-.03, 0, w/2-.10, glass[0], .012), (-w/2+.10, glass[1], 0, w/2-.10, glass[1]+.03, .012)], dark, 'b')
                else:
                    k.box(-w/2+.10, 1.06, 0, w/2-.10, h-.12, .010, dark, 'b', bevel=.007)
                if word:
                    k.picture(word, -.20, 1.42, .20, 1.564, .0112)
                with k.at((w/2-.07)*(1 if t == 0 else -1), 1.02, 0, tilt=90):
                    k.lathe([(.022, 0), (.022, .004), (.008, .01), (.008, .03), (.024, .038), (.024, .05), (0, .06)], 10, knob, cap=False)
        k.solid(.02, -.03, w, .03, 0, 2.0)


def lift(k, by=.002):
    """Every picture comes this much forward: half a millimetre is not enough for the depth of the screen."""
    for i, (t, q) in enumerate(zip(k.tag, k.parts)):
        if t['pic'] and t['pic'][0] == 'pic':
            k.parts[i] = (q[0]+q[1]*by, *q[1:])


def doorstep(k, h, m):
    """The stone one steps on, a hair above the floor and the front's own stone."""
    with k.of(group=FRONT):
        k.box(h.lo[0]-.05, -.16, -WALL, h.hi[0]+.05, .003, .02, m, 'bd', bevel=.012)


def pane(k, a, b, h, m, z=0., cols=1, rows=1, bar=.03, rim=.05, deep=.05, glass=True):
    """Frame, bars and glass in an opening h of a wall inside, in the frame of partition(a, b)."""
    ax, az, bx, bz = *a, *b
    with k.at((ax+bx)/2, 0, (az+bz)/2, turn=math.degrees(math.atan2(-(bz-az), bx-ax))):
        x0, y0, x1, y1 = h.lo[0], h.lo[1], h.hi[0], h.hi[1]
        q = [(x0, y0, x0+rim, y1), (x1-rim, y0, x1, y1), (x0+rim, y0, x1-rim, y0+rim), (x0+rim, y1-rim, x1-rim, y1)]
        q += [(x0+(x1-x0)*i/cols-bar/2, y0+rim, x0+(x1-x0)*i/cols+bar/2, y1-rim) for i in range(1, cols)]
        q += [(x0+rim, y0+(y1-y0)*i/rows-bar/2, x1-rim, y0+(y1-y0)*i/rows+bar/2) for i in range(1, rows)]
        k.boxes([(p, r, z-deep/2, t, v, z+deep/2) for p, r, t, v in q], m)
        if glass:
            with k.of(group=GLASS):
                k.rect(x0+rim, y0+rim, x1-rim, y1-rim, z, 'glass', uv=[(0, 0), (x1-x0, 0), (x1-x0, y1-y0), (0, y1-y0)])


def sky(k, name, x0, y0, x1, y1, z):
    """A picture lit by the sky behind it: glass bricks, a lay light."""
    with k.of(shade=False):
        k._put([(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], np.tile((0, .2, -.98), (4, 1)), ('@'+name, None, 0), 1., [(0, 1), (1, 1), (1, 0), (0, 0)], [(0, 1, 2), (0, 2, 3)])


def outer_walls(k, high, bands, back=(), left=(), right=(), reveal=None):
    s = k.site
    for side, long, cut in (('left', s.d, left), ('right', s.d, right), ('back', s.w, back)):
        if bands.get(side):
            with k.against(side):
                walling(k, long, bands[side], cut, reveal or bands[side][0][1], .2)


def front_inside(k, bands, holes, reveal, deep=.10):       # as far as the front's own stone reaches in
    with k.against('front'):
        walling(k, k.site.w, bands, flip(holes), reveal, deep)
        k.quads([[(q.lo[0], q.lo[1], 0), (q.hi[0], q.lo[1], 0), (q.hi[0], q.lo[1], -deep), (q.lo[0], q.lo[1], -deep)] for q in flip(holes) if q.lo[1] > .1], reveal)


def shut(k, x0, x1, holes):
    """The front for whoever runs into it, and the walls beside the room."""
    s = k.site
    x, top = x0, s.head+.05
    for a, b in holes:
        k.solid(x, -WALL, a, 0, -.9, top, True)
        k.solid(a, -WALL, b, 0, 2.15, top, True)
        x = b
    k.solid(x, -WALL, x1, 0, -.9, top, True)


def tubes(k, x, y, z, n=1, turn=0., c=TUBE, power=1.25, drop=.0, gap=1.3):
    """A row of fluorescent tubes on the ceiling, each two lamps."""
    with k.at(x, y-drop, z, turn=turn):
        for i in range(n):
            u = (i-(n-1)/2)*gap
            k.put('tube_light', u, 0, 0)
            if drop:
                for e in (-.4, .4):
                    k.tube([(u+e, 0, 0), (u+e, drop, 0)], .003, STEEL, 5)
            for e in (-.3, .3):
                k.lamp(u+e, -.12, 0, times(c, power), .12, (0, -1, 0), -.55, .15)


def screws(k, pts, r=.009, m=STEEL, z=.004):
    for x, y in pts:
        k.box(x-r, y-r, 0, x+r, y+r, z, m, 'b', bevel=r*.4)


# ==================================================================================================== the police station
STONE, PLINTH = ('limestone', rgb(236, 234, 226)), ('granite', rgb(70, 74, 80))
BLUE, BLUED = (G, rgb(24, 38, 78), SHINY), (G, rgb(16, 26, 54), SHINY)
WALNUT, WALNUTD = ('oak', rgb(160, 104, 66), SHINY), ('oak', rgb(108, 68, 46), SHINY)
SASH = (G, rgb(210, 212, 204))
TILES = ('pd_tile', .62, 0xFFFFFFFF, True)
PAINT = ('pd_paint', 3.1)
BLACK, CREAMY = (G, rgb(26, 28, 30), SHINY), (G, rgb(234, 226, 202))
DOOR = -1.2                                                   # the middle of the way in
HALL, CELLS = 3.5, 5.3                                        # the right wall of hall and office; where the cells begin
STORE, LINE = -4.25, -5.75                                    # the back wall of the store; counter, gate and office begin
LEFT = -5.7                                                   # the detectives' glass box ends
HIGH, LOW = 3.95, 3.02                                        # hall; everything behind it
CELL = (-8.25, -10.65)                                        # cell 2, from and to


def police(k):
    s = k.site
    r = Random(1936)
    zb = -WALL-s.d
    k.marks.update(eye=(-1.5, 1.6, -4.2), name='Kingsmere City Police', height=HIGH, high=True)
    windows = [hole(-8.25, 1.12, -5.75, 3.10), hole(-5.25, 1.12, -2.85, 3.10), hole(.45, 1.12, 2.95, 3.10), hole(4.05, 1.12, 6.05, 3.10), hole(6.45, 1.12, 8.45, 3.10)]
    police_front(k, windows)
    # ---- floors and ceilings
    with k.papered('pd_terrazzo', 1.5, 0xFFFFFFFF, True):
        k.floor(-s.w/2, LINE, HALL, -WALL, 0, None)
        k.floor(HALL, LINE, s.w/2, STORE, 0, None)
    with k.papered('pd_lino', 1.7, 0xFFFFFFFF, True):
        k.floor(-s.w/2, zb, HALL, LINE, 0, None)
    with k.papered('pd_lino', 1.7, rgb(200, 196, 190), True):
        k.floor(HALL, STORE, s.w/2, -WALL, 0, None)
    grey = ('concrete', rgb(150, 152, 150), SHINY)
    k.floor(HALL, zb, CELLS, LINE, 0, (G, rgb(104, 58, 46), SHINY))
    k.floor(CELLS, CELL[1], s.w/2, CELL[0], 0, grey)
    white = ('stucco', rgb(238, 232, 214))
    k.floor(-s.w/2, LINE, HALL, -WALL, HIGH, white, up=False)
    k.floor(HALL, LINE, s.w/2, -WALL, LOW+.10, white, up=False)
    k.floor(-s.w/2, zb, HALL, LINE, LOW, white, up=False)
    k.floor(HALL, zb, CELLS, LINE, LOW, white, up=False)
    k.floor(CELLS, CELL[1], s.w/2, CELL[0], LOW, white, up=False)
    k.tread((0, 0, -WALL+.35), (0, 0, zb), s.w/2)
    for y, d in ((HIGH-.05, .20), (HIGH-.10, .13), (HIGH-.15, .06)):       # a stepped cornice, as 1936 had it
        for a, b, c, e in ((-s.w/2, HALL, -WALL-d, -WALL), (-s.w/2, HALL, LINE, LINE+d), (-s.w/2, -s.w/2+d, LINE, -WALL), (HALL-d, HALL, LINE, -WALL)):
            k.box(a, y, c, b, y+.05, e, white, 'u')
    # ---- walls
    dado = [(.14, BLACK), (1.38, TILES), (1.44, BLACK)]
    hall = dado+[(HIGH, PAINT)]
    low = dado+[(LOW+.12, PAINT)]
    off = [(.12, BLACK), (1.10, (G, rgb(120, 134, 116), SHINY)), (1.13, BLACK), (LOW, PAINT)]
    bars = [(.12, BLACK), (LOW+.12, ('pd_cell', 1.0, 0xFFFFFFFF, True))]
    front_inside(k, hall, [hole(DOOR-1.12, 0, DOOR+1.12, 2.62), *windows], CREAMY)
    with k.against('left'):                                  # hall, then office
        m = (-WALL+zb)/2
        for a, b, w in ((-WALL, LINE, hall), (LINE, zb, off)):
            u = -((a+b)/2-m)
            with k.at(u, 0, 0):
                walling(k, abs(a-b), w)
    with k.at(0, 0, zb):
        for a, b, w in ((-s.w/2, HALL, off), (HALL, CELLS, bars)):
            with k.at((a+b)/2, 0, 0):
                walling(k, b-a, w)
    store = [(LOW+.12, ('stucco', rgb(206, 204, 190)))]
    with k.at(s.w/2, 0, (-WALL+STORE)/2, turn=-90):
        walling(k, STORE*-1-WALL, store)
    with k.at(s.w/2, 0, (STORE+LINE)/2, turn=-90):
        walling(k, STORE-LINE, low)
    # hall | store, with the hatch
    hatch = hole(-1.25, .98, 1.05, 2.42)
    a, b = (HALL, -WALL), (HALL, STORE)
    partition(k, a, b, HIGH, store, hall, [hatch], reveal=CREAMY)
    with k.at(HALL-.07, 0, STORE-.036, turn=-90):            # the hand's breadth where the next wall begins
        walling(k, .074, hall)
    lost_hatch(k, a, b, hatch)
    # store | passage
    mid = (s.w/2+HALL-.07)/2
    partition(k, (s.w/2, STORE), (HALL-.07, STORE), LOW+.12, low, store, [hole(mid-6.36, 0, mid-5.54, 2.08)], reveal=CREAMY)
    k.boxes([(x-.035, 0, STORE-.09, x+.035, 2.12, STORE+.09) for x in (5.52, 6.38)]+[(5.485, 2.07, STORE-.09, 6.415, 2.14, STORE+.09)], BLUED)
    open_leaf(k, 5.53, STORE-.095, 176, .80, BLUE, BLUED, word='pd_door2')
    # over the passage, where the hall's ceiling is higher
    k.quads([[(HALL, LOW+.10, LINE), (HALL, LOW+.10, STORE+.07), (HALL, HIGH, STORE+.07), (HALL, HIGH, LINE)]], ('stucco', rgb(228, 220, 196)))
    # passage | corridor: the gate
    ga, gb = (HALL, LINE), (s.w/2, LINE)
    long = s.w/2-HALL
    gate = hole(-long/2+.16, 0, -long/2+1.56, 2.32)
    partition(k, ga, gb, LOW+.12, low, bars, [gate], reveal=(G, rgb(200, 200, 190)))
    police_gate(k, HALL+.16, HALL+1.56)
    # office | corridor, with a window
    oa, ob = (HALL, LINE), (HALL, zb)
    ol = LINE-zb
    look = hole(-1.2, 1.12, .4, 2.12)
    partition(k, oa, ob, LOW, bars, off, [look], reveal=CREAMY)
    pane(k, oa, ob, look, BLUE, cols=2)
    # corridor | cells
    ca, cb = (CELLS, LINE), (CELLS, zb)
    mid = (LINE+zb)/2
    ways = [hole(z0-.46, 0, z0+.46, 2.08) for z0 in (mid-(-7.05), mid-sum(CELL)/2, mid-(-11.95))]
    partition(k, ca, cb, LOW, bars, bars, [ways[1]], reveal=(G, rgb(96, 116, 116)))
    cells(k, ca, cb, ways, r)
    # detectives: a glass box in the corner
    da, db = (-s.w/2, LINE), (LEFT, LINE)
    dl = LEFT+s.w/2
    dh = [hole(-dl/2+.20, 0, -dl/2+1.02, 2.06), hole(-dl/2+1.20, 1.06, dl/2-.12, 2.36)]
    wood = [(1.06, WALNUT), (LOW, ('stucco', rgb(228, 220, 196)))]
    partition(k, da, db, LOW, [(1.06, WALNUT), (HIGH, PAINT)], wood, dh, thick=.09, reveal=WALNUTD)
    ea, eb = (LEFT, LINE), (LEFT, -9.35)
    eh = [hole(-1.62, 1.06, 1.62, 2.36)]
    partition(k, ea, eb, LOW, wood, wood, eh, thick=.09, reveal=WALNUTD)
    partition(k, (-s.w/2, -9.35), (LEFT, -9.35), LOW, wood, off, [], thick=.09)
    detectives(k, da, db, dh, ea, eb, eh, r)
    counter(k, r)
    office(k, r, zb)
    hall_things(k, r)
    lost(k, r)
    # ---- light
    for x in (-6.6, -3.0, .9):
        k.put('pd_disc', x, HIGH, -3.0)
        k.lamp(x, HIGH-.92, -3.0, times(WARM, 2.5), .20)
    shut(k, s.left, s.right, [(DOOR-.53, DOOR+.53)])
    k.mark('keeper_policewom', 0, 0, 0)


def police_front(k, windows):
    """Portland stone in long courses, steel windows, a blue lamp; over the door the year in which the money ran out."""
    s = k.site
    door, sides = hole(DOOR-.60, 0, DOOR+.60, 2.55), [hole(DOOR-1.12, .12, DOOR-.70, 2.55), hole(DOOR+.70, .12, DOOR+1.12, 2.55)]
    y0, y1 = s.foot-.10, s.head
    with k.of(group=FRONT):
        k.plate([(s.left, y0), (s.right, y0), (s.right, y1), (s.left, y1)], [door, *sides, *windows], -WALL+.1, 0, STONE, reveal=STONE)
        for y in np.arange(.92, y1-.3, .46):                # the courses: a shadow between two of them
            x = s.left
            cuts = sorted((q.lo[0]-.02, q.hi[0]+.02) for q in (*windows, hole(DOOR-1.62, 0, DOOR+1.62, 3.34)) if q.lo[1]-.02 < y < q.hi[1]+.02)
            for a, b in cuts+[(s.right, s.right)]:
                if a-x > .04:
                    k.box(x, y-.007, 0, a, y+.007, .0015, ('limestone', rgb(120, 116, 106)), 'b')
                x = b
        for a, b in ((s.left, DOOR-1.60), (DOOR+1.60, s.right)):
            k.box(a, y0, 0, b, .46, .045, PLINTH, 'b', bevel=.012)
        for q in windows:                                   # a stone lip all round, a deep sill
            k.plate(q.grown(.10), [q], 0, .05, ('limestone', rgb(250, 248, 240)), edge=True)
            k.box(q.lo[0]-.16, q.lo[1]-.10, 0, q.hi[0]+.16, q.lo[1], .13, ('limestone', rgb(250, 248, 240)), 'b', bevel=.012)
        # ---- the portal: three steps of stone going in, a slab over it
        for i, g in enumerate((.50, .34, .18)):
            z = .10+.07*(2-i)
            for e in (-1, 1):
                a, b = sorted((DOOR+e*(1.12+g), DOOR+e*(1.12+g-.17)))
                k.box(a, y0, 0, b, 2.62+g, .30-z+.05, ('limestone', rgb(246, 244, 236)), 'b', bevel=.012)
            k.box(DOOR-1.12-g, 2.62+g-.17, 0, DOOR+1.12+g, 2.62+g, .30-z+.05, ('limestone', rgb(246, 244, 236)), 'b', bevel=.012)
        k.box(DOOR-1.82, 3.34, 0, DOOR+1.82, 3.46, .74, ('concrete', rgb(236, 234, 226)), 'b', bevel=.03)
        k.box(DOOR-1.82, 3.375, .735, DOOR+1.82, 3.425, .748, STEEL, 'b')
        k.letters('POLICE', DOOR, 3.475, .56, .43, BLUE, w=.068, deep=.05, lift=.0)
        k.bars([(DOOR-1.1, 3.47, .55), (DOOR-1.1, 3.80, .55)], [(DOOR+1.1, 3.47, .55), (DOOR+1.1, 3.80, .55)], .02, STEEL)
        k.box(s.left, 4.12, 0, s.right, 4.17, .05, ('limestone', rgb(250, 248, 240)), 'b', bevel=.012)
        k.box(s.left, y1-.10, 0, s.right, y1, .10, ('limestone', rgb(250, 248, 240)), 'b', bevel=.02)
        k.letters('KINGSMERE CITY POLICE', -6.55, 3.62, 0, .22, BLUE, w=.036, deep=.02, lift=.02)
        k.letters('MERCER ROAD', 5.9, 3.62, 0, .22, BLUE, w=.036, deep=.02, lift=.02)
        for e in (-.7, .7):                                  # on the slab, behind the letters: at night they stand dark before lit stone
            k.lamp(DOOR+e, 3.58, .30, times(WARM, .8), .08, (0, .55, -.85), -.2, .5)
        for x in (DOOR-1.5, DOOR+1.5):                       # under the slab, two lamps let into it
            k.lathe([(0, 3.334), (.085, 3.334)], 16, ('stucco', rgb(255, 236, 200), LIT), (x*.62+DOOR*.38, 0, .44), ao=.5, cap=False)
        k.lamp(DOOR, 3.30, .46, times(WARM, 1.3), .20, (0, -1, .1), .0, .7)
        k.put('pd_bluelamp', DOOR+2.16, 3.44, .0)
        k.lamp(DOOR+2.16, 3.18, .74, (.10, .28, 1.5), .16)
        # ---- the case with the poster, the stone, the bell for the night, a boot scraper
        with k.at(-9.55, 0, 0):
            k.box(-.46, .98, 0, .46, 2.36, .06, BLUE, 'b', bevel=.012)
            k.picture('pd_recruit', -.40, 1.05, .40, 2.29, .0615)
            k.tube([(-.36, 2.40, .05), (0, 2.42, .16), (.36, 2.40, .05)], .012, STEEL, 7)
        k.picture('pd_date', 3.22, .52, 3.78, 1.06, .0520) if s.right > 9 else None
        k.box(3.20, .50, 0, 3.80, 1.08, .051, ('granite', rgb(150, 156, 158)), 'b', bevel=.004)
        with k.at(DOOR-1.32, 1.35, .24, tilt=90):
            k.lathe([(.05, 0), (.05, .012), (.022, .016), (.022, .026), (0, .03)], 18, BRASS, cap=False)
        k.box(DOOR+1.30, -.02 if s.step < .1 else -s.step, .30, DOOR+1.52, .10, .33, BLACK, 'd')
    for q in windows:
        glazed(k, q, SASH, cols=3, rows=4, z=-.13, bar=.028, rim=.04, deep=.05, clear=.82, board=('stucco', rgb(232, 226, 206)))
    door_frame(k, door, BLUE, z=-.13, wide=.05)
    doorstep(k, door, ('granite', rgb(120, 122, 124)))
    k.boxes([(DOOR+e*.65-.055, 0, -WALL+.085, DOOR+e*.65+.055, 2.56, -WALL+.098) for e in (-1, 1)]+[(DOOR-1.13, 2.545, -WALL+.085, DOOR+1.13, 2.64, -WALL+.098)]
            , BLUED, 'f')                                    # what is between the three openings, from inside
    k.boxes([(DOOR+e*.88-.25, 0, -WALL-.006, DOOR+e*.88+.25, .131, -WALL+.101) for e in (-1, 1)], BLUED, 'd')
    for q in sides:
        glazed(k, q, BLUE, cols=1, rows=5, z=-.15, bar=.028, rim=.05, clear=.8)
    door_leaf(k, door, BLUE, glass=(1.05, 2.28), wide=.05, z=-.16, left=False, panels=1, knob=STEEL)
    k.use('door', DOOR, 1.0, -.4)
    k.mark('pd_step', DOOR-1.0, -s.step, 1.25, 180)


def lost_hatch(k, a, b, h):
    """Where things that have been lost look at people who have lost them."""
    ax, az, bx, bz = *a, *b
    with k.at((ax+bx)/2, 0, (az+bz)/2, turn=math.degrees(math.atan2(-(bz-az), bx-ax))), k.at(0, 0, 0, turn=180):          # +z to the hall
        x0, x1, y0, y1 = -h.hi[0], -h.lo[0], h.lo[1], h.hi[1]
        k.box(x0-.10, y0-.05, -.16, x1+.10, y0+.006, .26, WALNUT, '', bevel=.014)
        for x in (x0, x1):
            k.box(x-.05, y0, -.085, x+.05, y1+.05, .10, WALNUTD, 'b', bevel=.008)
        k.box(x0-.05, y1-.006, -.085, x1+.05, y1+.09, .10, WALNUTD, 'b', bevel=.008)
        w = STEEL                                            # wire over the upper part; below it hands may pass
        n = int((x1-x0)/.09)
        k.bars([(x0+(x1-x0)*i/n, y0+.62, 0) for i in range(1, n)], [(x0+(x1-x0)*i/n, y1, 0) for i in range(1, n)], .005, w)
        k.bars([(x0, y0+.62+.09*j, 0) for j in range(1, 10)], [(x1, y0+.62+.09*j, 0) for j in range(1, 10)], .005, w)
        k.box(x0, y0+.60, -.015, x1, y0+.63, .015, w)
        c = (x0+x1)/2
        k.box(c-.98, y1+.16, .068, c+.98, y1+.44, .095, WALNUTD, 'b', bevel=.006)
        k.picture('pd_lostsign', c-.94, y1+.175, c+.94, y1+.425, .097)
        k.put('pd_deskbell', x1-.22, y0+.006, .10)
        k.solid(x0-.10, -.16, x1+.10, .28, 0, y0)
        k.use('pd_lost', c, 1.1, .20, 1.15)


def police_gate(k, x0, x1):
    """Bars painted so often that they have gone round. It stands open: there is a wedge."""
    m = (G, rgb(96, 116, 116), SHINY)
    k.boxes([(x0-.03, 0, LINE-.09, x0+.03, 2.32, LINE+.09), (x1-.03, 0, LINE-.09, x1+.03, 2.32, LINE+.09), (x0, 2.27, LINE-.09, x1, 2.33, LINE+.09)], m)
    with k.at(x0+.02, 0, LINE-.10, turn=87):                 # the leaf, folded back against the office's wall
        w = x1-x0-.06
        n = 9
        k.bars([(.04+(w-.08)*i/(n-1), .06, 0) for i in range(n)], [(.04+(w-.08)*i/(n-1), 2.20, 0) for i in range(n)], .024, m)
        k.boxes([(.02, y, -.016, w-.02, y+.05, .016) for y in (.05, 1.02, 2.17)], m)
        k.box(w-.16, .92, -.03, w-.02, 1.16, .03, STEEL, bevel=.006)
        k.solid(0, -.03, w, .03, 0, 2.2)
    with k.at((x0+x1)/2, 2.42, LINE+.072):
        k.box(-.62, 0, 0, .62, .29, .02, WALNUTD, 'b', bevel=.004)
        k.picture('pd_custody', -.59, .015, .59, .275, .0212)


def cells(k, ca, cb, ways, r):
    """Three doors of steel. Behind the middle one: a bench, a blanket, a window for the sky to look in."""
    s = k.site
    zb = cb[1]
    green = (G, rgb(96, 116, 116))
    mid = (LINE+zb)/2
    for i, q in enumerate(ways):
        z = mid-q.c[0]
        with k.at(CELLS-.07, 0, z, turn=-90):                # +z to the corridor
            k.box(-.54, 0, -.02, -.46, 2.16, .035, green, 'd', bevel=.006)
            k.box(.46, 0, -.02, .54, 2.16, .035, green, 'd', bevel=.006)
            k.box(-.54, 2.08, -.02, .54, 2.17, .035, green, bevel=.006)
            k.letters(str(i+1), 0, 2.27, 0, .20, BLUE, w=.034, deep=.004, lift=.0)
            if i != 1:
                with k.at(-.46, 0, -.02):
                    k.put('pd_celldoor', 0, 0, 0)
            else:
                k.mark('pd_hinge', -.46, 0, .0, 0)          # the door is the game's: open, unless somebody has to stay
            k.box(.62, 1.30, 0, .84, 1.60, .012, WALNUTD, 'b')
            k.picture(f'pd_slate{i}', .635, 1.315, .825, 1.585, .0125)
        if i != 1:
            k.solid(CELLS-.12, z-.46, CELLS, z+.46, 0, 2.1, True)
    z0, z1 = CELL
    white = ('pd_cell', 1.0, 0xFFFFFFFF, True)
    for a, turn in ((z0, 180), (z1, 0)):                    # its own walls
        with k.at((CELLS+s.w/2)/2, 0, a, turn=turn):
            walling(k, s.w/2-CELLS, [(.10, BLACK), (1.96, white), (LOW, ('stucco', rgb(226, 220, 200)))])
    with k.at(s.w/2, 0, (z0+z1)/2, turn=-90):
        w = hole(-.55, 1.98, .55, 2.62)
        walling(k, z0-z1, [(.10, BLACK), (1.96, white), (LOW, ('stucco', rgb(226, 220, 200)))], [w], (G, rgb(226, 220, 200)), .30)
        k.quads([[(-.55, 1.98, 0), (.55, 1.98, 0), (.55, 2.10, -.30), (-.55, 2.10, -.30)]], (G, rgb(226, 220, 200)))
        sky(k, 'pd_glassbrick', -.55, 2.06, .55, 2.62, -.26)
        with k.at(0, 0, -.27, turn=180):                    # and the light of it
            k.window(-.55, 2.10, .55, 2.62, 0, -1, .8)
        k.bars([(-.44+.11*i, 1.98, -.10) for i in range(9)], [(-.44+.11*i, 2.62, -.10) for i in range(9)], .018, STEEL)
    k.solid(CELLS+.07, z0, s.w/2, z0+.10, 0, LOW, True)
    k.solid(CELLS+.07, z1-.10, s.w/2, z1, 0, LOW, True)
    # ---- the bench along the far wall of the cell, head to the window
    x0, x1 = s.w/2-2.12, s.w/2-.02
    zz = z1+.40
    k.box(x0, .34, z1, x1, .43, z1+.76, ('oak', rgb(150, 112, 78), SHINY), '', bevel=.008)
    k.box(x0+.04, 0, z1, x1, .34, z1+.68, (G, rgb(206, 204, 192), SHINY), 'd')
    k.box(x0+.03, .43, z1+.03, x1-.02, .53, z1+.73, ('cloth', rgb(48, 72, 120), SHINY), 'd', bevel=.03)
    k.box(x1-.52, .53, z1+.10, x1-.06, .60, z1+.66, ('cloth', rgb(210, 212, 206)), 'd', bevel=.03)
    for i in range(3):                                      # a blanket, folded by somebody who was in the navy
        k.box(x0+.10+.012*i, .53+.038*i, z1+.12+.01*i, x0+.56-.012*i, .568+.038*i, z1+.62-.01*i, ('cloth', rgb(120-6*i, 116-6*i, 110-6*i)), 'd', bevel=.014)
    k.solid(x0, z1, x1, z1+.76, 0, .55)
    # ---- a wall as high as a hip, and what it is polite about
    k.box(CELLS+.07, 0, z0-.88, CELLS+.86, 1.0, z0-.78, (G, rgb(224, 222, 208), SHINY), 'd', bevel=.01)
    k.solid(CELLS+.07, z0-.88, CELLS+.86, z0-.78, 0, 1.0)
    with k.at(CELLS+.40, 0, z0-.02, turn=180):
        k.lathe([(.12, 0), (.13, .02), (.15, .26), (.20, .38), (.205, .40), (.16, .40), (.12, .30), (0, .26)], 18, STEEL, (0, 0, .30), cap=False)
        k.box(-.17, 0, 0, .17, .82, .10, STEEL, 'b', bevel=.012)
    k.solid(CELLS+.18, z0-.52, CELLS+.62, z0, 0, .8)
    with k.at((CELLS+s.w/2)/2, 0, z1):                       # sixty years of company
        k.picture('pd_scratches', -.62, .78, .52, 1.58, .004)
        with k.papered('pd_paint', 1.1, rgb(232, 226, 206)):  # and a fresh piece over the bench, for whoever comes next
            k.rect(.58, .88, 1.36, 1.50, .004, None)
        k.mark('pd_wall', .68, 1.40, 0, 0)
    with k.at((x0+x1)/2-.05, LOW-.004, zz+.24, turn=90, tilt=90):   # to be read by whoever lies there, head to the window
        k.picture('pd_ceiling', -.60, -.16, .60, .16, 0)
    with k.at(CELLS+.07, 2.44, (z0+z1)/2, turn=90):
        k.put('pd_cage', 0, 0, 0)
    k.lamp(CELLS+.22, 2.40, (z0+z1)/2, times(WARM, 1.15), .10)
    for z in (-7.9, -11.0):                                 # the corridor's own
        with k.at(CELLS-.07, 2.62, z, turn=-90):
            k.put('pd_cage', 0, 0, 0)
        k.lamp(CELLS-.24, 2.58, z, times(WARM, 1.25), .10)
    for n in ('pd_cell', 'cell'):                           # by the window, behind whoever sits on the bench, looking to the door: she must not stand in her own picture
        k.mark(n, s.w/2-.44, 0, z0-.52, 257)
    k.mark('pd_bunk', x1-.32, .60, z1+.38, -90)              # her head, looking to the door
    k.use('pd_cot', (x0+x1)/2-.4, 1.0, z1+.80, 1.05)
    # ---- at the end of the corridor: a mop, a tap, a chair that has been sat on at four in the morning
    k.put('mop', HALL+.42, 0, zb+.35, 20)
    k.put('bucket_b', HALL+.80, 0, zb+.35, 0)
    k.put('pd_chair', CELLS-.42, 0, zb+.42, -30, tint=rgb(70, 84, 96))
    k.drum(HALL+.55, zb+.35, .30, 0, .6)
    k.drum(CELLS-.42, zb+.42, .26, 0, .8)
    with k.at(HALL+.07, 0, -11.2, turn=90):
        k.box(-.03, 1.70, 0, .03, 1.76, .02, WALNUTD, 'b')
        k.put('pd_keys', 0, 1.72, .02)


def detectives(k, da, db, dh, ea, eb, eh, r):
    """Two desks, one lamp, a hat. The blinds are down on the side where the thinking is done."""
    s = k.site
    pane(k, da, db, dh[1], WALNUTD, cols=2)
    for z in (LINE, eb[1]):                                  # posts where the glass box has corners
        k.box(LEFT-.065, 0, z-.065, LEFT+.065, LOW, z+.065, WALNUTD, 'ud', bevel=.010)
    pane(k, ea, eb, eh[0], WALNUTD, cols=3)
    # its door, which stands open for anybody who would like to confess
    k.boxes([(x-.03, 0, LINE-.06, x+.03, 2.10, LINE+.06) for x in (-s.w/2+.19, -s.w/2+1.03)]+[(-s.w/2+.16, 2.06, LINE-.06, -s.w/2+1.06, 2.12, LINE+.06)], WALNUTD)
    open_leaf(k, -s.w/2+.22, LINE-.05, 83, .80, WALNUT, WALNUTD, glass=(1.10, 1.92), word='pd_door0', knob=BRASS)
    # slats, half down, one of them bent by a finger
    with k.at(LEFT-.06, 0, (ea[1]+eb[1])/2, turn=90):
        for i in range(15):
            y = 2.30-i*.045
            k.quads([[(-1.55, y-.012, -.012), (1.55, y-.012, -.012), (1.55, y+.012, .012), (-1.55, y+.012, .012)]], (G, rgb(214, 208, 188)), two=True)
        for x in (-1.2, 0, 1.2):
            k.tube([(x, 2.34, 0), (x, 1.62, 0)], .002, STEEL, 4)
    x, z = -7.45, -7.75
    desk(k, x, z, 1.35, .72, 0)
    k.put('typewriter_b', x-.30, .745, z+.02, 180)
    k.put('d_lamp_green', x+.46, .745, z+.14, 200)
    k.lamp(x+.44, 1.06, z+.10, times(WARM, .62), .05, (0, -1, 0), -.2, .5)
    k.put('telephone', x+.10, .745, z+.18, 170, tint=rgb(196, 190, 170))
    k.put('d_letters', x+.38, .745, z-.16, 30)
    k.put('ashtray', x-.02, .745, z-.12, 0, tint=rgb(120, 130, 120))
    k.put('mug', x+.20, .745, z-.08, 100, tint=rgb(230, 226, 210))
    k.put('pd_chair', x, 0, z-.66, 0, tint=rgb(66, 80, 66))
    k.seat('work', x, z-.62, 0, 'ActSit', .02, -1, (x+.62, z-.80), post='detective')
    k.put('pd_drawers', -8.42, 0, -8.95, 90, tint=rgb(96, 110, 96))
    k.solid(-8.75, -9.2, -8.10, -8.70, 0, 1.3)
    with k.at(-s.w/2, 0, -7.6, turn=90):
        frame(k, 'pd_notice0', -.62, 1.72, .42, .588, BLACK, border=.012)
        k.box(-.02, 1.60, 0, .02, 1.70, .03, WALNUTD, 'b')
        frame(k, 'courier', .30, 1.74, .32, .43, BLACK, border=.010)
        k.put('coat', 1.05, 1.86, .02, 0, scale=.92, tint=rgb(150, 126, 92))
        k.box(.93, 1.84, 0, 1.17, 1.90, .05, WALNUTD, 'b', bevel=.006)
    tubes(k, -7.2, LOW, -7.6, 1, 0, TUBE, .85)


def desk(k, x, z, w, d, turn=0., m=None):
    """A desk with drawers on one side, its user at -z."""
    m = m or WALNUT
    with k.at(x, 0, z, turn=turn):
        k.box(-w/2, .705, -d/2, w/2, .742, d/2, m, '', bevel=.008)
        k.box(-w/2+.05, .708, -d/2+.05, w/2-.05, .7445, d/2-.05, (G, rgb(60, 84, 72)), 'd')
        k.box(w/2-.46, .06, -d/2+.03, w/2-.03, .705, d/2-.03, m, 'u')
        for i in range(3):
            k.box(w/2-.44, .10+i*.20, -d/2+.012, w/2-.05, .28+i*.20, -d/2+.03, WALNUTD, 'f', bevel=.006)
        k.box(-w/2+.03, 0, -d/2+.04, -w/2+.07, .705, d/2-.03, m, 'u')
        k.box(-w/2+.05, .30, d/2-.06, w/2-.4, .705, d/2-.03, m)
        k.box(w/2-.46, 0, -d/2+.06, w/2-.03, .06, d/2-.06, BLACK, 'u')
        k.solid(-w/2, -d/2, w/2, d/2, 0, .75)


def counter(k, r):
    """Walnut on black, three lines of steel, bowed in the middle as the prow of a ship that enforces parking."""
    xa, xb = LEFT+.045, 2.42
    c, half, out = -1.35, 2.5, .62

    def z_of(x):
        t = (x-c)/half
        return LINE-.02+(out*(math.cos(t*math.pi)+1)/2 if abs(t) < 1 else 0.)
    xs = sorted({xa, c-half, c+half, xb, *np.linspace(c-half, c+half, 15)})
    pts = [(x, z_of(x)) for x in xs]
    high, deep = 1.09, .66
    for (x0, z0), (x1, z1) in zip(pts[:-1], pts[1:]):
        l, turn = math.hypot(x1-x0, z1-z0), math.degrees(math.atan2(-(z1-z0), x1-x0))
        with k.at((x0+x1)/2, 0, (z0+z1)/2, turn=turn):
            k.rect(-l/2, .16, l/2, high-.05, 0, WALNUT)
            k.box(-l/2-.004, 0, -.08, l/2+.004, .16, -.03, BLACK, 'bdlr')
            for y in (.34, .40, .46):
                k.box(-l/2-.003, y, -.01, l/2+.003, y+.022, .010, STEEL, 'blr')
            k.box(-l/2-.004, high-.10, -.01, l/2+.004, high-.05, .018, WALNUTD, 'blr')
    top = [(x, z+.06) for x, z in pts]
    back = [(xb, LINE-deep), (xa, LINE-deep)]
    ring = top+back
    k.slab(ring[::1] if poly_area(ring) > 0 else ring[::-1], high, WALNUT)
    g = np.array([[(x, y, z) for x, z in ring+ring[:1]] for y in (high-.05, high)])
    k.sheet(g, BLACK, two=True, smooth=False)
    k.slab(ring[::1] if poly_area(ring) > 0 else ring[::-1], high-.05, WALNUTD, up=False)
    inner = [(x, z-.01) for x, z in pts]
    ink = inner+[(xb-.05, LINE-deep+.08), (xa+.05, LINE-deep+.08)]
    k.slab(ink if poly_area(ink) > 0 else ink[::-1], high+.0028, (G, rgb(44, 58, 52), SHINY))                    # lino let into the top
    k.box(xa, 0, LINE-deep+.03, xb, .98, LINE-deep+.05, WALNUTD, 'df')
    k.boxes([(xa+.03, y, LINE-deep+.05, xb-.03, y+.02, LINE-.10) for y in (.14, .56)], WALNUTD)
    for i in range(12):                                     # what is under it, on his side
        x = xa+.35+i*.62
        if x < xb-.3:
            k.put('books%d' % (i % 4), x-.28, .16 if i % 2 else .58, LINE-deep+.16, 180)
    n = 6
    for i in range(n):                                      # for whoever runs into it
        a, b = xa+(xb-xa)*i/n, xa+(xb-xa)*(i+1)/n
        k.solid(a, LINE-deep, b, max(z_of(a), z_of(b), z_of((a+b)/2))+.05, 0, high)
    # ---- the flap is up, and has been since the constables learnt to run
    k.box(HALL-.125, high, LINE-deep+.02, HALL-.08, high+.94, LINE+.02, WALNUT, '', bevel=.010)
    k.boxes([(HALL-.13, high-.02, LINE-.50, HALL-.07, high+.02, LINE-.42), (HALL-.13, high-.02, LINE-.12, HALL-.07, high+.02, LINE-.04)], BRASS)
    k.box(HALL-.16, 0, LINE-.10, HALL-.07, 1.0, LINE-.02, WALNUTD, 'd', bevel=.010)
    k.box(HALL-.115, 0, LINE-.09, HALL+.004, LOW, LINE+.080, WALNUTD, 'd', bevel=.010)
    k.box(xb-.024, 0, LINE-deep-.004, xb+.03, high-.05, LINE-.026, WALNUTD, 'd', bevel=.008)
    with k.at(HALL-.13, 0, LINE-.12, turn=96):                # the little door under it, open
        k.box(0, .10, -.018, .76, .98, .018, WALNUTD, '', bevel=.008)
        k.solid(0, -.03, .76, .03, 0, 1.)
    # ---- on it
    y = high+.0032
    k.put('pd_deskbell', c+.62, y, z_of(c+.62)-.13)
    with k.at(c+.95, y, z_of(c+.95)-.12, turn=-8, tilt=-18):
        k.box(-.105, 0, -.004, .105, .105, 0, WALNUTD, 'd')
        k.picture('pd_ring', -.10, .005, .10, .105, .0008)
    k.box(c-.33, y, LINE-.32, c+.33, y+.045, LINE+.12, WALNUTD, 'd', bevel=.006)
    with k.at(c, y+.047, LINE-.10, turn=180):
        k.lying('pd_book', -.31, -.205, .31, .205, .0008)
        k.boxes([(-.312, -.004, -.21, .312, 0, .21)], ('stucco', rgb(236, 228, 206)), 'd')
        k.tube([(.10, .006, .05), (.24, .006, .13)], .005, BLACK, 6)
    k.put('telephone', c-1.0, y, LINE-.30, 200, tint=rgb(34, 34, 36))
    k.put('charity', c+1.75, y, z_of(c+1.75)-.16, -12)
    k.put('d_terminal', c-2.2, y, LINE-.34, 176)
    k.put('mug', c-.62, y, LINE-.38, 60, tint=rgb(38, 62, 120))
    k.put('d_tray', c+1.32, y, LINE-.40, 0)
    k.put('d_stamp', c+.50, y, LINE-.42, 15)
    k.put('d_plant', LEFT+.36, y, LINE-.14, 0, scale=.62)
    for x in (c-1.62, c+1.95):                          # lamps of steel along it
        k.tube([(x, y, LINE-.52), (x, y+.40, LINE-.52), (x, y+.47, LINE-.44), (x, y+.47, LINE-.26)], .009, STEEL, 7)
        k.box(x-.17, y+.445, LINE-.32, x+.17, y+.475, LINE-.20, (G, rgb(34, 62, 52), SHINY), '', bevel=.012)
        k.box(x-.15, y+.440, LINE-.305, x+.15, y+.446, LINE-.215, ('stucco', rgb(255, 232, 190), LIT), 'u', ao=.4)
        k.lamp(x, y+.40, LINE-.26, times(WARM, .55), .08, (0, -1, 0), -.1, .5)
    # ---- who is behind it, who before it
    k.seat('serve', c, LINE-1.12, 0, 'ActTalk', 0, -1, post='sergeant')
    k.seat('serve', c+2.55, LINE-1.10, 8, 'ActWork', 0, -1, post='constable')
    k.seat('queue', c-1.35, LINE+1.18, 176, 'ActWait', 0, -1)
    k.seat('queue', c-2.45, LINE+.86, 170, 'ActWait', 0, -1)
    k.mark('pd_counter', c+.25, 0, LINE+1.42, 180)
    k.mark('pd_bell', c+.62, y, z_of(c+.62)-.13, 0)
    k.mark('pd_tray', c+.18, y, z_of(c+.18)-.24, 0)
    k.use('pd_kell', c, 1.1, LINE-1.12, 11.9)
    k.use('pd_hand', c+.05, 1.0, LINE+.62, 1.25)
    k.use('pd_bellpush', c+.95, 1.0, LINE+.52, .95)
    # ---- the beam over it: the hall is higher than the office
    k.quads([[(-s_w(k)/2, LOW, LINE), (HALL, LOW, LINE), (HALL, HIGH, LINE), (-s_w(k)/2, HIGH, LINE)]], ('stucco', rgb(232, 224, 200)))
    k.box(LEFT, LOW-.10, LINE-.10, HALL, LOW+.02, LINE+.03, WALNUTD, 'u', bevel=.012)
    k.box(c-1.25, LOW+.16, LINE, c+1.25, LOW+.54, LINE+.05, WALNUTD, 'b', bevel=.012)
    with k.at(0, 0, LINE+.0512):
        k.picture('pd_enq', c-1.20, LOW+.183, c+1.20, LOW+.517, 0)
    k.put('pd_clock', c+2.35, LOW+.38, LINE+.002, 0, tint=rgb(40, 44, 48))
    k.mark('pd_clock', c+2.35, LOW+.38, LINE+.050, 0)


def s_w(k):
    return k.site.w


def poly_area(p):
    """Of (x, z), positive when k.slab wants it so."""
    return sum(a[0]*b[1]-b[0]*a[1] for a, b in zip(p, p[1:]+p[:1]))*-1


def office(k, r, zb):
    """Behind the counter: paper, tea, a map, a voice from car 2."""
    s = k.site
    m = (LEFT+HALL)/2
    with k.at(0, 0, zb):                                    # the back wall
        x = -1.55
        k.box(x-1.42, .98, 0, x+1.42, 3.0-.02, .025, WALNUTD, 'b', bevel=.006)
        k.box(x-1.36, 1.04, .02, x+1.36, 2.94, .028, ('cloth', rgb(150, 120, 84)), 'b')
        k.picture('pd_map', x-1.14, 1.08, x+1.14, 2.904, .030)
        for i, (u, v) in enumerate(((1.23, 2.5), (1.25, 2.2), (-1.25, 1.5))):
            with k.at(x+u, v, .031, roll=(-6, 4, -3)[i]):
                k.rect(-.07, -.05, .07, .05, 0, (G, (rgb(246, 236, 150), rgb(240, 240, 232), rgb(200, 222, 236))[i]))
        frame(k, 'pd_oncard', 1.62, 1.86, 1.10, .82, STEEL, border=.02)
        k.box(1.08, 1.40, 0, 2.16, 1.42, .07, STEEL, 'b')
        plain_door(k, 2.92, BLUE, .80, 2.04, word='pd_door1', knob=STEEL, frame_m=BLUED)
        for i in range(4):                                  # filing cabinets
            k.put('pd_drawers', -4.95+.0+i*.48, 0, .33, 0, tint=(rgb(96, 110, 96), rgb(96, 110, 96), rgb(150, 146, 128), rgb(84, 92, 104))[i])
        k.solid(-5.2, 0, -3.27, .64, 0, 1.32)
        k.put('d_plant', -3.55, 1.32, .30, 40, scale=.9)
        k.put('pd_helmet', -4.92, 1.325, .30, 0)
        k.put('pd_helmet', -4.46, 1.325, .32, -20)
        k.put('radio', -4.0, 1.325, .30, 4) if 'radio' in _things() else None
    # ---- shelves of box files on the left, over the kettle
    with k.at(-s.w/2, 0, (-9.35+zb)/2, turn=90):
        l = -9.35-zb
        k.box(-l/2+.05, .02, 0, l/2-.1, .86, .52, (G, rgb(196, 190, 168)), 'bd', bevel=.006)
        k.box(-l/2+.03, .86, 0, l/2-.08, .90, .56, BLACK, 'b', bevel=.008)
        n = 5
        for i in range(n):
            a, b = -l/2+.05+(l-.15)*i/n, -l/2+.05+(l-.15)*(i+1)/n
            k.box(a+.01, .06, .52, b-.01, .82, .535, (G, rgb(206, 200, 178)), 'b', bevel=.005)
            k.box(b-.09, .60, .535, b-.07, .74, .55, STEEL, 'b')
        k.solid(-l/2, 0, l/2, .56, 0, .9)
        for y in (1.45, 1.90):
            k.box(-l/2+.05, y-.03, 0, l/2-.1, y, .32, WALNUTD, 'b', bevel=.004)
        for i in range(3):
            a = -l/2+.12+i*.98
            for y in (1.455, 1.905):
                if a+.9 < l/2-.1:
                    file_boxes(k, a, y, .92, r)
        k.put('tea_pot', -.95, .90, .30, 40)
        for i in range(6):
            k.put('mug', -.62+.12*(i % 3), .90, .20+.13*(i//3), 60*i, tint=[rgb(38, 62, 120), rgb(230, 226, 210), rgb(170, 50, 44), rgb(236, 190, 60), rgb(90, 130, 100), rgb(230, 226, 210)][i])
        k.box(.0, .90, .10, .22, 1.06, .34, STEEL, bevel=.02)                                      # a kettle that has seen shifts
        k.tube([(.04, 1.06, .22), (.06, 1.14, .22), (.16, 1.14, .22), (.18, 1.06, .22)], .010, BLACK, 7)
        k.put('d_tin', .52, .90, .24, 10)
        k.put('sugar', .75, .90, .26, 0)
    # ---- a safe nobody has the number of, and on the chair beside it a policeman's cat
    x = -s.w/2+.62
    k.box(x-.40, 0, zb+.02, x+.40, 1.12, zb+.66, (G, rgb(40, 66, 56), SHINY), 'bd', bevel=.018)
    k.box(x-.33, .08, zb+.66, x+.33, 1.04, zb+.685, (G, rgb(46, 76, 64), SHINY), 'b', bevel=.010)
    with k.at(x+.05, .68, zb+.685, tilt=90):
        k.lathe([(.07, 0), (.07, .02), (.05, .03), (0, .031)], 22, BRASS, cap=False)
    k.tube([(x-.20, .56, zb+.72), (x-.20, .72, zb+.72)], .014, BRASS, 8)
    k.solid(x-.42, zb, x+.42, zb+.70, 0, 1.12)
    k.put('d_armchair', x+1.05, 0, zb+.52, 12)
    k.solid(x+.68, zb+.10, x+1.42, zb+.92, 0, .8)
    k.put('cat_b', x+1.06, .455, zb+.56, 40)
    # ---- two desks face to face
    x, z = -2.6, -9.35
    for i, (dz, t) in enumerate(((-.36, 0), (.36, 180))):
        desk(k, x, z+dz, 1.5, .70, t)
        with k.at(x, .745, z+dz, turn=t):
            k.put('typewriter_b' if i == 0 else 'd_terminal', -.30, 0, -.02, 180)
            k.put('telephone', .18, 0, .16, 190, tint=(rgb(34, 34, 36), rgb(170, 50, 44))[i])
            k.put('d_letters', .46, 0, -.06, 20+30*i)
            k.put('mug', .30, 0, -.16, 40, tint=(rgb(90, 130, 100), rgb(236, 190, 60))[i])
            k.put('d_tray', .52, 0, .18, 0)
        cz = z+dz+(-.68 if i == 0 else .68)
        k.put('pd_chair', x, 0, cz, t, tint=(rgb(66, 80, 66), rgb(120, 60, 44))[i])
        k.seat('work', x, cz+(.04 if i == 0 else -.04), t, 'ActSit' if i else 'ActSitRead', .02, -1, (x-.9, cz), post='constable' if i == 0 else 'clerk')
    # ---- night work: a thousand pieces, two of them reported missing
    x, z = 1.15, -9.75
    k.box(x-.62, .70, z-.42, x+.62, .735, z+.42, WALNUTD, '', bevel=.008)
    k.boxes([(x+e*.55-.03, 0, z+f*.35-.03, x+e*.55+.03, .70, z+f*.35+.03) for e in (-1, 1) for f in (-1, 1)], WALNUTD, 'ud')
    k.lying('pd_jigsaw', x-.50, z-.33, x+.34, z+.31, .7362)
    for i in range(26):                                      # sky, all of it
        with k.at(x+r.uniform(.36, .58), .7355, z+r.uniform(-.36, .36), turn=r.uniform(0, 360)):
            k.box(-.013, 0, -.010, .013, .003, .010, (G, rgb(*r.choice([(150, 186, 206), (170, 200, 214), (134, 172, 196), (196, 176, 140)]))), 'd')
    k.put('mug', x+.44, .736, z-.30, 20, tint=rgb(38, 62, 120))
    k.solid(x-.62, z-.42, x+.62, z+.42, 0, .74)
    for e, c in ((-1, rgb(120, 60, 44)), (1, rgb(66, 80, 66))):
        k.put('pd_chair', x-.1, 0, z+e*.72, 0 if e < 0 else 180, tint=c)
        k.drum(x-.1, z+e*.72, .24, 0, .8)
    k.seat('work', x-.1, z-.70, 0, 'ActSit', .02, -1, (x-.75, z-.75), post='constable')
    # ---- the radio: against the corridor's wall, under the key cupboard
    with k.at(HALL-.07, 0, -11.15, turn=-90):
        k.box(-.85, 0, 0, .85, .72, .62, (G, rgb(92, 100, 98)), 'bd', bevel=.008)
        k.box(-.88, .72, 0, .88, .755, .70, BLACK, 'b', bevel=.010)
        with k.at(0, .755, .10, tilt=-14):
            k.box(-.72, 0, 0, .72, .56, .10, (G, rgb(92, 100, 98)), 'd', bevel=.012)
            k.picture('pd_radio', -.66, .03, .66, .53, .1012)
            for i in (0, 3, 4):
                k.box(-.04+(i % 3)*.234, .432-(i//3)*.144, .101, -.005+(i % 3)*.234, .467-(i//3)*.144, .106, (G, rgb(70, 220, 90), ALWAYS), 'b', ao=.12)
        k.tube([(.52, .755, .52), (.52, .80, .52), (.44, .98, .50), (.30, 1.02, .50)], .007, STEEL, 7)
        k.tube([(.31, 1.02, .50), (.25, 1.03, .50)], .022, BLACK, 9)
        k.put('d_letters', -.45, .756, .48, 10)
        k.put('mug', .70, .756, .30, 0, tint=rgb(170, 50, 44))
        k.solid(-.88, 0, .88, .70, 0, 1.2)
        k.put('pd_chair', 0, 0, 1.12, 180, tint=rgb(70, 84, 96))
        k.seat('work', 0, 1.06, 180, 'ActSit', .02, -1, (.75, 1.35), post='constable')
        k.mark('pd_radio', 0, 1.1, .30, 0)
    with k.at(HALL-.07, 0, -7.35, turn=-90):
        k.box(-.38, 1.30, 0, .38, 2.24, .10, WALNUTD, 'b', bevel=.008)
        k.picture('pd_keyboard', -.34, 1.34, .34, 2.20, .1008)
        with k.at(-.38, 0, .10, turn=-112):                   # its door stands open: it has to
            k.box(0, 1.30, -.02, .76, 2.24, 0, WALNUT, '', bevel=.006)
    # ---- coats, one belt, the good torch
    for i, (x, t) in enumerate(((.55, rgb(28, 32, 48)), (.95, rgb(28, 32, 48)), (1.35, rgb(170, 180, 60)))):
        with k.at(-s.w/2+x+1.0, 0, -9.42, turn=180):
            k.box(-.05, 1.80, 0, .05, 1.86, .04, WALNUTD, 'b')
            k.put('coat', 0, 1.82, .02, 0, scale=.94, tint=t)
    tubes(k, m-.6, LOW, -8.0, 2, 0, TUBE, .95, gap=2.4)
    tubes(k, m-.6, LOW, -11.2, 2, 0, TUBE, .95, gap=2.6)


def _things():
    import room_things
    return room_things.THINGS


def file_boxes(k, x, y, long, r):
    """Box files with a finger hole, some of them leaning on the others."""
    c = [rgb(92, 100, 96), rgb(130, 116, 86), rgb(70, 84, 108), rgb(112, 60, 52), rgb(54, 58, 60)]
    u = x
    while u < x+long-.06:
        w = r.uniform(.055, .085)
        with k.at(u, y, 0, roll=-7 if r.random() < .08 else 0):
            k.box(0, 0, .02, w-.004, r.uniform(.30, .33), .27, (G, r.choice(c)), 'bd')
            k.box(w*.18, .17, .27, w*.78, .26, .2706, (G, rgb(238, 230, 206)), 'b')
            k.box(w*.34, .05, .27, w*.62, .075, .2706, BLACK, 'b')
        u += w


def hall_things(k, r):
    s = k.site
    # ---- the bench that has heard everything, along the left wall; another under the windows
    with k.at(-s.w/2, 0, (-WALL+LINE)/2, turn=90):
        bench(k, -1.75, 1.75, WALNUT, ('cloth', rgb(70, 88, 76), SHINY), deep=.46, high=.47, back=.98, role='bench', gap=.72, act='ActSit')
        # the board of ordinary life
        k.box(-2.42, 1.58, 0, -.42, 2.86, .03, WALNUTD, 'b', bevel=.008)
        k.box(-2.36, 1.64, .02, -.48, 2.80, .032, ('cloth', rgb(120, 60, 50)), 'b')
        for i, (u, v, w, h, a) in enumerate(((-2.12, 2.42, .42, .588, 2), (-1.62, 2.38, .42, .588, -2), (-1.10, 2.44, .42, .588, 1), (-.74, 1.98, .36, .504, -3), (-1.98, 1.84, .50, .35, -1), (-1.36, 1.86, .50, .35, 2))):
            with k.at(u, v, .034+.001*i, roll=a):
                k.picture(f'pd_notice{i}', -w/2, -h/2, w/2, h/2, 0)
                k.box(-.008, h/2-.024, 0, .008, h/2-.008, .007, (G, (rgb(200, 40, 40), rgb(40, 90, 170), rgb(240, 200, 60))[i % 3], SHINY), 'b', bevel=.003)
        # the wanted
        k.box(-.18, 1.58, 0, 2.46, 2.86, .03, WALNUTD, 'b', bevel=.008)
        k.box(-.12, 1.64, .02, 2.40, 2.80, .032, ('cloth', rgb(44, 58, 100)), 'b')
        k.picture('pd_wanthead', .60, 2.655, 1.68, 2.773, .034)
        for i in range(6):
            u, v, a = .115+.41*i, 2.12+(.04 if i % 2 else -.04), (-1.5, 1, 2, -1, 1.5, -2)[i]
            with k.at(u, v, .034+.0008*i, roll=a):
                k.picture(f'pd_want{i}', -.196, -.272, .196, .272, 0)
                for e in (-1, 1):
                    k.box(e*.17-.007, .245, 0, e*.17+.007, .259, .007, (G, rgb(200, 40, 40), SHINY), 'b', bevel=.003)
            k.mark(f'pd_want{i}', u, v, .036, 0)
        for x in (-1.42, 1.14):                              # a brass lamp over each
            k.tube([(x, 2.90, 0), (x, 3.0, .12), (x, 2.98, .24)], .010, BRASS, 7)
            k.box(x-.30, 2.94, .18, x+.30, 2.99, .28, BRASS, '', bevel=.015)
            k.box(x-.28, 2.934, .19, x+.28, 2.941, .27, ('stucco', rgb(255, 232, 190), LIT), 'u', ao=.4)
            k.lamp(x, 2.90, .26, times(WARM, .80), .12, (0, -1, -.35), .0, .6)
        k.use('pd_board', 1.14, 1.5, .80, 1.25)
    with k.at(0, 0, -WALL, turn=180):
        bench(k, 2.95, 7.4, WALNUT, ('cloth', rgb(70, 88, 76), SHINY), deep=.44, high=.47, back=.90, role='bench', gap=.86, act='ActSitTalk', ends=True)
        radiator(k, -2.75, -.65, .14, .78, (G, rgb(214, 210, 190)))
    # ---- what stands about
    k.box(DOOR-.62, 0, -1.55, DOOR+.62, .012, -.55, ('carpet', rgb(132, 96, 60)), 'd', bevel=.004)
    k.lying('pd_mat', DOOR-.616, -1.546, DOOR+.616, -.554, .0125)
    k.put('bin', 2.95, 0, -.85, 0, tint=rgb(70, 84, 96)) if 'bin' in _things() else None
    # ---- the passage: how tall one is, a telephone, a chair, the store's door
    with k.at((HALL+s.w/2)/2, 0, LINE+.07):
        u = 1.56-(s.w/2-HALL)/2+.34
        k.picture('pd_height', u-.15, 1.38, u+.15, 2.72, .004)
        u = 1.02
        k.box(u-.17, 1.02, 0, u+.17, 1.66, .13, (G, rgb(40, 62, 104), SHINY), 'b', bevel=.014)
        k.picture('pd_phone', u-.15, 1.05, u+.15, 1.575, .131)
        k.tube([(u-.21, 1.52, .06), (u-.23, 1.40, .08), (u-.21, 1.26, .06)], .022, BLACK, 9)
        k.tube([(u-.21, 1.26, .06), (u-.20, 1.05, .10), (u-.08, .95, .12), (u-.05, 1.04, .10)], .006, STEEL, 6)
        k.put('pd_chair', u+.75, 0, .30, 0, tint=rgb(120, 60, 44))
        k.drum(u+.75, .30, .26, 0, .8)
        k.seat('bench', u+.75, .34, 0, 'ActSit', .02, 71, (u+.75, .80))
        k.seat('stand', u-.02, .62, 180, 'ActPhone', 0, -1)
    with k.at((HALL+s.w/2)/2, 0, STORE-.07, turn=180):
        frame(k, 'photo_ship1', -1.45, 1.86, .62, .434, WALNUTD, border=.028)
    k.lamp(HALL+2.8, LOW+.02, (STORE+LINE)/2, times(WARM, .9), .10)
    with k.at(HALL+2.8, LOW+.10, (STORE+LINE)/2, tilt=90):
        k.put('pd_cage', 0, 0, 0)
    # ---- Neville's cone; nobody has had the heart
    k.put('pd_cone', 2.85, 0, -3.95, 12)
    k.drum(2.85, -3.95, .18, 0, .6)
    # ---- in the middle: a seat for eight who would rather not look at each other, and what the station has won
    x, z = -4.55, -3.15
    k.lathe([(.93, .10), (.93, .40), (.90, .42)], 40, WALNUT, (x, 0, z), cap=False)
    k.lathe([(.88, 0), (.88, .10)], 40, BLACK, (x, 0, z), cap=False)
    for y in (.20, .26, .32):
        k.lathe([(.931, y), (.938, y+.004), (.938, y+.016), (.931, y+.020)], 40, STEEL, (x, 0, z), cap=False)
    k.lathe([(.94, .40), (.955, .43), (.935, .475), (.44, .480)], 40, ('cloth', rgb(70, 88, 76), SHINY), (x, 0, z), cap=False)
    k.lathe([(.47, .478), (.44, .56), (.40, .94), (.42, .97)], 32, ('cloth', rgb(70, 88, 76), SHINY), (x, 0, z), cap=False)
    k.lathe([(.44, .965), (.455, .975), (.455, 1.005), (.44, 1.015), (0, 1.016)], 32, WALNUTD, (x, 0, z), cap=False)
    for i in range(8):
        t = math.tau*(i+.5)/8
        k.bars([(x+.48*math.cos(t), .482, z+.48*math.sin(t))], [(x+.93*math.cos(t), .478, z+.93*math.sin(t))], .012, WALNUTD, .006)
        k.bars([(x+.475*math.cos(t), .49, z+.475*math.sin(t))], [(x+.408*math.cos(t), .96, z+.408*math.sin(t))], .012, WALNUTD, .008)
    k.lathe([(.20, 1.016), (.21, 1.03), (.19, 1.14), (.20, 1.15), (0, 1.151)], 24, BLACK, (x, 0, z), cap=False)
    k.put('pd_cup', x, 1.151, z, 24)
    for t in (30, 150, 270):
        with k.at(x, 1.045, z, turn=t):
            k.picture('pd_cupplate', -.085, 0, .085, .075, .2095)
    k.drum(x, z, .90, 0, .5)
    k.drum(x, z, .44, 0, 1.6)
    for i in range(8):
        if i in (1, 4):
            continue                                         # there is always one with a wet coat on it
        t = 360*i/8
        u, v = math.sin(math.radians(t)), math.cos(math.radians(t))
        k.seat('bench', x+.70*u, z+.70*v, t, ('ActSit', 'ActSitTalk', 'ActSitRead', 'ActSit')[i % 4], .035, 60+i//2, (x+1.24*u, z+1.24*v))
    k.put('folded', x+.70*math.sin(math.radians(45)), .482, z+.70*math.cos(math.radians(45)), 50, tint=rgb(60, 66, 80), scale=.9)
    for i, (x, z, t, a) in enumerate(((.75, -3.3, 200, 'ActStand'), (1.7, -1.7, 240, 'ActWait'))):
        k.seat('stand', x, z, t, a, 0, 80+i)
    k.use('pd_drop', -6.1, .5, -1.30, 1.05)                   # something lies by the bench in the window; see city_rooms_care.cpp
    k.mark('pd_floor', -6.1, .002, -.98, 20)
    k.uses.append(('pd_leaving', (DOOR, 1., -.6), -400.))      # not a use: it goes on by itself


SHELF = [  # what stands on the shelf where the game looks: (model, x along the wall, shelf, turn, scale, tint, words)
    ('pd_teeth', -1.38, 1, 10, 1., None), ('pd_gnome', -1.02, 1, 14, .74, None), ('', -.62, 1, 0, 1., None), ('pd_swan', -.16, 1, 30, .92, rgb(150, 60, 90)), ('pd_leg', .28, 1, 0, .62, None),
    ('pd_fiddle', .92, 1, 4, .92, None), ('pd_case', -1.12, 0, 6, .86, rgb(120, 78, 52)), ('pd_tuba', -.36, 0, -16, .60, None), ('d_cage', .42, 0, 8, .82, None), ('pd_case', 1.05, 0, -4, .92, rgb(52, 74, 104))]


def lost(k, r):
    """The store: three walls of shelves and everything a town of nine thousand puts down for a moment."""
    s = k.site
    wood = ('oak', rgb(176, 138, 98))
    zc = (-WALL+STORE)/2
    # ---- the wall opposite the hatch: the good shelf. x along it, z to the hatch
    with k.at(s.w/2-1.75, 0, zc, turn=-90):
        for y in (.42, 1.12, 1.62, 2.12):
            k.box(-1.72, y-.03, 0, 1.72, y, .44, wood, 'b', bevel=.005)
        k.boxes([(x-.02, 0, .0, x+.02, 2.5, .42) for x in (-1.72, 0., 1.72)], wood, 'd')
        k.rect(-1.72, 0, 1.72, 2.5, .004, ('boards', rgb(190, 168, 132)))
        ys = {0: .42, 1: 1.12, 2: 1.62, 3: 2.12}
        for i, (n, x, row, t, q, c) in enumerate(SHELF):
            if n:                                            # the third is the game's: they go when she has signed for them
                k.put(n, x, ys[row]+.001, .24, t, scale=q, tint=c)
                k.put(f'pd_tag{i}', x+.07, ys[row]-.002, .445, 6*(-1)**i)
            else:
                k.put(f'pd_tag{i}', x+.05, ys[row]-.002, .445, -8)
            k.mark(f'pd_lost{i}', x, ys[row]+.12, .24, 0)
        for i in range(3):                                   # and above, what is out of reach
            k.put(('helmet', 'pd_case', 'holdall')[i], (-1.25, -.25, 1.05)[i], 1.621, .22, (20, 80, 4)[i], scale=(1., .74, .72)[i], tint=(rgb(170, 40, 36), rgb(150, 120, 60), rgb(46, 60, 50))[i])
        for i in range(5):
            k.put('pd_case' if i % 2 else 'folded', -1.35+.66*i, 2.121, .22, (90, 4, 80, -4, 90)[i], scale=(1., .72, 1., .78, 1.)[i], tint=(rgb(80, 60, 48), rgb(60, 80, 70), rgb(130, 50, 44), rgb(100, 100, 106), rgb(200, 190, 170))[i])
        k.mark('pd_fresh', 1.42, 1.121, .24, 0)               # room for one more: hers
        k.solid(-1.74, 0, 1.74, .46, 0, 2.5)
    k.lamp(s.w/2-2.45, 2.62, zc, times(WARM, 1.5), .06)
    k.put('bulb', s.w/2-2.45, LOW+.10, zc)
    # the back of that shelf, and a wall of umbrellas behind it for the window
    with k.at(s.w/2-1.75, 0, zc, turn=90):
        k.rect(-1.72, .0, 1.72, 2.5, .004, ('boards', rgb(150, 128, 96)))
    # ---- before the windows: what looks out at the street, hoping
    with k.at((HALL+s.w/2)/2, 0, -WALL, turn=180):
        k.box(-2.45, .92, 0, 2.45, .96, .34, wood, 'b', bevel=.005)
        for i, (n, x, t, q, c) in enumerate((('pd_gnome', 1.75, 180, 1., None), ('d_bust', 1.25, 170, .8, None), ('pd_swan', .72, 200, 1., rgb(60, 90, 140)), ('umbrella', .30, 0, .8, rgb(170, 40, 40)), ('toby', -.62, 180, 1.2, None),
                                             ('pd_case', -1.15, 178, .7, rgb(140, 60, 50)), ('d_mantelclock', -1.75, 184, .9, None))):
            if n in _things() and n != 'umbrella':
                k.put(n, x, .961, .18, t, scale=q, tint=c)
    k.put('pd_bike', 4.52, 0, STORE+.34, 0, scale=.88)
    k.solid(3.72, STORE+.08, 5.34, STORE+.60, 0, 1.0)
    # ---- umbrellas, a cue, a fishing rod, walking sticks: one barrel
    x, z = HALL+.36, -WALL-.72
    k.lathe([(.20, 0), (.235, .20), (.235, .40), (.20, .56), (.18, .56)], 18, ('oak', rgb(150, 104, 70)), (x, 0, z), cap=False)
    k.lathe([(0, .30), (.17, .30), (.18, .56)], 18, ('oak', rgb(70, 48, 34)), (x, 0, z), cap=False)
    for y in (.10, .44):
        k.lathe([(.228, y), (.238, y+.004), (.240, y+.03), (.232, y+.035)], 18, ('metal', rgb(110, 104, 96)), (x, 0, z), cap=False)
    for i in range(9):
        a = i*2.4
        k.put('umbrella', x+.10*math.cos(a), .10, z+.10*math.sin(a), 40*i, tilt=7*math.cos(a), roll=7*math.sin(a), tint=[rgb(28, 28, 32), rgb(40, 60, 96), rgb(120, 34, 38), rgb(28, 28, 32), rgb(70, 90, 60), rgb(196, 170, 60), rgb(28, 28, 32), rgb(90, 60, 100), rgb(180, 180, 176)][i])
    k.drum(x, z, .25, 0, 1.)
    with k.at(s.w/2, 0, zc, turn=-90):
        k.put('pd_pike', 0, 2.70, .01)
    k.seat('work', HALL+.70, zc+.05, -90, 'ActWork', 0, -1, post='constable')
    k.mark('pd_shelf', s.w/2-1.75-.24, 1.12, zc, -90)


# ==================================================================================================== casualty
BLUEB, SAND = ('brick_blue', rgb(255, 255, 255)), ('sandstone', rgb(250, 240, 222))
LEAF, LEAFD = (G, rgb(44, 88, 72), SHINY), (G, rgb(30, 62, 52), SHINY)
IVORY, OAKB, OAKC = (G, rgb(240, 234, 214), SHINY), ('oak', rgb(204, 150, 98), SHINY), ('oak', rgb(150, 102, 66), SHINY)
GLAZE, PLASTER, PEACH = ('cs_glaze', .60, 0xFFFFFFFF, True), ('cs_plaster', 2.6), ('cs_peach', 2.8)
VINYL = ('cs_vinyl', 1.3, 0xFFFFFFFF, True)
GREYB, BLUEV, REDB = (G, rgb(120, 136, 146)), ('cloth', rgb(52, 92, 132), SHINY), (G, rgb(186, 36, 36), SHINY)
SOOT, LIGHTB = (G, rgb(40, 44, 48)), (G, rgb(230, 232, 230))
BUFF, TOPB = (G, rgb(206, 190, 164)), (G, rgb(206, 198, 176), SHINY)
WAY = -3.39                                                   # the middle of the door
SCREEN = -7.0                                                 # oak and glass between those who wait and those who are waited for
GATE = (-3.95, -2.35)                                         # the way through it
TALL, FLAT = 4.35, 2.95                                       # the hall of 1897; the ceiling of 1985
BAYS = (-5.2, -2.5, .2, 2.9, 5.6)                             # cubicles, from wall to wall
RAIL = -10.35                                                 # their curtains
CHAIR = rgb(206, 104, 44)
WARD = [(.12, GREYB), (.98, BUFF), (1.10, GREYB), (FLAT, PEACH)]
WAIT = [(.13, LEAFD), (1.33, GLAZE), (1.40, IVORY), (TALL, PLASTER)]


def casualty(k):
    s = k.site
    r = Random(1897)
    zb = -WALL-s.d
    x0, x1 = -s.w/2, s.w/2
    k.marks.update(eye=(0., 1.6, -4.6), name='Kingsmere Infirmary, Casualty', height=TALL, high=True)
    windows = [arch(x, .98, 1.56, 2.72, n=14) for x in (-6.35, -.10, 2.30, 4.70, 7.10)]
    casualty_front(k, windows)
    # ---- floors, ceilings
    with k.papered(*VINYL):
        k.floor(x0, zb, x1, -WALL, 0, None)
    lines_of_paint(k)
    white = ('stucco', rgb(240, 236, 222))
    k.floor(x0, SCREEN, x1, -WALL, TALL, white, up=False)
    with k.papered('cs_ceiling', .62):
        k.floor(x0, zb, x1, SCREEN, FLAT, None, up=False)
    k.tread((0, 0, -WALL+.35), (0, 0, zb), s.w/2)
    hall_shell(k, windows, white)
    with k.at(0, 0, zb):
        walling(k, s.w, WARD)
    for side in ('left', 'right'):
        with k.at(x0 if side == 'left' else x1, 0, (SCREEN+zb)/2, turn=90 if side == 'left' else -90):
            l = SCREEN-zb
            walling(k, l, WARD)
            k.box(-l/2, .96, 0, l/2, 1.12, .035, GREYB, 'b', bevel=.012)      # what trolleys hit
    screen(k)
    reception(k, r)
    seats(k)
    children(k)
    right_wall(k)
    station(k)
    cubicles(k, zb)
    donors(k, zb)
    left_back(k, r, zb)
    # ---- light: old globes for those who wait, panels for those who do not
    for x, z in ((-6.0, -2.7), (-1.0, -2.7), (3.0, -2.7), (6.9, -2.4), (.6, -5.4), (5.4, -5.5), (-5.8, -5.0)):
        k.put('cs_globe', x, TALL, z)
        k.lamp(x, TALL-1.32, z, times(WARM, 1.75 if z > -5 else 1.5), .16)
    for x, z in ((-6.8, -8.7), (-3.1, -8.9), (.5, -8.9), (4.1, -8.9), *(((a+b)/2, -12.0) for a, b in zip(BAYS[:-1], BAYS[1:])), (7.1, -9.0), (7.1, -11.9), (-6.9, -11.9)):
        k.box(x-.60, FLAT-.012, z-.30, x+.60, FLAT, z+.30, (G, rgb(236, 236, 230)), 'u')
        k.box(x-.57, FLAT-.016, z-.27, x+.57, FLAT-.011, z+.27, ('stucco', rgb(244, 252, 250), LIT), 'u', ao=.36)
        k.lamp(x, FLAT-.05, z, times(COOL, 1.75), .28, (0, -1, 0), -.10, .30)
    shut(k, s.left, s.right, [(WAY-.92, WAY+.92)])
    k.mark('keeper_nurse', 0, 0, 0)


def box_(x0, y0, x1, y1):
    from shapely.geometry import box
    return box(x0, y0, x1, y1)


def cross(a, b, c):
    return (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])


def ring_of_stones(k, q, spring, wide, z=0.):
    """Voussoirs along the round part of an opening, every other one a little prouder."""
    c = np.array([q.c[0], q.hi[1]-q.w/2 if q.h > 1.2*q.w else q.lo[1]])
    p = sorted((np.array(v, float) for v in q.p if v[1] > spring-.35), key=lambda v: -math.atan2(v[1]-c[1], v[0]-c[0]))
    for i, (a, b) in enumerate(zip(p[:-1], p[1:])):
        if math.dist(a, b) < .02:
            continue
        o = wide*(1.18 if i % 2 else 1.)
        ua, ub = ((v-c)/np.linalg.norm(v-c)*o for v in (a, b))
        t = [b, a, a+ua, b+ub]
        t = t if cross(t[0], t[1], t[2]) > 0 else t[::-1]
        k.plate(Hole(t), [], z, z+(.055 if i % 2 else .040), SAND, edge=True)
    k.box(q.c[0]-.09, q.hi[1]-.02, z, q.c[0]+.09, q.hi[1]+wide*1.5, z+.10, SAND, 'b', bevel=.016)


def casualty_front(k, windows):
    """Blue brick and sandstone as a mill owner's widow could afford it in 1897, and a red box of light that says it louder."""
    s = k.site
    way, fan = hole(WAY-.98, 0, WAY+.98, 2.42), arch(WAY, 2.52, 1.96, 1.08, n=16)
    y0, y1 = s.foot-s.step-.12, s.head
    bay = [arch(x, y0, 2.70, 3.75, .55, n=10) for x in (-13.75, -10.72)]
    with k.of(group=FRONT):
        k.plate([(s.left, y0), (s.right, y0), (s.right, y1), (s.left, y1)], [way, fan, *windows, *bay], -WALL+.1, 0, BLUEB, reveal=SAND)
        cuts = [(q.lo[0]-.20, q.hi[0]+.20, q.lo[1]-.2, q.hi[1]) for q in (*windows, *bay)]+[(WAY-1.5, WAY+1.5, 0, 3.9)]
        for y, h in ((.86, .12), (2.66, .16), (4.28, .10)):  # bands of stone, let through by whatever opens
            x = s.left
            for a, b in sorted((a, b) for a, b, c, d in cuts if c < y+h and d > y)+[(s.right, s.right)]:
                if a-x > .05:
                    k.box(x, y, 0, a, y+h, .035, SAND, 'b', bevel=.008)
                x = max(x, b)
        x = s.left
        for a, b in sorted((a+.14, b-.14) for a, b, c, d in cuts if c < .3)+[(s.right, s.right)]:
            if a-x > .05:
                k.box(x, y0, 0, a, .40, .06, SAND, 'b', bevel=.014)
            x = max(x, b)
        for q in windows:                                    # stones round the heads, a keystone, a sill
            ring_of_stones(k, q, 2.92, .19)
            k.box(q.lo[0]-.14, q.lo[1]-.12, 0, q.hi[0]+.14, q.lo[1], .11, SAND, 'b', bevel=.014)
        # ---- the doorway: two half columns, an arch, the name over it
        for e in (-1, 1):
            a, b = sorted((WAY+e*1.02, WAY+e*1.46))
            k.box(a, y0, 0, b, 2.36, .16, SAND, 'b', bevel=.014)
            k.box(a-.04, 2.36, 0, b+.04, 2.56, .22, SAND, 'b', bevel=.02)
            k.column(WAY+e*1.24, .19, .28, 2.36, .10, SAND, n=14, square=False)
            k.box(a-.03, y0, 0, b+.03, .28, .32, SAND, 'b', bevel=.016)
        ring_of_stones(k, fan, 2.60, .30, z=.10)
        k.plate(fan.grown(.10), [fan], 0, .10, SAND, reveal=SAND)
        k.box(s.left, y1-.12, 0, s.right, y1, .10, SAND, 'b', bevel=.02)
        k.box(WAY-2.36, 4.44, 0, WAY+2.36, 5.09, .045, SAND, 'b', bevel=.010)
        k.picture('cs_stone', WAY-2.3, 4.477, WAY+2.3, 5.052, .046)
        # ---- the red box, on two brackets
        y, w = 3.80, 1.50
        k.box(WAY-w-.04, y-.03, .30, WAY+w+.04, y+.47, .52, STEEL, '', bevel=.014)
        with k.at(0, 0, .5205):
            k.picture('cs_casualty', WAY-w, y, WAY+w, y+.438, 0, flags=LIT)
        for e in (-1.2, 1.2):
            for v in (.10, .30):
                k.box(WAY+e-.03, y+v, .0, WAY+e+.03, y+v+.06, .32, SOOT)
        k.lamp(WAY, y-.12, .95, (1.5, .16, .12), .3)
        k.lamp(WAY, 3.42, .55, times(WARM, .9), .12, (0, -1, 0), -.2, .4)
        # ---- where the ambulances live
        for q in bay:
            c = q.c[0]
            ring_of_stones(k, q, 3.45, .24)
            top = q.hi[1]-.02
            for e in (-1, 1):
                a, b = sorted((c+e*.012, c+e*1.33))
                k.box(a, y0+.03, -.22, b, 2.62, -.17, LEAF, 'b')
                n = 8
                k.boxes([(a+(b-a)*j/n+.006, y0+.10, -.17, a+(b-a)*(j+1)/n-.006, 1.55, -.158) for j in range(n)], LEAFD, 'b')
                for u in range(3):
                    p, t = a+.10+u*(b-a-.16)/3, a+.04+(u+1)*(b-a-.16)/3
                    k.box(p, 1.80, -.17, t, 2.42, -.162, (G, rgb(52, 60, 62), SHINY), 'b')
                for v in (.35, 1.64, 2.5):
                    k.box(a, v, -.17, b, v+.09, -.145, LEAF, 'b')
                k.box(c+e*.12-.02, .95, -.145, c+e*.12+.02, 1.25, -.12, STEEL, 'b', bevel=.006)
            k.box(c-1.36, 2.62, -.24, c+1.36, top+.02, -.18, LEAF, 'b')
            for u in range(5):
                k.box(c-1.05+u*.46, 2.76, -.18, c-.80+u*.46, 3.08, -.172, (G, rgb(52, 60, 62), SHINY), 'b')
            for e in (-1.42, 1.42):
                k.lathe([(.10, 0), (.12, .02), (.09, .52), (.04, .60), (0, .61)], 12, ('granite', rgb(130, 130, 132)), (c+e, y0+.02, .12), cap=False)
        c = (bay[0].c[0]+bay[1].c[0])/2
        k.box(c-1.04, 4.36, 0, c+1.04, 4.76, .05, SOOT, 'b')
        k.picture('cs_ambulance', c-1.0, 4.388, c+1.0, 4.732, .0512)
        k.tube([(c, 4.12, .02), (c, 4.20, .30), (c, 4.08, .44)], .014, SOOT, 7)
        k.lathe([(.13, 3.94), (.12, 4.0), (.04, 4.08)], 14, LEAF, (c, 0, .44), cap=False)
        k.lathe([(0, 3.955), (.11, 3.955)], 14, ('stucco', rgb(255, 226, 180), LIT), (c, 0, .44), ao=.4, cap=False)
        k.lamp(c, 3.92, .44, times(WARM, 1.3), .08, (0, -1, 0), -.1, .5)
        with k.at(-8.42, 0, 0):                              # the board
            k.box(-.44, .95, .0, .44, 2.27, .06, LIGHTB, 'b', bevel=.008)
            k.picture('cs_board', -.42, .97, .42, 2.23, .0612)
    for q in windows:
        bars = [box_(q.c[0]-.018, 0, q.c[0]+.018, 9), box_(q.lo[0], 1.72, q.hi[0], 1.76), box_(q.lo[0], 2.46, q.hi[0], 2.50)]
        shaped_window(k, q, IVORY, bars, z=-.15, rim=.055, sun=(q.lo[0]+.05, q.lo[1]+.05, q.hi[0]-.05, q.hi[1]-.32))
        k.box(q.lo[0]-.05, q.lo[1]-.05, -WALL-.10, q.hi[0]+.05, q.lo[1]+.004, -.17, IVORY, 'f', bevel=.010)
    shaped_window(k, fan, LEAF, [box_(WAY-.02, 0, WAY+.02, 9)], z=-.14, rim=.06, sun=(WAY-.8, 2.6, WAY+.8, 3.3))
    door_frame(k, way, LEAF, z=-.12, wide=.05)
    doorstep(k, way, ('granite', rgb(150, 150, 152)))
    for name, q, left in (('street', hole(way.lo[0], 0, WAY+.05, way.hi[1]), True), ('street2', hole(WAY-.05, 0, way.hi[0], way.hi[1]), False)):
        door_leaf(k, q, LEAF, glass=(1.02, 2.16), wide=.05, z=-.16, left=left, panels=1, knob=STEEL, name=name)
    k.marks['door'] = (WAY, 1.84, 2.36)
    k.use('door', WAY, 1.0, -.4)
    steps_out(k, way, 'sandstone')
    k.mark('cs_step', WAY+1.2, -s.step, 1.0, 180)
    k.mark('cs_bay', -10.72, -s.step, 1.5, 180)


def hall_shell(k, windows, white):
    """Bottle-green tiles with a daisy in every fourth, cream over them, two columns of iron that hold up nothing any more."""
    s = k.site
    x0, x1 = -s.w/2, s.w/2
    deep = -WALL-SCREEN
    for side in ('left', 'right'):
        with k.at(x0 if side == 'left' else x1, 0, (-WALL+SCREEN)/2, turn=90 if side == 'left' else -90):
            walling(k, deep, WAIT)
            k.box(-deep/2, 1.33, 0, deep/2, 1.40, .028, IVORY, 'b', bevel=.010)
            k.box(-deep/2, 3.28, 0, deep/2, 3.33, .035, OAKC, 'b', bevel=.010)
    way, fan = hole(WAY-.98, 0, WAY+.98, 2.42), arch(WAY, 2.52, 1.96, 1.08, n=16)
    with k.at(0, 0, -WALL, turn=180):
        cut = [Hole(q.p[::-1]*(-1, 1)) for q in (*windows, way, fan)]
        with k.papered(*PLASTER):
            k.plate([(-s.w/2, 0), (s.w/2, 0), (s.w/2, TALL), (-s.w/2, TALL)], cut, -.10, 0, None, reveal=IVORY)
        spans, x = [], -s.w/2
        for q in sorted(cut[:-1], key=lambda q: q.lo[0]):    # tiles between the openings and under the windows
            spans.append((x, q.lo[0]-.03, 1.33))
            if q.lo[1] > .5:
                spans.append((q.lo[0]-.03, q.hi[0]+.03, .90))
            x = q.hi[0]+.03
        for a, b, y in spans+[(x, s.w/2, 1.33)]:
            if b-a > .03:
                k.rect(a, 0, b, .13, .006, LEAFD)
                with k.papered(*GLAZE):
                    k.rect(a, .13, b, y, .005, None)
                if y > 1:
                    k.box(a, 1.33, 0, b, 1.40, .028, IVORY, 'b', bevel=.010)
        for a, b in ((-7.9, -6.3), (-3.1, -1.5)):             # radiators under two of the windows
            radiator(k, a, b, .12, .74, IVORY)
    c = .16                                                  # a plaster cornice, a beam on two columns
    k.sweep([(x0, SCREEN), (x1, SCREEN), (x1, -WALL), (x0, -WALL)], [(0, TALL-c), (.03, TALL-c), (.04, TALL-c*.7), (c*.8, TALL-c*.2), (c, TALL-.012), (c, TALL)], white, side=-1.)
    k.box(x0, TALL-.30, -4.42, x1, TALL, -4.18, white, 'ulr', bevel=.02)
    for x in (.15, 4.15):
        k.lathe([(.13, 0), (.13, .06), (.10, .10), (.085, .30), (.095, .34), (.075, .40), (.064, 3.30), (.080, 3.34), (.066, 3.40), (.10, 3.66), (.16, 3.82), (.17, 4.05)], 16, LEAF, (x, 0, -4.30), cap=False)
        for y, q in ((.95, .080), (3.345, .086)):
            k.lathe([(q-.006, y-.03), (q, y), (q-.006, y+.03)], 16, BRASS, (x, 0, -4.30), cap=False)
        k.drum(x, -4.30, .12, 0, 2.4)


def lines_of_paint(k):
    """Follow the line. Red: here. Blue: X-ray, until the wall. Yellow: tea."""
    def line(pts, c, w=.075):
        for (a, b), (d, e) in zip(pts[:-1], pts[1:]):
            k.box(min(a, d)-w/2, .0006, min(b, e)-w/2, max(a, d)+w/2, .0030, max(b, e)+w/2, (G, c, SHINY), 'd')
    line([(WAY, -1.9), (WAY, -9.55), (.9, -9.55)], rgb(190, 48, 42))
    line([(WAY+.14, -1.9), (WAY+.14, -4.95), (4.75, -4.95), (4.75, -6.1)], rgb(226, 184, 44))
    line([(WAY-.14, -1.9), (WAY-.14, -9.15), (-8.46, -9.15)], rgb(48, 100, 170))
    k.box(WAY-.95, 0, -1.70, WAY+.95, .012, -.48, ('carpet', rgb(132, 96, 60)), 'd', bevel=.004)
    k.lying('cs_mat', WAY-.946, -1.696, WAY+.946, -.484, .0125)


def screen(k):
    """Oak to the hip, glass to the brow, and above it the number that is being served."""
    s = k.site
    g0, g1 = GATE
    gate = hole(g0, 0, g1, 2.32)
    panes = [hole(-8.35, 1.05, -6.80, 2.55), hole(-6.70, 1.05, g0-.16, 2.55), hole(g1+.16, 1.05, -.60, 2.55), hole(-.50, 1.05, 1.42, 2.55), hole(1.52, 1.05, 3.44, 2.55)]
    x = 3.60                                                 # right of here it is a wall
    wood = [(1.0, OAKB), (2.72, OAKC)]
    for lo, hi, one, two, cut in ((-s.w/2, x, wood+[(TALL, PLASTER)], wood+[(FLAT, PEACH)], [gate, *panes]), (x, s.w/2, WAIT, WARD, [])):
        m = (lo+hi)/2
        partition(k, (lo, SCREEN), (hi, SCREEN), TALL, one, two, [q.moved(-m) for q in cut], thick=.12, reveal=OAKC)
        for q in cut[1:]:
            pane(k, (lo, SCREEN), (hi, SCREEN), q.moved(-m), OAKC, cols=2, rim=.04, bar=.035, deep=.07)
            for z, t in ((.061, 0), (-.061, 180)):            # raised panels under each
                with k.at(0, 0, SCREEN+z, turn=t):
                    u0, u1 = (q.lo[0], q.hi[0]) if t == 0 else (-q.hi[0], -q.lo[0])
                    for j in range(2):
                        k.box(u0+(u1-u0)*j/2+.05, .20, 0, u0+(u1-u0)*(j+1)/2-.05, .90, .016, OAKB, 'b', bevel=.012)
                    k.box(u0-.1, 0, 0, u1+.1, .14, .022, OAKC, 'bd', bevel=.006)
                    k.box(u0-.1, .975, 0, u1+.1, 1.045, .035, OAKC, 'b', bevel=.012)
    k.box(-s.w/2, 2.68, SCREEN-.075, x, 2.76, SCREEN+.075, OAKC, 'lr', bevel=.012)
    k.box(x-.05, 0, SCREEN-.07, x+.05, 2.76, SCREEN+.075, OAKC, 'd', bevel=.010)
    for e, xx in ((-1, g0), (1, g1)):                        # its doors, hooked back since 1961
        k.box(xx-.05, 0, SCREEN-.08, xx+.05, 2.36, SCREEN+.08, OAKC, 'd', bevel=.010)
        with k.at(xx-.02*e, 0, SCREEN-.09, turn=90+4*e):
            k.box(0, .02, -.022, .74, 2.26, .022, OAKB, bevel=.006)
            for z, t in ((.0225, 0), (-.0225, 180)):
                with k.at(.37, 0, z, turn=t):
                    k.box(-.20, 1.25, 0, .20, 2.05, .004, (G, rgb(176, 196, 190), SHINY), 'b')
                    k.boxes([(-.24, 1.21, 0, -.20, 2.09, .010), (.20, 1.21, 0, .24, 2.09, .010), (-.20, 1.21, 0, .20, 1.25, .010), (-.20, 2.05, 0, .20, 2.09, .010)], OAKC, 'b')
                    k.box(-.33, .10, 0, .33, .42, .003, STEEL, 'b')
                    k.box(.20, 1.0, 0, .33, 1.20, .003, BRASS, 'b') if t == 0 else k.box(-.33, 1.0, 0, -.20, 1.20, .003, BRASS, 'b')
            k.solid(0, -.03, .74, .03, 0, 2.2)
    with k.at((g0+g1)/2, 0, SCREEN+.0605):                    # over the way through
        k.box(-1.30, 2.86, 0, 1.30, 3.17, .03, LIGHTB, 'b', bevel=.006)
        k.picture('cs_treat', -1.27, 2.865, 1.27, 3.163, .0305)
        k.box(-.62, 3.36, 0, .62, 3.86, .16, (G, rgb(34, 36, 38)), 'b', bevel=.02)
        k.rect(-.56, 3.42, .56, 3.80, .1630, (G, rgb(20, 10, 10), SHINY))
        for t, y in (('NOW', 3.66), ('SERVING', 3.52)):
            k.letters(t, -.33, y, .1630, .075, (G, rgb(226, 222, 210)), w=.012, deep=0, lift=.0025)
        k.mark('cs_number', .26, 3.61, .1665, 0)
        k.put('pd_clock', 2.25, 3.55, .0, 0, tint=rgb(120, 78, 48))
        k.mark('cs_clock', 2.25, 3.55, .048, 0)
        frame(k, 'cs_lines', -2.6, 3.50, .92, .575, OAKC, border=.03)


def reception(k, r):
    """Two square metres of patience, behind a counter that has been lowered for wheelchairs and raised again for the consultant."""
    s = k.site
    x0, x1, z = -s.w/2, -5.15, -4.95
    k.box(x0, 0, z-.10, x1, .98, z, OAKB, 'bd', bevel=.006)
    n = 4
    for i in range(n):
        k.box(x0+(x1-x0)*i/n+.07, .20, z, x0+(x1-x0)*(i+1)/n-.07, .86, z+.016, OAKB, 'b', bevel=.012)
    k.box(x0, 0, z, x1+.02, .13, z+.022, OAKC, 'bd', bevel=.006)
    k.box(x0, .97, z-.62, x1+.06, 1.02, z+.10, TOPB, '', bevel=.012)
    k.box(x0, .965, z+.09, x1+.065, 1.025, z+.105, OAKC, 'b', bevel=.004)
    k.box(x1-.06, 0, z-.62, x1, .98, z, OAKB, 'd', bevel=.006)
    k.solid(x0, z-.62, x1+.06, z+.08, 0, 1.02)
    with k.at(x1-.04, 0, SCREEN+.10, turn=172):               # a little gate, always open
        k.box(0, .12, -.018, .62, .94, .018, OAKB, '', bevel=.008)
        k.solid(0, -.03, .62, .03, 0, 1.)
    for x in (x0+.05, x1-.03):                               # posts, a beam with the word on it, glass that stops short of the counter
        k.box(x-.04, 1.02, z-.05, x+.04, 2.48, z+.03, OAKC, 'd', bevel=.008)
    k.box(x0, 2.40, z-.06, x1+.02, 2.86, z+.04, OAKC, '', bevel=.012)
    with k.at((x0+x1)/2, 0, z+.0405):
        k.picture('cs_reception', -1.55, 2.44, 1.55, 2.8275, 0)
    with k.of(group=GLASS):
        k.rect(x0+.1, 1.34, x1-.07, 2.40, z-.01, 'glass', uv=[(0, 0), (3, 0), (3, 1.1), (0, 1.1)])
    k.box(x0+.09, 1.325, z-.018, x1-.07, 1.34, z-.002, STEEL)
    y = 1.0215
    k.put('d_terminal', -7.55, y, z-.36, 170)
    k.put('telephone', -6.40, y, z-.42, 190, tint=rgb(206, 196, 168))
    k.put('d_letters', -5.95, y, z-.38, 180)
    k.put('d_plant', x1-.20, y, z-.10, 0, scale=.6)
    k.put('mug', -7.05, y, z-.42, 40, tint=rgb(90, 130, 170))
    k.put('charity', -5.75, y, z-.02, 0)
    # ---- the records: every fall since 1931, in alphabetical order, more or less
    with k.at((x0+x1)/2, 0, SCREEN+.06):
        l = x1-x0-.30
        for yy in (.40, .82):
            k.box(-l/2, yy-.02, 0, l/2, yy, .34, OAKC, 'b')
        for yy in (.02, .42):
            u = -l/2+.04
            while u < l/2-.06:
                w = r.uniform(.016, .034)
                if r.random() < .93:
                    k.box(u, yy, .03, u+w-.001, yy+r.uniform(.31, .35), .31, (G, rgb(*r.choice([(214, 190, 140), (206, 170, 120), (226, 210, 170), (180, 120, 90), (150, 170, 160)]))), 'bd')
                u += w*1.4
    k.solid(x0, SCREEN, x1-.10, SCREEN+.42, 0, .85)
    k.put('pd_chair', -6.7, 0, z-1.12, 0, tint=rgb(52, 92, 132))
    k.seat('serve', -6.75, z-1.02, 0, 'ActTalk', 0, -1, post='desk')
    k.seat('queue', -6.2, z+.78, 180, 'ActWait', 0, -1)
    # ---- the drum with the paper tongue, beside the counter's end
    k.put('cs_post', -4.78, 0, -4.35, 20)
    k.drum(-4.78, -4.35, .17, 0, 1.6)
    k.use('cs_ticket', -4.70, 1.1, -4.15, 1.05)
    k.mark('cs_drum', -4.78, 1.03, -4.35, 20)
    with k.at(-s.w/2, 0, -2.6, turn=90):                      # the wall left of the door
        frame(k, 'cs_post2', -1.1, 1.98, .62, .88, OAKC, border=.03)
        frame(k, 'cs_wait', .25, 2.06, 1.12, .70, LIGHTB, border=.012)
        k.put('cs_wheelchair', .75, 0, .62, 60)
        k.solid(.35, .15, 1.2, 1.1, 0, .9)


def row(k, x0, z, n, turn, table, skip=(), gap=.56):
    """Shells on a beam, bolted to the floor against theft and conversation."""
    with k.at(x0, 0, z, turn=turn):
        l = (n-1)*gap
        k.box(-.28, .33, -.06, l+.28, .385, -.01, (G, rgb(60, 62, 66)), bevel=.006)
        for u in (0., l):
            k.box(u-.025, .02, -.055, u+.025, .33, -.015, (G, rgb(60, 62, 66)))
            k.box(u-.04, 0, -.26, u+.04, .025, .24, (G, rgb(60, 62, 66)), 'd', bevel=.006)
        for i in range(n):
            k.put('seat_orange', i*gap, 0, 0, 0, tint=CHAIR if (i*3+n) % 7 else rgb(110, 72, 48))
            if i not in skip:
                k.seat('bench', i*gap, .02, 0, ('ActSit', 'ActSitRead', 'ActSitTalk')[(i+table) % 3], -.012, table+i//3, (i*gap, .62))
        k.solid(-.27, -.30, l+.27, .22, 0, .8)


def seats(k):
    row(k, -1.15, SCREEN+.42, 8, 0, 20)
    row(k, 1.72, -2.92, 5, 180, 30, skip=(4,))                # they look at the number; the last one is hers
    row(k, -.52, -2.38, 5, 0, 40)
    k.mark('cs_seat', 1.72-4*.56, .44, -2.92, 180)
    k.use('cs_wait', 1.72-4*.56, .9, -3.35, .95)
    x, z = 1.95, -5.30                                        # a low table
    k.box(x-.48, .36, z-.26, x+.48, .40, z+.26, OAKB, '', bevel=.010)
    k.boxes([(x+e*.42-.025, 0, z+f*.20-.025, x+e*.42+.025, .36, z+f*.20+.025) for e in (-1, 1) for f in (-1, 1)], OAKC, 'ud')
    k.solid(x-.48, z-.26, x+.48, z+.26, 0, .4)
    k.put('cs_magazines', x-.12, .401, z, 10)
    k.put('magazine1', x+.28, .401, z+.04, -20)
    k.put('cs_cup', x+.10, .401, z-.18, 0)
    for i, (x, z, t, a) in enumerate(((-5.9, -1.35, 150, 'ActStand'), (3.05, -5.6, 20, 'ActWait'))):
        k.seat('stand', x, z, t, a, 0, 90+i)



def children(k):
    """The corner where nobody waits: there is a whale."""
    s = k.site
    x1 = s.w/2
    # ---- the tank that keeps the two apart
    a, b, z0, z1 = 3.40, 3.86, -3.45, -2.05
    black = (G, rgb(26, 28, 30))
    k.box(a, 0, z0, b, .74, z1, OAKB, 'd', bevel=.010)
    for i in range(2):
        for t, x in ((-90, a), (90, b)):
            with k.at(x, 0, (z0+z1)/2, turn=t):
                k.box(-.64+.66*i, .10, 0, -.02+.66*i, .66, .014, OAKB, 'b', bevel=.012)
    y1 = 1.36
    k.box(a-.01, .74, z0-.01, b+.01, .775, z1+.01, black, bevel=.004)
    k.box(a-.01, y1-.02, z0-.01, b+.01, y1+.07, z1+.01, black, '', bevel=.010)
    k.boxes([(x-.006, .775, z-.006, x+.006, y1-.02, z+.006) for x in (a, b) for z in (z0, z1)], black)
    k.box(a+.02, y1-.028, z0+.06, b-.02, y1-.021, z1-.06, ('stucco', rgb(196, 240, 250), LIT), 'u', ao=.7)
    k.box(a+.012, .775, z0+.012, b-.012, .815, z1-.012, ('stucco', rgb(206, 178, 130)), 'd')
    with k.of(group=GLASS):
        for x, t in ((a, -90), (b, 90)):
            with k.at(x, 0, (z0+z1)/2, turn=t):
                k.rect(-.70, .775, .70, y1-.02, 0, 'glass')
        for z, t in ((z0, 180), (z1, 0)):
            with k.at((a+b)/2, 0, z, turn=t):
                k.rect(-.23, .775, .23, y1-.02, 0, 'glass')
    with k.at((a+b)/2, .815, (z0+z1)/2, turn=-90):            # +z to those who wait
        q = Random(4)
        for i in range(16):                                  # weed
            u, v, h = q.uniform(-.62, .62), q.uniform(-.17, .12), q.uniform(.14, .42)
            p = [(u+.018*math.sin(j*1.3+i), h*j/6, v+.012*math.cos(j*1.1+i)) for j in range(7)]
            g = np.array([[(x+w*(.012*(1-j/7)+.002), y, z) for w in (-1, 1)] for j, (x, y, z) in enumerate(p)])
            k.sheet(g, (G, q.choice([rgb(40, 120, 70), rgb(70, 146, 74), rgb(30, 96, 84)])), two=True)
        clay = ('stucco', rgb(196, 176, 156))
        for x, h, w in ((-.10, .16, .05), (.00, .24, .055), (.10, .14, .05)):       # a castle, rented by the shy one
            k.lathe([(w, 0), (w*.92, h), (w*1.12, h+.01), (w*1.12, h+.04), (0, h+.04)], 12, clay, (x+.34, 0, -.04), cap=False)
        k.box(.24, 0, -.06, .44, .11, -.01, clay)
        k.box(.315, 0, -.012, .365, .07, -.008, (G, rgb(30, 34, 36)))
        for i in range(7):
            k.lathe([(0, 0), (.03+.012*(i % 3), .004), (.026, .03), (0, .036)], 9, ('stucco', rgb(130+8*i, 126+6*i, 122)), (q.uniform(-.6, .6), 0, q.uniform(-.14, .15)), cap=False)
        k.mark('cs_tank', 0, .0, 0, 0)
        k.mark('cs_air', -.56, .02, -.12, 0)
    k.lamp((a+b)/2, y1-.06, (z0+z1)/2, (.30, .62, .70), .25)
    with k.at(a-.0105, 0, (z0+z1)/2, turn=-90):
        k.box(-.62, .30, .014, -.22, .50, .018, (G, rgb(240, 240, 232)), 'b')
        k.picture('cs_fishes', -.62, .30, -.22, .50, .0185)
    k.solid(a, z0, b, z1, 0, 1.4)
    k.use('cs_fish', a-.55, 1.1, (z0+z1)/2, .95)
    # ---- the carpet town, the fence, the sea on the wall
    k.lying('cs_rug', 4.75, -3.75, 7.35, -1.72, .006)
    k.box(4.72, 0, -3.78, 7.38, .005, -1.69, ('carpet', rgb(80, 120, 84)), 'd')
    n = 26
    for i in range(n):
        x = 4.30+(x1-4.32)*i/(n-1)
        c = [rgb(206, 60, 52), rgb(236, 190, 50), rgb(60, 130, 90), rgb(60, 110, 180)][i % 4]
        if not 5.0 < x < 5.9:                                # the gate, which is an opinion
            k.plate([(x-.045, .06), (x+.045, .06), (x+.045, .62), (x, .70), (x-.045, .62)], [], -4.565, -4.545, (G, c, SHINY), back=True, edge=True)
    for p, q in ((4.26, 4.98), (5.92, x1)):
        k.boxes([(p, y, -4.59, q, y+.05, -4.566) for y in (.18, .48)], IVORY)
        k.solid(p, -4.60, q, -4.54, 0, .7)
    with k.at(x1, 0, -2.42, turn=-90):
        k.box(-1.93, .98, 0, 1.93, 2.32, .022, OAKC, 'b', bevel=.010)
        k.picture('cs_mural', -1.88, 1.01, 1.88, 2.29, .0225)
        k.box(-1.9, .0, 0, 1.9, .42, .32, (G, rgb(236, 190, 50), SHINY), 'bd', bevel=.012)          # a box as long as a childhood
        for i in range(5):
            k.box(-1.86+.75*i, .05, .32, -1.17+.75*i, .37, .328, (G, [rgb(206, 60, 52), rgb(60, 130, 90), rgb(60, 110, 180), rgb(230, 120, 50), rgb(130, 90, 160)][i], SHINY), 'b', bevel=.006)
        k.put('cs_teddy', -1.30, .421, .16, 8)
        k.put('cs_truck', -.62, .421, .18, 20)
        k.put('pd_rabbit', -.98, .421, .17, -10)
        k.put('books1', .10, .421, .30, 0, scale=.9)
        k.put('cs_truck', 1.10, .421, .16, 160, scale=.8)
        k.put('plush_whale', 1.52, .421, .16, -20, scale=.9)
        k.solid(-1.9, 0, 1.9, .33, 0, .42)
    k.put('cs_whale', 5.35, 0, -2.90, 205)
    k.solid(4.95, -3.35, 5.75, -2.45, 0, .5)
    x, z = 7.05, -1.35
    k.lathe([(.42, .44), (.43, .445), (.43, .465), (.42, .47)], 24, REDB, (x, 0, z))
    for i in range(4):
        t = math.pi/4+i*math.pi/2
        k.tube([(x+.30*math.cos(t), .44, z+.30*math.sin(t)), (x+.34*math.cos(t), 0, z+.34*math.sin(t))], .018, IVORY, 7)
    k.drum(x, z, .40, 0, .47)
    k.put('cs_beads', x-.05, .471, z+.02, 25)
    for t, c in ((200, rgb(60, 110, 180)), (300, rgb(236, 190, 50)), (60, rgb(60, 130, 90))):
        k.put('cs_chairlet', x+.62*math.sin(math.radians(t)), 0, z+.62*math.cos(math.radians(t)), t+180, tint=c)
    k.put('cs_blocks', 6.35, .006, -2.95, 30)
    k.put('cs_truck', 5.70, .006, -2.05, 70, scale=.9)
    with k.at(4.42, 0, -1.10, turn=62):
        k.put('d_armchair', 0, 0, 0, 0)
        k.solid(-.36, -.38, .36, .34, 0, .8)
        k.seat('bench', 0, .06, 0, 'ActSitRead', -.03, 52, (0, .75))
    k.seat('browse', 6.55, -3.55, 20, 'ActStand')


def right_wall(k):
    """Tea, advice, a television nobody here has the knob of."""
    s = k.site
    x1 = s.w/2
    with k.at(0, 0, SCREEN+.06):
        x = 4.75                                              # HOT DRINKS: two metres of brown
        k.box(x-.42, .0, .0, x+.42, 1.90, .66, (G, rgb(96, 56, 36), SHINY), 'bd', bevel=.016)
        k.box(x-.40, .10, .66, x+.40, 1.86, .672, (G, rgb(70, 42, 30)), 'b', bevel=.006)
        k.picture('cs_vend', x-.36, .36, x+.36, 1.80, .6735)
        k.box(x+.29, 1.02, .672, x+.37, 1.14, .682, STEEL, 'b', bevel=.003)
        k.box(x-.29, .335, .668, x+.29, .374, .790, (G, rgb(58, 36, 28), SHINY), 'b', bevel=.006)       # what the cup stands on, its cheeks and its lid
        k.boxes([(x-.225+.05*j, .3742, .690, x-.205+.05*j, .3762, .780) for j in range(10)], STEEL, 'd')
        k.boxes([(x-.29, .374, .668, x-.272, .548, .770), (x+.272, .374, .668, x+.29, .548, .770)], (G, rgb(58, 36, 28), SHINY), 'b')
        k.box(x-.29, .548, .668, x+.29, .566, .776, (G, rgb(58, 36, 28), SHINY), 'b', bevel=.005)
        k.mark('cs_nozzle', x, .378, .70, 0)
        k.mark('cs_coin', x+.33, 1.10, .69, 0)
        k.lamp(x, 1.70, .95, times(WARM, .42), .2, (0, -.4, 1), -.2, .5)
        with k.at(x+.20, 1.22, .6755, roll=4):
            k.picture('cs_vendnote', -.13, .0, .13, .173, 0)
        k.solid(x-.44, -.02, x+.44, .68, 0, 1.9)
        k.use('cs_vend', x, 1.1, 1.12, .95)
        k.put('bin', x-.72, 0, .24, 0, tint=rgb(96, 60, 40))
        k.put('cs_leaflets', x+1.02, .92, .001)
        frame(k, 'cs_post1', x+1.02, 2.40, .52, .74, OAKC, border=.028)
        frame(k, 'cs_blood', x+1.86, 2.10, .60, .8625, OAKC, border=.028)
        frame(k, 'cs_post0', x+2.72, 2.10, .60, .854, OAKC, border=.028)
    k.seat('stand', 5.80, -6.05, 180, 'ActRead', 0, -1)
    with k.at(x1, 0, -5.75, turn=-90):
        frame(k, 'cs_courier', .55, 1.98, .42, .546, OAKC, border=.024)
        k.put('d_plant', .85, 0, .36, 0, scale=1.5)
        k.drum(.85, .36, .22, 0, .9)
    k.put('cs_telly', 7.62, 2.72, -6.10, -58)
    k.mark('cs_tube', 7.62, 2.72, -6.10, -58)
    k.uses.append(('cs_telly', (7.62, 2.72, -6.10), -400.))


def station(k):
    """Where Sister is, or was a minute ago."""
    s = k.site
    x0, x1, z = -1.55, 2.75, -8.80                            # a counter before two chairs, its back to the glass
    k.box(x0, 0, z, x1, .96, z+.08, OAKB, 'd', bevel=.006)
    for i in range(5):
        a, b = x0+(x1-x0)*i/5+.06, x0+(x1-x0)*(i+1)/5-.06
        with k.at((a+b)/2, 0, z, turn=180):
            k.box(-(b-a)/2, .18, 0, (b-a)/2, .84, .014, OAKB, 'b', bevel=.012)
    k.box(x0-.05, .96, z-.10, x1+.05, 1.00, z+.24, TOPB, '', bevel=.012)
    k.box(x0, .70, z+.08, x1, .735, z+.70, TOPB, '', bevel=.008)
    for x in (x0, x1-.06):
        k.box(x, 0, z+.08, x+.06, .96, z+.72, OAKB, 'd', bevel=.006)
        k.box(x-.03, .95, z+.08, x+.09, .994, z+.74, OAKC, '', bevel=.008)
    k.solid(x0-.05, z-.10, x1+.05, z+.70, 0, 1.0)
    y = .7355
    k.put('d_terminal', .2, y, z+.40, 0)
    k.put('telephone', 1.15, y, z+.36, 10, tint=rgb(206, 196, 168))
    k.put('telephone', 1.42, y, z+.36, -10, tint=rgb(178, 40, 36))
    k.put('d_letters', 2.0, y, z+.34, 0)
    k.put('mug', -.35, y, z+.42, 40, tint=rgb(230, 180, 60))
    k.put('mug', 2.45, y, z+.42, 40, tint=rgb(196, 120, 150))
    k.put('cs_flowers', x0+.22, 1.0, z+.05, 0, scale=.9)
    k.put('cs_boxes', x1-.25, 1.0, z+.07, 180)
    for i, x in enumerate((.35, 1.75)):
        k.put('pd_chair', x, 0, z+1.05, 180, tint=rgb(52, 92, 132))
        k.seat('work' if i else 'serve', x, z+1.02, 180, 'ActSitRead' if i else 'ActSit', .02, -1, (x, z+1.32), post='nurse')
    k.use('cs_talk', .35, 1.1, z-.2, 11.9)
    # ---- on the left wall: the light box, and the board with who lies where
    with k.at(-s.w/2, 0, -8.35, turn=90):
        k.box(-.72, 1.26, 0, .72, 1.92, .10, (G, rgb(214, 216, 212), SHINY), 'b', bevel=.012)
        k.rect(-.67, 1.31, .67, 1.87, .1030, ('stucco', rgb(236, 246, 255), LIT), ao=.24)
        for i, n in enumerate(('cs_film0', 'cs_film1')):
            k.picture(n, -.64+.44*i, 1.34, -.24+.44*i, 1.84, .1045, flags=LIT)
        k.box(-.68, 1.865, .10, .68, 1.885, .116, STEEL, 'b')
        k.mark('cs_film', .44, 1.59, .1070, 0)
        k.use('cs_films', .1, 1.2, .85, 1.05)
        k.lamp(0, 1.58, .42, (.50, .58, .66), .3)
        k.seat('work', -.35, .80, 175, 'ActStand', 0, -1, post='doctor')
    with k.at(-s.w/2, 0, -10.6, turn=90):
        frame(k, 'cs_white0', 0, 1.84, 1.35, .90, STEEL, border=.02)
        k.box(-.6, 1.36, 0, .6, 1.38, .07, STEEL, 'b')


def curtain(k, x0, x1, z, y0=.42, y1=2.12, seed=1, fold=.115):
    """Drawn from x0 to x1 along a rail, in folds."""
    r = Random(seed)
    n = max(4, int((x1-x0)/fold)*2)
    p = [(x0+(x1-x0)*i/n+r.uniform(-.008, .008), (.032 if i % 2 else -.032)*r.uniform(.7, 1.2)) for i in range(n+1)]
    g = np.array([[(a, y, z+b*f) for y, f in ((y1, .55), (y1-.25, .85), ((y0+y1)/2, 1.), (y0, 1.15))] for a, b in p])
    i, x, l = len(k.parts), [a for a, _ in p], np.r_[0, np.cumsum([math.dist(a, b) for a, b in zip(p, p[1:])])]
    with k.papered('cs_curtain', .74):
        k.sheet(g, None, two=True, smooth=False)
    for j in range(i, len(k.parts)):                         # the stripes run down the cloth, whichever way a fold looks
        q = k.parts[j]
        v = (q[0]-k.o)@np.linalg.inv(k.R)
        k.parts[j] = (*q[:4], np.stack([np.interp(v[:, 0], x, l), v[:, 1]], 1)/.74, q[5])


def cubicles(k, zb):
    """Four beds and what stands between them, which is not much."""
    for x in BAYS:                                          # walls of one board, up to where a tall man could look over
        k.box(x-.035, 0, zb, x+.035, 2.15, -10.75, (G, rgb(226, 218, 200)), 'd', bevel=.006)
        k.box(x-.045, 2.15, zb, x+.045, 2.19, -10.73, GREYB, '', bevel=.006)
        k.box(x-.042, .92, zb, x+.042, 1.06, -10.76, GREYB, 'd', bevel=.006)
        k.tube([(x, 2.17, -10.76), (x, 2.17, RAIL)], .011, STEEL, 6)
        k.tube([(x, 2.17, RAIL), (x, FLAT, RAIL)], .009, STEEL, 6)
        k.solid(x-.05, zb, x+.05, -10.73, 0, 2.2, True)
    k.tube([(BAYS[0], 2.17, RAIL), (BAYS[-1], 2.17, RAIL)], .012, STEEL, 7)
    c = [(a+b)/2 for a, b in zip(BAYS[:-1], BAYS[1:])]
    for i, (a, b) in enumerate(zip(BAYS[:-1], BAYS[1:])):
        k.put('cs_trolley', c[i], 0, zb+1.16, 0)
        k.solid(c[i]-.36, zb+.10, c[i]+.36, zb+2.18, 0, .8)
        with k.at(c[i], 0, zb):                              # what hangs over each head
            k.box(-1.15, 1.46, 0, 1.15, 1.62, .05, (G, rgb(236, 234, 226)), 'b', bevel=.008)
            for u, col in ((-.62, rgb(240, 240, 240)), (-.48, rgb(60, 60, 62)), (.50, rgb(236, 190, 50))):
                with k.at(u, 1.54, .05, tilt=90):
                    k.lathe([(.034, 0), (.034, .022), (.018, .028), (.018, .05), (0, .052)], 14, (G, col, SHINY), cap=False)
            k.boxes([(.72+.10*j, 1.50, .05, .79+.10*j, 1.58, .056) for j in range(3)], IVORY, 'b')
            k.box(-.10, 1.90, 0, .10, 2.10, .01, (G, rgb(24, 74, 128)), 'b')
            k.picture(f'cs_no{i}', -.095, 1.905, .095, 2.095, .0108)
            k.put('cs_lamp', .86, 1.92, 0, -34)
            k.put('cs_boxes', -.98, 1.62, .10, 0, scale=.8)
        k.put('cs_bin', a+.26, 0, zb+.24, 0)
        k.put('pd_chair', b-.42, 0, zb+1.55, -62, tint=rgb(52, 92, 132))
        k.drum(b-.42, zb+1.55, .26, 0, .8)
        if i == 3:                                           # one half drawn, two pushed back, one shut
            curtain(k, a+.10, b-.08, RAIL, seed=i)
        else:
            k.put('cs_curtail', a+.24, 2.16, RAIL, 0)
            if i == 0:
                curtain(k, a+.42, a+1.10, RAIL, seed=5)
            k.put('cs_curtail', b-.24, 2.16, RAIL, 180)
    # ---- 1: Mr Plumb, when he is there; a drip, two crutches
    k.put('cs_drip', c[0]+.62, 0, zb+.62, 30)
    k.put('cs_crutches', BAYS[0]+.45, 0, zb+.02)
    # ---- 2: hers, if she needs one
    k.put('cs_steel', c[1]-.92, 0, zb+1.30, 84)
    k.solid(c[1]-1.15, zb+.95, c[1]-.68, zb+1.65, 0, .95)
    k.mark('cs_couch', c[1], .74, zb+1.10, 0)
    k.use('cs_treat', c[1]+.1, 1.0, zb+2.45, 1.30)
    k.seat('stand', c[1]+.72, zb+2.75, 215, 'ActStand', 0, -1)
    # ---- 3: the visitors' bed: grapes, flowers, a chart, a monitor glad to see one
    k.box(c[2]-1.20, .0, zb+.06, c[2]-.72, .74, zb+.52, (G, rgb(214, 206, 184)), 'd', bevel=.010)
    k.box(c[2]-1.17, .42, zb+.52, c[2]-.75, .70, zb+.532, (G, rgb(196, 186, 160)), 'b', bevel=.006)
    k.put('cs_flowers', c[2]-.84, .741, zb+.24, 0)
    k.put('cs_grapes', c[2]-1.06, .741, zb+.34, 0)
    k.solid(c[2]-1.2, zb, c[2]-.7, zb+.54, 0, .8)
    k.box(c[2]+.56, 1.10, zb, c[2]+1.02, 1.13, zb+.36, GREYB, 'b', bevel=.004)
    k.put('cs_monitor', c[2]+.79, 1.131, zb+.19, -14)
    with k.at(c[2], 0, zb+2.18):
        k.box(-.11, .62, .005, .11, .92, .015, (G, rgb(120, 126, 130)), bevel=.004)
        k.picture('cs_chart', -.10, .63, .10, .905, .0155)
        k.mark('cs_name', 0, .77, .020, 0)
    k.mark('cs_bed', c[2], .74, zb+.52, 0)                   # the head; the feet are towards the ward
    k.mark('cs_bedside', c[2]+1.02, 0, zb+1.42, -112)
    k.use('cs_visit', c[2]+.55, 1.0, zb+2.35, 1.25)
    # ---- 4: a curtain, and under it a pair of boots that have come a long way
    k.put('d_boots', c[3]+.35, 0, RAIL-.42, 170)
    k.mark('cs_snore', c[3], 1.0, zb+.9, 0)
    k.use('cs_boots', c[3]+.2, .9, RAIL+.55, .95)


def donors(k, zb):
    """One arm, one cup, two biscuits."""
    s = k.site
    x1 = s.w/2
    x, z = x1-.72, -10.55                                     # the chair, its head to the back wall
    with k.at(x, 0, z):
        k.box(-.24, .10, -.62, .24, .26, .62, (G, rgb(214, 216, 214), SHINY), bevel=.03)
        for e in (-1, 1):
            for v in (-.52, .52):
                k.tube([(e*.24, 0, v), (e*.20, .14, v)], .022, (G, rgb(60, 62, 66)), 8)
        k.box(-.10, .26, -.14, .10, .44, .18, SOOT, 'ud', bevel=.02)
        k.box(-.30, .42, -.32, .30, .56, .38, BLUEV, '', bevel=.04)
        with k.at(0, .52, -.30, tilt=-38):
            k.box(-.30, -.06, -.10, .30, .82, .05, BLUEV, '', bevel=.04)
            k.box(-.18, .60, .05, .18, .80, .12, ('cloth', rgb(240, 242, 240)), '', bevel=.03)
        with k.at(0, .52, .36, tilt=14):
            k.box(-.28, -.10, 0, .28, .02, .72, BLUEV, '', bevel=.035)
        for e in (-1, 1):
            k.box(e*.40-.09, .62, -.30, e*.40+.09, .70, .42, BLUEV, '', bevel=.03)
            k.tube([(e*.40, .62, .1), (e*.36, .30, .06), (e*.24, .22, 0)], .020, STEEL, 8)
        k.solid(-.52, -.92, .52, 1.05, 0, .8)
        k.mark('cs_donor', 0, .98, -.52, 0)                  # her eyes: at the ceiling, then at the biscuits
    xx, zz = x-.86, z+.30                                    # a stand that rocks a bag, very slowly
    k.box(xx-.16, 0, zz-.16, xx+.16, .42, zz+.16, (G, rgb(236, 234, 226), SHINY), 'd', bevel=.012)
    k.box(xx-.12, .42, zz-.10, xx+.12, .455, zz+.10, STEEL, '', bevel=.006)
    k.box(xx-.075, .455, zz-.055, xx+.075, .478, zz+.055, (G, rgb(126, 22, 28), SHINY), '', bevel=.010)
    k.tube([(xx, .47, zz-.05), (xx+.10, .60, zz-.22), (xx+.40, .72, zz-.30)], .003, (G, rgb(150, 28, 32), SHINY), 5)
    k.solid(xx-.17, zz-.17, xx+.17, zz+.17, 0, .5)
    t, u = x-.72, z+1.62                                      # the table that makes it worth while
    k.lathe([(.33, .60), (.34, .605), (.34, .625), (.33, .63)], 24, OAKB, (t, 0, u))
    k.lathe([(.17, 0), (.17, .02), (.03, .05), (.026, .60)], 16, OAKC, (t, 0, u), cap=False)
    k.drum(t, u, .32, 0, .63)
    k.put('cs_biscuits', t-.08, .631, u+.06, 0)
    k.put('d_teapot_cosy', t+.16, .631, u-.12, 200)
    k.put('d_cup_tea', t+.10, .631, u+.18, 30)
    k.mark('cs_table', t, .631, u, 0)
    k.mark('cs_plate', t-.08, .631, u+.06, 0)
    k.use('cs_blood', x-.55, 1.0, z+.30, 1.0)
    k.use('cs_biscuit', t-.1, .8, u+.45, .85)
    k.put('pd_chair', t+.10, 0, u+.78, 185, tint=rgb(150, 60, 56))
    k.drum(t+.10, u+.78, .25, 0, .8)
    k.seat('bench', t+.10, u+.74, 185, 'ActSit', .02, 60, (t-.45, u+.95))
    with k.at(x1, 0, -9.0, turn=-90):
        frame(k, 'cs_blood', -.05, 1.86, .62, .891, IVORY, border=.02)
        frame(k, 'cs_donor', .92, 1.86, .60, .436, IVORY, border=.016)
        frame(k, 'cs_eyes', 1.78, 1.86, .42, .747, IVORY, border=.014)
    with k.at(x, FLAT-.004, z+.55, turn=180, tilt=90):
        k.picture('cs_ceilinga', -.62, -.21, .62, .21, 0)
    with k.at((BAYS[-1]+x1)/2, 0, zb):                         # a refrigerator with a lock, a sink with elbows
        k.box(.58, 0, 0, 1.24, 1.62, .60, (G, rgb(240, 240, 236), SHINY), 'bd', bevel=.03)
        k.box(.62, .56, .60, .66, 1.10, .635, STEEL, 'b', bevel=.008)
        k.box(.80, 1.18, .60, 1.12, 1.34, .604, REDB, 'b')
        k.letters('NOT YOUR LUNCH', .96, 1.235, .604, .036, IVORY, w=.0055, deep=0, lift=.001)
        k.solid(.56, 0, 1.26, .64, 0, 1.6)
        sink(k, -.55)


def sink(k, x):
    k.box(x-.34, .78, 0, x+.34, 1.00, .44, IVORY, 'b', bevel=.03)
    k.box(x-.27, .985, .06, x+.27, 1.002, .38, (G, rgb(206, 212, 210), SHINY), 'd')
    for e in (-1, 1):
        k.tube([(x+e*.12, 1.16, .01), (x+e*.12, 1.16, .08), (x+e*.12, 1.12, .12)], .012, STEEL, 7)
        k.tube([(x+e*.12, 1.17, .09), (x+e*.16, 1.19, .26)], .010, STEEL, 7)
    k.tube([(x-.12, 1.16, .06), (x, 1.17, .08), (x+.12, 1.16, .06)], .012, STEEL, 7)
    k.tube([(x, 1.17, .08), (x, 1.24, .12), (x, 1.22, .22), (x, 1.17, .24)], .012, STEEL, 8)
    k.box(x-.30, 1.02, 0, x+.30, 1.62, .008, ('metro', rgb(240, 240, 236)), 'b')
    k.box(x+.40, 1.24, 0, x+.52, 1.50, .11, IVORY, 'b', bevel=.012)
    k.tube([(x, .78, .16), (x, .52, .16), (x, .42, .02)], .024, IVORY, 8)
    k.solid(x-.34, 0, x+.34, .46, 0, 1.)


def left_back(k, r, zb):
    """The door of the plaster room, linen, a trolley that is waiting for its porter."""
    s = k.site
    with k.at((-s.w/2+BAYS[0])/2, 0, zb):
        plain_door(k, -.75, IVORY, .92, 2.06, word='cs_plasterroom', knob=STEEL, frame_m=GREYB, panels_=1)
        k.box(-1.15, .08, .02, -.35, .34, .024, STEEL, 'b')
        linen = [rgb(238, 240, 238), rgb(196, 214, 216), rgb(238, 240, 238), rgb(112, 150, 158)]
        for y in (.30, .74, 1.18, 1.62):
            k.box(.12, y-.03, 0, 1.52, y, .44, IVORY, 'b', bevel=.004)
            for i in range(3):
                for j in range(r.randrange(2, 5)):
                    k.box(.18+.45*i, y+j*.055, .04, .58+.45*i, y+.050+j*.055, .40, ('cloth', linen[(i+j+int(y*3)) % 4]), 'bd', bevel=.014)
        k.boxes([(x-.02, 0, 0, x+.02, 2.0, .44) for x in (.10, 1.54)], IVORY, 'bd')
        k.solid(.08, 0, 1.56, .46, 0, 2.)
    k.put('cs_trolley', -7.62, 0, -11.60, 8)
    k.solid(-8.05, -12.65, -7.2, -10.60, 0, .8)
    k.seat('work', -6.35, -10.95, 40, 'ActLean', 0, -1, post='porter')


def lifted(build):
    def both(k):
        build(k)
        lift(k)
    return both


PLACES = {'police_desk': dict(build=lifted(police), site=near_site(258.2, 312., (17.5, 13.0, 4.2), 3.6), town=partial(door_moved, DOOR), size=(17.5, 13.0, 4.2), kind='works', hours=[(4, 28)]*7,
                              spare=('pd_celldoor', 'pd_nick', 'pd_glove', 'pd_whale', 'pd_rabbit', 'pd_harp', 'pd_shoe', 'pd_libbook', 'pd_flask', 'pd_tray', 'pd_mug', 'pd_glasses', 'pd_tag', 'd_hand_h', 'd_hand_m')),
          'casualty': dict(build=lifted(casualty), site=near_site(279.3, 322.9, (17.0, 13.2, 4.6), 4.4), town=post_moved, size=(17.0, 13.2, 4.6), kind='works', hours=[(4, 28)]*7, raw=('cs_film0', 'cs_film1', 'cs_film2', 'cs_film3'),
                           spare=('cs_fish0', 'cs_fish1', 'cs_fish2', 'cs_fish3', 'cs_bubble', 'cs_cup', 'cs_tea', 'cs_soup', 'cs_water', 'cs_stream', 'cs_biscuit', 'd_hand_h', 'd_hand_m'))}
