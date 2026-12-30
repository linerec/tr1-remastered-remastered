"""The Grand Hotel's ground floor: the lobby with its desk, the stairs nobody but residents may climb, the tea lounge under the palms.

It fills the gap in the Grand's front (landmarks.py, plug 'grand'): six bays of 3.6 metres, the door in the middle. x runs along the
front, 0 is the door; the desk stands to the left, the lounge lies to the right behind the columns, the stairs go up at the back
through an arch, and the lift beside them has been between two floors since Easter.
"""
import math
from functools import partial
from random import Random

import numpy as np
from shapely.geometry import LineString, Polygon

import paint_grand  # noqa: F401
import things_b_books  # noqa: F401
import things_c  # noqa: F401
import things_cafe  # noqa: F401
import things_grand  # noqa: F401
from kit import Hole, arch, rect, rgb
from places_d import shaped_window
from room_kit import FRONT, GLASS, LIT, SHINY, WALL
from room_parts import door_frame, glazed, hole, plain_door, steps_out
from sightsof import sight

W, D, HIGH = 20.8, 15.4, 4.82                                 # the whole; the hall ends at BACK, behind it are stairs and lift
BACK = -13.40
MID = -WALL-D/2                                               # the middle of the side walls
COL = 4.55                                                    # columns: the hall between them, desk and lounge beyond
COLZ = (-3.55, -7.35, -11.15)
DADO, FRIEZE = 1.04, 4.22
DOORW, DOORH = 1.0, 2.52                                      # half of the double door
FIRE = -3.35

ICE, PINK = ('stucco', rgb(250, 244, 230)), ('stucco', rgb(226, 196, 176))
CREAM, IVORY = ('gloss', rgb(240, 232, 212)), ('stucco', rgb(246, 238, 218))
GILT, BRASS = ('gilt', rgb(255, 236, 196)), 'gilt'
WALNUT, WALNUTD = ('oak', rgb(140, 88, 58), SHINY), ('oak', rgb(92, 56, 40), SHINY)
MAHOG = ('gloss', rgb(84, 46, 28), SHINY)
SCAG = ('limestone', rgb(206, 150, 112), SHINY)                  # scagliola: plaster that says it is marble
STONE, GRANITE = ('limestone', rgb(226, 220, 208), SHINY), ('granite', rgb(150, 148, 146))
IRON = ('gloss', rgb(26, 28, 30))
BULB = (1.0, .80, .57)

TABLES = ((6.35, -1.95), (9.05, -2.15), (6.25, -4.75), (9.05, -5.05), (6.35, -7.65), (9.05, -7.95))


def times(c, k):
    return tuple(v*k for v in c)


def openings():
    """Door, side lights, the fan over them, four arched windows."""
    door = hole(-DOORW, 0, DOORW, DOORH)
    side = [hole(-2.35, .10, -1.22, DOORH), hole(1.22, .10, 2.35, DOORH)]
    fan = arch(0, 3.06, 4.7, 1.50, 1.20, 20)
    return door, side, fan, [arch(x, .8, 2.0, 3.0, n=16) for x in (-9.0, -5.4, 5.4, 9.0)]


# ---------------------------------------------------------------------------------------------------- the front
def front(k):
    s = k.site
    ground = getattr(s, 'ground', lambda x, z: -s.step)
    door, side, fan, bays = openings()
    foot = min(s.foot, ground(s.left, .1), ground(s.right, .1))-.06
    with k.of(group=FRONT):
        k.plate([(s.left, foot), (s.right, foot), (s.right, s.head), (s.left, s.head)], [door, *side, fan, *bays], -WALL+.1, 0, PINK, reveal=ICE)
        for a, b in ((s.left, -3.25), (3.25, s.right)):
            k.box(a, foot, 0, b, .42, .10, GRANITE, 'b', bevel=.012)
        for y0, y1, z in ((4.84, 4.95, .10), (4.95, 5.06, .20), (5.06, min(5.18, s.head), .30)):
            k.box(s.left, y0, 0, s.right, y1, z, ICE, 'b', bevel=.012)
        for q in bays:                                       # hoods, keystones, sills
            x = (q.lo[0]+q.hi[0])/2
            k.around(q, .22, 0, .07, ICE)
            k.box(x-.15, q.hi[1]-.08, 0, x+.15, q.hi[1]+.36, .15, ICE, 'b', bevel=.015)
            k.box(q.lo[0]-.22, q.lo[1]-.12, 0, q.hi[0]+.22, q.lo[1], .16, ICE, 'b', bevel=.015)
        k.around(fan, .22, 0, .09, ICE)
        for x in (-2.95, 2.95):                              # two pilasters with the plates
            k.box(x-.24, foot, 0, x+.24, 4.84, .14, ICE, 'b', bevel=.02)
            k.box(x-.30, foot, 0, x+.30, .50, .20, ICE, 'b', bevel=.02)
            k.box(x-.30, 4.62, 0, x+.30, 4.84, .22, ICE, 'b', bevel=.02)
            k.picture('gr_plate', x-.22, 1.42, x+.22, 1.72, .146)
    board(k)
    for q in bays:
        glazed(k, hole(q.lo[0], q.lo[1], q.hi[0], 2.70), CREAM, cols=2, rows=1, z=-.15, bar=.05, rim=.07, clear=.84, board=STONE)
        upper(k, q, 2.675, 5, (q.lo[0]+.3, 2.76, q.hi[0]-.3, 3.45))
    upper(k, fan, 3.04, 7, (-1.7, 3.12, 1.7, 4.15))
    for q in side:
        glazed(k, q, MAHOG, cols=1, z=-.13, bar=.05, rim=.08, clear=.86)
    door_frame(k, door, MAHOG, z=-.10)
    leaf(k, -DOORW, 0, 'street', True)                        # two leaves, one bell-boy's shoulder each
    leaf(k, 0, DOORW, 'street2', False)
    k.marks['door'] = (0., 2*DOORW-.2, DOORH)
    k.use('door', 0, 1.0, -.4)
    steps_out(k, hole(-2.35, 0, 2.35, DOORH), ('limestone', rgb(214, 208, 198)))
    k.solid(s.left, -WALL, -DOORW+.06, 0, -.9, s.head, True)
    k.solid(DOORW-.06, -WALL, s.right, 0, -.9, s.head, True)
    k.solid(-DOORW+.06, -WALL, DOORW-.06, 0, DOORH-.05, s.head, True)
    for x in (-3.95, 3.95):                                  # bay trees, clipped by a man with a grudge
        y = ground(x, .75)
        with k.of(group=FRONT), k.at(x, y, .72):
            k.box(-.26, 0, -.26, .26, .46, .26, ('gloss', rgb(236, 232, 220)), 'd', bevel=.02)
            k.tube([(0, .44, 0), (0, 1.0, 0)], .028, ('oak', rgb(112, 84, 60)), 7)
            for rr, yy in ((.36, 1.30), (.27, 1.78)):
                k.lathe([(rr*math.sin(math.pi*i/8), yy-rr*math.cos(math.pi*i/8)) for i in range(9)], 14, ('gloss', rgb(52, 92, 48)), sharp=179, cap=False)
        k.solid(x-.28, .44, x+.28, 1.0, y-.1, y+2.0)


def upper(k, q, y0, spokes, sun):
    """The round part of an opening above y0: bars like the ribs of a fan."""
    g = Polygon(q.p).intersection(Polygon([(-20, y0+.02), (20, y0+.02), (20, 9), (-20, 9)]))
    p = np.array(g.exterior.coords)[:-1]
    h = Hole(p if g.exterior.is_ccw else p[::-1])
    x, y = (q.lo[0]+q.hi[0])/2, y0+.02
    bars = [LineString([(x, y), (x+9*math.cos(t), y+9*math.sin(t))]).buffer(.022, cap_style=2) for t in (math.pi*(i+1)/(spokes+1) for i in range(spokes))]
    bars.append(Polygon([(x+.34*math.cos(math.pi*i/14), y+.34*math.sin(math.pi*i/14)) for i in range(15)]))
    shaped_window(k, h, CREAM, bars=bars, z=-.15, rim=.055, clear=.84, sun=sun)


def leaf(k, a, b, name, left):
    """Half of the double door: mahogany, one long pane, a brass bar one leans on."""
    x0, x1, y0, y1, z = a+(.07 if left else .0015), b-(.0015 if left else .07), .012, DOORH-.075, -.12
    m = (x0+x1)/2
    q = rect(m, .30, x1-x0-.24, y1-.44)
    with k.leaf(name, x0 if left else x1, 0, z, 92. if left else -92.) as i:
        for turn in (0, 180):
            with k.at(m, 0, z, turn=turn):
                w = (x1-x0)/2
                k.plate([(-w, y0), (w, y0), (w, y1), (-w, y1)], [q.moved(-m)], 0, .026, MAHOG, edge=turn == 0)
                k.box(-w+.02, .04, .026, w-.02, .25, .031, BRASS, 'b')
                x = (w-.17)*(1 if (turn == 0) == left else -1)
                k.tube([(x, .86, .026), (x, .90, .075), (x, 1.42, .075), (x, 1.46, .026)], .013, BRASS, 8)
        with k.of(group=f'pane{i}', dark=True, shade=False):
            k.rect(q.lo[0], q.lo[1], q.hi[0], q.hi[1], z, 'glass', uv=[(0, 0), (q.w, 0), (q.w, q.h), (0, q.h)])
    k.window(x0, y0, x1, y1, z-.02, i, .85)


def board(k):
    """The name over the door, lit from two arms of brass. The canopy on its columns before it is the city's own (modern.grand)."""
    with k.of(group=FRONT):
        k.box(-1.50, 2.62, 0, 1.50, 3.00, .07, IRON, 'b', bevel=.01)
        k.picture('gr_sign', -1.44, 2.655, 1.44, 2.965, .0715, None, LIT)
        for x in (-1.0, 1.0):
            k.tube([(x, 3.02, .05), (x, 3.16, .16), (x, 3.12, .30)], .011, BRASS, 6)
            k.lathe([(.055, 3.04), (.050, 3.10), (.012, 3.14)], 12, BRASS, (x, 0, .30), cap=False)
    for x in (-1.9, 0, 1.9):                                 # and what falls on the steps from under the canopy
        k.lamp(x, 2.55, 1.6, times(BULB, 1.15), .08)


# ---------------------------------------------------------------------------------------------------- the shell
def shell(k):
    x0, x1, zf = -W/2, W/2, -WALL
    k.marks.update(height=HIGH, ceiling=HIGH)
    # ---- marble cornerwise, a plain field round it, the runner to the stairs; carpet in the lounge
    with k.papered('gr_marble', 2.4, 0xFFFFFFFF, True):
        k.floor(x0+.45, BACK+.45, COL-.35, zf-.45, 0, None)
    with k.papered('gr_border', 1.6, 0xFFFFFFFF, True):
        for a in ((x0, BACK, x0+.45, zf), (x0+.45, zf-.45, COL+.35, zf), (x0+.45, BACK, COL+.35, BACK+.45), (COL-.35, BACK+.45, COL+.35, zf-.45), (-1.9, -WALL-D, 1.9, BACK)):
            k.floor(*a, 0, None)
    a, b, c, d = x0+.45, BACK+.45, COL-.35, zf-.45
    k.boxes([(a-.02, 0, b-.02, a, .002, d+.02), (c, 0, b-.02, c+.02, .002, d+.02), (a, 0, d, c, .002, d+.02), (a, 0, b-.02, c, .002, b)], BRASS, 'd')
    with k.papered('gr_carpet', 1.1):
        k.floor(COL+.35, BACK, x1, zf, .012, None)
        k.floor(-1.05, BACK+.02, 1.05, zf-.62, .010, None)
    k.boxes([(sx*1.05-.02, 0, BACK+.02, sx*1.05+.02, .014, zf-.62) for sx in (-1, 1)], ('cloth', rgb(170, 124, 60)), 'd')
    k.box(-1.02, 0, zf-.60, 1.02, .012, zf-.02, ('cloth', rgb(66, 56, 50)), 'd')
    k.tread((x0, 0, MID), (x1, 0, MID), D/2+.2)
    ceiling(k, x0, x1, zf)
    # ---- walls: marble to the hip, panels with a gilt line; silk where tea is taken
    door, side, fan, bays = openings()
    flip = [Hole(q.p[::-1]*(-1, 1)) for q in (door, *side, fan, *bays)]
    with k.at(0, 0, zf, turn=180):
        k.plate([(-W/2, 0), (W/2, 0), (W/2, HIGH), (-W/2, HIGH)], flip, -.1, 0, CREAM, reveal=IVORY)
        for q in flip[4:]:
            k.around(q, .10, 0, .035, GILT)
        for a, b in ((-W/2, -2.45), (2.45, W/2)):
            k.box(a, 0, 0, b, .22, .05, STONE, 'b', bevel=.01)
    end = MID-BACK                                           # how far the side walls are seen
    with k.against('left'):
        k.rect(-D/2, 0, end, HIGH, 0, CREAM)
        low(k, -D/2, end)
        for a, b in ((-D/2+.2, -6.05), (-3.35, -2.35), (-2.05, -.95)):
            panel(k, a, b)
    with k.against('right'), k.papered('gr_silk', 1.5):
        k.rect(-end, 0, D/2, HIGH, 0, None)
        low(k, -end, D/2)
    way, lift = arch(0, 0, 3.4, 4.1, n=20), hole(-3.95, 0, -2.75, 2.30)
    with k.at(0, 0, BACK):
        k.plate([(-W/2, 0), (W/2, 0), (W/2, HIGH), (-W/2, HIGH)], [way, lift], -.20, 0, CREAM, reveal=IVORY, back=True)
        k.around(way, .24, 0, .07, IVORY)
        k.around(way, .06, .07, .015, GILT)
        for a, b in ((-W/2, -7.15), (-6.05, -4.15), (-2.55, -1.96), (1.96, 6.65), (7.75, W/2)):
            low(k, a, b)
        for a, b in ((-W/2+.25, -7.35), (2.2, COL-.3), (4.95, 6.55), (8.0, W/2-.3)):
            panel(k, a, b)
        plain_door(k, 7.2, WALNUTD, w=.86, h=2.06)
        plain_door(k, -6.6, WALNUTD, w=.86, h=2.06)
    for a, b in ((-W/2, -1.7), (1.7, W/2)):
        k.solid(a, -WALL-D, b, BACK, -.5, HIGH, True)
    alcove(k)
    liftdoor(k, lift)
    for x in (-COL, COL):                                    # the columns
        for z in COLZ:
            k.box(x-.33, 0, z-.33, x+.33, .34, z+.33, STONE, 'd', bevel=.02)
            # eight flat sides each: round shafts have no measured light of their own and go black away from a lamp
            r, y, h = .20, .34, HIGH-.70
            k.lathe([(r*1.36, y), (r*1.42, y+.05), (r*1.24, y+.10), (r*1.28, y+.13), (r*1.06, y+.16), (r*1.03, y+.24), (r*1.02, y+(h-y)*.36), (r*.88, h)], 8, SCAG, (x, 0, z), cap=False, a0=math.pi/8)
            k.lathe([(.18, HIGH-.75), (.235, HIGH-.74), (.225, HIGH-.68), (.245, HIGH-.60), (.32, HIGH-.44), (.33, HIGH-.38)], 8, GILT, (x, 0, z), cap=False, a0=math.pi/8)
            k.box(x-.31, HIGH-.44, z-.31, x+.31, HIGH-.355, z+.31, IVORY, 'u', bevel=.012)
            k.solid(x-.33, z-.33, x+.33, z+.33, 0, HIGH)


def ceiling(k, x0, x1, zf):
    """Lozenges in the fields, beams between the columns, a cornice and a gilt line all round."""
    with k.papered('gr_plaster', 1.05):
        k.floor(x0, BACK, x1, zf, HIGH, None, up=False)
    for x in (-COL, COL):
        k.box(x-.26, HIGH-.36, BACK, x+.26, HIGH, zf, IVORY, 'u', bevel=.03)
        for sx in (-1, 1):
            k.box(x+sx*.26-.03, HIGH-.10, BACK, x+sx*.26+.03, HIGH-.06, zf, GILT, 'u')
    for z in COLZ:
        k.box(-COL, HIGH-.30, z-.22, COL, HIGH, z+.22, IVORY, 'u', bevel=.03)
        k.box(x0, HIGH-.22, z-.16, -COL-.2, HIGH, z+.16, IVORY, 'u', bevel=.02)
        k.box(COL+.2, HIGH-.22, z-.16, x1, HIGH, z+.16, IVORY, 'u', bevel=.02)
    c, y = .15, HIGH-.16
    for q in ((x0, y, BACK, x1, HIGH, BACK+c), (x0, y, zf-c, x1, HIGH, zf), (x0, y, BACK, x0+c, HIGH, zf), (x1-c, y, BACK, x1, HIGH, zf)):
        k.box(*q, IVORY, 'u', bevel=.05)
    for q in ((x0, FRIEZE, BACK, x1, FRIEZE+.05, BACK+.05), (x0, FRIEZE, BACK, x0+.05, FRIEZE+.05, zf), (x1-.05, FRIEZE, BACK, x1, FRIEZE+.05, zf)):
        k.box(*q, GILT)


def low(k, a, b):
    """Marble to the hip, in the frame of a wall."""
    k.box(a, 0, 0, b, .22, .05, STONE, 'b', bevel=.01)
    k.box(a, .22, 0, b, DADO-.06, .028, SCAG, 'bd')
    k.box(a, DADO-.06, 0, b, DADO, .06, STONE, 'b', bevel=.012)


def panel(k, a, b):
    """A field with a gilt line round it, over the marble."""
    y0, y1, t = DADO+.20, FRIEZE-.22, .026
    k.boxes([(a, y0, 0, b, y0+t, .018), (a, y1-t, 0, b, y1, .018), (a, y0+t, 0, a+t, y1-t, .018), (b-t, y0+t, 0, b, y1-t, .018)], GILT, 'b')


OAK = ('oak', rgb(232, 192, 152), SHINY)
PEARL = ('gloss', rgb(235, 224, 197), SHINY)
GO, RISE = .26, .17
REAR, RETURN, LOBBY = -17.20, -15.12, -13.60
HALF, CROWN = 2.26, 6.20


def flight(k, count, w, runner):
    """At the first riser, facing the hall. The bottom rod sits just above the carpet."""
    for i in range(count):
        z, y = -i*GO, (i+1)*RISE
        k.box(-w, 0, z-GO, w, y-.038, z, OAK, 'bdu')
        k.box(-w, y-.038, z-GO, w, y, z+.018, OAK, 'b')
        with k.papered('gr_carpet', 1.1):
            k.rect(-runner, y-RISE+.006, runner, y+.009, z+.026, None)
            k.floor(-runner, z-GO+.026, runner, z+.026, y+.009, None)
        for s in (-1, 1):
            a = runner*s
            k.box(a-.015, y-RISE+.007, z+.017, a+.015, y+.011, z+.028, ('cloth', rgb(207, 161, 85)), 'b')
            k.box(a-.015, y, z-GO+.026, a+.015, y+.011, z+.026, ('cloth', rgb(207, 161, 85)), 'd')
            k.box(min(a, a+s*.024), y-RISE+.008, z, max(a, a+s*.024), y, z+.018, OAK)
            k.box(a+s*.052-.019, y-RISE, z+.014, a+s*.052+.019, y-RISE+.046, z+.062, BRASS)
        k.tube([(-runner-.09, y-RISE+.026, z+.044), (runner+.09, y-RISE+.026, z+.044)], .012, BRASS, 8)
    end, top = -GO*count, RISE*count
    with k.of(dark=True):
        for s in (-1, 1):
            x = s*(w-.065)
            k.bars([(x, .055, 0)], [(x, top+.055, end)], .132, OAK, .22, caps=True)
            k.bars([(x, .196, 0)], [(x, top+.196, end)], .14, BRASS, .014, caps=True)
            for z, y in ((.089, 0), (end, top)):
                with k.at(x, y, z):
                    things_grand.stair_post(k)
            k.tube([(x, .922, .089), (x, .922, 0), (x, top+.922, end)], .051, WALNUT, 12)
            k.tube([(x, .87, 0), (x, top+.87, end)], .016, BRASS, 8)
            for i in range(count):
                z, y = -(i+.5)*GO, (i+.5)*RISE
                k.lathe([(.032, .18), (.032, .27), (.022, .29), (.017, .50), (.032, .58),
                         (.021, .65), (.018, .74), (.032, .77), (.032, .89)], 8, OAK, (x, y, z))
                k.lathe([(.024, .52), (.038, .58), (.027, .617)], 8, GILT, (x, y, z), cap=False)


def field(k, a, b, lo, hi):
    """The mitred frame, seen from the room."""
    for inset, thick, depth, m in ((0, .047, .035, PEARL), (.06, .015, .021, GILT)):
        x, y, r, t = a+inset, lo+inset, b-inset, hi-inset
        k.boxes([(x, y, 0, r, y+thick, depth), (x, t-thick, 0, r, t, depth),
                 (x, y+thick, 0, x+thick, t-thick, depth), (r-thick, y+thick, 0, r, t-thick, depth)], m, 'b')


def lining(k, a, b, y=0, top=CROWN):
    with k.papered('gr_silk', 1.5):
        k.rect(a, y, b, top, 0, None)
    k.box(a, y, 0, b, y+.90, .025, OAK, 'bd')
    for h, t, d, m in ((.0, .13, .067, WALNUT), (.86, .06, .062, WALNUT), (.92, .019, .071, GILT),
                        (.94, .035, .081, OAK), (top-y-.24, .035, .035, GILT), (top-y-.15, .15, .14, PEARL)):
        k.box(a, y+h, 0, b, y+h+t, d, m, 'b')
    n = max(1, round((b-a)/.78))
    for x in np.linspace(a, b, n+1)[:-1]:
        k.box(x+.056, y+.19, .025, x+(b-a)/n-.056, y+.80, .047, WALNUT, 'b')


def numbered(k, number):
    plain_door(k, 0, OAK, w=.91, h=2.19, frame_m=PEARL)
    k.box(-.143, 1.475, .019, .143, 1.635, .034, IRON)
    with k.of(dark=True):
        k.letters(str(number), 0, 1.515, .034, .081, GILT, deep=.006)


def passage(k):
    """The west corridor. In this frame +z is towards the landing."""
    h = (RETURN-REAR)/2
    with k.at(-HALF, 7*RISE, REAR+h, turn=90):
        with k.papered('gr_carpet', 1.1):
            k.floor(-h, -5.0, h, 0, .008, None)
        k.floor(-h, -5.0, h, 0, 3.0, CREAM, up=False)
        for s in (-1, 1):
            with k.at(s*h, 0, -2.5, turn=-90*s):
                k.rect(-2.5, 0, 2.5, 3., 0, CREAM)
                for x in (-1.28, 1.28):
                    with k.at(x, 0, 0):
                        numbered(k, (103 if s < 0 else 102)+int(x > 0)*2)
                k.put('gr_bracket', 0, 2., 0)
                k.lamp(0, 2.1, .24, times(BULB, .91), .10)
        with k.at(0, 0, -5.):
            k.rect(-h, 0, h, 3., 0, CREAM)
            numbered(k, 106)
            k.lamp(0, 2.52, .73, times(BULB, 1.15), .08)
        for x in (-h+.055, 0, h-.055):
            k.box(x-.055, .008, -.055, x+.055, 3., .045, WALNUT)
        for y, t in ((.008, .27), (.85, .065), (2.24, .115), (2.90, .10)):
            k.box(-h, y, -.043, h, y+t, .041, OAK)
        for s in (-1, 1):
            x = .123*s
            k.tube([(x, .98, .0), (x, .98, .103), (x, 1.39, .103), (x, 1.39, .0)], .014, BRASS, 8)
            k.box(s*.50-.012, 2.35, -.025, s*.50+.012, 2.90, .025, GILT)
        with k.of(group=GLASS, dark=True, shade=False):
            k.rect(-h, .24, h, 2.93, 0, 'glass', uv=[(0, 0), (2*h, 0), (2*h, 2.69), (0, 2.69)])
        with k.papered('gr_silk', 1.5):
            k.rect(-h, 3., h, CROWN-7*RISE, 0, None)
        field(k, -h+.1, h-.1, 3.15, 4.85)


def stair_hall(k):
    top, upper = 7*RISE, 19*RISE
    mid, span = (REAR+RETURN)/2, (RETURN-REAR)/2
    # The arch has a room side too, all the way to the coffer over the stair.
    with k.at(0, 0, LOBBY, turn=180):
        k.rect(-HALF, HIGH, HALF, CROWN, 0, CREAM)
        k.around(arch(0, 0, 3.4, 4.1, n=20), .12, 0, .044, GILT)
        k.box(-HALF, 5.96, 0, HALF, CROWN, .17, PEARL, 'bu')
    for s in (-1, 1):
        with k.at(s*HALF, 0, (RETURN+LOBBY)/2, turn=-90*s):
            lining(k, -.76, .76)
            field(k, -.66, .66, 1.15, 5.80)
            k.put('gr_bracket', 0, 2.39, 0)
            k.lamp(0, 2.52, .31, times(BULB, .79), .12)
        a, b = sorted((s*1.645, s*HALF))
        k.floor(a, RETURN, b, LOBBY, .003, OAK)
    with k.at(0, 0, RETURN+7*GO):
        flight(k, 7, 1.645, 1.05)
    k.box(-HALF, 0, REAR, HALF, top, RETURN, OAK, 'bdlr')
    # The existing solid walls of the house close off both wings and the back of the landing.
    for i in range(7):
        z, y = RETURN+(6.5-i)*GO, (i+1)*RISE+.009
        k.tread((-1.645, y, z), (1.645, y, z), GO/2, y)
    k.tread((-1.7, top+.009, (RETURN-WALL-D)/2), (1.7, top+.009, (RETURN-WALL-D)/2), (RETURN+WALL+D)/2, top+.009)
    with k.papered('gr_carpet', 1.1):
        k.floor(-HALF, REAR, HALF, RETURN+.026, top+.009, None)
    with k.at(0, top, REAR):
        q = rect(-.55, .60, 1.90, 2.28)
        with k.papered('gr_silk', 1.5):
            k.plate([(-HALF, 0), (HALF, 0), (HALF, CROWN-top), (-HALF, CROWN-top)], [q], -.24, 0, None, reveal=PEARL)
        k.around(q, .13, 0, .074, PEARL)
        k.around(q, .031, .074, .025, GILT)
        k.box(-1.72, .49, 0, .62, .60, .18, PEARL, 'b', bevel=.014)
        k.picture('gr_glass', -1.50, .60, .40, 2.88, -.24, rgb(127, 133, 142), LIT)
        for x in (-1.50, -.55, .40):
            k.box(x-.018, .60, -.24, x+.018, 2.88, -.175, IRON, 'b')
        k.lamp(-.74, 1.47, .21, (.50, 1.2, 1.65), .29, (.23, -.48, 1), .05, .77)
        k.lamp(-.18, 2.55, .18, (1.47, .86, .31), .28, (0, -.6, 1), .1, .81)
        k.box(-HALF, 0, 0, HALF, .44, .04, OAK, 'bd')
        k.box(-HALF, .44, 0, HALF, .47, .066, GILT, 'b')
        for i in range(6):
            x = (i-2.5)*.72
            k.box(x-.32, .07, .04, x+.32, .38, .057, WALNUT, 'b')
        field(k, -2.13, 2.13, 3.16, 4.71)
        field(k, .74, 2.09, .58, 2.99)
        mirror(k, 1.415, 1.11, .90, 1.48)
        with k.at(1.415, .009, .024):
            things_grand.stair_table(k)
            k.lamp(.31, 1.21, .33, times(BULB, .58), .10)
        k.box(-HALF, 4.82, 0, HALF, CROWN-top, .16, PEARL, 'bu')
    passage(k)
    end = HALF+12*GO
    with k.at(HALF, top, mid, turn=-90):
        flight(k, 12, .95, .66)
    for z, turn in ((RETURN, 180), (REAR, 0)):
        with k.at((HALF+7)/2, 0, z, turn=turn):
            with k.papered('gr_silk', 1.5):
                k.rect(-2.37, top, 2.37, CROWN, 0, None)
            k.box(-2.37, 6.04, 0, 2.37, CROWN, .14, PEARL, 'bu')
            for i in range(4):
                x = (i-1.5)*1.15*(1 if not turn else -1)
                field(k, x-.51, x+.51, min(2.31+i*.71, 3.49), 5.88)
    with k.at(7, upper, mid, turn=-90):
        k.rect(-span, 0, span, CROWN-upper, 0, CREAM)
        numbered(k, 201)
        k.lamp(0, 2.5, .83, times(BULB, 1.85), .16)
    for i in range(12):
        x = HALF+i*GO
        for z in (REAR, RETURN-.09):
            k.box(x, top, z, x+GO, top+(i+1)*RISE, z+.09, OAK, 'dr')
    k.box(end, top, REAR, 7, upper, RETURN, OAK, 'bdfr')
    with k.papered('gr_carpet', 1.1):
        k.floor(end-.026, REAR, 7, RETURN, upper+.009, None)
    k.lamp(3.56, 4.20, mid, times(BULB, 2.5), .21)
    k.put('gr_chandelier', 3.56, CROWN, mid, scale=.67)
    with k.papered('gr_plaster', 1.05):
        k.floor(-HALF, REAR, HALF, LOBBY, CROWN, None, up=False)
        k.floor(HALF, REAR, 7, RETURN, CROWN, None, up=False)
    k.tube([(0, CROWN, -15.22), (0, 4.91, -15.22)], .015, BRASS, 8)
    k.put('gr_chandelier', 0, 4.91, -15.22, scale=.78)
    k.lamp(0, 4.1, -15.22, times(BULB, 4.5), .31)
    k.marks['top'] = 6.25


def alcove(k):
    stair_hall(k)
    for sx in (-1, 1):
        k.put('gr_post', sx*1.28, 0, BACK+.62)
    k.tube([(-1.28+2.56*t, .90-.20*math.sin(math.pi*t), BACK+.62) for t in np.linspace(0, 1, 15)], .020, ('cloth', rgb(136, 28, 40)), 8)
    with k.at(0, .56, BACK+.642):
        k.picture('gr_rope_sign', -.17, -.005, .17, .165, .002)
        k.box(-.172, -.007, -.006, .172, .167, 0, BRASS)
    k.solid(-1.7, BACK-.2, 1.7, BACK+.70, 0, 1.0)
    k.use('gr_rope', 0, .9, BACK+.95, 1.0)


def liftdoor(k, q):
    """A cage of brass in a frame of walnut. The arrow over it moves (city_rooms_grand.cpp)."""
    w, h = q.w/2, q.hi[1]
    with k.at((q.lo[0]+q.hi[0])/2, 0, BACK):
        k.box(-w-.16, 0, 0, -w, h+.16, .06, WALNUTD, 'b', bevel=.012)
        k.box(w, 0, 0, w+.16, h+.16, .06, WALNUTD, 'b', bevel=.012)
        k.box(-w-.22, h, 0, w+.22, h+.18, .08, WALNUTD, 'b', bevel=.014)
        k.rect(-w, -.3, w, h, -.90, ('stucco', rgb(52, 46, 42)))   # the shaft: dark, with two cables
        for sx in (-1, 1):
            with k.at(sx*w, 0, -.55, turn=-90*sx):
                k.rect(-.36, -.3, .36, h, 0, ('stucco', rgb(66, 58, 52)))
        k.floor(-w, -.90, w, -.20, -.30, ('stucco', rgb(30, 28, 28)))
        k.floor(-w, -.90, w, -.20, h, ('stucco', rgb(30, 28, 28)), up=False)
        for x, z in ((.12, -.5), (-.10, -.62)):
            k.tube([(x, -.3, z), (x, h, z)], .012, IRON, 5)
        n, m = 8, 7                                           # the gate, drawn across
        at = [-w+.03+(2*w-.06)*i/n for i in range(n+1)]
        k.boxes([(a-.009, .02, -.07, a+.009, h-.02, -.05) for a in at], BRASS)
        lo, hi = [], []
        for j in range(m):
            y0, y1 = .12+j*(h-.34)/m, .12+(j+1)*(h-.34)/m
            for a, b in zip(at, at[1:]):
                lo += [(a, y0, -.06), (a, y1, -.06)]
                hi += [(b, y1, -.06), (b, y0, -.06)]
        k.bars(lo, hi, .007, BRASS)
        k.picture('gr_dial', -.40, h+.24, .40, h+.68, .02)
        k.box(-.42, h+.22, 0, .42, h+.24, .05, WALNUTD, 'b')
        k.mark('gr_arrow', 0, h+.29, .028)
        k.box(w+.05, 1.02, .06, w+.11, 1.20, .075, BRASS)
        k.use('gr_lift', 0, 1.1, .45, 1.0)
    k.solid(q.lo[0], BACK-.2, q.hi[0], BACK, 0, HIGH, True)


# ---------------------------------------------------------------------------------------------------- the desk
def desk(k, r):
    """Green marble on walnut, along the left; behind it the keys, a hook for every room and one too many."""
    x, za, zb = -7.55, -6.30, -11.30                          # its front, towards the hall; from the street inwards
    l, m = za-zb, (za+zb)/2
    with k.at(x, 0, m, turn=90):                              # x along it, away from the street; +z to the guests
        k.box(-l/2, .12, -.62, l/2, 1.06, 0, WALNUT, 'd')
        k.box(-l/2-.02, 0, -.60, l/2+.02, .12, -.03, ('gloss', rgb(30, 26, 26)), 'd')
        n = 6
        for i in range(n):                                   # panels with a gilt line
            a, b = -l/2+l*i/n+.07, -l/2+l*(i+1)/n-.07
            k.box(a, .22, 0, b, .94, .018, WALNUTD, 'b', bevel=.012)
            a, b = a+.06, b-.06
            k.boxes([(a, .28, .018, b, .292, .024), (a, .868, .018, b, .88, .024), (a, .292, .018, a+.012, .868, .024), (b-.012, .292, .018, b, .868, .024)], GILT, 'b')
        k.box(-l/2-.06, 1.06, -.68, l/2+.06, 1.10, .07, ('gloss', rgb(44, 78, 66), SHINY), bevel=.012)
        for i in range(8):
            a, w = -l/2-.05+(l+.1)*i/8, (l+.1)/8
            k.lying('gr_marble_top', a, -.67, a+w, .06, 1.102, flags=SHINY, turn=(i*2) % 4)      # two millimetres, or it flickers
        k.solid(-l/2-.06, -.68, l/2+.06, .07, 0, 1.10)
        for a in (-1.55, 1.55):
            k.put('gr_lampdesk', a, 1.102, -.30)
            k.lamp(a, 1.40, -.30, times(BULB, .42), .09)
        k.mark('gr_bell', -.62, 1.102, -.08)
        k.put('gr_bell', -.62, 1.102, -.08)
        k.use('gr_bell', -.62, 1.15, .12, .95)
        with k.at(.12, 1.115, .02, tilt=-81):                 # the register, on a slope
            k.box(-.30, -.01, -.02, .30, .41, 0, ('cloth', rgb(98, 28, 34)))
            k.picture('gr_register', -.29, 0, .29, .40, .003)
        k.mark('gr_book', .12, 1.13, -.18)
        k.use('gr_book', .16, 1.15, .14, .95)
        k.put('telephone', 1.02, 1.102, -.42, 200, tint=rgb(238, 230, 208))
        k.put('gr_key', -.30, 1.118, -.10, 60, 90)
        k.seat('work', -.62, -1.02, 0, 'ActTalk', post='desk')
        k.seat('serve', .80, -1.02, 0, 'ActWork', post='desk')
        k.seat('queue', -.15, .72, 180, 'ActWait')
        k.seat('queue', .95, .78, 180, 'ActWait')
        k.use('h_gr_room', .5, 1.1, -.9, 3.2)
    with k.at(-W/2, 0, m, turn=90):                           # the keys
        a, b, y0, y1, cols, rows = -1.9, 1.9, 1.16, 2.92, 14, 5
        k.box(a-.10, y0-.10, 0, b+.10, y1+.12, .05, WALNUTD, 'b', bevel=.012)
        k.boxes([(a+(b-a)*i/cols-.008, y0, .05, a+(b-a)*i/cols+.008, y1, .26) for i in range(cols+1)], WALNUT, 'b')
        k.boxes([(a-.008, y0+(y1-y0)*j/rows-.008, .05, b+.008, y0+(y1-y0)*j/rows+.008, .26) for j in range(rows+1)], WALNUT, 'b')
        for j in range(rows):
            for i in range(cols):
                x, y = a+(b-a)*(i+.5)/cols, y0+(y1-y0)*(j+1)/rows
                if r.random() < .52:
                    k.put('gr_key', x+r.uniform(-.02, .02), y-.035, .235, r.uniform(-20, 20), roll=r.uniform(-6, 6))
                if r.random() < .34:                          # letters, bills, a glove
                    c = (rgb(240, 234, 218), rgb(226, 214, 190), rgb(204, 216, 226))[r.randrange(3)]
                    with k.at(x, y-(y1-y0)/rows+.009, .15, turn=r.uniform(-16, 16)):
                        k.box(-.075, 0, -.05, .075, .006+.010*r.random(), .05, ('gloss', c))
        k.box(a-.14, y1+.12, 0, b+.14, y1+.20, .30, WALNUTD, 'b', bevel=.02)
        k.box(-2.3, 0, 0, 2.3, .86, .42, WALNUT, 'bd', bevel=.012)        # a cupboard for what guests leave behind
        k.box(-2.34, .86, 0, 2.34, .90, .45, WALNUTD, 'b', bevel=.01)
        k.solid(-2.34, 0, 2.34, .45, 0, .95)
        k.put('gr_hatbox', -1.4, .90, .20, tint=rgb(214, 196, 160))
        k.put('gr_hatbox', 1.2, .90, .20, tint=rgb(150, 178, 190))
        k.lamp(0, 3.12, .60, times(BULB, .55), .1, (0, -.7, -.7), 0, .6)
        k.box(2.42, 1.42, 0, 2.86, 2.00, .02, WALNUTD, 'b', bevel=.008)
        k.picture('gr_tariff', 2.45, 1.45, 2.83, 1.97, .0215)


# ---------------------------------------------------------------------------------------------------- by the fire, by the door
def hall(k, r):
    with k.at(0, 0, -5.45):                                   # flowers on a round table
        k.lathe([(.62, .74), (.64, .76), (.62, .785), (0, .786)], 40, WALNUT, cap=False)
        k.lathe([(.60, .66), (.60, .74)], 40, WALNUTD, cap=False)
        k.lathe([(.07, .16), (.05, .30), (.09, .44), (.05, .58), (.16, .67)], 18, WALNUTD, cap=False)
        for i in range(3):
            c, s = math.cos(math.tau*i/3+.5), math.sin(math.tau*i/3+.5)
            k.tube([(.05*c, .20, .05*s), (.26*c, .14, .26*s), (.42*c, .03, .42*s)], [.045, .034, .026], WALNUTD, 8)
        k.put('gr_flowers', 0, .787, 0)
        k.drum(0, 0, .66, 0, 1.9)
    for z in (-5.45, -9.25):
        k.put('gr_chandelier', 0, HIGH-.02, z)
        k.lamp(0, HIGH-1.05, z, times(BULB, 5.2), .30)
    for x, z in ((-7.6, -3.4), (-7.6, -9.2), (7.6, -1.95), (7.6, -5.45), (7.6, -9.25)):
        k.put('gr_chandelier', x, HIGH-.02, z, scale=.62)
        k.lamp(x, HIGH-.70, z, times(BULB, 2.7), .22)
    for x in (-COL, COL):
        for z in COLZ[:2]:
            for sx in (-1, 1):
                with k.at(x+sx*.195, 2.35, z, turn=90*sx):
                    k.put('gr_bracket', 0, 0, 0)
                    k.lamp(0, .14, .16, times(BULB, .26), .06)
    with k.at(-W/2, 0, FIRE, turn=90):
        fire(k)
        k.box(-.62, 1.62, 0, .62, 3.16, .10, WALNUTD, 'b', bevel=.012)
        k.boxes([(-.58, 1.66, .10, .58, 1.76, .125), (-.58, 3.06, .10, .58, 3.12, .125), (-.58, 1.76, .10, -.52, 3.06, .125), (.52, 1.76, .10, .58, 3.06, .125)], GILT, 'b')
        k.picture('gr_founder', -.52, 1.76, .52, 3.06, .106)
        k.picture('gr_founder_plate', -.20, 1.67, .20, 1.752, .127)
        k.mark('gr_founder', 0, 2.42, .106)
        k.use('gr_founder', 0, 1.6, 1.25, 1.2)
        k.lamp(0, 3.42, .55, times(BULB, .30), .05, (0, -.75, -.6), .1, .6)
    k.put('gr_sofa', -7.30, 0, FIRE, -90)                     # its back to the hall
    k.solid(-7.72, FIRE-.97, -6.88, FIRE+.97, 0, .75)
    k.seat('table', -7.42, FIRE+.42, -90, 'ActSitRead', .02, 1, (-8.05, FIRE+.42))
    k.seat('table', -7.42, FIRE-.42, -90, 'ActSitTalk', .02, 1, (-8.05, FIRE-.42))
    k.put('gr_low', -8.62, 0, FIRE, 90)
    k.solid(-8.92, FIRE-.48, -8.32, FIRE+.48, 0, .44)
    k.put('magazine', -8.62, .432, FIRE+.20, 70)
    k.put('ashtray', -8.56, .432, FIRE-.27)
    for z, t, table in ((FIRE+1.62, 150, 2), (FIRE-1.62, 30, 3)):
        k.put('wing_chair', -9.25, 0, z, t)
        k.solid(-9.62, z-.38, -8.88, z+.38, 0, 1.0)
        k.seat('table', -9.22, z, t, 'ActSitRead' if table == 2 else 'ActSit', .02, table, (-8.62, z+(-.5 if table == 2 else .5)))
    k.put('gr_paperrack', -6.1, 0, -1.05, 180)
    k.solid(-6.46, -1.30, -5.74, -.86, 0, 1.1)
    k.seat('browse', -6.1, -1.85, 0, 'ActBrowse')
    k.use('gr_papers', -6.1, 1.0, -1.45, 1.0)
    # ---- the clock beside the arch, the events board, the luggage
    with k.at(2.98, 0, BACK+.19):
        k.put('gr_longcase', 0, 0, 0)
        k.mark('gr_clock', 0, 1.91, .134)
        k.mark('gr_pend', 0, 1.46, .110)
        k.solid(-.29, -.19, .29, .19, 0, 2.3)
        k.use('gr_clock', 0, 1.4, .62, 1.0)
    with k.at(-2.15, 0, BACK+.52, turn=-12):
        k.box(-.38, 0, -.14, .38, .03, .14, BRASS, bevel=.008)
        k.tube([(0, .03, 0), (0, .62, 0)], .018, BRASS, 8)
        k.box(-.36, .62, -.02, .36, 1.64, .012, BRASS, bevel=.006)
        k.picture('gr_events', -.345, .635, .345, 1.625, .0135)
        k.solid(-.38, -.14, .38, .14, 0, 1.6)
        k.mark('gr_events', 0, 1.13, .014)
        k.use('gr_events', 0, 1.1, .5, .9)
    x, z = -3.35, -1.30
    k.put('gr_trolley', x, 0, z, 90)
    k.solid(x-.35, z-.62, x+.35, z+.62, 0, 1.7)
    for dz, t, c in ((.28, -2, rgb(92, 66, 46)), (.05, 2, rgb(44, 62, 84)), (-.18, 0, rgb(120, 44, 40))):       # side by side, not one inside the other
        k.put('gr_case', x, .246, z+dz, t, tint=c)
    k.put('gr_hatbox', x, .68, z+.08, tint=rgb(196, 160, 120))
    k.put('gr_case', x+.27, 0, z-.95, 12, tint=rgb(70, 80, 60))
    k.seat('serve', -2.30, -1.95, 40, 'ActWait', post='porter')
    k.seat('stand', 2.55, -2.35, 200, 'ActTalk')
    k.seat('stand', 3.20, -2.75, 290, 'ActListen')
    for x, z, q in ((-5.15, -12.75, .85), (3.40, -1.05, .72), (-9.70, -12.6, .9)):       # none through a wall, least of all into the street
        k.put('gr_palm', x, 0, z, r.uniform(0, 360), scale=q)
        k.drum(x, z, .27, 0, 1.0)


def fire(k):
    """White marble, 1868; gas since 1931, and proud of the flicker."""
    w, h, ox, oy = .98, 1.22, .52, .86
    for a, b, y in ((-w, -ox, 0), (ox, w, 0), (-w, w, oy)):
        k.box(a, y, 0, b, h, .24, STONE, 'b', bevel=.014)
    k.box(-w-.10, h, 0, w+.10, h+.07, .36, STONE, 'b', bevel=.016)
    k.rect(-ox, 0, ox, oy, .03, ('gloss', rgb(24, 22, 22)))
    for s in (-1, 1):
        k.lathe([(.055, .10), (.048, .16), (.044, .90), (.060, 1.0), (.066, 1.08)], 14, SCAG, (s*.76, 0, .27), cap=False)
        k.box(s*.76-.09, 0, .18, s*.76+.09, .10, .36, STONE, 'd', bevel=.01)
        with k.at(s*ox, 0, .13, turn=-90*s):
            k.rect(-.11, 0, .11, oy, .001, ('gloss', rgb(60, 88, 78), SHINY))
        k.put('gr_lampdesk', s*.82, h+.07, .18, scale=.8)
    k.box(-.40, .10, .05, .40, .24, .20, IRON, bevel=.01)
    r = Random(8)
    for i in range(14):
        k.box(-.36+i*.052, .22, .08+.04*r.random(), -.32+i*.052, .27+.03*r.random(), .16, ('stucco', rgb(255, 132, 44), LIT))
    k.lamp(0, .36, .34, (1.35, .52, .14), .16)
    k.box(-1.0, 0, .36, 1.0, .05, .70, STONE, 'd', bevel=.008)
    k.boxes([(-1.0, .05, .68, 1.0, .09, .70), (-1.0, .05, .36, -.98, .09, .68), (.98, .05, .36, 1.0, .09, .68)], BRASS, 'd')
    k.solid(-w-.1, 0, w+.1, .70, 0, 1.25)
    k.mark('fire', 0, .3, .2)


# ---------------------------------------------------------------------------------------------------- tea
def lounge(k, r):
    """Six tables, tubs of sea green, palms between them, a piano for whoever dares."""
    y = .012                                                  # on the carpet
    for i, (x, z) in enumerate(TABLES):
        k.put('gr_table', x, y, z)
        k.drum(x, z, .43, 0, .75)
        for j, (a, d) in enumerate(((-90, .82), (90, .82)) if i % 2 else ((-100, .82), (20, .84), (130, .84))):
            t, u = math.radians(a), math.radians(a+62)
            cx, cz = x+d*math.sin(t), z+d*math.cos(t)
            k.put('gr_tub', cx, y, cz, a+180)
            k.drum(cx, cz, .30, 0, .78)
            if (i, j) != (2, 1):                              # that chair is hers
                k.seat('table', x+(d-.04)*math.sin(t), z+(d-.04)*math.cos(t), a+180, ('ActSitTalk', 'ActSit', 'ActSitRead')[(i+j) % 3], 0, 10+i, (cx+.62*math.sin(u), cz+.62*math.cos(u)),
                       cup=(x+.24*math.sin(t+.35), .744, z+.24*math.cos(t+.35)))
            if i != 2:
                k.put('gr_cup', x+.24*math.sin(t-.2), .743, z+.24*math.cos(t-.2), a+40)
        if i in (0, 3, 4):
            k.put('gr_stand', x-.03, .743, z+.04, 30*i)
        if i in (1, 5):
            k.put('ck_vase', x+.05, .743, z-.02, 50*i)
        if i != 2:
            k.put('gr_pot', x+(.13 if i % 2 else -.17), .743, z-.17, 70*i)
    x, z = TABLES[2]                                          # the table kept for whoever comes in from the street
    k.put('ck_vase', x+.05, .743, z-.02, 100)
    k.mark('gr_mine', x, .743, z)
    k.use('gr_sit', x, .8, z, 1.35)
    for za, zb in ((-3.95, -6.95), (-7.75, -10.75)):          # planters with ferns between the columns, so that one is alone and seen
        l = za-zb
        with k.at(COL, 0, (za+zb)/2, turn=90):
            k.box(-l/2, 0, -.20, l/2, .62, .20, WALNUT, 'd', bevel=.012)
            k.box(-l/2-.02, .60, -.22, l/2+.02, .65, .22, WALNUTD, 'd', bevel=.01)
            k.box(-l/2, 0, -.215, l/2, .10, .215, BRASS, 'd')
            k.floor(-l/2+.03, -.17, l/2-.03, .17, .652, 'soil')
            for i in range(5):
                k.put('gr_fern', -l/2+l*(i+.5)/5, .64, r.uniform(-.03, .03), r.uniform(0, 360), scale=r.uniform(.9, 1.15))
            k.solid(-l/2, -.22, l/2, .22, 0, .95)
    k.put('gr_piano', 8.75, y, -11.55, -18)
    k.solid(7.85, -12.95, 9.75, -10.85, 0, 1.0)
    k.put('gr_pianostool', 8.42, y, -10.52, -18)
    k.solid(8.06, -10.74, 8.78, -10.30, 0, .5)
    k.mark('keys', 8.571, .775, -10.998, -18)                 # the same piece as in the arch (city_rooms_t.cpp)
    k.use('piano', 8.42, .9, -10.30, 1.0)
    k.seat('stand', 7.35, -10.25, 130, 'ActListen')
    with k.at(5.65, 0, -10.15, turn=100):                     # the cake trolley
        k.put('gr_trolleycake', 0, y, 0)
        k.solid(-.45, -.28, .53, .28, 0, .95)
        for n, x, h in (('ck_victoria', -.26, .84), ('ck_choc', .0, .84), ('ck_lemon', .291, .835), ('ck_scones', -.2, .34), ('ck_eclairs', .16, .34)):
            k.put(n, x, h, 0, 40*x)
    with k.at(6.0, 0, BACK+.30):                              # the sideboard: urn, cups, a pot kept warm
        k.box(-.82, .10, -.24, .52, .88, .22, WALNUT, 'd', bevel=.012)
        k.box(-.86, .88, -.27, .56, .92, .26, WALNUTD, bevel=.012)
        k.box(-.80, 0, -.22, .50, .10, .18, IRON, 'd')
        k.solid(-.86, -.30, .56, .26, 0, .95)
        k.lathe([(.12, .92), (.13, .95), (.06, 1.0), (.17, 1.10), (.19, 1.26), (.15, 1.40), (.06, 1.46), (.03, 1.52), (.04, 1.56), (0, 1.58)], 22, ('chrome', rgb(236, 234, 228)), (-.42, 0, 0), cap=False)
        k.tube([(-.42, 1.05, .15), (-.42, 1.05, .24), (-.42, 1.0, .25)], .014, BRASS, 7)
        for i in range(8):
            k.put('gr_cup', .02+(i % 4)*.13, .921+(0 if i < 4 else .056), -.08, 20*i)
        k.put('gr_pot', .30, .921, .12, 30)
        k.lamp(0, 2.2, .5, times(BULB, .5), .1)
    k.seat('serve', 5.45, -12.55, 25, 'ActWait', post='waiter')
    k.seat('serve', 7.62, -9.35, 250, 'ActTalk', post='waiter')
    k.use('h_gr_tea', 5.8, 1.1, -12.4, 2.6)
    for x, z, q in ((9.72, -1.05, .72), (9.70, -3.6, .76), (9.70, -9.6, .82)):
        k.put('gr_palm', x, y, z, r.uniform(0, 360), scale=q)
        k.drum(x, z, .27, 0, 1.0)
    with k.against('right'):                                  # looking-glasses that make it twelve tables
        for u in (-3.6, .1, 3.8):
            mirror(k, u, 1.24, 1.5, 2.6)


def mirror(k, x, y, w, h):
    k.box(x-w/2-.08, y-.08, 0, x+w/2+.08, y+h+.08, .035, GILT, 'b', bevel=.014)
    k.box(x-w/2, y, .035, x+w/2, y+h, .038, ('chrome', rgb(214, 220, 218), SHINY), 'b')
    k.lathe([(.10, 0), (.07, .05), (0, .07)], 14, GILT, (x, y+h+.06, .03), cap=False)


# ====================================================================================================
def grand(k):
    r = Random(1868)
    front(k)
    shell(k)
    desk(k, r)
    hall(k, r)
    lounge(k, r)
    k.marks.update(eye=(-1.6, 1.6, -3.4), high=True, name='The Grand Hotel')


PLACES = {'grand_hotel': dict(build=grand, site=partial(sight, 'grand', w=W, d=D, h=HIGH), size=(W, D, HIGH), kind='works', walk='shop', hours=[(4, 28)]*7,
                              spare=('gr_arrow', 'gr_hand_h', 'gr_hand_m', 'gr_pendulum', 'gr_cup', 'gr_pot', 'gr_stand'))}
