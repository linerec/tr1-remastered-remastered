"""The Crossed Keys, a dockers' barn of a pub; Nell's Cafe; the Golden Fry."""
import math
from random import Random

import numpy as np

import paint_a  # noqa: F401
import paint_pubs  # noqa: F401
import things_a  # noqa: F401
from kit import rect, rgb
from places_pubs import DRINKS
from room_kit import ALWAYS, FRONT, LIT, ROOM, SHINY, WALL
from room_parts import bench, door_frame, door_leaf, frame, front_wall, glazed, hole, mouldings, plain_door, shelf, steps_out, table_iron
from things_card import hang_shut

BRASS = 'gilt'
WARM = (1.0, .77, .55)
MAHOGANY = ('oak', rgb(112, 50, 32), SHINY)
MAHOGANY2 = ('oak', rgb(84, 36, 24), SHINY)
BROWN = ('gloss', rgb(74, 40, 26), SHINY)
CREAM_ = ('gloss', rgb(222, 206, 166))
VINYL = ('gloss', rgb(112, 28, 26))
BLACK = ('gloss', rgb(20, 20, 22))


def warm(v):
    return tuple(q*v for q in WARM)


def shine(k, name, x0, y0, x1, y1, z, ao, tint=None, flags=LIT):
    """A picture that glows, by the lamps or always: ao is its strength / 8."""
    q = [(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)]
    return k._put(q, np.tile((0, 0, 1.), (4, 1)), ('@'+name, tint, flags), ao, [(0, 1), (1, 1), (1, 0), (0, 0)], [(0, 1, 2), (0, 2, 3)])


def walling(k, long, bands, holes=(), reveal=None, deep=.12):
    """A wall in its own frame in level bands [(up to, material, or (paper, metres, tint, shiny))], openings left out of them."""
    y0 = 0.
    for y1, m in bands:
        xs = sorted({-long/2, long/2, *(max(-long/2, min(long/2, v)) for q in holes for v in (q.lo[0], q.hi[0]))})
        for a, b in zip(xs[:-1], xs[1:]):
            if b-a < .002:
                continue
            free = [(y0, y1)]
            for q in holes:
                if q.lo[0] < (a+b)/2 < q.hi[0]:
                    free = [s for u, v in free for s in ((u, min(v, q.lo[1])), (max(u, q.hi[1]), v)) if s[1]-s[0] > .002]
            for u, v in free:
                if isinstance(m, tuple) and not isinstance(m[1], int):
                    with k.papered(*m):
                        k.rect(a, u, b, v, 0, None)
                else:
                    k.rect(a, u, b, v, 0, m)
        y0 = y1
    for q in holes:
        x0, x1, a, b = q.lo[0], q.hi[0], q.lo[1], q.hi[1]
        k.quads([[(x0, a, -deep), (x0, a, 0), (x0, b, 0), (x0, b, -deep)][::-1], [(x1, a, 0), (x1, a, -deep), (x1, b, -deep), (x1, b, 0)][::-1],
                 [(x0, b, -deep), (x1, b, -deep), (x1, b, 0), (x0, b, 0)]], reveal)


def flip(holes):
    """Openings of the front as its frame seen from inside has them."""
    return [hole(-q.hi[0], q.lo[1], -q.lo[0], q.hi[1]) for q in holes]


def mend_ways(k, body=.21, cell=.1):
    """Whoever wants to sit behind a table comes from where one can walk to from the door (the grid of rooms.nav)."""
    import dataclasses

    import shapely
    from shapely.geometry import Polygon
    from shapely.geometry import box as area
    from shapely.ops import unary_union
    s = k.site
    x0, z0 = -s.w/2, -WALL-s.d
    solid = [Polygon(c).buffer(0) for c, a, b, _ in k.solids if a < 1.6 and b > .12]
    block = unary_union(solid+[area(-90, -90, 90, 90).difference(area(x0, z0, -x0, .5))]).buffer(body+.02)
    nx, nz = int(s.w/cell), int((s.d+WALL)/cell)
    gx, gz = np.meshgrid(x0+(np.arange(nx)+.5)*cell, z0+(np.arange(nz)+.5)*cell, indexing='ij')
    free = ~shapely.contains_xy(block, gx, gz)
    todo, seen = [(int((k.marks['door'][0]-x0)/cell), int((-.9-z0)/cell))], np.zeros((nx, nz), bool)
    while todo:
        i, j = todo.pop()
        if 0 <= i < nx and 0 <= j < nz and free[i, j] and not seen[i, j]:
            seen[i, j] = True
            todo += [(i+1, j), (i-1, j), (i, j+1), (i, j-1)]
    xs, zs = gx[seen], gz[seen]
    for i, q in enumerate(k.seats):
        w = q.way or q.p
        far = np.hypot(xs-w[0], zs-w[2])
        if len(far) and far.min() > cell:
            far = np.hypot(xs-q.p[0], zs-q.p[2])+.3*np.hypot(xs-w[0], zs-w[2])
            j = int(far.argmin())
            k.seats[i] = dataclasses.replace(q, way=(float(xs[j]), q.p[1], float(zs[j])))


def blob(shape, k, y, name, size, seed=1):
    """A piece of floor with ragged edges."""
    r = np.random.default_rng(seed)
    for g in getattr(shape, 'geoms', [shape]):
        p = np.asarray(g.segmentize(.22).exterior.coords)[:-1]
        p = p+r.normal(0, .028, p.shape)
        with k.papered(name, size):
            k.slab(p, y, None)


# ==================================================================================================== the Crossed Keys
def crossed_keys(k):
    """High, brown and red: a bar like a ship along one side, pool under its lamp, a stage for Fridays, 1989 on the wall."""
    from shapely.geometry import LineString
    from shapely.geometry import box as area
    s = k.site
    r = Random(11)
    w, d, h = s.w, s.d, min(s.h, 3.86)
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    c = WALL+d/2
    q = 1 if s.door <= 0 else -1                            # the bar is on the side away from the door
    bar, far = ('right', 'left') if q > 0 else ('left', 'right')
    along = {'right': lambda z: z+c, 'left': lambda z: -(z+c)}

    def X(u):
        return q*u

    def B(u0, y0, z0, u1, y1, z1, m, skip='', bevel=0.):
        a, b = sorted((q*u0, q*u1))
        k.box(a, y0, z0, b, y1, z1, m, skip, bevel)

    # ---- the front: ox-blood tiles, frosted glass, gilt letters
    dx = float(np.clip(s.door, x0+.85, x1-.85))
    door = hole(dx-.60, 0, dx+.60, 2.22)
    fan = hole(dx-.60, 2.30, dx+.60, 3.02)
    wins = []
    for a, b in ((x0+.25, dx-.60-.38), (dx+.60+.38, x1-.25)):
        if b-a > .8:
            n = max(1, round((b-a)/2.9))
            wide = (b-a+.44)/n-.44
            wins += [hole(a+i*(wide+.44), .98, a+i*(wide+.44)+wide, 3.02) for i in range(n)]
    holes = [door, fan]+wins
    ox = ('oxblood', .60, 0xFFFFFFFF, True)
    with k.papered(*ox):
        front_wall(k, holes, None)
    board = ('gloss', rgb(74, 18, 20), SHINY)
    top = s.head
    with k.of(group=FRONT):
        cream, plinth = ('faience', rgb(238, 226, 196), SHINY), ('gloss', rgb(22, 20, 22), SHINY)
        fy0, fy1 = 3.24, min(3.92, top-.12)
        k.box(s.left, fy0, 0, s.right, fy1, .07, board, 'b', bevel=.014)                                       # the name, over the whole house
        tall = fy1-fy0-.04
        wide = min(tall*1024/104, s.right-s.left-5.6)
        tall = wide*104/1024
        mid = (s.left+s.right)/2
        k.picture('fascia_keys', mid-wide/2, (fy0+fy1-tall)/2, mid+wide/2, (fy0+fy1+tall)/2, .072)
        for m_ in (-1, 1):
            u = mid+m_*(wide/2+1.35)
            k.picture('fascia_tarn', u-1.05, (fy0+fy1)/2-.1575, u+1.05, (fy0+fy1)/2+.1575, .072)
        for a, b, z in ((fy1, fy1+.07, .16), (fy1+.07, top, .24), (fy0-.07, fy0, .12)):
            k.box(s.left, a, 0, s.right, b, z, cream, 'b', bevel=.02)
        posts = sorted({s.left+.17, s.right-.17, x0-.12, x1+.12, dx-.80, dx+.80, *(v.hi[0]+.22 for v in wins if v.hi[0]+.5 < x1 and abs(v.hi[0]+.22-dx) > .9)})
        for x in posts:
            with k.papered(*ox):
                k.box(x-.14, .30, 0, x+.14, 2.92, .06, None, 'bud')
            k.box(x-.18, s.foot, 0, x+.18, .30, .09, plinth, 'bd', bevel=.012)
            k.box(x-.17, 2.92, 0, x+.17, 3.02, .09, cream, 'b', bevel=.012)
            k.box(x-.20, 3.02, 0, x+.20, fy0-.07, .13, cream, 'b', bevel=.03)
        edges = sorted([(v.lo[0], v.hi[0]) for v in wins])
        for a, b in [(s.left, x0-.12)]+edges+[(x1+.12, s.right)]:
            k.box(a, s.foot, 0, b, .16, .05, plinth, 'b', bevel=.01)
        for v in wins:
            with k.papered('bottle_tile', .60, 0xFFFFFFFF, True):
                k.rect(v.lo[0], .16, v.hi[0], .90, .012, None)
            k.box(v.lo[0]-.03, .90, 0, v.hi[0]+.03, .98, .10, cream, 'b', bevel=.015)
        # beyond the room: a door that has not opened since the war, a poster, the hours
        c0, c1 = (s.left+x0-.05)/2, (s.right+x1+.05)/2
        for m_, wide_ in ((c0, x0-s.left), (c1, s.right-x1)):
            if wide_ > 1.9:
                half = min(.62, wide_/2-.42)
                k.box(m_-half-.07, s.foot, 0, m_+half+.07, 2.40, .03, board, 'b')
                for sgn in (-1, 1):
                    a, b = sorted((m_+sgn*.012, m_+sgn*half))
                    k.box(a, .04, .03, b, 2.30, .055, board, 'b', bevel=.006)
                    for y0, y1 in ((.22, 1.0), (1.12, 2.16)):
                        k.box(a+.09, y0, .055, b-.09, y1, .066, board, 'b', bevel=.01)
        if s.left < x0-1.5:
            frame(k, 'poster_friday', c0, 1.62, .52, .74, board, z=.062)
        if s.right > x1+1.5:
            frame(k, 'hours', c1, 1.62, .46, .575, board, z=.062)
        for x in (dx-.80, dx+.80):                          # two lanterns
            k.tube([(x, 2.46, .06), (x, 2.40, .26), (x, 2.50, .34)], .012, BLACK, 7)
            k.lathe([(.055, 2.52), (.085, 2.80)], 6, ('stucco', rgb(255, 214, 150), LIT), (x, 0, .34), ao=.16, cap=False)
            for i in range(6):
                a = math.tau*i/6
                k.tube([(x+.056*math.cos(a), 2.52, .34-.056*math.sin(a)), (x+.086*math.cos(a), 2.80, .34-.086*math.sin(a))], .005, BLACK, 4, cap=False)
            k.lathe([(.10, 2.80), (.095, 2.82), (.04, 2.89), (.02, 2.93), (.024, 2.95), (0, 2.97)], 6, BLACK, (x, 0, .34), cap=False)
            k.lathe([(0, 2.50), (.05, 2.505), (.058, 2.52)], 6, BLACK, (x, 0, .34), cap=False)
            k.lamp(x, 2.66, .46, warm(1.0), .06)
        for x in np.linspace(mid-wide*.5-1.3, mid+wide*.5+1.3, 6):                                                    # and lamps on the name
            k.tube([(x, fy1+.03, .16), (x, fy1+.10, .42), (x, fy1+.05, .60)], .011, BLACK, 6)
            k.lathe([(.07, -.04), (.055, .02), (.02, .05)], 12, BLACK, (x, fy1+.03, .60), cap=False)
            k.lathe([(0, -.03), (.05, -.034)], 12, ('stucco', rgb(255, 220, 160), LIT), (x, fy1+.03, .60), ao=.5, cap=False)
            k.lamp(x, fy1-.03, .60, warm(.8), .05, (0, -.80, -.60), -.05, .7)
        with k.at(s.left+.17, 0, 0, turn=90):               # the board over the street
            k.tube([(-.05, 3.16, 0), (-.98, 3.16, 0)], .02, BLACK, 8)
            k.tube([(-.05, 2.80, 0), (-.34, 2.92, 0), (-.60, 3.14, 0)], .012, BLACK, 7)
            k.plate(hole(-.92, 2.16, -.24, 3.10), [hole(-.88, 2.20, -.28, 3.06)], -.03, .03, board, edge=True, back=True)
            for turn in (0, 180):
                with k.at(-.58, 0, 0, turn=turn):
                    k.picture('hang_keys', -.31, 2.21, .31, 3.05, .02)
    door_frame(k, door, board, step='sandstone')
    steps_out(k, door)
    glazed(k, fan, board, cols=3, z=-.12, bar=.04, clear=.75)
    marks = 0
    for v in wins:
        cols = max(1, round(v.w/.96))
        glazed(k, v, board, cols=cols, z=-.14, bar=.05, rim=.06, transoms=(2.02,), board=MAHOGANY, clear=.62)
        a, b = v.lo[0]+.06, v.hi[0]-.06
        for i in range(cols):                               # ground glass up to the eyes, a clear pane over it
            p0, p1 = a+(b-a)*i/cols+(.025 if i else 0), a+(b-a)*(i+1)/cols-(.025 if i < cols-1 else 0)
            with k.of(group=FRONT):
                shine(k, 'etched_big', p0, 1.04, p1, 1.995, -.136, .035, rgb(255, 226, 180))
            with k.at(0, 0, -.144, turn=180):
                k.picture('etched_big', -p1, 1.04, -p0, 1.995, 0)
                k.mark(f'fa{marks}', -p1, 1.04, .003)
                k.mark(f'fb{marks}', -p0, 1.995, .003)
                marks += 1
    door_leaf(k, door, board, glass=(1.14, 1.98), left=s.door > 0, panels=2)
    k.use('door', dx, 1.0, -.4)

    # ---- the shell
    with k.papered('tin_ceiling', 1.24):
        k.floor(x0, zb, x1, zf, h, None, up=False)
    dado, rail_, pic = 1.22, 1.30, 2.86
    bands = [(dado, ('lincrusta', .82, 0xFFFFFFFF, True)), (pic, ('flock_keys', .80)), (h, ('plaster', 1.7, rgb(206, 172, 120)))]
    for side, long in (('left', d), ('right', d), ('back', w)):
        with k.against(side):
            walling(k, long, bands)
    with k.against('front'):
        walling(k, w, bands, flip(holes), BROWN, .20)
    doors = {'back': [X(.55), X(1.62)], bar: [along[bar](zb+1.0)], far: [], 'front': []}
    for side, long in (('left', d), ('right', d), ('back', w), ('front', w)):
        with k.against(side):
            cuts = sorted([(v-.50, v+.50) for v in doors[side]]+([(u.lo[0]-.04, u.hi[0]+.04) for u in flip([door])] if side == 'front' else []))
            over = sorted(cuts+[(u.lo[0]-.02, u.hi[0]+.02) for u in flip(wins)]) if side == 'front' else cuts
            for y0, y1, z, m, gaps in ((0, .19, .024, BROWN, cuts), (dado-.02, rail_, .045, BROWN, over+([(along[bar](zb+2.20)-.54, along[bar](zb+2.20)+.54)] if side == bar else [])), (pic-.02, pic+.05, .035, BROWN, [(u.lo[0]-.03, u.hi[0]+.03) for u in flip(wins+[fan])] if side == 'front' else [])):
                x = -long/2
                for a, b in sorted(gaps)+[(long/2, long/2)]:
                    if a-x > .02:
                        k.box(x, y0, 0, a, y1, z, m, 'b', bevel=.012)
                    x = max(x, b)
    mouldings(k, w, d, h, ('gloss', rgb(150, 112, 70)), .16)
    # beams on two iron columns
    cols_z = [zf-4.85, zf-10.0] if d > 12 else [zf-d*.36, zf-d*.72]
    cu = -.35
    for z in cols_z:
        k.box(x0, h-.36, z-.14, x1, h, z+.14, ('gloss', rgb(150, 112, 70)), 'ulr', bevel=.03)
        iron = ('gloss', rgb(40, 58, 46), SHINY)
        k.lathe([(.16, 0), (.16, .22), (.12, .28), (.13, .32), (.095, .40), (.085, .80), (.075, h-.86), (.10, h-.82), (.085, h-.78), (.09, h-.70), (.17, h-.52), (.20, h-.48)], 16, iron, (X(cu), 0, z), cap=False)
        k.box(X(cu)-.20, h-.48, z-.20, X(cu)+.20, h-.36, z+.20, iron, 'u', bevel=.015)
        for i in range(8):                                  # leaves of the capital
            a = math.tau*i/8
            with k.at(X(cu)+.10*math.sin(a), h-.72, z+.10*math.cos(a), turn=math.degrees(a)):
                k.quads([[(-.04, 0, 0), (.04, 0, 0), (.05, .13, .045), (-.05, .13, .045)], [(-.05, .13, .045), (.05, .13, .045), (.0, .20, .11), (.0, .20, .11)]], iron, two=True)
        k.lathe([(.10, 1.055), (.30, 1.06), (.31, 1.07), (.31, 1.09), (.30, 1.10), (.09, 1.10)], 24, MAHOGANY, (X(cu), 0, z), cap=False)                 # a shelf round it for whoever stands
        k.lathe([(.312, 1.068), (.316, 1.075), (.316, 1.088), (.312, 1.094)], 24, BRASS, (X(cu), 0, z), cap=False)
        k.drum(X(cu), z, .17, 0, h)
        k.drum(X(cu), z, .30, 1.0, 1.1)

    # ---- the bar: from the wall round two corners and back
    R = .95
    L = min(6.5, d-7.3)
    bz0 = zf-3.95
    bz1 = bz0-L
    bu = w/2-2.45
    path = [(w/2, bz0)]+[(bu+R-R*math.sin(a), bz0-R+R*math.cos(a)) for a in np.linspace(0, math.pi/2, 8)]
    path += [(bu+R-R*math.cos(a), bz1+R-R*math.sin(a)) for a in np.linspace(0, math.pi/2, 8)]+[(w/2-1.30, bz1)]
    pts = np.array([(X(u), z) for u, z in path])

    def offset(o, of=pts):
        """The way moved out by o."""
        e = np.gradient(of, axis=0)
        e /= np.linalg.norm(e, axis=1, keepdims=True)
        n = np.stack([e[:, 1], -e[:, 0]], 1)*q
        n[0], n[-1] = (0, 1), (0, -1)
        return of+n*o
    flat = [(-.05, .0), (-.05, .12)]
    body = [(-.05, .12), (.016, .12), (.016, .22), (0, .25), (0, .90), (.02, .94), (.05, .99), (.05, 1.03)]
    slab = [(.05, 1.03), (.082, 1.034), (.095, 1.045), (.095, 1.07), (.082, 1.083), (-.55, 1.083), (-.55, 1.03)]
    for prof, m in ((flat, BLACK), (body, MAHOGANY), (slab, ('oak', rgb(140, 70, 42), SHINY)), ([(-.50, 1.03), (-.50, 0)], ('oak', rgb(96, 70, 52)))):
        k.sweep(pts, prof, m, closed=False, side=-q)
    ends = [(np.array([X(bu+R), bz0]), np.array([X(w/2), bz0]), 0), (np.array([X(bu), bz1+R]), np.array([X(bu), bz0-R]), -90*q), (np.array([X(bu+R), bz1]), np.array([X(w/2-1.30), bz1]), 180)]
    for a, b, turn in ends:                                 # panels and pilasters along the straights
        long = float(np.linalg.norm(b-a))
        n = max(1, round(long/.74))
        m_ = (a+b)/2
        with k.at(m_[0], 0, m_[1], turn=turn):
            for i in range(n+1):
                x = -long/2+long*i/n
                if abs(x) < long/2-.02 or n > 2:
                    k.box(x-.05, .25, 0, x+.05, .90, .032, MAHOGANY2, 'b', bevel=.008)
                    k.box(x-.06, .86, 0, x+.06, .95, .055, MAHOGANY2, 'b', bevel=.012)
                    k.box(x-.06, .12, 0, x+.06, .25, .045, MAHOGANY2, 'b', bevel=.008)
            for i in range(n):
                a_, b_ = -long/2+long*i/n+.09, -long/2+long*(i+1)/n-.09
                k.plate(hole(a_, .31, b_, .85), [hole(a_+.05, .36, b_-.05, .80)], 0, .018, MAHOGANY, edge=True)
                k.box(a_+.075, .385, 0, b_-.075, .775, .016, MAHOGANY2, 'b', bevel=.012)
    for i in (4, 11):                                       # and one where it turns
        t = np.degrees(math.atan2(*(offset(1.)[i]-pts[i])))
        with k.at(pts[i][0], 0, pts[i][1], turn=t):
            k.box(-.06, .12, -.02, .06, .95, .04, MAHOGANY2, 'b', bevel=.012)
    foot = offset(.15)
    k.tube([(x, .17, z) for x, z in foot[1:-1]], .020, BRASS, 9)
    for i in (1, 4, 8, 9, 12, 14):
        i = min(i, len(foot)-2)
        k.tube([(foot[i][0], .17, foot[i][1]), (offset(.0)[i][0], .10, offset(.0)[i][1])], .012, BRASS, 6, cap=False)
    for z in np.linspace(bz1+R+.7, bz0-R-.7, 4):
        k.tube([(X(bu-.15), .17, z), (X(bu), .10, z)], .012, BRASS, 6, cap=False)
    inner = offset(-.50)
    k.solid(X(w/2), bz0+.09, X(bu+R*.6), bz0-.55, 0, 1.08)
    k.solid(X(bu-.09), bz0-R*.55, X(bu+.52), bz1+R*.55, 0, 1.08)
    k.solid(X(w/2-1.30), bz1-.09, X(bu+R*.6), bz1+.52, 0, 1.08)
    for zz in (bz0-R*.50, bz1+R*.50):
        k.drum(X(bu+R*.50), zz, R*.52, 0, 1.08)
    ty = 1.083
    # the flap, up since 1974
    fz = bz1
    B(w/2-1.30, .0, fz-.02, w/2-1.26, 1.03, fz+.50, MAHOGANY2, 'd')
    B(w/2-1.29, 1.085, fz, w/2-1.245, 1.80, fz+.50, ('oak', rgb(140, 70, 42), SHINY), '', .01)
    # overhead: a shelf for glasses on brass posts, its front in gilt letters
    gy0, gy1 = 2.36, 2.72
    over = offset(-.16)
    k.sweep(over, [(-.38, gy0+.03), (-.02, gy0+.03), (-.02, gy0), (.02, gy0), (.02, gy0+.04), (.0, gy0+.05), (.0, gy1-.08), (.03, gy1-.05), (.06, gy1-.01), (.06, gy1), (-.38, gy1), (-.38, gy0+.03)],
            MAHOGANY, closed=False, side=-q)
    rods = [offset(-.35)[i] for i in (1, 5)]+[(X(bu+.35), bz0-R-(L-2*R)*t) for t in (.33, .67)]+[offset(-.35)[i] for i in (11, 15)]
    for x, z in rods:
        k.lathe([(.034, ty), (.034, ty+.02), (.018, ty+.05), (.015, ty+.30), (.021, ty+.33), (.014, ty+.36), (.014, gy0-.06), (.026, gy0-.02), (.026, gy0+.03)], 10, BRASS, (x, 0, z), cap=False)
        k.tube([(x, gy1, z), (x, h-.02, z)], .011, BRASS, 7, cap=False)
    zm = (bz0+bz1)/2
    with k.at(X(bu+.16), 0, zm, turn=-90*q):
        half = min(L/2-R, 1.78)
        k.picture('gantry_keys', -half, gy0+.058, half, gy0+.058+half*2*60/768*.92, .003)
    for i, t in enumerate(np.linspace(.06, .94, 5)):       # strips under it
        z = bz0-R-(L-2*R)*t
        a_, b_ = sorted((X(bu+.24), X(bu+.30)))
        k.box(a_, gy0+.004, z-.28, b_, gy0+.03, z+.28, ('stucco', rgb(255, 226, 176), LIT), 'u', ao=.17)
        k.lamp(X(bu+.27), gy0-.05, z, warm(.42), .05, (0, -1, 0), -.1, .75)
    k.lamp(X(bu+R), gy0-.05, bz0-.30, warm(.42), .05, (0, -1, 0), -.1, .75)
    for i in range(46):                                     # glasses on it, upside down and otherwise
        t = i/45
        if r.random() < .8:
            k.put('pint_empty', X(bu+.36+.10*(i % 2)), gy1, bz0-R-(L-2*R)*t+r.uniform(-.01, .01))
    # ground glass on the end nearest the street, for those who would rather not be seen
    with k.at(X((bu+R+w/2)/2), ty, bz0-.10):
        long = w/2-bu-R-.10
        n = 4
        for i in range(n+1):
            k.lathe([(.02, 0), (.02, .015), (.010, .03), (.010, .60), (.018, .62), (0, .64)], 8, BRASS, (-long/2+long*i/n, 0, 0), cap=False)
        for i in range(n):
            a, b = -long/2+long*i/n+.03, -long/2+long*(i+1)/n-.03
            with k.at((a+b)/2, .16, 0, turn=(8, -5, 0, 24)[i]):
                e = (b-a)/2
                k.plate(hole(-e, 0, e, .44), [hole(-e+.025, .025, e-.025, .415)], -.012, .012, MAHOGANY, edge=True, back=True)
                k.picture('etched_small', -e+.025, .025, e-.025, .415, .002)
                with k.at(0, 0, 0, turn=180):
                    k.picture('etched_small', -e+.025, .025, e-.025, .415, .002)
    # what stands on it
    edge = X(bu)
    for i, n in enumerate(('bitter', 'best', 'porter')):
        z = zm+.55-i*.28
        k.put('handpump', X(bu+.28), ty, z, -90*q)
        k.put(f'badge_{n}', X(bu+.28), ty, z, -90*q)
    for z in (zm-.62, zm-.92, zm+1.12):
        k.put('fount', X(bu+.26), ty, z, -90*q)
    B(bu+.06, ty, zm-.35, bu+.24, ty+.012, zm+.85, 'steel', 'd')
    for z, t in ((zm+.95, 2), (zm-1.45, -3)):
        with k.at(X(bu+.12), 0, z, turn=-90*q+t):
            k.lying('towel', -.25, -.12, .25, .12, ty+.003)
    k.put('ice', X(bu+.30), ty, zm-1.25)
    k.put('whisky_giant', X(bu+R+.35), ty, bz1+.30)
    k.put('charity', X(bu+.30), ty, zm+1.75, -90*q)
    k.put('cloth_bar', X(bu+.40), ty, zm+1.45, 40, tint=rgb(120, 146, 168))
    for i in range(6):
        k.put(r.choice(('mat0', 'mat1')), X(bu+.02), ty, bz0-R-.35-i*(L-2*R-.7)/5+.12, r.random()*90)
    for z, t in ((zm+1.9, rgb(120, 26, 24)), (zm-.1, rgb(196, 190, 176)), (zm-1.9, rgb(120, 26, 24))):
        k.put('ashtray', X(bu+.0), ty, z, tint=t)
    k.put('eggs', X(bu+.32), ty, zm-1.72)
    k.put('bell_bar', X(bu+.16-.02), gy0-.34, bz0-R-.12, -90*q)
    for i in range(5):                                      # seats along it
        z = bz0-R-.15-i*(L-2*R-.3)/4
        k.put('stool_high', X(bu-.42), 0, z, r.random()*90, tint=rgb(120, 28, 26) if i != 2 else rgb(60, 70, 60))
        k.drum(X(bu-.42), z, .19, 0, .75)
        k.seat('bar', X(bu-.42), z, 90*q, 'ActSit', .34, way=(X(bu-.82), z), cup=(X(bu+.03), ty+.002, z+.06))
    k.seat('bar', X(bu+R+.25), bz0+.42, 180, 'ActLean', way=(X(bu+R+.25), bz0+.7), cup=(X(bu+R+.35), ty+.002, bz0-.02))
    for t, a_ in ((.25, 'ActStand'), (.7, 'ActStand')):
        k.seat('serve', X(bu+.98), bz0-R-(L-2*R)*t, -90*q, a_)
    k.use('keysbar', X(bu-.1), 1.1, zm+.25, 11.9)
    k.mark('keeper_oldman', 0, 0, 0)

    # ---- behind it
    with k.against(bar):
        with k.at(along[bar](zm), 0, 0):
            keys_back(k, L-.5, h, r)
    # ---- a rubber mat for those who serve, lino round the bar for those who drink
    with k.papered('carpet_keys', 1.16):
        k.floor(x0, zb, x1, zf, 0, None)
    ring = LineString([(X(w/2-.2), bz0+.62)]+[(x, z) for x, z in offset(.62)[1:-1]]+[(X(w/2-1.1), bz1-.62)])
    room = area(x0+.02, zb+.02, x1-.02, zf-.02)
    pool = (X(-2.85), zf-7.55 if d > 12 else zf-d*.55)
    walks = [LineString([(dx, zf), (dx+q*.6, zf-1.6), (X(-.9), zf-3.0), (X(bu-.7), bz0-1.4)]), LineString([(X(bu-.7), bz1+1.2), (X(1.4), zb+1.2), (X(1.1), zb+.1)]),
             LineString([(X(-1.25), zf-3.2), (X(-1.25), zb+3.0)])]
    from shapely.ops import unary_union
    most = unary_union([v.buffer(.92 if i < 2 else .64) for i, v in enumerate(walks)]+[line_of(ring, .66)]).intersection(room)
    for gz in np.arange(0, d, 3.4):                         # in pieces, so that their light is fine
        blob(most.intersection(area(x0, zf-gz-3.4, x1, zf-gz)), k, .001, 'carpet_half', 1.16, 5)            # a millimetre a layer: the game knows no smaller step
    for i, line in enumerate(walks):
        blob(line.buffer(.78 if i < 2 else .50).intersection(room), k, .002, 'carpet_trod', 1.16, i)
    blob(line_of(ring, .52).intersection(room), k, .003, 'carpet_trod', 1.16, 7)
    blob(LineString([(X(bu-.30), bz0-R*.8), (X(bu-.30), bz1+R*.8)]).buffer(.34), k, .004, 'carpet_bare', 1.16, 8)
    blob(LineString([(dx, zf), (dx+q*.1, zf-.95)]).buffer(.44).intersection(room), k, .004, 'carpet_bare', 1.16, 9)
    B(w/2-1.85, .0, bz1+.1, w/2-.44, .006, bz0-.60, ('rubber', rgb(120, 120, 120)), 'd')
    B(bu+.51, .0, bz1+.1, w/2-.44, .003, bz0-.55, 'lino', 'd')

    # ---- pool
    pool_table(k, pool[0], pool[1])
    k.use('pool', pool[0], 1.0, pool[1], 1.9)
    pz = pool[1]
    with k.against(far):
        a = along[far](pz)
        with k.at(a+.9, 0, 0):                              # cues
            k.box(-.30, .95, 0, .30, 1.05, .05, MAHOGANY2, 'b', bevel=.008)
            k.box(-.30, 1.72, 0, .30, 1.80, .05, MAHOGANY2, 'b', bevel=.008)
            k.box(-.30, .30, 0, .30, .36, .09, MAHOGANY2, 'b', bevel=.008)
            for i, x in enumerate((-.21, -.07, .21)):
                with k.at(x, 1.83, .035, tilt=91.2):
                    k.put('cue', 0, 0, 0, 0)
        frame(k, 'pool_rules', a+.15, 1.66, .34, .44, MAHOGANY2)
        k.put('tulip', a-.9, 1.98, .0)
        k.lamp(a-.9, 2.10, .22, warm(.55), .07)
    ring_ = [(X(-2.85+1.55), pz+.9, -90*q), (X(-2.85-1.45), pz-.6, 90*q)]
    for x, z, t in ring_:
        k.seat('stand', x, z, t, 'ActWait')
    k.seat('stand', X(cu-.55), cols_z[0]-.1, 90*q, 'ActTalk', cup=(X(cu-.22), 1.102, cols_z[0]-.08))
    k.seat('stand', X(cu+.50), cols_z[0]+.22, -100*q, 'ActListen', cup=(X(cu+.20), 1.102, cols_z[0]+.10))
    k.seat('stand', X(cu-.50), cols_z[1]+.18, 105*q, 'ActTalk', cup=(X(cu-.20), 1.102, cols_z[1]+.10))
    k.put('ashtray', X(cu), 1.10, cols_z[0]+.21, tint=rgb(120, 26, 24))
    k.put('mat1', X(cu+.16), 1.10, cols_z[1]-.12, 20)

    # ---- the stage
    sw, sd = min(4.1, w*.38), 1.95
    s0 = -w/2+.30
    sm = X(s0+sw/2)
    stage(k, sm, zb, sw, sd, h, r)
    tz = zb+sd+1.25
    for i, u in enumerate((s0+.75, s0+sw-.45)):             # tables before it
        hh = table_iron(k, X(u), tz-(i % 2)*.15, .68, round_=True, top=('gloss', rgb(150, 84, 50), SHINY))
        zz = tz-(i % 2)*.15
        k.put('ashtray', X(u), hh, zz, tint=rgb(196, 190, 176))
        k.put(r.choice(('mat0', 'mat1')), X(u+.15), hh, zz+.12, 33)
        k.put(r.choice(('mat0', 'mat1')), X(u-.18), hh, zz-.06, 71)
        for a in (20, 110, 250, 335):
            sx, cz = math.sin(math.radians(a)), math.cos(math.radians(a))
            px, pp = X(u)+.66*sx, zz+.66*cz
            k.put('stool_drum', px, 0, pp, a, tint=rgb(120, 34, 28))
            k.drum(px, pp, .19, 0, .46)
            k.seat('table', px, pp, a+180, 'ActSit', .01, 4+i, (X(u)+1.10*sx, zz+1.10*cz), cup=(X(u)+.23*math.sin(math.radians(a+9)), hh+.002, zz+.23*math.cos(math.radians(a+9))))

    # ---- by the street: a corner for sitting out of the wind, behind a glass screen
    pad = VINYL
    u0 = .55 if w > 9 else 1.2
    with k.against('front'):
        a, b = sorted((-X(u0+.10), -X(w/2-.44)))
        b1, b2 = (a+b)/2-(b-a)*.25, (a+b)/2+(b-a)*.27
        bench(k, a, b, MAHOGANY2, pad, back=.94, table=lambda x: 0 if abs(x-b1) < abs(x-b2) else 1, gap=.68,
              cup=lambda x: ((b1 if abs(x-b1) < abs(x-b2) else b2)+max(-.34, min(.34, (x-(b1 if abs(x-b1) < abs(x-b2) else b2))*.6)), .722, .46+.24))
    with k.against(bar):
        a, b = sorted((along[bar](zf-.44), along[bar](zf-3.1)))
        bench(k, a, b, MAHOGANY2, pad, back=1.12, table=2, gap=.68, cup=lambda x: (along[bar](zf-2.32)+max(-.36, min(.36, (x-along[bar](zf-2.32))*.5)), .722, .42+.22))
    for i, x in enumerate((-b1, -b2)):
        hh = table_iron(k, x, zf-.46-.42, .78, d=.58, top=('gloss', rgb(150, 84, 50), SHINY))
        k.put('ashtray', x, hh, zf-.88, tint=rgb(120, 26, 24))
        k.put('mat0', x-.2, hh, zf-.80, 12)
        for o in (-.24, .26):
            k.put('stool_drum', x+o, 0, zf-1.52, 0, tint=rgb(120, 34, 28))
            k.drum(x+o, zf-1.52, .19, 0, .46)
            k.seat('table', x+o, zf-1.52, 0, 'ActSit', .01, i, (x+o*1.5, zf-1.95), cup=(x+o*.8, hh+.002, zf-1.03))
    k.put('crisps_open', -b1+.1, .722, zf-.86, 40, tint=rgb(210, 212, 214))
    tx, tz2 = X(w/2-.42-.44), zf-2.32
    hh = table_iron(k, tx, tz2, .60, d=.95)
    k.put('ashtray', tx, hh, tz2+.1, tint=rgb(196, 190, 176))
    k.put('paper', tx-X(.05), hh, tz2-.22, 80)
    for o in (-.27, .27):
        k.put('stool_drum', X(w/2-1.50), 0, tz2+o, 0, tint=rgb(120, 34, 28))
        k.drum(X(w/2-1.50), tz2+o, .19, 0, .46)
        k.seat('table', X(w/2-1.50), tz2+o, 90*q, 'ActSit', .01, 2, (X(w/2-1.95), tz2+o), cup=(X(w/2-1.06), hh+.002, tz2+o*.9))
    with k.at(X(u0), 0, zf-.80, turn=90*q):                 # the screen: its x runs in from the street
        for turn in (0, 180):
            with k.at(0, 0, 0, turn=turn):
                k.box(-.80, 0, 0, .80, 1.18, .03, MAHOGANY, 'bd', bevel=.006)
                for i in range(3):
                    a = -.80+1.6*i/3
                    k.box(a+.06, .16, .03, a+1.6/3-.06, 1.06, .042, MAHOGANY2, 'b', bevel=.012)
                    k.picture('etched_small', a+.05, 1.24, a+1.6/3-.05, 1.86, .004)
        k.plate(hole(-.80, 1.18, .80, 1.94), [hole(-.80+1.6*i/3+.05, 1.24, -.80+1.6*(i+1)/3-.05, 1.86) for i in range(3)], -.025, .025, MAHOGANY, edge=True, back=True)
        for x in (-.80, .80):
            k.lathe([(.05, 0), (.05, 1.96), (.03, 2.0), (.045, 2.05), (.03, 2.10), (0, 2.12)], 10, MAHOGANY2, (x, 0, 0), cap=False)
        k.solid(-.80, -.05, .80, .05, 0, 1.9)
    # ---- the long wall: a bench under the banner and the year 1989
    with k.against(far):
        z0, z1 = zf-1.35, min(zf-5.6, zf-1.3) if d > 12 else zf-d*.42
        a, b = sorted((along[far](z0), along[far](z1)))
        t0, t1 = a+(b-a)*.24, a+(b-a)*.76
        near = lambda x: t0 if abs(x-t0) < abs(x-t1) else t1        # noqa: E731
        bench(k, a, b, MAHOGANY2, pad, back=1.12, table=lambda x: 6 if near(x) == t0 else 7, gap=.70, cup=lambda x: (near(x)+max(-.34, min(.34, (x-near(x))*.55)), .722, .42+.24))
        for i, t in enumerate((t0, t1)):
            hh = table_iron(k, t, .42+.40, .92, d=.60)
            k.put('ashtray', t+.05, hh, .84, tint=rgb(120, 26, 24))
            k.put('mat1', t-.22, hh, .92, 50)
            k.put('mat0', t+.28, hh, .74, 15)
            if i == 0:
                k.put('pint_empty', t-.30, hh, .72)
            for o in (-.26, .26):
                k.put('stool_drum', t+o, 0, 1.46, 0, tint=rgb(120, 34, 28))
                k.drum(t+o, 1.46, .19, 0, .46)
                k.seat('table', t+o, 1.46, 180, 'ActSit', .01, 6+i, (t+o*1.4, 1.90), cup=(t+o*.8, hh+.002, .98))
        k.put('cap', t1+.55, .478, .26, 20, tint=rgb(96, 88, 74))
        mid_ = (a+b)/2
        frame(k, 'union_banner', mid_, 2.10, 1.62, 1.215, BLACK, border=.02, deep=.018)
        for i, n in enumerate(('photo_strike0', 'photo_strike1')):
            frame(k, n, mid_+(-1.32 if i == 0 else 1.32), 1.86, .52, .364, BLACK, border=.022, mount=rgb(226, 220, 204))
        frame(k, 'photo_strike2', mid_+1.32, 2.38, .44, .308, BLACK, border=.022, mount=rgb(226, 220, 204))
        frame(k, 'photo_ship2', mid_-1.32, 2.38, .44, .308, BLACK, border=.022, mount=rgb(226, 220, 204))
        for x in (a+.15, b-.15):
            k.put('tulip', x, 1.96, 0)
            k.lamp(x, 2.08, .22, warm(.55), .07)
        frame(k, 'photo_ship0', along[far](zb+sd+.55), 1.80, .52, .364, MAHOGANY2, mount=rgb(226, 220, 204))
        frame(k, 'photo_ship1', along[far](zb+sd+1.35), 1.80, .52, .364, MAHOGANY2, mount=rgb(226, 220, 204))
    with k.against(bar):                                    # over the corner seat
        a = along[bar](zf-1.75)
        frame(k, 'hooks', a, 1.96, .62, .27, MAHOGANY2)
        k.box(a-.42, 1.56, 0, a+.42, 1.64, .025, MAHOGANY2, 'b', bevel=.006)
        for i in range(6):
            if i != 3:
                k.put('dock_hook', a-.35+i*.14, 1.60, .03, r.uniform(-8, 8))
        for o in (-.85, .85):
            k.put('tulip', a+o, 1.96, 0)
            k.lamp(a+o, 2.08, .22, warm(.55), .07)
        k.put('coat', along[bar](zf-3.35), 1.78, .0, 0, tint=rgb(196, 90, 30))
        k.put('coat', along[bar](zf-3.60), 1.78, .0, 0, tint=rgb(40, 46, 60))
        k.box(along[bar](zf-3.48)-.30, 1.74, 0, along[bar](zf-3.48)+.30, 1.82, .02, MAHOGANY2, 'b', bevel=.006)

    # ---- the back: two doors, the machines
    with k.against('back'):
        for u, word in ((.55, 'word_gents'), (1.62, 'word_ladies')):
            plain_door(k, X(u), BROWN, .78, 2.02, word=word, frame_m=BROWN)
        jx = X(min(3.05, w/2-2.3))
        with k.at(jx, 0, .03):
            jukebox(k)
        with k.at(X(w/2-1.10), 0, 0):                       # cigarettes
            k.box(-.42, .62, 0, .42, 1.92, .30, ('gloss', rgb(46, 48, 52)), 'b', bevel=.012)
            k.picture('cig_front', -.40, .66, .40, 1.86, .302)
            shine(k, 'cig_top', -.41, 1.93, .41, 2.13, .22, .16)
            k.box(-.42, 1.92, 0, .42, 2.14, .218, ('gloss', rgb(46, 48, 52)), 'b')
            k.solid(-.42, 0, .42, .32, 0, 1.9)
            k.lamp(0, 2.03, .36, (.30, .26, .20), .12, (0, 0, 1), -.2, .6)
        k.put('tulip', X(2.12), 2.0, 0)
        k.lamp(X(2.12), 2.12, .22, warm(.50), .07)
        k.seat('browse', jx, .95, 180, 'ActBrowse')
    k.use('jukebox', jx, 1.0, zb+.85, 1.1)
    with k.against(bar):                                    # the telephone, and the way to the cellar
        a = along[bar](zb+2.20)
        k.box(a-.52, .92, .0, a+.52, 1.86, .012, ('stucco', rgb(150, 112, 72)), 'b')
        k.picture('phone_cards', a-.50, .98, a-.02, 1.386, .0135)
        with k.at(a+.24, 1.08, .012):
            k.box(-.13, 0, 0, .13, .37, .15, ('gloss', rgb(44, 48, 56)), 'b', bevel=.012)
            k.picture('phone_face', -.12, .01, .12, .355, .1515)
            k.tube([(-.17, .34, .10), (-.185, .20, .10), (-.17, .04, .10)], [.026, .014, .026], BLACK, 8)
            k.tube([(-.17, .03, .10), (-.16, -.12, .11), (-.02, -.16, .10), (.02, -.01, .08)], .006, 'chrome', 6)
        for x in (a-.02, a+.50):                            # its hood
            k.box(x-.008, .98, .0, x+.008, 1.90, .46, ('gloss', rgb(110, 26, 24)), 'b')
        k.box(a-.03, 1.88, 0, a+.51, 1.92, .47, ('gloss', rgb(110, 26, 24)), 'b')
        k.box(a+.0, .96, 0, a+.48, .98, .30, ('gloss', rgb(110, 26, 24)), 'b')
        k.solid(a-.03, 0, a+.51, .46, 0, 1.9)
        k.seat('stand', a+.24, .72, 180, 'ActPhone')
        plain_door(k, along[bar](zb+1.0), BROWN, .78, 2.02, word='word_private', frame_m=BROWN)
        frame(k, 'board_keys', along[bar](bz1-.55), 1.78, .46, .59, MAHOGANY2)
    with k.at(X(-w/2+.42), 0, zf-.36, turn=180-42*q):       # the television in its corner, the football always on
        k.box(-.30, 2.36, -.24, .30, 2.40, .26, BLACK)
        k.tube([(0, 2.38, -.1), (0, 2.38, -.34)], .02, BLACK, 6)
        k.box(-.32, 2.40, -.22, .32, 2.92, .22, ('gloss', rgb(34, 34, 38)), '', bevel=.03)
        shine(k, 'tv_page', -.26, 2.47, .26, 2.86, .222, .055)
        k.lamp(0, 2.66, .34, (.05, .07, .14), .2, (0, -.2, 1), -.1, .5)
    # ---- light
    globes = [(1.35, zf-2.35), (-2.9, zf-2.75), (.95, (bz0+bz1)/2+1.5), (.95, (bz0+bz1)/2-1.7), (w/2-2.0, zf-2.1), (1.9, zb+1.95), (s0+sw/2, zb+sd+1.5)]
    for u, z in globes:
        k.put('globe', X(u), h, z)
        k.lamp(X(u), h-.955, z, warm(1.9), .135)
    if s.door > 0:
        pass
    k.boundary([(dx-.55, dx+.55)])
    k.tread((0, 0, zf+.35), (0, 0, zb), w/2)
    k.marks.update(eye=(X(-.2), 1.6, zf-d*.45), name='The Crossed Keys', height=h)
    mend_ways(k)
    assert inner is not None and edge is not None


def line_of(ring, wide):
    return ring.buffer(wide, cap_style=2, join_style=1)


def keys_back(k, long, h, r):
    """Behind the bar, in the frame of its wall: three arches of old mirror, a clock over them, everything with a cork in it."""
    top = ('oak', rgb(140, 70, 42), SHINY)
    k.box(-long/2, 0, 0, long/2, .90, .42, MAHOGANY, 'bd')
    k.box(-long/2, .90, 0, long/2, .94, .45, top, 'b', bevel=.01)
    n = max(3, int(long/.72))
    for i in range(n):
        a, b = -long/2+long*i/n+.03, -long/2+long*(i+1)/n-.03
        if i % 2:                                           # iceboxes, lit
            k.box(a, .10, .42, b, .84, .425, BLACK, 'b')
            k.rect(a+.03, .14, b-.03, .80, .427, ('gloss', rgb(190, 200, 190), LIT), .035)
            for row in (.15, .46):
                k.box(a+.03, row-.012, .427, b-.03, row, .445, 'chrome', 'b')
                for j in range(6):
                    k.put(r.choice(('bottle_beer', 'bottle_mixer')), a+.07+(b-a-.14)*j/5, row, .45, 0, tint=r.choice((rgb(190, 60, 40), rgb(210, 190, 70), rgb(60, 110, 80), rgb(220, 214, 200))))
        else:
            k.box(a, .10, .42, b, .84, .435, MAHOGANY2, 'b', bevel=.008)
            k.box(a+.07, .18, .435, b-.07, .76, .444, MAHOGANY, 'b', bevel=.008)
            k.box(b-.055, .44, .435, b-.035, .52, .452, BRASS, 'b')
    spring, crown = 2.22, 2.62
    y1 = min(h-.30, 3.05)
    bays = [(-long/2+long*i/3+.10, -long/2+long*(i+1)/3-.10) for i in range(3)]
    arches = []
    for a, b in bays:
        c, e = (a+b)/2, (b-a)/2
        arches.append([(a, 1.02), (b, 1.02), (b, spring)]+[(c+e*math.cos(t), spring+(crown-spring)*math.sin(t)) for t in np.linspace(.18, math.pi-.18, 11)]+[(a, spring)])
    from kit import Hole
    k.plate(rect(0, .94, long, y1-.94), [Hole(p) for p in arches], .03, .14, MAHOGANY, reveal=MAHOGANY2)
    k.rect(-long/2, .94, long/2, y1-.1, .028, ('chrome', rgb(170, 160, 140)), .8)                              # the silver behind
    for i in range(4):                                      # columns
        x = -long/2+long*i/3
        x = min(max(x, -long/2+.07), long/2-.07)
        k.box(x-.085, .94, .14, x+.085, 1.06, .30, MAHOGANY2, 'b', bevel=.012)
        k.lathe([(.05, 1.06), (.055, 1.09), (.036, 1.14), (.044, 1.5), (.034, 2.28), (.05, 2.32), (.036, 2.36), (.062, 2.46)], 12, MAHOGANY, (x, 0, .225), cap=False)
        k.box(x-.085, 2.46, .14, x+.085, 2.54, .31, MAHOGANY2, 'b', bevel=.014)
    k.box(-long/2-.04, y1-.10, 0, long/2+.04, y1-.02, .34, MAHOGANY2, 'b', bevel=.02)
    k.box(-long/2-.08, y1-.02, 0, long/2+.08, y1+.05, .40, MAHOGANY, 'b', bevel=.025)
    for i in range(int(long/.13)):
        x = -long/2+.10+i*.13
        k.box(x-.028, y1-.155, .14, x+.028, y1-.10, .20, MAHOGANY2, 'bu')
    e = min(.33, (h-.17-y1-.05)*.62)
    if e > .2:                                              # the clock in its pediment
        k.plate([(-.85, y1+.05), (.85, y1+.05), (.62, y1+.16), (.40, y1+.20), (e+.05, y1+.05+e*1.2), (.16, y1+.10+e*1.75), (-.16, y1+.10+e*1.75), (-e-.05, y1+.05+e*1.2), (-.40, y1+.20), (-.62, y1+.16)],
                [], .06, .16, MAHOGANY, edge=True)
        k.picture('clock_keys', -e*.8, y1+.09, e*.8, y1+.09+e*1.6, .162)
    # the middle: a mirror with the brewer's name and the spirits in two rows; the sides: whatever collects
    a, b = bays[1]
    c, wide = (a+b)/2, min(b-a, 1.12)
    k.picture('mirror_keys', c-wide/2, 1.02, c+wide/2, 1.02+wide*1.40, .031)
    for i, (a, b) in enumerate(bays):
        for lv, y in enumerate((1.30, 1.62, 1.94) if i != 1 else (1.30,)):
            k.box(a, y-.022, .03, b, y, .16, ('oak', rgb(96, 44, 30), SHINY), 'b', bevel=.004)
            x = a+.07
            while x < b-.06:
                if i == 1 or lv == 1:
                    k.put(f'bottle{r.randrange(8)}', x, y, .10, r.uniform(-14, 14))
                    x += r.uniform(.088, .12)
                elif lv == 0:
                    k.put(r.choice(('glass_short', 'glass_wine', 'glass_wine', 'tankard')), x, y, .09)
                    x += r.uniform(.088, .12)
                else:
                    t = r.choice(('crisp_box', 'crisp_box', 'toby', 'plate_up', 'tankard'))
                    k.put(t, x+.05, y, .09, r.uniform(-10, 10), tint=r.choice((rgb(180, 50, 40), rgb(60, 110, 70), rgb(70, 90, 150), rgb(210, 160, 60))))
                    x += .24 if t == 'crisp_box' else .17
        for sgn in (-1, 1) if i == 1 else ():               # optics on both sides of the mirror
            for j in range(3):
                k.put(f'optic{(j+3*(sgn > 0)) % 8}', c+sgn*(wide/2+.10+j*.125), 1.52, .035)
    for i, (a, b) in enumerate(bays):
        k.lamp((a+b)/2, 2.48, .20, warm(.34), .05, (0, -1, .15), -.2, .7)
        k.box((a+b)/2-.25, 2.50, .15, (a+b)/2+.25, 2.525, .19, ('stucco', rgb(255, 220, 160), LIT), 'b', ao=.17)
    x = bays[1][0]+.16                                      # on the counter
    k.box(x-.20, .94, .08, x+.20, 1.10, .42, ('gloss', rgb(58, 56, 54)), 'd', bevel=.01)
    with k.at(x, 1.10, .22, tilt=-38):
        k.box(-.19, -.02, -.10, .19, .02, .12, ('gloss', rgb(66, 62, 58)), 'd')
        k.lying('till', -.17, -.08, .17, .11, .0215)
    k.box(x-.07, 1.14, .08, x+.07, 1.24, .14, ('gloss', rgb(48, 46, 44)), '', bevel=.006)
    shine(k, 'till_sum', x-.06, 1.155, x+.06, 1.225, .1415, .2)
    k.put('telephone', bays[0][0]+.30, .94, .26, 10, tint=rgb(196, 186, 160))
    k.put('eggs', bays[2][1]-.25, .94, .28)
    k.put('mug', bays[2][0]+.3, .94, .30, 40, tint=rgb(206, 196, 170))
    k.put('books3', bays[0][1]-.75, .94, .34, scale=.72)
    k.picture('postcards', bays[2][0]+.30, 2.02, bays[2][0]+1.0, 2.32, .033)
    k.solid(-long/2, 0, long/2, .45, 0, 1.4)


def pool_table(k, x, z):
    """Seven feet of it, its length along the room."""
    L, W, y = 1.86, .93, .80
    cloth, wood, dark = ('cloth', rgb(34, 104, 62)), ('oak', rgb(96, 44, 28), SHINY), ('gloss', rgb(20, 18, 18), SHINY)
    with k.at(x, 0, z):
        rim, nose = .115, .045
        ow, ol = W/2+nose+rim, L/2+nose+rim
        pockets = [(sx*(W/2+.018), sz*(L/2+.018), .058) for sx in (-1, 1) for sz in (-1, 1)]+[(sx*(W/2+.034), 0, .053) for sx in (-1, 1)]
        from shapely.geometry import Point
        from shapely.geometry import box as area
        bed = area(-W/2-nose, -L/2-nose, W/2+nose, L/2+nose)
        for px, pz, pr in pockets:                          # the bed, its corners cut away; a black cup under each hole
            bed = bed.difference(Point(px, pz).buffer(pr*.95, 6))
            u, v = sorted((px, px+math.copysign(.2, px))), sorted((pz, pz+math.copysign(.2, pz))) if pz else (-.04, .04)
            bed = bed.difference(area(u[0], v[0], u[1], v[1]))
            k.lathe([(pr*1.2, y+.03), (pr*1.15, y-.02), (pr*.9, y-.09), (0, y-.10)], 16, BLACK, (px, 0, pz), cap=False)
        bed = max(getattr(bed, 'geoms', [bed]), key=lambda g: g.area)
        k.slab(np.asarray(bed.exterior.coords)[:-1], y, cloth)
        cut = .062                                          # cushions between the pockets
        runs = [((sx*W/2, sz*cut), (sx*W/2, sz*(L/2-cut)), sx, 0) for sx in (-1, 1) for sz in (-1, 1)]+[((-W/2+cut, sz*L/2), (W/2-cut, sz*L/2), 0, sz) for sz in (-1, 1)]
        for (ax, az), (bx, bz), nx, nz in runs:
            a, b = np.array([ax, az]), np.array([bx, bz])
            t = (b-a)/np.linalg.norm(b-a)
            o = np.array([nx, nz])*nose
            p = [(a, .034), (b, .034), (b+o-t*-.02, .046), (a+o-t*.02, .046)]
            up = [(v[0], y+e, v[1]) for v, e in p]
            low = [(v[0], y+e, v[1]) for v, e in ((a+o*.25, .012), (b+o*.25, .012))]
            good = np.cross(np.subtract(up[1], up[0]), np.subtract(up[2], up[0]))[1] > 0
            k.poly(up if good else up[::-1], cloth)
            f = [low[0], low[1], up[1], up[0]]
            n = np.cross(np.subtract(f[1], f[0]), np.subtract(f[2], f[0]))
            k.poly(f if n[0]*nx+n[2]*nz < 0 else f[::-1], cloth)
            for u, v, m in ((a, a+o-t*.02, up[3]), (b, b+o+t*.02, up[2])):
                k.quads([[(u[0], y, u[1]), (v[0], y, v[1]), m, up[0] if u is a else up[1]]], cloth, two=True)
        t = rim-.004
        for sx in (-1, 1):
            for sz in (-1, 1):
                a, b = sorted((sz*.075, sz*(L/2-.03)))
                k.box(sx*(W/2+nose) if sx > 0 else -W/2-nose-t, y-.06, a, W/2+nose+t if sx > 0 else -W/2-nose, y+.048, b, wood, 'd', bevel=.010)
        for sz in (-1, 1):
            a, b = sorted((sz*(L/2+nose), sz*(L/2+nose+t)))
            k.box(-W/2+.03, y-.06, a, W/2-.03, y+.048, b, wood, 'd', bevel=.010)
            for sx in (-1, 1):                              # corners of chrome round the pockets
                t0 = math.atan2(sz, -sx)
                k.lathe([(.104, -.06), (.110, -.05), (.110, .046), (.104, .054), (.070, .054), (.064, .050), (.060, -.02)], 16, ('gloss', rgb(26, 26, 28), SHINY), (sx*(W/2+nose-.012), y, sz*(L/2+nose-.012)), cap=False,
                        arc=.70, a0=t0+math.pi*.30)
        for sx in (-1, 1):
            t0 = math.pi if sx > 0 else 0.
            k.lathe([(.086, -.05), (.086, .046), (.082, .054), (.058, .054), (.052, .050), (.050, -.02)], 14, ('gloss', rgb(26, 26, 28), SHINY), (sx*(W/2+nose+.012), y, 0), cap=False, arc=.56, a0=t0+math.pi*.44)
        for sx in (-1, 1):                                  # sights
            for i in (1, 2, 3, 5, 6, 7):
                k.box(sx*(W/2+nose+.055)-.006, y+.048, -L/2+L*i/8-.006, sx*(W/2+nose+.055)+.006, y+.0492, -L/2+L*i/8+.006, 'gilt', 'd')
        k.box(-ow+.05, .36, -ol+.05, ow-.05, y-.06, ol-.05, ('oak', rgb(62, 30, 22), SHINY), 'u', bevel=.02)
        k.box(-ow+.02, y-.16, -ol+.02, ow-.02, y-.06, ol-.02, wood, 'u', bevel=.012)
        for sx in (-1, 1):
            for sz in (-1, 1):
                k.box(sx*(ow-.17)-.085, .06, sz*(ol-.19)-.085, sx*(ow-.17)+.085, .40, sz*(ol-.19)+.085, ('oak', rgb(62, 30, 22), SHINY), 'ud', bevel=.02)
                k.lathe([(.05, 0), (.055, .02), (.03, .06)], 12, 'chrome', (sx*(ow-.17), 0, sz*(ol-.19)))
        e = ol-.05                                          # the end that gives the balls back, and takes the money
        k.box(-.36, .44, e, .14, .60, e+.012, 'chrome', 'b', bevel=.004)
        k.box(-.33, .465, e+.010, .11, .575, e+.0135, BLACK, 'b')
        for i in range(5):
            k.lathe([(.0254*math.sin(math.pi*j/6), -.0254*math.cos(math.pi*j/6)) for j in range(7)], 10, ('gloss', (rgb(180, 24, 24), rgb(220, 170, 30))[i % 2], SHINY), (-.29+i*.052, .495, e+.004), cap=False, sharp=179)
        k.box(.20, .46, e, .36, .60, e+.03, 'chrome', 'b', bevel=.006)
        k.box(.225, .50, e+.03, .335, .515, e+.075, 'chrome', '')
        k.solid(-ow, -ol, ow, ol, 0, y+.05)
        k.put('chalk', ow-.055, y+.048, -.42, 20)
        k.put('chalk', -.2, y+.048, -L/2-nose-.06, 60)
        k.mark('pool', 0, y, 0)
        # its lamp, on two chains
        ly = 1.78
        with k.at(0, ly, 0):
            for turn in (90, -90):
                with k.at(0, 0, 0, turn=turn):
                    k.poly([(-.95, 0, .26), (.95, 0, .26), (.86, .24, .13), (-.86, .24, .13)], ('gloss', rgb(26, 74, 48), SHINY))
                    with k.at(0, 0, .262, tilt=-28.4):
                        k.picture('lamp_tarn', -.70, .016, .70, .262, .002)
                    g = np.array([[(x, y_, .262+.004*(i % 2)) for y_ in (-.075, .004)] for i, x in enumerate(np.linspace(-.95, .95, 77))])
                    k.sheet(g, ('cloth', rgb(196, 150, 60)), smooth=False, two=True)
                    k.poly([(.95, 0, .26), (.95, 0, -.26), (.86, .24, -.13), (.86, .24, .13)], ('gloss', rgb(26, 74, 48), SHINY))
                    k.poly([(-.95, .002, .255), (-.86, .238, .128), (.86, .238, .128), (.95, .002, .255)], ('stucco', rgb(240, 236, 220)))
            k.box(-.13, .24, -.86, .13, .25, .86, ('gloss', rgb(26, 74, 48)), '')
            for zz in (-.55, .55):
                k.tube([(0, .25, zz), (0, k.site.h-ly if k.site.h < 3.86 else 3.86-ly, zz)], .005, BRASS, 5, cap=False)
            for zz in (-.58, 0, .58):
                k.lathe([(0, .02), (.028, .035), (.034, .07), (.02, .12), (.014, .20)], 10, ('stucco', rgb(255, 232, 186), LIT), (0, 0, zz), ao=.7, cap=False)
                k.lamp(0, .04, zz, warm(1.0), .05, (0, -1, 0), .30, .72)


def jukebox(k):
    """The Cadenza: a hundred and twenty selections, twelve of them liked."""
    wood = ('oak', rgb(110, 62, 38), SHINY)
    k.box(-.48, .06, 0, .48, .82, .52, wood, 'b', bevel=.02)
    k.box(-.44, 0, .04, .44, .06, .48, BLACK, 'bd')
    pr = [(-.48, .82), (.48, .82), (.48, 1.20)]+[(.48*math.cos(t), 1.20+.27*math.sin(t)) for t in np.linspace(.12, math.pi-.12, 13)]+[(-.48, 1.20)]
    from kit import Hole
    inner = Hole([(x*.86, .87+(y-.82)*.90) for x, y in pr])
    k.plate(pr, [inner], 0, .46, wood, edge=True, reveal=('gloss', rgb(30, 20, 26)))
    for t, col in (((.0, .30), rgb(255, 90, 60)), ((.33, .66), rgb(255, 210, 90)), ((.70, 1.0), rgb(255, 90, 60))):      # the glowing arch
        o = [(.455*math.cos(a), 1.20+.250*math.sin(a)) for a in np.linspace(math.pi*(.05+.9*t[0]), math.pi*(.05+.9*t[1]), 7)]
        i_ = [(.425*math.cos(a), 1.20+.222*math.sin(a)) for a in np.linspace(math.pi*(.05+.9*t[0]), math.pi*(.05+.9*t[1]), 7)]
        k.plate(o+i_[::-1], [], .44, .468, ('stucco', col, LIT), edge=True)
    for sx in (-1, 1):
        k.box(sx*.445-.015, .16, .50, sx*.445+.015, .78, .532, ('stucco', rgb(255, 120, 70), LIT), 'b', ao=.12)
        k.box(sx*.44-.014, .86, .44, sx*.44+.014, 1.20, .468, ('stucco', rgb(255, 210, 90), LIT), 'b', ao=.12)
    with k.at(0, .90, .30, tilt=-24):                       # strips, buttons, the slot
        shine(k, 'juke_titles', -.36, .02, .36, .40, .0, .085)
    k.box(-.40, .82, .30, .40, .90, .52, 'chrome', 'b', bevel=.012)
    for i in range(12):
        k.box(-.34+i*.050, .898, .40, -.302+i*.050, .912, .43, ('gloss', (rgb(230, 224, 206), rgb(200, 50, 44))[i % 4 == 3], SHINY), 'd')
    k.box(.29, .885, .515, .36, .895, .526, BLACK, 'b')
    shine(k, 'juke_name', -.36, .56, .36, .776, .522, .10)
    k.box(-.38, .10, .515, .38, .53, .524, ('gloss', rgb(24, 20, 22)), 'b')
    for i in range(17):
        x = -.36+i*.045
        k.box(x-.006, .12, .524, x+.006, .51, .534, 'chrome', 'b')
    with k.at(.0, 1.355, .17, tilt=66):                     # the record that was on last
        k.lathe([(.13, 0), (.13, .003), (.045, .0035)], 28, ('gloss', rgb(16, 16, 18), SHINY), cap=False)
        k.lathe([(.045, .0036), (.006, .0036)], 20, ('gloss', rgb(210, 60, 40), SHINY), cap=False)
    k.mark('juke', 0, 1.34, .42)
    k.lamp(0, 1.0, .80, (.62, .26, .14), .22, (0, 0, 1), -.4, .4)
    k.solid(-.48, 0, .48, .54, 0, 1.45)


def stage(k, x, zb, wide, deep, h, r):
    """One step up; glitter, an organ, a microphone that hums when the icebox starts."""
    y = .30
    with k.at(x, 0, zb):
        k.box(-wide/2, 0, 0, wide/2, y-.03, deep-.03, BLACK, 'bu')
        with k.papered('oldboards', 1.0, rgb(120, 100, 96)):
            k.floor(-wide/2, 0, wide/2, deep, y, None)
        k.box(-wide/2, y-.05, deep-.04, wide/2, y+.004, deep+.01, 'gilt', 'b', bevel=.006)
        # foil strips from a rail
        rr = Random(3)
        n = int((wide-.5)/.023)
        for part, m in enumerate(('gilt', 'chrome', 'gilt')):
            qs = []
            for i in range(part, n, 3):
                a, zz, t = -wide/2+.25+i*.023, .07+rr.uniform(-.02, .03), rr.uniform(-.7, .7)
                last = None
                for j in range(13):
                    yy = 3.0-(3.0-y-.03)*j/12
                    t += rr.uniform(-.5, .5)
                    xx, zq = a+rr.uniform(-.004, .004), zz+rr.uniform(-.006, .006)
                    now = [(xx-.013*math.cos(t), yy, zq-.013*math.sin(t)), (xx+.013*math.cos(t), yy, zq+.013*math.sin(t))]
                    if last:
                        qs.append([now[0], now[1], last[1], last[0]])
                    last = now
            with k.of(dark=True):
                k.quads(qs, m)
        sp = []                                             # where it catches a lamp
        for i in range(150):
            xx, yy, e = rr.uniform(-wide/2+.4, wide/2-.4), rr.uniform(y+.3, 2.8), rr.uniform(.004, .011)
            sp.append([(xx-e, yy, .115), (xx+e, yy-.004, .115), (xx+e*.8, yy+e*2, .115), (xx-e*.7, yy+e*1.8, .115)])
        for i, c_ in enumerate((rgb(255, 226, 150), rgb(255, 130, 90), rgb(140, 180, 255))):
            k.quads(sp[i::3], ('stucco', c_, LIT), ao=.22)
        k.tube([(-wide/2+.15, 3.02, .07), (wide/2-.15, 3.02, .07)], .018, BLACK, 7)
        for sx in (-1, 1):                                  # red curtains at the sides
            g = np.array([[(sx*(wide/2-.02-.34*i/12), yy, .13+.045*math.sin(i*1.9)*(1-.4*(yy > 1.5))) for yy in (y, 1.4, 2.4, 3.06)] for i in range(13)])
            k.sheet(g, ('cloth', rgb(120, 16, 22)), two=True)
        g = np.array([[(-wide/2+wide*i/48, yy-(.10*abs(math.sin(i*math.pi/8)) if yy < 3 else 0), .20+.03*math.sin(i*2.1)) for yy in (2.80, 3.10)] for i in range(49)])
        k.sheet(g, ('cloth', rgb(120, 16, 22)), two=True)
        k.box(-wide/2, 3.08, 0, wide/2, 3.16, .24, BROWN, 'b', bevel=.01)
        cols = [rgb(255, 60, 40), rgb(255, 200, 60), rgb(70, 150, 255), rgb(90, 220, 110)]
        for i in range(int(wide/.21)):                      # bulbs, two of them out
            xx = -wide/2+.12+i*.21
            on = i not in (5, 12)
            k.lathe([(.0, -.034), (.018, -.028), (.024, -.012), (.014, .006)], 8, ('gloss' if not on else 'stucco', cols[i % 4] if on else rgb(60, 56, 54), LIT if on else 0), (xx, 3.06, .245), ao=.30 if on else 1., cap=False)
        k.put('mic_stand', .25, y, deep-.55, 0)
        k.put('speaker', -wide/2+.42, y, deep-.45, 14)
        k.put('speaker', wide/2-.42, y, deep-.45, -14)
        with k.at(-wide/2+1.35, y, .95, turn=28):           # Doreen's organ
            wood = ('oak', rgb(120, 78, 50), SHINY)
            k.box(-.60, 0, -.24, .60, .62, .02, wood, 'd', bevel=.008)
            k.box(-.62, .62, -.26, .62, .70, .34, wood, '', bevel=.012)
            k.box(-.62, .70, -.26, .62, .98, -.02, wood, 'd', bevel=.012)
            for y0, z0, z1 in ((.703, .10, .31), (.775, -.02, .14)):
                k.box(-.52, y0-.02, z0, .52, y0+.012, z1, ('gloss', rgb(236, 232, 218), SHINY), 'd')
                k.boxes([(-.52+1.04*(i+.68)/29, y0+.012, z0, -.52+1.04*(i+.68)/29+.021, y0+.024, z0+(z1-z0)*.58) for i in range(29) if i % 7 not in (2, 6)], BLACK, 'd')
                k.boxes([(-.52+1.04*(i+1)/29-.0008, y0+.0125, z0, -.52+1.04*(i+1)/29+.0008, y0+.0128, z1) for i in range(28)], BLACK, 'd')
            for i in range(14):
                k.box(-.46+i*.068, .86, -.02, -.42+i*.068, .90, -.008, ('gloss', (rgb(200, 40, 36), rgb(236, 226, 200), rgb(230, 180, 50))[i % 3], SHINY), 'b')
            for sx in (-1, 1):
                k.box(sx*.57-.03, 0, .10, sx*.57+.03, .62, .30, wood, 'd')
            k.box(-.38, .40, .55, .38, .46, .85, ('gloss', rgb(60, 26, 24)), '', bevel=.02)
            for sx in (-1, 1):
                k.box(sx*.33-.02, 0, .60, sx*.33+.02, .40, .80, wood, 'ud')
            k.put('books1', -.25, .98, -.08, scale=.7)
            k.put('mug', .42, .98, -.14, 60, tint=rgb(200, 80, 90))
        k.box(wide/2-1.05, y, .45, wide/2-.62, y+.42, .75, ('cloth', rgb(34, 34, 38)), 'd', bevel=.014)          # an amplifier, a crate of leads
        k.box(wide/2-1.0, y+.30, .75, wide/2-.67, y+.38, .756, 'chrome', 'b')
        for t, col in ((-.9, (1.25, .30, .16)), (.9, (.24, .42, 1.15))):                                        # two lamps on the beam before it
            k.lamp(t, h-.62, deep+1.5, col, .06, (-t*.45/1., -.72, -.62), .55, .85)
            with k.at(t, h-.55, deep+1.55, tilt=40):
                k.lathe([(.055, -.12), (.055, .10), (.02, .12)], 12, BLACK, cap=False)
                k.lathe([(0, -.115), (.05, -.118)], 12, ('stucco', rgb(255, 90, 60) if t < 0 else rgb(90, 140, 255), LIT), ao=.5, cap=False)
            k.tube([(t, h-.50, deep+1.56), (t, h, deep+1.56)], .008, BLACK, 5)
        k.solid(-wide/2, 0, wide/2, deep, 0, .32)
        k.tread((0, y, deep), (0, y, 0), wide/2, thick=.3)


# ==================================================================================================== Nell's Cafe
TUBE = (.86, 1.0, .93)


def tube(k, x, y, z, power=1.6, turn=0., dead=False):
    """A strip light on two chains, along x of its frame, hanging from the ceiling to y."""
    h = k.marks.get('ceiling', 3.)
    with k.at(x, 0, z, turn=turn):
        k.put('tube_dead' if dead else 'tube_light', 0, y, 0)
        for q in (-.5, .5):
            k.tube([(q, y, 0), (q, h, 0)], .004, ('gloss', rgb(150, 150, 150)), 4, cap=False)
        if not dead:
            for q in (-.42, 0, .42):
                k.lamp(q, y-.10, 0, tuple(v*power/3 for v in TUBE), .10)


def star(k, name, x, y, r, z, turn=0., n=14, ao=1., flags=0):
    """Dayglo card cut into a star with the kitchen scissors: a picture with points."""
    p = []
    for i in range(2*n):
        a, q = math.pi*i/n+turn, r*(1. if i % 2 else .74)
        p.append((q*math.sin(a), q*math.cos(a)))
    p = p[::-1]                                             # so that it faces whoever reads it
    k.poly([(x+u, y+v, z) for u, v in p], ('@'+name, None, flags) if name else ('stucco', flags), ao, uv=[(.5+u/r*.5, .5-v/r*.5) for u, v in p])


def nells(k):
    """Tiles, steam, red vinyl screwed to the floor; an urn behind the counter and dayglo over it."""
    s = k.site
    r = Random(21)
    w, d, h = s.w, s.d, min(s.h, 3.25)
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    c = WALL+d/2
    q = 1 if s.door >= 0 else -1                            # +1: the door on the right
    near, far = ('right', 'left') if q > 0 else ('left', 'right')
    along = {'right': lambda z: z+c, 'left': lambda z: -(z+c)}
    k.marks['ceiling'] = h

    def X(u):
        return q*u

    def B(u0, y0, z0, u1, y1, z1, m, skip='', bevel=0., ao=1.):
        a, b = sorted((q*u0, q*u1))
        k.box(a, y0, z0, b, y1, z1, m, skip, bevel, ao)

    # ---- the front: red and cream paint on old wood, an awning, stars in the window
    red, cream = ('gloss', rgb(150, 30, 28), SHINY), ('gloss', rgb(236, 226, 194), SHINY)
    dx = X(w/2-.72)
    door = hole(dx-.46, 0, dx+.46, 2.12)
    fan = hole(dx-.46, 2.20, dx+.46, 2.72)
    a, b = sorted((X(-w/2+.22), X(w/2-1.42)))
    win = hole(a, .82, b, 2.72)
    holes = [door, fan, win]
    top = s.head
    front_wall(k, holes, red)
    with k.of(group=FRONT):
        fy0, fy1 = 2.98, min(3.66, top-.30)
        k.box(s.left, fy0, 0, s.right, fy1, .09, red, 'b', bevel=.012)
        wide = min((fy1-fy0)*8*.96, s.right-s.left-.3)
        tall, mid = wide/8, (s.left+s.right)/2
        k.picture('fascia_nells', mid-wide/2, (fy0+fy1-tall)/2, mid+wide/2, (fy0+fy1+tall)/2, .092)
        for y0, y1, z in ((fy1, fy1+.06, .16), (fy1+.06, fy1+.13, .22), (2.86, fy0, .14)):
            k.box(s.left, y0, 0, s.right, y1, z, cream, 'b', bevel=.014)
        with k.papered('gloss_primrose', 1.4):
            k.rect(s.left, fy1+.13, s.right, top, .004, None)
        for x in (s.left+.13, s.right-.13, (door.lo[0]-.13 if q > 0 else door.hi[0]+.13)):
            k.box(x-.10, s.foot, 0, x+.10, 2.86, .07, red, 'b', bevel=.014)
            k.box(x-.06, .40, .07, x+.06, 2.70, .078, cream, 'b', bevel=.008)
            k.box(x-.13, s.foot, 0, x+.13, .30, .10, cream, 'b', bevel=.012)
        with k.papered('cafe_tile', 1.2, 0xFFFFFFFF, True):
            k.rect(a-.06, .10, b+.06, .74, .02, None)
        k.box(a-.06, s.foot, 0, b+.06, .10, .04, BLACK, 'b')
        k.box(a-.08, .74, 0, b+.08, .82, .12, cream, 'b', bevel=.014)
        for i in range(3):                                  # tubes over the board
            x = mid+(i-1)*wide*.33
            k.box(x-.62, fy1+.02, .22, x+.62, fy1+.09, .34, ('gloss', rgb(200, 196, 184)), 'b')
            k.box(x-.60, fy1+.005, .25, x+.60, fy1+.022, .31, ('stucco', rgb(236, 250, 240), LIT), 'u', ao=.22)
            for o in (-.35, .35):
                k.lamp(x+o, fy1-.02, .30, tuple(v*.42 for v in TUBE), .10, (0, -.86, -.50), -.05, .6)
        # the awning, wound out halfway; its stripes have run
        ya, za, yb, zb_ = 2.86, .15, 2.52, .98
        n = max(6, int((b-a+.3)/.24))
        for i in range(n):
            u0, u1 = a-.15+(b-a+.3)*i/n, a-.15+(b-a+.3)*(i+1)/n
            m = ('cloth', rgb(168, 40, 36) if i % 2 else rgb(232, 224, 200))
            k.quads([[(u0, yb, zb_), (u1, yb, zb_), (u1, ya, za), (u0, ya, za)]], m, two=True)
            k.quads([[(u0, yb-.23, zb_+.004), (u1, yb-.23, zb_+.004), (u1, yb, zb_), (u0, yb, zb_)]], m, two=True)
        k.picture('transom_nell', (a+b)/2-.96, yb-.215, (a+b)/2+.96, yb-.015, zb_+.012)         # what there is, on the edge of the awning
        k.tube([(a-.17, yb, zb_), (b+.17, yb, zb_)], .018, cream, 7)
        k.tube([(a-.17, ya, za), (b+.17, ya, za)], .035, cream, 8)
        for x in (a-.10, b+.10):
            k.tube([(x, 2.16, .06), (x, 2.42, .60), (x, yb, zb_-.01)], .010, BLACK, 5)
    door_frame(k, door, red, step='sandstone')
    steps_out(k, door)
    glazed(k, fan, red, cols=1, z=-.12, clear=.8)
    glazed(k, win, red, cols=3, z=-.13, bar=.055, rim=.06, transoms=(2.30,), board=('gloss', rgb(236, 226, 194)), clear=.84)
    wa, wb = win.lo[0]+.06, win.hi[0]-.06
    with k.of(group=FRONT):
        k.rect(wa, 2.33, wb, 2.66, -.126, ('stucco', rgb(240, 228, 196), LIT), ao=.035)
    with k.at(0, 0, -.134, turn=180):
        k.rect(-wb, 2.33, -wa, 2.66, 0, ('stucco', rgb(226, 214, 186)))
    for i, (t, y) in enumerate(((.10, 2.02), (.52, 1.98), (.90, 2.04))):                                          # stars stuck inside the glass
        x, e = wa+(wb-wa)*t, .20 if i != 1 else .17
        with k.of(group=FRONT):
            star(k, f'star{i}', x, y, e, -.127, .1*i, ao=.055, flags=LIT)
        with k.at(0, 0, -.137, turn=180):
            star(k, None, -x, y, e, 0, -.1*i, flags=(rgb(232, 214, 60), rgb(232, 118, 176), rgb(124, 226, 112))[i])
    door_leaf(k, door, red, glass=(1.02, 1.92), left=q < 0, panels=1)
    hang_shut(k, 'nell', dx, 1.44)
    k.use('door', dx, 1.0, -.4)

    # ---- the shell: tiles to the shoulder, a green line, gloss paint, boards
    with k.papered('cafe_floor', 1.24, 0xFFFFFFFF, True):
        k.floor(x0, zb, x1, zf, 0, None)
    with k.papered('matchboard', .95, 0xFFFFFFFF, True):
        k.floor(x0, zb, x1, zf, h, None, up=False)
    line_ = ('gloss', rgb(52, 112, 82), SHINY)
    bands = [(1.50, ('cafe_tile', 1.2, 0xFFFFFFFF, True)), (1.58, line_), (h, ('gloss_primrose', 1.6, 0xFFFFFFFF, True))]
    for side, long in (('left', d), ('right', d), ('back', w)):
        with k.against(side):
            walling(k, long, bands)
    with k.against('front'):
        walling(k, w, bands, flip(holes), cream, .24)
    mouldings(k, w, d, h, ('gloss', rgb(222, 206, 160)), .09)
    # ---- the counter near the back, a passage beside it on the door's side
    cz = zb+2.10
    u1 = w/2-1.66                                           # where it ends; the flap follows, up since breakfast
    counter_nell(k, X, B, q, w, cz, u1, zb, h, r)
    pu = w/2-.98                                            # the thin wall of the passage
    with k.at(X(pu), 0, (cz-.62+zb)/2):
        long = (cz-.62)-zb
        for turn in (90, -90):
            with k.at(0, 0, 0, turn=turn):
                with k.at(0, 0, .04):
                    walling(k, long, bands)
        k.box(-.04, 0, long/2-.002, .04, h, long/2+.02, cream, 'bd', bevel=.008)
        k.solid(-.05, -long/2, .05, long/2+.02, 0, h, True)
    with k.against('back'):
        plain_door(k, X(w/2-.47), ('gloss', rgb(64, 104, 84), SHINY), .72, 2.0, frame_m=cream, panels_=1)
        frame(k, 'credit', X(w/2-.47), 1.52, .30, .175, BLACK, z=.02, border=.012)

    # ---- booths in three rows, all of them bolted down
    rows = max(1, int((d-1.27-2.10-.95)/1.545))
    z0 = zf-1.24
    pad = 1.545
    for i in range(rows):
        zc = z0-pad*(i+.5)-.0
        units = [(-w/2+.58, 1.10, i), (.34 if w > 5.5 else 9., 1.10, 10+i)]
        for u, wide, t in units:
            if u > 5:
                continue
            top_ = table_formica(k, X(u), zc, wide, .60, wall=u < -1.5, q=q)
            for turn in (0, 180):
                e = .745 if turn == 0 else -.745
                k.put('booth', X(u), 0, zc-e, turn)
                k.solid(X(u)-.55, min(zc-e, zc-e+(.42 if turn == 0 else -.42)), X(u)+.55, max(zc-e, zc-e+(.42 if turn == 0 else -.42)), 0, .9)
                for v in (-.285, .285):
                    side = X(1.) if u < -1.5 else (1 if v > 0 else -1)
                    way = (X(u)+side*.86, zc-math.copysign(.40, e))
                    k.seat('table', X(u)+v, zc-math.copysign(.50, e), turn, 'ActSitTalk' if r.random() < .3 else 'ActSit', .025, t, way,
                           cup=(X(u)+v+.10, top_+.002, zc-math.copysign(.16, e)))
            table_set(k, X(u), top_, zc, q, r, t)
    # by the door side: a shelf along the wall for one at a time, three stools
    zs = [zf-2.45-i*.72 for i in range(min(4, int((cz+1.0-zf+2.0)/-.72)+0))] if d > 7.5 else []
    if zs:
        with k.against(near):
            a_, b_ = sorted((along[near](zs[0]+.36), along[near](zs[-1]-.36)))
            with k.papered('formica_blue', .9, 0xFFFFFFFF, True):
                k.box(a_, .985, 0, b_, 1.02, .34, None, 'b')
            k.box(a_-.004, .983, .338, b_+.004, 1.022, .346, 'chrome', 'b', bevel=.002)
            for x in np.linspace(a_+.2, b_-.2, 4):
                k.tube([(x, .98, .30), (x, .74, .02)], .011, 'chrome', 6)
            k.solid(a_, 0, b_, .34, .8, 1.04)
            for i, z in enumerate(zs):
                x = along[near](z)
                k.put('stool_bolt', x, 0, .60)
                k.drum(x, .60, .17, 0, .7)
                k.seat('bar', x, .60, 180, 'ActSit', .275, 20, (x, 1.02), cup=(x+.10, 1.022, .20))
            m_ = (a_+b_)/2
            for x, n in ((m_-.7, 'sauce_tomato'), (m_-.58, 'sauce_brown'), (m_+.62, 'sugar'), (m_+.75, 'cruet')):
                k.put(n, x, 1.02, .09, r.random()*40)
            k.put('ash_foil', m_+.1, 1.02, .12)
            k.put('paper', m_-.22, 1.021, .18, 84)
            # over it: hooks with the morning's jackets and hats
            k.box(m_-1.0, 1.84, 0, m_+1.0, 1.92, .022, cream, 'b', bevel=.006)
            for i, (o, t) in enumerate(((-.86, 0), (-.62, 1), (-.16, 2), (.30, 0), (.80, 3))):
                k.tube([(m_+o, 1.88, .02), (m_+o, 1.87, .07), (m_+o, 1.91, .085)], .005, 'chrome', 5)
                if t != 2:
                    k.put('coat', m_+o, 1.88, .02, 0, scale=.72, tint=(rgb(220, 96, 24), rgb(44, 56, 84), 0, rgb(84, 92, 70))[t])
            for o, t in ((-.38, rgb(230, 200, 40)), (.06, rgb(240, 240, 236)), (.56, rgb(40, 90, 170))):
                with k.at(m_+o, 1.80, .10, tilt=62):
                    k.put('helmet', 0, 0, 0, 0, tint=t)
    # ---- the shelf in the window, where one drinks one's tea and watches the others be late
    la, lb = win.lo[0]+.0, win.hi[0]-.0
    with k.papered('formica_blue', .9, 0xFFFFFFFF, True):
        k.box(la, .985, zf-.30, lb, 1.02, zf+.01, None)
    k.box(la-.004, .983, zf-.306, lb+.004, 1.022, zf-.298, 'chrome', '', bevel=.002)
    for x in np.linspace(la+.3, lb-.3, 4):
        k.tube([(x, .98, zf-.26), (x, .74, zf-.01)], .011, 'chrome', 6)
    k.solid(la, zf-.30, lb, zf, .8, 1.04)
    n = 4 if lb-la > 3.4 else 3
    for i in range(n):
        x = la+(lb-la)*(i+.5)/n
        if i == n//2:                                       # hers
            k.use('nellseat', x, 1.0, zf-.62, 1.0)
            k.mark('ledge', x, 1.022, zf-.16)
        else:
            k.seat('bar', x, zf-.56, 0, 'ActSit', .275, 30+i, (x, zf-.98), cup=(x+.12, 1.022, zf-.16))
        k.put('stool_bolt', x, 0, zf-.56)
        k.drum(x, zf-.56, .17, 0, .7)
    k.put('ash_foil', la+(lb-la)*.36, 1.02, zf-.12)
    k.put('sugar', la+(lb-la)*.64, 1.02, zf-.09)
    k.put('sauce_brown', la+.12, 1.02, zf-.10)

    # ---- walls
    with k.against(far):
        for i, (n, z, y, a_, b_) in enumerate((('fight', zf-1.15, 1.72, .46, .672), ('team_1974', zf-2.75, 1.86, .60, .40), ('calendar_a', zf-3.95, 1.78, .30, .433), ('photo_ship2', zf-5.0, 1.88, .50, .35))):
            frame(k, n, along[far](z), y, a_, b_, BLACK if i % 2 else cream, border=.016, deep=.012)
    with k.against('front'):
        x = -dx+q*.72                                       # beside the door
        frame(k, 'open_card', x, 1.62, .24, .12, cream, border=.008, deep=.008)
    with k.against(near):
        frame(k, 'photo_ship0', along[near](zf-1.35), 1.90, .46, .322, cream, border=.016, deep=.012)
    k.put('gumball', X(w/2-.24), 0, zf-1.32, -90*q)
    k.drum(X(w/2-.24), zf-1.32, .15, 0, 1.1)
    k.put('mop', X(w/2-.20), 0, zb+.55, 200)
    k.drum(X(w/2-.20), zb+.55, .15, 0, 1.2)
    for i in range(4):                                      # trays the baker has not fetched
        k.put('bread_tray', X(-w/2+.25), .14*i, cz+.42, 90*q+r.uniform(-3, 3), tint=rgb(50, 90, 150) if i != 2 else rgb(150, 50, 40))
    k.solid(X(-w/2+.25)-.22, cz+.09, X(-w/2+.25)+.22, cz+.75, 0, .56)
    k.put('holdall', X(-w/2+.62), 0, z0-pad*1.5+.06, 90, tint=rgb(50, 70, 50))
    k.put('holdall', X(.55), 0, z0-pad*.5-.03, 84, tint=rgb(40, 44, 60))
    # where thirty-five years of boots have gone: in at the door, along, and to the counter
    from shapely.geometry import LineString
    from shapely.geometry import box as area
    room = area(x0+.02, zb+.02, x1-.02, zf-.02)
    path = LineString([(dx, zf), (dx-q*.1, zf-1.4), (X(w/2-1.45), cz+1.4), (X(w/2-1.3), cz+.5), (X(-w/2+1.0), cz+.45)])
    blob(path.buffer(.50).intersection(room), k, .001, 'cafe_worn', 1.24, 3)
    blob(LineString([(X(-.62), zf-1.0), (X(-.62), cz+.5)]).buffer(.34).intersection(room), k, .002, 'cafe_worn', 1.24, 4)
    blob(path.buffer(.26).intersection(room), k, .003, 'cafe_bare', 1.24, 5)
    # a pipe goes along the ceiling and sweats
    k.tube([(X(-w/2+.10), h-.16, zf-.02), (X(-w/2+.10), h-.16, zb+.9), (X(-w/2+.10), 1.6, zb+.9)], .035, ('gloss', rgb(214, 196, 150), SHINY), 9)
    # ---- light: four strips, one of them dead since January
    ty = min(h-.42, 2.86)
    for u, z, dead in ((-w*.24, zf-1.9, False), (w*.17, zf-1.9, True), (-w*.24, zf-4.6, False), (w*.17, zf-4.6, False)):
        tube(k, X(u), ty, max(z, cz+1.1), 1.7, 90, dead)
    k.boundary([(dx-.42, dx+.42)])
    k.tread((0, 0, zf+.35), (0, 0, zb), w/2)
    k.marks.update(eye=(0., 1.6, zf-d*.4), name="Nell's Cafe", height=h)
    mend_ways(k)


def table_formica(k, x, z, wide, deep, wall, q):
    """A table on one steel leg, bolted; its top with little boomerangs and a metal edge."""
    y = .735
    with k.papered('formica_blue', .9, 0xFFFFFFFF, True):
        k.box(x-wide/2, y-.03, z-deep/2, x+wide/2, y, z+deep/2, None, '')
    t = .005
    k.boxes([(x-wide/2-t, y-.032, z-deep/2-t, x+wide/2+t, y+.001, z-deep/2), (x-wide/2-t, y-.032, z+deep/2, x+wide/2+t, y+.001, z+deep/2+t),
             (x-wide/2-t, y-.032, z-deep/2, x-wide/2, y+.001, z+deep/2), (x+wide/2, y-.032, z-deep/2, x+wide/2+t, y+.001, z+deep/2)], 'chrome')
    k.lathe([(.15, 0), (.155, .008), (.14, .018), (.045, .028), (.036, .05), (.036, y-.06), (.10, y-.03)], 14, 'chrome', (x, 0, z), cap=False)
    k.solid(x-wide/2, z-deep/2, x+wide/2, z+deep/2, 0, y)
    return y


def table_set(k, x, y, z, q, r, t):
    """What stands on every table, and what the last ones left on some."""
    e = -q*.42 if t < 10 else -.05
    for i, n in enumerate(('sauce_tomato', 'sauce_brown', 'sugar', 'cruet')):
        k.put(n, x+e+(.0, .10, .045, -.03)[i]*(1 if t < 10 else 1.2), y, z+(.05, .01, -.07, -.11)[i]+r.uniform(-.01, .01), r.random()*50)
    k.put('ash_foil', x+(e*.3 if t < 10 else .16), y, z+r.uniform(-.05, .05))
    if t in (1, 12):
        k.put('plate_done', x+q*.22, y, z+.14, r.uniform(-20, 20))
        k.put('nell_mug0', x+q*.38, y, z+.02, 140)
    if t == 10:
        k.put('paper', x+.30, y+.0005, z-.12, 12)


def counter_nell(k, X, B, q, w, cz, u1, zb, h, r):
    """Counter, urn, griddle, and everything Nell can reach without turning round."""
    red, cream = ('gloss', rgb(168, 32, 30), SHINY), ('gloss', rgb(236, 226, 194), SHINY)
    a, b, top, deep = -w/2, u1, .96, .60
    zi = cz-deep
    B(a, .10, zi+.02, b, top-.04, cz, cream, 'db')
    B(a, 0, zi+.04, b, .10, cz-.05, BLACK, 'db')
    n = max(3, round((b-a)/.62))
    for i in range(n):                                      # panels of red and cream, strips of chrome
        p, s_ = a+(b-a)*i/n, a+(b-a)*(i+1)/n
        B(p+.02, .14, cz, s_-.02, top-.10, cz+.014, red if i % 2 == 0 else cream, 'b', .006)
    for y in (.12, top-.08, top-.055):
        B(a, y-.007, cz, b, y+.007, cz+.022, 'chrome', 'b')
    x0_, x1_ = sorted((X(a), X(b)))
    with k.papered('formica_blue', .9, 0xFFFFFFFF, True):
        k.box(x0_, top-.04, zi-.03, x1_, top, cz+.05, None, '')
    B(a, top-.042, cz+.05, b, top+.002, cz+.058, 'chrome', 'b')
    k.solid(x0_, zi, x1_, cz+.05, 0, top)
    # the flap
    p = X(w/2-1.035)
    with k.at(p, top, cz-.30, turn=0, roll=4*q):
        with k.papered('formica_blue', .9, 0xFFFFFFFF, True):
            k.box(-.016, 0, -.27, .016, .60, .27, None, '')
        k.box(-.018, .59, -.275, .018, .604, .275, 'chrome', '')
    k.box(p-.03, 0, cz-.60, p+.03, top, cz+.02, cream, 'd', bevel=.006)
    with k.at(X((a+b)/2+.10), top, cz-.20):                 # the case with the buns, a plastic dome of rock cakes
        k.put('buns', 0, 0, 0)
    k.solid(X((a+b)/2+.10)-.55, cz-.41, X((a+b)/2+.10)+.55, cz+.01, top, top+.45)
    tu = b-.30                                              # the till
    B(tu-.19, top, cz-.46, tu+.19, top+.13, cz-.10, ('gloss', rgb(120, 116, 104)), 'd', .01)
    with k.at(X(tu), top+.13, cz-.32, turn=180, tilt=-30):
        k.box(-.17, -.01, -.08, .17, .02, .13, ('gloss', rgb(96, 92, 84)), 'd')
        k.lying('till', -.15, -.06, .15, .11, .0215)
    k.box(X(tu)-.09, top+.13, cz-.17, X(tu)+.09, top+.23, cz-.11, ('gloss', rgb(70, 66, 62)), 'd', bevel=.006)
    shine(k, 'till_sum', X(tu)-.08, top+.145, X(tu)+.08, top+.215, cz-.109, .16)
    k.put('urn', X(a+.42), top, cz-.30, 0)                  # the urn where everybody can see it
    k.drum(X(a+.42), cz-.30, .18, top, top+.55)
    for i in range(9):                                      # mugs upside down beside it, in two storeys
        with k.at(X(a+.72+.095*(i % 5)+(.047 if i > 4 else 0)), top+.101+(.101 if i > 4 else 0), cz-.42, roll=180):
            k.put('nell_mug0', 0, 0, 0, r.random()*360)
    k.put('tea_pot', X(a+.78), top, cz-.16, 20)
    k.put('cloth_bar', X(b-.75), top, cz-.44, 12, tint=rgb(150, 170, 160))
    k.use('tea', X((a+b)/2-.75), 1.0, cz+.15, 1.25)
    k.mark('keeper_oldwoman', 0, 0, 0)
    k.mark('teacup', X((a+b)/2-.72), top, cz-.12)
    k.mark('urn', X(a+.42), top+.1, cz-.06)
    for i, u in enumerate(((a+b)/2-.55, b-.45)):
        k.seat('serve', X(u), zi-.34, 0, 'ActStand')
    k.seat('queue', X(b-.45), cz+.42, 180, 'ActWait')
    k.seat('queue', X(b+.10), cz+.98, 200, 'ActWait')
    # ---- against the back wall
    with k.against('back'):
        c0, c1 = sorted((X(a), X(w/2-1.02)))
        steel = ('chrome', rgb(200, 200, 200))
        k.box(c0, .10, 0, c1, .88, .60, ('gloss', rgb(206, 208, 206)), 'bd')
        k.box(c0, 0, 0, c1, .10, .54, BLACK, 'bd')
        k.box(c0, .88, 0, c1, .92, .64, steel, 'b', bevel=.008)
        k.box(c0, .92, 0, c1, 1.0, .02, steel, 'b')
        for x in np.arange(c0+.62, c1-.2, .62):
            k.box(x-.004, .14, .60, x+.004, .86, .602, BLACK, 'b')
            k.box(x-.13, .76, .60, x-.05, .78, .625, 'chrome', 'b')
        k.solid(c0, 0, c1, .64, 0, .95)
        gx = X(a+1.45)                                      # the griddle under its hood
        k.box(gx-.45, .92, .06, gx+.45, 1.02, .60, ('gloss', rgb(40, 40, 42), SHINY), 'd', bevel=.008)
        k.box(gx-.43, 1.02, .08, gx+.43, 1.024, .56, ('steel', rgb(70, 66, 62)), 'd')
        for i in range(4):
            k.box(gx-.32+i*.2, .955, .60, gx-.28+i*.2, .985, .622, BLACK, 'b')
        rr = Random(9)
        for i in range(4):                                  # eggs
            x, z = gx-.32+i*.10, .22+rr.uniform(-.04, .04)
            k.lathe([(.040, 1.0245), (.036, 1.0275), (0, 1.0285)], 12, ('gloss', rgb(246, 244, 236), SHINY), (x, 0, z), cap=False)
            k.lathe([(.014, 1.028), (.011, 1.036), (0, 1.040)], 10, ('gloss', rgb(240, 160, 30), SHINY), (x, 0, z), cap=False)
        for i in range(6):                                  # bacon, sausages
            with k.at(gx+.12+(i % 3)*.055, 1.026, .20+(i//3)*.17, turn=rr.uniform(-12, 12)):
                g = np.array([[(xx, .003+.004*math.sin(j*2.2+i), -.07+.14*j/7) for xx in (-.018, .018)] for j in range(8)])
                k.sheet(g, ('gloss', rgb(168, 62, 48), SHINY), flip=True, two=True)
        for i in range(5):
            with k.at(gx-.34+i*.055, 1.036, .42, turn=rr.uniform(-8, 8)):
                k.tube([(0, 0, -.05), (0, .003, 0), (0, 0, .05)], [.010, .012, .010], ('gloss', rgb(140, 70, 34), SHINY), 7)
        hy = 1.92
        k.box(gx-.62, hy, 0, gx+.62, hy+.12, .72, steel, 'bu', bevel=.006)
        k.quads([[(gx-.62, hy+.12, .72), (gx+.62, hy+.12, .72), (gx+.28, hy+.55, .34), (gx-.28, hy+.55, .34)], [(gx+.62, hy+.12, .72), (gx+.62, hy+.12, 0), (gx+.28, hy+.55, 0), (gx+.28, hy+.55, .34)],
                 [(gx-.62, hy+.12, 0), (gx-.62, hy+.12, .72), (gx-.28, hy+.55, .34), (gx-.28, hy+.55, 0)]], steel)
        k.box(gx-.28, hy+.55, 0, gx+.28, h, .34, steel, 'bud')
        k.lamp(gx, hy-.04, .40, warm(.75), .06, (0, -1, 0), -.1, .6)
        k.box(gx-.16, hy-.012, .34, gx+.16, hy-.001, .46, ('stucco', rgb(255, 222, 160), LIT), 'u', ao=.25)
        ex = X(a+.52)                                       # a cooler with a planet on it
        k.box(ex-.42, 0, 0, ex+.42, 1.92, .66, ('gloss', rgb(18, 34, 96), SHINY), 'bd', bevel=.012)
        shine(k, 'fridge_orbit', ex-.36, .20, ex+.36, 1.575, .662, .05)
        k.box(ex-.38, .16, .66, ex+.38, .20, .68, 'chrome', 'b')
        k.box(ex+.36, .7, .66, ex+.385, 1.2, .70, 'chrome', 'b', bevel=.006)
        shine(k, 'orbit', ex-.14, 1.60, ex+.14, 1.88, .664, .08)
        k.lamp(ex, 1.1, .95, (.16, .20, .22), .25, (0, 0, 1), -.3, .5)
        k.solid(ex-.42, 0, ex+.42, .68, 0, 1.9)
        kx = X(a+2.55)                                      # shelves with tins, bread, plates
        lo, hi = sorted((X(a+2.15), X(w/2-1.05)))
        for y in (1.42, 1.78):
            shelf(k, lo, hi, y, ('gloss', rgb(236, 226, 194)), .24, .022)
        x = lo+.12
        while x < hi-.10:
            k.put('tin_big', x, 1.42, .13, r.random()*360, tint=r.choice((rgb(190, 60, 40), rgb(60, 110, 70), rgb(230, 160, 50), rgb(60, 90, 150))))
            x += .175
        for i in range(3):
            k.put('loaf', lo+.14+i*.15, 1.78, .13, r.uniform(-8, 8))
        for i in range(7):
            k.put('plate', hi-.28, 1.78+i*.014, .13, r.random()*90, tint=rgb(240, 238, 230))
        k.put('radio', hi-.62, 1.78, .12, 6)
        k.mark('radio', hi-.62, 1.86, .15)
        for i in range(8):                                  # mugs on hooks under the shelf
            x = lo+.10+i*(hi-lo-.2)/7
            if i != 5:
                with k.at(x, 1.375, .13, roll=96):
                    k.put('nell_mug0', -.065, -.045, 0, 90)
        k.put('loaf', kx, .92, .30, 24)
        k.put('sauce_tomato', kx+.2, .92, .40)
        k.put('tea_pot', kx-.35, .92, .30, 160)
        k.put('cloth_bar', gx+.62, .925, .34, 30, tint=rgb(190, 90, 80))
        # the board: everything she cooks
        m0, m1 = sorted((X(a+1.95 if w > 5 else a+1.9), X(w/2-1.06)))
        wide = min(m1-m0, 2.05)
        mm = (m0+m1)/2
        k.picture('menu_nell', mm-wide/2, 2.20, mm+wide/2, 2.20+wide*288/768, .012)
        k.lamp(mm, 2.95, .75, tuple(v*.6 for v in TUBE), .10, (0, -.45, -.89), -.1, .6)
        k.lamp(mm-.5, h-.52, .95, tuple(v*.62 for v in TUBE), .10)
        k.lamp(mm+.3, h-.52, .95, tuple(v*.62 for v in TUBE), .10)
        with k.at(mm-.1, 0, .95):
            k.put('tube_light', 0, h-.42, 0)
            for o in (-.5, .5):
                k.tube([(o, h-.42, 0), (o, h, 0)], .004, ('gloss', rgb(150, 150, 150)), 4, cap=False)


# ==================================================================================================== the Golden Fry
def sunburst(k, x0, y0, x1, y1, z, m1, m2, n=22, cx=None, r=.10, m3=None):
    """Rays of two enamels out of the middle of the lower edge, as on every range of 1936."""
    cx = (x0+x1)/2 if cx is None else cx

    def edge(a):
        dx, dy = math.cos(a), math.sin(a)
        t = min([(x1-cx)/dx if dx > 1e-6 else 1e9, (x0-cx)/dx if dx < -1e-6 else 1e9, (y1-y0)/dy if dy > 1e-6 else 1e9])
        return cx+dx*t, y0+dy*t
    for i in range(n):
        a, b = math.pi*i/n, math.pi*(i+1)/n
        p = [(cx, y0, z), (*edge(a), z)]
        for c in ((x1, y1), (x0, y1)):
            t = math.atan2(c[1]-y0, c[0]-cx)
            if a+1e-6 < t < b-1e-6:
                p.append((*c, z))
        k.poly(p+[(*edge(b), z)], m1 if i % 2 else m2)
    if m3:
        k.poly([(cx+r*math.cos(t), y0+r*math.sin(t), z+.004) for t in np.linspace(0, math.pi, 13)], m3)


def golden_fry(k):
    """Sea-green glass and white tiles, a range like a wireless set, a trawler over the tables; vinegar in the grouting."""
    s = k.site
    r = Random(31)
    w, d, h = s.w, s.d, min(s.h, 3.15)
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    c = WALL+d/2
    q = 1 if s.door <= .3 else -1                           # the range is on this side
    fry, wall = ('right', 'left') if q > 0 else ('left', 'right')
    along = {'right': lambda z: z+c, 'left': lambda z: -(z+c)}

    def X(u):
        return q*u

    def B(u0, y0, z0, u1, y1, z1, m, skip='', bevel=0., ao=1.):
        a, b = sorted((q*u0, q*u1))
        k.box(a, y0, z0, b, y1, z1, m, skip, bevel, ao)

    # ---- the front
    green, cream = ('gloss', rgb(26, 78, 70), SHINY), ('gloss', rgb(238, 232, 210), SHINY)
    dx = float(np.clip(s.door, x0+.62, x1-.62))
    door = hole(dx-.47, 0, dx+.47, 2.12)
    fan = hole(dx-.47, 2.20, dx+.47, 2.74)
    wins = [hole(a, .78, b, 2.74) for a, b in ((x0+.14, dx-.47-.20), (dx+.47+.20, x1-.14)) if b-a > .55]
    holes = [door, fan]+wins
    vit = ('vitrolite', .80, 0xFFFFFFFF, True)
    with k.papered(*vit):
        front_wall(k, holes, None)
    top = s.head
    with k.of(group=FRONT):
        fy0, fy1 = 2.94, min(3.70, top-.20)
        k.box(s.left, fy0, 0, s.right, fy1, .08, green, 'b', bevel=.012)
        wide = min((fy1-fy0-.03)*8, s.right-s.left-.25)
        tall, mid = wide/8, (s.left+s.right)/2
        k.picture('fascia_fry', mid-wide/2, (fy0+fy1-tall)/2, mid+wide/2, (fy0+fy1+tall)/2, .082)
        for y0, y1, z in ((fy1, fy1+.05, .13), (fy1+.05, fy1+.09, .17), (fy0-.07, fy0-.035, .11), (fy0-.035, fy0, .14)):
            k.box(s.left, y0, 0, s.right, y1, z, 'chrome' if z in (.17, .14) else cream, 'b', bevel=.01)
        for y in (.42, .50, .58):                           # three speed lines
            for v in wins:
                k.box(v.lo[0]-.10, y, 0, v.hi[0]+.10, y+.022, .018, 'chrome', 'b')
        for a, b in ((s.left, door.lo[0]-.02), (door.hi[0]+.02, s.right)):
            k.box(a, s.foot, 0, b, .12, .05, BLACK, 'b')
        for v in wins:
            k.box(v.lo[0]-.04, .72, 0, v.hi[0]+.04, .78, .07, 'chrome', 'b', bevel=.012)
        for i in range(3):
            x = mid+(i-1)*wide*.33
            k.tube([(x, fy1+.06, .15), (x, fy1+.16, .36), (x, fy1+.10, .56)], .012, 'chrome', 6)
            k.lathe([(.075, -.04), (.055, .02), (.02, .05)], 12, green, (x, fy1+.08, .56), cap=False)
            k.lathe([(0, -.03), (.055, -.034)], 12, ('stucco', rgb(255, 230, 180), LIT), (x, fy1+.08, .56), ao=.4, cap=False)
            k.lamp(x, fy1+.02, .56, warm(1.25), .05, (0, -.84, -.54), -.15, .7)
    door_frame(k, door, green, step='sandstone')
    steps_out(k, door)
    glazed(k, fan, green, cols=1, z=-.12, clear=.8)
    for v in wins:
        glazed(k, v, green, cols=max(1, round(v.w/1.1)), z=-.13, bar=.045, rim=.05, transoms=(2.30,), board=('gloss', rgb(238, 232, 210)), clear=.84)
    v = wins[0] if q > 0 else wins[-1]                      # a fish of glass tube, over the tables
    fx, fy = (v.lo[0]+v.hi[0])/2, 1.94
    body = [(fx+.30*math.cos(t), fy+.115*math.sin(t)*(1+.12*math.cos(t))) for t in np.linspace(.32, math.tau-.32, 25)]
    body = [(fx+.52, fy+.13)]+body+[(fx+.52, fy-.13), (fx+.45, fy), (fx+.52, fy+.13)]
    with k.of(shade=False):
        k.tube([(x, y, -.20) for x, y in body], .010, ('stucco', rgb(255, 104, 16), LIT), 6, ao=.19)
        k.tube([(fx-.19+.012*math.cos(t), fy+.03+.012*math.sin(t), -.20) for t in np.linspace(0, math.tau, 9)], .005, ('stucco', rgb(120, 230, 255), LIT), 5, ao=.26)
        for i in range(3):
            k.tube([(fx-.16+.16*i+.09*math.sin(t), fy-.25+.018*math.cos(t*2), -.20) for t in np.linspace(-1.5, 1.5, 7)], .005, ('stucco', rgb(120, 230, 255), LIT), 5, ao=.26)
    for x in (fx-.25, fx+.40):
        k.tube([(x, fy+.10, -.20), (x, 2.70, -.20)], .003, BLACK, 4, cap=False)
    k.lamp(fx, fy, -.30, (.34, .20, .10), .15)
    door_leaf(k, door, green, glass=(.98, 1.94), left=q > 0, panels=1)
    k.use('door', dx, 1.0, -.4)

    # ---- the shell: tiles up to where a hand gets, sea-green lines, cream over them
    with k.papered('quarry', .92, rgb(255, 246, 238), True):
        k.floor(x0, zb, x1, zf, 0, None)
    with k.papered('cream_fat', 2.6, rgb(255, 252, 240), True):
        k.floor(x0, zb, x1, zf, h, None, up=False)
    sea = ('gloss', rgb(92, 158, 142), SHINY)
    tiles = ('fry_tile', .88, 0xFFFFFFFF, True)
    bands = [(.16, ('gloss', rgb(40, 52, 50), SHINY)), (1.05, tiles), (1.10, sea), (1.13, tiles), (1.16, sea), (2.36, tiles), (2.43, sea), (h, ('cream_fat', 2.2, rgb(255, 240, 206), True))]
    for side, long in (('left', d), ('right', d), ('back', w)):
        with k.against(side):
            walling(k, long, bands)
    with k.against('front'):
        walling(k, w, bands, flip(holes), cream, .24)
    mouldings(k, w, d, h, ('gloss', rgb(240, 234, 214)), .08)

    # ---- the range
    ra, rb = w/2-1.80, w/2-.98                              # from the customers' side to the fryer's
    z0, z1 = zf-.95, max(zb+2.0, zf-5.75)                   # its ends
    zc = z0-1.30                                            # up to here one is served
    the_range(k, X, B, q, ra, rb, z0, zc, z1, h, r)
    # ---- a rail to queue by
    ru = ra-.80
    k.tube([(X(ru), 0, zc-.55), (X(ru), .90, zc-.55), (X(ru), .94, zc-.60), (X(ru), .94, z1+.45), (X(ru), .90, z1+.40), (X(ru), 0, z1+.40)], .021, 'chrome', 10)
    k.tube([(X(ru), .50, zc-.55), (X(ru), .50, z1+.40)], .015, 'chrome', 8)
    for z in (zc-.55, (zc+z1)/2, z1+.40):
        k.lathe([(.055, 0), (.055, .008), (.024, .016)], 12, 'chrome', (X(ru), 0, z), cap=False)
        k.tube([(X(ru), 0, z), (X(ru), .94, z)], .019, 'chrome', 8)
    k.solid(X(ru)-.03, z1+.38, X(ru)+.03, zc-.53, 0, .95)
    for i, (z, a_) in enumerate(((zc+.25, 'ActWait'), (zc-.45, 'ActStand'), (zc-1.15, 'ActTalk'), (zc-1.85, 'ActWait'))):
        if z > z1+.3:
            k.seat('queue', X(ra-.40), z, 90*q if i == 0 else 8*q, a_)
    k.seat('stand', X(ru-.42), z1+.9, 100*q, 'ActRead')

    # ---- two tables under the trawler
    tw = min(1.0, w/2+ru-.75)
    for i, z in enumerate((zf-1.25, zf-3.25)):
        u = -w/2+tw/2+.02
        top_ = .74
        with k.papered('vitrolite', 1.6, rgb(255, 255, 250), True):
            k.box(X(u)-tw/2, top_-.028, z-.31, X(u)+tw/2, top_, z+.31, None, '')
        k.boxes([(X(u)-tw/2-.004, top_-.03, z-.314, X(u)+tw/2+.004, top_+.001, z-.31), (X(u)-tw/2-.004, top_-.03, z+.31, X(u)+tw/2+.004, top_+.001, z+.314)], 'chrome')
        e = X(u+tw/2)
        k.box(min(e, e+q*.004), top_-.03, z-.314, max(e, e+q*.004), top_+.001, z+.314, 'chrome')
        k.lathe([(.17, 0), (.175, .008), (.16, .02), (.045, .032), (.034, .06), (.034, top_-.06), (.10, top_-.028)], 14, 'chrome', (X(u+.05), 0, z), cap=False)
        k.solid(X(u)-tw/2, z-.31, X(u)+tw/2, z+.31, 0, top_)
        for sz in (-1, 1):
            for v in (-tw*.24, tw*.24):
                px, pz = X(u+v), z+sz*.58
                k.put('chair_stack', px, 0, pz, 180 if sz > 0 else 0, tint=rgb(70, 140, 126) if (i+sz+(v > 0)) % 3 else rgb(226, 150, 50))
                k.drum(px, pz, .19, 0, .46)
                k.seat('table', px, pz, 180 if sz > 0 else 0, 'ActSit', .015, i, (X(-w/2+tw+.42), pz), cup=None)
        k.put('vinegar', X(u-tw*.36), top_, z-.10, r.random()*90)
        k.put('salt_big', X(u-tw*.36), top_, z+.02, r.random()*90, scale=.72)
        k.put('sauce_tomato', X(u-tw*.36), top_, z+.13)
        k.put('ash_foil', X(u-.05), top_, z+.12)
        if i == 0:
            k.put('chips_0', X(u+.18), top_, z-.10, 24)
            k.put('can', X(u+.32), top_, z+.08, 0, tint=rgb(206, 40, 36))
        else:
            k.put('paper', X(u+.12), top_+.0005, z+.02, 100)
    with k.against(wall):
        m_ = along[wall](zf-2.25)
        wide = min(1.95, d*.27)
        k.plate(rect(m_, 1.24, wide+.10, wide*.625+.10), [rect(m_, 1.29, wide, wide*.625)], 0, .018, sea, edge=True)
        k.picture('trawler', m_-wide/2, 1.29, m_+wide/2, 1.29+wide*.625, .008)
        frame(k, 'fryer', m_+q*(wide/2+.42), 1.78, .30, .38, BLACK, border=.018)
        frame(k, 'peas', m_-q*(wide/2+.40), 1.72, .30, .20, BLACK, border=.004, deep=.004)
        # the tank, at the end of the wall where the queue can see it and it the queue
        t_ = along[wall](min(zf-5.0, zf-d*.62))
        k.box(t_-.50, 0, .02, t_+.50, .82, .44, green, 'bd', bevel=.01)
        for sx in (-1, 1):
            k.box(t_+sx*.25-.21, .10, .44, t_+sx*.25+.21, .74, .452, green, 'b', bevel=.008)
            k.box(t_+sx*.06-.01, .40, .452, t_+sx*.06+.01, .50, .47, 'chrome', 'b')
        k.put('tank', t_, .82, .23)
        k.mark('tank', t_, .82, .23)
        k.lamp(t_, 1.18, .46, (.14, .30, .32), .20, (0, -.2, 1), -.5, .5)
        k.lamp(t_, 1.40, .12, (.10, .20, .22), .20)
        k.solid(t_-.50, 0, t_+.50, .46, 0, 1.36)
        k.seat('browse', t_-.1, .88, 180, 'ActBrowse')
        frame(k, 'poster_friday', t_-q*.92, 1.70, .42, .60, cream, border=.004, deep=.004)
    # ---- the back: prices, the door to where the potatoes are, strips of plastic in it
    with k.against('back'):
        pm = X(-w/2+1.40)
        pw = min(1.90, w*.36)
        k.box(pm-pw/2-.05, 1.42, 0, pm+pw/2+.05, 1.42+pw*320/448+.10, .05, 'chrome', 'b', bevel=.01)
        k.picture('prices', pm-pw/2, 1.47, pm+pw/2, 1.47+pw*320/448, .052)
        k.box(pm-pw/2, 1.47+pw*320/448+.07, .05, pm+pw/2, 1.47+pw*320/448+.12, .20, 'chrome', 'b', bevel=.01)
        k.box(pm-pw/2+.1, 1.47+pw*320/448+.062, .09, pm+pw/2-.1, 1.47+pw*320/448+.071, .16, ('stucco', rgb(230, 250, 244), LIT), 'u', ao=.20)
        for o in (-.45, .45):
            k.lamp(pm+o, 1.47+pw*320/448+.03, .22, tuple(v*.40 for v in TUBE), .08, (0, -.92, -.38), -.05, .6)
        for i, o in enumerate((-.62, -.16, .30)):
            k.put('sack', pm+o, 0, .28, i*70)
            k.drum(pm+o, .28, .21, 0, .6)
        px = X(ra-.55 if w > 5 else ra-.45)
        k.box(px-.52, 0, 0, px-.42, 2.10, .04, cream, 'bd', bevel=.006)
        k.box(px+.42, 0, 0, px+.52, 2.10, .04, cream, 'bd', bevel=.006)
        k.box(px-.52, 2.10, 0, px+.52, 2.20, .04, cream, 'b', bevel=.006)
        k.rect(px-.42, 0, px+.42, 2.10, .002, ('stucco', rgb(46, 56, 54)))
        for i in range(9):
            x = px-.42+.84*(i+.5)/9
            g = np.array([[(x+o, y, .022+.012*(i % 2)+.008*math.sin(i*2+y*2)) for y in (.03, .8, 1.5, 2.10)] for o in (-.052, 0, .052)])
            k.sheet(g, ('gloss', rgb(150, 178, 164) if i % 2 else rgb(116, 146, 134), SHINY), two=False)
    with k.against(fry):                                    # what the fryer reaches behind him for
        lo, hi = sorted((along[fry](z0-.75), along[fry](z1+.35)))
        for y in (1.42, 1.80):
            shelf(k, lo, hi, y, ('gloss', rgb(238, 232, 210)), .20, .022)
        cans = (rgb(206, 40, 36), rgb(240, 130, 30), rgb(60, 150, 70), rgb(250, 220, 70))
        x, i = lo+.06, 0
        while x < lo+(hi-lo)*.52:
            for j in range(2):
                k.put('can', x, 1.42+.119*j, .12, r.random()*360, tint=cans[(i//4) % 4])
            x, i = x+.070, i+1
        x += .10
        for n in ('eggs', 'eggs', 'tin_big', 'tin_big', 'tin_big'):
            if x < hi-.1:
                k.put(n, x, 1.42, .11, r.random()*360, tint=rgb(226, 180, 50))
                x += .17
        x = lo+.14
        while x < hi-.14:
            t = r.choice(('tin_big', 'trays', 'trays', 'sauce_brown', None))
            if t:
                k.put(t, x, 1.80, .11, r.uniform(-8, 8), tint=r.choice((rgb(60, 110, 70), rgb(190, 60, 40))))
            x += .24
        mm = (lo+hi)/2
        with k.at(mm+.55, 2.62, .004, tilt=90):              # a clock that has fat on its glass
            k.lathe([(.15, 0), (.155, .03), (.14, .04), (.136, .032)], 24, sea, cap=False)
            k.lathe([(.137, .030), (0, .031)], 24, ('stucco', rgb(240, 236, 220)), cap=False)
        for a, l in ((-40, .07), (150, .10)):
            with k.at(mm+.55, 2.62, .040, roll=a):
                k.box(-.004, 0, 0, .004, l, .002, BLACK)
    B(rb+.12, .004, z1+.2, w/2-.06, .010, z1+1.7, ('stucco', rgb(176, 140, 96)), 'd')          # cardboard to stand on
    B(rb+.10, .004, z1+1.8, w/2-.10, .009, z0-.55, ('stucco', rgb(166, 130, 86)), 'd')
    k.put('bin', X(-w/2+.26), 0, zf-.30, 0)
    k.drum(X(-w/2+.26), zf-.30, .17, 0, .7)
    # ---- light
    for u, z in ((-w*.22, zf-1.7), (-w*.22, zf-4.6), (w*.10, zf-3.1), (w/2-.55, zf-2.4), (w/2-.55, zf-4.9), (0., zb+.9)):
        if z < zb+.5:
            continue
        with k.at(X(u), h, z, turn=90):
            k.box(-.62, -.075, -.11, .62, 0, .11, ('gloss', rgb(240, 240, 232)), 'u', bevel=.01)
            k.box(-.60, -.095, -.09, .60, -.07, .09, ('stucco', rgb(236, 250, 240), LIT), 'u', ao=.13)
            for o in (-.38, .38):
                k.lamp(o, -.17, 0, tuple(v*.62 for v in TUBE), .12, (0, -1, 0), -.45, .3)
    k.mark('keeper_man', 0, 0, 0)
    k.boundary([(dx-.42, dx+.42)])
    k.tread((0, 0, zf+.35), (0, 0, zb), w/2)
    k.marks.update(eye=(X(-.4), 1.6, zf-d*.45), name='Golden Fry', height=h)
    mend_ways(k)


def the_range(k, X, B, q, ra, rb, z0, zc, z1, h, r):
    """Cream and sea-green enamel, chrome fins, a sunburst; hot glass above, three pans behind, a hood with neon on it."""
    enamel, sea, dark = ('gloss', rgb(240, 234, 214), SHINY), ('gloss', rgb(92, 158, 142), SHINY), ('gloss', rgb(26, 78, 70), SHINY)
    steel = ('chrome', rgb(204, 206, 206))
    long, mid = z0-z1, (z0+z1)/2
    turn = -90*q
    # ---- its lower half, seen by the customers: the frame's x runs along it
    with k.at(X(ra), 0, mid, turn=turn):
        k.box(-long/2, 0, -(rb-ra)+.04, long/2, .10, -.05, BLACK, 'ud')
        n = max(3, round(long/1.18))
        for i in range(n):
            a, b = -long/2+long*i/n, -long/2+long*(i+1)/n
            k.box(a, .10, -.20, b, 1.0, 0, enamel, 'bud')
            if (i == n//2) or n < 4 and i == 1:
                sunburst(k, a+.05, .16, b-.05, .94, .004, sea, enamel, 26, r=.12, m3=('gilt', 0xFFFFFFFF))
            else:
                k.box(a+.05, .16, 0, b-.05, .94, .010, sea, 'b', bevel=.006)
                k.box(a+.14, .25, .010, b-.14, .85, .016, enamel, 'b', bevel=.006)
                for j in range(3):
                    k.box(a+.14, .50+j*.05, .016, b-.14, .52+j*.05, .026, 'chrome', 'b')
            for x in (a, b):
                for o in (-.018, 0, .018):
                    k.box(x+o-.005, .10, 0, x+o+.005, 1.0, .030, 'chrome', 'b')
        for y in (.13, .97):
            k.box(-long/2, y-.012, 0, long/2, y+.012, .034, 'chrome', 'b', bevel=.004)
        k.box(-long/2-.01, 1.0, -.34, long/2+.01, 1.035, .06, steel, '', bevel=.010)                              # the ledge
    # the working top: steel, with pans let into it from zc on
    B(ra+.02, .10, z1, rb, .90, z0, steel, 'dl')
    B(ra+.30, .90, zc, rb, .93, z0, steel, 'd')
    pans = 3
    lz = (zc-z1)/pans
    for i in range(pans):
        a, b = zc-lz*i-.07, zc-lz*(i+1)+.07
        B(ra+.40, .905, b, rb-.08, .915, a, ('gloss', rgb(120, 78, 26), SHINY), 'd')                               # the fat
        for u0, u1, za, zb_ in ((ra+.34, ra+.40, b-.06, a+.06), (rb-.08, rb, b-.06, a+.06), (ra+.34, rb, a, a+.07), (ra+.34, rb, b-.07, b)):
            B(u0, .90, za, u1, .94, zb_, steel, 'd')
        for j in range(26):                                 # and what is in it
            u, z = r.uniform(ra+.44, rb-.12), r.uniform(b+.05, a-.05)
            with k.at(X(u), .917, z, turn=r.random()*180):
                k.box(-.006, -.004, -.034, .006, .005, .034, ('stucco', rgb(232, 184, 90)), 'd')
        with k.at(X(rb), 0, (a+b)/2, turn=90*q):
            k.box(-.30, .30, 0, .30, .70, .012, steel, 'b', bevel=.004)
            with k.at(0, .80, .0, tilt=90):
                k.lathe([(.045, 0), (.045, .014), (.038, .016), (0, .016)], 16, enamel, cap=False)
            for o in (-.22, .22):
                with k.at(o, .80, 0, tilt=90):
                    k.lathe([(.022, 0), (.020, .025), (0, .026)], 10, ('gloss', rgb(150, 30, 28)), cap=False)
    # ---- hot glass from zc to the end
    bays = max(2, round((zc-z1)/1.05))
    e = (zc-z1)/bays
    for i in range(bays):
        z = zc-e*(i+.5)
        with k.at(X(ra+.17), 1.035, z, turn=turn):
            k.put('fry_glass', 0, 0, 0, scale=(e/1.0))
            k.box(-e/2, .0, -.17, e/2, .010, .16, steel, 'd')
            k.box(-e/2+.02, .215, -.15, e/2-.02, .222, .11, steel)
            if i == 0:
                k.put('chip_heap_big', -.05, .010, -.02, scale=1.15)
                for j in range(4):
                    k.put('saveloy', -.30+j*.19, .222, -.02+.04*(j % 2), 20)
            else:
                for j in range(3 if i == 1 else 1):
                    k.put('fish_fried', -.30+j*.29, .012, -.01, r.uniform(-14, 14))
                for j in range(4):
                    k.put('pie', -.36+j*.145, .222, -.02, r.random()*90)
                if i == 2:
                    k.put('chip_heap_big', .18, .010, -.02, scale=.8)
        k.lamp(X(ra+.17), 1.45, z, (1.0*.60, .66*.60, .34*.60), .10, (0, -1, 0), -.3, .5)
    k.box(min(X(ra+.10), X(ra+.30)), 1.035+.462*e, z1, max(X(ra+.10), X(ra+.30)), 1.035+.462*e+.03, zc, steel, '', bevel=.008)
    gy = 1.035+.462*e+.03
    # ---- the hood on chrome posts, neon on its face
    hy0, hy1 = 1.80, 2.22
    for z in (zc-.03, z1+.03):
        k.tube([(X(ra+.20), gy, z), (X(ra+.20), hy0, z)], .020, 'chrome', 10, cap=False)
        k.tube([(X(rb-.04), .94, z), (X(rb-.04), hy0, z)], .020, 'chrome', 10, cap=False)
    B(ra-.02, hy0, z1-.05, rb+.05, hy1, zc+.05, enamel, '', .02)
    lh, mh = zc-z1+.10, (zc+z1)/2
    with k.at(X(ra-.02), 0, mh, turn=turn):
        for y in (hy0+.02, hy1-.035):
            k.box(-lh/2, y, 0, lh/2, y+.015, .014, 'chrome', 'b')
        nw = min(1.75, lh*.50)
        k.box(-nw/2-.03, hy0+.055, 0, nw/2+.03, hy1-.055, .020, 'chrome', 'b', bevel=.008)
        shine(k, 'frying', -nw/2, (hy0+hy1)/2-nw*72/448/2, nw/2, (hy0+hy1)/2+nw*72/448/2, .022, .10)
        for sx in (-1, 1):                                  # mirrors cut like shells beside it
            a, b = sorted((sx*(nw/2+.07), sx*(lh/2-.05)))
            sunburst(k, a, hy0+.055, b, hy1-.055, .006, ('chrome', rgb(255, 255, 255)), sea, 15, cx=a if sx > 0 else b, r=.05)
        for i in range(int(lh/.16)):                        # bulbs along the lower edge
            x = -lh/2+.08+i*.16
            k.lathe([(0, -.024), (.014, -.018), (.017, -.004), (.010, .010)], 8, ('stucco', rgb(255, 214, 140), LIT), (x, hy0-.004, .012), ao=.30, cap=False)
        for x in (-lh*.32, 0, lh*.32):
            k.lamp(x, hy0-.05, .06, warm(.45), .08)
        k.lamp(0, (hy0+hy1)/2, .30, (.30, .13, .08), .25, (0, 0, 1), -.4, .4)
    ux = (ra+rb)/2+.10
    k.lathe([(.19, hy1), (.19, h)], 18, steel, (X(ux), 0, mh), cap=False)
    k.lathe([(.23, hy1), (.23, hy1+.05), (.19, hy1+.06)], 18, 'chrome', (X(ux), 0, mh), cap=False)
    # ---- the end where one is served
    B(ra+.0, 1.035, zc+.0, ra+.34, 1.05, zc+.012, 'chrome')
    pz = (z0+zc)/2
    k.put('forks', X(ra+.06), 1.035, z0-.16)
    k.put('eggs', X(ra+.12), 1.035, z0-.34)
    k.put('charity', X(rb+.36), 1.035, z0-.17, 0)
    k.lamp(X(ra+.18), 2.05, (z0+zc)/2-.10, warm(.8), .05, (0, -1, 0), .2, .8)
    for i in range(5):                                      # paper in a pile, and the till
        B(ra+.42+.002*i, .93+.012*i, z0-.62, rb-.10, .93+.012*(i+1), z0-.20, ('stucco', rgb(238, 236, 226) if i % 2 else rgb(226, 222, 206)), 'd')
    B(ra+.36, .93, zc+.06, rb-.06, 1.06, zc+.42, ('gloss', rgb(58, 56, 54)), 'd', .01)
    with k.at(X((ra+rb)/2+.15), 1.06, zc+.24, turn=90*q, tilt=-30):
        k.box(-.17, -.02, -.10, .17, .02, .12, ('gloss', rgb(66, 62, 58)), 'd')
        k.lying('till', -.15, -.08, .15, .10, .0215)
    k.mark('wrap', X(ra+.16), 1.036, pz-.12, turn)
    k.mark('scuttle', X(ra+.17), 1.12, zc-.42)
    k.mark('salt', X(ra+.24), 1.036, pz+.14)
    k.mark('mine', X(ra-.0), 1.036, pz-.12, turn)
    k.use('chips', X(ra-.05), 1.0, pz-.12, 1.15)
    k.seat('serve', X(rb+.32), pz-.10, -90*q, 'ActStand')
    k.seat('serve', X(rb+.34), (zc+z1)/2-.2, -90*q, 'ActWork')
    a, b = sorted((X(ra-.06), X(rb)))
    k.solid(a, z1, b, z0, 0, 1.05)
    k.solid(a, z1-.05, b, zc+.05, 1.05, 2.2)
    # a flap towards the street shuts the fryer in
    u0, u1 = rb, k.site.w/2
    B(u0, .10, z0-.05, u1, 1.0, z0, enamel, 'd', .006)
    B(u0, 1.0, z0-.36, u1, 1.035, z0+.02, steel, '', .008)
    a, b = sorted((X(u0), X(u1)))
    k.solid(a, z0-.36, b, z0+.02, 0, 1.05)

PLACES = {'crossed_keys': dict(build=crossed_keys, boards=('The Crossed Keys', 'Seven Stars', 'Moon & Sixpence', 'The Ferryman'), zones=('wharf', 'port', 'borough'), size=(11., 14., 4.2), kind='pub', least=3.2,
                               raw=('etched_big', 'juke_name'), spare=('pool_ball', 'cue', 'aim_dot', 'aim_ring')+DRINKS, hours=[(12, 22.5)]+[(11, 23)]*6),
          'nells': dict(build=nells, boards=("Nell's Cafe", 'The Copper Kettle'), zones=('terrace', 'wharf'), size=(6., 9., 3.), kind='cafe', near=lambda town: (198.5, 85.2), least=2.9,
                        spare=('mug', 'shut_nell')+tuple(f'nell_mug{i}' for i in range(5)), hours=[()]+[(6.5, 15.5)]*5+[(6.5, 14)]),
          'golden_fry': dict(build=golden_fry, boards=('Golden Fry',), size=(5.5, 8., 3.), kind='shop', near=lambda town: (112.8, 352.5), least=2.9,
                             spare=('chip_paper', 'chips_0', 'chips_1', 'chips_2', 'chips_3', 'chip_half', 'chip_parcel', 'chip_fork', 'scoop', 'salt_big', 'vinegar', 'fish_gold'),
                             hours=[()]+[(11.5, 14, 16.5, 23)]*6)}
assert ALWAYS and ROOM and shelf and CREAM_
