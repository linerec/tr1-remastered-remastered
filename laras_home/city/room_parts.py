"""Joinery for the rooms (rooms.py): fronts with windows and doors in them, beams, panelling, counters, tables, benches.

Everything takes a RoomKit k in the room's frame, or in a frame the caller has set with k.at / k.against. Metres.
"""
import math

import numpy as np

from kit import Hole, rect, rgb
from room_kit import FRONT, GLASS, LIT, ROOM, SHINY, WALL

BRASS = 'gilt'


# ---------------------------------------------------------------------------------------------------- the front
def front_wall(k, holes, wall, y0=None, y1=None, z=0., reveal=None):
    """The outer skin of the house over the whole lot, with openings."""
    s = k.site
    y0, y1 = s.foot if y0 is None else y0, s.head if y1 is None else y1
    with k.of(group=FRONT):
        k.plate([(s.left, y0), (s.right, y0), (s.right, y1), (s.left, y1)], holes, -WALL+.1, z, wall, reveal=reveal or wall)
        for x, a in ((s.left, -90), (s.right, 90)):         # it may stand out a little before the neighbour's
            if z > .01:
                with k.at(x, 0, 0, turn=a):
                    k.rect(0 if a > 0 else -z, y0, z if a > 0 else 0, y1, 0, wall)


def glazed(k, h, frame, cols=1, rows=1, z=-.14, bar=.035, rim=.05, deep=.05, clear=.8, leads=None, sill=None, board=None, light=True, transoms=(), door=-1):
    """Frame, bars and glass in the opening h (kit.Hole), seen from both sides. leads: (across, up) of leaded panes.

    sill: material of the ledge outside, board: of the one inside."""
    bars = [(h.lo[0], h.lo[1], h.lo[0]+rim, h.hi[1]), (h.hi[0]-rim, h.lo[1], h.hi[0], h.hi[1]), (h.lo[0]+rim, h.lo[1], h.hi[0]-rim, h.lo[1]+rim),
            (h.lo[0]+rim, h.hi[1]-rim, h.hi[0]-rim, h.hi[1])]
    x0, y0, x1, y1 = h.lo[0]+rim, h.lo[1]+rim, h.hi[0]-rim, h.hi[1]-rim
    for i in range(1, cols):
        x = x0+(x1-x0)*i/cols
        bars.append((x-bar/2, y0, x+bar/2, y1))
    levels = [y0+(y1-y0)*j/rows for j in range(1, rows)]+list(transoms)
    for y in levels:
        bars.append((x0, y-bar/2, x1, y+bar/2))
    for group, skip, za, zb in ((FRONT, 'b', z, z+deep*.5), (ROOM, 'f', z-deep*.5, z)):
        with k.of(group=group):
            k.boxes([(a, b, za, c, d, zb) for a, b, c, d in bars], frame, skip)
            if leads:
                t, q = .007, []
                for i in range(cols):
                    a, b = x0+(x1-x0)*i/cols, x0+(x1-x0)*(i+1)/cols
                    n = max(1, round((b-a)/leads[0]))
                    q += [(a+(b-a)*j/n-t/2, y0, za*.5+zb*.5-.003, a+(b-a)*j/n+t/2, y1, za*.5+zb*.5+.003) for j in range(1, n)]
                n = max(1, round((y1-y0)/leads[1]))
                q += [(x0, y0+(y1-y0)*j/n-t/2, za*.5+zb*.5-.003, x1, y0+(y1-y0)*j/n+t/2, za*.5+zb*.5+.003) for j in range(1, n)]
                k.boxes(q, ('metal', rgb(84, 84, 86)), skip)
    with k.of(group=GLASS):
        k.rect(x0, y0, x1, y1, z, 'glass', uv=[(0, 0), (x1-x0, 0), (x1-x0, y1-y0), (0, y1-y0)])
    if light:
        k.window(x0, y0, x1, y1, z, door, clear)
    if sill:
        with k.of(group=FRONT):
            k.box(h.lo[0]-.05, h.lo[1]-.07, z, h.hi[0]+.05, h.lo[1]+.002, .05, sill, 'b', bevel=.008)
    if board:
        k.box(h.lo[0]-.04, h.lo[1]-.03, -WALL-.06, h.hi[0]+.04, h.lo[1]+.004, z-.01, board, 'f', bevel=.006)
    return h


def door_frame(k, h, m, z=-.10, wide=.07, step=None):
    for group, skip, za, zb in ((FRONT, 'b', z, z+.05), (ROOM, 'f', -WALL-.015, z)):
        with k.of(group=group):
            k.boxes([(h.lo[0], h.lo[1], za, h.lo[0]+wide, h.hi[1], zb), (h.hi[0]-wide, h.lo[1], za, h.hi[0], h.hi[1], zb), (h.lo[0]+wide, h.hi[1]-wide, za, h.hi[0]-wide, h.hi[1], zb)], m, skip)
    if step:
        with k.of(group=FRONT):
            k.box(h.lo[0]-.05, -.16, -WALL, h.hi[0]+.05, .002, .02, step, 'bd', bevel=.012)       # two millimetres over the wall's own edge, or both flicker


def door_leaf(k, h, m, glass=None, wide=.07, z=-.12, name='street', left=True, panels=2, knob=BRASS, thick=.045, letter=False, swing=95.):
    """The leaf of the street door, hung on its left or right side, opening inwards. glass: (from, to) in heights."""
    x0, x1, y0, y1 = h.lo[0]+wide, h.hi[0]-wide, h.lo[1]+.012, h.hi[1]-wide-.004
    px = x0 if left else x1
    with k.leaf(name, px, 0, z, swing if left else -swing) as i:
        holes = []
        st = .105
        if glass:
            holes = [rect((x0+x1)/2, glass[0], x1-x0-2*st, glass[1]-glass[0])]
        for turn in (0, 180):                               # both faces alike
            with k.at((x0+x1)/2, 0, z, turn=turn):
                w = (x1-x0)/2
                k.plate([(-w, y0), (w, y0), (w, y1), (-w, y1)], [q.moved(-(x0+x1)/2) for q in holes], 0, thick/2, m, edge=turn == 0)
                top = (glass[0] if glass else y1)-st
                for j in range(panels):
                    a, b = -w+st+(2*w-st)*j/panels, -w+st+(2*w-st)*(j+1)/panels-st
                    for lo, hi in (((y0+st*1.6, top),) if glass else ((y0+st*1.6, y0+(y1-y0)*.42), (y0+(y1-y0)*.42+st, y1-st))):
                        k.box(a, lo, thick/2, b, hi, thick/2+.008, m, 'b', bevel=.007)
                        k.box(a-.012, lo-.012, thick/2, b+.012, hi+.012, thick/2+.003, m, 'b')
                kx = (w-.05)*(1 if (turn == 0) == left else -1)
                with k.at(kx, 1.02, thick/2, tilt=90):
                    k.lathe([(.024, 0), (.024, .004), (.009, .010), (.009, .028), (.024, .036), (.026, .05), (.018, .062), (0, .064)], 12, knob, cap=False)
                k.box(kx-.02, .90, thick/2, kx+.02, 1.10, thick/2+.003, knob, 'b')
                if letter and turn == 0:
                    k.box(-.13, .84, thick/2, .13, .91, thick/2+.006, knob, 'b')
        if glass:
            q = holes[0]
            with k.of(group=f'pane{i}', dark=True, shade=False):
                k.rect(q.lo[0], q.lo[1], q.hi[0], q.hi[1], z, 'glass', uv=[(0, 0), (q.w, 0), (q.w, q.h), (0, q.h)])
    if glass:
        q = holes[0]
        k.window(q.lo[0], q.lo[1], q.hi[0], q.hi[1], z, -1, .8)
    k.window(x0, y0, x1, y1, z-.02, i, 1.)
    k.marks['door'] = ((x0+x1)/2, x1-x0, y1)
    return i


def steps_out(k, h, m='sandstone'):
    """What it takes from the pavement to the threshold."""
    s = k.site
    n = int(math.ceil(max(s.step, 0)/.17))
    x0, x1 = h.lo[0]-.12, h.hi[0]+.12
    with k.of(group=FRONT):
        for i in range(n-1):
            y = -(i+1)*s.step/n
            k.box(x0, y-.2, .0, x1, y, .30*(i+1), m, 'bd', bevel=.012)
    out = max(.3, .30*(n-1)+.05)
    if s.step > .05:
        k.tread((h.c[0], 0, -.02), (h.c[0], -s.step, out), (x1-x0)/2)


# ---------------------------------------------------------------------------------------------------- walls and ceilings
def beams(k, w, z0, z1, y, m, big=.24, step=2.2, joist=.42, first=None):
    """Beams across the room, joists between them; y is the ceiling."""
    n = max(1, int(round((z0-z1)/step)))
    zs = [z0-(z0-z1)*(i+.5)/n for i in range(n)] if first is None else first
    for i, z in enumerate(zs):
        k.box(-w/2, y-big, z-big/2, w/2, y, z+big/2, m, 'ulr', bevel=.02)
    if joist:
        c = int(w/joist)
        for i in range(c):
            x = -w/2+w*(i+.5)/c
            cuts = [z0]+[q for z in zs for q in (z+big/2, z-big/2)]+[z1]
            for a, b in zip(cuts[::2], cuts[1::2]):
                if a-b > .05:
                    k.box(x-.045, y-.10, b, x+.045, y, a, m, 'ufb', bevel=.008)
    return zs


def dado(k, long, high, m, cap, board=.115, gaps=(), foot=.14):
    """Matchboard up to a rail, in the frame of a wall. gaps: (from, to) left free."""
    x, spans = -long/2, []
    for a, b in sorted(gaps)+[(long/2, long/2)]:
        if a-x > .03:
            spans.append((x, a))
        x = max(x, b)
    for a, b in spans:
        n = max(1, int((b-a)/board))
        w = (b-a)/n
        k.boxes([(a+i*w+.003, foot, 0, a+(i+1)*w-.003, high-.05, .014) for i in range(n)], m, 'bud')
        k.rect(a, foot, b, high-.05, .004, m, .35)
        k.box(a, 0, 0, b, foot, .024, m, 'bd', bevel=.006)
        k.box(a, high-.055, 0, b, high, .038, cap, 'b', bevel=.012)


def panels(k, long, y0, y1, m, wide=.62, gaps=(), stile=.09):
    """Framed panels between two heights."""
    x, spans = -long/2, []
    for a, b in sorted(gaps)+[(long/2, long/2)]:
        if a-x > .1:
            spans.append((x, a))
        x = max(x, b)
    for a, b in spans:
        n = max(1, int(round((b-a)/wide)))
        w = (b-a)/n
        holes = [rect(a+(i+.5)*w, y0+stile, w-stile, y1-y0-2*stile) for i in range(n)]
        k.plate([(a, y0), (b, y0), (b, y1), (a, y1)], holes, .004, .024, m)
        for q in holes:
            k.rect(q.lo[0], q.lo[1], q.hi[0], q.hi[1], .004, m)
            g = q.grown(-.05)
            k.box(g.lo[0], g.lo[1], .004, g.hi[0], g.hi[1], .015, m, 'b', bevel=.010)


def skirting(k, long, m, high=.14, gaps=()):
    x = -long/2
    for a, b in sorted(gaps)+[(long/2, long/2)]:
        if a-x > .02:
            k.box(x, 0, 0, a, high, .018, m, 'bd', bevel=.006)
        x = max(x, b)


def rail(k, a, b, y, r, m, posts=None, drop=.05):
    """A brass rail along x."""
    k.tube([(a, y, .06), (b, y, .06)], r, m, 10)
    for x in np.linspace(a+.06, b-.06, posts or max(2, int((b-a)/.9)+1)):
        k.tube([(x, y, .06), (x, y-drop*.2, 0)], r*.7, m, 6, cap=False)


def frame(k, name, x, y, w, h, m=('oak', rgb(84, 60, 42), SHINY), z=.0, border=.03, tint=None, deep=.022, mount=None, tilt=0.):
    """A picture on a wall, in the wall's frame, its middle at x, y."""
    with k.at(x, y, z+.004, tilt=tilt):
        k.plate(rect(0, -h/2-border, w+2*border, h+2*border), [rect(0, -h/2, w, h)], 0, deep, m, edge=True)
        if mount:
            k.rect(-w/2, -h/2, w/2, h/2, .006, ('stucco', mount))
            e = min(w, h)*.12
            k.picture(name, -w/2+e, -h/2+e, w/2-e, h/2-e, .008, tint)
        else:
            k.picture(name, -w/2, -h/2, w/2, h/2, .006, tint)


def shelf(k, x0, x1, y, m, deep=.16, thick=.025, brackets=True):
    k.box(x0, y-thick, 0, x1, y, deep, m, 'b', bevel=.004)
    if brackets:
        for x in np.linspace(x0+.08, x1-.08, max(2, int((x1-x0)/.9)+1)):
            k.box(x-.012, y-thick-.10, 0, x+.012, y-thick, deep*.7, m, 'bu')


# ---------------------------------------------------------------------------------------------------- furniture that stays
def table_iron(k, x, z, w=.62, d=None, turn=0., top=('oak', rgb(110, 72, 48), SHINY), round_=False, h=.72):
    """A pub table: cast iron legs, a wooden top with a brass edge."""
    iron = ('gloss', rgb(24, 24, 26))
    d = d or w
    with k.at(x, 0, z, turn=turn):
        if round_:
            k.lathe([(w/2-.004, h-.032), (w/2, h-.026), (w/2, h-.006), (w/2-.008, h)], 28, top)
            k.lathe([(w/2+.001, h-.028), (w/2+.004, h-.02), (w/2+.004, h-.012), (w/2+.001, h-.004)], 28, BRASS, cap=False)
            k.lathe([(.05, .10), (.035, .16), (.05, .30), (.03, .36), (.03, .58), (.06, .66), (.16, .69)], 12, iron, cap=False)
            for i in range(3):
                a = math.tau*i/3+.5
                k.tube([(.03*math.cos(a), .16, .03*math.sin(a)), (.16*math.cos(a), .10, .16*math.sin(a)), (.26*math.cos(a), .02, .26*math.sin(a)), (.29*math.cos(a), .012, .29*math.sin(a))],
                       [.022, .02, .016, .02], iron, 7)
            k.drum(0, 0, w*.36, 0, h)
        else:
            k.box(-w/2, h-.032, -d/2, w/2, h, d/2, top, '', bevel=.008)
            for sx in (-1, 1):
                cx = sx*(w/2-.10)
                for sz in (-1, 1):
                    k.tube([(cx, h-.04, sz*d*.12), (cx, h*.72, sz*d*.30), (cx, h*.45, sz*d*.16), (cx, .20, sz*d*.30), (cx, .02, sz*d*.40)], [.014, .016, .018, .015, .02], iron, 7)
                k.box(cx-.012, h*.42, -d*.18, cx+.012, h*.47, d*.18, iron)
            k.box(-w/2+.10, h*.43, -.012, w/2-.10, h*.46, .012, iron)
            k.solid(-w/2, -d/2, w/2, d/2, 0, h)
    return h


def table_wood(k, x, z, w, d, turn=0., m=('oak', rgb(150, 108, 74)), h=.74, leg=.06, cloth=None):
    with k.at(x, 0, z, turn=turn):
        k.box(-w/2, h-.03, -d/2, w/2, h, d/2, cloth or m, '', bevel=.006)
        if cloth:
            k.box(-w/2-.004, h-.20, -d/2-.004, w/2+.004, h-.001, d/2+.004, cloth, 'ud')
        k.boxes([(sx*(w/2-.05)-leg/2, 0, sz*(d/2-.05)-leg/2, sx*(w/2-.05)+leg/2, h-.03, sz*(d/2-.05)+leg/2) for sx in (-1, 1) for sz in (-1, 1)], m, 'ud')
        for s in (-1, 1):
            k.box(-w/2+.08, h-.12, s*(d/2-.05)-.012, w/2-.08, h-.03, s*(d/2-.05)+.012, m, 'u')
            k.box(s*(w/2-.05)-.012, h-.12, -d/2+.08, s*(w/2-.05)+.012, h-.03, d/2-.08, m, 'u')
        k.solid(-w/2, -d/2, w/2, d/2, 0, h)
    return h


def bench(k, x0, x1, m, pad, deep=.42, high=.46, back=1.05, tilt=.05, ends=True, buttons=True, role='table', table=-1, gap=.66, act='ActSit', cup=None):
    """A bench against a wall, in the wall's frame: boarded front, buttoned pad, padded back. Seats every gap metres."""
    k.box(x0, 0, 0, x1, high-.07, deep-.03, m, 'bd', bevel=.006)
    n = max(1, int(round((x1-x0)/.7)))
    w = (x1-x0)/n
    k.boxes([(x0+i*w+.05, .08, deep-.03, x0+(i+1)*w-.05, high-.13, deep-.02) for i in range(n)], m, 'b')
    for i in range(n):
        a, b = x0+i*w, x0+(i+1)*w
        k.box(a+.004, high-.07, .05, b-.004, high+.012, deep, pad, 'd', bevel=.03)
        k.box(a+.004, high+.05, 0, b-.004, back-.05, .075, pad, 'b', bevel=.03)
        if buttons:
            k.boxes([(a+w*(i+.5)/3-.008, high+.16+(back-high-.30)*j, .072, a+w*(i+.5)/3+.008, high+.176+(back-high-.30)*j, .080) for i in range(3) for j in (0, .5, 1)], pad, 'b')
    k.box(x0, back-.05, 0, x1, back, .09, m, 'b', bevel=.012)
    if ends:
        for x in (x0, x1):
            k.box(x-.02, 0, 0, x+.02, .66, deep-.02, m, 'bd', bevel=.01)
    k.solid(x0, 0, x1, deep, 0, high)
    c = max(1, int((x1-x0)/gap))
    for i in range(c):
        x = x0+(x1-x0)*(i+.5)/c
        k.seat(role, x, deep*.62, 0, act, high-.44, table if not callable(table) else table(x), (x, deep+.32), cup=cup(x) if cup else None)


def counter(k, pts, m, top, high=1.08, over=.06, wide=.52, rail_m=BRASS, plinth=.12, panel=.62):
    """A bar along a line of (x, z). Who comes along it from the first point to the last has the customers on his left."""
    p = np.asarray(pts, float)
    for a, b in zip(p[:-1], p[1:]):
        d = b-a
        l = float(np.hypot(*d))
        turn = math.degrees(math.atan2(d[1], d[0]))
        c = (a+b)/2
        with k.at(c[0], 0, c[1], turn=-turn):               # x along the way, +z ... the customers' side is -z here
            with k.at(0, 0, 0, turn=180):
                k.box(-l/2, plinth, -wide+.04, l/2, high-.05, 0, m, 'ud')
                k.box(-l/2, 0, -wide+.06, l/2, plinth, -.05, ('gloss', rgb(24, 22, 22)), 'ud')
                panels(k, l, plinth, high-.09, m, panel)
                k.box(-l/2-.0, high-.05, -wide, l/2+.0, high, over, top, '', bevel=.014)
                k.box(-l/2, high-.085, 0, l/2, high-.05, over*.6, m, 'bu', bevel=.01)
                if rail_m:
                    with k.at(0, 0, .02):
                        rail(k, -l/2+.05, l/2-.05, .20, .018, rail_m, None, .3)
                k.solid(-l/2, -wide, l/2, over, 0, high)


def chimney(k, w=1.9, deep=.42, open_=(1.15, 1.02), h=2.5, wall=None, brick='brick_dark', beam=('oak', rgb(80, 58, 42)), fire=True):
    """An inglenook in the frame of a wall: breast, hearth, an oak lintel, coals in a basket."""
    ow, oh = open_
    k.plate([(-w/2, 0), (w/2, 0), (w/2, h), (-w/2, h)], [rect(0, 0, ow, oh)], 0, deep, wall, reveal=brick)
    for s in (-1, 1):
        k.poly([(s*w/2, 0, 0), (s*w/2, 0, deep), (s*w/2, h, deep), (s*w/2, h, 0)][::-s], wall)
    k.rect(-ow/2, 0, ow/2, oh+.3, .01, ('brick_dark', rgb(70, 62, 58)), .5)
    k.box(-ow/2-.16, oh-.02, deep-.06, ow/2+.16, oh+.22, deep+.05, beam, '', bevel=.02)
    k.box(-w/2+.1, oh+.22, deep-.02, w/2-.1, oh+.265, deep+.16, beam, '', bevel=.012)
    for s in (-1, 1):                                       # courses of brick round the hole
        k.box(s*(ow/2+.07)-.07, 0, deep-.02, s*(ow/2+.07)+.07, oh-.02, deep+.012, brick, 'b')
    k.box(-w/2-.05, 0, deep, w/2+.05, .05, deep+.42, 'slate', 'bd', bevel=.01)
    k.box(-ow/2, 0, 0, ow/2, .05, deep, 'slate', 'bdlr')
    iron = ('gloss', rgb(16, 16, 18))
    z = deep*.48
    for x in np.linspace(-.24, .24, 9):
        k.tube([(x, .14, z+.13), (x, .30, z+.15)], .007, iron, 5)
    k.tube([(-.26, .30, z+.15), (.26, .30, z+.15)], .009, iron, 6)
    k.tube([(-.26, .14, z+.13), (.26, .14, z+.13)], .009, iron, 6)
    for x in (-.26, .26):
        k.tube([(x, .02, z+.13), (x, .36, z+.14), (x, .40, z+.14)], [.012, .010, .017], iron, 7)
    k.box(-.25, .10, z-.13, .25, .14, z+.12, iron)
    if fire:
        r = np.random.default_rng(6)
        for i in range(64):
            x, y, zz = r.uniform(-.22, .22), .15+r.random()*.12*(1+r.random()), z+r.uniform(-.11, .11)
            s = r.uniform(.028, .05)
            hot = y < .27
            with k.at(x, y, zz, r.random()*90, r.random()*70):
                if hot:
                    k.box(-s, -s*.7, -s, s, s*.7, s, ('coals', rgb(255, 255, 255), LIT), ao=.9)
                else:
                    k.box(-s, -s*.7, -s, s, s*.7, s, ('gloss', rgb(26, 22, 22)))
        k.lamp(0, .36, z+.16, (2.6, .95, .24), .12, name='fire')
    k.solid(-w/2, 0, -ow/2, deep, 0, h)
    k.solid(ow/2, 0, w/2, deep, 0, h)
    k.solid(-ow/2, 0, ow/2, deep, 0, h)
    k.solid(-w/2-.05, deep, w/2+.05, deep+.40, 0, .3)


def radiator(k, x0, x1, y0=.12, y1=.72, m=('gloss', rgb(226, 220, 200))):
    """A cast-iron radiator in a wall's frame."""
    n = int((x1-x0)/.055)
    for i in range(n):
        x = x0+(x1-x0)*(i+.5)/n
        k.box(x-.022, y0, .05, x+.022, y1, .16, m, '', bevel=.018)
    k.tube([(x0-.06, 0, .10), (x0-.06, y0+.05, .10), (x0, y0+.05, .10)], .012, m, 6)
    k.solid(x0-.06, 0, x1, .18, 0, y1)


def plain_door(k, x, m, w=.78, h=2.0, word=None, knob=BRASS, z=.0, panels_=2, frame_m=None):
    """A door that stays shut, in a wall's frame: to the cellar, to the yard, to whoever lives upstairs."""
    fm = frame_m or m
    for s in (-1, 1):
        k.box(x+s*(w/2+.035)-.045, 0, 0, x+s*(w/2+.035)+.045, h+.03, .035, fm, 'bd', bevel=.006)
    k.box(x-w/2-.08, h+.0, 0, x+w/2+.08, h+.09, .035, fm, 'b', bevel=.006)
    k.rect(x-w/2, 0, x+w/2, h, .008, m)
    for j in range(panels_):
        a, b = x-w/2+.09+(w-.09)*j/panels_, x-w/2+.09+(w-.09)*(j+1)/panels_-.09
        for lo, hi in ((.18, h*.42), (h*.42+.10, h-.11)):
            k.box(a, lo, .008, b, hi, .018, m, 'b', bevel=.008)
    with k.at(x+w/2-.07, 1.0, .008, tilt=90):
        k.lathe([(.022, 0), (.022, .004), (.008, .010), (.008, .03), (.022, .036), (.025, .05), (0, .062)], 10, knob, cap=False)
    if word:
        k.picture(word, x-.16, h*.76, x+.16, h*.76+.10, .02)


def mouldings(k, w, d, h, m, cornice=.10, y=0.):
    """A plaster cornice all round."""
    x0, x1, z1, z0 = -w/2, w/2, -WALL, -WALL-d
    c = cornice
    k.sweep([(x0, z0), (x1, z0), (x1, z1), (x0, z1)], [(0, y+h-c), (.02, y+h-c), (.03, y+h-c*.7), (c*.75, y+h-c*.2), (c, y+h-.012), (c, y+h)], m, side=-1.)      # inwards: side -1, or it shows its back


def hole(x0, y0, x1, y1):
    return Hole([(x0, y0), (x1, y0), (x1, y1), (x0, y1)])
