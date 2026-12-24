"""The public library's reading room, the Nordic seamen's church, and the kitchen of Mrs Pellow in a terraced house."""
import math
import os
from random import Random

import numpy as np
import shapely
from shapely.geometry import MultiPolygon, Polygon, box

import paint_d  # noqa: F401
import things_d  # noqa: F401
from kit import Hole, arch, rect, rgb
from room_kit import ALWAYS, FRONT, GLASS, LIT, ROOM, SHINY, WALL
from room_parts import counter, door_frame, door_leaf, frame, front_wall, glazed, hole, mouldings, panels, plain_door, radiator, steps_out

DEMO = 'D_DEMO' in os.environ                                 # for pictures without the game: what the game alone puts there
BRASS = 'gilt'
WARM, COOL = (1.0, .77, .55), (.86, 1.0, .93)
OAK, OAKD, OAKL = ('oak', rgb(222, 178, 126)), ('oak', rgb(176, 132, 92)), ('oak', rgb(232, 186, 132), SHINY)
IRON = ('gloss', rgb(26, 44, 38))
PLAY = -400.                                                  # the reach of something that lives by itself: nobody is asked


def times(c, k):
    return tuple(q*k for q in c)


# ==================================================================================================== what several rooms need
def to_sky(k, name, x0, y0, x1, y1, z, lean=0., tint=None, tiles=(1, 1)):
    """A picture that gets its light from the open sky behind it: bright by day, dark by night. Its face looks along z, but it
    is lit as if it looked away from the room, leaning up by lean degrees."""
    a = math.radians(lean)
    n = (0, math.sin(a), -math.cos(a))
    with k.of(shade=False):
        for i in range(tiles[0]):
            for j in range(tiles[1]):
                a0, a1 = x0+(x1-x0)*i/tiles[0], x0+(x1-x0)*(i+1)/tiles[0]
                b0, b1 = y0+(y1-y0)*j/tiles[1], y0+(y1-y0)*(j+1)/tiles[1]
                k._put([(a0, b0, z), (a1, b0, z), (a1, b1, z), (a0, b1, z)], np.tile(n, (4, 1)), ('@'+name, tint, 0), 1., [(0, 1), (1, 1), (1, 0), (0, 0)], [(0, 1, 2), (0, 2, 3)])


def round_picture(k, name, x, y, r, z, n=32):
    a = np.linspace(0, math.tau, n, endpoint=False)
    k.poly([(x+r*math.cos(t), y+r*math.sin(t), z) for t in a], ('@'+name, None), uv=[(.5+.5*math.cos(t), .5-.5*math.sin(t)) for t in a])


def panes_of(outer, rim, bars):
    """What is left of an opening between its frame and its bars: holes for a plate."""
    g = Polygon(outer.p).buffer(-rim, join_style=2)
    for b in bars:
        g = g.difference(b)
    out = []
    for q in g.geoms if isinstance(g, MultiPolygon) else [g]:
        q = q.simplify(.002)
        if q.area > .002:
            p = np.array(q.exterior.coords)[:-1]
            out.append(Hole(p if q.exterior.is_ccw else p[::-1]))
    return out


def shaped_window(k, h, m, bars=(), z=-.14, rim=.06, deep=.06, clear=.8, sun=None):
    """glazed() for an opening of any shape. bars: shapely shapes in the wall's plane. sun: the rectangle its light is told by."""
    cut = panes_of(h, rim, bars)
    for group, za, zb, front in ((FRONT, z, z+deep*.5, True), (ROOM, z-deep*.5, z, False)):
        with k.of(group=group):
            k.plate(h, cut, za, zb, m, front=front, back=not front)
    with k.of(group=GLASS):
        p = h.grown(-rim*.8).p
        k.poly(np.c_[p, np.full(len(p), z)], 'glass', uv=p-p.min(0), n=(0, 0, 1.))
    if sun:
        k.window(*sun, z, -1, clear)


def inner_front(k, holes, h, m, deep=.12):
    """The front wall as the room sees it."""
    w = k.site.w
    with k.against('front'):
        k.plate([(-w/2, 0), (w/2, 0), (w/2, h), (-w/2, h)], [Hole(q.p[::-1]*(-1, 1)) for q in holes], -deep, 0, m)


def lining(k, h, m, z=-.17, wide=.11):
    """What frames an opening of the front wall inside: boards against the wall's thickness, a moulding round it."""
    k.plate(h, [h.grown(-.018)], -WALL-.004, z, m, front=False, back=True)
    k.plate(h.grown(wide), [h.grown(-.018)], -WALL-.022, -WALL, m, front=False, back=True, edge=True)


def walls(k, h, m, back=(), left=(), right=()):
    s = k.site
    for side, long, cut in (('left', s.d, left), ('right', s.d, right), ('back', s.w, back)):
        with k.against(side):
            k.plate([(-long/2, 0), (long/2, 0), (long/2, h), (-long/2, h)], cut, -.2, 0, m)


def boarding(k, x0, x1, y0, y1, m, dark, board=.10, cap=None, foot=.13, z=.012, across=False):
    """Boards on a wall, in its frame: one face and the dark between them, for the narrow sides of real ones catch every lamp."""
    k.rect(x0, y0, x1, y1, z, m)
    n = max(1, int(round(((y1-y0) if across else (x1-x0))/board)))
    if across:
        q = [(x0, y0+(y1-y0)*i/n-.0045, z, x1, y0+(y1-y0)*i/n+.0045, z+.002) for i in range(1, n)]
    else:
        q = [(x0+(x1-x0)*i/n-.0045, y0+(foot or 0), z, x0+(x1-x0)*i/n+.0045, y1, z+.002) for i in range(1, n)]
    k.boxes(q, dark, 'blrud')
    if foot:
        k.box(x0, y0, 0, x1, y0+foot, z+.014, m, 'bd', bevel=.005)
    if cap:
        k.box(x0, y1-.012, 0, x1, y1+.036, z+.030, cap, 'b', bevel=.010)


def ceiling(k, h, m, holes=(), up=.3):
    """holes: (x0, z0, x1, z1)."""
    s = k.site
    with k.at(0, h, 0, tilt=90):
        k.plate([(-s.w/2, -WALL-s.d), (s.w/2, -WALL-s.d), (s.w/2, -WALL), (-s.w/2, -WALL)], [hole(*q) for q in holes], -up, 0, m)


def demo(k, name, *a, **b):
    if DEMO:
        k.put(name, *a, **b)


# ==================================================================================================== the public library
GRANITE, LIME = ('granite', rgb(200, 200, 205)), 'limestone'
BRONZE, PAINTED = ('gloss', rgb(40, 60, 50)), ('gloss', rgb(150, 160, 140))
DESK = ('oak', rgb(200, 150, 100), SHINY)


def library(k):
    """Kingsmere Free Public Library, 1906: a tall room under a ceiling of leaded glass, a gallery of iron all round."""
    s, r = k.site, Random(11)
    w, d = s.w, s.d
    h = min(s.h, 4.95)
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    green, cream = ('stucco', rgb(188, 200, 172)), ('stucco', rgb(242, 236, 216))
    gal = h > 4.6                                           # is there height for a gallery
    gy = h-2.27                                             # its floor
    long, pitch = 1.5, 1.86                                 # of the cases that stand out from the walls
    dx = float(np.clip(s.door, x0+2.6, x1-2.6))

    cx, ww, openings = library_front(k, dx, h)

    # ---- the shell
    with k.papered('d_parquet', .72):
        k.floor(x0, zb, x1, zf, 0, None)
    with k.papered('d_cork', 1.1):
        k.box(dx-.80, .001, zb+1.5, dx+.80, .006, -1.75, None, 'd')
    k.box(dx-.95, .001, -1.70, dx+.95, .014, -.42, ('cloth', rgb(96, 74, 52)), 'd')
    inner_front(k, openings, h, green)
    walls(k, h, green)
    lz1, lz0 = -4.9, max(zb+2.4, -11.4)                     # the light in the ceiling
    lx = min(2.2, w/2-3.2)
    ceiling(k, h, cream, [(-lx, lz0, lx, lz1)], .34)
    with k.at(0, h+.26, 0, tilt=90):
        to_sky(k, 'd_laylight', -lx, lz0, lx, lz1, 0, tiles=(3, 3))
        q = [(-lx+2*lx*i/3-.03, lz0, 0, -lx+2*lx*i/3+.03, lz1, .06) for i in (1, 2)]
        q += [(-lx, lz0+(lz1-lz0)*i/3-.03, 0, lx, lz0+(lz1-lz0)*i/3+.03, .06) for i in (1, 2)]
        k.boxes(q, ('gloss', rgb(214, 208, 190)), 'b')
    with k.at(0, h, 0, tilt=90):                            # its frame, and the ribs of the ceiling
        k.plate(hole(-lx-.26, lz0-.26, lx+.26, lz1+.26), [hole(-lx, lz0, lx, lz1)], 0, .09, cream, edge=True)
        k.plate(hole(-lx-.12, lz0-.12, lx+.12, lz1+.12), [hole(-lx, lz0, lx, lz1)], .09, .13, cream, edge=True)
        for z in (-2.6, zb+1.25):
            k.box(x0, z-.14, 0, x1, z+.14, .15, cream, 'b', bevel=.03)
        for e in (-1, 1):
            k.box(e*(w/2-1.55)-.14, zb+1.39, 0, e*(w/2-1.55)+.14, -2.74, .15, cream, 'b', bevel=.03)
    mouldings(k, w, d, h, cream, .17)

    library_cases(k, r, gal, gy, long, pitch)
    library_back(k, gal, gy, long)
    library_tables(k, r, long)
    library_left(k, r, dx, gal)
    library_desk(k, r, dx, h, gal, gy, long)

    with k.against('front'):
        a = sorted([-cx[0]-ww/2-.08, -cx[0]+ww/2+.08, -cx[1]-ww/2-.08, -cx[1]+ww/2+.08, -dx-1.1, -dx+1.1])
        for u, v in ((-w/2, a[0]), (a[1], a[2]), (a[3], a[4]), (a[5], w/2)):
            if v-u > .08:
                boarding(k, u, v, 0, 1.10, OAK, ('gloss', rgb(40, 24, 16)), .115, OAK)
        k.picture('d_silence', -dx-.42, 3.52, -dx+.42, 3.84, .012)
        k.box(-dx-.44, 3.50, 0, -dx+.44, 3.86, .009, OAKD, 'b')
    # ---- by lamplight
    for e in (-1, 1):
        for z in (-5.6, -8.2, -10.8):
            if z > zb+2:
                k.put('d_globe', e*(lx+.48), h, z)
                k.lamp(e*(lx+.48), h-1.22, z, times(WARM, 2.1), .14)
    for x in (cx[0]+.1, cx[1]):
        k.put('d_globe', x, h, -1.75)
        k.lamp(x, h-1.22, -1.75, times(WARM, 1.9), .14)
    k.mark('keeper_woman', 0, 0, 0)
    k.boundary([(dx+.02, dx+.92)])
    k.tread((0, 0, zf+.35), (0, 0, zb), w/2)
    k.marks.update(eye=(0., 1.6, -d*.5), name='Kingsmere Public Library', height=h)


def library_front(k, dx, h):
    """Granite, a portal of limestone between two great round-headed windows. Gives the windows' middles, their width, all openings."""
    s = k.site
    x0, x1 = -s.w/2, s.w/2
    door = hole(dx-.95, 0, dx+.95, 2.50)
    fan = hole(dx-.95, 2.66, dx+.95, 3.34)
    top = min(4.24, h-.42)
    ww = min(3.1, dx-1.95-x0-.5, x1-.5-dx-1.95)
    cx = (dx-1.95-ww/2-.10, dx+1.95+ww/2+.10)
    arches = [arch(c, .95, ww, top-.95) for c in cx]
    openings = [door, fan, *arches]
    front_wall(k, openings, GRANITE)
    with k.of(group=FRONT):
        for a, b in ((s.left, dx-1.52), (dx+1.52, s.right)):
            k.box(a, s.foot, 0, b, .62, .07, ('granite', rgb(150, 150, 158)), 'b', bevel=.02)
        for a in arches:                                    # a ring of limestone, a key, a sill
            k.plate(a.grown(.24), [a], 0, .07, LIME, edge=True)
            k.box(a.c[0]-.13, a.hi[1]-.02, 0, a.c[0]+.13, a.hi[1]+.36, .13, LIME, 'b', bevel=.02)
            k.box(a.lo[0]-.34, .80, 0, a.hi[0]+.34, .95, .16, LIME, 'b', bevel=.02)
            for q in (a.lo[0]+.3, a.hi[0]-.3):
                k.box(q-.09, .62, 0, q+.09, .80, .12, LIME, 'b', bevel=.015)
        for e in (-1, 1):                                   # pilasters
            c = dx+e*1.26
            k.box(c-.26, s.foot, 0, c+.26, .30, .20, LIME, 'b', bevel=.015)
            k.box(c-.21, .30, 0, c+.21, 3.42, .14, LIME, 'b', bevel=.012)
            k.boxes([(c-.165+q*.078, .42, .14, c-.165+q*.078+.036, 3.26, .152) for q in range(5)], LIME, 'b')
            k.box(c-.27, 3.42, 0, c+.27, 3.56, .22, LIME, 'b', bevel=.03)
            k.put('d_street_globe', dx+e*1.78, 2.55, 0)
            k.lamp(dx+e*1.78, 2.80, .36, times(WARM, .8), .13)
        k.box(dx-1.62, 3.56, 0, dx+1.62, 3.90, .17, LIME, 'b', bevel=.012)
        k.box(dx-1.74, 3.90, 0, dx+1.74, 4.02, .32, LIME, 'b', bevel=.03)
        k.poly([(dx-1.70, 4.02, .20), (dx+1.70, 4.02, .20), (dx, 4.46, .20)], LIME)
        for e in (-1, 1):
            k.bars([(dx+e*1.78, 4.04, .13)], [(dx, 4.50, .13)], .09, LIME, .30, up=(0, 0, 1))
        k.picture('d_libdate', dx-.34, 4.06, dx+.34, 4.27, .202)
        k.picture('d_libread', dx-1.15, 3.60, dx+1.15, 3.86, .172)
        fy = min(s.head-.62, 4.56)
        k.box(s.left, fy, 0, s.right, fy+.60, .05, LIME, 'b', bevel=.008)                                 # the frieze
        if s.head-fy > .62:
            k.box(s.left, fy+.58, 0, s.right, s.head, .16, LIME, 'b', bevel=.03)
        fw = min(7.0, s.w-.8)
        k.picture('d_libname', dx-fw/2, fy+.03, dx+fw/2, fy+.03+fw*84/1024*.92, .053)
        for e, c in ((-1, s.left), (1, s.right)):           # corners
            for q in range(7):
                a = c-e*(.62 if q % 2 else .44)
                k.box(min(c, a), .62+q*.56, 0, max(c, a), .62+q*.56+.54, .05, LIME, 'b', bevel=.02)
        k.box(dx+1.60, 1.16, 0, dx+2.04, 1.69, .010, BRONZE, 'b')
        k.picture('d_libhours', dx+1.62, 1.18, dx+2.02, 1.67, .012)
    # the doors: two leaves, the left one bolted
    door_frame(k, door, BRONZE, step='granite')
    steps_out(k, door, 'granite')
    leaf = ('oak', rgb(150, 104, 70))
    door_leaf(k, hole(dx-.02, 0, dx+.95, 2.50), leaf, glass=(1.10, 2.10), left=False, panels=1)
    for turn, group in ((0, FRONT), (180, ROOM)):
        with k.of(group=group), k.at(dx-.45, 0, -.12, turn=turn):
            k.plate([(-.43, .012), (.43, .012), (.43, 2.42), (-.43, 2.42)], [rect(0, 1.10, .60, 1.0)], 0, .022, leaf)
            k.box(-.30, .20, .022, .30, .96, .030, leaf, 'b', bevel=.007)
            k.box(-.375, .90, .022, -.335, 1.42, .030, BRASS, 'b')
    with k.of(group=GLASS):
        k.rect(dx-.75, 1.10, dx-.15, 2.10, -.12, 'glass', uv=[(0, 0), (.6, 0), (.6, 1), (0, 1)])
    k.window(dx-.75, 1.10, dx-.15, 2.10, -.12)
    lining(k, fan, ('gloss', rgb(226, 220, 200)))
    shaped_window(k, fan, BRONZE, [box(dx+q*.46-.012, 0, dx+q*.46+.012, 9) for q in (-1, 0, 1)], sun=(fan.lo[0]+.05, fan.lo[1]+.05, fan.hi[0]-.05, fan.hi[1]-.05))
    for a in arches:
        c, sp = a.c[0], a.hi[1]-ww/2
        bars = [box(c+q*ww/4-.022, 0, c+q*ww/4+.022, sp) for q in (-1, 0, 1)]+[box(c-ww, sp-.04, c+ww, sp+.04), box(c-ww, (sp+.95)/2-.016, c+ww, (sp+.95)/2+.016)]
        for q in (30, 60, 90, 120, 150):
            t = math.radians(q)
            o, u, v = np.array([c, sp]), np.array([math.cos(t), math.sin(t)]), np.array([-math.sin(t), math.cos(t)])*.016
            bars.append(Polygon([o+u*.42-v, o+u*2-v, o+u*2+v, o+u*.42+v]))
        ring = Polygon([(c+.45*math.cos(t), sp+.45*math.sin(t)) for t in np.linspace(0, math.pi, 17)])
        bars.append(ring.difference(ring.buffer(-.036)))
        lining(k, a, ('gloss', rgb(226, 220, 200)))
        shaped_window(k, a, BRONZE, bars, sun=(a.lo[0]+.06, 1.01, a.hi[0]-.06, sp+ww*.32))
        with k.against('front'):
            k.box(-a.hi[0]-.06, .90, -.18, -a.lo[0]+.06, .945, .07, OAK, 'b', bevel=.01)
            k.solid(-a.hi[0], 0, -a.lo[0], .20, 0, .9)
            radiator(k, -c-1.15, -c-.15, .14, .78, PAINTED)
            radiator(k, -c+.15, -c+1.15, .14, .78, PAINTED)
    k.use('door', dx+.46, 1.0, -.4)
    return cx, ww, openings


def library_cases(k, r, gal, gy, long, pitch):
    """The cases that stand out from the walls, their numbers on their ends; between them places to be alone; the gallery over them."""
    s = k.site
    w, d, zb = s.w, s.d, -WALL-s.d
    cream = ('stucco', rgb(242, 236, 216))
    n = max(2, int((d-2.2-4.6)/pitch)+1)
    zs = [-4.95-i*pitch for i in range(n)]
    deep, zg, label = long+.10, -4.18, 0
    slab = ('oak', rgb(190, 146, 104))
    for e, side in ((-1, 'left'), (1, 'right')):
        xw = e*w/2
        for i, z in enumerate(zs):
            for turn in (0, 180):
                for q in range(2):
                    k.put(f'd_bay{(i*3+q+(turn > 0)*2+(e > 0)) % 4}', xw-e*(.02+.375+q*.75), 0, z+(.004 if turn == 0 else -.004), turn)
            ex = xw-e*long
            k.box(min(ex, ex-e*.045), 0, z-.28, max(ex, ex-e*.045), 2.34, z+.28, OAK, 'd', bevel=.01)
            k.box(min(xw, ex-e*.07), 2.20, z-.30, max(xw, ex-e*.07), 2.27, z+.30, OAK, '', bevel=.012)
            with k.at(ex-e*.045, 0, z, turn=-90*e):
                k.plate(rect(0, .10, .54, 1.30), [rect(0, .20, .38, 1.10)], 0, .014, OAKD)
                k.box(-.18, 1.56, 0, .18, 1.84, .010, OAKD, 'b', bevel=.006)
                k.picture(f'd_class{min(label, 9)}', -.16, 1.58, .16, 1.82, .014)
                label += 1
            k.solid(min(xw, ex-e*.05), z-.28, max(xw, ex-e*.05), z+.28, 0, 2.3, True)
        for i in range(n-1):                                # between them: a carrel, or a radiator, a stool, a picture
            y = gy-.16 if gal else 2.5
            with k.at(xw, 0, (zs[i]+zs[i+1])/2, turn=-90*e):
                if i % 2 == (e > 0):
                    k.box(-.46, .72, 0, .46, .75, .52, OAK, '', bevel=.006)
                    k.box(-.46, .10, .02, -.42, .72, .50, OAK)
                    k.box(.42, .10, .02, .46, .72, .50, OAK)
                    k.box(-.46, .75, 0, .46, 1.12, .03, OAK, 'b')
                    k.put('d_openbook', -.05, .75, .27, 4)
                    k.put('d_pile', .32, .75, .22, 30)
                    k.put('d_chair', 0, 0, .74, 180+r.uniform(-9, 9))
                    k.solid(-.46, 0, .46, .52, 0, 1.1)
                    k.seat('table', 0, .72, 180, 'ActSitRead', .03, 20+i+10*(e > 0), (0, 1.28))
                    k.drum(0, .76, .20, 0, .45)
                    frame(k, ('d_plan1836', 'd_print')[i % 4 // 2], 0, 1.62, .46, .345, OAKD)
                else:
                    radiator(k, -.46, .46, .14, .86, PAINTED)
                    frame(k, ('d_print', 'd_plan1836')[i % 4 // 2], 0, 1.56, .42, .315, OAKD)
                    k.put('d_kickstool', .34, 0, .62)
                    k.seat('browse', -.18, .92, 118, 'ActBrowse')
                k.put('d_batten', 0, y, .72)
                k.lamp(0, y-.10, .72, times(COOL, .52), .10, (0, -1, 0), -.4, .5)
        if not gal:
            continue
        edge = xw-e*deep
        a0, a1 = min(xw, edge), max(xw, edge)
        k.box(a0, gy-.13, zb, a1, gy, zg, slab, 'd')
        k.floor(a0, zb, a1, zg, gy-.13, cream, up=False)
        k.box(min(edge, edge-e*.04), gy-.20, zb+1.25, max(edge, edge-e*.04), gy+.02, zg+.04, cream, '', bevel=.012)
        k.box(a0, gy-.20, zg, a1, gy+.02, zg+.04, cream, '', bevel=.012)
        iron_rail(k, (edge, zg-.02), (edge, zb+1.27), gy)
        for i in range(n-1):                                # columns between the cases, never before a number
            column(k, edge+e*.10, (zs[i]+zs[i+1])/2, gy-.13)
        with k.against(side):
            m = int((zg-zb-.4)/.76)
            for q in range(m):
                k.put(f'd_bay{(q*2+(e > 0)) % 4}', e*(zb+.45+(q+.5)*.76+WALL+d/2), gy, .02, scale=.955)
    if gal:                                                 # over the back wall a bridge joins the two
        b0, b1 = -w/2+deep, w/2-deep
        k.box(b0, gy-.13, zb, b1, gy, zb+1.25, slab, 'blrd')
        k.floor(b0, zb, b1, zb+1.25, gy-.13, cream, up=False)
        k.box(b0-.04, gy-.20, zb+1.21, b1+.04, gy+.02, zb+1.27, cream, '', bevel=.012)
        iron_rail(k, (b0, zb+1.25), (b1, zb+1.25), gy)
        for e in (-1, 1):
            column(k, e*2.0, zb+1.12, gy-.13)
        m = int((b1-b0-.1)/.76)
        for q in range(m):
            k.put(f'd_bay{(q*3+1) % 4}', (b0+b1)/2+(q-(m-1)/2)*.76, gy, zb+.02, scale=.955)


def library_back(k, gal, gy, long):
    """The clock on the rail of the bridge, where everybody can be late by it; under it the founder between two doors."""
    s = k.site
    w, zb = s.w, -WALL-s.d
    h = min(s.h, 4.95)
    with k.at(0, gy+.60 if gal else h-.95, zb+1.36 if gal else zb+.10):
        with k.at(0, 0, -.10, tilt=90):
            k.lathe([(.56, 0), (.60, .03), (.60, .07), (.555, .10), (.525, .105), (.515, .085)], 40, OAKD, cap=False)
            k.lathe([(.520, .082), (.530, .100), (.518, .108), (.508, .098)], 40, BRASS, cap=False)
        round_picture(k, 'd_clock', 0, 0, .515, -.018, 40)
        k.box(-.22, -.80, -.12, .22, -.50, -.02, OAKD, 'b', bevel=.02)
        k.mark('dclock_c', 0, 0, 0)
        k.use('dclock', 0, 0, 0, PLAY)
        demo(k, 'd_hand_h', 0, 0, -.010, roll=-28)
        demo(k, 'd_hand_m', 0, 0, .002, roll=-338)
    with k.against('back'):
        for e, word in ((-1, 'd_door_staff'), (1, 'd_door_local')):
            plain_door(k, e*2.62, OAKD, .84, 2.02, word)
            for q, c in enumerate((1.42, 3.62)):
                if c+.38 < w/2-long-.1:
                    k.put(f'd_bay{(q+(e > 0)*2) % 4}', e*c, 0, .01)
                    k.solid(e*c-.38, 0, e*c+.38, .27, 0, 2.2)
        panels(k, 1.96, 0, 2.30, OAK, .65)
        k.box(-.98, 2.30, 0, .98, 2.36, .05, OAK, 'b', bevel=.012)
        k.box(-.27, 0, .10, .27, .10, .64, OAKD, 'd', bevel=.012)
        k.box(-.22, .10, .15, .22, 1.10, .59, OAKD, 'ud', bevel=.012)
        k.box(-.26, 1.10, .11, .26, 1.17, .63, OAKD, '', bevel=.014)
        k.picture('d_founder', -.17, .62, .17, .86, .594)
        k.put('d_bust', 0, 1.17, .37, 26, scale=1.06)
        k.solid(-.27, .08, .27, .66, 0, 1.9)
        y = gy-.20 if gal else 2.7
        k.lamp(0, y-.10, 1.02, times(WARM, .55), .05, (0, -.75, -.66), .5, .9)
        with k.at(0, y, 1.05):
            k.lathe([(.055, -.09), (.035, -.03), (.012, 0)], 14, BRASS, cap=False)
            k.lathe([(0, -.085), (.045, -.080)], 14, ('stucco', rgb(255, 226, 176), LIT), ao=.7, cap=False)


def library_tables(k, r, long):
    """Four long tables, twelve green lamps, two dozen chairs nobody pushes in."""
    s, ty, seat = k.site, .765, 0
    out = min(2.02, s.w/2-long-2.15)                        # a narrow room has one row of tables, in the middle
    for e in (-1, 1) if out > 1.4 else (1,):
        for j, z in enumerate([-6.60, -9.80] if s.d > 13 else [-6.6]):
            x = e*out if out > 1.4 else 0.
            table_long(k, x, z, 1.24, 2.84, ty)
            for q in (-.95, 0, .95):
                k.put('d_lamp_green', x, ty+.012, z+q, 90)
                k.lamp(x, ty+.27, z+q, times(WARM, .62), .06, (0, -1, 0), -.12, .62)
                for u in (-1, 1):
                    zz, xx = z+q+r.uniform(-.05, .05), x+u*(.82+r.uniform(-.02, .10))
                    k.put('d_chair', xx, 0, zz, -90*u+r.uniform(-8, 8))
                    k.drum(xx, zz, .20, 0, .45)
                    k.seat('table', x+u*.84, zz, -90*u, ('ActSitRead', 'ActSitRead', 'ActSit')[seat % 3], .03, e+1+j*4, (x+u*1.30, zz))
                    seat += 1
                    t = r.random()
                    if t < .55:
                        k.put('d_openbook', x+u*.36, ty, zz+r.uniform(-.05, .05), 90*u+r.uniform(-14, 14))
                    elif t < .72:
                        k.put('d_pile', x+u*.34, ty, zz+.12, r.uniform(0, 360))
                    elif t < .82:
                        k.put(f'd_daily{r.randrange(4)}', x+u*.34, ty, zz, 90*u+r.uniform(-10, 10))


def library_left(k, r, dx, gal):
    """By the door on the left: the cards and what is to follow them; newspapers under the window; a wall of cases with its ladder."""
    s = k.site
    x0, d = -s.w/2, s.d
    cx, cz = dx-1.86, -2.62
    with k.at(cx, 0, cz, turn=90):
        catalogue(k, 1.62)
        for i, q in enumerate('ahp'):
            k.use(f'lookup_{q}', (i-1)*.50, 1.05, .30, .85)
        k.mark('drawers', 0, .86, 0)
        k.seat('browse', -.95, .46, 180, 'ActRead')
        k.put('d_plant', -.50, 1.39, -.26, 40, scale=.8)
        k.put('d_pile', .56, 1.39, -.24, 12)
    with k.at(cx-.26, 0, cz-1.62, turn=90):
        k.box(-.62, .70, -.32, .62, .73, .34, ('gloss', rgb(196, 186, 160)), '', bevel=.006)              # melamine, on tubes
        k.boxes([(a*.58-.015, 0, b*.28-.015, a*.58+.015, .70, b*.28+.015) for a in (-1, 1) for b in (-1, 1)], ('gloss', rgb(60, 58, 56)), 'ud')
        for i, q in enumerate((-.31, .31)):
            terminal(k, i, q, .73, -.06)
            k.put('stool_low', q, 0, .62, 20, tint=rgb(70, 96, 84))
            k.drum(q, .62, .17, 0, .45)
            k.seat('table', q, .60, 180, 'ActSit', .02, 40, (q, 1.05))
        k.lamp(0, 1.0, .20, (.03, .09, .045), .15, (0, 0, 1), -.1, .6)
        k.box(-.24, 1.16, -.20, .24, 1.46, -.19, ('gloss', rgb(230, 226, 214)), '')
        k.picture('d_moving', -.235, 1.165, .235, 1.455, -.187)
        k.boxes([(-.20, .73, -.21, -.18, 1.20, -.19), (.18, .73, -.21, .20, 1.20, -.19)], ('gloss', rgb(60, 58, 56)), 'd')
        k.solid(-.62, -.32, .62, .34, 0, 1.2)

    nx = (x0+.95+cx-.55)/2
    stand = min(1.75, cx-.70-(x0+1.0))
    with k.at(nx, 0, -1.92):                                # a desk of two slopes to read the papers at, standing
        for e in (-1, 1):
            k.box(e*(stand/2-.05)-.03, 0, -.24, e*(stand/2-.05)+.03, 1.04, .24, OAKD, 'd', bevel=.008)
        k.box(-stand/2+.08, .22, -.03, stand/2-.08, .30, .03, OAKD)
        k.box(-stand/2, 1.34, -.02, stand/2, 1.38, .02, OAKD, '', bevel=.008)
        for turn in (0, 180):
            with k.at(0, 0, 0, turn=turn), k.at(0, 1.36, .012, tilt=-52):
                k.box(-stand/2, -.58, -.016, stand/2, 0, 0, OAK, 'b')
                k.box(-stand/2, -.60, -.016, stand/2, -.565, .03, OAKD, 'b', bevel=.006)
                for q in range(4):
                    c = -stand/2+stand*(q+.5)/4
                    k.picture(f'd_daily{(q+(turn > 0)*2) % 4}', c-.196, -.555, c+.196, -.02, .003)
                for q in range(1, 4):                       # a rod between any two, never over the words
                    c = -stand/2+stand*q/4
                    k.box(c-.006, -.565, .003, c+.006, -.01, .010, BRASS, 'b')
            for q in (-1, 1):
                k.seat('browse', q*stand*.27, .78 if turn == 0 else -.78, 180-turn, 'ActRead')
        k.box(-.25, 1.38, -.005, .25, 1.56, .005, OAKD)
        for turn in (0, 180):
            with k.at(0, 0, 0, turn=turn):
                k.picture('d_newssign', -.235, 1.388, .235, 1.548, .008)
        k.solid(-stand/2, -.40, stand/2, .40, 0, 1.3)
        k.use('paper', 0, 1.1, -.62, 1.15)
    with k.at(nx-.1, 0, -3.62):                             # and those on rods
        for e in (-1, 1):
            k.boxes([(-.34, 0, e*.42-.02, -.30, .92, e*.42+.02), (.30, 0, e*.42-.02, .34, .92, e*.42+.02), (-.36, .92, e*.42-.025, .36, .96, e*.42+.025),
                     (-.32, .14, e*.42-.015, .32, .18, e*.42+.015)], OAKD, 'd')
        for q in range(6):
            k.put(f'd_rod{q % 4}', -.28+q*.112, .955, 0, roll=r.uniform(-2, 2))
        k.solid(-.36, -.44, .36, .44, 0, .95)
    with k.against('left'):                                 # along this wall the street is at the left end
        l0 = -d/2+.10
        m = 5
        for q in range(m):
            k.put(f'd_bay{(q*3) % 4}', l0+(q+.5)*.76, 0, .012)
            if gal:
                k.put(f'd_bay{(q*3+2) % 4}', l0+(q+.5)*.76, 2.30, .012)
        l1 = l0+m*.76
        k.box(l0-.02, 2.20, 0, l1+.02, 2.31, .30, OAK, 'b', bevel=.012)
        k.solid(l0, 0, l1, .28, 0, 2.4)
        if gal:
            k.box(l0-.02, 4.50, 0, l1+.02, 4.62, .31, OAK, 'b', bevel=.02)
            k.tube([(l0, 3.06, .292), (l1, 3.06, .292)], .013, BRASS, 8)
            k.put('d_ladder', l0+2.6*.76, 0, .297)
            k.solid(l0+2.6*.76-.24, .28, l0+2.6*.76+.24, 1.02, 0, 1.6)


def terminal(k, i, x, y, z):
    with k.at(x, y, z):
        k.put('d_terminal', 0, 0, 0)
        with k.at(0, .20, 0, tilt=-6):
            k.picture(f'd_opac{i}', -.128, -.098, .128, .108, .1355, tint=rgb(118, 118, 118), flags=ALWAYS)


def library_desk(k, r, dx, h, gal, gy, long):
    """On the right: where books go out and come back, and the iron stairs to the gallery behind it."""
    s = k.site
    x1, d = s.w/2, s.d
    bx, bz, y = dx+2.02, -3.62, 1.02
    be = min(x1-long-.02, bx+2.15)
    counter(k, [(bx, -1.34), (bx, bz-.03)], OAK, DESK, high=y, wide=.60, rail_m=None)
    counter(k, [(bx-.03, bz), (be, bz)], OAK, DESK, high=y, wide=.56, rail_m=None)
    k.put('d_tray', bx+.30, y, -1.76, 90)
    k.put('d_tray', bx+.44, y, -1.78, 88)
    k.put('d_stamp', bx+.10, y, -2.36, 90)
    k.put('d_pile', bx+.14, y, -2.80, 80)
    k.put('d_pile', bx+.40, y, -3.34, 10)
    k.put('d_openbook', bx+.20, y, -2.44, -88, scale=.8)
    k.lying('d_datelabel', bx+.05, -2.17, bx+.16, -2.02, y+.002, turn=1)
    with k.at(bx+.42, y, -2.98, turn=68):
        terminal(k, 0, 0, 0, 0)
    k.put('charity', bx+.06, y, -3.44, -90)
    k.put('d_lamp_green', bx+1.15, y, bz+.22)
    k.lamp(bx+1.15, y+.27, bz+.22, times(WARM, .55), .06, (0, -1, 0), -.12, .62)
    k.put('telephone', bx+1.62, y, bz+.24, 170, tint=rgb(196, 188, 164))
    k.put('mug', bx+.50, y, -2.60, 30, tint=rgb(200, 206, 190))
    with k.at(bx-.02, 0, -2.3, turn=-90):                   # its board, over the heads
        for q in (-.72, .72):
            k.tube([(q, h, 0), (q, 2.62, 0)], .004, BRASS, 5)
        k.box(-.80, 2.36, -.015, .80, 2.64, .015, OAKD, '', bevel=.008)
        for turn in (0, 180):
            with k.at(0, 0, 0, turn=turn):
                k.picture('d_enquire', -.77, 2.38, .77, 2.62, .018)
    for z, act in ((-1.98, 'ActWork'), (-2.86, 'ActStand')):
        k.seat('serve', bx+.96, z, -90, act)
    for z in (-1.75, -2.62):
        k.seat('queue', bx-.50, z, 90, 'ActWait')
    if x1-bx > 2.9:
        k.put('d_trolley', bx+1.90, 0, -1.16, 178)
        k.solid(bx+1.47, -1.38, bx+2.33, -.94, 0, 1)
    with k.against('right'):                                # here the street is at the right end
        boarding(k, d/2-3.89, d/2-.01, 0, 1.10, OAK, ('gloss', rgb(40, 24, 16)), .115, OAK)
        frame(k, 'd_donors', d/2-1.0, 1.86, .62, .85, OAKD, border=.05, deep=.03)
        frame(k, 'd_board', d/2-2.12, 1.80, 1.02, .68, OAK, border=.04)
    if gal:
        spiral(k, x1-.86, -3.36, .74, gy, start=200)
        k.solid(x1-1.48, -3.98, x1-.24, -2.74, 0, gy)


def column(k, x, z, y):
    """Cast iron, slender, with a ring and a leafed head."""
    k.lathe([(.085, 0), (.085, .05), (.06, .08), (.048, .12), (.040, .9), (.046, .92), (.046, .95), (.038, .97), (.034, y-.26), (.042, y-.24), (.042, y-.22), (.050, y-.10), (.085, y-.03), (.085, y)],
            14, IRON, (x, 0, z), cap=False)
    k.drum(x, z, .07, 0, y)


def iron_rail(k, a, b, y, high=.92):
    """The gallery's rail between two points (x, z): bars, rings between two bands, oak to lean on."""
    a, b = np.array(a, float), np.array(b, float)
    l = float(np.linalg.norm(b-a))
    m = (a+b)/2
    with k.at(m[0], y, m[1], turn=math.degrees(math.atan2(-(b-a)[1], (b-a)[0]))):
        k.box(-l/2, high-.05, -.035, l/2, high, .035, OAK, '', bevel=.016)
        k.boxes([(-l/2, q-.008, -.010, l/2, q+.008, .010) for q in (.09, .37, .53, high-.055)], IRON)
        n = max(2, int(round(l/.155)))
        x = np.linspace(-l/2, l/2, n+1)
        k.bars([(q, .09, 0) for q in x], [(q, high-.05, 0) for q in x], .012, IRON)
        ring = []
        t = np.linspace(0, math.tau, 9)
        for i in range(n):
            c = (x[i]+x[i+1])/2
            for a, b in zip(t[:-1], t[1:]):
                ring.append([(c+rr*math.cos(v), .45+rr*math.sin(v), 0) for rr, v in ((.056, a), (.072, a), (.072, b), (.056, b))])
        k.quads(ring, IRON, two=True)
        for q in np.linspace(-l/2, l/2, max(2, int(round(l/1.9))+1)):
            k.box(q-.020, 0, -.020, q+.020, high-.02, .020, IRON, 'ud')


def table_long(k, x, z, w, long, y):
    """Oak, green leather let into it, turned legs, a brass bar down the middle that carries the lamps."""
    with k.at(x, 0, z):
        k.box(-w/2, y-.045, -long/2, w/2, y, long/2, OAKL, '', bevel=.012)
        k.boxes([(e*(w/2-.31)-.20, y, -long/2+.10, e*(w/2-.31)+.20, y+.002, long/2-.10) for e in (-1, 1)], ('cloth', rgb(50, 84, 62)), 'd')
        k.box(-.070, y, -long/2+.16, .070, y+.012, long/2-.16, OAK, 'd', bevel=.004)
        k.boxes([(e*.060-.005, y+.012, -long/2+.18, e*.060+.005, y+.015, long/2-.18) for e in (-1, 1)], BRASS, 'd')
        k.boxes([(-w/2+.07, y-.13, -long/2+.07, -w/2+.095, y-.045, long/2-.07), (w/2-.095, y-.13, -long/2+.07, w/2-.07, y-.045, long/2-.07),
                 (-w/2+.07, y-.13, -long/2+.07, w/2-.07, y-.045, -long/2+.095), (-w/2+.07, y-.13, long/2-.095, w/2-.07, y-.045, long/2-.07)], OAK, 'u')
        for ex in (-1, 1):
            for ez in (-1, 0, 1):
                k.lathe([(.030, 0), (.036, .03), (.026, .06), (.034, .16), (.044, .36), (.032, .48), (.046, .52), (.046, y-.045)], 12, OAK, (ex*(w/2-.10), 0, ez*(long/2-.12)), cap=False)
        k.box(-.03, .14, -long/2+.14, .03, .20, long/2-.14, OAK, '', bevel=.008)
        for ez in (-1, 0, 1):
            k.box(-w/2+.10, .14, ez*(long/2-.12)-.03, w/2-.10, .20, ez*(long/2-.12)+.03, OAK, '', bevel=.008)
        k.solid(-w/2, -long/2, w/2, long/2, 0, y)


def catalogue(k, w):
    """Ninety-six drawers in oak, twelve across: the front at z = 0, on a stand; a shelf to pull out and write on."""
    d, lo, hi = .52, .48, 1.34
    k.box(-w/2, lo, -d, w/2, hi, -.012, OAKD, '', bevel=.008)
    k.box(-w/2-.03, hi, -d-.02, w/2+.03, hi+.05, .03, OAK, '', bevel=.016)
    k.box(-w/2-.02, lo-.05, -d-.01, w/2+.02, lo, .02, OAK, '', bevel=.012)
    k.boxes([(sx*(w/2-.05)-.03, 0, sz-.03, sx*(w/2-.05)+.03, lo-.05, sz+.03) for sx in (-1, 1) for sz in (-.05, -d+.05)], OAK, 'ud')
    k.box(-w/2+.06, .12, -d+.06, w/2-.06, .15, -.06, OAK, '', bevel=.006)
    a, b = (w-.06)/12, (hi-lo-.05)/8
    face, uv, hold = [], [], []
    for i in range(12):
        for j in range(8):
            x, y = -w/2+.03+(i+.5)*a, hi-.025-(j+.5)*b
            k.box(x-a/2+.004, y-b/2+.004, -.012, x+a/2-.004, y+b/2-.004, 0, OAK, 'b', bevel=.004)
            hold.append((x-.031, y-.008, 0, x+.031, y+.036, .003))
            face.append([(x-.027, y-.004, .006), (x+.027, y-.004, .006), (x+.027, y+.032, .006), (x-.027, y+.032, .006)])
            u, v = i/12, j/8
            uv.append([(u, v+.125), (u+1/12, v+.125), (u+1/12, v), (u, v)])
            k.box(x-.016, y-.030, 0, x+.016, y-.018, .014, BRASS, 'b', bevel=.004)
    k.boxes(hold, BRASS, 'b')
    k.quads(face, ('@d_labels', None), uv=uv)
    k.box(-.30, lo-.035, 0, .30, lo-.018, .26, OAK, '', bevel=.004)
    k.solid(-w/2-.02, -d-.02, w/2+.02, .03, 0, hi)


def spiral(k, x, z, r, y, start=0., turns=.86):
    """Iron steps round a post, from the floor to y."""
    n = int(round(y/.205))
    with k.at(x, 0, z):
        k.tube([(0, 0, 0), (0, y+.95, 0)], .045, IRON, 12)
        k.lathe([(.05, 0), (.065, .03), (0, .09)], 12, BRASS, (0, y+.95, 0), cap=False)
        hand = []
        for i in range(n):
            t0, t1 = (math.radians(start+360*turns*q/n) for q in (i, i+1.12))
            yy, tm = y*(i+1)/n, (t0+t1)/2
            q = [(.04*math.cos(t0), .04*math.sin(t0)), (r*math.cos(t0), r*math.sin(t0)), (r*math.cos(tm), r*math.sin(tm)), (r*math.cos(t1), r*math.sin(t1)), (.04*math.cos(t1), .04*math.sin(t1))]
            k.poly([(a, yy, b) for a, b in q][::-1], IRON)
            k.poly([(a, yy-.025, b) for a, b in q], IRON)
            k.quads([[(q[a][0], yy-.025, q[a][1]), (q[a][0], yy, q[a][1]), (q[b][0], yy, q[b][1]), (q[b][0], yy-.025, q[b][1])] for a, b in ((0, 1), (1, 2), (2, 3), (3, 4))], IRON, two=True)
            for t in ((t0*3+t1)/4, (t0+t1*3)/4):
                e = (r-.03)*math.cos(t), (r-.03)*math.sin(t)
                k.tube([(e[0], yy-.02, e[1]), (e[0], yy+.90, e[1])], .007, IRON, 5, cap=False)
            hand.append(((r-.03)*math.cos(tm), yy+.92, (r-.03)*math.sin(tm)))
        k.tube(hand, .019, IRON, 8)


# ==================================================================================================== the seamen's church
SNOW, FJORD, GREYBLUE = ('gloss', rgb(238, 238, 230)), ('cloth', rgb(50, 82, 132)), ('gloss', rgb(150, 176, 194))
SEAM, SEAMB = ('gloss', rgb(196, 200, 197)), ('gloss', rgb(112, 136, 156))
PINEW = ('gloss', rgb(216, 170, 112))
FLAME, SOFT = (1.0, .60, .26), (1.0, .84, .66)


def sjomannskirke(k):
    """The Nordic seamen's church: a room to read the papers from home in, and through a wide arch the chapel, whose ceiling is
    built like a boat put away for the winter."""
    s, r = k.site, Random(17)
    w, d = s.w, s.d
    h = min(s.h, 3.93)
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    hv, hc = h-1.28, min(2.98, h-.45)                       # where the vault springs, and the reading room's ceiling
    zp = zf-min(4.45, d*.37)                                # the wall between the two
    dx = float(np.clip(s.door, x0+.95, x1-.95))
    side = 1 if dx < 0 else -1

    openings = kirk_front(k, dx, side)

    # ---- the shell
    with k.papered('d_pine', 1.10):
        k.floor(x0, zb, x1, zf, 0, None)
    inner_front(k, openings, hc, SNOW)
    with k.at(0, hc, 0, tilt=90):
        k.rect(x0, zp-.02, x1, zf, 0, SNOW)
        n = int((zf-zp)/.145)
        k.boxes([(x0, zp+(zf-zp)*i/n-.0045, 0, x1, zp+(zf-zp)*i/n+.0045, .002) for i in range(1, n)], SEAM, 'blrud')
        for q in (.2, .5, .8):
            k.box(x0, zp+(zf-zp)*q-.06, 0, x1, zp+(zf-zp)*q+.06, .13, GREYBLUE, 'b', bevel=.012)
    for name, long in (('left', d), ('right', d)):
        with k.against(name):
            k.plate([(-long/2, 0), (long/2, 0), (long/2, hc), (-long/2, hc)], [], -.2, 0, SNOW)
            boarding(k, -long/2, long/2, 0, 1.0, GREYBLUE, SEAMB, .11, GREYBLUE)
            boarding(k, -long/2, long/2, 1.03, hc if hc < hv else hv, SNOW, SEAM, .145, None, 0, .010, True)
    boat = [(x, h-R_+math.sqrt(R_*R_-x*x)) for R_ in [((w/2)**2+(h-hv)**2)/(2*(h-hv))] for x in np.linspace(w/2, -w/2, 25)]
    gable = [(-w/2, 0), (w/2, 0), *boat]
    eye = Hole([(.40*math.cos(t), 2.78+(h-3.93)+.40*math.sin(t)) for t in np.linspace(0, math.tau, 33)[:-1]])
    with k.against('back'):
        k.plate(gable, [eye], -.22, 0, SNOW)
        boarding(k, x0, x1, 0, 1.0, GREYBLUE, SEAMB, .11, GREYBLUE)
        k.plate(eye.grown(.09), [eye.grown(-.012)], -.02, .030, PINEW, edge=True)
        to_sky(k, 'd_roundwin', -.42, eye.c[1]-.42, .42, eye.c[1]+.42, -.12, 32)
    arch_ = arch(0, 0, 3.1, min(2.46, hc-.26), .30, 10)
    with k.at(0, 0, zp):
        k.plate([(x0, 0), (x1, 0), (x1, hc), (x0, hc)], [arch_], -.18, 0, SNOW)
        k.plate(arch_.grown(.10), [arch_, rect(0, -.2, 9, .2)], 0, .020, GREYBLUE, edge=True)
        for a, b in ((x0, -1.56), (1.56, x1)):
            boarding(k, a, b, 0, 1.0, GREYBLUE, SEAMB, .11, GREYBLUE)
    with k.at(0, 0, zp-.18, turn=180):
        k.plate(gable, [arch_], -.001, 0, SNOW)
        k.plate(arch_.grown(.10), [arch_, rect(0, -.2, 9, .2)], 0, .020, GREYBLUE, edge=True)
        for a, b in ((x0, -1.56), (1.56, x1)):
            boarding(k, a, b, 0, 1.0, GREYBLUE, SEAMB, .11, GREYBLUE)
    z1 = zp-.18
    b = boat[::-1]
    for i in range(len(b)-1):
        t = (0, -7, 4, -3, 6, -9, 2)[i % 7]
        k.quads([[(b[i][0], b[i][1], zb), (b[i][0], b[i][1], z1), (b[i+1][0], b[i+1][1], z1), (b[i+1][0], b[i+1][1], zb)][::-1]], ('gloss', rgb(186+t, 212+t, 234+t)))
    n = int(round((z1-zb)/1.18))
    for i in range(1, n):
        k.line([(x, y-.035, zb+(z1-zb)*i/n) for x, y in b], .075, SNOW, .07, up=(0, 0, 1))
    k.box(-.075, h-.09, zb, .075, h-.005, z1, SNOW, 'ufb', bevel=.01)
    for e in (-1, 1):
        k.box(min(e*w/2, e*(w/2-.10)), hv-.07, zb, max(e*w/2, e*(w/2-.10)), hv+.05, z1, GREYBLUE, 'fb', bevel=.012)

    kirk_chapel(k, r, zb, z1, h, hv)
    kirk_reading(k, r, dx, side, zp, hc, len(openings) > 1)
    k.mark('keeper_woman', 0, 0, 0)
    k.boundary([(dx-.48, dx+.48)])
    k.tread((0, 0, zf+.35), (0, 0, zb), w/2)
    k.marks.update(eye=(0., 1.5, -d*.5), name="Nordic Seamen's Church", height=h)


def kirk_front(k, dx, side):
    s = k.site
    x0, x1 = -s.w/2, s.w/2
    door = hole(dx-.56, 0, dx+.56, 2.18)
    a, b = (dx+1.12, x1-.32) if side > 0 else (x0+.32, dx-1.12)
    n = 2 if b-a > 3.0 else 1
    wins = [hole(a+(b-a+.42)*i/n, .86, a+(b-a+.42)*(i+1)/n-.42, 2.66) for i in range(n)] if b-a > .9 else []
    white, blue = ('gloss', rgb(240, 240, 234)), ('gloss', rgb(48, 84, 132))
    plank = ('boards', rgb(250, 250, 244))
    west, east = max(s.left, x0-.75), min(s.right, x1+.75)
    west, east = s.left if west-s.left < 1.2 else west, s.right if s.right-east < 1.2 else east
    with k.of(group=FRONT):
        k.plate([(west, s.foot), (east, s.foot), (east, s.head), (west, s.head)], [door, *wins], -WALL+.1, 0, plank)
    for a, b in ((s.left, west), (east, s.right)):
        if b-a > .1:
            warehouse(k, a, b)
    with k.of(group=FRONT):
        for i in range(int((s.head-s.foot)/.17)):           # weatherboards: every one throws its line of shade
            y = s.foot+.10+i*.17
            cuts = sorted([(q.lo[0]-.10, q.hi[0]+.10) for q in (door, *wins) if q.lo[1]-.12 < y+.02 and q.hi[1]+.12 > y])
            x = west
            for u, v in cuts+[(east, east)]:
                if u-x > .05:
                    k.quads([[(x, y-.012, 0), (u, y-.012, 0), (u, y, .022), (x, y, .022)], [(x, y, .022), (u, y, .022), (u, y+.158, .004), (x, y+.158, .004)]], plank)
                x = max(x, v)
        for x in (west+.08, east-.08):
            k.box(x-.08, s.foot, 0, x+.08, s.head-.24, .06, white, 'b', bevel=.008)
        k.box(west, s.foot, 0, east, .10, .045, ('granite', rgb(170, 170, 172)), 'b', bevel=.012)
        k.box(west, s.head-.26, 0, east, s.head-.10, .07, white, 'b', bevel=.012)
        k.box(west, s.head-.10, 0, east, s.head, .16, blue, 'b', bevel=.012)
        for q in wins:
            k.plate(q.grown(.09), [q], 0, .035, white, edge=True)
            k.box(q.lo[0]-.14, q.lo[1]-.07, 0, q.hi[0]+.14, q.lo[1], .11, white, 'b', bevel=.01)
            k.box(q.lo[0]-.12, q.hi[1]+.09, 0, q.hi[0]+.12, q.hi[1]+.15, .09, blue, 'b', bevel=.01)
            k.box(q.lo[0]+.06, q.lo[1]-.30, .02, q.hi[0]-.06, q.lo[1]-.09, .22, blue, '', bevel=.012)    # boxes with what flowers in March
            k.rect(q.lo[0]+.08, q.lo[1]-.12, q.hi[0]-.08, q.lo[1]-.10, .12, 'soil')
            for j in range(int((q.hi[0]-q.lo[0]-.2)/.13)):
                with k.at(q.lo[0]+.16+j*.13, q.lo[1]-.11, .12, turn=j*47):
                    k.quads([[(-.075, 0, 0), (.075, 0, 0), (.075, .15, .02), (-.075, .15, .02)]], 'flowers' if j % 3 else 'leaves', uv=[[(0, 0), (1, 0), (1, 1), (0, 1)]], two=True)
        # the porch: two posts, a roof like a small boat turned over
        for e in (-1, 1):
            k.box(dx+e*.72-.05, -s.step if s.step > 0 else 0, .52, dx+e*.72+.05, 2.32, .62, white, 'd', bevel=.008)
            k.box(dx+e*.72-.05, s.foot, 0, dx+e*.72+.05, 2.32, .05, white, 'bd', bevel=.008)
            k.box(dx+e*.72-.045, 2.22, .05, dx+e*.72+.045, 2.32, .52, white)
        a_ = [(dx+.86*math.sin(t), 2.32+.42*math.cos(t)) for t in np.linspace(-math.pi/2, math.pi/2, 13)]
        k.quads([[(*a_[i], 0), (*a_[i], .70), (*a_[i+1], .70), (*a_[i+1], 0)] for i in range(12)], blue)
        k.quads([[(x_*.97+dx*.03, y_-.03, z_) for x_, y_, z_ in q] for q in [[(*a_[i+1], 0), (*a_[i+1], .70), (*a_[i], .70), (*a_[i], 0)] for i in range(12)]], white)
        k.poly([(x_, y_, .685) for x_, y_ in a_[::-1]], white)
        k.box(dx-.80, 2.30, .02, dx+.80, 2.36, .70, white, '', bevel=.008)
        k.put('d_shipbell', dx+side*.86, 1.98, .03)
        for e, n_ in ((-1, 'no'), (1, 'se')):               # two small flags where the wind can find them
            with k.at(dx+e*.62, 2.62, .60, turn=0, roll=-e*38):
                k.tube([(0, -.12, 0), (0, .78, 0)], .009, white, 6)
                k.lathe([(0, 0), (.016, .012), (0, .030)], 8, BRASS, (0, .775, 0), cap=False)
                g = np.array([[(e*q*.40, .44+v*.29-.035*q, .025*math.sin(q*7)) for v in (0, 1)] for q in np.linspace(0, 1, 8)])
                uv = np.array([[(q, 1-v) for v in (0, 1)] for q in np.linspace(0, 1, 8)])
                k.sheet(g, (f'@d_flag{n_}', None), uv=uv, two=True)
        c = (dx+side*.95+(x1 if side > 0 else x0))/2+side*.10
        fw = min(4.9, abs((x1 if side > 0 else x0)-dx)-.6)
        k.box(c-fw/2-.05, 2.96, 0, c+fw/2+.05, 2.96+fw/8+.10, .055, white, 'b', bevel=.012)
        k.picture('d_sjsign', c-fw/2, 3.01, c+fw/2, 3.01+fw/8, .058)
        for e in (-1, 1):
            x = c+e*fw*.27
            k.tube([(x, 3.74, .03), (x, 3.92, .10), (x, 3.94, .28), (x, 3.86, .36)], .011, white, 7)
            k.lathe([(.085, -.03), (.055, .03), (.018, .06), (.012, .09)], 14, blue, (x, 3.82, .36), cap=False)
            k.lathe([(0, -.05), (.026, -.03), (.02, .02)], 10, ('stucco', rgb(255, 224, 170), LIT), (x, 3.82, .36), ao=.9, cap=False)
            k.lamp(x, 3.76, .36, times(WARM, .55), .04, (0, -.86, -.5), 0., .6)
        far = east-.62 if side > 0 else west+.62
        with k.at(far, .02, .16, tilt=-9, turn=6):
            k.put('d_anchor', 0, 0, 0)
        px = dx-side*.92
        if px-.26 > west and px+.26 < east:
            k.box(px-.235, 1.33, 0, px+.235, 1.74, .030, white, 'b', bevel=.004)
            k.picture('d_sjhours', px-.215, 1.35, px+.215, 1.35+.43*176/208, .033)
            k.box(px-.012, 2.0, 0, px+.012, 2.04, .15, BRASS)
            k.lathe([(.04, 1.76), (.055, 1.80), (.055, 1.94), (.045, 1.97)], 10, ('stucco', rgb(255, 214, 150), LIT), (px, 0, .15), ao=.30, cap=False)
            k.lathe([(.062, 1.96), (.04, 2.02), (.01, 2.05)], 10, BRASS, (px, 0, .15), cap=False)
            k.lathe([(0, 1.735), (.045, 1.75), (.058, 1.78)], 10, BRASS, (px, 0, .15), cap=False)
            k.lamp(px, 1.88, .17, times(WARM, .45), .06)
    door_frame(k, door, white, step='granite')
    steps_out(k, door, 'granite')
    door_leaf(k, door, blue, glass=(1.18, 1.92), left=side < 0, panels=2)
    k.use('door', dx, 1.0, -.4)
    for q in wins:
        lining(k, q, ('gloss', rgb(238, 238, 230)))
        glazed(k, q, white, cols=3, rows=3, z=-.13, bar=.032, rim=.05)
        with k.against('front'):
            k.box(-q.hi[0]-.05, q.lo[1]-.045, -.20, -q.lo[0]+.05, q.lo[1]-.004, .10, PINEW, 'b', bevel=.008)
    return [door, *wins]


def warehouse(k, a, b):
    """The rest of a house of which only a part is ours: brick, doors for carts, shut."""
    s = k.site
    n = max(1, int((b-a)/4.2))
    w = (b-a)/n
    brick, stone = 'brick_red', ('sandstone', rgb(232, 226, 214))
    dw = min(3.0, w-.9)
    gates = [rect(a+(i+.5)*w, s.foot, dw, 3.05-s.foot) for i in range(n)] if dw > 1.2 else []
    with k.of(group=FRONT):
        k.plate([(a, s.foot), (b, s.foot), (b, s.head), (a, s.head)], gates, -WALL+.1, .030, brick)
        k.box(a, s.head-.16, 0, b, s.head, .10, 'brick_blue', 'b')
        for g in gates:
            k.box(g.lo[0]-.18, 3.05, 0, g.hi[0]+.18, 3.38, .075, stone, 'b', bevel=.012)
            m = ('planks', rgb(74, 92, 88))
            k.rect(g.lo[0], g.lo[1], g.hi[0], g.hi[1], -.13, m)
            for e in (-1, 1):
                u0, u1 = sorted((g.c[0]+e*.012, g.c[0]+e*(dw/2-.02)))
                k.boxes([(u0, y, -.13, u1, y+.16, -.10) for y in (.18, 1.45, 2.72)], ('oak', rgb(110, 128, 122)), 'b')
                k.bars([(u0+.05 if e > 0 else u1-.05, .34, -.112)], [(u1-.05 if e > 0 else u0+.05, 1.45, -.112)], .13, ('oak', rgb(110, 128, 122)), .024, up=(0, 0, 1))
                k.box(g.c[0]+e*dw/2-.09*(e > 0)-.0, .0, -.10, g.c[0]+e*dw/2+.09*(e < 0), .70, .10, ('granite', rgb(170, 170, 172)), 'b', bevel=.02)


def kirk_chapel(k, r, zb, z1, h, hv):
    s = k.site
    w, x0, x1 = s.w, -s.w/2, s.w/2
    # ---- the altar on its step
    ze = zb+1.62
    with k.papered('d_pine', 1.10):
        k.floor(-1.85, zb, 1.85, ze, .15, None)
    k.box(-1.85, 0, zb, 1.85, .15, ze, PINEW, 'ubd')
    k.tread((0, .15, ze), (0, .15, zb), 1.85)
    k.boxes([(-.52, .001, ze, .52, .007, z1+.6)], FJORD, 'd')
    k.boxes([(e*.47-.02, .007, ze, e*.47+.02, .0095, z1+.6) for e in (-1, 1)], ('cloth', rgb(214, 220, 222)), 'd')
    with k.at(0, .15, zb+.52):
        k.box(-.80, 0, -.28, .80, .88, .28, SNOW, 'd', bevel=.008)
        k.box(-.86, .88, -.33, .86, .925, .33, PINEW, '', bevel=.010)
        k.box(-.84, .925, -.32, .84, .931, .335, ('cloth', rgb(242, 242, 236)), 'd')
        k.quads([[(-.84, .70, .345), (.84, .70, .345), (.84, .931, .338), (-.84, .931, .338)]], ('cloth', rgb(242, 242, 236)))
        k.picture('d_antep', -.70, .20, .70, .842, .350)
        for e in (-1, 1):
            k.put('d_candlestick', e*.60, .931, -.06)
            k.lamp(e*.60, 1.37, -.06, times(FLAME, .22), .02)
        k.put('d_catkins', .30, .931, -.10, 40)
        with k.at(-.20, .931, .02, tilt=22):                # the book is shut; it is between services
            k.box(-.12, .02, -.09, .12, .032, .09, BRASS)
            k.box(-.105, .032, -.075, .105, .082, .075, ('cloth', rgb(44, 26, 24)), '', bevel=.006)
        k.solid(-.86, -.40, .86, .34, 0, 1)
    with k.against('back'):
        k.boxes([(-.030, 1.42+(h-3.93)*.5, .012, .030, 2.20+(h-3.93)*.5, .050), (-.20, 1.90+(h-3.93)*.5, .012, .20, 1.96+(h-3.93)*.5, .050)], ('oak', rgb(150, 100, 60)), 'b')
        frame(k, 'd_hymns', 2.42, 1.98, .37, .58, ('oak', rgb(150, 104, 68)), border=.025, z=.016)
    with k.at(-2.42, 0, zb+1.75, turn=14):                  # a desk to read from
        k.box(-.17, 0, -.15, .17, .05, .15, PINEW, 'd', bevel=.01)
        k.box(-.04, .05, -.04, .04, 1.04, .04, PINEW, 'd', bevel=.008)
        with k.at(0, 1.08, 0, tilt=-60, turn=180):
            k.box(-.26, -.19, -.012, .26, .19, .012, PINEW, '', bevel=.006)
            k.box(-.26, -.205, .012, .26, -.185, .04, PINEW)
            k.picture('d_hymnbook', -.18, -.17, .18, .04, .020)
        k.drum(0, 0, .2, 0, 1.2)
    # ---- the ship
    zs = (zb+z1)/2+.55
    with k.at(0, h-1.31, zs, turn=188):
        k.put('d_votive', 0, 0, 0, scale=.25)
        for z in (.42, -.40):
            k.bars([(0, .27, z)], [(0, 1.25, z*.9)], .004, ('gloss', rgb(70, 60, 50)))
    # ---- chairs in rows, the aisle between them
    rows = [ze+.95+i*.80 for i in range(5) if ze+.95+i*.80+.25 < z1-.75]
    for i, z in enumerate(rows):
        for e in (-1, 1):
            for j in range(3):
                x = e*(.80+j*.52)
                k.put('d_kirkchair', x+r.uniform(-.015, .015), 0, z+r.uniform(-.02, .02), 180+r.uniform(-3, 3))
                if (i*5+j*2+(e > 0)) % 3:                   # a third of them stay empty
                    k.seat('bench', x, z-.02, 180, 'ActSit', .012, 30+i, (e*.24, z))
                if r.random() < .5:
                    k.box(x-.06, .531, z+.225, x+.06, .553, z+.29, ('cloth', rgb(120, 40, 36) if r.random() < .5 else rgb(40, 60, 90)))
            k.solid(e*1.32-.74, z-.22, e*1.32+.74, z+.24, 0, .9)
    # ---- candles for those at sea
    zg = z1-1.18
    with k.at(x0, 0, zg, turn=90):
        n = len(things_d.GROVES)
        bw, bh = things_d.BOARD
        for i, c in enumerate(things_d.GROVES):
            k.box(-bw/2+bw*i/n, 1.46-bh/2, .012, -bw/2+bw*(i+1)/n, 1.46+bh/2, .028, ('stucco', rgb(*[int(255*q*.62) for q in c])), 'blr')
        k.plate(rect(0, 1.46-bh/2-.05, bw+.10, bh+.10), [rect(0, 1.46-bh/2, bw, bh)], .012, .050, ('oak', rgb(176, 122, 78)), edge=True)
        k.box(-.44, 2.20, .012, .44, 2.385, .044, ('oak', rgb(176, 122, 78)), 'b', bevel=.008)
        k.picture('d_havet', -.42, 2.215, .42, 2.372, .047)
        k.mark('candboard', 0, 1.46, .032)
        with k.at(0, 1.16, .032+.42):
            k.put('d_lysglobe', 0, 0, 0)
            k.put('d_candlebig', 0, -.112, 0)
            k.lamp(0, .13, 0, times(FLAME, .34), .03)
            for i, (x, y, z) in enumerate(things_d.CUPS):
                k.mark(f'cand{i}', x, y-.004, z)
                if i < 5:
                    demo(k, 'd_candle', x, y-.004, z)
                    demo(k, 'd_lick', x, y+.080, z)
            k.use('candle_d', 0, 0, .10, 1.25)
        demo(k, 'd_glow5', 0, 1.46, .032)
        k.drum(0, .45, .30, 0, 1.4)
        with k.at(.98, 0, .16):                             # a box of candles; a slot, if you like
            k.box(-.19, .74, -.13, .19, .77, .15, PINEW, '', bevel=.006)
            k.box(-.16, 0, -.10, .16, .74, .11, GREYBLUE, 'ud')
            k.boxes([(-.15, .77, -.09, .03, .775, .10), (-.15, .77, -.09, -.143, .82, .10), (.023, .77, -.09, .03, .82, .10), (-.15, .77, -.09, .03, .82, -.083), (-.15, .77, .093, .03, .82, .10)], PINEW)
            for i in range(11):
                k.tube([(-.132+(i % 6)*.027, .787+(i//6)*.021, -.075), (-.132+(i % 6)*.027, .787+(i//6)*.021, .085)], .0100, ('stucco', rgb(250, 242, 222)), 7)
            k.box(.07, .77, -.05, .16, .88, .05, ('gloss', rgb(48, 84, 132)), '', bevel=.004)
            k.box(.09, .880, -.006, .14, .882, .006, ('gloss', rgb(12, 12, 14)), 'd')
            k.solid(-.19, -.16, .19, .15, 0, .9)
    with k.against('left'):
        c = s.d/2+WALL
        frame(k, 'd_minne', -(z1-2.42)-c, 1.62, .42, .56, PINEW, border=.035, z=.016)
        frame(k, 'd_fjord0', -(z1-3.50)-c, 1.64, .50, .36, PINEW, z=.016)
        frame(k, 'd_fjord1', -(z1-4.45)-c, 1.64, .44, .317, PINEW, z=.016)
    # ---- opposite: a boat under glass, the harmonium
    with k.at(x1-.36, 0, z1-1.10, turn=-90):
        k.box(-.44, 0, -.22, .44, .80, .22, GREYBLUE, 'd', bevel=.012)
        k.box(-.47, .80, -.25, .47, .84, .25, PINEW, '', bevel=.010)
        k.put('d_lifeboat', 0, .84, 0, 90)
        k.put('d_glasscase', 0, .84, 0)
        k.solid(-.47, -.32, .47, .25, 0, 1.3)
    with k.at(x1-.28, 0, ze+.30, turn=-90):
        k.put('d_harmonium', 0, 0, 0)
        k.put('d_organstool', .04, 0, .62)
        k.solid(-.60, -.28, .60, .26, 0, 1.1)
        k.drum(.04, .62, .16, 0, .5)
        k.use('harmonium', 0, 1.0, .55, 1.05)
        k.mark('organ', .04, 1.0, .62)
    with k.against('right'):
        c = s.d/2+WALL
        frame(k, 'd_fjord2', (z1-2.55)+c, 1.64, .50, .36, PINEW, z=.016)
        frame(k, 'd_fjord1', (z1-3.50)+c, 1.64, .44, .317, PINEW, z=.016)
    # ---- by lamplight
    R_ = ((w/2)**2+(h-hv)**2)/(2*(h-hv))
    for e in (-1, 1):
        for q in (.24, .70):
            x, z = e*w*.29, z1+(zb-z1)*q
            y = h-R_+math.sqrt(R_*R_-x*x)
            k.put('d_pendel', x, y, z, scale=.92)
            k.lamp(x, y-.94, z, times(SOFT, 1.5), .10, (0, -1, 0), -.75, .30)


def kirk_reading(k, r, dx, side, zp, hc, wide):
    s = k.site
    x0, x1, zf = -s.w/2, s.w/2, -WALL
    near, far = (x0, x1) if side > 0 else (x1, x0)          # the wall by the door, the wall over there
    k.box(dx-.62, .001, -1.32, dx+.62, .014, -.42, ('cloth', rgb(70, 74, 82)), 'd')
    # ---- the curtains of the arch
    cloth = ('cloth', rgb(56, 92, 144))
    with k.at(0, 0, zp+.075):
        k.tube([(-1.86, 2.52, 0), (1.86, 2.52, 0)], .016, PINEW, 9)
        for e in (-1, 1):
            k.lathe([(0, 0), (.030, .02), (.024, .05), (0, .07)], 10, PINEW, (e*1.89, 2.485, 0), cap=False)
            g = []
            for u in np.linspace(0, 1, 34):
                row = []
                for y in (2.51, 2.1, 1.7, 1.35, 1.12, 1.02, .85, .45, .06):
                    t = (y-1.05)/(1.46 if y > 1.05 else -1.0)
                    wide_ = .15+.47*min(1, abs(t))**(.8 if y > 1.05 else 1.4)*(1 if y > 1.05 else .45)
                    row.append((e*(1.84-u*wide_), y, .030*math.sin(u*math.tau*6.5)*(.5+.7*abs(t))+.012*math.sin(u*31)))
                g.append(row)
            k.sheet(np.array(g), cloth, two=True)
            k.tube([(e*(1.84-q*.17), 1.05-.04*math.sin(q*math.pi), .06*math.cos((q-.5)*2.6)) for q in np.linspace(-.05, 1.05, 9)], .014, ('cloth', rgb(222, 226, 226)), 6)
    # ---- coffee
    with k.at(far-side*1.12, 0, zp+1.42, turn=90 if side < 0 else -90):
        tl, td, ty = 1.94, .74, .75
        with k.papered('d_gingham', .62):
            k.box(-tl/2, ty-.02, -td/2, tl/2, ty+.004, td/2, None, 'd')
            k.quads([[(-tl/2, ty-.27, q), (tl/2, ty-.27, q), (tl/2, ty+.004, td/2), (-tl/2, ty+.004, td/2)] for q in (td/2+.012,)], None)
            k.quads([[(tl/2, ty-.27, -td/2-.012), (-tl/2, ty-.27, -td/2-.012), (-tl/2, ty+.004, -td/2), (tl/2, ty+.004, -td/2)]], None)
            for e in (-1, 1):
                q = [(e*(tl/2+.012), ty-.27, td/2), (e*(tl/2+.012), ty-.27, -td/2), (e*tl/2, ty+.004, -td/2), (e*tl/2, ty+.004, td/2)]
                k.quads([q if e > 0 else q[::-1]], None)
        k.boxes([(a*(tl/2-.08)-.025, 0, b*(td/2-.08)-.025, a*(tl/2-.08)+.025, ty-.02, b*(td/2-.08)+.025) for a in (-1, 1) for b in (-1, 1)], PINEW, 'ud')
        k.solid(-tl/2, -td/2, tl/2, td/2, 0, ty)
        y = ty+.004
        k.put('d_waffles', -.10, y, .10, 20)
        k.put('d_coffeepot', .42, y, -.02, 205)
        k.put('d_brunost', -.48, y, .12, -14)
        k.put('d_jam', -.32, y, -.14)
        k.put('d_jam', -.24, y, -.20)
        for i in range(8):
            k.put('cup', .70+(i % 2)*.17-(i//4)*.0, y+(i//4)*.052, -.10+(i//2 % 2)*.19, 40+i*30, tint=rgb(222, 228, 232))
        for i in range(7):
            k.put('plate', -.80, y+i*.006, -.04, i*40, tint=rgb(236, 238, 238), scale=.8)
        k.put('charity', .10, y, -.24, 180)
        with k.at(-.62, y, .27, tilt=-14):
            k.box(-.105, 0, -.006, .105, .126, 0, SNOW)
            k.picture('d_kaffe', -.10, .003, .10, .123, .003)
        k.put('d_flag_no', .12, y, .16, 10)
        k.put('d_flag_se', .24, y, .20, -14)
        for x in (-.45, .40):
            k.seat('serve', x, -.66, 0, 'ActStand' if x > 0 else 'ActWork')
            k.seat('queue', x+.1, .82, 180, 'ActWait' if x > 0 else 'ActTalk')
        k.use('coffee_d', 0, .9, .45, 1.0)
        k.put('d_pendel', 0, hc, 0, scale=.80)
        k.lamp(0, hc-.82, 0, times(SOFT, 1.35), .09, (0, -1, 0), -.7, .35)
    # ---- easy chairs in the light of the windows
    cx, cz = side*(1.12 if wide else .6), -1.72
    with k.at(cx, 0, cz):
        k.box(-1.35, .001, -1.0, 1.35, .010, .72, ('cloth', rgb(66, 96, 138)), 'd')                       # a rag rug
        k.boxes([(-1.35, .010, -1.0+q*.172, 1.35, .0125, -1.0+q*.172+(.05 if q % 3 else .09)) for q in range(10)], ('cloth', rgb(204, 208, 204)), 'd')
        k.lathe([(.42, .455), (.43, .465), (.43, .485), (.42, .49)], 28, PINEW)
        for i in range(3):
            a = math.tau*i/3+.6
            k.tube([(.10*math.cos(a), .455, .10*math.sin(a)), (.31*math.cos(a), 0, .31*math.sin(a))], [.022, .014], PINEW, 8)
        k.drum(0, 0, .40, 0, .49)
        k.put('d_avis0', -.12, .49, .12, 24)
        k.put('d_avis3', .17, .49, -.08, -40)
        k.put('cup', -.20, .49, -.17, 60, tint=rgb(222, 228, 232))
        k.put('cup', .22, .49, .20, 10, tint=rgb(222, 228, 232))
        for x, z, t in ((-.98, -.08, 90), (.98, -.02, -90), (.05, -.98, 0)):
            k.put('d_armchair', x, 0, z, t+r.uniform(-9, 9))
            a = math.radians(t)
            k.seat('table', x+.06*math.sin(a), z+.06*math.cos(a), t, ('ActSitRead', 'ActSitTalk', 'ActSit')[(t+90)//90 % 3], -.03, 50, (x+.52*math.sin(a), z+.52*math.cos(a)), cup=(.24*(x > .5)-.24*(x < -.5), .49, .10))
            k.drum(x, z, .33, 0, .55)
        k.put('d_pendel', 0, hc, -.05, scale=.80)
        k.lamp(0, hc-.82, -.05, times(SOFT, 1.35), .09, (0, -1, 0), -.7, .35)
    # ---- by the door: the book, the post, the telephone
    gx = dx+side*1.18
    with k.at(gx, 0, -.86, turn=180):
        k.box(-.03, 0, -.03, .03, .94, .03, PINEW, 'd', bevel=.006)
        k.box(-.18, 0, -.16, .18, .035, .16, PINEW, 'd', bevel=.008)
        with k.at(0, .98, 0, tilt=-64):
            k.box(-.27, -.19, -.012, .27, .19, .008, PINEW, '', bevel=.006)
            k.box(-.27, -.205, .008, .27, -.188, .034, PINEW)
            k.box(-.222, -.158, .008, .222, .148, .016, ('cloth', rgb(120, 40, 36)), 'b')
            k.picture('d_guests', -.21, -.148, .21, .132, .019)
            k.tube([(-.04, -.177, .024), (.10, -.178, .024)], .0045, ('gloss', rgb(30, 60, 130)), 6)
        k.drum(0, 0, .22, 0, 1.1)
        k.use('guestbook', 0, 1.0, .10, .75)
    t = 90 if side > 0 else -90
    with k.at(near, 0, -1.92, turn=t):                      # pigeon holes for ships
        k.box(-.62, 1.08, .012, .62, 1.94, .200, PINEW, 'bf')
        cols, rows = 6, 4
        hole_ = [rect(-.60+1.20*(i+.5)/cols, 1.10+.82*j/rows, 1.20/cols-.016, .82/rows-.016) for i in range(cols) for j in range(rows)]
        k.plate([(-.62, 1.08), (.62, 1.08), (.62, 1.94), (-.62, 1.94)], hole_, .03, .202, PINEW)
        for q in hole_:
            k.rect(q.lo[0], q.lo[1], q.hi[0], q.hi[1], .032, ('oak', rgb(150, 110, 74)))
            if r.random() < .62:
                k.put('d_letters', q.c[0], q.lo[1]+.002, .175, r.uniform(-5, 5), scale=.92)
        k.box(-.40, 1.955, .012, .40, 2.117, .022, PINEW, 'b')
        k.picture('d_post', -.38, 1.965, .38, 2.107, .025)
        k.seat('browse', .1, .62, 180, 'ActRead')
        k.solid(-.62, 0, .62, .20, .9, 2)
    with k.at(near, 0, -3.42, turn=t):                      # ring home
        k.box(-.34, .84, .012, .34, .87, .30, PINEW, '', bevel=.006)
        k.boxes([(e*.30-.012, .66, .012, e*.30+.012, .84, .24) for e in (-1, 1)], PINEW, 'u')
        k.put('telephone', .06, .87, .15, tint=rgb(176, 52, 44))
        frame(k, 'd_ring', 0, 1.46, .28, .21, PINEW, z=.012, border=.018)
        k.put('d_kirkchair', .02, 0, .72, 176)
        k.seat('table', .02, .72, 180, 'ActSit', .012, 60, (.02, 1.18))
        k.drum(.02, .72, .20, 0, .45)
        k.solid(-.34, 0, .34, .30, 0, .9)
    x = near+side*1.15
    k.put('d_pendel', x, hc, -2.7, scale=.68)
    k.lamp(x, hc-.70, -2.7, times(SOFT, 1.35), .08, (0, -1, 0), -.7, .35)
    # ---- on the wall of the arch: papers from home on one side, the world on the other
    for e in (-1, 1):
        c = e*(1.86+abs(x0))/2
        ww = abs(x0)-1.86-.14
        if e == -side:
            with k.at(c, 0, zp):
                for j in range(4):
                    with k.at(0, 1.10+j*.27, .03, tilt=-20):
                        k.box(-ww/2, 0, 0, ww/2, .245, .010, PINEW, 'b')
                        k.box(-ww/2, -.012, 0, ww/2, .004, .045, PINEW, '')
                        k.box(-ww/2, .004, .040, ww/2, .030, .046, PINEW)
                        n = int(ww/.32)
                        for i in range(n):
                            q = (i+j*3) % 4
                            x = -ww/2+ww*(i+.5)/n
                            k.box(x-.146, .004, .010, x+.146, .211, .022, ('stucco', rgb(214, 210, 196)), 'bd')
                            k.picture(f'd_avis{q}', x-.144, .006, x+.144, .208, .025)
                for q in (-1, 1):
                    k.box(q*(ww/2+.012)-.012, 1.02, .012, q*(ww/2+.012)+.012, 2.20, .16, PINEW)
                k.seat('browse', 0, .74, 180, 'ActRead')
        else:
            with k.at(c, 0, zp):
                frame(k, 'd_world', 0, 1.62, min(1.16, ww), min(1.16, ww)*176/320, PINEW, border=.03, z=.012)
                for i, (q, word) in enumerate(((-.30, 'd_her'), (.30, 'd_hjemme'))):
                    with k.at(q, 2.30, .012):
                        with k.at(0, 0, 0, tilt=90):
                            k.lathe([(.150, 0), (.152, .03), (.140, .040), (.132, .032)], 28, BRASS, cap=False)
                        round_picture(k, 'd_clockface', 0, 0, .134, .030, 28)
                        k.picture(word, -.10, -.232, .10, -.170, .006)
                        k.mark(f'dclock_{"c1"[i]}', 0, 0, .036)
                        demo(k, 'd_hand_h', 0, 0, .036, roll=-(28+i*30), scale=.27)
                        demo(k, 'd_hand_m', 0, 0, .040, roll=-338, scale=.27)
                k.use('dclock', 0, 2.3, .1, PLAY)
                k.box(-ww/2, 0, .014, ww/2, .74, .27, PINEW, 'u', bevel=.006)
                k.box(-ww/2-.02, .74, .012, ww/2+.02, .77, .29, PINEW, '', bevel=.006)
                k.rect(-ww/2+.03, .06, ww/2-.03, .71, .272, ('oak', rgb(110, 78, 52)))
                for j in range(2):
                    k.box(-ww/2+.03, .06+j*.34, .272, ww/2-.03, .08+j*.34, .30, PINEW)
                    for i in range(int((ww-.06)/.60)):
                        k.put(f'books{(i+j*2) % 4}', -ww/2+.05+i*.60, .08+j*.34, .285)
                k.put('d_caps', .10, .77, .15)
                k.solid(-ww/2, .012, ww/2, .32, 0, .8)
    with k.against('front'):
        for a, b in ((-x1, -max(dx+.68, x0)), (-min(dx-.68, x1), -x0)):
            if b-a > .1:
                boarding(k, a, b, 0, .80, GREYBLUE, SEAMB, .11, GREYBLUE)


# ==================================================================================================== Mrs Pellow's kitchen
NILE, IVORY, SKIRT = ('gloss', rgb(172, 198, 176)), ('gloss', rgb(236, 230, 208)), ('gloss', rgb(222, 214, 188))
LINEN = ('cloth', rgb(236, 234, 226))


class House:
    """A plan told as if the hall were on the right: u for x, which turns over when the door is on the other side."""

    def __init__(self, k, m):
        self.k, self.m = k, m

    def box(self, u0, y0, z0, u1, y1, z1, m, skip='', bevel=0.):
        x0, x1 = sorted((self.m*u0, self.m*u1))
        if self.m < 0:
            skip = skip.translate(str.maketrans('lr', 'rl'))
        self.k.box(x0, y0, z0, x1, y1, z1, m, skip, bevel)

    def solid(self, u0, z0, u1, z1, y0=0., y1=1., wall=False):
        x0, x1 = sorted((self.m*u0, self.m*u1))
        self.k.solid(x0, z0, x1, z1, y0, y1, wall)

    def flat(self, u0, z0, u1, z1, y, m, up=True):
        x0, x1 = sorted((self.m*u0, self.m*u1))
        self.k.floor(x0, z0, x1, z1, y, m, up=up)

    def put(self, name, u, y, z, turn=0., **b):
        self.k.put(name, self.m*u, y, z, self.m*turn, **b)

    def wall(self, a, b):
        """The frame of a wall that runs from a to b (u, z) as one looks at it, z out of it; and the length."""
        p, q = np.array((self.m*a[0], a[1]), float), np.array((self.m*b[0], b[1]), float)
        if self.m < 0:
            p, q = q, p
        c, e = (p+q)/2, q-p
        return self.k.at(c[0], 0, c[1], turn=math.degrees(math.atan2(-e[1], e[0]))), float(np.hypot(*e))

    def x(self, t, long):
        """Where a spot t along the way from a to b lies in that frame."""
        return (t-long/2)*self.m

    def face(self, a, b, y0, y1, m, holes=(), deep=.04):
        """holes: (from, y0, to, y1) along the way."""
        f, l = self.wall(a, b)
        with f:
            g = box(-l/2, y0, l/2, y1)
            for t0, v0, t1, v1 in holes:
                x0, x1 = sorted((self.x(t0, l), self.x(t1, l)))
                g = g.difference(box(x0, v0, x1, v1))
            for part in getattr(g, 'geoms', [g]):
                part = shapely.geometry.polygon.orient(part)
                self.k.plate(np.array(part.exterior.coords)[:-1], [Hole(np.array(i.coords)[:-1][::-1]) for i in part.interiors], -deep, 0, m)

    def trim(self, a, b, y0, y1, out, m, gaps=()):
        """Skirting or a rail along a wall, left out at gaps (from, to)."""
        f, l = self.wall(a, b)
        with f:
            t = 0.
            for g0, g1 in sorted(gaps)+[(l, l)]:
                if g0-t > .03:
                    x0, x1 = sorted((self.x(t, l), self.x(g0, l)))
                    self.k.box(x0, y0, 0, x1, y1, out, m, 'b', bevel=.006)
                t = max(t, g1)

    def casing(self, a, b, t0, t1, high, m=IVORY, wide=.075):
        f, l = self.wall(a, b)
        with f:
            x0, x1 = sorted((self.x(t0, l), self.x(t1, l)))
            for b in ((x0-wide, 0, x0, high), (x1, 0, x1+wide, high), (x0-wide, high, x1+wide, high+wide)):
                self.k.box(b[0], b[1], 0, b[2], b[3], .020, m, 'b', bevel=.005)


def kitchen(k):
    """Number 27: a hall one goes along sideways, stairs, the best room through a door ajar, and at the back the kitchen, where
    Edith Pellow lives. Thirty-one years in biscuits, before that four counting ships in; Harold's cap is still on its peg."""
    s, r = k.site, Random(19)
    w, d = s.w, s.d
    h = min(s.h, 2.62)
    m = 1 if s.door > 0 else -1
    q = House(k, m)
    W, zf, zb = w/2, -WALL, -WALL-d
    H = W-1.05                                              # the hall is one metre five
    zk = max(-4.98, zb+3.9)                                 # the kitchen's front wall, the stairs before it, the best room's back
    zs = zk+1.03
    ud = float(np.clip(m*s.door, H+.49, W-.47))
    door = hole(m*ud-.43, 0, m*ud+.43, 2.06)
    fan = arch(m*ud, 2.13, .80, .40)
    uw = (H-.08-W)/2
    win = hole(m*uw-.60, .80, m*uw+.60, 2.28)

    kitchen_front(k, q, door, fan, win, ud, uw)

    # ---- floors, ceilings, the skin of every room
    with k.papered('d_lino', 1.22):
        q.flat(-W, zb, W, zk, 0, None)
        q.flat(H, zk, W, zf, 0, None)
    q.flat(-W, zk, H, zf, 0, ('cloth', rgb(120, 60, 56)))
    q.box(H+.20, .001, zk+.10, W-.20, .010, zf-.62, ('cloth', rgb(104, 40, 40)), 'd')
    for e in (H+.225, W-.225):
        q.box(e-.018, .010, zk+.12, e+.018, .012, zf-.64, ('cloth', rgb(206, 178, 120)), 'd')
    ceil_ = ('stucco', rgb(240, 234, 214))
    q.flat(-W, zb, W, zk+.08, h, ceil_, False)
    q.flat(H, zk+.08, W, zf, h, ceil_, False)
    q.flat(-W, zs, H, zf, h, ceil_, False)
    top = 4.55
    fd, kd = (.42, 1.16), (H+.10, H+.90)                    # the best room's door along the hall from its back end; the kitchen's across it
    lz = zf-zs
    papers = [((W, zk+.08), (W, zf), ()), ((H, zf), (H, zs), [(lz-fd[1], -.01, lz-fd[0], 2.0)]), ((H, zk+.08), (W, zk+.08), [(kd[0]-H, -.01, kd[1]-H, 2.0)])]
    f, l = q.wall((W, zf), (H, zf))
    with f:
        x0, x1 = sorted((q.x(W-ud-.43, l), q.x(W-ud+.43, l)))
        with k.papered('d_roses', .56):
            k.plate([(-l/2, 0), (l/2, 0), (l/2, h), (-l/2, h)], [hole(x0, 0, x1, 2.06), arch((x0+x1)/2, 2.13, .80, .40)], -.12, 0, None)
    brown = ('gloss', rgb(118, 80, 52))
    for a, b, cut in papers:
        with k.papered('d_roses', .56):
            q.face(a, b, 0, h, None, cut)
        gaps = [(t0-.075, t1+.075) for t0, _, t1, _ in cut]
        q.trim(a, b, 0, .98, .010, brown, gaps)             # lincrusta below, painted brown so that it need not be washed
        q.trim(a, b, .98, 1.03, .024, brown, gaps)
        q.trim(a, b, 0, .15, .022, brown, gaps)
        for t0, _, t1, _ in cut:
            q.casing(a, b, t0, t1, 2.0)
    kitchen_stairs(k, q, W, H, zk, zs, h, top)
    kitchen_best(k, q, W, H, zf, zs, h, fd, uw)

    kw, kd_ = (-1.25, 1.06, .15, 2.12), (.98, 0, 1.72, 2.0)
    faces = [((-W, zb), (W, zb), [(kw[0]+W, kw[1], kw[2]+W, kw[3]), (kd_[0]+W, -.01, kd_[2]+W, 2.0)], .25), ((-W, zk), (-W, zb), (), .04), ((W, zb), (W, zk), (), .04),
             ((W, zk), (-W, zk), [(W-kd[1], -.01, W-kd[0], 2.0)], .04)]
    for a, b, cut, deep in faces:
        with k.papered('d_paperkit', .70):
            q.face(a, b, 0, h, None, cut, deep)
        gaps = [(t0-.06, t1+.06) for t0, v0, t1, v1 in cut if v0 < .5]
        q.trim(a, b, 0, 1.0, .008, NILE, gaps)
        q.trim(a, b, 1.0, 1.045, .022, SKIRT, gaps)
        q.trim(a, b, 0, .13, .018, SKIRT, gaps)
    q.casing((W, zk), (-W, zk), W-kd[1], W-kd[0], 2.0)
    q.box(kd[0]-.02, 0, zk, kd[0], 2.0, zk+.08, IVORY, 'fb')
    q.box(kd[1], 0, zk, kd[1]+.02, 2.0, zk+.08, IVORY, 'fb')
    q.box(kd[0], 1.99, zk, kd[1], 2.01, zk+.08, IVORY, 'fb')
    q.box(kd_[0]-.02, 0, zb-.25, kd_[0], 2.0, zb, IVORY, 'fb')
    q.box(kd_[2], 0, zb-.25, kd_[2]+.02, 2.0, zb, IVORY, 'fb')
    q.box(kd_[0], 1.99, zb-.25, kd_[2], 2.01, zb, IVORY, 'fb')
    q.box(kd_[0], -.02, zb-.25, kd_[2], .004, zb, 'slate', 'd')
    kitchen_yard(k, q, r, W, zb)
    kitchen_back(k, q, W, zb, kw, kd_)
    kitchen_fire(k, q, r, W, zk, zb)
    kitchen_dresser(k, q, r, W, zk)
    kitchen_table(k, q, r, W, zk, zb, h)
    # the kitchen's door stands open against the wall of the hall's side
    with k.at(m*(kd[1]), 0, zk-.02, turn=m*-84):
        x0, x1 = (0, .78) if m > 0 else (-.78, 0)
        k.box(x0, .01, -.02, x1, 1.98, .02, IVORY, 'd')
        for y0, y1 in ((.18, .86), (1.0, 1.82)):
            for z0, z1 in ((-.026, -.02), (.02, .026)):
                k.box(x0+.12, y0, z0, x1-.12, y1, z1, IVORY, 'b' if z0 > 0 else 'f')
    # ---- walls for whoever runs into them
    q.solid(H-.08, zf-(lz-fd[1]), H, zf, 0, h, True)
    q.solid(H-.08, zs, H, zs+fd[0], 0, h, True)
    q.solid(-W, zs-.08, H, zs, 0, h, True)
    q.solid(-W, zk, kd[0], zk+.08, 0, h, True)
    q.solid(kd[1], zk, W, zk+.08, 0, h, True)
    q.solid(-W, zk+.08, H-.30, zs-.08, 0, h, True)
    k.boundary([(m*ud-.36, m*ud+.36)])
    k.tread((0, 0, zf+.35), (0, 0, zb), w/2)
    k.mark('keeper_oldwoman', 0, 0, 0)
    k.use('pellow', m*.1, 1.2, (zk+zb)/2, 11.3)
    k.marks.update(eye=(0., 1.5, (zk+zb)/2), name="Mrs Pellow's kitchen", height=top)


def kitchen_front(k, q, door, fan, win, ud, uw):
    s, m = k.site, q.m
    brick, white, blue = 'brick_red', ('stucco', rgb(236, 232, 222)), ('gloss', rgb(38, 68, 122), SHINY)
    front_wall(k, [door, fan, win], brick)
    cx = m*ud
    with k.of(group=FRONT):
        ring = arch(cx, 2.09, 1.16, .60)
        k.plate(ring, [fan], 0, .045, white, edge=True)
        k.box(cx-.09, 2.60, 0, cx+.09, 2.80, .08, white, 'b', bevel=.012)
        for e in (-1, 1):
            k.box(cx+e*.505-.075, s.foot, 0, cx+e*.505+.075, 2.09, .045, white, 'b', bevel=.008)
        k.box(win.lo[0]-.12, win.hi[1], 0, win.hi[0]+.12, win.hi[1]+.22, .045, white, 'b', bevel=.010)
        k.box(win.lo[0]-.10, win.lo[1]-.10, 0, win.hi[0]+.10, win.lo[1], .11, white, 'b', bevel=.012)
        k.box(s.left, s.foot, 0, s.right, .32, .030, ('stucco', rgb(122, 126, 126)), 'b', bevel=.008)
        px = s.left+.14 if m > 0 else s.right-.14           # a drainpipe, a vent, the gas
        k.tube([(px, s.foot, .07), (px, s.head, .07)], .038, ('gloss', rgb(30, 32, 34)), 9)
        k.boxes([(px-.05, y, 0, px+.05, y+.05, .11) for y in (.6, 1.9, 3.1)], ('gloss', rgb(30, 32, 34)), 'b')
        k.box(cx-m*.92-.10, .42, 0, cx-m*.92+.10, .52, .012, ('metal', rgb(70, 72, 74)), 'b')
        k.box(cx-.60, -.10, 0, cx+.60, .012, .30, ('stucco', rgb(226, 214, 180)), 'bd', bevel=.012)              # the step, whitened on Fridays
        k.put('d_milk', cx+m*.42, .012, .10)
        k.put('d_milk', cx+m*.42, .012, .20, 30)
        k.box(cx-m*.52-.10, .012, .12, cx-m*.52+.10, .03, .14, ('gloss', rgb(30, 30, 32)))
        k.boxes([(cx-m*.52+e*.09-.008, .012, .11, cx-m*.52+e*.09+.008, .15, .15) for e in (-1, 1)]+[(cx-m*.52-.09, .11, .126, cx-m*.52+.09, .13, .134)], ('gloss', rgb(30, 30, 32)))
        k.box(cx-m*.50-.055, 1.60, .045, cx-m*.50+.055, 1.67, .050, BRASS, 'b')
        k.picture('d_number', cx-m*.50-.052, 1.602, cx-m*.50+.052, 1.668, .053)
    door_frame(k, door, IVORY, step='sandstone')
    steps_out(k, door)
    door_leaf(k, door, blue, None, left=m > 0, panels=2, letter=True)
    shaped_window(k, fan, IVORY, [box(cx-.011, 0, cx+.011, 9)], rim=.045)
    lining(k, win, IVORY)
    glazed(k, win, IVORY, cols=1, rows=2, z=-.13, bar=.045, rim=.05)
    k.use('door', cx, 1.0, -.4)


def kitchen_stairs(k, q, W, H, zk, zs, h, top):
    """Up, to the left, out of sight. A light has been left on."""
    m, z0, z1 = q.m, zk+.08, zs-.08
    with k.papered('d_roses', .56):
        q.face((-W, z0), (H, z0), 0, top, None)
        q.face((H, z1), (-W, z1), 0, top, None)
        q.face((-W, z1), (-W, z0), 0, top, None)
        q.face((H, z0), (H, z1), h, top, None)
    q.flat(-W, z0, H, z1, top, ('stucco', rgb(240, 234, 214)), False)
    n, go = 14, .232
    rise = (h+.22)/n
    red, tan = ('cloth', rgb(112, 42, 42)), ('gloss', rgb(222, 214, 188))
    for i in range(n):
        u, y = H-.10-i*go, (i+1)*rise
        q.box(u-go-.02, y-rise, z0, u, y, z1, tan, 'dl')
        q.box(u-go, y, z0+.15, u+.004, y+.008, z1-.15, red, 'd')
        q.box(u, y-rise, z0+.15, u+.008, y+.008, z1-.15, red, 'dl')
        x = m*(u+.016)
        k.tube([(x, y-rise+.016, z0+.12), (x, y-rise+.016, z1-.12)], .006, BRASS, 6)
    q.flat(-W, z0, H-.10-n*go, z1, n*rise, red)
    for z in (z0+.045,):
        k.tube([(m*(H-.05), .98, z), (m*(H-.10-n*go), .98+n*rise, z)], .021, ('oak', rgb(128, 86, 56)), 8)
    k.lamp(m*(-W+.5), top-.35, (z0+z1)/2, times(WARM, .42), .08)
    # the hall: what hangs in it
    f, l = q.wall((W, zk+.08), (W, -WALL))
    with f:
        x = q.x(l-1.35, l)
        k.box(x-.42, 1.62, .012, x+.42, 1.72, .034, ('oak', rgb(128, 86, 56)), 'b', bevel=.006)
        for i, c in enumerate(((94, 98, 84), None, (124, 66, 60))):
            u = x-.27+i*.27
            k.tube([(u, 1.68, .034), (u, 1.66, .09), (u, 1.70, .105)], .006, BRASS, 6)
            if c:
                k.put('coat', u, 1.70, .02, 0, tint=rgb(*c), scale=.78)
        k.put('umbrella', x+.52, 0, .11, 0, 7, tint=rgb(70, 40, 60))
        x = q.x(1.05, l)
        frame(k, 'd_barometer', x, 1.56, .20, .20, ('oak', rgb(128, 86, 56)), z=.004, border=.03)
        k.box(x-.26, .60, .012, x+.26, .63, .25, ('oak', rgb(150, 100, 64)), '', bevel=.006)
        k.boxes([(x+e*.23-.012, .40, .012, x+e*.23+.012, .60, .20) for e in (-1, 1)], ('oak', rgb(150, 100, 64)), 'u')
        k.put('telephone', x+.05, .63, .13, tint=rgb(226, 214, 186))
        k.box(x-.24, .632, .05, x-.10, .642, .21, ('cloth', rgb(60, 70, 110)), 'd')
        k.solid(x-.26, 0, x+.26, .25, .3, 1)
    k.put('d_shade', m*(H+W)/2, h, -2.2, scale=.62)
    k.lamp(m*(H+W)/2, h-.58, -2.2, times(WARM, .75), .07)


def kitchen_best(k, q, W, H, zf, zs, h, fd, uw):
    """The best room: opened at Christmas, and for the doctor."""
    m = q.m
    E = H-.08
    lz = zf-zs
    f, l = q.wall((E, zf), (-W, zf))
    with f:
        x0, x1 = sorted((q.x(E-uw-.60, l), q.x(E-uw+.60, l)))
        with k.papered('d_roses', .56):
            k.plate([(-l/2, 0), (l/2, 0), (l/2, h), (-l/2, h)], [hole(x0, .80, x1, 2.28)], -.12, 0, None)
        lace = ('cloth', rgb(240, 238, 230))
        with k.of(shade=False):                             # nets: the day comes through, the neighbours do not
            k.sheet(np.array([[(x, y, .035+.012*math.sin(x*62)) for y in (1.34+.012*math.cos(x*48), .84)] for x in np.linspace(x0-.03, x1+.03, 60)]), lace, two=True)
        k.tube([(x0-.05, 1.345, .035), (x1+.05, 1.345, .035)], .005, BRASS, 6)
        for a, b in ((x0-.24, x0+.02), (x1-.02, x1+.24)):
            k.sheet(np.array([[(x, y, .075+.030*math.sin(x*66)) for y in (2.42, 1.2, .10)] for x in np.linspace(a, b, 22)]), ('cloth', rgb(134, 60, 62)), two=True)
        k.box(x0-.26, 2.38, .02, x1+.26, 2.52, .14, ('cloth', rgb(134, 60, 62)), 'b', bevel=.02)
    with k.papered('d_roses', .56):
        q.face((-W, zf), (-W, zs), 0, h, None)
        q.face((-W, zs), (E, zs), 0, h, None)
        q.face((E, zs), (E, zf), 0, h, None, [(fd[0], -.01, fd[1], 2.0)])
    for a, b, gaps in (((-W, zf), (-W, zs), ()), ((-W, zs), (E, zs), ()), ((E, zs), (E, zf), [(fd[0]-.07, fd[1]+.07)])):
        q.trim(a, b, 0, .16, .02, IVORY, gaps)
        q.trim(a, b, 2.18, 2.22, .03, IVORY)
    q.casing((E, zs), (E, zf), *fd, 2.0)
    q.box(H-.08, 0, zs+fd[0]-.018, H, 2.0, zs+fd[0], IVORY, 'lr')
    q.box(H-.08, 0, zs+fd[1], H, 2.0, zs+fd[1]+.018, IVORY, 'lr')
    q.box(H-.08, 1.99, zs+fd[0], H, 2.01, zs+fd[1], IVORY, 'lru')
    with k.at(m*(E-.02), 0, zs+fd[1], turn=m*(90+68)):      # the door, ajar
        x0, x1 = (0, .73) if m > 0 else (-.73, 0)
        k.box(x0, .01, -.02, x1, 1.98, .02, IVORY, 'd')
        for y0, y1 in ((.18, .86), (1.0, 1.82)):
            for z0, z1 in ((-.026, -.02), (.02, .026)):
                k.box(x0+.12, y0, z0, x1-.12, y1, z1, IVORY, 'b' if z0 > 0 else 'f')
        e = .67 if m > 0 else -.67
        for z in (-1, 1):
            k.lathe([(0, -.02), (.024, -.008), (.024, .008), (0, .02)], 12, BRASS, (e, 1.0, z*.055), cap=False)
    # what one sees through the gap: a settee nobody has worn, a cabinet, a fire that is a vase of paper flowers
    plush = ('cloth', rgb(150, 164, 128))
    with k.at(m*(uw+.02), 0, zf-.36):                       # a lamp in the window, for the street's sake
        k.lathe([(.20, .56), (.205, .57), (.205, .59), (.19, .595)], 20, ('oak', rgb(150, 100, 64)))
        k.lathe([(.13, 0), (.12, .02), (.022, .05), (.020, .50), (.05, .56)], 12, ('oak', rgb(150, 100, 64)), cap=False)
        k.put('d_stdlamp', 0, .595, 0, scale=.34)
        k.lamp(0, 1.09, 0, times(WARM, .55), .06)
        k.drum(0, 0, .2, 0, .6)
    with k.at(m*-.62, 0, zs+.46):
        k.box(-.80, .08, -.36, .80, .40, .40, plush, 'd', bevel=.03)
        k.box(-.80, .40, -.38, .80, .86, -.14, plush, '', bevel=.05)
        for e in (-1, 1):
            k.box(e*.80-.11, .08, -.38, e*.80+.11, .62, .40, plush, 'd', bevel=.05)
            k.box(e*.36-.34, .40, -.12, e*.36+.34, .50, .40, ('cloth', rgb(164, 178, 142)), 'd', bevel=.04)
            k.box(e*.36-.18, .58, -.142, e*.36+.18, .865, -.134, LINEN, '')
        k.solid(-.92, -.38, .92, .40, 0, .8)
    with k.at(m*-W, 0, zf-1.75, turn=m*90):
        k.box(-.58, 0, .012, .58, 1.06, .26, ('gloss', rgb(196, 170, 130)), 'b', bevel=.012)
        k.box(-.66, 1.06, .012, .66, 1.11, .32, ('gloss', rgb(196, 170, 130)), '', bevel=.012)
        k.box(-.26, .06, .26, .26, .62, .262, ('gloss', rgb(26, 22, 22)), 'b')
        k.put('d_catkins', 0, .06, .34, 10, scale=.8)
        frame(k, 'd_photo_wrens', 0, 1.62, .60, .40, ('oak', rgb(128, 86, 56)), z=.012)
        k.put('d_pho_far', -.42, 1.11, .20, 8)
        k.put('toby', .42, 1.11, .18, -10)
        k.solid(-.62, 0, .62, .34, 0, 1.1)
    assert lz > 0


def kitchen_yard(k, q, r, W, zb):
    """Behind the glass: her yard, under whatever sky there is. The house is deep enough to hold it, nobody can go there."""
    z0, z1 = zb-.25, zb-4.10
    brick, wash = 'brick_red', ('stucco', rgb(232, 230, 220))
    u1 = W+.55
    q.flat(-u1, z1, u1, z0, -.16, 'yorkstone')
    q.face((-u1, z0), (-u1, z1), -.2, 1.90, wash)
    q.face((-u1, z1), (u1, z1), -.2, 1.90, brick, [(u1-1.50, -.16, u1-.72, 1.72)])
    q.face((u1, z1), (u1, z0), -.2, 1.90, brick)
    for a in ((-u1-.12, z1, -u1+.05, z0), (u1-.05, z1, u1+.12, z0), (-u1, z1-.12, u1, z1+.05)):
        q.box(a[0], 1.88, a[1], a[2], 1.96, a[3], ('concrete', rgb(190, 184, 172)), 'd', bevel=.012)
    gate = ('planks', rgb(96, 120, 132))
    q.box(-1.50, -.14, z1-.06, -.72, 1.72, z1-.02, gate, 'b')
    q.box(-1.44, .30, z1-.02, -.78, .40, z1, gate, 'b')
    q.box(-1.44, 1.30, z1-.02, -.78, 1.40, z1, gate, 'b')
    # the privy, whitewashed, kept for the coal and the bicycle
    q.box(1.36, -.16, z1, u1, 2.12, z1+1.30, wash, 'dbr')
    x0, x1 = sorted((q.m*1.24, q.m*(u1+.1)))
    k.quads([[(x0, 2.10, z1+1.42), (x1, 2.10, z1+1.42), (x1, 2.52, z1-.05), (x0, 2.52, z1-.05)]], 'slate')
    q.box(1.62, -.14, z1+1.30, 2.30, 1.72, z1+1.33, ('planks', rgb(70, 104, 150)), 'b')
    q.box(-u1, -.16, z1+.95, -u1+.95, .62, z1+2.35, ('concrete', rgb(176, 172, 162)), 'd', bevel=.02)                 # the bunker
    k.lathe([(.20, -.16), (.23, -.12), (.235, .46), (.245, .47), (.24, .50), (.06, .56), (.04, .60), (0, .61)], 18, ('metal', rgb(150, 154, 156)), (q.m*-1.75, 0, z1+2.9), cap=False)
    with k.at(q.m*u1, 1.12, z0-1.35, turn=-90*q.m):         # the bath on its nail
        g = np.array([[((.30-.07*t)*math.cos(a), (.56-.12*t)*math.sin(a), .05+.24*(1-t)) for t in (0, .4, .8, 1.)] for a in np.linspace(0, math.tau, 25)])
        k.sheet(g, ('metal', rgb(168, 172, 174)), around=True, two=True)
        k.poly([(.23*math.cos(a), .44*math.sin(a), .05) for a in np.linspace(0, math.tau, 25)[:-1]], ('metal', rgb(150, 154, 156)))
    a, b = np.array([q.m*-(u1-.02), 2.02, z0-.5]), np.array([q.m*1.30, 2.14, z1+.9])
    p = [a+(b-a)*t-(0, .12*math.sin(math.pi*t), 0) for t in np.linspace(0, 1, 9)]
    k.tube(p, .004, ('cloth', rgb(222, 218, 200)), 5)
    for t, c, wide, long in ((.18, (226, 226, 220), .42, .62), (.40, (150, 176, 206), .36, .50), (.56, (232, 208, 150), .20, .34), (.70, (196, 120, 116), .30, .44)):
        o, e = a+(b-a)*t-(0, .12*math.sin(math.pi*t), 0), (b-a)/np.linalg.norm(b-a)
        g = np.array([[o+e*x+np.array([.05*math.sin(y*5+x*9)*y, -y*long, .10*y*y+.02*math.sin(x*22)*y]) for y in (0, .33, .66, 1.)] for x in np.linspace(-wide/2, wide/2, 7)])
        k.sheet(g, ('cloth', rgb(*c)), two=True)
    k.tube([(q.m*-.55, -.16, z0-1.7), (q.m*-.42, 2.06, z0-1.9)], .017, ('oak', rgb(190, 160, 120)), 7)
    for u, z in ((-1.75, z0-.40), (1.2, z0-2.0)):
        k.put('d_geranium', q.m*u, -.16, z, 50, scale=1.2)
    # beyond the wall: the backs of the next street and the sky; lit by it, and dark with it
    f, l = q.wall((-3.9, z1-1.6), (3.9, z1-1.6))
    with f:
        to_sky(k, 'd_overback', -l/2, 1.15, l/2, 1.15+l*288/640*1.15, 0, 40)
    for a, b in (((-3.9, z0+.3), (-3.9, z1-1.6)), ((3.9, z1-1.6), (3.9, z0+.3))):
        f, l = q.wall(a, b)
        with f:
            to_sky(k, 'd_overside', -l/2, .9, l/2, 5.2, 0, 40)


def kitchen_back(k, q, W, zb, kw, kd):
    """The wall to the yard: the cooker, the sink under the window, the Admiral, the back door."""
    m = q.m
    with k.at(0, 0, zb-WALL, turn=180):                     # as the street's windows are made: this one looks the other way
        h = hole(min(-m*kw[0], -m*kw[2]), kw[1], max(-m*kw[0], -m*kw[2]), kw[3])
        with k.of(group=ROOM):
            z = WALL-.17-WALL
            bars = panes_of(h, .055, [box((h.lo[0]+h.hi[0])/2-.020, 0, (h.lo[0]+h.hi[0])/2+.020, 9), box(-9, 1.735, 9, 1.775)])
            k.plate(h, bars, z-.025, z+.025, IVORY, back=True)
        with k.of(group=GLASS):
            k.rect(h.lo[0]+.05, h.lo[1]+.05, h.hi[0]-.05, h.hi[1]-.05, z, 'glass', uv=[(0, 0), (1.3, 0), (1.3, .96), (0, .96)])
        # the back door
        e = hole(min(-m*kd[0], -m*kd[2]), .012, max(-m*kd[0], -m*kd[2]), 1.99)
        g = hole(e.lo[0]+.12, 1.02, e.hi[0]-.12, 1.84)
        z = -.10
        green = ('gloss', rgb(84, 122, 108))
        k.plate(e, [g], z-.022, z+.022, green, back=True)
        k.boxes([((g.lo[0]+g.hi[0])/2-.012, 1.02, z-.014, (g.lo[0]+g.hi[0])/2+.012, 1.84, z+.014), (g.lo[0], 1.42, z-.014, g.hi[0], 1.444, z+.014)], green)
        k.box(e.lo[0]+.12, .18, z-.030, e.hi[0]-.12, .88, z-.022, green, 'f')
        with k.of(group=GLASS):
            k.rect(g.lo[0]-.01, 1.01, g.hi[0]+.01, 1.85, z, 'glass', uv=[(0, 0), (.5, 0), (.5, .8), (0, .8)])
        x = e.lo[0]+.06 if m > 0 else e.hi[0]-.06
        k.lathe([(0, -.03), (.024, -.012), (.024, .010), (0, .02)], 12, ('gloss', rgb(30, 24, 22), SHINY), (x, 1.0, z-.05), cap=False)
        k.boxes([(x-.012, 1.60, z-.05, x+.012, 1.70, z-.022)], BRASS)
    q.casing((-W, zb), (W, zb), kd[0]+W, kd[2]+W, 2.0)
    f, l = q.wall((-W, zb), (W, zb))
    with f:
        k.plate(hole(min(m*kw[0], m*kw[2])-.07, kw[1]-.03, max(m*kw[0], m*kw[2])+.07, kw[3]+.07), [hole(min(m*kw[0], m*kw[2]), kw[1], max(m*kw[0], m*kw[2]), kw[3])], 0, .020, IVORY, edge=True)
        x0, x1 = sorted((m*kw[0], m*kw[2]))
        k.box(x0-.05, kw[1]-.035, -.17, x1+.05, kw[1]+.002, .09, IVORY, 'b', bevel=.008)
        for a, b in ((x0-.12, x0+.17), (x1-.17, x1+.12)):   # half curtains of her own making, a pelmet
            k.sheet(np.array([[(x, y, .055+.018*math.sin(x*80)) for y in (2.16, 1.7, 1.13)] for x in np.linspace(a, b, 20)]), ('cloth', rgb(226, 178, 92)), two=True)
        g = np.array([[(x, y, .080+.014*math.sin(x*70)) for y in (2.24, 2.05+.012*math.cos(x*40))] for x in np.linspace(x0-.14, x1+.14, 70)])
        k.sheet(g, ('cloth', rgb(226, 178, 92)), two=True)
        k.put('d_geranium', m*-.98, kw[1]+.002, -.045, 20, scale=.78)
        k.put('sauce', m*.02, kw[1]+.002, -.03, tint=rgb(92, 160, 90), scale=.9)
        k.put('d_jug', m*-.22, kw[1]+.074, -.04, 200)
        # the sink: white, deep, two drainers, a curtain under it
        s0, s1 = sorted((m*-1.42, m*.24))
        k.box(s0, .84, .012, s1, .885, .54, ('gloss', rgb(240, 240, 234), SHINY), 'b', bevel=.012)
        k.box(s0, .885, .012, s1, .965, .040, ('gloss', rgb(240, 240, 234), SHINY), 'b', bevel=.008)
        c = m*-.52
        k.box(c-.25, .886, .10, c+.25, .888, .47, ('gloss', rgb(206, 208, 204)), 'd')
        k.boxes([(c-.225, .8885, .125, c+.225, .8900, .445)], ('gloss', rgb(120, 124, 124)), 'd')
        for e in (-1, 1):
            k.boxes([(c+e*(.32+i*.055)-.008, .885, .10, c+e*(.32+i*.055)+.008, .893, .50) for i in range(6 if e == -m else 5)], ('gloss', rgb(228, 228, 222), SHINY), 'd')
            k.tube([(c+e*.09, .965, .030), (c+e*.09, 1.02, .034), (c+e*.09, 1.035, .10), (c+e*.09, 1.01, .15)], .011, 'chrome', 8)
            k.lathe([(.010, 0), (.026, .012), (.026, .022), (.012, .030), (0, .031)], 10, 'chrome', (c+e*.09, 1.036, .036), cap=False)
        with k.papered('d_gingham', .62):
            xs = np.linspace(s0+.02, s1-.02, 74)
            k.sheet(np.array([[(x, y, .490+.016*math.sin(x*58)) for y in (.835, .06)] for x in xs]), None, two=True)
        k.solid(s0, 0, s1, .55, 0, .9)
        d0 = m*-1.12                                        # washed up: two of everything, from habit
        k.boxes([(d0-.17, .895, .12, d0+.17, .901, .44)], ('gloss', rgb(200, 90, 80)), 'd')
        for i in range(2):
            with k.at(d0-.08+i*.06, .902, .28, turn=90):
                k.put('plate_up', 0, 0, 0, tint=rgb(236, 238, 238), scale=.86)
        k.put('d_cup_dry', d0+.09, .902, .20, 30)
        k.put('d_cup_dry', d0+.09, .902, .35, 130)
        k.put('d_towel_hung', m*.40, 1.52, .012)
        # the cooker in its corner
        cx = m*(-W+.31)
        k.put('d_cooker', cx, 0, .30)
        k.put('d_kettle', cx+m*-.125, .921, .425, 150 if m > 0 else 30)
        k.mark('hob', cx+m*-.125, .904, .425)
        demo(k, 'd_flame', cx+m*-.125, .904, .425)
        k.put('d_sauce', cx-.12, 1.632, .10)
        k.solid(cx-.28, 0, cx+.28, .64, 0, 1.6)
        k.use('kettle_d', cx, 1.0, .62, 1.05)
    cu = .60
    k.put('d_cage', m*cu, 0, zb+.34, 20)
    k.drum(m*cu, zb+.34, .19, 0, 1.6)
    k.mark('perch', m*cu, 1.386, zb+.34, m*-14)
    k.use('admiral', m*cu, 1.35, zb+.45, 1.0)
    demo(k, 'd_budgie_b', m*cu, 1.386, zb+.34, m*-14, scale=.25)
    # the corner of the back door: his cap, his boots
    f, l = q.wall((W, zb), (W, zb+2.2))
    with f:
        x = q.x(.62, l)
        k.box(x-.30, 1.60, .010, x+.30, 1.68, .030, ('oak', rgb(150, 100, 64)), 'b', bevel=.005)
        k.put('d_cap', x-.17, 1.63, .030)
        k.tube([(x+.02, 1.63, .030), (x+.02, 1.62, .08), (x+.02, 1.66, .095)], .007, BRASS, 6)
        k.tube([(x+.20, 1.63, .030), (x+.20, 1.62, .08), (x+.20, 1.66, .095)], .007, BRASS, 6)
        g = np.array([[(x+.20+(.045+.10*t)*math.cos(a)*(1+.10*math.cos(5*a)), 1.64-.62*t, .070+(.030+.035*t)*math.sin(a)) for t in np.linspace(0, 1, 6)] for a in np.linspace(0, math.tau, 26)])
        k.sheet(g, ('cloth', rgb(108, 132, 172)), around=True, two=True)                                   # a pinafore
        k.put('d_boots', x-.14, .0, .20, 0)
        k.solid(x-.28, 0, x, .34, 0, .3)


def kitchen_fire(k, q, r, W, zk, zb):
    """The breast of the old range, tiled over in 1956; a gas fire; what stands on the shelf."""
    m = q.m
    zc = zk-1.42
    f, l = q.wall((-W, zk), (-W, zb))
    with f:
        x = q.x(1.42, l)
        with k.papered('d_paperkit', .70):
            k.box(x-.68, 0, 0, x+.68, k.marks.get('low', 2.62), .30, None, 'bud')
        tile_ = ('gloss', rgb(206, 186, 146), SHINY)
        k.box(x-.60, 0, .30, x+.60, 1.02, .37, tile_, 'bd', bevel=.012)
        k.boxes([(x-.60, y-.002, .370, x+.60, y+.002, .372) for y in (.17, .34, .51, .68, .85)], ('gloss', rgb(168, 146, 110)), 'b')
        k.box(x-.68, 1.02, .28, x+.68, 1.065, .50, ('oak', rgb(168, 112, 70)), '', bevel=.012)
        k.box(x-.66, 0, .37, x+.66, .045, .72, tile_, 'd', bevel=.010)
        k.box(x-.27, .06, .37, x+.27, .66, .46, ('gloss', rgb(132, 104, 78)), 'b', bevel=.02)
        k.box(x-.22, .16, .46, x+.22, .56, .464, ('gloss', rgb(30, 24, 22)), 'b')
        for i in range(4):
            k.box(x-.195+i*.10, .18, .464, x-.195+i*.10+.082, .54, .474, ('stucco', rgb(255, 120, 44), LIT), 'b', ao=.09)
        k.boxes([(x-.21, y, .492, x+.21, y+.005, .497) for y in (.22, .29, .36, .43, .50)], 'chrome')
        k.lamp(x, .36, .58, (.62, .20, .05), .14, (0, 0, 1), -.2, .7, name='fire')
        k.solid(x-.68, 0, x+.68, .50, 0, 2)
        k.put('d_mantelclock', x, 1.065, .385)
        k.mark('dclock_c', x, 1.165, .428)
        k.use('dclock', x, 1.165, .43, PLAY)
        demo(k, 'd_hand_h', x, 1.165, .428, roll=-28, scale=.125)
        demo(k, 'd_hand_m', x, 1.165, .430, roll=-338, scale=.125)
        k.put('d_pho_yard', x-.31, 1.065, .40, 12)
        k.put('d_pho_far', x+.34, 1.065, .40, -10)
        with k.at(x+.215, 1.067, .335, tilt=-12, roll=-4):
            k.picture('d_airmail', -.075, 0, .075, .094, .002)
        for e in (-.56, .55):
            k.put('d_candlestick_low', x+e, 1.065, .39)
        frame(k, 'd_sampler', x, 1.76, .42, .33, ('oak', rgb(128, 86, 56)), z=.302, border=.028)
        k.box(x-.52, .001, .74, x+.52, .012, 1.42, ('cloth', rgb(112, 86, 96)), 'd')                       # a rug of rags
        rr = Random(6)
        k.boxes([(x-.52, .012, .74+i*.034, x+.52, .0145, .74+i*.034+.026) for i in range(20)], ('cloth', rgb(150, 116, 104)), 'd')
        k.boxes([(x-.40, .0145, .84+i*.068, x+.40, .017, .84+i*.068+.030) for i in range(8)], ('cloth', rgb(84, 100, 130)), 'd')
        assert rr
    a = 62                                                  # her chair, turned to the fire and to the door
    q.put('d_wing', -.92, 0, zk-.62, 180+a)
    t = math.radians(m*(180+a))
    x, z = m*-.92, zk-.62
    k.seat('serve', x+.10*math.sin(t), z+.10*math.cos(t), math.degrees(t), 'ActSit', -.005, 1, (x+.62*math.sin(t), z+.62*math.cos(t)))
    k.drum(x, z, .36, 0, .8)
    q.put('d_stdlamp', -W+.30, 0, zk-.32)
    k.lamp(m*(-W+.30), 1.30, zk-.32, times(WARM, .85), .09)
    k.drum(m*(-W+.30), zk-.32, .15, 0, 1.3)
    q.put('d_slippers', -1.42, .012, zk-1.10, 118)
    with k.at(m*-.40, 0, zk-.52):                           # what she is making, in its bag
        k.lathe([(0, .004), (.10, 0), (.15, .10), (.155, .20), (.13, .27), (.12, .27), (.14, .19)], 14, ('cloth', rgb(92, 108, 86)), cap=False)
        k.put('d_knitting', 0, .20, 0, 30)


def kitchen_dresser(k, q, r, W, zk):
    """Deal, waxed: the blue plates that are for looking at, a tin from the works, letters."""
    m = q.m
    f, l = q.wall((W, zk), (-W, zk))
    wood, dark = ('oak', rgb(214, 162, 108)), ('oak', rgb(170, 120, 78))
    with f:
        x = q.x(W-.36, l)
        w = .68
        k.box(x-w, .09, .012, x+w, .84, .44, wood, 'bd')
        k.box(x-w, 0, .012, x+w, .09, .40, dark, 'bd')
        k.box(x-w-.02, .84, .012, x+w+.02, .875, .47, wood, '', bevel=.008)
        for e in (-1, 1):
            k.box(x+e*w/2-.31, .66, .44, x+e*w/2+.31, .80, .455, wood, 'b', bevel=.006)
            k.box(x+e*w/2-.31, .13, .44, x+e*w/2+.31, .62, .455, wood, 'b', bevel=.006)
            for y in (.73, .40):
                with k.at(x+e*(w/2 if y > .5 else .09), y, .455, tilt=90):
                    k.lathe([(.010, 0), (.008, .010), (.017, .020), (.017, .028), (0, .034)], 10, dark, cap=False)
            k.box(x+e*(w-.012)-.012, .875, .012, x+e*(w-.012)+.012, 2.02, .20, wood, 'b')
        k.rect(x-w, .875, x+w, 2.0, .012, dark)
        k.box(x-w-.04, 2.0, .012, x+w+.04, 2.06, .25, wood, 'b', bevel=.012)
        ys = (1.24, 1.60)
        for y in ys:
            k.box(x-w+.02, y-.022, .012, x+w-.02, y, .185, wood, 'b')
            k.box(x-w+.02, y+.030, .150, x+w-.02, y+.038, .158, wood)
        for y in ys:
            for i in range(5):
                k.put('d_plateblue', x-.50+i*.25, y, .075, r.uniform(-2, 2))
        for i in range(6):
            k.tube([(x-.50+i*.20, 1.578, .172), (x-.50+i*.20, 1.560, .180), (x-.50+i*.20, 1.552, .170)], .002, BRASS, 4)
            if i not in (3,):
                k.put('d_jug', x-.50+i*.20, 1.560, .172, 90+r.uniform(-20, 20))
        k.put('d_tin', x-.46, .875, .20, 12)
        k.put('d_pho_wrens', x+.06, .875, .22, -6)
        k.put('d_cup_dry', x+.30, .875, .24, 40)
        k.put('d_cup_dry', x+.46, .875, .16, 160)
        with k.at(x+.20, .877, .10, tilt=-14):
            k.picture('d_airmail', -.075, 0, .075, .094, .004)
        k.put('books1', x-.62, 2.06, .20, scale=.7)
        k.put('d_teapot', x+.36, 2.06, .13, 20)
        k.solid(x-w-.02, 0, x+w+.02, .47, 0, 2)
    # the fridge, the wireless on it, the calendar over it
    f, l = q.wall((W, zk-2.3), (W, zk))
    with f:
        x = q.x(.62, l)
        k.put('d_fridge', x, 0, .30)
        k.put('d_wireless', x-.02, 1.06, .20, 4)
        k.lamp(x+.10, 1.24, .34, (.05, .035, .015), .05, (0, 0, 1), 0., .7)
        k.box(x-.13, 1.42, .010, x+.13, 1.795, .014, ('stucco', rgb(238, 232, 214)), 'b')
        k.picture('d_calendar', -.128+x, 1.424, .128+x, 1.795, .017)
        k.tube([(x-.06, 1.80, .014), (x, 1.84, .012), (x+.06, 1.80, .014)], .0016, ('gloss', rgb(150, 40, 40)), 4)
        with k.at(x+.33, 1.36, .012, roll=-3):
            k.picture('d_list', -.05, 0, .05, .14, .003)
        k.solid(x-.28, 0, x+.28, .60, 0, 1.1)
        k.use('calendar_d', x, 1.5, .60, .85)


def kitchen_table(k, q, r, W, zk, zb, h):
    m = q.m
    tx, tz = m*.02, (zk+zb)/2-.10
    tw, td, ty = 1.16, .80, .745
    with k.at(tx, 0, tz):
        with k.papered('d_oilcloth', .82):
            k.box(-tw/2, ty-.02, -td/2, tw/2, ty, td/2, None, 'd')
            for a, b in (((-tw/2, td/2), (tw/2, td/2)), ((tw/2, td/2), (tw/2, -td/2)), ((tw/2, -td/2), (-tw/2, -td/2)), ((-tw/2, -td/2), (-tw/2, td/2))):
                o = np.array([(a[0]+b[0])/2, (a[1]+b[1])/2])
                o = o/np.linalg.norm(o)*.010
                k.quads([[(a[0]+o[0], ty-.20, a[1]+o[1]), (b[0]+o[0], ty-.20, b[1]+o[1]), (b[0], ty, b[1]), (a[0], ty, a[1])]], None)
        k.boxes([(e*(tw/2-.07)-.028, 0, g*(td/2-.07)-.028, e*(tw/2-.07)+.028, ty-.02, g*(td/2-.07)+.028) for e in (-1, 1) for g in (-1, 1)], ('oak', rgb(214, 162, 108)), 'ud')
        k.solid(-tw/2, -td/2, tw/2, td/2, 0, ty)
        # her place: the coupon, a pen, glasses; his: nothing, but laid
        k.lying('d_pools', -m*.30-.13, -.33, -m*.30+.13, -.15, ty+.003, turn=2)
        k.tube([(-m*.30+.09, ty+.007, -.16), (-m*.30+.19, ty+.007, -.24)], .0040, ('gloss', rgb(30, 60, 150)), 6)
        for e in (-1, 1):
            c = (-m*.30+e*.032, -.06)
            k.tube([(c[0]+.024*math.cos(t), ty+.010, c[1]+.017*math.sin(t)) for t in np.linspace(0, math.tau, 13)], .0022, ('gloss', rgb(110, 70, 40)), 5, closed=True)
            k.tube([(c[0]+e*.024, ty+.010, c[1]), (c[0]+e*.030, ty+.008, c[1]+.10)], .0020, ('gloss', rgb(110, 70, 40)), 5)
        k.put('d_daily0', m*.36, ty, .06, 14, scale=.86)
        k.put('d_tin', -m*.02, ty, .22, -16, scale=.86)
        k.put('d_milk', m*.12, ty, .27)
        k.put('d_sugar', -m*.20, ty, .13)
        k.mark('teapot_m', m*.13, ty, -.02, m*150)
        demo(k, 'd_teapot_cosy', m*.13, ty, -.02, m*150)
        k.mark('cup_l', m*.34, ty, -.24)                     # Lara's, and hers
        k.mark('cup_h', -m*.10, ty, -.27)
        k.mark('cake_m', -m*.42, ty, .16, 30)
        demo(k, 'd_cup_tea', m*.34, ty, -.24, 30)
        demo(k, 'd_cup_tea', -m*.10, ty, -.27, 200)
        demo(k, 'd_cake', -m*.42, ty, .16, 30)
    z = tz-td/2-.20                                         # hers looks at the door, her back to the light
    q.put('d_chairkit', -.28, 0, z, 4)
    q.put('d_pad', -.28, .452, z, 4)
    k.seat('serve', m*-.28, z+.03, 0, 'ActSitRead', .045, 1, (m*-.28, z-.42), cup=(m*-.08, ty, tz-.27))
    k.drum(m*-.28, z, .20, 0, .45)
    z = tz+td/2+.22
    q.put('d_chairkit', .22, 0, z, 180+16)                  # for whoever comes
    k.seat('table', m*.22, z-.03, 180, 'ActSitTalk', .015, 1, (m*.22, z+.44))
    k.drum(m*.22, z, .20, 0, .45)
    k.seat('serve', m*-.52, zb+.86, 180, 'ActWork')
    k.put('d_shade', tx, h, tz)
    k.lamp(tx, h-.90, tz, times(WARM, 1.55), .08, (0, -1, 0), -.75, .35)
    # the pulley: four laths under the ceiling, and Monday on them
    px, z0, z1 = m*-1.12, zk-1.75, zb+.95
    iron = ('gloss', rgb(34, 34, 36))
    zz0, zz1 = min(z0, z1), max(z0, z1)
    ya = h-.34
    for z in (zz0+.16, zz1-.16):
        k.bars([(px-.21, ya, z)], [(px+.21, ya, z)], .016, iron, .022, caps=True)
        k.tube([(px-.18, ya+.01, z), (px, ya+.13, z), (px+.18, ya+.01, z)], .005, iron, 5)
        k.tube([(px, ya+.13, z), (px, h-.03, z)], .0028, ('cloth', rgb(222, 214, 190)), 5)
        k.box(px-.03, h-.05, z-.03, px+.03, h, z+.03, iron)
    rails = [px-.18, px-.06, px+.06, px+.18]
    k.boxes([(x-.012, ya+.004, zz0, x+.012, ya+.028, zz1) for x in rails], ('oak', rgb(232, 196, 150)))
    k.tube([(px, h-.04, zz1-.16), (m*-W+m*.05, h-.10, zz1), (m*-W+m*.035, 1.45, zz1)], .0028, ('cloth', rgb(222, 214, 190)), 5)
    span = zz1-zz0
    for i, t, wide, long, c in ((0, .30, .52, .50, (236, 236, 230)), (0, .74, .40, .42, (222, 170, 170)), (1, .22, .30, .56, (150, 168, 196)), (2, .58, .56, .44, (238, 232, 210)), (3, .30, .44, .38, (190, 206, 178)), (3, .72, .18, .52, (190, 150, 120)), (3, .86, .18, .50, (190, 150, 120))):
        zc = zz0+span*t
        g = np.array([[(rails[i]+(.013 if v < .5 else -.013)*(1+.3*math.sin(u*40))+.010*math.sin(u*26)*abs(v-.5)*2, ya+.030-abs(v-.5)*2*long*(1 if v < .5 else .82), zc+u*wide) for v in (0, .2, .4, .47, .53, .6, .8, 1.)] for u in np.linspace(-.5, .5, 9)])
        k.sheet(g, ('cloth', rgb(*c)), two=True)


PLACES = {'library': dict(build=library, fronts=('grand_door', 'house_ground_arch', 'arcade', 'lobby_door'), kinds=('office', 'hall'), zones=('city', 'borough', 'old', 'georgian'), size=(11.8, 14., 4.95), least=3.2,
                          near=lambda town: (275.3, 314.7), kind='library', hours=[()]+[(9.5, 19)]*5+[(9.5, 17)], spare=('d_drawer', 'd_hand_h', 'd_hand_m')),
          'sjomannskirke': dict(build=sjomannskirke, zones=('wharf', 'port', 'borough'), size=(7.2, 12., 3.93), least=3.3, near=lambda town: (336.2, 185.5), kind='church', hours=[(10, 21)]*7,
                                spare=('d_candle', 'd_lick', 'd_hand_h', 'd_hand_m', *(f'd_glow{i}' for i in range(17)))),
          'kitchen': dict(build=kitchen, fronts=('house_door',), zones=('terrace',), size=(4.6, 8.9, 2.7), near=lambda town: (130.7, 437.5), kind='home', hours=[(8, 21)]*7,
                          spare=('d_flame', 'd_teapot_cosy', 'd_cup_tea', 'd_cup_dry', 'd_cake', 'd_budgie_a', 'd_budgie_b', 'd_budgie_c', 'd_hand_h', 'd_hand_m'))}
