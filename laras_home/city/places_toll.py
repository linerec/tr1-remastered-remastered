"""The Toll House Museum at the head of the old bridge: an eight-sided lodge of 1840, one room, Verity Lamb's.

Eight frames: outer(k, i) stands on the outside of a side and looks away from the house, inner(k, i) on its inside and looks into
the room; side 0 has the door, 1 the bridge, 2 and 3 the river, 4 the chimney and Lady Constance, 5 the minster, 6 and 7 the shops.
What people wanted kept has its places from the beginning: src/city_rooms_toll.cpp puts the things there when they have come.
"""
import math
import re
from contextlib import contextmanager
from pathlib import Path

import numpy as np
from shapely.geometry import Polygon, box, polygon

import paint_toll  # noqa: F401
import things_d  # noqa: F401
import things_toll  # noqa: F401
from kit import M, Hole, arch, rgb
from places_d import DEMO, PLAY, boarding, lining, shaped_window, times
from room_kit import ALWAYS, FRONT, GLASS, LIT, SHINY, WALL, Site
from room_parts import door_frame, door_leaf, frame, glazed, hole
from things_card import hang_shut

RI, RO = 2.35, 2.70                                          # from the middle to the sides, within and without
T = math.tan(math.pi/8)
CZ = -RO                                                      # the middle, from the front
EAVES, SPRING = 2.94, 2.70                                    # where the roof begins, and the boards under it
NECK, NECKY = .40, 4.30                                       # the ring under the lantern
BRASS, WARM = 'gilt', (1.0, .77, .55)
STONE, DRESSED = ('sandstone', rgb(236, 226, 206)), ('limestone', rgb(255, 250, 238))
IVORY, GREEN, SAGE = ('gloss', rgb(236, 230, 208)), ('gloss', rgb(30, 62, 52), SHINY), ('gloss', rgb(74, 108, 96))
OAK, OAKD, LEAD = ('oak', rgb(206, 158, 110)), ('oak', rgb(146, 102, 68)), ('metal', rgb(150, 156, 162))
IRON = ('gloss', rgb(28, 30, 32))


def toll_site(town, lots, taken):
    """Where the year has put it: the numbers are year_tags.inl's."""
    from lotsof import S, Lot
    text = (Path(__file__).parents[2]/'src/year_tags.inl').read_text(encoding='utf8')
    u, v, yaw = (float(re.search(rf'kMuseum{q} = ([-\d.]+)f', text).group(1)) for q in ('U', 'V', 'Yaw'))
    d, f = np.array([math.cos(yaw), math.sin(yaw)]), M/S
    n = np.array([-d[1], d[0]])                             # into the house
    a = np.array([u, v])-n*RO*f-d*RO*f
    ring = np.array([a, a+d*2*RO*f, a+d*2*RO*f+n*2*RO*f, a+n*2*RO*f])
    ground = float(town.height(*(np.array([u, v])-n*(RO+.3)*f)))
    lot = Lot(front=-1, cell=0, a=a, d=d, wide=2*RO*f, tall=EAVES*M, base=ground, ring=ring, prism=-1, low=ground, high=ground+6.4*M, names=[], boards=[], door=RO*f, place=-1, kind='works', zone='old', seed=1840)
    return lot, Site(w=2*RI, d=2*RI, h=4.2, left=-RO*T, right=RO*T, foot=-34/M-.12, head=EAVES, step=34/M, door=0., seed=1840), RO*f, ground+34


@contextmanager
def outer(k, i):
    with k.at(0, 0, CZ, turn=45*i), k.at(0, 0, RO):
        yield


@contextmanager
def inner(k, i):
    with k.at(0, 0, CZ, turn=45*i+180), k.at(0, 0, -RI):
        yield


WIN = (-.41, .95, .41, 2.24)


def toll_house(k):
    s = k.site
    door, fan = hole(-.47, 0, .47, 2.08), arch(0, 2.17, .94, .40, .30, 10)
    lodge(k, s, door, fan)
    roof(k, s)
    shell(k, door, fan)
    glass_case(k)
    lady(k)
    stove(k)
    book_table(k)
    places(k)
    for i in range(8):                                      # nobody walks through a wall, whichever way it faces
        with outer(k, i):
            if i:
                k.solid(-RO*T, -WALL, RO*T, 0, -.4, EAVES+.1, True)
            else:
                k.solid(-RO*T, -WALL, -.43, 0, -.4, EAVES+.1, True)
                k.solid(.43, -WALL, RO*T, 0, -.4, EAVES+.1, True)
                k.solid(-.43, -WALL, .43, 0, 2.08, EAVES+.1, True)
    for r, y0, y1 in ((2.75, EAVES+.1, 3.5), (1.9, 3.5, 4.1), (1.0, 4.1, 5.0)):
        k.drum(0, CZ, r, y0, y1)
    k.tread((0, 0, .02), (0, 0, CZ-RI), RI)
    k.mark('eight', RI, 0, 0)
    k.mark('keeper_officewoman', 0, 0, 0)
    k.use('door', 0, 1.0, -.4)
    k.marks.update(eye=(0., 1.6, CZ), name='Toll House Museum', height=4.2)


# ---------------------------------------------------------------------------------------------------- outside
def lodge(k, s, door, fan):
    win = hole(*WIN)
    half = RO*T
    for i in range(8):
        blind = i == 4
        cut = [door, fan] if i == 0 else [] if blind else [win]
        with k.of(group=FRONT, shade=i == 0), outer(k, i):
            k.plate([(-half, s.foot), (half, s.foot), (half, EAVES), (-half, EAVES)], cut, -WALL+.12, 0, STONE, reveal=DRESSED)
            for q in range(7):                              # corners in dressed blocks, long and short
                y = .22+q*.385
                w = .30 if (q+i) % 2 else .19
                for e in (-1, 1):
                    a, b = sorted((e*(half+.010), e*(half-w)))
                    k.box(a, y+.008, 0, b, y+.377, .026, DRESSED, 'b', bevel=.010)
            for a, b in ([(-half-.02, -.50), (.50, half+.02)] if i == 0 else [(-half-.02, half+.02)]):
                k.box(a, s.foot, 0, b, .20, .055, DRESSED, 'b', bevel=.014)
            k.box(-half-.03, EAVES-.16, 0, half+.03, EAVES-.05, .055, DRESSED, 'b', bevel=.014)
            k.box(-half-.05, EAVES-.05, 0, half+.05, EAVES+.02, .115, DRESSED, 'b', bevel=.012)
            if i and not blind:
                x0, y0, x1, y1 = WIN
                for a, b in ((x0-.13, x0), (x1, x1+.13)):
                    k.box(a, y0, 0, b, y1, .030, DRESSED, 'b', bevel=.008)
                k.box(x0-.16, y1, 0, x1+.16, y1+.20, .040, DRESSED, 'b', bevel=.010)
                k.box(-.085, y1-.01, 0, .085, y1+.26, .065, DRESSED, 'b', bevel=.012)
                k.box(x0-.18, y0-.10, 0, x1+.18, y0, .11, DRESSED, 'b', bevel=.014)
        if i and not blind:
            with outer(k, i):
                lining(k, win, IVORY, z=-.15, wide=.075)
                glazed(k, win, IVORY, cols=3, rows=4, z=-.115, bar=.024, rim=.048, deep=.045)
    chimney_out(k, s)
    with k.of(group=FRONT):                                 # the door's side
        for e in (-1, 1):
            k.box(e*.565-.085, s.foot, 0, e*.565+.085, 2.52, .045, DRESSED, 'b', bevel=.010)
        k.box(-.66, 2.50, 0, .66, 2.60, .075, DRESSED, 'b', bevel=.014)
        k.box(-.77, 2.565, .02, .77, 2.835, .075, GREEN, 'b', bevel=.010)
        k.picture('toll_sign', -.745, 2.58, .745, 2.58+1.49*72/448, .078)
        k.box(-.62, s.foot, 0, .62, .004, .34, ('granite', rgb(190, 184, 174)), 'bd', bevel=.03)            # the step was here before the bridge
        k.boxes([(-.30, .004, .02, .30, .0052, .26)], ('granite', rgb(160, 152, 142)), 'd')
        k.box(.665, 1.20, .0, .945, 1.56, .022, GREEN, 'b', bevel=.004)
        k.picture('toll_open', .675, 1.21, .935, 1.55, .025)
        k.box(-.965, 1.12, 0, -.665, 1.53, .022, OAKD, 'b', bevel=.004)
        k.picture('toll_rates', -.955, 1.13, -.675, 1.52, .025)
        for x in (-.40, .40):                               # two brass lamps, hooded, over the board
            k.tube([(x, 2.90, .03), (x, 2.98, .12), (x, 2.965, .24)], .010, BRASS, 7)
            k.lathe([(.070, -.05), (.050, .0), (.016, .03)], 14, GREEN, (x, 2.945, .25), cap=False)
            k.lathe([(0, -.052), (.030, -.040), (.024, -.01)], 10, ('stucco', rgb(255, 224, 170), LIT), (x, 2.945, .25), ao=.8, cap=False)
            k.lamp(x, 2.88, .25, times(WARM, .40), .04, (0, -.9, -.43), 0., .6)
        k.tube([(.60, .30, .05), (.60, .46, .09)], .010, IRON, 6)
        k.boxes([(-.60, .004, .16, -.38, .020, .18), (-.60, .10, .165, -.38, .115, .175), (-.60, .004, .16, -.585, .13, .18), (-.395, .004, .16, -.38, .13, .18)], IRON)      # for boots
    door_frame(k, door, IVORY, z=-.10, wide=.06)
    k.box(-.47, -.02, -WALL, .47, .003, .0, ('granite', rgb(176, 168, 158)), 'd')
    door_leaf(k, door, GREEN, glass=(1.10, 1.84), wide=.06, left=True, panels=2)
    hang_shut(k, 'toll', 0., 1.38)
    shaped_window(k, fan, IVORY, [rays(q) for q in (-48, 0, 48)], z=-.115, rim=.045, sun=(-.36, 2.20, .36, 2.46))
    lining(k, fan, IVORY, z=-.15, wide=.05)


def rays(a):
    t = math.radians(a)
    u, v = np.array([math.sin(t), math.cos(t)]), np.array([math.cos(t), -math.sin(t)])*.010
    o = np.array([0, 2.10])
    return Polygon([o-v, o+u-v, o+u+v, o+v])


def chimney_out(k, s):
    with k.of(group=FRONT, shade=False), outer(k, 4):
        brick = 'brick_red'
        k.box(-.44, s.foot, 0, .44, 3.05, .30, STONE, 'b')
        for q in range(7):
            for e in (-1, 1):
                y, w = .22+q*.385, .20 if q % 2 else .13
                a, b = sorted((e*.445, e*(.445-w)))
                k.box(a, y+.008, .28, b, y+.377, .318, DRESSED, 'b', bevel=.008)
        k.box(-.50, s.foot, 0, .50, .20, .355, DRESSED, 'b', bevel=.014)
        k.poly([(-.44, 3.05, .30), (.44, 3.05, .30), (.36, 3.40, .20), (-.36, 3.40, .20)], DRESSED)
        for e in (-1, 1):
            q = [(e*.44, 3.05, .30), (e*.44, 3.05, -.2), (e*.36, 3.40, -.2), (e*.36, 3.40, .20)]
            k.poly(q[::-e] if e < 0 else q, DRESSED)
        k.box(-.36, 3.35, -.42, .36, 5.00, .20, brick, 'd')
        k.box(-.41, 4.82, -.47, .41, 4.92, .25, brick, '', bevel=.01)
        k.box(-.43, 5.00, -.49, .43, 5.08, .27, DRESSED, '', bevel=.012)
        for x in (-.17, .17):
            k.lathe([(.12, 5.08), (.095, 5.36), (.115, 5.38), (.115, 5.43), (.085, 5.43), (.080, 5.12)], 14, ('stucco', rgb(204, 120, 84)), (x, 0, -.11), cap=False)
        k.box(-.45, 3.36, -.50, .45, 3.44, .26, LEAD, '', bevel=.01)
        for y in (.90, 1.75):                               # what a blind side is good for: a ring for horses, an iron cross that holds it together
            with k.at(0, y, .30, tilt=90):
                k.lathe([(.05, 0), (.045, .012), (0, .016)], 14, IRON, cap=False)
        k.tube([(.075*math.sin(t), .83-.075*math.cos(t)+.0, .335) for t in np.linspace(0, math.tau, 19)], .009, IRON, 6, closed=True)
        k.boxes([(-.20, 1.735, .30, .20, 1.765, .318), (-.015, 1.55, .30, .015, 1.95, .318)], IRON, 'b')
    k.solid(-.50, CZ-RO-.36, .50, CZ-RO+.02, -.4, 5.0, True)


def roof(k, s):
    """Slates, hips of lead, a lantern with a ribbed lens that boats once knew, a sheep that shows the wind."""
    r0, r1, y1 = RO+.30, .50, 4.80
    slope = math.degrees(math.atan2(y1-EAVES, r0-r1))
    with k.of(group=FRONT, shade=False):
        for i in range(8):
            with k.at(0, 0, CZ, turn=45*i):
                k.poly([(-r0*T, EAVES, r0), (r0*T, EAVES, r0), (r1*T, y1, r1), (-r1*T, y1, r1)], ('slate', rgb(214, 222, 232)))
                k.poly([(r0*T, EAVES-.012, r0), (-r0*T, EAVES-.012, r0), (-(RO-.02)*T, EAVES+.01, RO-.02), ((RO-.02)*T, EAVES+.01, RO-.02)], IVORY)
                k.box(-r0*T, EAVES-.020, r0-.012, r0*T, EAVES+.012, r0+.006, IVORY)
                k.tube([(-r0*T-.03, EAVES-.02, r0+.055), (r0*T+.03, EAVES-.02, r0+.055)], .045, IRON, 8)
                n = 13                                      # every course throws its own line
                for q in range(1, n):
                    t = q/n
                    r, y = r0+(r1-r0)*t, EAVES+(y1-EAVES)*t
                    with k.at(0, y, r, tilt=-(90-slope)):
                        k.box(-r*T, -.004, 0, r*T, .004, .010, ('slate', rgb(120, 126, 136)), 'b')
            with k.at(0, 0, CZ, turn=45*i+22.5):
                c = 1/math.cos(math.pi/8)
                k.tube([(0, EAVES+.01, r0*c), (0, y1+.01, r1*c)], .036, LEAD, 7)
                # the lantern: posts, panes, a skirt and a cap of lead
                k.tube([(0, 4.86, .385), (0, 5.62, .385)], .017, IVORY, 6)
            with k.at(0, 0, CZ, turn=45*i):
                k.poly([(-.52*T, 4.72, .52), (.52*T, 4.72, .52), (.40*T, 4.94, .40), (-.40*T, 4.94, .40)], LEAD)
                k.box(-.37*T-.01, 4.92, .335, .37*T+.01, 4.985, .385, IVORY, '', bevel=.006)
                k.box(-.37*T-.01, 5.56, .335, .37*T+.01, 5.62, .385, IVORY, '', bevel=.006)
                k.boxes([(-.005, 4.98, .350, .005, 5.57, .364), (-.37*T, 5.270, .350, .37*T, 5.280, .364)], IVORY)
                k.poly([(-.50*T, 5.60, .50), (.50*T, 5.60, .50), (.09*T, 5.93, .09), (-.09*T, 5.93, .09)], LEAD)
                k.poly([(.50*T, 5.60, .50), (-.50*T, 5.60, .50), (0, 5.64, 0)], IVORY)
        with k.at(0, 0, CZ):
            k.lathe([(.09, 5.92), (.10, 5.95), (.05, 5.99), (.022, 6.03), (.052, 6.075), (.060, 6.11), (.044, 6.15), (.010, 6.18)], 16, BRASS, cap=False)
            k.tube([(0, 6.15, 0), (0, 6.62, 0)], .008, IRON, 6)
            for a, w in ((0, 'z'), (90, 'x')):
                with k.at(0, 6.30, 0, turn=a):
                    k.tube([(-.16, 0, 0), (.16, 0, 0)], .005, IRON, 5)
                    for e in (-1, 1):
                        k.lathe([(0, -.012), (.012, 0), (0, .012)], 6, BRASS, (e*.165, 0, 0), cap=False)
            with k.at(0, 6.50, 0, turn=34):                 # a sheep by itself, a farthing
                body = [(-.13, .02), (-.12, .10), (-.05, .135), (.05, .13), (.10, .12), (.13, .155), (.18, .15), (.20, .115), (.17, .10), (.14, .085), (.125, .03), (.115, -.045), (.095, -.045), (.095, .015), (.02, .008), (-.07, .012),
                        (-.075, -.045), (-.095, -.045), (-.10, .012)]
                k.plate(body, [], -.004, .004, BRASS, back=True, edge=True)
                k.boxes([(-.30, .045, -.003, -.12, .052, .003)], IRON)
    with k.of(group=GLASS):
        for i in range(8):
            with k.at(0, 0, CZ, turn=45*i):
                k.rect(-.36*T, 4.985, .36*T, 5.56, .357, 'glass', uv=[(0, 0), (.3, 0), (.3, .58), (0, .58)])
    with k.at(0, 0, CZ), k.of(shade=False):                 # the lens: lit from dusk, whoever is at home
        lens = [(.13, 5.03)]
        for q in range(9):
            y = 5.045+q*.045
            lens += [(.150-.004*abs(q-4), y), (.128-.004*abs(q-4), y+.024)]
        k.lathe(lens+[(.10, 5.45), (0, 5.46)], 18, ('stucco', rgb(255, 192, 108), ALWAYS), ao=.20, cap=False)
        k.lathe([(0, 4.99), (.13, 5.03)][::-1], 18, BRASS, cap=False)
        k.lamp(0, 5.0, 0, times(WARM, .85), .13, (0, -1, 0), -.2, .4)
        for a in (0, 90):
            with k.at(0, 0, 0, turn=a):
                k.tube([(-.35, 4.96, 0), (.35, 4.96, 0)], .009, IRON, 6)


# ---------------------------------------------------------------------------------------------------- the room
def shell(k, door, fan):
    win = hole(*WIN)
    c = 1/math.cos(math.pi/8)
    a = [math.radians(45*i+22.5) for i in range(8)]
    corner = [(RI*c*math.sin(t), RI*c*math.cos(t)) for t in a]
    with k.at(0, 0, CZ):
        with k.papered('toll_boards', 1.15):
            k.poly([(x, 0, z) for x, z in corner], None, n=(0, 1., 0))
        k.box(-.60, .001, 1.55, .60, .016, 2.22, ('cloth', rgb(96, 78, 58)), 'd')                             # coir
        k.poly([(x*.70, .002, z*.70) for x, z in corner], ('cloth', rgb(98, 44, 40)), n=(0, 1., 0))                # a worn drugget round the case
        k.poly([(x*.665, .004, z*.665) for x, z in corner], ('cloth', rgb(132, 74, 58)), n=(0, 1., 0))
        k.poly([(x*.62, .006, z*.62) for x, z in corner], ('cloth', rgb(98, 44, 40)), n=(0, 1., 0))
    half = RI*T
    for i in range(8):
        cut = [door, fan] if i == 0 else [] if i == 4 else [win]
        with k.papered('toll_lime', 1.25), inner(k, i):
            g = box(-half, 0, half, SPRING)
            for q in cut:
                p = Hole(q.p[::-1]*(-1, 1))
                g = g.difference(Polygon(p.p))
            for part in getattr(g, 'geoms', [g]):
                part = polygon.orient(part)
                k.plate(np.array(part.exterior.coords)[:-1], [Hole(np.array(r.coords)[:-1][::-1]) for r in part.interiors], -.06, 0, None)
        with inner(k, i):
            spans = [(-half+.004, -.56), (.56, half-.004)] if i == 0 else [(-half+.004, half-.004)]
            for x0, x1 in spans:
                boarding(k, x0, x1, 0, .84, SAGE, ('gloss', rgb(48, 74, 66)), .105, SAGE)
            if cut and i:                                   # a sill deep enough to put things on
                k.box(-.50, .923, -.245, .50, .971, .105, IVORY, '', bevel=.010)
                for e in (-1, 1):
                    k.box(e*.40-.03, .80, 0, e*.40+.03, .923, .075, IVORY, 'b', bevel=.006)
            k.box(-half-.01, SPRING-.075, 0, half+.01, SPRING+.03, .075, OAKD, 'b', bevel=.012)               # the wall plate
        # boards up to the ring under the lantern, a rafter in every corner
        with k.at(0, 0, CZ, turn=45*i):
            top, low = (NECK, NECKY), (RI, SPRING)
            k.poly([(-low[0]*T, low[1], low[0]), (-top[0]*T, top[1], top[0]), (top[0]*T, top[1], top[0]), (low[0]*T, low[1], low[0])], IVORY)
            n = np.array([0, -(low[0]-top[0]), -(top[1]-low[1])])
            n = n/np.linalg.norm(n)*.0025
            q = []
            for j in range(1, 13):
                f0, f1 = (j-.03)/13, (j+.03)/13
                r0, r1 = (low[0]+(top[0]-low[0])*f for f in (f0, f1))
                y0, y1 = (low[1]+(top[1]-low[1])*f for f in (f0, f1))
                q.append([(-r0*T, y0+n[1], r0+n[2]), (-r1*T, y1+n[1], r1+n[2]), (r1*T, y1+n[1], r1+n[2]), (r0*T, y0+n[1], r0+n[2])])
            k.quads(q, ('gloss', rgb(186, 178, 156)))
            k.quads([[(-NECK*T, NECKY, NECK), (-.33*T, 4.96, .33), (.33*T, 4.96, .33), (NECK*T, NECKY, NECK)]], IVORY)
            k.box(-NECK*T-.02, NECKY-.09, NECK-.03, NECK*T+.02, NECKY+.03, NECK+.05, OAKD, '', bevel=.012)
        with k.at(0, 0, CZ, turn=45*i+22.5):
            k.bars([(0, SPRING-.03, RI*c-.03)], [(0, NECKY-.02, NECK*c+.02)], .075, OAKD, .105, up=(0, 1, 0))
            k.box(-.055, .0, RI*c-.105, .055, SPRING-.07, RI*c, OAKD, 'ud', bevel=.012)
    with inner(k, 0):                                       # by the door: her coat, a bell on a spring
        k.box(.58, 1.70, .004, .92, 1.77, .024, OAKD, 'b', bevel=.004)
        k.put('coat', .80, 1.74, .016, 0, tint=rgb(150, 60, 66), scale=.74)
        k.put('umbrella', .60, 0, .10, 0, 7, tint=rgb(38, 54, 60))
        k.tube([(-.50, 2.33, .01), (-.50, 2.36, .10), (-.42, 2.36, .13)], .0045, IRON, 5)
        k.lathe([(.026, -.030), (.022, -.012), (.010, 0), (0, .002)], 14, BRASS, (-.42, 2.355, .13), cap=False)


def glass_case(k):
    """Three that came by themselves, and a space."""
    zc = CZ-.16
    with k.at(0, 0, zc, turn=-5):
        k.box(-.74, .10, -.29, .74, .78, .29, OAK, 'ud', bevel=.006)
        k.box(-.70, 0, -.25, .70, .10, .25, OAKD, 'ud')
        for e in (-1, 1):
            for j in range(4):
                x = -.555+j*.37
                with k.at(0, 0, 0, turn=0 if e > 0 else 180):
                    k.box(x-.150, .16, .29, x+.150, .70, .302, OAK, 'b', bevel=.008)
            with k.at(e*.74, 0, 0, turn=90*e):
                k.box(-.22, .16, 0, .22, .70, .012, OAK, 'b', bevel=.008)
        k.box(-.765, .78, -.315, .765, .82, .315, OAK, '', bevel=.010)
        k.box(-.728, .82, -.278, .728, .826, .278, ('cloth', rgb(196, 186, 156)), 'd')
        k.put('toll_glass', 0, .824, 0)
        rim = OAKD
        for x in (-.735, .735):
            for z in (-.285, .285):
                k.box(x-.009, .82, z-.009, x+.009, 1.094, z+.009, rim, 'ud')
        for z in (-.285, .285):
            k.box(-.744, 1.090, z-.009, .744, 1.106, z+.009, rim)
        for x in (-.735, .735):
            k.box(x-.009, 1.090, -.276, x+.009, 1.106, .276, rim)
        k.box(-.03, .800, .300, .03, .815, .322, BRASS, 'b', bevel=.002)
        k.tube([(-.66, 1.080, .268), (.66, 1.080, .268)], .009, BRASS, 8)                                # a strip lamp under the rim, for the small print
        for x in (-.44, 0, .44):
            k.lamp(x, 1.068, .255, times(WARM, .16), .05, (0, -.60, -.80), -.35, .45)
        y = .826
        k.put('toll_buttons', -.545, y, .02, 10, scale=.25)
        k.put('toll_globe', -.285, y, -.05, -8, scale=.25)
        k.put('toll_tapes', -.075, y, .015, 6, scale=.25)
        k.mark('toll_tues', .270, y, .045)
        k.mark('toll_moon', .560, y, -.02, -8)
        if DEMO:
            k.put('toll_space', .270, y, .045, scale=.25)
            k.put('toll_moon', .560, y, -.02, -8, scale=.25)
        k.solid(-.765, -.315, .765, .315, 0, 1.1)
        k.use('toll_case', 0, 1.0, .10, 1.15)
        for x, z, t in ((-.50, .80, 180), (.55, -.78, 0)):
            k.seat('browse', x, z, t, 'ActBrowse')
    with k.at(0, 0, zc):
        k.tube([(0, 4.94, 0), (0, 3.80, 0)], .0035, BRASS, 5)
        k.put('toll_lamp', 0, 3.80, 0, 20)
        k.lamp(0, 2.70, 0, times(WARM, 2.1), .06, (0, -1, 0), -.45, .45)
        k.lamp(0, 2.80, 0, times(WARM, .45), .10)


def lady(k):
    """She came round the Horn four times. She looks at whoever comes in."""
    with inner(k, 4):
        with k.at(0, 2.00, .535):
            k.put('toll_lady', 0, 0, 0, scale=.28)
        for y in (.62, 1.52):                               # iron that holds her
            k.boxes([(-.13, y, .004, -.09, y+.05, .30), (.09, y, .004, .13, y+.05, .30), (-.13, y, .27, .13, y+.05, .285)], IRON)
            k.box(-.20, y-.02, 0, .20, y+.07, .012, IRON, 'b', bevel=.003)
        k.solid(-.27, 0, .27, .78, 0, 2.2)
        k.box(-.36, 0, .02, .36, .10, .86, OAKD, 'd', bevel=.012)                                         # a step nobody stands on
        k.use('toll_lady', 0, 1.45, 1.00, .95)
        k.mark('lady', 0, 2.0, .60)
        # a small brass lamp on an arm, for her face and nothing else
        k.tube([(.56, 2.60, .06), (.52, 2.66, .60), (.34, 2.64, 1.08)], .008, BRASS, 7)
        with k.at(.34, 2.62, 1.08, turn=200, tilt=-44):
            k.lathe([(.046, -.055), (.042, -.02), (.020, .03), (0, .036)], 14, BRASS, cap=False)
            k.lathe([(0, -.050), (.040, -.046)], 12, ('stucco', rgb(255, 226, 180), LIT), ao=.8, cap=False)
        k.lamp(.33, 2.575, 1.05, (2.9, 2.55, 2.1), .05, (-.40, -.62, -.68), .10, .72)
        # eleven mugs, on two boards, to her right
        x0, x1 = -.945, -.405
        for y in (1.18, 1.46):
            k.box(x0, y-.018, .004, x1, y, .125, OAK, 'b', bevel=.004)
            k.boxes([(x-.010, y-.09, .004, x+.010, y-.018, .085) for x in (x0+.05, x1-.05)], OAK, 'b')
        kind = [0, 1, 3, 1, 0, 3, 2, 3, 1, 0, 3]
        for j in range(11):
            row, q = (0, j) if j < 6 else (1, j-6)
            x = x0+.052+q*.0875+(.044 if row else 0)
            k.put(f'toll_mug{kind[j]}', x, 1.18+.28*row, .064, (-9, 12, 4, -14, 8, -5, 0, 10, -8, 14, -3)[j], scale=.25)
        k.use('toll_mugs', -.66, 1.35, .42, .85)
        k.seat('browse', -.62, .74, 180, 'ActBrowse')


def stove(k):
    a = math.radians(157.5)
    x, z = 2.02*math.sin(a), 2.02*math.cos(a)
    with k.at(0, 0, CZ):
        k.poly([(x+.33*math.cos(t), .008, z-.33*math.sin(t)) for t in np.linspace(0, math.tau, 9)[:-1]], 'slate', n=(0, 1., 0))
        k.lathe([(.335, .0), (.33, .008)], 8, 'slate', (x, 0, z), cap=False, a0=0)
        k.put('toll_stove', x, .008, z, -30)
        k.put('d_kettle', x+.02, .768, z, 40)
        m = ('gloss', rgb(34, 36, 38), SHINY)
        px, pz = x-.03, z-.085                              # the pipe stands behind the kettle and turns into the chimney
        k.tube([(px, .70, pz), (px, 1.90, pz), (px-.02, 2.02, pz-.02), (px-.07, 2.08, pz-.10), (.62, 2.13, -RI-.02)], .052, m, 12)
        for y in (.98, 1.42, 1.84):
            k.lathe([(.052, y), (.058, y+.006), (.058, y+.026), (.052, y+.032)], 14, m, (px, 0, pz), cap=False)
        with k.at(.62, 2.13, -RI, tilt=90):
            k.lathe([(.10, 0), (.095, .010), (.055, .014)], 16, m, cap=False)
        k.put('scuttle', x+.42, 0, z+.36, 30, scale=.72)
        t = math.radians(-30)
        k.lamp(x+.30*math.sin(t), .42, z+.30*math.cos(t), (.95, .34, .09), .07, (math.sin(t), 0, math.cos(t)), -.2, .6, name='fire')
        k.drum(x, z, .27, 0, .8)


def book_table(k):
    """Where the river can be seen while one writes that it has rained."""
    with inner(k, 2):
        w, d, y = .52, .27, .74
        k.box(-w, y-.03, .06, w, y, .06+2*d, OAK, '', bevel=.008)
        k.boxes([(e*(w-.05)-.022, 0, z-.022, e*(w-.05)+.022, y-.03, z+.022) for e in (-1, 1) for z in (.12, .54)], OAKD, 'ud')
        k.boxes([(-w+.05, y-.11, z-.010, w-.05, y-.03, z+.010) for z in (.12, .54)], OAKD, 'u')
        k.solid(-w, .06, w, .60, 0, y)
        with k.at(-.12, y, .33, turn=7):
            k.put('toll_book', 0, 0, 0)
            k.mark('daybook', 0, .026, 0)
        k.put('toll_labels', .335, y, .26, -8)
        k.put('mug', -.43, y, .20, 40, tint=rgb(222, 214, 190))
        k.put('d_lamp_green', -.40, y, .42, 14)
        k.lamp(-.36, y+.30, .40, times(WARM, 1.5), .06, (.25, -.97, 0), -.12, .55)
        k.put('d_chair', -.10, 0, .74, 176)
        k.drum(-.10, .76, .20, 0, .45)
        k.use('toll_book', -.12, .95, .42, .90)


def number(k, i, x, y, z, flat=False):
    """A brass disc, the size of a half-crown, that says whose place it is."""
    u, v, r = i % 5, i//5, .019
    with k.at(x, y, z, tilt=-90 if flat else 0):
        with k.at(0, 0, 0, tilt=90):
            k.lathe([(r, 0), (r*1.04, .0015), (r, .003)], 18, BRASS, cap=False)
        a = np.linspace(0, math.tau, 18, endpoint=False)
        k.poly([(r*math.cos(t), r*math.sin(t), .0035) for t in a], ('@toll_numbers', None), uv=[((u+.5+.46*math.cos(t))/5, (v+.5-.46*math.sin(t))/3) for t in a])


def place(k, i, x, y, z, turn=0., disc=None, flat=False, ghost=False, hook=False, size=1.):
    """Where the i-th thing goes: the game reads the mark; till then there is felt, or a hook, and a number."""
    k.mark(f'tag{i}', x, y, z, turn)
    if ghost:
        k.put('toll_ghost', x, y, z, turn, scale=size)
    if hook:
        k.put('toll_hook', x, y, 0)
    if disc:
        number(k, i, *disc, flat=flat)
    if DEMO:
        k.put(f'toll_t{i}', x, y, z, turn, scale=.25)


def places(k):
    sill = .971

    def bracket(x, y, w=.17, d=.17):
        k.box(x-w, y-.020, .004, x+w, y, d, OAK, 'b', bevel=.005)
        k.boxes([(x+e*(w-.05)-.010, y-.10, .004, x+e*(w-.05)+.010, y-.020, d-.05) for e in (-1, 1)], OAK, 'b')
    with inner(k, 7):                                       # the shops: a recorder on a chair, Bess's lead, a deckchair
        k.put('d_chairkit', -.06, 0, .40, 0)
        k.solid(-.27, .18, .15, .62, 0, .9)
        place(k, 0, -.06, .453, .42, 0, (-.06, .432, .608))
        place(k, 6, -.72, 1.72, .004, 0, (-.72, 1.80, .004), hook=True)
        place(k, 7, .690, .0, .02, 0, (.690, .945, .030))
        k.box(.40, 1.215, .002, .955, 1.245, .035, OAK, 'b', bevel=.004)                                 # what it leans on
    with inner(k, 6):                                       # the timbered house: a wireless on the sill, two shelves
        place(k, 10, .0, sill, -.075, 0, (.38, sill, .075), flat=True, ghost=True, size=1.2)
        for x, i in ((-.725, 1), (.725, 13)):
            bracket(x, 1.30)
            place(k, i, x, 1.30, .085, 0, (x, 1.29, .1725), ghost=True, size=.80)
        frame(k, 'toll_river', -.725, 1.86, .24, .168, OAKD, z=.004, border=.02)
    with inner(k, 5):                                       # the minster: number 14's flowerpot, Pike's boots, a spike of days
        place(k, 11, .16, sill, -.05, 0, (.0, sill, .075), flat=True, ghost=True, size=.72)
        place(k, 12, -.725, 1.84, .030, 0, (-.725, 1.92, .004), hook=True)
        bracket(.725, 1.30)
        place(k, 5, .725, 1.30, .085, 0, (.725, 1.29, .1725), ghost=True, size=.72)
        k.seat('browse', .20, .72, 180, 'ActBrowse')
    with inner(k, 4):                                       # over her: what his boat was called
        place(k, 9, 0, 2.475, .0, 0, (.80, 2.475, .004))
        for x in (-.52, .52):
            k.put('toll_hook', x, 2.58, 0, scale=.8)
    with inner(k, 3):                                       # up the river: a telescope
        place(k, 14, 0, .062, .80, 180, (0, .0625, 1.13), flat=True)
        k.lathe([(.40, 0), (.40, .050), (.385, .062), (0, .062)], 28, OAKD, (0, 0, .80), cap=False)
        k.lathe([(.405, .020), (.410, .026), (.405, .032)], 28, BRASS, (0, 0, .80), cap=False)
    with inner(k, 2):
        place(k, 2, .725, 1.55, .004, 0, (.725, 1.645, .004))
        frame(k, 'toll_rates', -.725, 1.52, .27, .36, OAKD, z=.004, border=.02)
    with inner(k, 1):                                       # the bridge: Josie's jar, Miss Okoro's bell; and the box for pennies
        place(k, 4, -.20, sill, -.04, 0, (-.20, sill, .080), flat=True, ghost=True, size=.72)
        place(k, 8, .20, sill, -.04, 0, (.20, sill, .080), flat=True, ghost=True, size=.72)
        k.put('toll_box', .74, 0, .30, 4)
        k.drum(.74, .30, .13, 0, 1.1)
        k.seat('browse', -.10, .74, 180, 'ActBrowse')
    # the station's sign hangs on the slope over the timbered house: there is no wall as wide
    f, r, y = .150, RI, SPRING
    with k.at(0, 0, CZ, turn=45*6+180), k.at(0, y+(NECKY-y)*f, -(r+(NECK-r)*f), tilt=math.degrees(math.atan2(RI-NECK, NECKY-SPRING))):
        place(k, 3, 0, .06, .012, 0, (0, -.185, .004))
        k.mark('tag3_up', 0, 1.06, .012)                    # it hangs on a slope: this is a metre further up it
        for e in (-1, 1):
            k.box(e*.45-.012, -.17, .002, e*.45+.012, .29, .012, IRON, 'b')
    # Verity Lamb: at her table, by the case, where she can see the door
    k.use('toll_things', 0, 1., CZ, PLAY)
    with inner(k, 2):
        k.seat('serve', -.62, .98, 62, 'ActRead')
    with k.at(0, 0, CZ):
        k.seat('serve', -1.02, -.62, 38, 'ActStand')
        k.seat('serve', .92, .72, 20, 'ActListen')
    k.use('toll_talk', 0, 1.1, CZ, 11.3)


PLACES = {'toll_house': dict(build=toll_house, site=toll_site, size=(2*RI, 2*RI, 4.2), kind='works', hours=[(10, 16), (), (), (), (10, 16), (10, 16), (10, 16)],
                             spare=(*(f'toll_t{i}' for i in range(15)), *(f'toll_tue{i}' for i in range(8)), 'toll_space', 'toll_moon', 'shut_toll'))}
