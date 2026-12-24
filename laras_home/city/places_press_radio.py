"""Radio Kingsmere 97.1: a studio like a crate, set down in the Weights and Measures Office of 1904, with a window to the street,
glass to the producer, a red light that means it, and eleven records."""
import math
import os
from random import Random

import numpy as np
from shapely.geometry import Polygon
from shapely.geometry import box as area
from shapely.ops import unary_union

import paint_b_shop  # noqa: F401
from kit import Hole, arch, disc, rgb
from places_d import shaped_window
from places_press import (BLACKG, BRASS, BULB, CHAR, G, IRON, OAK, OAKD, PAPER, STEEL, TUBE, foot, on_ground, pinned, times)
from room_kit import ALWAYS, FRONT, LIT, SHINY, WALL
from room_parts import door_frame, door_leaf, frame, front_wall, hole, radiator, steps_out
from things_card import hang_shut

STONE, STONED = ('limestone', rgb(236, 226, 206)), ('limestone', rgb(204, 192, 168))
BLUE, YELLOW = (G, rgb(30, 84, 170), SHINY), (G, rgb(248, 206, 60), SHINY)
CHIP, CHIPD = ('oak', rgb(226, 178, 96)), ('oak', rgb(176, 128, 66))
FELT, FOAM, FOAM2 = ('felt', rgb(150, 128, 112)), (G, rgb(74, 72, 78)), (G, rgb(196, 138, 52))
BOX = -.34, 4.0, -.72, -4.46, 2.74                             # the studio: x from, to, z from, to, how high; walls a hand thick
SKIN = .13
IN_ = BOX[0]+SKIN, BOX[1]-.02, BOX[2]-SKIN, BOX[3]+SKIN, 2.52  # and what is left inside
SEE = .16, 3.72, .98, 2.26                                    # both its windows: x from, to, y from, to
WAY = -3.96, .84                                              # its door: the middle, how wide
DESK = 1.22, 2.96, -1.48, -3.52, .76                          # the table: x from, to, z from, to, how high
HOST, GUEST = (3.44, -2.50), (.74, -2.50)                     # who talks, who is talked to
DEMO = os.environ.get('PRESS_DEMO')                           # what only C++ shows, for pictures without the game


def foam(k, x0, y0, x1, y1, m, m2=None, size=.115, high=.052, skip=()):
    """Pyramids of foam on a wall, in its frame; m2 for some of the squares. skip: (x0, y0, x1, y1) left bare."""
    nx, ny = max(1, int(round((x1-x0)/size))), max(1, int(round((y1-y0)/size)))
    a, b = (x1-x0)/nx, (y1-y0)/ny
    two = ([], [])
    for i in range(nx):
        for j in range(ny):
            u, v = x0+i*a, y0+j*b
            if any(u+a > s[0]+.01 and u < s[2]-.01 and v+b > s[1]+.01 and v < s[3]-.01 for s in skip):
                continue
            c = (u+a/2, v+b/2, high)
            p = [(u, v, .004), (u+a, v, .004), (u+a, v+b, .004), (u, v+b, .004)]
            which = two[1] if m2 and (i//5+j//5) % 2 else two[0]
            for q in range(4):
                which.append((p[q], p[(q+1) % 4], c))
    for q, mm in zip(two, (m, m2)):
        if q:
            t = np.array(q, float)
            n = np.cross(t[:, 1]-t[:, 0], t[:, 2]-t[:, 0])
            n /= np.linalg.norm(n, axis=1, keepdims=True)
            k._put(t.reshape(-1, 3), np.repeat(n, 3, 0), mm, 1., None, np.arange(len(t)*3).reshape(-1, 3))


def radio(k):
    s, r = k.site, Random(97)
    w, d, h = s.w, s.d, min(s.h, 4.92)
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    off = x1-4.0                                              # the plan is drawn for a room of eight metres; the studio keeps to the right wall
    door, fan, big = radio_front(k, s, off)
    radio_shell(k, s, h, off, [door, fan, big])
    with k.at(off, 0, 0):
        crate(k)
        studio(k)
        gallery(k, h)
    lobby(k, x0, off, h)
    library_of_eleven(k, r, x0, x1, zb, h)
    dx = door.c[0]
    k.boundary([(dx-.46, dx+.46)])
    k.tread((0, 0, zf+.35), (0, 0, zb), w/2)
    k.marks.update(eye=(x0+1.6, 1.7, -4.9), name='Radio Kingsmere 97.1', height=h)


# ---------------------------------------------------------------------------------------------------- the house
def radio_front(k, s, off):
    """Weights and Measures, 1904: honest stone, one arch for the public and one for the light. The light box came in 1986."""
    dx = float(np.clip(s.door, -s.w/2+.85, -s.w/2+1.9))
    door, fan = hole(dx-.52, 0, dx+.52, 2.26), arch(dx, 2.42, 1.04, .92, .52)
    big = arch(1.94+off, .74, 3.62, 3.26, .92)
    top = min(s.head, 5.4)
    low = foot(s)
    front_wall(k, [door, fan, big], STONE, y0=low, y1=s.head)
    with k.of(group=FRONT):
        a, b = s.left, s.right
        for u, v in ((a, dx-.62), (dx+.62, b)):
            k.box(u, low, 0, v, .46, .09, ('granite', rgb(150, 150, 154)), 'bd', bevel=.02)
        y = .46
        while y < top-.62:                                    # courses, their joints cut deep
            for i, x in enumerate(np.arange(a-(.45 if int(y*10) % 2 else 0), b, .92)):
                u, v = max(a, x)+.008, min(b, x+.92)-.008
                if v-u < .08:
                    continue
                c = [(u, v)]
                for q in (door, fan, big):
                    lo, hi = q.lo[0]-.24, q.hi[0]+.24
                    if y+.42 > q.lo[1]-.02 and y < q.hi[1]+.24:
                        c = [t for e, f in c for t in ((e, min(f, lo)), (max(e, hi), f)) if t[1]-t[0] > .06]
                for e, f in c:
                    k.box(e, y+.008, 0, f, y+.412, .035, STONE if (i+int(y*3)) % 3 else STONED, 'b', bevel=.012)
            y += .42
        for q in (fan, big):                                  # stones of the arches, and a key in each
            k.around(q, .20, 0, .055, STONE)
            t = q.hi[1]
            k.plate([(q.c[0]-.12, t-.02), (q.c[0]+.12, t-.02), (q.c[0]+.17, t+.30), (q.c[0]-.17, t+.30)], [], 0, .11, STONED, edge=True)
        for e in (-1, 1):
            k.box(dx+e*.62-.10, .46, 0, dx+e*.62+.10, 2.34, .055, STONE, 'b', bevel=.012)
        k.box(door.lo[0]-.22, 2.28, 0, door.hi[0]+.22, 2.40, .10, STONED, 'b', bevel=.012)
        k.box(big.lo[0]-.24, big.lo[1]-.14, 0, big.hi[0]+.24, big.lo[1], .16, STONED, 'b', bevel=.016)
        for y, z in ((top-.16, .22), (top-.28, .14), (top-.60, .06)):
            k.box(a, y, 0, b, y+.11, z, STONE, 'b', bevel=.014)
        k.picture('ra_lintel', a+.52, top-.485, a+3.02, top-.165, .006)
        k.picture('ra_yard', big.lo[0]+.10, .508, big.lo[0]+1.05, .588, .0135)
        k.box(big.lo[0]+.08, .495, 0, big.lo[0]+1.07, .601, .011, BRASS, 'b')
        # the light box, on two brackets the architect of 1904 did not foresee
        cx, wide = big.c[0]+.02, 3.10
        y0, y1 = big.hi[1]+.08, big.hi[1]+.08+wide*120/700
        k.box(cx-wide/2-.03, y0-.03, .06, cx+wide/2+.03, y1+.03, .30, ('alu', rgb(180, 182, 184)), '', bevel=.01)
        k.picture('ra_fascia', cx-wide/2, y0, cx+wide/2, y1, .302, flags=ALWAYS)
        for e in (-1, 1):
            k.box(cx+e*1.1-.03, y0+.1, 0, cx+e*1.1+.03, y1-.1, .07, IRON, 'b')
        for x in (cx-1.0, cx+1.0):
            k.lamp(x, y0-.10, .42, (.40, .62, 1.05), .35)
        k.box(dx+.84, 1.18, .055, dx+1.14, 1.56, .075, IRON, 'b', bevel=.004)
        k.picture('ra_hours', dx+.86, 1.20, dx+1.12, 1.54, .0775)
        # a loudspeaker for whoever waits for the bus
        k.box(dx+.86, 2.02, .04, dx+1.12, 2.34, .22, (G, rgb(196, 192, 180)), 'b', bevel=.02)
        k.boxes([(dx+.89, 2.06+i*.034, .22, dx+1.09, 2.075+i*.034, .224) for i in range(7)], CHAR, 'b')
        k.tube([(dx+.99, 2.34, .10), (dx+.99, 2.7, .05), (dx+.99, top-.7, .05)], .008, CHAR, 5)
        k.lathe([(0, -.06), (.045, -.045), (.06, 0), (.045, .03)], 14, ('stucco', rgb(255, 226, 178), LIT), (dx, 2.18, .16), ao=.5, cap=False)
        k.tube([(dx, 2.30, 0), (dx, 2.32, .10), (dx, 2.21, .16)], .012, BRASS, 7)
    k.lamp(dx, 2.10, .22, times(BULB, .8), .06)
    paint = (G, rgb(28, 62, 122), SHINY)
    door_frame(k, door, paint, z=-.12, wide=.05, step=None)
    steps_out(k, door, 'granite')
    door_leaf(k, door, paint, glass=(1.02, 2.02), wide=.05, panels=1, left=True, knob=BRASS)
    hang_shut(k, 'radio', dx, 1.46)
    shaped_window(k, fan, paint, [area(dx-.015, 0, dx+.015, 9)], z=-.14, rim=.045, sun=(dx-.42, 2.46, dx+.42, 3.10))
    c = big.c[0]
    shaped_window(k, big, paint, [area(c-.60, 0, c-.56, 9), area(c+.56, 0, c+.60, 9), area(-9, 2.78, 9, 2.83)], z=-.14, rim=.06,
                  sun=(big.lo[0]+.1, big.lo[1]+.06, big.hi[0]-.1, big.hi[1]-.42))
    k.use('door', dx, 1.0, -.4)
    return door, fan, big


def radio_shell(k, s, h, off, holes):
    w, d = s.w, s.d
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    edge = off+BOX[0]+.1
    with k.papered('quarry', 1.5):
        k.floor(x0, -4.62, edge, zf, 0, None)
        k.floor(edge, BOX[2]-.05, x1, zf, 0, None)
    with k.papered('ra_carpet', 1.0):
        k.floor(x0, zb, x1, -4.62, 0, None)
        k.floor(edge, -4.62, x1, BOX[2]-.05, 0, None)
    with k.papered('whitewash', 1.5, rgb(236, 232, 220)):
        k.floor(x0, zb, x1, zf, h, None, up=False)
    dado, belt = 1.46, 1.56
    tile, line, paper = ('metro', rgb(226, 214, 178)), ('metro', rgb(110, 36, 34)), ('whitewash', 1.3, rgb(122, 146, 158))
    rail_ = ('oak', rgb(120, 80, 54), SHINY)
    for side, long, cut in (('left', d, ()), ('right', d, ()), ('back', w, ()), ('front', w, [Hole(q.p[::-1]*(-1, 1)) for q in holes])):
        with k.against(side):
            for (y0, y1), m in (((0, dado), tile), ((dado, belt), line), ((belt, h), paper)):
                xs = [-long/2]+sorted(float(q.c[0]) for q in cut)+[long/2]
                band = [area(a, y0, b, y1).difference(unary_union([Polygon(q.p) for q in cut])) for a, b in zip(xs[:-1], xs[1:])]          # cut through every opening: no holes in a face
                for g in [e for q in band for e in getattr(q, 'geoms', [q]) if e.area > 1e-4]:
                    p = np.array(g.exterior.coords)[:-1]
                    p = np.c_[p if g.exterior.is_ccw else p[::-1], np.zeros(len(p))]
                    if m is paper:
                        with k.papered(*m):
                            k.poly(p, None, n=(0, 0, 1.))
                    else:
                        k.poly(p, m, n=(0, 0, 1.))
            for q in cut:                                     # the wall's own thickness round an opening
                p = q.p if Polygon(q.p).exterior.is_ccw else q.p[::-1]
                e, z = np.roll(p, -1, 0), np.zeros(len(p))
                f = np.stack([np.c_[p, z], np.c_[p, z-.21], np.c_[e, z-.21], np.c_[e, z]], 1)
                k.quads(f[:, ::-1], ('stucco', rgb(226, 220, 204)))
            if side != 'front':
                k.box(-long/2, belt-.01, 0, long/2, belt+.05, .03, rail_, 'b', bevel=.008)
    c = .24                                                   # plaster of 1904 under the ceiling
    k.sweep([(x0, zb), (x1, zb), (x1, zf), (x0, zf)], [(0, h-c-.10), (.03, h-c-.10), (.03, h-c), (.07, h-c*.7), (c*.75, h-c*.2), (c, h-.03), (c, h)], ('gloss', rgb(224, 220, 206)), side=-1.)
    for i, m in enumerate((BLUE, YELLOW, BLUE)):              # the colours of 1986: in at the door, along the wall, and up it
        y, t = 1.78+i*.13, (.085, .05, .035)[i]
        with k.against('left'):
            e = .55+i*.13                                     # x of this frame runs from the street to the back
            k.box(-d/2, y, 0, e, y+t, .004, m, 'b')
            k.box(e-t, y, 0, e, h-.42, .004, m, 'b')


# ---------------------------------------------------------------------------------------------------- the crate
def crate(k):
    """A room in a room: chipboard, felt and air, on rubber feet, so that nobody hears the buses."""
    ax, bx, az, bz, H = BOX
    sx0, sx1, sy0, sy1 = SEE
    zc, wide = WAY
    # ---- outside, left: boards with battens; the door is in it
    with k.at(ax, 0, 0, turn=-90):                            # x of this frame is z of the room, its z points to the lobby
        o = hole(zc-wide/2, .06, zc+wide/2, 2.08)
        k.plate([(bz, .06), (az, .06), (az, H), (bz, H)], [o], -SKIN, 0, CHIP, reveal=FELT)
        k.box(bz, 0, -.02, o.lo[0], .06, -.004, CHAR, 'b')
        k.box(o.hi[0], 0, -.02, az, .06, -.004, CHAR, 'b')
        for x in (bz+.03, o.lo[0]-.05, o.hi[0]+.05, -2.45, -1.55, az-.03):
            k.box(x-.028, .06, 0, x+.028, H, .022, CHIPD, 'b', bevel=.004)
        for y, runs in ((.09, ((bz, o.lo[0]), (o.hi[0], az))), (H-.03, ((bz, az),))):
            for a, b in runs:
                k.box(a, y-.03, 0, b, y+.03, .024, CHIPD, 'b', bevel=.004)
        k.solid(bz, -SKIN, o.lo[0], 0, 0, H, True)
        k.solid(o.hi[0], -SKIN, az, 0, 0, H, True)
        k.box(zc-.44, 2.20, 0, zc+.44, 2.47, .10, IRON, 'b', bevel=.012)                                 # over the door: the sign
        k.picture('ra_onair', zc-.40, 2.215, zc+.40, 2.45, .1022, flags=ALWAYS)
        k.mark('air_lamp', zc, 2.3325, .1048, 0)
        k.letters('STUDIO', -2.0, 2.44, .0, .12, CHAR, w=.018, deep=.0, lift=.002, backs=False)
        pinned(k, 'ra_names', o.hi[0]+.40, 1.56, .42, .53, .004, -1)
        pinned(k, 'ra_mute', o.hi[0]+.40, 2.03, .33, .22, .004, 1.5)
        k.use('ra_names', o.hi[0]+.40, 1.55, .35, 1.0)
        frame(k, 'ra_poster0', -2.00, 1.62, .56, .784, OAKD, z=.004)
        frame(k, 'ra_poster1', -1.10, 1.62, .56, .784, OAKD, z=.004)
    # ---- the door, a hand thick, stands open against the boards; a porthole in it
    with k.at(ax-.05, 0, zc-wide/2-.02, turn=100):
        a = wide-.02
        k.plate([(0, .02), (a, .02), (a, 2.05), (0, 2.05)], [disc(a/2, 1.50, .16, 24)], -.04, .04, CHIP, front=True, back=True, edge=True, reveal=CHAR)
        k.put('np_pane', a/2, 1.50, 0, scale=(.33/.9, .33/1.3, 1))
        for e in (-1, 1):
            with k.at(a/2, 1.50, e*.04, tilt=90*e):
                k.lathe([(.195, 0), (.195, .012), (.165, .016), (.160, .0)], 24, STEEL, cap=False)
            k.box(a-.13, .92, min(e*.04, e*.075), a-.10, 1.22, max(e*.04, e*.075), STEEL, '', bevel=.006)
            k.box(.05, .10, min(e*.04, e*.046), a-.05, .42, max(e*.04, e*.046), ('alu', rgb(180, 182, 180)), '')
        k.solid(0, -.05, a, .05, 0, 2.05)
    # ---- its two windows: to the street, to the producer; three panes, doubled, hung a little askew against the echo
    for z, turn in ((az, 0), (bz, 180)):
        with k.at(0, 0, z, turn=turn):
            a, b = (ax, bx) if turn == 0 else (-bx, -ax)
            o = hole(*((sx0, sy0, sx1, sy1) if turn == 0 else (-sx1, sy0, -sx0, sy1)))
            k.plate([(a, 0), (b, 0), (b, H), (a, H)], [o], -SKIN, 0, CHIP if turn else ('felt', rgb(96, 100, 116)), reveal=FELT)
            f = CHIPD if turn else (G, rgb(60, 62, 70))
            for x in (o.lo[0]-.03, o.hi[0]+.03):
                k.box(x-.035, sy0-.07, 0, x+.035, sy1+.07, .03, f, 'b', bevel=.005)
            for y in (sy0-.035, sy1+.035):
                k.box(o.lo[0]-.06, y-.035, 0, o.hi[0]+.06, y+.035, .035, f, 'b', bevel=.005)
            n, w = 3, o.hi[0]-o.lo[0]
            for i in range(n):
                for zz, lean in ((-.02, 1.5), (-SKIN+.02, -1.5)):
                    k.put('np_pane', o.lo[0]+w*(i+.5)/n, (sy0+sy1)/2, zz, 0, lean, scale=((w/n-.034)/.9, (sy1-sy0)/1.3, 1))
            for i in range(1, n):
                x = o.lo[0]+w*i/n
                k.box(x-.014, sy0, -SKIN+.01, x+.014, sy1, -.01, f, 'ud')
            k.solid(a, -SKIN, b, 0, 0, H, True)
    k.floor(ax, bz, bx, az, H, ('felt', rgb(140, 128, 100)))
    # ---- on top of it: the letters of the roadshow of 1978, lit from inside, and what has nowhere else to go
    with k.at(0, H, az-.10):
        k.box(.40, 0, -.10, 3.50, .035, .06, CHIPD, 'd')
        k.letters('97.1', 1.94, .23, -.06, .54, ('stucco', rgb(226, 44, 34), ALWAYS), w=.075, deep=.07, wide=1.02, lift=.0, backs=False)           # between the bars of the arch
        for x in (1.62, 2.26):
            k.box(x-.012, .03, -.02, x+.012, .25, .0, IRON)
        for x in (1.0, 2.9):
            k.lamp(x, .45, .25, (.95, .34, .20), .3)
    for i in range(4):
        k.box(.2+i*.62, H, -2.9, .78+i*.62, H+.16+.05*(i % 2), -1.9, ('felt', rgb(196, 176, 110)), 'd', bevel=.03)
    k.put('np_heap3', 3.3, H, -3.6)
    k.put('ra_speaker', -.05, H, -3.0, -80)
    k.put('ra_speaker', -.05, H, -1.2, -98)
    k.box(.1, H, -4.3, .9, H+.42, -3.8, ('stucco', rgb(196, 160, 104)), 'd', bevel=.004)


def studio(k):
    """Inside: foam in two colours, a table nobody planned, two chairs, two microphones, and a red eye that says when."""
    x0, x1, z0, z1, H = IN_
    zc, wide = WAY
    sx0, sx1, sy0, sy1 = SEE
    dark = ('felt', rgb(120, 108, 108))
    with k.papered('ra_holes', .82, rgb(196, 190, 176)):
        k.floor(x0, z1, x1, z0, H, None, up=False)
    with k.at(x0, 0, 0, turn=90):                             # the door's side; x of this frame is -z. Felt below, foam above
        a, b = -z0, -z1
        o = (-zc-wide/2, 0, -zc+wide/2, 2.08)
        k.rect(a, 0, o[0], H, 0, dark)
        k.rect(o[2], 0, b, H, 0, dark)
        k.rect(o[0], o[3], o[2], H, 0, dark)
        c = -GUEST[1]-.12                                     # the clock, where who talks can see it
        foam(k, a+.05, 1.02, b-.02, H-.03, FOAM, FOAM2, skip=[(o[0]-.06, 0, o[2]+.06, 2.16), (c-.32, 1.64, c+.32, 2.30)])
        k.box(c-.30, 1.68, 0, c+.30, 2.28, .05, IRON, 'b', bevel=.01)
        k.mark('air_clock', c, 1.98, .052, 0)
    with k.at(x1, 0, 0, turn=-90):                            # behind him: foam, and what is stuck to it; x of this frame is z
        a, b = z1, z0
        k.rect(a, 0, b, H, 0, dark)
        foam(k, a+.02, .96, b-.02, H-.03, FOAM2, FOAM, skip=[(-3.40, 1.45, -2.86, 1.98), (-2.02, 1.50, -1.40, 2.0)])
        pinned(k, 'ra_rota', -3.13, 1.715, .52, .35, .05, 1)
        pinned(k, 'ra_kettle_note', -1.71, 1.75, .33, .20, .05, -2)
    for z, turn in ((z0, 180), (z1, 0)):
        with k.at(0, 0, z, turn=turn):
            a, b = (x0, x1) if turn == 0 else (-x1, -x0)
            u, v = (sx0, sx1) if turn == 0 else (-sx1, -sx0)
            for q in ((a, 0, b, sy0), (a, sy1, b, H), (a, sy0, u, sy1), (v, sy0, b, sy1)):
                k.rect(*q, 0, dark)
            k.box(u-.05, sy0-.05, 0, v+.05, sy0, .05, CHIPD, 'b', bevel=.006)
            foam(k, a+.02, .30, b-.02, sy0-.06, FOAM, size=.14)
    # ---- the table: a door on trestles, made longer whenever somebody had wood
    a, b, c, e, y = DESK
    k.box(a, y-.044, e, b, y-.003, c, CHIP, '', bevel=.010)
    with k.papered('birch', 1.2, rgb(214, 190, 150)):
        k.floor(a+.012, e+.012, b-.012, c-.012, y, None)
    for x, z in ((a+.10, c-.12), (b-.10, c-.12), (a+.10, e+.12), (b-.10, e+.12)):
        k.box(x-.04, 0, z-.04, x+.04, y-.04, z+.04, CHIPD, 'ud')
    k.box(a+.12, .36, e+.14, a+.16, y-.04, c-.14, CHIPD)
    k.solid(a, e, b, c, 0, y+.1)
    for i in range(5):                                        # cables: they have gone down here since 1976
        x, z = 2.1+.1*i, -2.2-.12*i
        k.tube([(x, y-.03, z), (x-.05+.03*i, .30, z+.05), (x+.12, .02, z-.10*i), (x+.3, .012, e+.15), (2.6, .012, -4.30)], .007,
               (CHAR, (G, rgb(120, 40, 36)), CHAR, (G, rgb(70, 74, 90)), CHAR)[i], 5, cap=False)
    mixer(k, 2.20, 2.90, -2.98, -2.02, y)
    k.mark('ra_fa', *slot(0, 0.), -90)
    k.mark('ra_fb', *slot(0, 1.), -90)
    for i, z in enumerate((-1.74, -3.26)):                    # decks on both sides of it
        k.put('ra_deck', 2.55, y, z, -90)
        k.mark(f'ra_disc{i}', 2.55, y+.081, z-.055, -90)
        k.mark(f'ra_arm{i}', 2.55-.13, y+.079, z+.165, -90)
    k.put('ra_carts', 2.02, y, -1.70, 90)
    k.put('ra_carousel', 1.96, y, -3.36, 20)
    k.put('np_swindon', 1.50, y, -3.27, 38)
    k.put('ra_mic', 2.10, y, -3.02, 62, tint=rgb(200, 40, 34))
    k.put('ra_mic', 1.92, y, -2.06, -98, tint=rgb(40, 90, 190))
    k.mark('air_mike', 1.10, 1.18, -2.44, -90)
    k.put('ra_cans', 1.44, y, -2.52, 100)
    k.put('mug', 2.86, y, -3.42, 40, tint=rgb(230, 226, 210))
    k.put('mug', 1.40, y, -2.86, 200, tint=rgb(60, 110, 180))
    with k.at(1.44, y, -2.14, turn=82):                       # the guest's script. It lies in the lamp's own light, so it is of the room and no copy
        for i, (u, v, t) in enumerate(((.02, .01, 7), (-.015, -.012, -5), (.004, 0, 2))):
            with k.at(u, i*.0045, v, turn=t):
                k.box(-.105, 0, -.148, .105, .0040, .148, PAPER, 'd')
                if i == 2:
                    k.lying('np_copy0', -.095, -.135, .095, .135, .0064)
    k.mark('ra_rack', 1.60, y, -1.80, -90)
    k.put('ra_crate', 1.60, y, -1.80, -90)
    if DEMO:
        for i in range(11):
            k.put(f'ra_sleeve{i}', 1.60-.135+i*.024, y+.016, -1.80, -90, 7)
        for i, z in enumerate((-1.74, -3.26)):
            k.put('ra_platter', 2.55, y+.081, z-.055, 30)
            k.put('ra_arm', 2.55-.13, y+.079, z+.165, -70)
        for i in range(10):
            k.put('ra_fader', *slot(i, (.8, .1, .9, .2, .1, .1, .3, .0, .1, .1)[i]), -90, tint=(rgb(200, 40, 34), rgb(40, 90, 190), rgb(240, 240, 236), rgb(240, 240, 236), rgb(250, 200, 50))[min(4, i)])
        k.put('ra_eye_on', 1.78, y+.034, -2.50)
    # ---- chairs, lamps, the bin
    k.put('ra_chair', HOST[0], 0, HOST[1], -90, tint=rgb(46, 54, 78))
    k.seat('work', HOST[0], HOST[1], -90, 'ActSitTalk', .05, 60, (HOST[0]+.05, HOST[1]-1.35), post='presenter')
    k.put('np_chair', GUEST[0], 0, GUEST[1], 90, tint=rgb(120, 60, 34))
    k.mark('ra_guest', GUEST[0], 0, GUEST[1], 90)
    k.use('ra_mike', GUEST[0]+.10, .95, GUEST[1], 1.15)
    k.put('np_crane', 2.88, y, -3.02, -62, tint=rgb(200, 60, 40))
    k.lamp(2.70, y+.44, -2.86, times(BULB, .80), .05, (-.25, -1, .35), -.25, .6)
    k.put('np_crane', 2.06, y+.30, -1.66, -100, tint=rgb(70, 74, 80))                                      # on the cart machine, over the rack
    k.lamp(1.84, y+.76, -1.70, times(BULB, .72), .05, (-.35, -1, -.05), -.25, .6)
    for x, z in ((1.0, -3.7), (3.1, -1.35)):                  # two bulkheads turned down low
        k.lathe([(0, -.075), (.10, -.065), (.13, -.02), (.13, 0)], 18, ('stucco', rgb(255, 210, 150), LIT), (x, H, z), ao=.12, cap=False)
        k.lamp(x, H-.14, z, times(BULB, .75), .12)
    k.lamp(BOX[0]-.22, 2.30, zc, (1.05, .055, .03), .16)      # the sign: red on the boards, on the floor before the door, on who waits
    k.put('np_bin', 3.62, 0, -3.72)
    k.lathe([(.040, 0), (.040, .030), (.030, .034), (0, .034)], 16, IRON, (1.78, y, -2.50), cap=False)              # the red eye on the table, for both of them
    k.mark('ra_eye', 1.78, y+.034, -2.50, 90)


def slot(i, up):
    """Where the cap of fader i stands: up 0 closed (near him) .. 1 open (away from him)."""
    t = .10+.80*up
    x = 2.88-.055-t*.382
    return x, DESK[4]+.030+(2.84-x)*.19+.005, -2.13-i*.0835


def mixer(k, xa, xb, za, zb, y):
    """The desk: ten faders, needles, and a strip of tape that says what they are thought to do. He sits at xb."""
    steel, end = (G, rgb(74, 82, 92)), ('teak', rgb(150, 100, 64))
    low, up = xb-.02, xa+.14

    def f(x):
        return y+.030+(xb-.06-x)*.19                          # the slope
    k.quads([[(low, f(low), zb), (low, f(low), za), (up, f(up), za), (up, f(up), zb)]], steel)
    k.quads([[(low, y, zb), (low, y, za), (low, f(low), za), (low, f(low), zb)]], (G, rgb(44, 48, 54)))
    h0, h1 = f(up), f(up)+.135                                # the bridge with the needles, leaning to him
    k.quads([[(up, h0, zb), (up, h0, za), (up-.045, h1, za), (up-.045, h1, zb)], [(up-.045, h1, zb), (up-.045, h1, za), (xa, h1, za), (xa, h1, zb)], [(xa, y, za), (xa, y, zb), (xa, h1, zb), (xa, h1, za)]], steel)
    side = [(low+.02, y), (low+.02, f(low)+.012), (up+.012, f(up)+.012), (up-.030, h1+.012), (xa-.01, h1+.012), (xa-.01, y)]
    for z, s in ((zb, 1), (za, -1)):                          # cheeks of teak
        z0, z1 = min(z, z+s*.022), max(z, z+s*.022)
        k.plate(side if Polygon(side).exterior.is_ccw else side[::-1], [], z0, z1, end, back=True, edge=True)
    with k.at(xa, 0, (za+zb)/2, turn=-90):                    # its back, which is what a guest looks at
        k.picture('ra_back', -.45, y+.025, .45, y+.225, .0024)
    t = math.degrees(math.atan2(.19, 1))
    with k.at(low, f(low), (za+zb)/2, turn=90), k.at(tilt=-(90-t)):                                      # the slope as a page: x along -z, y up it
        for i in range(10):
            x = (zb+za)/2-(-2.13-i*.0835)
            k.box(x-.0035, .055, 0, x+.0035, .445, .0022, BLACKG, 'b')
            k.boxes([(x-.022, .075+j*.044, 0, x-.012, .0765+j*.044, .0022) for j in range(9)], PAPER, 'b')
            k.box(x-.018, .010, 0, x+.018, .034, .006, (G, (rgb(200, 40, 34), rgb(230, 226, 214))[i > 1]), 'b', bevel=.002)
        k.picture('ra_strip', -.405, .452, .430, .490, .0024)
    with k.at(up, h0, (za+zb)/2, turn=90, tilt=-18.4):
        for i in range(2):
            x = -.27+i*.30
            k.box(x-.085, .016, 0, x+.085, .124, .010, BLACKG, 'b', bevel=.003)
            k.picture('ra_vu', x-.078, .022, x+.078, .118, .0124, flags=ALWAYS)
            k.mark(f'ra_vu{i}', x, .030, .0146, 0)
            if DEMO:
                k.put('ra_needle', x, .030, .0146, 0, 0, 20-i*30, scale=1.4)
        for i in range(8):
            with k.at(.17+(i % 4)*.062, .092-.052*(i//4), 0, tilt=90):
                k.lathe([(.013, 0), (.012, .014), (0, .015)], 12, (G, (rgb(200, 60, 40), rgb(60, 100, 170), rgb(230, 226, 214), rgb(240, 200, 60))[i % 4]), cap=False)


# ---------------------------------------------------------------------------------------------------- behind the glass, before the door
def gallery(k, h):
    """The other side of the glass: who holds up the sheet, answers the telephone, and has the biscuits."""
    z = BOX[3]
    with k.at(1.85, 0, z-.42):
        k.box(-1.55, .72, -.36, 1.55, .76, .36, CHIP, '', bevel=.008)
        for x in (-1.45, 0, 1.45):
            k.box(x-.03, 0, -.32, x+.03, .72, .32, CHIPD, 'ud')
        k.solid(-1.55, -.36, 1.55, .36, 0, .8)
        k.put('ra_jacks', -1.10, .76, .16, 180)
        k.put('telephone', -.62, .76, -.02, 160, tint=rgb(200, 60, 40))
        k.put('telephone', -.36, .76, .04, 186, tint=rgb(226, 220, 200))
        k.put('ra_speaker', 1.28, .76, .10, 200)
        k.put('np_heap0', .72, .76, -.02, 176)
        k.put('mug', .42, .76, .14, 20, tint=rgb(230, 190, 60))
        k.put('ra_cans', .96, .76, -.12, 150)
        k.put('np_crane', .62, .76, .22, 196, tint=rgb(40, 90, 170))
        k.box(-.17, .7605, -.24, .13, .7625, .04, OAKD, 'd')
        k.mark('air_sheet', -.02, .764, -.10, 180)
        k.use('ra_sheet', -.02, .95, -.45, 1.0)
    k.lamp(2.42, 1.20, z-.40, times(BULB, .70), .05, (0, -1, -.2), -.25, .6)
    k.mark('air_window', 1.94, 1.62, z, 180)
    k.put('np_chair', 1.75, 0, z-1.22, 6, tint=rgb(70, 84, 72))
    k.seat('work', 1.75, z-1.20, 0, 'ActSit', .03, 61, (1.05, z-1.45), post='producer')
    k.put('ra_chair', 2.75, 0, z-1.42, -30, tint=rgb(90, 50, 36))
    k.drum(2.75, z-1.42, .22, 0, .6)
    with k.at(0, 0, z, turn=180):
        pinned(k, 'ra_mugs', -.55, 2.50, .24, .18, .004, 2)
        pinned(k, 'np_note4', -3.4, 2.50, .16, .16, .004, -4)
    for i, zz in enumerate((z-1.10, z-1.82)):                 # tape machines along the right wall, one of them warm
        k.put('ra_reel', 3.64, 0, zz, -90)
        k.solid(3.30, zz-.32, 4.0, zz+.32, 0, 1.2)
        with k.at(3.64, 0, zz, turn=-90), k.at(0, .62, .28, tilt=-62):
            for j, x in enumerate((-.145, .145)):
                k.mark(f'ra_spool{i}{j}', x, .40, .036, 0)
                if DEMO:
                    k.put('ra_spool', x, .40, .026)
    for i in range(2):
        k.put('ra_rack', 3.70, 0, z-2.52-i*.56, -90)
    k.solid(3.42, z-3.36, 4.0, z-2.24, 0, 1.9, True)
    y = 3.02                                                  # a lamp on long wires out of the dark of 1904
    for e in (-.55, .55):
        k.tube([(1.75+e, y, z-1.45), (1.75+e, h, z-1.45)], .003, STEEL, 4, cap=False)
    k.put('np_batten', 1.75, y, z-1.45)
    for e in (-.4, .4):
        k.lamp(1.75+e, y-.47, z-1.45, times(TUBE, 1.15), .22)
    k.lamp(3.0, 1.4, z-1.4, (.10, .30, .16), .2)


def lobby(k, x0, off, h):
    """Where one waits: a desk, a sofa of 1976, second prize, and the door one must not open while it is red."""
    k.put('ra_globe', x0+1.75, h, -2.30)
    k.lamp(x0+1.75, h-1.05, -2.30, times(BULB, 4.2), .20)
    with k.at(off+BOX[0]-.02, 0, -1.72, turn=-90):            # the sofa, its back to the boards
        hide, long = ('cloth', rgb(196, 92, 34), SHINY), .92
        k.box(-long, .10, .06, long, .30, .78, CHIPD, 'd', bevel=.006)
        for i in range(3):
            a, b = -long+2*long*i/3, -long+2*long*(i+1)/3
            k.box(a+.006, .30, .14, b-.006, .44, .80, hide, 'd', bevel=.045)
            k.box(a+.006, .42, .04, b-.006, .80, .22, hide, 'd', bevel=.05)
            k.seat('bench', (a+b)/2, .50, 0, ('ActSit', 'ActSitRead', 'ActSit')[i], -.01, 62, ((a+b)/2, 1.10))
        for e in (-1, 1):
            k.box(e*(long+.07)-.075, .10, .04, e*(long+.07)+.075, .58, .80, hide, 'd', bevel=.04)
        k.box(-.30, .4405, .42, -.12, .443, .52, (G, rgb(190, 190, 186)), 'd')                           # mended with tape
        for x in (-long, long):
            for z in (.12, .72):
                k.lathe([(.02, 0), (.028, .10)], 8, STEEL, (x*.95, 0, z), cap=False)
        k.solid(-long-.14, 0, long+.14, .80, 0, .6)
    dx, dz = x0+1.10, -3.62                                   # the desk: blue and yellow, on it the visitors' book
    with k.at(dx, 0, dz):
        k.box(-.95, 0, -.06, .95, 1.02, .06, BLUE, 'd', bevel=.01)
        k.box(-.95, .30, .06, .95, .36, .066, YELLOW, 'b')
        k.box(-.95, .40, .06, .95, .43, .066, YELLOW, 'b')
        k.box(-1.0, 1.02, -.20, 1.0, 1.06, .14, CHIPD, '', bevel=.012)
        k.box(-.93, .70, -.62, .93, .74, -.06, CHIP, '', bevel=.006)
        k.box(.88, 0, -.60, .92, .70, -.06, CHIPD, 'u')
        k.box(-.92, 0, -.60, -.88, .70, -.06, CHIPD, 'u')
        k.solid(-.98, -.62, .98, .14, 0, 1.06)
        k.put('telephone', .52, .74, -.34, 170, tint=rgb(40, 84, 160))
        k.put('np_golf', -.30, .74, -.36, 180, tint=rgb(196, 188, 164))
        k.put('ra_trophy', .72, 1.06, -.02, 20)
        k.put('ck_bell', .28, 1.06, .0)
        with k.at(.0, 1.062, .0, turn=4):
            k.box(-.19, 0, -.12, .19, .014, .12, ('cloth', rgb(120, 30, 34)), 'd')
            k.box(-.18, .014, -.112, .18, .020, .112, PAPER, 'd')
    k.put('np_chair', dx-.10, 0, dz-.98, 4, tint=rgb(60, 66, 84))
    k.seat('serve', dx-.10, dz-.98, 0, 'ActSit', .03, 63, (dx+.80, dz-1.05), post='clerk')
    k.use('h_ra_ask', dx, 1.1, dz+.15, 1.4)
    with k.at(x0, 0, 0, turn=90):                             # the left wall: x of this frame is -z
        k.box(.75, 1.24, .03, 1.95, 2.10, .05, ('cloth', rgb(150, 112, 72)), 'b')
        for n, u, v, w_, h_, t in (('ra_mugs', 1.0, 1.92, .24, .18, 3), ('np_bill1', 1.36, 1.70, .30, .42, -2), ('np_note2', 1.72, 1.92, .15, .15, 5), ('np_note0', 1.70, 1.52, .15, .15, -6), ('np_copy1', 1.02, 1.55, .20, .28, 2)):
            pinned(k, n, u, v, w_, h_, .052, t)
        k.put('np_clockface', 3.62, 2.62, .03)
        k.mark('ra_clock', 3.62, 2.62, .070)
        radiator(k, 1.95, 2.95, .14, .86, (G, rgb(214, 208, 186)))
        k.put('coat', .55, 1.72, .03, 0, tint=rgb(60, 70, 96))
    k.box(x0+1.02, 0, -1.18, x0+2.18, .012, -.50, ('carpet', rgb(80, 70, 60)), 'd')
    k.seat('queue', x0+1.35, -2.75, 180, 'ActWait')


def library_of_eleven(k, r, x0, x1, zb, h):
    """Six thousand records stood here until May. The dust still knows where."""
    pine = ('oak', rgb(204, 160, 106))
    lo, hi, n = x0+.05, x1-.05, 9
    with k.at(0, 0, zb):
        m = 8
        for i in range(m+1):
            x = lo+(hi-lo)*i/m
            k.box(x-.016, 0, 0, x+.016, .10+n*.42, .36, pine, 'bd')
        for j in range(n+1):
            y = .10+j*.42
            k.box(lo, y-.026, 0, hi, y, .355, pine, 'b')
            if j == n:
                break
            for i in range(m):
                a, b = lo+(hi-lo)*i/m+.02, lo+(hi-lo)*(i+1)/m-.02
                if r.random() < .62:                          # where they stood: a clean stripe in the grey
                    q = a+(b-a)*r.uniform(.05, .3)
                    k.box(q, y+.0005, .06, q+(b-a)*r.uniform(.4, .62), y+.0026, .34, ('oak', rgb(236, 196, 142)), 'bd')
                t = r.random()
                if t < .13:                                   # and a few that Swindon sent back
                    x = a+r.uniform(.02, .3)
                    for _ in range(r.randrange(2, 7)):
                        k.box(x, y, .05, x+.008, y+.315, .35, ('stucco', rgb(*r.choice(((150, 40, 40), (60, 80, 120), (220, 210, 180), (40, 44, 48))))), 'bd')
                        x += .011
                elif t < .20:
                    k.box(a+.1, y, .06, a+.42, y+.20, .33, ('stucco', rgb(196, 160, 104)), 'bd', bevel=.003)
                if j in (2, 3, 4) and (i+j) % 2 == 0:
                    k.picture(f'ra_shelf{(i+j) % 5}', (a+b)/2-.16, y-.050, (a+b)/2+.16, y-.006, .357)
                elif j in (1, 3, 5) and i % 3 == 1:
                    with k.at((a+b)/2, y+.16, .30, roll=r.uniform(-5, 5)):
                        k.picture('ra_empty', -.15, -.022, .15, .022, 0)
        k.solid(lo, 0, hi, .36, 0, 4., True)
        k.tube([(lo+.1, 3.30, .40), (hi-.1, 3.30, .40)], .013, STEEL, 8)                                 # the ladder on its rail
        lx = x0+1.75
        with k.at(lx, 0, .40):
            for e in (-1, 1):
                k.bars([(e*.21, 0, .62)], [(e*.21, 3.36, .02)], .034, OAK, .055, up=(0, 0, 1))
            for i in range(10):
                t = (i+.7)/10.6
                k.box(-.21, 3.36*t-.014, .62-.60*t-.045, .21, 3.36*t+.014, .62-.60*t+.045, OAK, 'lr')
        k.solid(lx-.24, .40, lx+.24, 1.06, 0, 3.)
        k.use('ra_shelf', x0+3.6, 1.4, .75, 1.3)
    for x, z, c in ((x0+1.75, zb+2.35, 4.4), (x1-2.2, zb+1.55, 3.4)):
        k.put('ra_globe', x, h, z)
        k.lamp(x, h-1.05, z, times(BULB, c), .20)
    k.seat('browse', x0+3.0, zb+.86, 180, 'ActBrowse')
    k.seat('browse', x0+5.2, zb+.86, 180, 'ActBrowse')
    # the kitchen: a metre and three quarters of it, along the left wall
    with k.at(x0, 0, 0, turn=90):
        a, b = 5.30, 7.05
        white = (G, rgb(226, 222, 206))
        k.box(a, .10, 0, b, .86, .54, white, 'bd')
        k.boxes([(a+.02+i*(b-a)/3, .12, .54, a+(i+1)*(b-a)/3-.02, .84, .555) for i in range(3)], (G, rgb(214, 208, 188)), 'b')
        k.boxes([(a+(i+.5)*(b-a)/3-.05, .76, .555, a+(i+.5)*(b-a)/3+.05, .775, .575) for i in range(3)], STEEL, 'b')
        k.box(a-.01, .86, 0, b+.01, .90, .58, ('gloss', rgb(150, 110, 74)), 'b', bevel=.006)
        k.box(a, 0, .0, b, .10, .48, CHAR, 'bd')
        sx = b-.45                                            # the sink
        k.box(sx-.28, .901, .08, sx+.28, .910, .50, STEEL, 'd')
        k.quads([[(sx-.22, .9124, .46), (sx+.22, .9124, .46), (sx+.22, .9124, .14), (sx-.22, .9124, .14)]], (G, rgb(70, 74, 78), SHINY))
        k.tube([(sx, .90, .06), (sx, 1.16, .06), (sx, 1.20, .14), (sx, 1.12, .24)], .011, STEEL, 7)
        k.solid(a, 0, b, .58, 0, .9)
        k.put('ra_kettle', a+.30, .90, .28, 200)
        k.mark('ra_kettle', a+.30, .90, .28, 200)
        for i, c in enumerate((rgb(230, 226, 210), rgb(60, 110, 180), rgb(200, 60, 50), rgb(240, 200, 60), rgb(70, 120, 80))):
            k.put('mug', a+.62+(i % 3)*.11, .90, .20+.13*(i//3), i*70, tint=c)
        k.box(a+.02, 1.44, .03, b-.3, 1.465, .22, pine, 'b')
        for i in range(5):
            k.lathe([(.05, 0), (.052, .13), (.03, .14), (0, .145)], 14, (G, (rgb(200, 60, 40), rgb(240, 236, 220), rgb(60, 90, 160), rgb(230, 190, 80), rgb(90, 130, 80))[i], SHINY), (a+.16+i*.17, 1.465, .12), cap=False)
        pinned(k, 'ra_kettle_note', a+.34, 1.28, .28, .17, .032, -2)
        pinned(k, 'ra_mugs', a+.86, 1.26, .26, .19, .032, 2)
        k.use('ra_kettle', a+.40, 1.05, .70, 1.0)
        k.box(b+.06, 0, .02, b+.62, 1.42, .58, white, 'bd', bevel=.02)                                   # the other fridge: milk
        k.box(b+.10, .98, .58, b+.13, 1.26, .61, STEEL, 'b')
        k.box(b+.07, .92, .575, b+.61, .93, .585, CHAR, 'b')
        pinned(k, 'np_note5', b+.36, 1.18, .15, .15, .583, 6)
        k.solid(b+.06, 0, b+.62, .58, 0, 1.45)
        k.lamp(a+.85, 1.9, .55, times(TUBE, .6), .2)
        k.box(a+.35, 1.96, .03, a+1.35, 2.0, .10, white, 'b')
        k.tube([(a+.40, 1.945, .07), (a+1.30, 1.945, .07)], .012, ('stucco', rgb(232, 244, 236), LIT), 8, ao=.5)
    k.seat('stand', x0+1.05, -5.75, -90, 'ActStand')


PLACES = {'radio_971': dict(build=radio, kinds=('office',), zones=('city',), size=(8.0, 9.0, 4.9), kind='works', walk='office', hours=[(6, 24)]*7, least=4.4, near=lambda town: (262.0, 355.5),
                            fronts=('grand_door',), raw=('ra_onair',), spare=('shut_radio', 'ra_fader', 'ra_needle', 'ra_platter', 'ra_arm', 'ra_spool', 'ra_eye_on')+tuple(f'ra_sleeve{i}' for i in range(11)))}
PLACES['radio_971']['site'] = on_ground('radio_971', PLACES)
