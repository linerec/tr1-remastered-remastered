"""Fronts are grids of cells, and every cell shows one of these modules: a window with its stonework, a shop, a door,
a length of cornice. A module is drawn at a nominal size and stretched a little to fit the grid. The same mesh serves
near walls as instances and, photographed once by the renderer, far walls as a picture.

Each maker takes fine: True for the mesh of the first thirty metres, False for the one beyond.
"""
import math
from random import Random

import numpy as np

from mesh import FRAME, PAINT, TRIM, WALL, Mesh

M = 434.                    # a metre in level units


def lining(m, w, h, depth, k=WALL):
    """Inside faces of the recess. A ray through the wall must meet a return or the back."""
    a, b, z = -w/2, w/2, -depth
    m.rect(a, 0, b, h, z, k, .42)
    for x, s in ((a, 1), (b, -1)):
        m.poly([(x, 0, 0), (x, 0, z), (x, h, z), (x, h, 0)][::s], k, [.85, .45, .45, .85])
    m.poly([(a, 0, 0), (b, 0, 0), (b, 0, z), (a, 0, z)], k, .68)
    m.poly([(a, h, z), (b, h, z), (b, h, 0), (a, h, 0)], k, .52)


def _arc(ow, y1, rise, n):
    """Points of the head of an opening from left to right."""
    x = np.linspace(-ow/2, ow/2, n+1)
    if rise <= 0:
        return np.array([[-ow/2, y1], [ow/2, y1]])
    r = (ow*ow/4+rise*rise)/(2*rise)
    y = np.sqrt(np.maximum(r*r-x*x, 0))-(r-rise)
    return np.stack([x, y1-rise+y], 1)


def wall(m, w, h, ow, y0, y1, rise=0., fine=True, reveal=70., lining=WALL, lime=False):
    """The wall round one opening and the sides of the hole."""
    head = _arc(ow, y1, rise, 10 if fine else 4)
    a, b = -ow/2, ow/2

    def panel(x0, u, x1, v):
        if lime:
            plaster(m, x0, u, x1, v)
        else:
            m.rect(x0, u, x1, v, 0, WALL)
    panel(-w/2, 0, a, h)
    panel(b, 0, w/2, h)
    if y0 > 1:
        panel(a, 0, b, y0)
    for (x, y), (u, v) in zip(head[:-1], head[1:]):
        m.poly([(x, y, 0), (u, v, 0), (u, h, 0), (x, h, 0)], WALL)
        m.poly([(x, y, 0), (x, y, -reveal), (u, v, -reveal), (u, v, 0)], lining, [.9, .5, .5, .9])
    top = head[0, 1]
    m.poly([(a, y0, -reveal), (a, y0, 0), (a, top, 0), (a, top, -reveal)][::-1], lining, [.5, .9, .9, .5][::-1])
    m.poly([(b, y0, 0), (b, y0, -reveal), (b, top, -reveal), (b, top, 0)][::-1], lining, [.9, .5, .5, .9][::-1])
    m.poly([(a, y0, -reveal), (b, y0, -reveal), (b, y0, 0), (a, y0, 0)][::-1], lining, [.6, .6, 1, 1][::-1])
    return head


def bar(m, x0, y0, x1, y1, z, d, t, fine):
    """A glazing bar or rail; far away only its face."""
    if fine:
        m.box(x0, y0, z-d, x1, y1, z, t, skip='b')
    else:
        m.rect(x0, y0, x1, y1, z, t)


def glazing(m, w, h, ow, y0, y1, z, kind='sash', cols=2, rows=2, rise=0., fine=True, frame=FRAME, pane='glass', f=26.,
            b=12.):
    """Frame, bars and glass in an opening. uv on the glass is the place in the cell: the room behind reads it."""
    a, c = -ow/2, ow/2
    inner = y1-rise

    def glass(x0, v0, x1, v1, zz):
        m.poly([(x0, v0, zz), (x1, v0, zz), (x1, v1, zz), (x0, v1, zz)], pane,
               uv=[(x/w+.5, y/h) for x, y in ((x0, v0), (x1, v0), (x1, v1), (x0, v1))])

    def arched(low, zz):
        head = _arc(ow, y1, rise, 10 if fine else 4)
        pts = [(a, low, zz), (c, low, zz)]+[(x, y, zz) for x, y in head[::-1]]
        m.poly(pts, pane, uv=[(x/w+.5, y/h) for x, y, _ in pts])
    if not fine:
        # Far bars have no sides. Carry the pane under them right up to the reveals.
        arched(y0, z-26 if kind == 'sash' else z-18)
    bar(m, a, y0, a+f, inner, z, 34, frame, fine)
    bar(m, c-f, y0, c, inner, z, 34, frame, fine)
    bar(m, a+f, y0, c-f, y0+f*1.3, z, 34, frame, fine)
    if rise <= 0:
        bar(m, a+f, y1-f, c-f, y1, z, 34, frame, fine)
    if kind == 'sash':
        mid = (y0+y1)/2
        if fine:
            for x in (a+f, c-f-12):
                m.box(x, y0+f, z-32, x+12, mid, z-15, frame, 'bdu')
                m.box(x, mid, z-20, x+12, inner, z-1, frame, 'bdu')
            m.extrude([(z-28, mid-25), (z-12, mid-25), (z-9, mid-20), (z-9, mid)], a+f, c-f, frame, caps=False)
            glass(a+f, y0+f, c-f, mid, z-26)
            if rise > 0:
                arched(mid, z-14)
            else:
                glass(a+f, mid, c-f, y1-f, z-14)
        bar(m, a+f, mid-13, c-f, mid+13, z-4, 30, frame, fine)
        for i in range(1, cols):
            x = a+(c-a)*i/cols
            bar(m, x-b/2, y0+f, x+b/2, mid-13, z-18, 14, frame, fine)
            bar(m, x-b/2, mid+13, x+b/2, y1-f*(rise <= 0), z-6, 14, frame, fine)
        for j in range(1, rows):
            for lo, hi, zz in ((y0+f, mid-13, z-18), (mid+13, inner if rise > 0 else y1-f, z-6)):
                y = lo+(hi-lo)*j/rows
                bar(m, a+f, y-b/2, c-f, y+b/2, zz, 14, frame, fine)
    else:
        if fine:
            if rise > 0:
                arched(y0, z-18)
            else:
                glass(a+f, y0+f, c-f, y1-f, z-18)
        for i in range(1, cols):
            x = a+(c-a)*i/cols
            bar(m, x-b/2, y0+f, x+b/2, y1-f*(rise <= 0), z-2, 22, frame, fine)
        for j in range(1, rows):
            y = y0+f+(inner-y0-f)*j/rows
            bar(m, a+f, y-b/2, c-f, y+b/2, z-4, 20, frame, fine)


def sill(m, ow, y0, over=46., deep=52., t=34., s=TRIM, fine=True):
    x = ow/2+over
    if fine:
        moulding(m, -x, x, y0-t, [(0, 0), (deep-24, 0), (deep-20, 6), (deep-16, 0),
                                    (deep-8, 0), (deep, 6), (deep, t-11), (deep-5, t-6), (0, t)], s)
    else:
        m.extrude([(0, y0-t), (deep, y0-t), (deep, y0-8), (0, y0)], -x, x, s)


def stone(m, a, b, y, top, flare, deep):
    """A gauged stone, splayed at the head, with returns and a fine drafted edge."""
    ring = [(a, y, 0), (b, y, 0), (b+flare, top, 0), (a-flare, top, 0)]
    face = [(x, v, deep-5) for x, v, _ in ring]
    inner = [(a+4, y+4, deep), (b-4, y+4, deep), (b+flare-6, top-4, deep), (a-flare+6, top-4, deep)]
    for p, q in ((ring, face), (face, inner)):
        for i in range(4):
            m.poly([p[i-1], p[i], q[i], q[i-1]], TRIM, [.75, .75, 1, 1])
    m.poly(inner, TRIM)


def air_brick(m, x):
    m.box(x-68, 48, 0, x+68, 114, 9, 'steel', 'b')
    m.rect(x-60, 55, x+60, 107, 10, 'rubber')
    for y in (65, 80, 95):
        m.extrude([(10, y-2), (17, y), (10, y+6)], x-60, x+60, 'steel', caps=False)
    for u in (x-32, x, x+32):
        m.box(u-2, 55, 10, u+2, 107, 17, 'steel', 'bdu')


def doorstep(m, x, y):
    """An iron scraper fixed in a stone, bell push above."""
    m.box(x-92, 0, 0, x+92, 36, 154, 'granite', 'bd')
    for u in (x-60, x+60):
        m.lathe([(13, 32), (13, 44), (8, 49), (8, 142), (12, 154), (4, 165)], 5, 'metal', (u, 0, 94))
    m.box(x-60, 88, 89, x+60, 120, 99, 'steel', 'lr')
    field(m, x-21, y-34, x+21, y+34, 0, 6, 'gilt')
    m.tube([(x, y, 6), (x, y, 14)], [13, 11], 'rubber', 8)
    m.tube([(x, y, 14), (x, y, 20)], [8, 7], 'faience', 8)


def downpipe(m, h):
    """Clipped iron pipe with a cast socket and flared hopper."""
    m.lathe([(19, 0), (19, h-106), (54, h-56), (54, h-20), (60, h-16), (60, h)], 6, 'metal', (0, 0, 56), cap=False)
    for y in (138, h-215):
        m.box(-42, y-14, 0, 42, y+14, 49, 'steel', 'bdu')
        m.lathe([(24, y-12), (24, y+12)], 5, 'steel', (0, 0, 56), cap=False)


def surround(m, ow, y0, y1, kind, fine=True, rise=0.):
    a, c = -ow/2, ow/2
    if kind == 'lintel':
        m.box(a-64, y1, 0, c+64, y1+92, 12, TRIM, 'b', bevel=5 if fine else 0)
    elif kind == 'wedge':                               # a flat arch of gauged stone with its keystone
        if fine:
            stone(m, a-6, c+6, y1, y1+104, 38, 16)
            stone(m, -26, 26, y1-9, y1+124, 21, 44)
            return
        m.poly([(a-6, y1, 8), (c+6, y1, 8), (c+44, y1+104, 8), (a-44, y1+104, 8)], TRIM)
        m.poly([(a-44, y1+104, 8), (c+44, y1+104, 8), (c+44, y1+104, 0), (a-44, y1+104, 0)], TRIM)
        m.box(-30, y1-6, 0, 30, y1+124, 30, TRIM, 'b')
    elif kind in ('architrave', 'pediment', 'hood'):
        t, d = 62., 20.
        for x0, x1 in ((a-t, a), (c, c+t)):
            m.box(x0, y0, 0, x1, y1, d, TRIM, 'b', bevel=5 if fine else 0)
        m.box(a-t, y1, 0, c+t, y1+t, d, TRIM, 'b', bevel=5 if fine else 0)
        if kind == 'architrave':
            return
        y = y1+t+44
        if fine:
            for x in (a-t+16, c+t-16):                  # consoles
                m.extrude([(0, y-84), (18, y-80), (26, y-40), (52, y-14), (52, y), (0, y)], x-15, x+15, TRIM, smooth=True)
        m.extrude([(0, y), (54, y), (60, y+10), (72, y+16), (72, y+34), (78, y+42), (0, y+52)] if fine else
                  [(0, y), (60, y), (76, y+42), (0, y+52)], a-t-24, c+t+24, TRIM)
        if kind == 'pediment':
            x, top = c+t+24, y+42+(ow+2*t)*.21
            m.poly([(-x, y+44, 30), (x, y+44, 30), (0, top, 30)], TRIM)
            for sx in (-1, 1):
                p0, p1, q0, q1 = (0, top), (0, top+42), (sx*x, y+44), (sx*x, y+84)
                front = [(*q0, 74), (*p0, 74), (*p1, 74), (*q1, 74)]
                over = [(*q1, 74), (*p1, 74), (*p1, 0), (*q1, 0)]
                under = [(*q0, 74), (*p0, 74), (*p0, 30), (*q0, 30)]
                for face, flip in ((front, sx > 0), (over, sx > 0), (under, sx < 0)):
                    m.poly(face[::-1] if flip else face, TRIM)
    elif kind == 'voussoir':                            # stones round an arched head
        k = max(rise, 1.)
        head = _arc(ow, y1, k, 10 if fine else 4)
        cy = y1-(ow*ow/4+k*k)/(2*k)
        out = [np.array([x, y])+(np.array([x, y-cy])/np.hypot(x, y-cy))*84 for x, y in head]
        for i in range(len(head)-1):
            z = 24. if i % 2 == 0 else 14.
            p0, p1, q0, q1 = head[i], head[i+1], out[i], out[i+1]
            m.poly([(*p0, z), (*p1, z), (*q1, z), (*q0, z)], TRIM)
            m.poly([(*q0, z), (*q1, z), (*q1, 0), (*q0, 0)], TRIM)
            m.poly([(*p1, z), (*p0, z), (*p0, 0), (*p1, 0)], TRIM, .7)
            if fine:
                for p, q, s in ((p0, q0, -1), (p1, q1, 1)):
                    m.poly([(*p, z), (*p, 0), (*q, 0), (*q, z)][::s], TRIM, .77)
        if fine:
            stone(m, -29, 29, y1-12, y1+116, 22, 54)
            field(m, -34, y1+67, 34, y1+99, 54, 6, TRIM)
        else:
            m.box(-30, y1-12, 0, 30, y1+112, 40, TRIM, 'b')
        for sx in (-1, 1):
            m.box(sx*ow/2-42+21*sx, y1-k-40, 0, sx*ow/2+42+21*sx, y1-k, 30, TRIM, 'b')


def guard(m, x0, x1, y, h, z, fine=True, t='metal'):
    """An iron railing across a window or a balcony."""
    bar(m, x0, y+h-14, x1, y+h, z, 20, t, True)
    bar(m, x0, y+20, x1, y+32, z, 12, t, fine)
    n = max(2, int((x1-x0)/(54 if fine else 110)))
    for i in range(n+1):
        x = x0+(x1-x0)*i/n
        if fine and i % 3 == 1 and i < n:
            m.tube([(x, y+30, z-7), (x, y+h*.5, z+10), (x, y+h-14, z-7)], 4.5, t, 4, cap=False)
        else:
            m.box(x-4, y+4, z-11, x+4, y+h-14, z-3, t, 'du' if fine else 'dub')


def string(m, w, y, d=26., t=46.):
    """A band along the wall."""
    m.extrude([(0, y), (d, y+6), (d, y+t-10), (0, y+t)], -w/2, w/2, TRIM, caps=False)


def window(w, h, ow, y0, y1, reveal=70., kind='sash', cols=2, rows=1, head='lintel', rise=0., rail=False, band=False,
           apron=None, sills=True, lining=WALL, frame=FRAME, f=26., vent=False):
    def make(fine):
        m = Mesh()
        depth = reveal+24 if fine and kind == 'sash' else reveal
        wall(m, w, h, ow, y0, y1, rise, fine, depth, lining)
        glazing(m, w, h, ow, y0, y1, -depth+30, kind, cols, rows, rise, fine, frame, f=f)
        if fine and kind == 'sash':
            # Outer linings against the brick, parting beads inside the box.
            for x in (-ow/2, ow/2-13):
                m.box(x, y0, -depth+28, x+13, y1-rise, -depth+54, frame, 'bdu', ao=.89)
            if not rise:
                m.extrude([(-depth+28, y1-15), (-depth+51, y1-15), (-depth+56, y1-9), (-depth+56, y1)],
                          -ow/2, ow/2, frame, caps=False)
            if head in ('wedge', 'architrave', 'hood', 'pediment', 'voussoir'):
                for s in (-1, 1):
                    stile(m, s*(ow/2+15), 15, y0, y1-rise, 0, 26 if head != 'wedge' else 12, TRIM)
        if fine and vent:
            air_brick(m, -w/2+134)
        if sills:
            sill(m, ow, y0, fine=fine)
        surround(m, ow, y0, y1, head, fine, rise)
        if rail:
            guard(m, -ow/2-30, ow/2+30, y0, 330, 96, fine)
            m.box(-ow/2-46, y0-26, 0, ow/2+46, y0, 104, TRIM, 'b')
        if band:
            string(m, w, 0)
        if apron:
            m.box(-ow/2, y0-34-apron, 0, ow/2, y0-40, 14, TRIM, 'b', bevel=4 if fine else 0)
        return m
    return make


def oriel(w, h, ow, y0, y1, deep=300.):
    """A canted bay, as on every second house of the terraces."""
    def make(fine):
        m = Mesh()
        a, c, k = -ow/2, ow/2, ow*.27
        m.rect(-w/2, 0, a, h, 0, WALL)
        m.rect(c, 0, w/2, h, 0, WALL)
        m.rect(a, 0, c, h, 0, WALL, .55)
        plan = [(a, 0), (a+k, deep), (c-k, deep), (c, 0)]
        for (x, z), (u, v) in zip(plan[:-1], plan[1:]):
            side = Mesh()
            length = math.hypot(u-x, v-z)
            hole = length-150
            wall(side, length, h, hole, y0, y1, 0, fine, 50)
            glazing(side, length, h, hole, y0, y1, -20, 'sash', 1, 1, 0, fine)
            sill(side, hole, y0, over=30, deep=26, fine=fine)
            side.box(-length/2, y1, 0, length/2, y1+96, 10, TRIM, 'b')
            side.box(-length/2, h-60, 0, length/2, h, 22, TRIM, 'b')
            m.add(side, ((x+u)/2, 0, (z+v)/2), -math.degrees(math.atan2(v-z, u-x)))
        m.poly([(x, 0, z) for x, z in plan][::-1], TRIM, .58)
        m.poly([(x, h, z) for x, z in plan], TRIM)
        return m
    return make


def blank(w, h, band=False, pipe=False):
    def make(fine):
        m = Mesh().rect(-w/2, 0, w/2, h, 0, WALL)
        if band:
            string(m, w, 0)
        if pipe and fine:
            downpipe(m, h)
        elif pipe:
            m.box(-18, 0, 14, 18, h, 52, 'rubber', 'bdu')
        return m
    return make


def curtain(w, h, spandrel=.27, mull=30., deep=46., half=False, fin=False, dark='alu'):
    """Glass offices: a storey of vision glass over a panel, held by mullions."""
    def make(fine):
        m = Mesh()
        lining(m, w, h, 16, dark)
        s = h*spandrel
        m.rect(-w/2, 0, w/2, s, -6, PAINT)
        m.poly([(-w/2, s, -14), (w/2, s, -14), (w/2, h, -14), (-w/2, h, -14)], 'glass',
               uv=[(0, s/h), (1, s/h), (1, 1), (0, 1)])
        for x in ([-w/2, 0, w/2] if half else [-w/2, w/2]):
            x0, x1 = max(x-mull/2, -w/2), min(x+mull/2, w/2)
            d = deep*(3.2 if fin and x != 0 else 1)
            m.box(x0, 0, -14, x1, h, d-14, dark, 'bdu')
        for y in (0, s) if fine else (s,):
            m.box(-w/2, y-11 if y else 0, -14, w/2, y+13, deep*.55-14, dark, 'blr')
        return m
    return make


def ribbon(w, h, y0, y1):
    """Strip windows between concrete bands."""
    def make(fine):
        m = Mesh()
        lining(m, w, h, 96)
        m.box(-w/2, 0, -90, w/2, y0, 0, WALL, 'blrd')
        m.box(-w/2, y1, -90, w/2, h, 0, WALL, 'blru')
        if fine:
            m.box(-w/2, y0-22, 0, w/2, y0, 24, TRIM, 'blr')
        glazing(m, w, h, w, y0, y1, -60, 'casement', 2, 1, 0, fine, 'alu', f=18, b=20)
        return m
    return make


def panel(w, h, ow, y0, y1, balcony=False):
    """System building of the sixties: a cast panel, a coloured infill, now and then a balcony."""
    def make(fine):
        m = Mesh()
        wall(m, w, h, ow, y0, y1, 0, fine, 60)
        glazing(m, w, h, ow, y0, y1, -34, 'casement', 3 if ow > 700 else 2, 1, 0, fine, 'frame', f=24, b=22)
        if fine:
            g = 8.
            for x in (-w/2, w/2-g):
                m.box(x, 0, 0, x+g, h, 5, 'concrete', 'b')
            m.box(-w/2, 0, 0, w/2, 10, 5, 'concrete', 'b')
        if balcony:
            d = 520.
            m.box(-w/2+20, -30, 0, w/2-20, 60, d, 'concrete', 'b')
            m.box(-w/2+20, 60, d-36, w/2-20, 480, d, PAINT, 'd')
            for x in (-w/2+20, w/2-56):
                m.box(x, 60, 0, x+36, 480, d-36, 'concrete', 'dbf')
            m.box(-w/2+14, 480, d-46, w/2-14, 500, d+8, 'metal', 'd')
        else:
            m.rect(-ow/2, y0-300 if y0 > 330 else 24, ow/2, y0-20, 6, PAINT)
        return m
    return make


def moulding(m, x0, x1, y, profile, k, ao=1.):
    """Run a section along a fascia or a pilaster. Close both ends down to its bed."""
    m.extrude([(z, y+v) for z, v in profile], x0, x1, k, ao, caps=False)
    base = profile[0][0]
    for x, s in ((x0, 1), (x1, -1)):
        for (a, u), (b, v) in zip(profile, profile[1:]):
            if v != u:
                m.poly([(x, y+u, base), (x, y+u, a), (x, y+v, b), (x, y+v, base)][::s], k, ao*.85)


def field(m, a, y, b, top, z, d, k=PAINT, edge=None):
    """A raised panel with sloping shoulders."""
    rim = [(a, y), (b, y), (b, top), (a, top)]
    inner = [(a+d, y+d), (b-d, y+d), (b-d, top-d), (a+d, top-d)]
    for i in range(4):
        m.poly([(*rim[i-1], z), (*rim[i], z), (*inner[i], z+d), (*inner[i-1], z+d)],
               k if edge is None else edge, [.68, .68, 1, 1])
    m.rect(a+d, y+d, b-d, top-d, z+d, k)


def stile(m, x, half, low, high, z, face, k):
    """A glazing bar with a bead on the face."""
    r = min(half*.4, 7)
    prof = [(-half, z), (-half, face-r), (-half+r, face), (half-r, face), (half, face-r), (half, z)]
    for (a, u), (b, v) in zip(prof, prof[1:]):
        m.poly([(x+a, low, u), (x+b, low, v), (x+b, high, v), (x+a, high, u)], k, [.78, .78, .96, .96])


def shade(m, x, y, z):
    """A spun shade on a short arm, light on the underside."""
    m.tube([(x, y, 36), (x, y, z), (x, y-18, z)], 7, 'steel', 5, cap=False)
    m.lathe([(52, -58), (52, -51), (18, -27), (14, -16)], 6, 'steel', (x, y, z), cap=False)
    m.poly([(x+49*math.cos(a), y-56, z+49*math.sin(a)) for a in np.arange(6)*math.pi/3], 'lamp')


def pilaster(m, x0, x1, hi, top, body, wood):
    x = (x0+x1)/2
    field(m, x0+5, 206, x1-5, hi-130, 34, 8, body)
    if not wood:
        m.box(x0, 0, 32, x1, 173, 58, 'granite', 'bd')
        moulding(m, x0, x1, hi-74, [(30, 0), (44, 0), (67, 52), (67, 74), (30, 74)], body)
        return
    moulding(m, x0, x1, 0, [(30, 0), (64, 0), (64, 44), (55, 54), (55, 156), (62, 166), (62, 181), (30, 191)], body)
    moulding(m, x0, x1, hi-113, [(30, 0), (51, 0), (51, 14), (41, 22), (41, 58), (72, 86), (78, 92), (78, 113), (30, 113)], body)
    moulding(m, x0+3, x1-3, hi, [(24, 0), (80, 0), (91, 24), (84, 54), (72, 72), (78, 140),
                                 (116, 190), (134, 210), (134, top-hi), (24, top-hi)], body, .95)
    field(m, x-17, top-50, x+17, top-16, 134, 7, body, 'gilt')
    m.rect(x0, 164, x1, 169, 63, 'gilt')


def _fittings(m, w, fascia, top, wood, door):
    # Mouldings just clear of the sloping signboard.
    m.extrude([(4, fascia-29), (51, fascia-20), (54, fascia-10), (44, fascia), (44, fascia+12), (30, fascia+18)],
              -w/2, w/2, PAINT, caps=False)
    m.rect(-w/2, fascia+3, w/2, fascia+8, 45, 'gilt' if wood else 'alu')
    if wood:
        for x in ((0,) if door else (-w*.24, w*.24)):
            shade(m, x, top+45, 202)
        m.rect(-w/2, top+40, w/2, top+46, 150, 'gilt')
    else:
        shade(m, 0, top+45, 202)


def ironmongery(m, a, b, y, z, shop):
    """Door furniture, viewed from the pavement. Hinge knuckles on the left."""
    c = (a+b)/2
    k = 'gilt' if shop else 'steel'
    field(m, c-68, y+156, c+68, y+198, z, 6, k)
    m.rect(c-52, y+169, c+52, y+181, z+7, 'rubber')
    m.extrude([(z+6, y+176), (z+13, y+183), (z+6, y+188)], c-56, c+56, k, caps=False)
    for u in (y+100, y+690):
        m.tube([(a+4, u, z+2), (a+4, u+68, z+2)], 6, 'steel', 5, cap=False)
    if shop:
        field(m, a+8, y+8, b-8, y+110, z, 4, 'steel')
        x = b-20
        field(m, x-12, y+336, x+12, y+586, z, 4, 'metal')
        m.tube([(x, y+356, z+3), (x-12, y+370, z+42), (x-12, y+550, z+42), (x, y+564, z+3)], 8, k, 7, cap=False)


def shop(w, h, door=False, awning=False, bays=2, style='wood'):
    """A shop front: stall riser, plate glass, fascia with its name, cornice on consoles."""
    wood = style == 'wood'
    body = PAINT if wood else TRIM

    def make(fine):
        m = Mesh()
        lining(m, w, h, 360 if door else 46, body)
        fascia, top = h-330., h-96.
        pw = 172. if fine and wood else 104.
        for sx in (-1, 1):
            x0, x1 = (-w/2, -w/2+pw/2) if sx < 0 else (w/2-pw/2, w/2)
            m.box(x0, 0, -40, x1, fascia+40, 34, body, 'bdu')
            if fine:
                pilaster(m, x0, x1, fascia-34, top, body, wood)
            else:
                m.box(x0, 0, 34, x1, 150, 44, body, 'bd')
        a, c = -w/2+pw/2, w/2-pw/2
        dw = 390. if door else 0.
        c0 = c-dw
        riser = 170. if wood else 60.
        m.box(a, 0, -40, c0, riser, 0, PAINT if wood else 'granite', 'blr')
        if fine and wood:
            m.extrude([(0, 0), (36, 0), (36, 23), (28, 30), (0, 30)], a, c0, 'granite', caps=False)
            m.extrude([(0, riser-18), (27, riser-12), (34, riser), (47, riser+6),
                       (47, riser+24), (38, riser+30), (-28, riser+38)], a, c0, PAINT, caps=False)
        else:
            m.extrude([(0, riser), (16, riser+6), (16, riser+22), (-24, riser+34)], a, c0, PAINT if wood else 'alu', caps=False)
        hi = fascia-34
        light = hi-210. if wood else hi
        t = PAINT if wood else 'alu'

        def pane(x0, y0, x1, y1, z):
            m.poly([(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], 'shop',
                   uv=[(x/w+.5, y/h) for x, y in ((x0, y0), (x1, y0), (x1, y1), (x0, y1))])
        n = bays if not door else max(1, bays-1)
        for i in range(n):
            x0, x1 = a+(c0-a)*i/n, a+(c0-a)*(i+1)/n
            pane(x0, riser, x1, light, -26)
            if fine:
                if not i:
                    stile(m, a+12, 12, riser+28, hi, -28, 14, t)
                stile(m, x1-12 if i == n-1 else x1, 12 if i == n-1 else 21, riser+28, hi, -28, 16, t)
                if wood:
                    field(m, x0+22, 40, x1-22, riser-24, 0, 14)
                    field(m, x0+44, 60, x1-44, riser-44, 14, 7)
                    m.rect(x0+52, 66, x1-52, 70, 22, 'gilt')
            else:
                bar(m, x0, riser+30, x0+22, hi, 0, 34, t, False)
                bar(m, x1-22, riser+30, x1, hi, 0, 34, t, False)
            if wood:
                pane(x0, light, x1, hi, -26)
                if fine:
                    m.extrude([(-26, light-18), (8, light-18), (17, light-8), (17, light+9),
                               (9, light+17), (-26, light+20)], x0+16, x1-16, t, caps=False)
                else:
                    bar(m, x0+22, light-15, x1-22, light+15, 2, 34, t, False)
                for j in range(1, 4) if fine else ():
                    x = x0+(x1-x0)*j/4
                    stile(m, x, 6, light+15, hi, -26, -3, t)
        if door:
            _recess(m, c0, c, hi, dw, fine)
            if fine:
                m.box(c0-18, 0, -34, c0+10, hi, 20, t, 'bdu')
                m.box(c0-24, 0, -34, c0+12, riser+32, 48, t, 'bd')
        m.poly([(-w/2, hi, 0), (w/2, hi, 0), (w/2, fascia, 30), (-w/2, fascia, 30)], PAINT if wood else 'alu')
        for x, s in ((w/2, 1), (-w/2, -1)):
            m.poly([(x, hi, 0), (x, fascia, 30), (x, top, 62), (x, top, 0)][::-s], body, .8)
        m.extrude([(-30, hi), (0, hi)], a, c, body, .65, caps=False)
        # The name board leans out a little at the top.
        m.poly([(-w/2, fascia, 30), (w/2, fascia, 30), (w/2, top, 62), (-w/2, top, 62)], PAINT)
        sw = min(w*.8, 1500.)
        m.poly([(-sw/2, fascia+22, 35), (sw/2, fascia+22, 35), (sw/2, top-22, 63), (-sw/2, top-22, 63)], 'sign',
               uv=[(0, 0), (1, 0), (1, 1), (0, 1)])
        if fine:
            moulding(m, -w/2, w/2, top, [(0, 0), (78, 0), (90, 9), (103, 12), (120, 28), (148, 32),
                                           (148, 50), (136, 54), (148, 66), (166, 73), (166, 84), (0, h-top)], body)
            _fittings(m, w, fascia, top, wood, door)
        else:
            moulding(m, -w/2, w/2, top, [(0, 0), (70, 0), (100, 54), (0, h-top)], body)
        if awning:
            _awning(m, a, c, fascia-6, w, fine)
        return m
    return make


def _recess(m, c0, c, hi, dw, fine):
    """A door set back between two windows."""
    z = -330.
    m.poly([(c0, 0, 0), (c0, 0, z), (c0, hi, z), (c0, hi, 0)], 'shop', .8, uv=[(.3, 0), (.7, 0), (.7, 1), (.3, 1)])
    m.poly([(c, 0, z), (c, 0, 0), (c, hi, 0), (c, hi, z)], TRIM, [.5, .9, .9, .5])
    m.poly([(c0, 4, 0), (c, 4, 0), (c, 4, z), (c0, 4, z)], 'setts', [.8, .8, .5, .5])
    m.poly([(c0, hi, z), (c, hi, z), (c, hi, 0), (c0, hi, 0)], TRIM, .5)
    m.rect(c0, 0, c, hi, z-18, PAINT, .65)
    m.box(c0, 0, z, c, 6, 4, 'granite', 'blr')
    if fine:
        m.box(c0, 6, z-4, c, 19, z+82, 'yorkstone', 'bdlr')
        m.extrude([(z+62, 19), (z+70, 23), (z+82, 23), (z+85, 16)], c0, c, 'gilt', caps=False)
        m.box(c0, 6, z-15, c0+9, 120, 0, PAINT, 'bdl')
        for x in (c0, c-14):
            m.box(x, 6, z-18, x+14, hi, z+24, PAINT, 'bdu')
        m.box(c0, 925, z-16, c, 955, z+22, PAINT, 'blr')
        m.extrude([(z, 932), (z+28, 932), (z+28, 948), (z+18, 956)], c0, c, PAINT, caps=False)
    leaf = Mesh()
    lw = dw-20
    leaf.box(-lw/2, 0, -20, lw/2, 230, 0, PAINT, 'b')
    leaf.poly([(-lw/2+34, 230, -10), (lw/2-34, 230, -10), (lw/2-34, 860, -10), (-lw/2+34, 860, -10)], 'shop',
              uv=[(.55, .15), (.9, .15), (.9, .6), (.55, .6)])
    for x in (-lw/2, lw/2-34):
        leaf.box(x, 230, -20, x+34, 860, 0, PAINT, 'b')
    leaf.box(-lw/2, 860, -20, lw/2, 920, 0, PAINT, 'b')
    leaf.poly([(-lw/2, 940, -12), (lw/2, 940, -12), (lw/2, hi, -12), (-lw/2, hi, -12)], 'shop',
              uv=[(.5, .6), (.9, .6), (.9, .8), (.5, .8)])
    if fine:
        ironmongery(leaf, -lw/2, lw/2, 18, 0, True)
        for s in (-1, 1):
            stile(leaf, s*(lw/2-36), 6, 228, 861, -10, 7, PAINT)
        leaf.extrude([(-10, 217), (12, 217), (12, 231), (-12, 237)], -lw/2, lw/2, PAINT, caps=False)
    m.add(leaf, ((c0+c)/2, 6, z))


def _awning(m, a, c, y, w, fine):
    d, drop, k = 700., 260., 8 if fine else 2
    for i in range(k):
        t0, t1 = i/k, (i+1)/k
        p = [(40+d*t, y-drop*t-18*math.sin(math.pi*t)) for t in (t0, t1)]
        q = [(a, p[1][1], p[1][0]), (c, p[1][1], p[1][0]), (c, p[0][1], p[0][0]), (a, p[0][1], p[0][0])]
        uv = [(0, 1-t1), (w/512, 1-t1), (w/512, 1-t0), (0, 1-t0)]
        m.poly(q, 'fabric', uv=uv)
        m.poly(q[::-1], 'fabric', .62, uv=uv[::-1])
    z, yy = 40+d, y-drop
    q = [(a, yy-78, z), (c, yy-78, z), (c, yy, z), (a, yy, z)]
    uv = [(0, 1), (w/512, 1), (w/512, .8), (0, .8)]
    m.poly(q, 'fabric', uv=uv)
    m.poly(q[::-1], 'fabric', .7, uv=uv[::-1])
    for x in (a+20, c-20) if fine else ():
        m.tube([(x, y-430, 40), (x, yy-14, z-30)], 7, 'metal', 5)


def door(w, h, kind='house'):
    house = kind == 'house'

    def make(fine):
        m = Mesh()
        dw, dh = (430., 960.) if house else (900., 1130.)
        y0 = 150. if house else 40.
        top = y0+dh+(210. if house else 330.)
        rise = 150. if house else 0.
        wall(m, w, h, dw+60, 0, top, rise, fine, 130)
        m.rect(-dw/2-30, 0, dw/2+30, top, -128, PAINT, .52)
        z = -110.
        leafs = 1 if house else 2
        for i in range(leafs):
            x0, x1 = -dw/2+dw*i/leafs, -dw/2+dw*(i+1)/leafs
            m.box(x0, y0, z-20, x1, y0+dh, z, PAINT, 'b')
            if fine:
                pw = x1-x0
                for px0, px1, py0, py1 in ((.14, .46, .08, .4), (.54, .86, .08, .4), (.14, .46, .48, .92), (.54, .86, .48, .92)):
                    m.box(x0+pw*px0, y0+dh*py0, z, x0+pw*px1, y0+dh*py1, z+9, PAINT, 'b', bevel=6)
                m.lathe([(9, 0), (15, 8), (15, 16), (4, 22)], 8, 'chrome', (x1-40 if i == 0 else x0+40, y0+dh*.44, z+6))
        for x in (-dw/2-30, dw/2):
            m.box(x, 0, z-20, x+30, top-rise, z+16, FRAME, 'b')
        m.box(-dw/2-30, y0+dh, z-20, dw/2+30, y0+dh+34, z+20, FRAME, 'b')
        head = _arc(dw+60, top, rise, 10 if fine else 4)
        pts = [(-dw/2-30, y0+dh+34, z-6), (dw/2+30, y0+dh+34, z-6)]+[(x, y, z-6) for x, y in head[::-1]]
        m.poly(pts, 'glass', uv=[(x/w+.5, y/h) for x, y, _ in pts])
        if house:
            if fine:
                ironmongery(m, -dw/2, dw/2, y0+14, z+10, False)
                doorstep(m, dw/2+176, y0+490)
                air_brick(m, -dw/2-206)
                for s in (-1, 1):
                    stile(m, s*(dw/2+52), 22, y0, top-rise, 0, 32, TRIM)
            for a in (45, 90, 135) if fine else ():
                c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
                y = y0+dh+34
                m.tube([(0, y, z), (c*200, y+s*200, z)], 5, FRAME, 4)
            for i in range(2):                          # two worn steps
                m.box(-dw/2-60+20*i, 75*i, -100, dw/2+60-20*i, 75*(i+1), 300-150*i, 'sandstone', 'bd', bevel=6 if fine else 0)
            surround(m, dw+60, 150, top, 'voussoir', fine, rise)
        else:
            _portico(m, dw, top+60, fine)
        return m
    return make


def _portico(m, dw, y, fine):
    d = 420.
    for sx in (-1, 1):
        x = sx*(dw/2+150)
        m.box(x-80, 0, 150, x+80, 90, 310, TRIM, 'd', bevel=6 if fine else 0)
        col = [(72, 90), (78, 112), (66, 130), (62, 400), (54, y-120), (64, y-104), (64, y-90), (80, y-60), (80, y-30)]
        m.lathe(col, 14 if fine else 6, TRIM, (x, 0, 230), cap=False)
        m.box(x-90, y-30, 140, x+90, y, 320, TRIM)
    m.extrude([(d-60, y), (d-60, y+110), (d-40, y+120), (d, y+150), (d, y+176), (0, y+190)], -dw/2-280, dw/2+280, TRIM)
    m.poly([(-dw/2-280, y, 0), (dw/2+280, y, 0), (dw/2+280, y, d-60), (-dw/2-280, y, d-60)], TRIM, .6)
    m.box(-dw/2-40, 0, -110, dw/2+40, 40, 340, 'granite', 'bd')


def garage(w, h, kind='roller'):
    def make(fine):
        m = Mesh()
        ow, y1 = w-260., h-330.
        wall(m, w, h, ow, 0, y1, 0, fine, 150)
        if kind == 'roller':
            m.rect(-ow/2, 0, ow/2, y1-120, -140, 'corrugated', [.6, .6, 1, 1])
            m.box(-ow/2, y1-120, -140, ow/2, y1, -40, 'metal', 'b')
        else:
            m.rect(-ow/2, 0, ow/2, y1, -145, 'planks', .5)
            for i in range(2):
                x0, x1 = (-ow/2, -4) if i == 0 else (4, ow/2)
                m.box(x0, 12, -140, x1, y1, -110, 'planks', 'b')
                for y in (180, y1*.5, y1-160):
                    m.box(x0+20, y, -110, x1-20, y+70, -92, PAINT, 'b')
        m.box(-ow/2-60, y1, -20, ow/2+60, y1+130, 14, 'steel' if kind == 'roller' else TRIM, 'b')
        for sx in (-1, 1):
            x = sx*ow/2+30*sx
            m.box(x-32, 0, 0, x+32, 320, 40, 'granite', 'bd', bevel=8 if fine else 0)
        return m
    return make


def lobby(w, h, doors=False):
    """The street floor of an office tower: tall glass between polished piers."""
    def make(fine):
        m = Mesh()
        lining(m, w, h, 202, 'granite')
        p = 150.
        for sx in (-1, 1):
            x0, x1 = (-w/2, -w/2+p/2) if sx < 0 else (w/2-p/2, w/2)
            m.box(x0, 0, -200, x1, h, 30, 'granite', 'bdu')
        a, c = -w/2+p/2, w/2-p/2
        m.box(a, h-300, -170, c, h, 10, TRIM, 'bulr')
        m.poly([(a, 0, -170), (c, 0, -170), (c, h-300, -170), (a, h-300, -170)], 'shop', uv=[(0, 0), (1, 0), (1, .85), (0, .85)])
        for x in np.linspace(a, c, 4)[1:-1]:
            bar(m, x-9, 0, x+9, h-300, -140, 30, 'alu', fine)
        bar(m, a, 1010, c, 1034, -138, 32, 'alu', fine)
        if doors:
            m.box(a, 1034, -170, c, 1130, 420, 'steel', 'b')
            for x in (-20, 20) if fine else ():
                m.tube([(x, 420, -130), (x, 640, -130)], 9, 'chrome', 6)
        return m
    return make


def arcade(w, h):
    """A covered walk: arches on piers with the shops set back."""
    def make(fine):
        m = Mesh()
        lining(m, w, h, 1504, TRIM)
        ow = w-340.
        rise = ow/2*.92
        wall(m, w, h, ow, 0, h-260, rise, fine, 330, TRIM)
        m.poly([(-w/2, 0, -1500), (w/2, 0, -1500), (w/2, h, -1500), (-w/2, h, -1500)], 'shop', .8,
               uv=[(0, 0), (1, 0), (1, 1), (0, 1)])
        surround(m, ow, 0, h-260, 'voussoir', fine, rise)
        for sx in (-1, 1):
            x = sx*(w/2-85)
            m.box(x-85, 0, 0, x+85, 190, 26, TRIM, 'bd', bevel=6 if fine else 0)
        return m
    return make


def cornice(w, h, kind='classic'):
    """The top of a front. The profile starts at the wall and the roof begins behind it."""
    def make(fine):
        m = Mesh()
        if kind == 'classic':
            m.rect(-w/2, 0, w/2, 226, 0, TRIM, .7)
            pr = [(0, 0), (20, 8), (20, 60), (34, 76), (34, 100), (120, 118), (170, 122), (170, 168), (196, 190), (200, 214), (0, 236)]
            m.extrude(pr if fine else [(0, 0), (30, 80), (170, 122), (200, 214), (0, 236)], -w/2, w/2, TRIM, caps=False)
            n = max(3, int(w/170))
            for i in range(n) if fine else ():
                x = -w/2+w*(i+.5)/n
                m.box(x-32, 62, 20, x+32, 116, 128, TRIM, 'bu', bevel=5)
            m.rect(-w/2, 226, w/2, h, 0, TRIM)
            m.box(-w/2, h-34, -90, w/2, h, 22, TRIM, 'blr')
        elif kind == 'balustrade':
            m.extrude([(0, 0), (24, 10), (90, 60), (130, 66), (130, 104), (0, 120)], -w/2, w/2, TRIM, caps=False)
            m.box(-w/2, 118, -110, w/2, 170, 10, TRIM, 'blr')
            n = max(3, int(w/150))
            for i in range(n):
                x = -w/2+w*(i+.5)/n
                if fine:
                    m.lathe([(34, 170), (34, 186), (18, 200), (36, 250), (30, 290), (15, 330), (30, 350), (34, 366)], 8, TRIM,
                            (x, 0, -50), cap=False)
                else:
                    m.box(x-28, 170, -78, x+28, 366, -22, TRIM, 'du')
            m.box(-w/2, 366, -120, w/2, h, 20, TRIM, 'lr')
        elif kind == 'gutter':                          # houses: a corbel table and an iron gutter
            m.rect(-w/2, 0, w/2, h, 0, WALL)
            n = max(3, int(w/128))
            for i in range(n if fine else 0):
                x = -w/2+w*(i+.5)/n
                m.box(x-26, 0, 0, x+26, h*.55, 34, WALL, 'b')
            m.box(-w/2, h*.55, 0, w/2, h*.72, 46, TRIM, 'blr')
            if fine:
                for x in (-w*.25, w*.25):
                    moulding(m, x-9, x+9, h*.6, [(0, 0), (44, 0), (110, 24), (132, 48), (132, 75), (112, 75)], 'steel')
                m.extrude([(122, h-15), (134, h-12), (135, h-4), (127, h), (112, h)], -w/2, w/2, 'metal', caps=False)
            m.extrude([(46, h*.72), (110, h*.76), (126, h*.86), (126, h), (112, h), (104, h*.88), (46, h*.84)], -w/2, w/2,
                      'metal', caps=False)
        elif kind == 'coping':
            m.rect(-w/2, 0, w/2, h, 0, WALL)
            m.box(-w/2, h-40, -110, w/2, h, 26, TRIM, 'lr')
        elif kind == 'metal':
            m.box(-w/2, 0, 0, w/2, h, 6, 'alu', 'b')
            m.box(-w/2, h-24, -80, w/2, h, 30, 'alu', 'lr')
        elif kind == 'deco':                            # stepped fins of the thirties
            m.rect(-w/2, 0, w/2, h, 0, WALL)
            for x, t, d in ((-w/4, .72, 40), (0, 1.0, 78), (w/4, .72, 40)):
                m.box(x-w*.075, 0, 0, x+w*.075, h*t, d, TRIM, 'bd', bevel=6 if fine else 0)
            m.box(-w/2, h*.52, 0, w/2, h*.6, 24, TRIM, 'blr')
            m.box(-w/2, h-30, -90, w/2, h, 16, TRIM, 'lr')
        return m
    return make


def beam(m, p, q, t, z=16., k=TRIM, fine=True):
    """Hewn oak. Three sections from the same log, a chamfer along either arris."""
    p, q = np.asarray(p, float), np.asarray(q, float)
    d = (q-p)/np.linalg.norm(q-p)
    n = np.array([-d[1], d[0]])
    if not fine:
        a = n*t/2
        m.poly([(*v, z) for v in (p-a, q-a, q+a, p+a)], k)
        return
    r = Random(int(p[0]*37+p[1]*123+q[0]*401+q[1]*519))
    rings = []
    for u in ((0, r.uniform(.36, .64), 1) if t > 50 or not d[0] else (0, 1)):
        c = p+(q-p)*u+n*r.uniform(-.17, .17)*t*(0 < u < 1)
        a = t*r.uniform(.44, .54)
        b = min(7., a*.27)
        h = z*1.5+r.uniform(-3, 3)
        section = [(-a, -2), (-a, h-b), (b-a, h), (a-b, h), (a, h-b), (a, -2)]
        rings.append([(*(c+n*x), y) for x, y in section])
    for a, b in zip(rings, rings[1:]):
        for i, ao in enumerate((.68, .94, 1., .94, .68)):
            m.poly([a[i], b[i], b[i+1], a[i+1]], k, ao)
    if t > 50 or not d[1]:
        m.poly(rings[0], k, .8)
        m.poly(rings[-1][::-1], k, .8)


def peg(m, x, y, z):
    """The end of a draw pin, a little proud of the joint."""
    m.tube([(x, y, z-7), (x, y, z+6)], [7, 6], 'teak', 5, .84)


def plaster(m, x0, y0, x1, y1):
    x, y = .53*x0+.47*x1, .46*y0+.54*y1
    rim = [(x0, y0, 0), (x1, y0, 0), (x1, y1, 0), (x0, y1, 0)]
    for a, b in zip(rim, rim[1:]+rim[:1]):
        m.poly([a, b, (x, y, 12)], WALL, [.75, .75, 1.],
               n=[((x-u)*.00022, (y-v)*.00015, .99) for u, v, _ in (a, b, (x, y, 12))])


def knee(m, x, h):
    """A curved knee under the overhang and the end of the joist above it."""
    m.extrude([(0, h-250), (52, h-230), (68, h-178), (100, h-124), (164, h-76), (205, h-62),
               (205, h-48), (0, h-48)], x-23, x+23, TRIM, .88, caps=False)
    m.box(x-32, h-52, 0, x+32, h, 212, TRIM, 'bu')
    for s in (-1, 1):
        m.poly([(x+s*23, y, z) for z, y in [(0, h-48), (205, h-48), (205, h-62), (164, h-76),
                                             (100, h-124), (68, h-178), (52, h-230), (0, h-250)]][::s], TRIM, .8)


def timber(w, h, kind='window', brace=1):
    """Oak posts and beams with lime plaster between them."""
    def make(fine):
        m = Mesh()
        # A jetty may project .3 blocks beyond its neighbour or the end wall.
        m.box(-w/2, 0, -316, w/2, h, 0, WALL, 'bfud')
        ow, y0, y1 = (w*.46, h*.36, h*.84) if kind != 'blank' else (0, 0, 0)
        if kind == 'window':
            wall(m, w, h, ow, y0, y1, 0, fine, 40, lime=fine)
            glazing(m, w, h, ow, y0, y1, -10, 'casement', 3, 4 if fine else 2, 0, fine, TRIM, f=20, b=8)
            beam(m, (-ow/2-50, y0-20), (ow/2+50, y0-20), 56, 30, fine=fine)
        elif kind == 'oriel':
            box_ = Mesh()
            d = 230.
            m.rect(-w/2, 0, -ow/2-90, h, 0, WALL)
            m.rect(ow/2+90, 0, w/2, h, 0, WALL)
            a = ow/2+90
            m.rect(-a, 0, a, y0-90, 0, WALL)
            m.rect(-a, y1+80, a, h, 0, WALL)
            m.rect(-a, y0-90, a, y1+80, 0, TRIM, .6)
            wall(box_, 2*a, y1+170-y0, ow+60, 90, y1-y0+90, 0, fine, 30, TRIM)
            glazing(box_, 2*a, y1+170-y0, ow+60, 90, y1-y0+90, -8, 'casement', 4, 4 if fine else 2, 0, fine, TRIM, f=20, b=8)
            box_.recolour({WALL: TRIM})
            m.add(box_, (0, y0-90, d))
            for s in (-1, 1):
                m.poly([(s*a, y0-90, 0), (s*a, y0-90, d), (s*a, y1+80, d), (s*a, y1+80, 0)][::-s], TRIM, .85)
            m.poly([(-a, y0-90, 0), (a, y0-90, 0), (a, y0-90, d), (-a, y0-90, d)], TRIM, .5)
            m.poly([(-a-30, y1+80, d+40), (a+30, y1+80, d+40), (a+30, y1+230, 0), (-a-30, y1+230, 0)], 'tiles')
            for s in (-1, 1) if fine else ():
                m.extrude([(0, y0-330), (60, y0-250), (d-40, y0-120), (d, y0-90), (0, y0-90)], s*a*.7-22, s*a*.7+22, TRIM)
        elif fine:
            for x in (-w/2, 0):
                plaster(m, x, 0, x+w/2, h*.52)
                plaster(m, x, h*.52, x+w/2, h)
        else:
            m.rect(-w/2, 0, w/2, h, 0, WALL)
        t = 74.
        if fine:
            for s in (-1, 1):
                peg(m, s*(ow/2+30 if kind == 'window' else w/2-28), h-t/2, 36)
                if kind == 'window':
                    peg(m, s*(ow/2+26), y0-20, 45)
            if kind == 'blank':
                peg(m, 0, h*.52, 27)
        beam(m, (-w/2, t/2), (w/2, t/2), t, 24, fine=fine)
        beam(m, (-w/2, h-t/2), (w/2, h-t/2), t, 24, fine=fine)
        for s in (-1, 1):
            beam(m, (s*(w/2-t/4), 0), (s*(w/2-t/4), h), t/2, 20, fine=fine)
            if kind == 'window':
                beam(m, (s*(ow/2+30), t), (s*(ow/2+30), h-t), 58, 18, fine=fine)
        if kind == 'blank':
            beam(m, (0, t), (0, h-t), 58, 18, fine=fine)
            beam(m, (-w/2, h*.52), (w/2, h*.52), 50, 16, fine=fine)
            for s in (-1, 1) if brace else ():
                beam(m, (s*(w/2-40), t), (s*50, h*.5), 50, 14, fine=fine)
        elif kind == 'window':
            beam(m, (0, t), (0, y0-40), 50, 16, fine=fine)
            for s in (-1, 1) if brace else ():
                beam(m, (s*(w/2-30), h*.30), (s*(ow/2+60), h*.80), 46, 13, fine=fine)
        return m
    return make


def timber_ground(w, h, kind='window'):
    def make(fine):
        m = Mesh()
        if kind == 'shop':
            lining(m, w, h, 34, TRIM)
            fascia = h-250.
            a = w/2-90
            m.box(-w/2, 0, -30, -a, fascia, 26, TRIM, 'bd')
            m.box(a, 0, -30, w/2, fascia, 26, TRIM, 'bd')
            m.box(-a, 0, -30, a, 330, 10, PAINT, 'blr')
            m.extrude([(0, 330), (60, 336), (60, 360), (-30, 372)], -a, a, TRIM, caps=False)
            m.poly([(-a, 360, -20), (a, 360, -20), (a, fascia, -20), (-a, fascia, -20)], 'shop', uv=[(x/w+.5, y/h) for x, y in ((-a, 360), (a, 360), (a, fascia), (-a, fascia))])
            n = 5 if fine else 3
            for i in range(1, n):
                x = -a+2*a*i/n
                if fine:
                    stile(m, x, 9, 372, fascia, -20, 6, TRIM)
                else:
                    bar(m, x-9, 372, x+9, fascia, 4, 24, TRIM, False)
            for y in (620, 860) if fine else ():
                m.box(-a, y-7, -20, a, y+7, 0, TRIM, 'blr')
            m.box(-w/2, fascia, -20, w/2, h, 40, TRIM, 'bu')
            if fine:
                for s in (-1, 1):
                    knee(m, s*(w/2-50), h)
                shade(m, 0, h-18, 144)
                for i in range(3):
                    x = -a+2*a*i/3
                    field(m, x+22, 42, x+2*a/3-22, 304, 10, 17)
                m.extrude([(30, fascia), (72, fascia), (72, fascia+16), (40, fascia+31)], -a, a, TRIM, caps=False)
                m.extrude([(40, h-33), (78, h-25), (85, h-10), (40, h)], -a, a, TRIM, caps=False)
            sw = w*.7
            m.poly([(-sw/2, fascia+44, 44), (sw/2, fascia+44, 44), (sw/2, h-44, 44), (-sw/2, h-44, 44)], 'sign', uv=[(0, 0), (1, 0), (1, 1), (0, 1)])
            return m
        if kind == 'door':
            ow, top = 440., 1010.
            wall(m, w, h, ow, 0, top, 90, fine, 90, TRIM, lime=fine)
            m.rect(-ow/2, 0, ow/2, top, -88, PAINT, .45)
            for i in range(5):
                x = -ow/2+ow*i/5
                m.box(x+2, 20, -100, x+ow/5-2, top, -74, PAINT, 'bdu')
            for y in (240, 700):
                m.box(-ow/2+10, y, -74, ow/2-60, y+34, -66, 'steel', 'b')
            m.lathe([(8, 0), (14, 8), (14, 16), (4, 22)], 8, 'metal', (ow/2-60, 470, -70))
            if fine:
                doorstep(m, ow/2+172, 530)
                air_brick(m, -ow/2-220)
            m.box(-ow/2-40, 0, -100, ow/2+40, 22, 90, 'sandstone', 'bd')
            for s in (-1, 1):
                beam(m, (s*(ow/2+36), 0), (s*(ow/2+36), h), 70, 26, fine=fine)
        else:
            ow, y0, y1 = 620., 420., 1080.
            wall(m, w, h, ow, y0, y1, 0, fine, 60, lime=fine)
            glazing(m, w, h, ow, y0, y1, -20, 'casement', 4, 4 if fine else 2, 0, fine, TRIM, f=22, b=8)
            m.rect(-w/2, 0, w/2, 300, 10, 'rustic')
            m.poly([(-w/2, 300, 10), (w/2, 300, 10), (w/2, 300, 0), (-w/2, 300, 0)], 'rustic')
            for s in (-1, 1):
                beam(m, (s*(ow/2+34), 300), (s*(ow/2+34), h), 60, 20, fine=fine)
            beam(m, (-w/2, y0-30), (w/2, y0-30), 58, 24, fine=fine)
        beam(m, (-w/2, h-60), (w/2, h-60), 120, 34, fine=fine)
        for s in (-1, 1):
            if fine:
                knee(m, s*(w/2-90), h)
                peg(m, s*(ow/2+30), h-76, 51)
            beam(m, (s*(w/2-22), 0), (s*(w/2-22), h), 44, 24, fine=fine)
        return m
    return make


def eaves(w, h):
    def make(fine):
        m = Mesh().rect(-w/2, 0, w/2, h, 0, WALL)
        m.box(-w/2, 0, -316, w/2, h, 0, WALL, 'bfud')
        beam(m, (-w/2, h*.7), (w/2, h*.7), h*.5, 40, fine=fine)
        for i in range(int(w/190) if fine else 0):
            x = -w/2+w*(i+.5)/int(w/190)
            m.extrude([(0, 14), (44, 20), (88, 52), (94, 72), (0, 80)], x-22, x+22, TRIM, .86)
        if fine:
            m.extrude([(0, 116), (96, 116), (108, 125), (108, 146), (0, h)], -w/2, w/2, TRIM)
        return m
    return make


H = 1536.
MODULES = {
    # the oldest houses
    'timber_window': (1100., 1152., timber(1100, 1152)),
    'timber_blank': (1100., 1152., timber(1100, 1152, 'blank')),
    'timber_oriel': (1400., 1152., timber(1400, 1152, 'oriel')),
    'timber_ground': (1400., 1408., timber_ground(1400, 1408)),
    'timber_door': (1400., 1408., timber_ground(1400, 1408, 'door')),
    'timber_eaves': (1100., 160., eaves(1100, 160)),
    # houses
    'sash_1': (1280., 1280., window(1280, 1280, 500, 330, 1080, cols=1)),
    'sash_2': (1280., 1280., window(1280, 1280, 520, 330, 1080, cols=2)),
    'sash_6': (1280., 1280., window(1280, 1280, 520, 300, 1090, cols=3, rows=2, head='wedge')),
    'sash_arch': (1280., 1280., window(1280, 1280, 520, 330, 1110, cols=2, rise=110, head='voussoir')),
    'bay': (1536., 1280., oriel(1536, 1280, 1120, 300, 1060)),
    'house_blank': (1280., 1280., blank(1280, 1280)),
    'house_pipe': (640., 1280., blank(640, 1280, pipe=True)),
    'house_door': (1280., 1536., door(1280, 1536)),
    'house_ground': (1280., 1536., window(1280, 1536, 560, 420, 1240, cols=2, head='wedge', vent=True)),
    'house_ground_arch': (1280., 1536., window(1280, 1536, 560, 420, 1270, cols=2, rise=120, head='voussoir', vent=True)),
    # mansions and offices of brick and stone
    'stone_hood': (1024., H, window(1024, H, 500, 340, 1230, cols=2, head='hood', band=True)),
    'stone_pediment': (1024., H, window(1024, H, 520, 200, 1180, cols=2, head='pediment', rail=True, sills=False)),
    'stone_plain': (1024., H, window(1024, H, 480, 360, 1180, cols=2, head='architrave')),
    'stone_arch': (1024., H, window(1024, H, 560, 300, 1290, cols=2, rise=280, head='voussoir', kind='casement', rows=2)),
    'brick_wedge': (1024., H, window(1024, H, 480, 360, 1190, cols=2, head='wedge', band=True)),
    'brick_pair': (1536., H, window(1536, H, 960, 360, 1190, cols=4, head='lintel', kind='casement', rows=2)),
    'stone_blank': (1024., H, blank(1024, H, band=True)),
    # the thirties
    'deco': (1024., H, window(1024, H, 620, 260, 1330, reveal=110, kind='casement', cols=3, rows=4, head='none', sills=False,
                              frame='metal')),
    'deco_strip': (1024., H, window(1024, H, 760, 420, 1180, reveal=60, kind='casement', cols=4, rows=3, head='none',
                                    frame='metal')),
    # warehouses and works
    'mill': (1280., H, window(1280, H, 760, 320, 1240, kind='casement', cols=5, rows=5, rise=130, head='voussoir',
                              frame='metal', f=20)),
    'mill_door': (1280., H, garage(1280, H, 'doors')),
    'mill_blank': (1280., H, blank(1280, H, pipe=True)),
    # after the war
    'ribbon': (1536., H, ribbon(1536, H, 520, 1330)),
    'panel': (1536., 1280., panel(1536, 1280, 860, 480, 1130)),
    'panel_small': (1024., 1280., panel(1024, 1280, 460, 480, 1130)),
    'panel_balcony': (1536., 1280., panel(1536, 1280, 940, 80, 1130, True)),
    'panel_blank': (1024., 1280., blank(1024, 1280)),
    # glass
    'glass_a': (1024., H, curtain(1024, H)),
    'glass_b': (1024., H, curtain(1024, H, .12, 26, 40, half=True)),
    'glass_fin': (1024., H, curtain(1024, H, .2, 40, 60, fin=True, dark='steel')),
    'glass_dark': (1536., H, curtain(1536, H, .34, 60, 70, half=True, dark='metal')),
    # the street floor
    'timber_shop': (1500., 1408., timber_ground(1500, 1408, 'shop')),
    'shop_wood': (2048., 1792., shop(2048, 1792, bays=3)),
    'shop_door': (2048., 1792., shop(2048, 1792, door=True, bays=3)),
    'shop_awning': (2048., 1792., shop(2048, 1792, awning=True, bays=3)),
    'shop_plate': (2048., 1792., shop(2048, 1792, bays=2, style='metal')),
    'shop_plate_door': (2048., 1792., shop(2048, 1792, door=True, bays=2, style='metal')),
    'grand_door': (2048., 1792., door(2048, 1792, 'grand')),
    'garage': (2048., 1792., garage(2048, 1792)),
    'service': (2048., 1792., blank(2048, 1792, pipe=True)),
    'lobby': (2048., 2304., lobby(2048, 2304)),
    'lobby_door': (2048., 2304., lobby(2048, 2304, True)),
    'arcade': (2048., 2304., arcade(2048, 2304)),
    # tops
    'cornice': (1024., 384., cornice(1024, 384)),
    'balustrade': (1024., 416., cornice(1024, 416, 'balustrade')),
    'gutter': (1280., 224., cornice(1280, 224, 'gutter')),
    'coping': (1024., 320., cornice(1024, 320, 'coping')),
    'capping': (1024., 256., cornice(1024, 256, 'metal')),
    'deco_top': (1024., 640., cornice(1024, 640, 'deco')),
}
NAMES = list(MODULES)

if __name__ == '__main__':
    for n, (w, h, make) in MODULES.items():
        a, b = make(True).finish(), make(False).finish()
        print(f'{n:18s} {len(a[1])//3:5d} {len(b[1])//3:5d} tris  scale {a[2]:.3f}')
