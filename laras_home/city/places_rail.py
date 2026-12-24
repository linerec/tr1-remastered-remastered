"""The post office, and what Kingsmere Central has behind its two wings: the booking hall and the Refreshment Room.

The post office: red brick over limestone, 1886, four bays. Two doors, of which one has always been the other one. Inside a hall
of terrazzo and oxblood tiles, two writing desks between three columns, the long counter behind glass, a corner for parcels,
a wall of brass boxes; warm globes for the public and the Ministry's tubes for the clerks.
"""
import math
from functools import partial
from random import Random

import numpy as np
from shapely.geometry import box

import paint_rail  # noqa: F401
import things_rail  # noqa: F401
from kit import Hole, arch, rect, rgb
from places_a import walling
from places_d import lining, shaped_window, times
from sightsof import sight
from room_kit import FRONT, GLASS, LIT, ROOM, SHINY, WALL
from room_parts import door_frame, door_leaf, frame, front_wall, hole, panels, plain_door, radiator, rail, shelf, steps_out
from things_rail import BLACK, BRASS, G, IRON, MAHOG, MAHOGD, PINE, PINED, PRUSS, REDP, STEEL
from things_rail import DUCK as DUCKG

BULB, TUBE = (1.0, .82, .60), (.86, 1.0, .93)
LIME, RUSTIC = ('limestone', rgb(255, 250, 238)), ('limestone', rgb(226, 214, 192))
CREAMW, NIL = ('stucco', rgb(244, 238, 216)), ('stucco', rgb(196, 214, 192))
OXB = ('pr_oxblood', 1.0, 0xFFFFFFFF, True)
DARKT = (G, rgb(36, 22, 22), SHINY)


def flip(holes):
    """Openings of the front as its frame seen from inside has them, round heads and all: the two feet first."""
    out = []
    for q in holes:
        a = q.p*(-1, 1)
        out.append(Hole(np.concatenate([[a[1], a[0]], a[2:][::-1]])))
    return out


def upper_front(k, y, h, cuts, m):
    """The front wall from the height y up, as the room sees it. What reaches down to y is a notch in its foot."""
    w = k.site.w
    foot, holes = [(-w/2, y)], []
    for q in sorted(cuts, key=lambda q: q.lo[0]):
        if q.hi[1] <= y+.01:
            continue
        if q.lo[1] > y+.01:
            holes.append(q)
            continue
        foot += [(q.lo[0], y)]+[tuple(p) for p in q.p[2:][::-1] if p[1] > y+.005]+[(q.hi[0], y)]
    k.plate(foot+[(w/2, y), (w/2, h), (-w/2, h)], holes, -.12, 0, m)


def globe(k, x, h, z, power, name='pr_globe', drop=.70):
    k.put(name, x, h, z)
    k.lamp(x, h-drop, z, times(BULB, power), .16)


def trough(k, x, h, z, power=.80, turn=0.):
    """Two tubes: their light is told by two lamps along them."""
    k.put('pr_trough', x, h, z, turn)
    for s in (-.32, .32):
        a = math.radians(turn)
        k.lamp(x+s*math.cos(a), h-.56, z-s*math.sin(a), times(TUBE, power), .12)


def wall_run(k, x0, x1, bands, holes=(), reveal=None):
    m = (x0+x1)/2
    with k.at(m, 0, 0):
        walling(k, x1-x0, bands, [q.moved(-m) for q in holes], reveal, .2)


# ==================================================================================================== the post office
def post_office(k):
    s, r = k.site, Random(26)
    w, d, h = s.w, s.d, min(s.h, 3.95)
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    bay = (s.right-s.left)/4
    c = [s.left+bay*(i+.5) for i in range(4)]
    zc = zb+3.55                                              # the public's edge of the counter
    zm = (zf+zc)/2-.10                                        # the row of columns, with the desks between them
    po_front(k, c, h)
    po_shell(k, c, h, zc, zm)
    po_counter(k, r, h, zc)
    po_parcels(k, r, h, zc)
    po_boxes(k, h, zc)
    po_desks(k, r, c, h, zm)
    po_walls(k, r, c, h, zc)
    po_queue(k, zc)
    for x in (c[0], c[1], c[2], c[3]):
        globe(k, min(max(x, x0+1.2), x1-1.2), h, zf-1.75, 2.5)
    for x in (-4.9, -1.6, 1.7, 5.0, 7.9):
        trough(k, x, h-.02, zc+.62, 1.05)
    for x in (-3.6, .4, 4.4, 7.9):
        trough(k, x, h-.02, (zc-.65+zb)/2, .95)
    dx = c[1]-.47
    k.boundary([(dx-.42, dx+.42)])
    k.tread((0, 0, zf+.35), (0, 0, zb), w/2)
    k.mark('keeper_officeman', 0, 0, 0)
    k.marks.update(eye=(0., 1.6, -d*.40), name='Kingsmere Post Office', height=h)


def po_front(k, c, h):
    """Limestone cut to look like more of it; four round heads; the name in gilt, for those who write from abroad."""
    s = k.site
    foot, head = s.foot, s.head
    wins = [arch(q, .92, 2.36, 2.36, .62) for q in (c[0], c[3])]
    doors = [hole(q-.95, 0, q+.95, 2.36) for q in c[1:3]]
    fans = [arch(q, 2.48, 1.90, .80, .50) for q in c[1:3]]
    front_wall(k, [*wins, *doors, *fans], RUSTIC, reveal=LIME)
    green = (G, rgb(30, 58, 50), SHINY)
    with k.of(group=FRONT):
        jambs = sorted([(q.lo[0]-.24, q.hi[0]+.24) for q in (*wins, *doors)])
        for i in range(1, 9):                                 # grooves, a hand deep to look at and a finger to touch
            y = .70+i*.31
            x = s.left
            for a, b in [*jambs, (s.right, s.right)]:
                if y < 2.72 and a-x > .3:
                    k.box(x, y-.013, 0, a, y+.013, .004, ('limestone', rgb(120, 110, 94)), 'b')
                x = b
        edges = [s.left]+[q for a in (*[(w.lo[0]-.30, w.hi[0]+.30) for w in wins[:1]], *[(q.lo[0]-.32, q.hi[0]+.32) for q in doors], *[(w.lo[0]-.30, w.hi[0]+.30) for w in wins[1:]]) for q in a]+[s.right]
        for a, b in ((s.left, doors[0].lo[0]-.16), (doors[0].hi[0]+.16, doors[1].lo[0]-.16), (doors[1].hi[0]+.16, s.right)):
            k.box(a, foot, 0, b, .60, .09, ('granite', rgb(150, 150, 154)), 'b', bevel=.02)
            k.box(a, .60, 0, b, .70, .07, LIME, 'b', bevel=.02)
        del edges
        for q in wins:                                        # an architrave, a key, a sill on brackets
            k.plate(q.grown(.22), [q], 0, .07, LIME, edge=True)
            k.box(q.c[0]-.15, q.hi[1]-.22, 0, q.c[0]+.15, q.hi[1]+.10, .15, LIME, 'b', bevel=.02)
            k.box(q.lo[0]-.32, .78, 0, q.hi[0]+.32, .92, .18, LIME, 'b', bevel=.02)
        for q, f in zip(doors, fans):
            o = Hole(np.array([(q.lo[0], 0), (q.hi[0], 0)]+[tuple(p) for p in f.p[2:]]))
            k.plate(o.grown(.24), [o], 0, .10, LIME, edge=True)
            k.box(q.c[0]-.17, f.hi[1]-.20, 0, q.c[0]+.17, f.hi[1]+.08, .20, LIME, 'b', bevel=.02)
            k.box(q.lo[0]-.02, 2.36, -.14, q.hi[0]+.02, 2.48, .05, LIME, 'b', bevel=.01)
        for x in [s.left+.21]+[s.left+(s.right-s.left)/4*i for i in (1, 2, 3)]+[s.right-.21]:      # pilasters between the bays
            k.box(x-.20, foot, 0, x+.20, 3.30, .12, LIME, 'b', bevel=.015)
            k.box(x-.26, foot, 0, x+.26, .72, .17, ('granite', rgb(150, 150, 154)), 'b', bevel=.02)
            k.box(x-.27, 3.18, 0, x+.27, 3.32, .19, LIME, 'b', bevel=.03)
        k.box(s.left, 3.32, 0, s.right, head-.26, .06, LIME, 'b', bevel=.008)                      # the frieze, with the name in it
        k.box(s.left, head-.26, 0, s.right, head-.14, .20, LIME, 'b', bevel=.03)
        k.box(s.left, head-.14, 0, s.right, head, .32, LIME, 'b', bevel=.03)
        n = int((s.right-s.left)/.34)
        k.boxes([(s.left+(i+.5)*.34-.06, head-.345, .06, s.left+(i+.5)*.34+.06, head-.26, .15) for i in range(n)], LIME, 'bu')
        m = (c[1]+c[2])/2
        k.letters('POST  OFFICE', m, 3.37, .06, head-.37-3.37, (G, rgb(70, 22, 22), SHINY), w=.085, deep=.03, lift=.0, wide=4.4)
        for x in (c[0], c[3]):
            k.letters('LETTERS' if x < 0 else 'PARCELS', x, 3.40, .06, .29, (G, rgb(70, 22, 22), SHINY), w=.055, deep=.015, lift=0., wide=1.75)
        # beside the doors: hours, a machine for the night, lamps in brackets, a box with a mouth
        a = (c[1]+c[2])/2
        for x in (a-.98, a+.98):
            k.box(x-.05, 2.55, .10, x+.05, 2.75, .16, BLACK, 'b')
            k.tube([(x, 2.62, .14), (x, 2.60, .34), (x, 2.70, .40)], .014, BLACK, 7)
            k.lathe([(.05, 2.70), (.11, 2.78), (.145, 2.92), (.12, 3.05), (.05, 3.12), (0, 3.13)], 16, ('stucco', rgb(255, 230, 184), LIT), (x, 0, .40), ao=.18, cap=False)
            k.lamp(x, 2.90, .44, times(BULB, .8), .12)
        frame(k, 'pr_hours', a-.98, 1.58, .46, .632, BLACK, z=.0, border=.02)
        k.box(a+.72, 1.02, 0, a+1.24, 2.10, .16, REDP, 'b', bevel=.02)
        k.picture('pr_vend', a+.75, 1.05, a+1.21, 2.06, .1615)
        x = c[1]-1.71                                         # two mouths in the wall: this town, and the rest
        k.box(x-.19, 1.06, 0, x+.19, 1.80, .035, BRASS, 'b', bevel=.008)
        for y, t in ((1.58, 'TOWN'), (1.22, 'AWAY')):
            k.box(x-.14, y, .035, x+.14, y+.045, .037, (G, rgb(8, 8, 8)), 'b')
            k.letters(t, x, y+.075, .035, .055, (G, rgb(50, 26, 10)), w=.010, deep=.001, lift=0., wide=.22)
        frame(k, 'pr_poster0', c[2]+1.71, 1.46, .52, .76, BLACK, z=.0, border=.02)
    # ---- windows
    for q in wins:
        lining(k, q, (G, rgb(236, 230, 208)))
        cx, sp = q.c[0], q.hi[1]-.62
        bars = [box(cx+u*.59-.022, 0, cx+u*.59+.022, 9) for u in (-1, 0, 1)]+[box(cx-2, sp-.03, cx+2, sp+.03), box(cx-2, (sp+.92)/2-.018, cx+2, (sp+.92)/2+.018)]
        shaped_window(k, q, green, bars, sun=(q.lo[0]+.08, .98, q.hi[0]-.08, sp+.30))
        with k.against('front'):
            k.box(-q.hi[0]-.05, .87, -.18, -q.lo[0]+.05, .915, .08, MAHOG, 'b', bevel=.01)
    for i, (q, f) in enumerate(zip(doors, fans)):
        door_frame(k, q, green, wide=.07, step='granite')
        steps_out(k, q, 'granite')
        lining(k, f, (G, rgb(236, 230, 208)))
        cx = q.c[0]
        shaped_window(k, f, green, [box(cx+u*.48-.016, 0, cx+u*.48+.016, 9) for u in (-1, 0, 1)], sun=(f.lo[0]+.08, f.lo[1]+.06, f.hi[0]-.08, f.lo[1]+.5))
        k.box(q.lo[0]-.02, 2.36, -WALL-.02, q.hi[0]+.02, 2.48, -.14, (G, rgb(236, 230, 208)), 'f', bevel=.008)
        if i == 0:
            door_leaf(k, hole(q.lo[0], 0, cx+.064, 2.36), MAHOG, glass=(1.00, 2.12), left=True, panels=1)
        for e in ((1,) if i == 0 else (-1, 1)):               # the leaves that have never moved
            for turn, group in ((0, FRONT), (180, ROOM)):
                with k.of(group=group), k.at(cx+e*.44, 0, -.12, turn=turn):
                    k.plate([(-.445, .012), (.445, .012), (.445, 2.28), (-.445, 2.28)], [rect(0, 1.00, .62, 1.12)], 0, .022, MAHOG)
                    k.box(-.31, .18, .022, .31, .86, .030, MAHOG, 'b', bevel=.007)
                    k.box(-.36, .92, .022, .36, .965, .030, BRASS, 'b')
            with k.of(group=GLASS):
                k.rect(cx+e*.44-.31, 1.00, cx+e*.44+.31, 2.12, -.12, 'glass', uv=[(0, 0), (.62, 0), (.62, 1.12), (0, 1.12)])
            k.window(cx+e*.44-.31, 1.00, cx+e*.44+.31, 2.12, -.12)
        if i:
            with k.of(group=FRONT):
                k.picture('pr_other', cx-.30, 1.40, cx+.30, 1.755, -.085)
            with k.at(cx, 0, -.12, turn=180):
                k.picture('pr_other', -.30, 1.40, .30, 1.755, .035)
        else:
            k.use('door', cx-.46, 1.0, -.4)


def po_shell(k, c, h, zc, zm):
    s = k.site
    w, d = s.w, s.d
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    with k.papered('pr_terrazzo', 1.24, 0xFFFFFFFF, True):
        k.floor(x0+.34, zc, x1-.34, zf-.34, 0, None)
    edge = (G, rgb(70, 26, 26), SHINY)
    for a, b, e, f in ((x0, zc, x0+.34, zf), (x1-.34, zc, x1, zf), (x0+.34, zf-.34, x1-.34, zf)):
        k.floor(a, b, e, f, 0, edge)
    k.floor(x0, zb, x1, zc, 0, ('lino', rgb(124, 104, 84)))
    k.lying('pr_mosaic', c[1]-.86, zf-2.42, c[1]+.86, zf-.70, .004, flags=SHINY)
    k.lying('pr_mat', c[1]-.50, zf-.58, c[1]+.50, zf-.06, .007)
    bands = [(1.34, OXB), (1.42, DARKT), (h, NIL)]
    wins = [arch(q, .92, 2.36, 2.36, .62) for q in (c[0], c[3])]
    doors = [hole(q-.95, 0, q+.95, 2.36) for q in c[1:3]]
    fans = [arch(q, 2.48, 1.90, .80, .50) for q in c[1:3]]
    # the inside of the front: tiles between the openings as high as they go, plaster round the round heads
    cuts = flip([*wins, *doors, *fans])
    with k.against('front'):
        spans, x = [], -w/2
        for q in sorted(cuts, key=lambda q: q.lo[0]):
            if q.lo[1] < 1.3:
                if q.lo[0]-x > .02:
                    spans.append((x, q.lo[0], 0))
                if q.lo[1] > .1:
                    spans.append((q.lo[0], q.hi[0], q.lo[1]))
                x = q.hi[0]
        spans.append((x, w/2, 0))
        for a, b, top in spans:
            with k.papered(*OXB):
                k.rect(a, 0, b, top or 1.34, 0, None)
            if not top:
                k.rect(a, 1.34, b, 1.42, 0, DARKT)
        upper_front(k, 1.42, h, cuts, NIL)
        for q in cuts:
            if q.lo[1] < 1.3:
                k.quads([[(q.lo[0], q.lo[1], -.12), (q.lo[0], q.lo[1], 0), (q.lo[0], 1.42, 0), (q.lo[0], 1.42, -.12)][::-1], [(q.hi[0], q.lo[1], 0), (q.hi[0], q.lo[1], -.12), (q.hi[0], 1.42, -.12), (q.hi[0], 1.42, 0)][::-1]], NIL)
    for side, long in (('left', d), ('right', d), ('back', w)):
        with k.against(side):
            walling(k, long, bands if side != 'back' else [(1.34, (G, rgb(176, 160, 124))), (h, NIL)])
            k.box(-long/2, 1.42, 0, long/2, 1.45, .018, DARKT, 'b', bevel=.004)
            k.box(-long/2, 0, 0, long/2, .15, .020, DARKT, 'bd', bevel=.006)
    # ---- the ceiling: one long beam over the columns, others from it to the front, a moulding in every field
    cream = ('stucco', rgb(242, 236, 214))
    k.floor(x0, zb, x1, zf, h, cream, up=False, cell=1.2)
    xs = [(c[i]+c[i+1])/2 for i in range(3)]
    k.box(x0, h-.34, zm-.17, x1, h, zm+.17, cream, 'ulr', bevel=.03)
    k.box(x0, h-.22, zm-.24, x1, h, zm+.24, cream, 'ulr', bevel=.03)
    for x in xs:
        k.box(x-.13, h-.24, zm+.17, x+.13, h, zf, cream, 'ufb', bevel=.03)
        k.box(x-.13, h-.24, zb, x+.13, h, zm-.17, cream, 'ufb', bevel=.03)
        column(k, x, zm, h-.34)
    fields = [x0, *xs, x1]
    for a, b in zip(fields[:-1], fields[1:]):
        for z0, z1 in ((zm+.24, zf), (zb, zm-.24)):
            q = [(a+.32, z0+.22), (b-.32, z0+.22), (b-.32, z1-.22), (a+.32, z1-.22)]
            k.sweep(q[::-1], [(-.05, h), (-.04, h-.025), (0, h-.035), (.04, h-.025), (.05, h)], cream, side=1.)
    cornice_in(k, h, .16, cream)


def column(k, x, z, top):
    """Iron, painted to be marble by somebody who had seen some."""
    red = (G, rgb(104, 28, 28), SHINY)
    k.box(x-.27, 0, z-.27, x+.27, .12, z+.27, ('granite', rgb(120, 118, 118)), 'd', bevel=.02)
    k.lathe([(.24, .12), (.245, .16), (.21, .20), (.185, .23), (.175, .28), (.172, 1.34), (.185, 1.36), (.185, 1.42), (.170, 1.44)], 8, red, (x, 0, z), cap=False, a0=math.pi/8)
    k.lathe([(.188, 1.355), (.196, 1.39), (.188, 1.425)], 8, BRASS, (x, 0, z), cap=False, a0=math.pi/8)
    k.lathe([(.168, 1.44), (.150, top-.36), (.165, top-.34), (.165, top-.30), (.150, top-.28), (.16, top-.20), (.25, top-.07), (.26, top-.05)], 8, ('stucco', rgb(242, 236, 214)), (x, 0, z), cap=False, a0=math.pi/8)
    k.box(x-.28, top-.05, z-.28, x+.28, top+.01, z+.28, ('stucco', rgb(242, 236, 214)), 'u', bevel=.012)
    k.drum(x, z, .22, 0, 3.)


POS = [('pr_d4', True), ('pr_d1', False), ('pr_d2', False), ('pr_d3', True), ('pr_d1b', False), ('pr_dogs', True)]
SCREEN = -5.55, 5.40                                          # from the boxes to the parcels


def po_counter(k, r, h, zc):
    """Mahogany and brass, and above it the glass they put in after the affair with the starting pistol."""
    a, b = SCREEN
    n = len(POS)
    w = (b-a)/n
    high, deep = 1.06, .66
    m = (a+b)/2
    with k.at(m, 0, zc):
        l = b-a
        k.box(-l/2, 0, -deep+.06, l/2, .12, -.05, BLACK, 'bd')
        k.box(-l/2, .12, -deep+.04, l/2, high-.05, 0, MAHOG, 'd')
        panels(k, l, .12, high-.10, MAHOG, .60)
        k.box(-l/2-.01, high-.05, -deep, l/2+.01, high, .16, MAHOGD, '', bevel=.014)
        with k.at(0, 0, .02):
            rail(k, -l/2+.05, l/2-.05, .24, .019, BRASS, None, .3)
        k.solid(-l/2, -deep, l/2, .16, 0, high)
        k.solid(-l/2, -.24, l/2, -.10, high, 2.5, True)
        # the screen: posts, a rail, glass; over it the board with the name
        for i in range(n+1):
            x = -l/2+w*i
            k.box(x-.045, high, -.215, x+.045, 2.36, -.125, MAHOG, 'd', bevel=.010)
            ball_on(k, x, 2.52, -.17, .045)
        k.box(-l/2, 2.24, -.225, l/2, 2.36, -.115, MAHOG, '', bevel=.012)
        k.box(-l/2, 2.36, -.25, l/2, 2.40, -.09, MAHOGD, '', bevel=.010)
        for i, (sign, shut) in enumerate(POS):
            x = -l/2+w*(i+.5)
            with k.at(x, 0, 0):
                g0, g1 = -w/2+.045, w/2-.045
                k.boxes([(g0, 1.38, -.180, g1, 1.40, -.160), (g0, high, -.180, g0+.02, 2.24, -.160), (g1-.02, high, -.180, g1, 2.24, -.160)], BRASS)
                k.put('pr_pane', 0, 1.40, -.170)              # above the tray, and beside it; not of the group GLASS, or it rains on them
                for u in ((g0-.24)/2, (.24+g1)/2):
                    k.put('pr_pane_low', u, high, -.170)
                k.boxes([(-.255, high, -.185, -.24, 1.38, -.155), (.24, high, -.185, .255, 1.38, -.155)], BRASS)
                k.put('pr_grille', 0, 1.62, -.165)
                k.put('pr_grille', 0, 1.62, -.175, 180)
                k.box(-.20, high+.001, -.34, .20, high+.008, .06, STEEL, 'd', bevel=.002)       # the dish the money goes through
                k.box(-.17, high+.008, -.30, .17, high+.0095, .03, (G, rgb(120, 122, 120), SHINY), 'd')
                k.box(-.40, 2.42, -.19, .40, 2.67, -.15, BLACK, '', bevel=.004)
                for turn in (0, 180):
                    with k.at(0, 0, -.17, turn=turn):
                        k.picture(sign, -.385, 2.435, .385, 2.652, .0212)
                if shut:                                      # a blind of slats, and the card in it
                    k.rect(g0+.02, 1.40, g1-.02, 2.24, -.205, (G, rgb(150, 142, 116)))
                    k.boxes([(g0+.02, 1.40+q*.042, -.205, g1-.02, 1.407+q*.042, -.196) for q in range(20)], (G, rgb(96, 88, 70)), 'b')
                    k.box(-.23, high, -.215, .23, 1.38, -.205, (G, rgb(96, 60, 44)), 'd')
                    with k.at(0, 0, -.207, turn=180):
                        k.rect(-g1+.02, 1.40, -g0-.02, 2.24, 0, (G, rgb(150, 142, 116)))
                    k.picture('pr_closed', -.21, 1.44, .21, 1.63, -.150)
                else:
                    k.put('pr_dater', .52, high, -.44, 10+i*20)
                    k.put('pr_sheets' if i % 2 else 'pr_letters', -.46, high, -.44, r.uniform(-8, 8))
                    if i == 2:
                        k.put('pr_terminal', -.10, high-.02, -.62, 180)
                    k.seat('queue', 0, .56, 180, 'ActTalk' if i % 2 else 'ActWait', 0, -1)
        k.box(l/2-.05, 0, -deep, l/2+.0, high, 0, MAHOG, 'd')
        for i in (2, 1, 4):                                   # whoever is alone stands where one sees him from the door, and not behind her own head
            k.seat('serve', -l/2+w*(i+.5), -deep-.42, 0, 'ActWork', 0, -1, post='clerk')
    # the long board over the glass, the clock on it
    bw = 5.6
    with k.at(m, 2.98, zc-.17):
        k.box(-bw/2-.06, -.36, -.03, bw/2+.06, .34, .03, MAHOGD, '', bevel=.012)
        for turn in (0, 180):
            with k.at(0, 0, 0, turn=turn):
                k.picture('pr_name', -bw/2, -.33, bw/2, .327, .0315)
        for x in (-bw/2+.3, bw/2-.3):
            k.tube([(x, .34, 0), (x, h-2.98, 0)], .010, BRASS, 6)
    k.use('pr_clerk', a+w*1.5, 1.4, zc-1.05, 11.6)
    # ---- the clerks' side
    zb = -WALL-k.site.d
    with k.at(0, 0, zb):
        k.solid(-9.4, 0, 5.4, .46, 0, 2.2)
        for x in (-5.2, -3.55, -1.90, .95, 2.60, 4.25):       # sorting frames on a long bench
            k.box(x-.78, .84, .02, x+.78, 2.42, .34, MAHOGD, 'bd', bevel=.006)
            with k.papered('pr_sort', 1.52):
                with k.at(x-.76, .88, 0):
                    k.rect(0, 0, 1.52, 1.52, .342, None)
        k.box(-6.1, .78, 0, 5.1, .84, .58, ('planks', rgb(210, 180, 140)), 'b', bevel=.006)
        k.box(-6.1, 0, 0, 5.1, .78, .52, (G, rgb(110, 118, 100)), 'bd')
        for i in range(12):
            x = -5.7+i*.92
            k.put('pr_letters', x+r.uniform(-.1, .1), .84, .46, r.uniform(-20, 20))
        plain_door(k, -.47, (G, rgb(70, 96, 84), SHINY), .86, 2.05, frame_m=MAHOGD, panels_=2)
        k.put('coat', 5.3, 1.75, .02, 0, tint=rgb(52, 60, 90))
        k.seat('work', -3.0, .92, 180, 'ActWork', 0, -1, post='sorter')
        k.seat('work', 3.0, .92, 180, 'ActWork', 0, -1, post='sorter')
    k.put('pr_sack', -5.0, 0, zc-1.50, 10)
    k.drum(-5.0, zc-1.50, .30, 0, .9)
    # the figures that call one forward
    with k.at(b-.62, 0, zc-.10):
        k.box(-.34, 2.72, -.05, .34, 3.00, .03, BLACK, '', bevel=.006)
        k.picture('pr_led', -.32, 2.735, .32, 2.985, .0315)
        k.tube([(0, 2.72, -.02), (0, 2.40, -.02)], .012, BLACK, 6)
        k.mark('pr_led', .17, 2.86, .033, 0)
    k.uses.append(('pr_call', (0, 2.8, zc), -400.))


def ball_on(k, x, y, z, r, m=BRASS):
    k.lathe([(r*math.sin(math.pi*i/8), y-r*math.cos(math.pi*i/8)) for i in range(9)]+[], 14, m, (x, 0, z), sharp=179, cap=False)
    k.lathe([(r*.5, y-r-.10), (r*.35, y-r*.9)], 10, m, (x, 0, z), cap=False)


FLAP_ = .92                                                   # how wide a gap in a counter is


def flap_up(k, x, y, z0, z1, long, m, under):
    """The piece of a counter that is hinged, standing on its end; x: where its hinge is."""
    k.box(x-.02, y+.004, z0+.02, x+.02, y+long, z1-.02, m, '', bevel=.008)
    k.box(x-.028, y+.05, z0+.08, x-.018, y+long-.06, z1-.08, under, 'r', bevel=.004)
    for z in (z0+.16, z1-.16):
        k.box(x-.032, y+.002, z-.035, x+.032, y+.012, z+.035, BRASS, 'd', bevel=.002)
        k.box(x-.036, y+.004, z-.035, x-.026, y+.09, z+.035, BRASS, 'r', bevel=.002)
    k.solid(x-.05, z0, x+.05, z1, 0, y+long)


def po_parcels(k, r, h, zc):
    """The low end of the counter, where nothing is between them but the parcel."""
    s = k.site
    a, b, high, deep = SCREEN[1], s.w/2, .84, .72
    zb = -WALL-s.d
    m, l = (a+b)/2, b-a
    with k.at(m, 0, zc):
        e = -l/2+FLAP_                                        # the flap is up: whoever works here has to get in
        k.box(e, 0, -deep+.06, l/2, .12, -.05, BLACK, 'bd')
        k.box(e, .12, -deep+.04, l/2, high-.05, 0, MAHOG, 'd')
        with k.at((e+l/2)/2, 0, 0):
            panels(k, l/2-e, .12, high-.09, MAHOG, .66)
        k.box(e, high-.05, -deep, l/2, high, .10, MAHOGD, '', bevel=.012)
        k.box(e+.06, high, -deep+.06, l/2-.06, high+.004, .06, STEEL, 'd', bevel=.001)             # tin, worn bright by boxes
        k.solid(e, -deep, l/2, .10, 0, high)
        flap_up(k, e+.03, high, -deep, .10, FLAP_-.06, MAHOGD, MAHOG)
        x = .10
        k.put('pr_scale', x, high+.004, -.30)
        k.solid(x-.27, -.56, x+.27, -.08, high, high+1.05)
        k.put('pr_lens', x, high+.804, -.485)
        k.mark('pr_needle', x, high+.804, -.480, 0)
        k.mark('pr_pan', x, high+.142, -.30, 0)
        k.use('h_pr_weigh', x-.0, 1.0, -.10, 1.25)
        k.put('pr_dater', 1.36, high+.004, -.40, 160)
        k.put('pr_tube', -.70, high+.004, -.42, 24)
        k.put('pr_parcel2', 1.55, high+.004, -.10, 14)
        k.seat('serve', x+.62, -deep-.46, -12, 'ActStand', 0, -1, post='counter')            # not one of the three clerks of the book: here always stands somebody
        k.seat('queue', x-.92, .62, 172, 'ActWait', 0, -1)
        k.box(-1.95, 2.42, -.03, -.55, 2.80, .03, BLACK, '', bevel=.004)
        for turn in (0, 180):
            with k.at(-1.25, 0, 0, turn=turn):
                k.picture('pr_d5', -.67, 2.425, .67, 2.797, .031)
        for u in (-1.75, -.75):
            k.tube([(u, 2.80, 0), (u, h, 0)], .008, BRASS, 6)
    with k.at(0, 0, zb):                                      # shelves, sacks, the shutter to the yard
        k.box(a+.15, 0, 0, a+.20, 2.2, .50, MAHOGD, 'bd')
        for y in (.10, .72, 1.34, 1.96):
            k.box(a+.20, y-.03, 0, a+1.95, y, .48, ('planks', rgb(200, 168, 128)), 'b', bevel=.004)
        k.box(a+1.95, 0, 0, a+2.00, 2.2, .50, MAHOGD, 'bd')
        k.solid(a+.10, 0, a+2.05, .52, 0, 2.2)
        for y, row in ((.10, (1, 4)), (.72, (0, 2, 0)), (1.34, (3, 4)), (1.96, (1, 0))):
            x = a+.52
            for q in row:
                k.put(f'pr_parcel{q}', x, y, .24, r.uniform(-12, 12))
                x += .60 if q != 3 else .72
        q0, q1 = a+2.25, b-.12
        k.box(q0-.08, 0, 0, q0, 2.36, .06, (G, rgb(70, 78, 76)), 'bd')
        k.box(q1, 0, 0, q1+.08, 2.36, .06, (G, rgb(70, 78, 76)), 'bd')
        k.box(q0-.08, 2.30, 0, q1+.08, 2.62, .24, (G, rgb(70, 78, 76)), 'b', bevel=.01)
        k.boxes([(q0, i*.115, 0, q1, i*.115+.105, .02) for i in range(20)], (G, rgb(150, 158, 150)), 'b')
    k.put('pr_sacks', b-.72, 0, zb+.78, 30)
    k.drum(b-.72, zb+.85, .55, 0, .9)
    k.put('pr_trolley', a+1.15, 0, zb+1.12, 4)
    k.solid(a+.58, zb+.80, a+1.72, zb+1.46, 0, .9)
    k.put('pr_parcel1', a+.95, .63, zb+1.12, 8)
    k.put('pr_parcel3', a+1.35, .23, zb+1.10, 3)


def po_boxes(k, h, zc):
    """Two hundred and some doors of brass. Behind them the sorters' side, where nobody of us has ever been."""
    s = k.site
    a, b = -s.w/2, SCREEN[0]
    m, l = (a+b)/2, b-a
    top = 2.56
    with k.at(m, 0, zc):
        k.box(-l/2, 0, -.60, l/2, top, 0, MAHOGD, 'db')
        k.box(-l/2, top, -.62, l/2, top+.10, .07, MAHOG, 'b', bevel=.02)
        k.box(-l/2, 0, 0, l/2, .16, .04, BLACK, 'bd', bevel=.006)
        nx, ny = 3, 3
        wide = (l-.24)/nx
        tall = wide*400/640
        y0 = .30
        for i in range(nx):
            for j in range(ny):
                x = -l/2+.12+i*wide
                k.picture('pr_boxes', x+.012, y0+j*tall+.008, x+wide-.012, y0+(j+1)*tall-.008, .006, flags=SHINY)
        k.boxes([(-l/2+.12+i*wide-.014, y0, 0, -l/2+.12+i*wide+.014, y0+ny*tall, .016) for i in range(nx+1)]+[(-l/2+.106, y0+j*tall-.010, 0, l/2-.106, y0+j*tall+.010, .016) for j in range(ny+1)], BRASS, 'b')
        k.solid(-l/2, -.60, l/2, .02, 0, h, True)
        k.letters('PRIVATE  BOXES', 0, top-.14, .0, .085, BRASS, w=.014, deep=.004, lift=0., wide=1.5)
        k.seat('browse', -.5, .62, 180, 'ActBrowse', 0, -1)
        k.seat('browse', .75, .62, 180, 'ActRead', 0, -1)
    k.rect(a, top+.10, b, h, zc-.02, NIL)
    k.box(b-.03, 0, zc-.60, b, h, zc+.0, MAHOGD, 'd')


def po_desks(k, r, c, h, zm):
    """Two desks to stand at, on both sides, between the columns: at one people write cards, at the other they draw stamps."""
    for i, x in enumerate((c[1], c[2])):
        l, high = 2.7, 1.04
        with k.at(x, 0, zm):
            for e in (-1, 1):
                k.box(e*(l/2-.10)-.05, 0, -.30, e*(l/2-.10)+.05, high-.06, .30, MAHOGD, 'd', bevel=.012)
                k.box(e*(l/2-.10)-.075, 0, -.38, e*(l/2-.10)+.075, .09, .38, MAHOGD, 'd', bevel=.012)
            k.box(-l/2+.1, .22, -.022, l/2-.1, .30, .022, MAHOGD, '', bevel=.006)
            k.box(-l/2+.1, high-.20, -.30, l/2-.1, high-.06, .30, MAHOG, 'u', bevel=.006)
            k.box(-l/2, high-.06, -.44, l/2, high, .44, MAHOG, '', bevel=.012)
            k.box(-l/2+.05, high, -.045, l/2-.05, high+.26, .045, MAHOGD, 'd', bevel=.008)
            k.box(-l/2+.02, high+.26, -.07, l/2-.02, high+.285, .07, MAHOG, '', bevel=.008)
            k.solid(-l/2, -.44, l/2, .44, 0, high+.2)
            for q in (-.62, .62):
                k.put('pr_banklamp', q, high+.285, 0)
                k.lamp(q, high+.285+.31, 0, times(BULB, .42), .07, (0, -1, 0), -.45, .25)
            for turn in (0, 180):
                with k.at(0, high, 0, turn=turn):
                    k.put('pr_penholder', -.30, 0, .12, 0)
                    k.put('pr_penholder', .98, 0, .12, 14)
                    k.put('pr_rack', .42, 0, .165, r.uniform(-4, 4))
                    if i == 0 or turn:
                        k.put('pr_blotter', -.80, 0, .24, r.uniform(-4, 4))
            if i == 0:
                k.mark('pr_card', -.02, high, .24, 0)
                k.use('pr_card', -.02, 1.1, .34, 1.15)
                k.seat('browse', .86, .78, 184, 'ActRead', 0, -1)
                k.seat('browse', -.80, -.78, 0, 'ActBrowse', 0, -1)
            else:
                k.put('pr_stampdesk', -.80, high, .24, 3)
                k.mark('pr_draw', -.80, high+.012, .24, 0)
                k.use('pr_draw', -.80, 1.1, .34, 1.1)
                k.seat('browse', .60, .78, 180, 'ActRead', 0, -1)
                k.seat('browse', .30, -.78, 0, 'ActBrowse', 0, -1)
                with k.at(-.80, high+.285, 0, tilt=0):
                    frame(k, 'pr_compet', 0, .28, .30, .415, MAHOGD, z=-.02, border=.02)
                    k.box(-.165, .055, -.030, .165, .505, -.018, MAHOGD, 'f')
            k.put('pr_bin', l/2+.26, 0, .30)
            k.drum(l/2+.26, .30, .15, 0, .35)


def po_walls(k, r, c, h, zc):
    s = k.site
    w = s.w
    x0, x1, zf = -w/2, w/2, -WALL
    mid = -WALL-s.d/2
    # ---- left: the three slots, machines, a bench, the past
    with k.against('left'):                                   # x runs towards the street here... its left hand is the back
        def at(z):
            return -(z-mid)
        k.put('pr_slotbox', at(zf-2.05), 1.22, .0)
        k.mark('pr_slot', at(zf-2.05)-.40, 1.236, .038, 0)
        k.use('pr_slot', at(zf-2.05), 1.2, .30, 1.2)
        frame(k, 'pr_rates', at(zf-2.05), 2.32, .60, .84, MAHOGD, border=.03)
        k.box(at(zf-.88)-.26, .78, 0, at(zf-.88)+.26, 1.92, .20, REDP, 'b', bevel=.02)
        k.picture('pr_vend', at(zf-.88)-.235, .82, at(zf-.88)+.235, 1.88, .2015)
        z = zf-4.05
        k.box(at(z)-.95, .42, .06, at(z)+.95, .47, .46, MAHOG, '', bevel=.012)
        k.box(at(z)-.95, .47, .02, at(z)+.95, .92, .07, MAHOG, 'b', bevel=.012)
        for q in (-.80, 0, .80):
            k.box(at(z)+q-.03, 0, .08, at(z)+q+.03, .42, .42, IRON, 'ud', bevel=.006)
        k.solid(at(z)-.95, 0, at(z)+.95, .46, 0, .47)
        for q in (-.55, .15):
            k.seat('bench', at(z)+q, .30, 0, ('ActSitRead', 'ActSit')[q > 0], .03, 5, (at(z)+q, .80))
        frame(k, 'pr_poster0', at(z)-.48, 2.12, .72, 1.056, MAHOGD, border=.03)
        frame(k, 'pr_poster1', at(z)+.48, 2.12, .72, 1.056, MAHOGD, border=.03)
    # ---- right: the board everybody reads, the rack with the views, the last post
    with k.against('right'):
        def at(z):
            return z-mid
        k.box(at(zf-2.5)-.98, 1.52, 0, at(zf-2.5)+.98, 2.78, .03, MAHOGD, 'b', bevel=.008)
        k.picture('pr_notes', at(zf-2.5)-.94, 1.56, at(zf-2.5)+.94, 2.735, .0315)
        k.seat('browse', at(zf-2.5), .85, 180, 'ActRead', 0, -1)
        frame(k, 'pr_poster2', at(zf-4.55), 2.06, .78, 1.144, MAHOGD, border=.03)
        frame(k, 'pr_forms', at(zf-.75), 1.90, .42, .279, IRON, border=.014)
        radiator(k, at(zf-4.55)-.75, at(zf-4.55)+.75, .14, .82, (G, rgb(120, 34, 32)))
    k.put('pr_cardrack', x1-1.02, 0, zf-1.02, 0)
    k.drum(x1-1.02, zf-1.02, .24, 0, 1.6)
    k.seat('browse', x1-1.72, zf-1.45, 60, 'ActBrowse', 0, -1)
    for q in (c[0], c[3]):
        with k.against('front'):
            radiator(k, -q-1.0, -q+1.0, .14, .78, (G, rgb(120, 34, 32)))
    # ---- the clock, where the beam crosses the way to the counter
    with k.at(c[1]+0., 3.10, zc+.02):
        pass
    with k.against('back'):
        k.put('pr_clockface', -.05+.0, 3.10, .02)
        k.mark('pr_clock', -.05, 3.10, .062, 0)
    k.uses.append(('pr_clock', (0., 3.1, -WALL-s.d+.1), -400.))


def po_queue(k, zc):
    """A lane of rope that is walked even when there is nobody in it."""
    z = zc+1.72
    xs = [-2.8, -1.4, 0, 1.4, 2.8, 4.2]
    for x in xs:
        k.put('pr_post', x, 0, z)
        k.drum(x, z, .13, 0, 1.)
    for i, x in enumerate(xs[:-1]):
        k.put('pr_rope', x, 0, z)
        k.solid(x, z-.02, x+1.4, z+.02, .5, .95)
    k.put('pr_post', 4.2, 0, z+.95)
    k.drum(4.2, z+.95, .13, 0, 1.)
    k.put('pr_rope_x', 4.2, 0, z+.95, 200)
    with k.at(4.75, 0, z+.40, turn=0):                        # the notice that began it
        k.lathe([(.17, 0), (.17, .012), (.03, .03), (.014, .05), (.014, 1.05)], 16, BRASS, cap=False)
        for turn in (0, 180):
            with k.at(0, 1.05, 0, turn=turn):
                k.box(-.17, 0, 0, .17, .46, .012, BRASS, 'b', bevel=.004)
                k.picture('pr_wait', -.158, .012, .158, .443, .0125)
    k.drum(4.75, z+.40, .15, 0, 1.5)
    for i in range(4):
        k.seat('queue', 3.3-i*.95, z-.52, -90, ('ActWait', 'ActStand')[i % 2], 0, -1)


# ==================================================================================================== Kingsmere Central: the wings
BRICK, SANDS = ('brick_red', rgb(255, 255, 255)), ('sandstone', rgb(255, 255, 255))
PALE, CREAMG = (G, rgb(226, 212, 176)), (G, rgb(240, 230, 204), SHINY)
SILL, TALL, WIDE = .88, 4.50, 1.90                            # the city's own windows, measured from our floor
LEAFW = 1.84


def rail_front(k, bays, door, blind=(), leaf=PALE, words=None):
    """One of the station's wings at street level, as the other one has it: red brick, round heads in two colours, a band of
    stone. bays: the middles of its windows; door: which of them is the way in; blind: windows with nothing to see behind."""
    from masonry import voussoirs
    s = k.site
    wins = [arch(x, SILL, WIDE, TALL) for i, x in enumerate(bays) if i != door]
    dx = bays[door]
    way, over = hole(dx-LEAFW/2, 0, dx+LEAFW/2, 2.50), arch(dx, 2.66, WIDE, SILL+TALL-2.66)
    front_wall(k, [*wins, way, over], BRICK, reveal=BRICK)
    with k.of(group=FRONT):
        for q in [*wins, over]:
            voussoirs(k, q, 0, .30, .06, (SANDS, BRICK))
        for q in wins:
            k.box(q.lo[0]-.14, SILL-.16, 0, q.hi[0]+.14, SILL, .12, SANDS, 'b', bevel=.015)
        k.box(way.lo[0]-.02, 2.50, -.14, way.hi[0]+.02, 2.66, .06, SANDS, 'b', bevel=.012)
        for e in (-1, 1):
            k.box(dx+e*(LEAFW/2+.11)-.09, s.foot, 0, dx+e*(LEAFW/2+.11)+.09, 2.66, .06, SANDS, 'b', bevel=.012)
        y = s.head-.40                                        # the band under the first floor
        k.box(s.left, y, 0, s.right, s.head-.06, .20, SANDS, 'b', bevel=.05)
        for a, b in ((s.left, way.lo[0]-.02), (way.hi[0]+.02, s.right)):
            k.box(a, s.foot, 0, b, .18, .05, SANDS, 'b', bevel=.015)
    for i, x in enumerate(bays):
        if i == door:
            continue
        q = arch(x, SILL, WIDE, TALL)
        sp = q.hi[1]-WIDE/2
        bars = [box(x-.022, 0, x+.022, 9)]+[box(x-2, SILL+(sp-SILL)*j/4-.018, x+2, SILL+(sp-SILL)*j/4+.018) for j in (1, 2, 3)]+[box(x-2, sp-.03, x+2, sp+.03)]
        dark = x in blind or i in blind
        if dark:                                              # the works canteen has its blinds down
            shaped_window(k, q, leaf, bars, sun=None)
            with k.of(group=FRONT):
                p = q.grown(.02).p
                k.poly(np.c_[p, np.full(len(p), -.20)], (G, rgb(196, 184, 150)), uv=None, n=(0, 0, 1.))
                k.boxes([(x-WIDE/2, SILL+.05+j*.11, -.199, x+WIDE/2, SILL+.056+j*.11, -.196) for j in range(38)], (G, rgb(120, 110, 86)), 'b')
        else:
            lining(k, q, leaf)
            shaped_window(k, q, leaf, bars, sun=(q.lo[0]+.08, SILL+.06, q.hi[0]-.08, sp+.30))
            with k.against('front'):
                k.box(-q.hi[0]-.06, SILL-.05, -.18, -q.lo[0]+.06, SILL-.005, .10, PINED, 'b', bevel=.012)
    lining(k, over, leaf)
    sp = over.hi[1]-WIDE/2
    shaped_window(k, over, leaf, [box(dx-.022, 0, dx+.022, 9), box(dx-2, sp-.03, dx+2, sp+.03), box(dx-2, (sp+2.66)/2-.018, dx+2, (sp+2.66)/2+.018)], sun=(over.lo[0]+.08, 2.72, over.hi[0]-.08, sp+.3))
    k.box(way.lo[0]-.04, 2.50, -WALL-.02, way.hi[0]+.04, 2.66, -.14, leaf, 'f', bevel=.01)
    door_frame(k, way, leaf, wide=.05, step='granite')
    steps_out(k, way, 'granite')
    for name, q, left in (('street', hole(way.lo[0]-.02, 0, dx+.05, 2.50), True), ('street2', hole(dx-.05, 0, way.hi[0]+.02, 2.50), False)):
        door_leaf(k, q, PINED, glass=(1.02, 2.24), left=left, panels=1, name=name, wide=.05)
    if words:                                                 # cut into the band, and painted when somebody last had the time
        with k.of(group=FRONT):
            k.box(dx-.91, 2.70, -.10, dx+.91, 3.02, .04, PRUSS, '', bevel=.012)                     # and once more over the door: from the canopy on nobody sees the band
            k.letters(words, dx, 2.785, .04, .155, (G, rgb(248, 240, 220)), w=.027, deep=.008, lift=0., wide=1.66)
            k.letters(words, (s.left+s.right)/2 if len(words) < 14 else dx, s.head-.33, .195, .21, (G, rgb(96, 30, 26), SHINY), w=.040, deep=.012, lift=0., wide=5.)
    k.marks['door'] = (dx, LEAFW-.1, 2.45)
    k.use('door', dx, 1.0, -.4)
    k.boundary([(dx-LEAFW/2+.05, dx+LEAFW/2-.05)])
    return [*wins, way, over], dx


def rail_shell(k, cuts, h, floor, dado, upper, foot, line):
    """Floor and four walls: dado up to 1.5 m, something else above it, a line between."""
    s = k.site
    w, d = s.w, s.d
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    with k.papered(*floor):
        k.floor(x0, zb, x1, zf, 0, None)
    cuts = flip([q for q in cuts if q.lo[0] > x0-.2 and q.hi[0] < x1+.2])
    with k.against('front'):
        x, spans = -w/2, []
        for q in sorted((q for q in cuts if q.lo[1] < 1.4), key=lambda q: q.lo[0]):
            spans += [(x, q.lo[0], 1.5), (q.lo[0], q.hi[0], q.lo[1])]
            x = q.hi[0]
        spans.append((x, w/2, 1.5))
        for a, b, top in spans:
            if b-a > .01 and top > .02:
                dado(k, a, b, top)
        if isinstance(upper[1], float):
            with k.papered(*upper):
                upper_front(k, 1.5, h, cuts, None)
        else:
            upper_front(k, 1.5, h, cuts, upper)
        for a, b, top in spans:
            if top == 1.5 and b-a > .05:
                k.box(a, 1.46, 0, b, 1.53, .05, line, 'b', bevel=.010)
    for side, long in (('left', d), ('right', d), ('back', w)):
        with k.against(side):
            dado(k, -long/2, long/2, 1.5)
            walling_from(k, long, 1.5, h, upper)
            k.box(-long/2, 1.46, 0, long/2, 1.53, .05, line, 'b', bevel=.010)
            k.box(-long/2, 0, 0, long/2, .16, .034, foot, 'bd', bevel=.008)
    k.tread((0, 0, zf+.35), (0, 0, zb), w/2)


def walling_from(k, long, y0, y1, m):
    if isinstance(m[1], float):
        with k.papered(*m):
            k.rect(-long/2, y0, long/2, y1, 0, None)
    else:
        k.rect(-long/2, y0, long/2, y1, 0, m)


def boards_up(k, a, b, top, m=PINE, dark=(G, rgb(84, 48, 28)), wide=.11):
    """Matchboard: one face and the dark lines between the boards."""
    k.rect(a, 0, b, top, .012, m)
    n = max(1, int(round((b-a)/wide)))
    k.boxes([(a+(b-a)*i/n-.004, .16, .012, a+(b-a)*i/n+.004, top-.04, .0145) for i in range(1, n)], dark, 'blrud')


# ==================================================================================================== the booking hall
def booking_hall(k):
    s, r = k.site, Random(1869)
    w, d, h = s.w, s.d, 6.0
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    bay = (s.right-s.left)/5
    bays = [s.left+bay*(i+.5) for i in range(5)]
    cuts, dx = rail_front(k, bays, 3, words='BOOKING  HALL')
    rail_shell(k, cuts, h, ('bh_tiles', 1.70, 0xFFFFFFFF, True), boards_up, ('bh_brick', 1.62), PINED, PINED)
    hall_roof(k, h)
    for side, long in (('left', d), ('right', d), ('back', w)):
        with k.against(side):
            for y, t, c in ((4.62, .035, rgb(150, 44, 36)), (4.68, .11, rgb(54, 76, 116)), (4.82, .035, rgb(150, 44, 36))):
                k.box(-long/2, y, 0, long/2, y+t, .006, (G, c, SHINY), 'b')
    zo = zb+3.10
    hall_office(k, r, h, zb, zo)
    hall_board(k, zo)
    hall_left(k, r, h)
    hall_right(k, r, h)
    hall_middle(k, r, zo, dx)
    for x, z in ((-4.55, -4.7), (3.9, -5.3)):
        k.put('bh_corona', x, h, z, 13*x)
        k.lamp(x, h-2.10, z, times(BULB, 6.4), .55)
    k.mark('keeper_officeman', 0, 0, 0)
    k.marks.update(eye=(.4, 1.7, -5.2), name='Kingsmere Central', height=h, high=True)


def hall_roof(k, h):
    """Boards between ribs of pine, and under every rib a bracket of blue iron."""
    s = k.site
    x0, x1, zf, zb = -s.w/2, s.w/2, -WALL, -WALL-s.d
    k.floor(x0, zb, x1, zf, h, ('boards', rgb(236, 224, 192)), up=False, cell=1.5)
    for i in range(4):
        x = s.left+(s.right-s.left)/5*(i+1)
        k.box(x-.11, h-.30, zb, x+.11, h, zf, PINED, 'ufb', bevel=.02)
        for z, e in ((zf, -1), (zb, 1)):
            if e > 0 and i == 3:                              # here the clock hangs, and the rib sits on a stone
                k.box(x-.16, h-.52, zb, x+.16, h-.28, zb+.26, SANDS, 'b', bevel=.03)
                continue
            pts = [(x, h-1.55+.02, z+e*.05), (x, h-1.0, z+e*.16), (x, h-.55, z+e*.46), (x, h-.30, z+e*1.05)]
            k.tube(pts, .030, PRUSS, 7)
            k.box(x-.045, h-1.75, min(z, z+e*.06), x+.045, h-.28, max(z, z+e*.06), PRUSS)
            k.box(x-.045, h-.34, min(z, z+e*1.15), x+.045, h-.29, max(z, z+e*1.15), PRUSS)
            k.tube([(x+.24*0, h-.30-.20+.12*math.sin(t), z+e*(.24+.12*math.cos(t))) for t in np.linspace(0, math.tau, 13)], .016, PRUSS, 5)
    for z in np.linspace(zf-1.4, zb+1.4, 5):
        k.box(x0, h-.13, z-.05, x1, h, z+.05, PINED, 'ulr', bevel=.012)
    for side, long in (('left', s.d), ('right', s.d), ('back', s.w), ('front', s.w)):
        with k.against(side):
            k.box(-long/2, h-.20, 0, long/2, h, .10, PINED, 'bu', bevel=.03)


OFFICE = -6.35, 2.35                                          # the ticket office, from x to x


def hall_office(k, r, h, zb, zo):
    """A house of pitch pine inside the hall, 1869: three windows with brass, a roof nobody has dusted since."""
    a, b = OFFICE
    l, m, top = b-a, (a+b)/2, 2.96
    n = 3
    xs = [-l/2+l*(i+.5)/n for i in range(n)]
    wins = [arch(x, 1.06, 1.12, 1.18, .30) for x in xs]
    with k.at(m, 0, zo):
        k.plate([(-l/2, 0), (l/2, 0), (l/2, top), (-l/2, top)], wins, -.07, 0, PINE, reveal=PINED)
        with k.at(0, 0, -.07, turn=180):
            k.plate([(-l/2, 0), (l/2, 0), (l/2, top), (-l/2, top)], flip(wins), -.001, 0, PINED)
        k.box(-l/2-.03, 0, 0, l/2+.03, .16, .05, PINED, 'bd', bevel=.01)
        k.box(-l/2-.05, top-.24, 0, l/2+.05, top, .06, PINED, 'b', bevel=.012)
        for u, v, z in ((top, top+.07, .13), (top+.07, top+.16, .22), (top+.16, top+.20, .26)):
            k.box(-l/2-.04-z*.4, u, -.10, l/2+.04+z*.4, v, z, PINED, 'b', bevel=.015)
        for i in range(n+1):                                  # pilasters with a turned column on each
            x = -l/2+l*i/n+(.10 if i == 0 else -.10 if i == n else 0)
            k.box(x-.10, 0, 0, x+.10, top-.24, .06, PINED, 'b', bevel=.01)
            k.lathe([(.040, .98), (.046, 1.02), (.030, 1.08), (.034, 1.5), (.028, 2.30), (.044, 2.38), (.046, 2.44)], 12, PINE, (x, 0, .10), cap=False)
            k.box(x-.06, .90, .06, x+.06, .98, .16, PINED, 'b', bevel=.008)
        for i, x in enumerate(xs):
            q = wins[i]
            for lo, hi in ((.22, .52), (.58, .88)):           # panels under each window
                for e in (-1, 1):
                    k.box(x+e*.60-.50, lo, 0, x+e*.60+.50, hi, .012, PINED, 'b', bevel=.008)
            k.plate(q.grown(.07), [q], 0, .035, BRASS, edge=True)
            k.box(x-.66, 1.00, -.30, x+.66, 1.055, .34, MAHOGD, '', bevel=.012)
            k.box(x-.24, 1.0555, -.16, x+.24, 1.0600, .22, STEEL, 'd', bevel=.002)
            for e in (-1, 1):
                k.tube([(x+e*.50, 1.00, .28), (x+e*.50, .84, .14), (x+e*.50, .70, .02)], .014, BRASS, 7)
            k.solid(x-.66, 0, x+.66, .34, 0, 1.05)
            hi = 1.44
            k.boxes([(x-.55, hi, -.045, x+.55, hi+.022, -.025), (x-.55, 1.92, -.045, x+.55, 1.936, -.025)], BRASS)
            for j in range(11):                               # bars above the hand's height, as far as the arch lets them
                u = x-.50+j*.10
                k.tube([(u, hi, -.035), (u, q.span(u)[1]-.01, -.035)], .0065, BRASS, 6, cap=False)
            k.put('bh_pane', x, hi+.02, -.055)
            k.box(x-.52, 2.44, .0, x+.52, 2.72, .03, BLACK, 'b', bevel=.004)
            k.picture(f'bh_w{i+1}', x-.505, 2.446, x+.505, 2.714, .031)
            shut = i == 2
            if shut:
                k.rect(x-.55, 1.06, x+.55, 2.20, -.066, (G, rgb(128, 96, 60)))
                k.boxes([(x-.55, 1.10+j*.05, -.066, x+.55, 1.109+j*.05, -.060) for j in range(22)], (G, rgb(80, 58, 36)), 'b')
                k.picture('pr_closed', x-.20, 1.58, x+.20, 1.76, -.054)
            else:
                k.seat('serve', x+.04, -.66, 0, 'ActWork', 0, -1, post='booking')
                k.seat('queue', x, .78, 180, 'ActTalk' if i else 'ActWait', 0, -1)
                k.put('bh_press', x+.40, 1.056, -.20, -30)
        for x0, z0, x1, z1 in ((-l/2, -.32, l/2, 0), (-l/2, -3.1, l/2, -2.48), (-l/2, -3.1, -l/2+.1, 0), (l/2-.1, -3.1, l/2, -2.13), (l/2-.1, -1.23, l/2, 0)):
            k.solid(x0, z0, x1, z1, 0, top+.3, True)
        k.solid(l/2-.97, -2.17, l/2-.06, -2.10, 0, 2.0)         # the leaf, inwards
    k.use('h_bh_ticket', m+xs[1], 1.2, zo+.45, 1.35)
    k.use('bh_clerk', m+xs[1], 1.4, zo-.66, 11.9)
    # inside: racks to the ceiling, a stool, a lamp with a green hat, a kettle against regulations
    with k.at(m, 0, zb):
        k.rect(-l/2, 0, l/2, top, .02, PINED)
        with k.papered('bh_rack', 1.0):
            for x in xs:
                with k.at(x-1.0, .98, 0):
                    k.rect(0, 0, 2.0, 1.75, .30, None)
        for x in xs:
            k.box(x-1.02, .96, .02, x+1.02, 2.76, .293, MAHOGD, 'bd')
        k.box(-l/2, .90, 0, l/2, .97, .62, MAHOGD, '', bevel=.01)
        k.box(-l/2, 0, 0, l/2, .90, .56, PINED, 'bd')
        k.floor(-l/2, 0, l/2, 3.03, top-.01, ('boards', rgb(210, 190, 150)), up=False)
        for x in (-1.6, 1.9):
            k.put('stool_bar', x, 0, 1.45, 20*x, tint=rgb(60, 40, 90))
            k.drum(x, 1.45, .17, 0, .7)
        k.put('pr_letters', xs[0]+.5, .97, .42, 10)
        k.put('pr_dater', xs[1]+.6, .97, .44, 60)
    for e, x in ((-1, a), (1, b)):                            # its sides
        with k.at(x, 0, (zb+zo)/2, turn=90*e):
            if e < 0:
                k.rect(-1.55, 0, 1.55, top, 0, PINE)
            else:
                k.plate([(-1.55, 0), (-.32, 0), (-.32, 2.05), (.58, 2.05), (.58, 0), (1.55, 0), (1.55, top), (-1.55, top)], [], -.06, 0, PINE, edge=True)
            boards = [(-1.55+.31*j-.004, 2.16 if e > 0 and -.42 < -1.55+.31*j < .68 else .16, 0, -1.55+.31*j+.004, top-.24, .003) for j in range(1, 10)]
            k.boxes(boards, (G, rgb(84, 48, 28)), 'blrud')
            k.box(-1.55, top-.24, 0, 1.55, top, .05, PINED, 'b', bevel=.01)
            for u, v in (((-1.55, -.41), (.67, 1.55)) if e > 0 else ((-1.55, 1.55),)):
                k.box(u, 0, 0, v, .16, .04, PINED, 'bd', bevel=.01)
            for u, v, z in ((top, top+.07, .13), (top+.07, top+.16, .22), (top+.16, top+.20, .26)):
                k.box(-1.55 if e > 0 else -1.55-z*.4, u, -.10, 1.55+z*.4 if e > 0 else 1.55, v, z*.4+.04, PINED, 'b', bevel=.012)
            if e > 0:
                for x in (-.365, .625):                       # the clerks' door: open, because it is hot in there, or because of the kettle
                    k.box(x-.045, 0, 0, x+.045, 2.08, .035, PINED, 'bd', bevel=.006)
                k.box(-.45, 2.05, 0, .71, 2.14, .035, PINED, 'b', bevel=.006)
                k.box(.585, .012, -.95, .625, 2.04, -.07, PINE, '')
                for s_ in (-1, 1):
                    f_ = .605+s_*.020
                    for y0, y1 in ((.18, .86), (.98, 1.92)):
                        for z0, z1 in ((-.86, -.55), (-.47, -.16)):
                            k.box(min(f_, f_+s_*.010), y0, z0, max(f_, f_+s_*.010), y1, z1, PINE, 'l' if s_ > 0 else 'r', bevel=.004)
                    k.box(min(f_, f_+s_*.05), 1.0, -.90, max(f_, f_+s_*.05), 1.03, -.87, BRASS, bevel=.008)
                frame(k, 'bh_fares', -.75, 1.72, .56, .80, PINED, border=.03)
    with k.at(b, 0, (zb+zo)/2, turn=-90):
        k.plate([(-1.55, 0), (-.58, 0), (-.58, 2.05), (.32, 2.05), (.32, 0), (1.55, 0), (1.55, top), (-1.55, top)], [], .055, .06, PINED)
    with k.at(a, 0, (zb+zo)/2, turn=90):
        k.rect(-1.55, 0, 1.55, top, .06, PINED)
    k.slab([(a-.1, zb), (b+.1, zb), (b+.1, zo+.02), (a-.1, zo+.02)], top+.199, ('boards', rgb(150, 126, 90)))
    for x in xs[:2]:
        with k.at(m+x, 2.62, zb+1.75):
            k.tube([(0, .33, 0), (0, .08, 0)], .006, BLACK, 5)
            k.lathe([(.17, -.02), (.05, .07), (.03, .10), (0, .102)], 16, (G, rgb(20, 90, 54), SHINY), cap=False)
            k.lathe([(0, .068), (.045, .066), (.165, -.02)], 16, ('stucco', rgb(255, 232, 190), LIT), ao=.12, cap=False)
            k.lathe([(0, -.02), (.028, .0), (.028, .04)], 10, ('stucco', rgb(255, 236, 200), LIT), ao=.9, cap=False)
        k.lamp(m+x, 2.56, zb+1.75, times(BULB, 1.7), .06)
    for i in range(9):                                        # cresting: iron lilies along the edge, but for where the board stands
        for e in (-1, 1):
            x = m+e*(l/2-.16*i-.10)
            if abs(x-m) > 2.95:
                k.tube([(x, top+.20, zo+.20), (x, top+.40, zo+.20)], .010, PRUSS, 5)
                k.lathe([(.0, top+.38), (.026, top+.42), (0, top+.50)], 8, BRASS, (x, 0, zo+.20), cap=False)
    k.box(a-.05, top+.26, zo+.19, m-2.9, top+.285, zo+.21, PRUSS)
    k.box(m+2.9, top+.26, zo+.19, b+.05, top+.285, zo+.21, PRUSS)


FLAP = 5.30, 1.62                                             # what the game draws: rows of leaves


def hall_board(k, zo):
    """The flap board, 1971: it stands on the roof of the ticket office and is the only thing in the hall that hurries."""
    m = sum(OFFICE)/2
    fw, fh = FLAP
    y0 = 3.40
    with k.at(m, y0, zo+.02):
        steel = (G, rgb(44, 46, 50), SHINY)
        k.box(-fw/2-.10, -.10, -.36, fw/2+.10, fh+.56, 0, steel, 'f', bevel=.02)
        k.plate(rect(0, -.10, fw+.20, fh+.66), [rect(0, 0, fw, fh)], 0, .05, steel, edge=True)
        k.picture('bh_flap0', -fw/2, 0, fw/2, fh, .002)
        k.picture('bh_flaptop', -fw/2, fh+.03, fw/2, fh+.03+fw*66/860, .052)
        k.mark('bh_flap', -fw/2, 0, .012, 0)
        for x in (-fw/2+.4, fw/2-.4):
            k.box(x-.05, -.30, -.24, x+.05, -.10, -.14, steel)
        with k.at(0, 0, .05):
            k.boxes([(-fw/2, fh+.50, 0, fw/2, fh+.555, .16)], steel)
            k.box(-fw/2+.1, fh+.485, .02, fw/2-.1, fh+.50, .14, ('stucco', rgb(255, 250, 236), LIT), 'u', ao=.14)
        for x in (-1.6, 0, 1.6):
            k.lamp(x, fh+.44, .30, times(TUBE, .42), .10, (0, -.86, -.5), -.1, .6)
    k.uses.append(('bh_flaps', (m, y0, zo), -400.))


def hall_left(k, r, h):
    """What people leave behind, by the hour, and over it everywhere they might have gone."""
    s = k.site
    mid = -WALL-s.d/2
    with k.against('left'):
        def at(z):
            return -(z-mid)
        z0, w, tall = -2.55, 1.30, 1.94
        for i in range(4):
            a = at(z0-i*w)
            k.box(a, .10, 0, a+w, .10+tall, .52, (G, rgb(126, 136, 138), SHINY), 'bd', bevel=.006)
            k.box(a+.02, 0, .04, a+w-.02, .10, .46, BLACK, 'bd')
            k.picture('bh_lockers', a+.02, .12, a+w-.02, .08+tall, .5215, tint=(rgb(255, 255, 255), rgb(236, 244, 250))[i % 2])
        a, b = at(z0), at(z0)+4*w
        k.solid(a, 0, b, .54, 0, 2.05, True)
        k.box((a+b)/2-1.1, 2.12, .10, (a+b)/2+1.1, 2.50, .14, BLACK, 'b', bevel=.004)
        k.picture('bh_luggage', (a+b)/2-1.085, 2.126, (a+b)/2+1.085, 2.494, .1415)
        k.use('bh_locker', a+w*1.5, 1.1, .62, 1.1)
        k.mark('bh_lockdoor', a+w*1.5, 1.02, .525, 0)
        k.seat('browse', a+w*2.7, 1.08, 180, 'ActWork', 0, -1)
        for i, (q, t) in enumerate((('bh_case', rgb(110, 60, 40)), ('bh_case_b', rgb(52, 74, 92)))):
            k.put(q, a+w*3.4+.32*i, 0, .78+.05*i, 90-12*i, tint=t)
        ww = 5.0
        hh = ww*560/960
        y = h-.42-hh
        frame(k, 'bh_map', (a+b)/2-.1, y+hh/2, ww, hh, (G, rgb(70, 26, 20), SHINY), z=.02, border=.10, deep=.05)
        for q in (-1.5, 1.5):                                 # a lamp in a bracket either side, over the picture's foot
            k.lamp((a+b)/2+q, h-.35, 1.3, times(BULB, .75), .08, (0, -.72, -.69), .0, .6)
            k.tube([((a+b)/2+q, h-.24, .10), ((a+b)/2+q, h-.22, .9), ((a+b)/2+q, h-.30, 1.24)], .014, PRUSS, 7)
            k.lathe([(.10, h-.40), (.05, h-.32), (.02, h-.28)], 14, PRUSS, ((a+b)/2+q, 0, 1.28), cap=False)
            k.lathe([(0, h-.405), (.09, h-.398)], 14, ('stucco', rgb(255, 236, 200), LIT), ((a+b)/2+q, 0, 1.28), ao=.5, cap=False)
    # the corner behind the lockers: a barrow, a trunk that has been to London
    k.put('bh_trunk', -6.75, 0, -8.55, 84)
    k.solid(-7.1, -9.05, -6.4, -8.05, 0, .5)
    k.put('bh_case_b', -6.72, .53, -8.62, 100, tint=rgb(140, 100, 60))


def hall_right(k, r, h):
    """The booth, the scales, the sheets with the times, a machine for a penny; at the back the doors to the trains."""
    s = k.site
    x1, zb = s.w/2, -WALL-s.d
    mid = -WALL-s.d/2
    with k.against('right'):
        def at(z):
            return z-mid
        z = -8.35
        k.put('bh_booth', at(z), 0, .43)
        k.solid(at(z)-.88, 0, at(z)+.88, .83, 0, 2.1, True)
        k.use('bh_booth', at(z)-.42, 1.2, .95, 1.1)
        k.mark('bh_eye', at(z)-.045, 1.27, .43, -90)          # the lens, looking at whoever sits
        k.mark('bh_sit', at(z)-.46, 0, .43, 90)
        k.mark('bh_strip', at(z)+.21, .665, .845, 0)
        z = -6.35
        k.put('bh_weigher', at(z), 0, .34)
        k.solid(at(z)-.30, 0, at(z)+.30, .66, 0, 1.7)
        k.use('bh_weigh', at(z), 1.2, .80, 1.0)
        k.mark('bh_card', at(z), .545, .335, 0)
        z = -4.35
        k.box(at(z)-1.05, 1.60, 0, at(z)+1.05, 2.42, .05, PINED, 'b', bevel=.012)
        for i in range(4):
            k.picture('bh_tt', at(z)-.98+i*.50, 1.65, at(z)-.98+i*.50+.46, 2.37, .0515)
        k.seat('browse', at(z)-.3, .95, 180, 'ActRead', 0, -1)
        k.put('bh_machine', at(-2.62), 0, .18)
        k.solid(at(-2.62)-.20, 0, at(-2.62)+.20, .34, 0, 1.5)
        for i, z in enumerate((-2.75, -4.35, -5.95)):
            frame(k, f'bh_poster{i}', at(z), 3.38, 1.02, 1.496, PINED, z=.01, border=.05, deep=.04)
        frame(k, 'bh_notice', at(-5.62), 1.98, .60, .44, PINED, z=.0, border=.03)
        k.put('bh_bin', at(-3.2), 0, .30)
        k.drum(at(-3.2), .30, .20, 0, .8)
    # ---- to the trains
    with k.at(4.98, 0, zb):
        q = arch(0, 0, 2.7, 3.55)
        k.plate(q.grown(.22), [q], 0, .14, SANDS, edge=True)
        k.box(-.18, 3.50, .0, .18, 3.92, .20, SANDS, 'b', bevel=.02)
        sp = 3.55-1.35
        # behind it the platforms, as far as one can see them through old glass
        k.poly(np.c_[q.p, np.full(len(q.p), .022)], ('@bh_beyond', None, LIT), .045, uv=[(.5+x_/2.7, 1-y_/3.56) for x_, y_ in q.p], n=(0, 0, 1.))
        k.box(-.05, 0, .022, .05, sp, .034, PINED, 'bd')
        for e in (-1, 1):                                     # a pair of doors with ground glass; day and lamps come through
            for a_, b_ in ((.004, 1.33),):
                x0, x1_ = sorted((e*a_, e*b_))
                k.plate(hole(x0, 0, x1_, sp), [hole(x0+.12, .98, x1_-.12, sp-.12)], .024, .065, PINED, edge=True)
                k.box(x0+.14, .20, .065, x1_-.14, .84, .077, PINED, 'b', bevel=.01)
                k.box(e*.10-.02, 1.02, .06, e*.10+.02, 1.34, .085, BRASS, 'b', bevel=.004)
                k.boxes([((x0+x1_)/2-.012, .98, .024, (x0+x1_)/2+.012, sp-.12, .055), (x0+.12, 1.62, .024, x1_-.12, 1.644, .055)], PINED)
        k.box(-1.37, sp-.02, 0, 1.37, sp+.08, .10, PINED, 'b', bevel=.012)
        for t in (45, 90, 135):
            a_ = math.radians(t)
            k.bars([(.42*math.cos(a_), sp+.06+.42*math.sin(a_), .03)], [(1.34*math.cos(a_), sp+1.33*math.sin(a_), .03)], .035, PINED)
        k.tube([(.42*math.cos(t), sp+.06+.42*math.sin(t), .03) for t in np.linspace(0, math.pi, 13)], .020, PINED, 5)
        k.box(-.98, 3.98, .02, .98, 4.38, .06, BLACK, 'b', bevel=.006)
        k.picture('bh_totrains', -.965, 3.985, .965, 4.371, .0615)
        k.lamp(0, 1.9, .55, (.62, .72, .72), .5)
        k.use('bh_ride', 0, 1.2, .35, 1.45)
        k.seat('work', 1.86, .95, -14, 'ActStand', 0, -1, post='porter')
    k.put('bh_barrow', 7.02, 0, zb+.62, -20)
    k.drum(7.02, zb+.62, .24, 0, 1.2)
    with k.against('back'):                                   # the hall's clock, over the way out to them
        k.put('pr_clockface', 4.98, 5.02, .02, scale=1.62)
        k.mark('pr_clock', 4.98, 5.02, .090, 0)
    k.uses.append(('pr_clock', (4.98, 5., zb+.1), -400.))


def hall_middle(k, r, zo, dx):
    s = k.site
    for i, (x, z) in enumerate(((-4.15, -5.35), (-.95, -5.35))):
        k.put('bh_bench', x, 0, z)
        k.solid(x-1.28, z-.44, x+1.28, z+.44, 0, .95)
        for e in (-1, 1):
            for j in (-.78, .0, .78):
                if (i, e, j) == (0, 1, 0.):
                    continue
                act = ('ActSitRead', 'ActSit', 'ActSitTalk')[(i+int(j > 0)+(e > 0)) % 3]
                k.seat('bench', x+j, z+e*.30, 0 if e > 0 else 180, act, .03, 10+i*2+(e > 0), (x+j, z+e*.84))
    for q, x, z, t, c in (('bh_case', -2.58, -5.02, 80, rgb(60, 80, 70)), ('bh_case_b', -2.50, -5.55, 96, rgb(150, 60, 50)), ('bh_case', .62, -4.85, 12, rgb(120, 86, 54)), ('bh_luggage_heap', -5.85, -1.30, 14, None)):
        if c is None:
            k.put(q, x, 0, z, t)
        else:
            k.put(q, x, 0, z, t, tint=c)
    k.solid(-6.3, -1.62, -5.4, -.98, 0, .7)
    for x in (-3.2, 0.):                                      # under the windows
        with k.against('front'):
            radiator(k, -x-.85, -x+.85, .14, .74, PRUSS)
    k.put('umbrella', .42, 0, -5.80, 0, 9, tint=rgb(28, 30, 40))
    for i in range(2):
        k.seat('queue', OFFICE[0]+1.45+.1, zo+1.55+i*.80, 180, ('ActWait', 'ActPhone')[i], 0, -1)
    k.seat('stand', 2.9, -7.3, 205, 'ActLookUp', 0, -1)       # everybody ends by looking at the board
    k.seat('stand', 1.7, -6.9, 195, 'ActWait', 0, -1)
    k.seat('stand', -2.4, -2.6, 178, 'ActLookUp', 0, -1)
    k.uses.append(('bh_ann', (0, 4., -6.), -400.))
    k.mark('bh_horn', -.5, 4.9, -6.0, 0)


# ==================================================================================================== the Refreshment Room
CHOC, CHOCD = (G, rgb(92, 54, 38), SHINY), (G, rgb(64, 38, 28), SHINY)
IVORYW = ('stucco', rgb(244, 232, 200))
ISLAND = [(-2.75, None), (-2.75, -6.35), (-2.05, -5.72), (2.05, -5.72), (2.75, -6.35), (2.75, None)]     # None: the back wall
TOPH = 1.02


def lincrusta(k, a, b, top):
    with k.papered('anaglypta', .86, rgb(146, 88, 60), True):
        k.rect(a, 0, b, top, 0, None)


def buffet(k):
    s, r = k.site, Random(1955)
    w, d, h = s.w, s.d, 5.6
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    bay = (s.right-s.left)/7
    bays = [s.left+bay*(i+.5) for i in range(7)]
    cuts, dx = rail_front(k, bays, 2, blind=(4, 5, 6), words='REFRESHMENT  ROOM')
    rail_shell(k, cuts, h, ('rf_lino', 1.64, 0xFFFFFFFF, True), lincrusta, IVORYW, CHOCD, CHOC)
    room_plaster(k, h)
    pilasters(k, h)
    island(k, r, zb)
    sideboard(k, r, h, zb)
    buffet_left(k, r, h)
    buffet_right(k, r, h)
    buffet_windows(k, r, bays)
    for x, z in ((-3.95, -3.3), (3.95, -3.3)):
        k.put('rf_lustre', x, h, z, 20*x)
        k.lamp(x, h-.92, z, times(BULB, 4.4), .40)
    k.mark('keeper_oldwoman', 0, 0, 0)
    k.mark('steam', 0, 0, 0)
    k.uses.append(('bh_ann', (0, 4., -4.), -400.))
    k.mark('bh_horn', 5.6, 4.6, -1.2, 0)
    k.marks.update(eye=(.6, 1.6, -3.4), name='Refreshment Room', height=h, high=True)


def room_plaster(k, h):
    """1908 in plaster: a cornice with teeth, two great panels, a rose for each lamp; coloured in tea since."""
    s = k.site
    x0, x1, zf, zb = -s.w/2, s.w/2, -WALL, -WALL-s.d
    cream = ('stucco', rgb(238, 226, 196))
    k.floor(x0, zb, x1, zf, h, cream, up=False, cell=1.4)
    cornice_in(k, h, .26, cream)
    n = int(s.w/.30)
    for z, e in ((zf, -1), (zb, 1)):
        k.boxes([(x0+.15+i*.30-.06, h-.34, min(z, z+e*.09), x0+.15+i*.30+.06, h-.25, max(z, z+e*.09)) for i in range(n)], cream, 'u')
    m = int(s.d/.30)
    for x, e in ((x0, 1), (x1, -1)):
        k.boxes([(min(x, x+e*.09), h-.34, zb+.15+i*.30-.06, max(x, x+e*.09), h-.25, zb+.15+i*.30+.06) for i in range(m)], cream, 'u')
    for a, b in ((x0+.7, -.35), (.35, x1-.7)):
        for grow, t in ((0., .05), (.16, .025)):
            q = [(a+grow, zb+.8+grow), (b-grow, zb+.8+grow), (b-grow, zf-.8-grow), (a+grow, zf-.8-grow)]
            k.sweep(q, [(-t, h), (-t*.8, h-t*.7), (0, h-t), (t*.8, h-t*.7), (t, h)], cream, side=1.)
    for x in (-3.95, 3.95):
        with k.at(x, h, -3.3, tilt=180):
            k.lathe([(.55, 0), (.52, .03), (.46, .03), (.44, .015), (.30, .02), (.27, .05), (.12, .07), (0, .07)], 28, cream, cap=False)
    k.solid(-.01, zb-.01, .01, zb, 0, .1)


def pilasters(k, h):
    """Flat columns of plaster between the pictures, and a frieze of small wreaths they carry."""
    s = k.site
    cream, gold = ('stucco', rgb(250, 240, 214)), ('gilt', rgb(214, 184, 120))
    for side, long, at in (('left', s.d, (-4.3, -1.15, 2.35, 4.3)), ('right', s.d, (-4.3, -2.25, .28, 2.35, 4.3)), ('back', s.w, (-6.05, -2.75, 2.92, 6.05))):
        with k.against(side):
            for x in at:
                k.box(x-.17, 1.53, 0, x+.17, h-.86, .045, cream, 'bd', bevel=.008)
                k.box(x-.21, 1.53, 0, x+.21, 1.68, .065, cream, 'b', bevel=.012)
                k.box(x-.22, h-.98, 0, x+.22, h-.84, .085, cream, 'b', bevel=.018)
                k.box(x-.10, 1.78, .045, x+.10, h-1.10, .052, cream, 'b', bevel=.004)
            k.box(-long/2, h-.86, 0, long/2, h-.80, .06, cream, 'b', bevel=.012)
            n = int(long/.56)
            for i in range(n):
                with k.at(-long/2+long*(i+.5)/n, h-.57, .002, tilt=90):
                    k.lathe([(.12, 0), (.11, .014), (.092, .014), (.085, 0)], 12, gold if i % 2 else cream, cap=False)
                    k.lathe([(.035, 0), (.02, .014), (0, .016)], 8, gold, cap=False)


def cornice_in(k, h, c, m):
    """A cornice with a hollow in it, all round under the ceiling."""
    s = k.site
    x0, x1, zf, zb = -s.w/2, s.w/2, -WALL, -WALL-s.d
    k.sweep([(x0, zf), (x1, zf), (x1, zb), (x0, zb)], [(0, h-c), (.03, h-c), (.045, h-c*.8), (c*.45, h-c*.42), (c*.55, h-c*.42), (c*.9, h-c*.12), (c, h-.012), (c, h)], m, side=-1.)


def island(k, r, zb):
    """1955: a horseshoe of duck-egg glass and chrome set down in the middle of 1908. Whoever serves in it is on a stage and knows it."""
    pts = [np.array((x, zb+(FLAP_+.08 if not i else 0) if z is None else z)) for i, (x, z) in enumerate(ISLAND)]
    deep, top = .58, (G, rgb(234, 228, 206), SHINY)
    for i, (p, q) in enumerate(zip(pts[:-1], pts[1:])):
        e = (q-p)/np.linalg.norm(q-p)
        l = float(np.linalg.norm(q-p))
        turn = math.degrees(math.atan2(-e[1], e[0]))
        with k.at((p[0]+q[0])/2, 0, (p[1]+q[1])/2, turn=turn):   # x along, +z to the public
            k.box(-l/2, 0, -.12, l/2, .14, -.09, BLACK, 'bd')
            n = max(1, int(round(l/.68)))
            k.rect(-l/2, .14, l/2, TOPH-.05, 0, DUCKG)
            k.boxes([(-l/2+l*j/n-.008, .14, 0, -l/2+l*j/n+.008, TOPH-.05, .008) for j in range(n+1)], STEEL, 'b')
            for y in (.14, .40, .66, TOPH-.075):
                k.box(-l/2, y, 0, l/2, y+.018, .012, STEEL, 'b')
            k.box(-l/2-.10, TOPH-.045, -deep, l/2+.10, TOPH, .07, top, '', bevel=.006)
            k.box(-l/2-.12, TOPH-.043, .066, l/2+.12, TOPH-.002, .076, STEEL, '')
            k.box(-l/2, 0, -deep+.05, l/2, TOPH-.05, -deep+.07, (G, rgb(214, 206, 180)), 'd')
            k.solid(-l/2-.10, -deep, l/2+.10, .07, 0, TOPH)
            k.tube([(-l/2+.05, .20, .11), (l/2-.05, .20, .11)], .017, STEEL, 8)
            for x in np.linspace(-l/2+.15, l/2-.15, max(2, int(l/1.1)+1)):
                k.tube([(x, .20, .11), (x, .16, 0)], .012, STEEL, 6, cap=False)
    with k.at(pts[0][0], 0, pts[0][1], turn=-90):              # the end towards the kitchen door, its flap up; x along the counter
        k.box(-.004, 0, -deep+.05, .02, TOPH-.045, 0, DUCKG, 'dr')
        flap_up(k, -.07, TOPH-.02, -deep, .07, FLAP_-.12, top, DUCKG)
    # stools round it, bolted down after the visit of the Rovers
    seats = [(-1.55, -5.18, 180), (-.75, -5.18, 180), (.05, -5.18, 180), (-3.30, -7.05, 90), (-3.30, -7.95, 90), (3.30, -7.05, -90), (3.30, -7.95, -90)]
    for i, (x, z, t) in enumerate(seats):
        k.put('rf_stool', x, 0, z)
        k.drum(x, z, .18, 0, .72)
        a = math.radians(t)
        u, v = math.sin(a), math.cos(a)
        k.seat('bar', x, z, t, ('ActSit', 'ActSitTalk', 'ActSitRead')[i % 3], .30, 20+i//2, (x-.52*u, z-.52*v), cup=(x+.56*u+.10*v, TOPH+.002, z+.56*v))
    c = -5.72-.26                                             # what stands on the long side
    for x, n, t in ((-1.02, 'rf_rocks', 'ROCK'), (-.44, 'rf_rolls', 'ROLL')):
        k.put('rf_stand', x, TOPH, c-.04)
        k.put(n, x, TOPH+.10, c-.04, 20)
        k.put('rf_dome', x, TOPH+.095, c-.04)
        del t
    k.put('rf_stand', -1.60, TOPH, c-.04)                     # the sandwich and its dome are the game's: it lifts them
    k.mark('rf_domed', -1.60, TOPH+.10, c-.04, 0)
    with k.at(-1.60, TOPH, c+.155, tilt=-16):
        k.picture('rf_dome', -.055, 0, .055, .06, .001)
        k.box(-.055, 0, -.002, .055, .06, .0005, ('stucco', rgb(238, 232, 214)))
    k.put('rf_tilly', 1.52, TOPH, c-.10, 180-14)
    k.solid(1.28, c-.32, 1.76, c+.14, TOPH, TOPH+.45)
    k.put('rf_jar', 1.02, TOPH, c+.02)
    k.put('charity', 2.02, TOPH, c-.02, -30)
    k.put('rf_ladle', .62, TOPH, c-.16)
    k.mark('rf_tray', .28, TOPH+.001, c+.06, 0)               # what she has asked for stands here
    k.use('h_rf_tea', .28, 1.0, -5.45, 1.35)
    k.use('h_rf_sand', -1.60, 1.0, -5.45, 1.05)
    k.use('rf_her', -.2, 1.4, -6.95, 11.9)
    for x, z, t in ((-2.60, -7.3, 90), (2.60, -7.5, -90)):
        k.put('rf_things', x, TOPH, z, t)
    k.put('paper', 2.62, TOPH, -8.4, 80)
    k.seat('serve', -.30, -6.92, 0, 'ActWork', 0, -1, post='keeper')
    k.seat('serve', 1.05, -7.10, -10, 'ActStand', 0, -1, post='counter')
    k.seat('queue', .55, -5.02, 180, 'ActTalk', 0, -1)
    for x in (-1.65, -.55, .55, 1.65):                        # four cones on long flexes: the light is on the food, which is brave
        k.put('rf_cone', x, 5.6, -5.95)
        k.lamp(x, 5.6-3.33, -5.95, times(BULB, .95), .05, (0, -1, 0), -.25, .45)


def sideboard(k, r, h, zb):
    """What was left of 1908: mahogany as high as a church, looking glass, and before it the urn."""
    a, b = -1.35, 2.42
    m, l = (a+b)/2, b-a
    with k.at(m, 0, zb):
        k.box(-l/2, 0, 0, l/2, .90, .56, MAHOG, 'bd', bevel=.008)
        n = 5
        for i in range(n):
            u, v = -l/2+l*i/n+.03, -l/2+l*(i+1)/n-.03
            k.box(u, .12, .56, v, .82, .575, MAHOG, 'b', bevel=.010)
            k.box((u+v)/2-.05, .74, .575, (u+v)/2+.05, .76, .592, BRASS, 'b', bevel=.004)
        k.box(-l/2-.03, .90, 0, l/2+.03, .945, .60, ('limestone', rgb(236, 232, 226), SHINY), 'b', bevel=.008)
        k.box(-l/2, .945, 0, l/2, 3.10, .05, MAHOGD, 'bd')
        for i in range(4):                                    # columns, an arch of glass in every bay
            x = -l/2+l*i/3+(.08 if i == 0 else -.08 if i == 3 else 0)
            k.lathe([(.050, .945), (.055, .98), (.036, 1.04), (.040, 1.6), (.034, 2.62), (.052, 2.70), (.056, 2.76)], 14, MAHOG, (x, 0, .13), cap=False)
            k.box(x-.07, 2.76, .05, x+.07, 2.86, .20, MAHOG, 'b', bevel=.01)
        for i in range(3):
            u, v = -l/2+l*i/3+.16, -l/2+l*(i+1)/3-.16
            q = arch((u+v)/2, 1.02, v-u, 1.66, .30)
            k.plate(q.grown(.06), [q], .05, .085, MAHOG, edge=True)
            k.poly(np.c_[q.p, np.full(len(q.p), .055)], ('chrome', rgb(150, 154, 148), SHINY), n=(0, 0, 1.))
            for y in (1.52, 1.98) if i != 1 else (2.12,):
                k.box(u, y-.018, .06, v, y, .24, MAHOG, 'b', bevel=.004)
        k.box(-l/2-.06, 2.86, 0, l/2+.06, 3.00, .30, MAHOG, 'b', bevel=.03)
        k.box(-l/2-.10, 3.00, 0, l/2+.10, 3.08, .38, MAHOG, 'b', bevel=.02)
        k.solid(-l/2, 0, l/2, .60, 0, 1.0)
        k.put('rf_urn', 0, .945, .30)
        k.mark('rf_tap', -.25, .945+.115, .585, 0)
        for x in (-1.45, -1.02):
            k.put('rf_cups', x, .945, .33, 90)
        k.put('rf_traypile', 1.36, .945, .30, 90)
        k.put('rf_cups', .86, .945, .33, 90)
        for x, y, q in ((-1.26, 1.98, 'rf_cuprow'), (-1.52, 1.52, 'rf_tins'), (-1.13, 1.52, 'rf_platestack'), (-.91, 1.52, 'd_teapot'), (-.20, 2.12, 'rf_cuprow'), (.36, 2.12, 'rf_jar'),
                        (1.26, 1.98, 'rf_cuprow'), (.92, 1.52, 'rf_platestack'), (1.19, 1.52, 'd_teapot'), (1.52, 1.52, 'rf_tins')):
            k.put(q, x, y, .15, 0 if q in ('rf_cuprow', 'rf_tins') else r.uniform(-30, 30), scale=.80 if q == 'rf_cuprow' and x == -.20 else 1.)
        k.box(-1.95, 3.18, .02, 1.95, 3.62, .08, MAHOGD, 'b', bevel=.015)
        k.picture('rf_name', -1.90, 3.20, 1.90, 3.20+3.80*92/860, .082)
        k.put('pr_clockface', 0, 4.36, .02, scale=1.75)
        k.mark('pr_clock', 0, 4.36, .096, 0)
        for x in (-1.3, 1.3):
            k.lamp(x, 2.70, .75, times(BULB, .55), .10, (0, -.5, -.86), -.2, .6)
    k.uses.append(('pr_clock', (m, 4.4, zb+.1), -400.))
    with k.at(0, 0, zb):
        k.box(-2.42, 0, 0, -1.56, 2.06, .056, DUCKG, 'bd')    # the swing door to the kitchen
        for x in (-2.46, -1.52):
            k.box(x-.05, 0, 0, x+.05, 2.09, .08, CHOC, 'bd', bevel=.008)
        k.box(-2.53, 2.06, 0, -1.45, 2.18, .09, CHOC, 'b', bevel=.012)
        k.box(-2.38, .05, .056, -1.60, .30, .060, STEEL, 'b')
        with k.at(-1.99, 1.50, .056, tilt=90):
            k.lathe([(.16, 0), (.16, .014), (.13, .020), (.128, .004)], 26, STEEL, cap=False)
            k.lathe([(.128, .003), (0, .003)], 24, ('stucco', rgb(255, 222, 164), LIT), ao=.07, cap=False)
        frame(k, 'rf_menu', 4.45, 2.72, 1.62, 1.198, CHOCD, border=.05, deep=.04)
        frame(k, 'rf_1911', -4.6, 2.45, .96, .64, CHOCD, border=.045)
        frame(k, 'rf_wait', -3.45, 2.40, .56, .35, CHOCD, border=.03)


def buffet_left(k, r, h):
    """A hearth with an electric fire in it, and over it a glass that has seen everybody leave."""
    s = k.site
    mid = -WALL-s.d/2
    with k.against('left'):
        def at(z):
            return -(z-mid)
        z = at(-4.7)
        from room_parts import chimney
        with k.at(z, 0, 0):
            marble = ('granite', rgb(96, 92, 96), SHINY)
            k.box(-.98, 0, 0, -.52, 1.16, .20, marble, 'bd', bevel=.015)
            k.box(.52, 0, 0, .98, 1.16, .20, marble, 'bd', bevel=.015)
            k.box(-.98, .92, 0, .98, 1.16, .20, marble, 'b', bevel=.015)
            k.box(-1.08, 1.16, 0, 1.08, 1.22, .32, marble, 'b', bevel=.015)
            k.rect(-.52, 0, .52, .92, .02, ('brick_dark', rgb(120, 110, 104)))
            for e in (-1, 1):
                k.lathe([(.05, .12), (.055, .16), (.040, .22), (.044, .60), (.036, 1.0), (.052, 1.08), (.055, 1.12)], 14, ('gloss', rgb(180, 166, 140), SHINY), (e*.75, 0, .22), cap=False)
            k.box(-1.0, 0, .20, 1.0, .03, .62, 'slate', 'bd', bevel=.008)
            k.put('rf_heater', 0, .03, .22)
            k.lamp(0, .30, .42, (.62, .20, .05), .10)
            k.solid(-1.0, 0, 1.0, .34, 0, 1.2)
            k.solid(-1.0, .34, 1.0, .60, 0, .12)
            k.plate(rect(0, 1.42, 1.62, 1.72), [rect(0, 1.51, 1.44, 1.54)], 0, .06, 'gilt', edge=True)
            k.rect(-.72, 1.51, .72, 3.05, .012, ('chrome', rgb(196, 198, 190), SHINY))
            for q, x in (('mug', -.80), ('rf_cup_done', .62), ('d_mantelclock', 0)):
                k.put(q, x, 1.22, .16, r.uniform(-14, 14), **({'tint': rgb(90, 130, 140)} if q == 'mug' else {}))
        for z, t in ((-3.05, 0), (-6.35, 1)):
            frame(k, f'bh_poster{t}', at(z), 2.62, .92, 1.35, CHOCD, border=.045, deep=.035)
        for z in (-3.45, -5.95):                              # who is cold sits here
            for e in (0,):
                k.put('chair_plain', at(z), 0, .86, 180-30*(1 if z > -4.7 else -1)+180, tint=rgb(120, 70, 46))
                k.seat('table', at(z), .88, (-30 if z > -4.7 else 30)+(0), 'ActSit', .02, 61, (at(z), 1.42))
                k.drum(at(z), .86, .20, 0, .45)
                del e
    k.put('umbrella', -5.95, 0, -8.95, 0, 6, tint=rgb(40, 60, 50))
    k.put('coat', -6.22, 1.80, -7.9, 90, tint=rgb(110, 90, 60))
    k.put('coat', -6.22, 1.80, -8.3, 90, tint=rgb(40, 46, 60))
    del chimney


def table_for(k, r, x, z, chairs, number, stuff=True):
    """chairs: angles round the table a chair stands at, seen from its middle (0 to the street)."""
    k.put('rf_table', x, 0, z, 0)
    k.solid(x-.35, z-.35, x+.35, z+.35, 0, .73)
    k.put('rf_things', x+.02, .731, z-.16 if stuff else z+.2, 180*(not stuff))
    for i, a in enumerate(chairs):
        t = math.radians(a)
        u, v = math.sin(t), math.cos(t)
        k.put('chair_plain', x+.66*u, 0, z+.66*v, a+180+r.uniform(-7, 7), tint=(rgb(134, 80, 52), rgb(118, 68, 46))[i % 2])
        k.drum(x+.68*u, z+.68*v, .19, 0, .45)
        k.seat('table', x+.62*u, z+.62*v, a+180, ('ActSitTalk', 'ActEat', 'ActSit', 'ActSitRead')[(i+number) % 4], .02, number, (x+1.16*u, z+1.16*v), cup=(x+.20*u+.07*v, .731, z+.20*v-.07*u))


def buffet_right(k, r, h):
    """A long bench in red hide under the timetable, three tables that have been wiped in both senses."""
    s = k.site
    mid = -WALL-s.d/2
    pad = ('cloth', rgb(140, 40, 36), SHINY)
    from room_parts import bench
    with k.against('right'):
        def at(z):
            return z-mid
        bench(k, at(-8.6), at(-2.9), CHOC, pad, deep=.46, high=.47, back=1.02, role='table', table=lambda x: 40+int((x-at(-8.6))/1.92), gap=.95,
              cup=lambda x: (x, .731, .80))
        for q in k.seats[-5:]:                                # one comes in beside a table, not through it
            if any(abs(q.p[2]-z) < .35 for z in (-3.85, -5.75, -7.65)):
                q.way = (q.way[0], q.way[1], q.way[2]+.62)
        for i, z in enumerate((-3.85, -5.75, -7.65)):
            frame(k, ('bh_poster2', 'bh_map', 'rf_ice')[i], (1.31, -.98, -3.24)[i], 2.45, (.92, 1.55, .72)[i], (1.35, .904, 1.08)[i], CHOCD, border=.045, deep=.035)
            if i < 2:                                         # a light on a column
                k.put('tulip', (.28, 2.35)[i], 2.05, .066)
                k.lamp((.28, 2.35)[i], 2.17, .21, times(BULB, .55), .05)
    for i, z in enumerate((-3.85, -5.75, -7.65)):
        x = s.w/2-1.12
        k.put('rf_table', x, 0, z, 0)
        k.solid(x-.35, z-.35, x+.35, z+.35, 0, .73)
        k.put('rf_things', x+.1, .731, z-.2)
        k.put('chair_plain', x-.68, 0, z+.05, 90+r.uniform(-9, 9), tint=rgb(134, 80, 52))
        k.drum(x-.70, z+.05, .19, 0, .45)
        k.seat('table', x-.64, z+.05, 90, ('ActSitTalk', 'ActSit', 'ActEat')[i], .02, 40+i, (x-1.16, z+.05), cup=(x-.20, .731, z+.10))
        if i != 1:
            k.put(('rf_cup_done', 'rf_plate')[i//2], x+.05, .731, z+.14, 40)
    for q, x, z, t, c in (('bh_case', 4.0, -4.72, 100, rgb(130, 80, 44)), ('bh_case_b', 4.15, -6.72, 80, rgb(44, 66, 96))):
        k.put(q, x, 0, z, t, tint=c)


def buffet_windows(k, r, bays):
    """Tables in the windows. The one beside the door is hers: from there one sees who is late."""
    table_for(k, r, bays[0]+.05, -1.28, (-90, 90), 50)
    table_for(k, r, bays[3]-.32, -1.28, (-90, 90), 53)
    x = bays[1]
    k.put('rf_table', x, 0, -1.22)
    k.solid(x-.35, -1.57, x+.35, -.87, 0, .73)
    k.put('rf_things', x-.16, .731, -1.02, 180)
    for e in (-1, 1):
        k.put('chair_plain', x+e*.66, 0, -1.24, -90*e+4, tint=rgb(134, 80, 52))
        k.drum(x+e*.68, -1.24, .19, 0, .45)
    k.mark('rf_spot', x, .7312, -1.24, 0)
    k.use('rf_sit', x+.55, 1.0, -1.45, .85)
    k.put('bh_case_b', x-1.12, 0, -.78, 8, tint=rgb(96, 40, 44))
    table_for(k, r, -4.35, -7.35, (0, -90), 56, False)


def near_gpo(town):
    return 231.9, 366.4


PLACES = {'post_office': dict(build=post_office, fronts=('grand_door',), kinds=('office',), zones=('city',), near=near_gpo, size=(18.8, 10.6, 3.95), kind='shop',
                              hours=[()]+[(9, 17.5)]*5+[(9, 12.5)],
                              raw=('pr_card0', 'pr_card1', 'pr_card2'),
                              spare=('pr_needle', 'pr_parcel0', 'pr_parcel1', 'pr_parcel2', 'pr_parcel4', 'pr_hand_h', 'pr_hand_m', 'pr_stamper', 'pr_view0', 'pr_view1', 'pr_view2')),
          'booking_hall': dict(build=booking_hall, site=partial(sight, 'rail_west', w=15.2, d=12.6, h=6.0, door=3.2), size=(15.2, 12.6, 6.0), kind='works', walk='station', hours=[(5, 25)]*7,
                               spare=('bh_ticket', 'bh_card', 'pr_hand_h', 'pr_hand_m')),
          'buffet': dict(build=buffet, site=partial(sight, 'rail_east', w=12.5, d=9.0, h=5.6, at=-4.93, door=1.64), size=(12.5, 9.0, 5.6), kind='cafe', walk='cafe', hours=[(8, 21)]+[(6, 22)]*6,
                         spare=('mug', 'rf_cup', 'rf_cup2', 'rf_cup1', 'rf_cup_done', 'rf_sand', 'rf_sand1', 'rf_sand2', 'rf_crumbs', 'rf_dome', 'rf_plate', 'rf_stream', 'pr_hand_h', 'pr_hand_m'))}
assert shelf and LIT
