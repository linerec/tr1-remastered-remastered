"""Tolliver's Toys: a bow window with a horse in it, shelves to the ceiling, and round the ceiling the railway Harold Finnis built. The
train itself, the horse and the boats of the game are the game's (src/city_rooms_trade_toys.inl); LINE and BEND are known there too."""
import math
import os
from random import Random

import numpy as np

import paint_trade_toys  # noqa: F401
import things_a  # noqa: F401
import things_b_news  # noqa: F401
import things_trade_toys as things
from kit import rgb
from room_kit import FRONT, LIT, SHINY, WALL
from room_parts import door_frame, door_leaf, front_wall, glazed, hole, plain_door, steps_out
from room_things import THINGS
from things_card import hang_shut

G = 'gloss'
RED, GOLD, CREAM, GREEN = (G, rgb(150, 24, 28), SHINY), 'gilt', (G, rgb(246, 238, 216), SHINY), (G, rgb(34, 92, 66), SHINY)
PINE, OAK, DARK = ('oak', rgb(226, 184, 128), SHINY), ('oak', rgb(146, 98, 62), SHINY), ('oak', rgb(96, 60, 40), SHINY)
BULB = (1., .78, .54)
LINE, BEND = 2.62, .45                                        # how high the rails lie; how tight Harold made his corners
TINTS = [rgb(196, 120, 60), rgb(214, 170, 110), rgb(120, 76, 48), rgb(226, 206, 170), rgb(150, 150, 156)]
BRIGHT = [rgb(206, 44, 40), rgb(46, 96, 168), rgb(240, 190, 50), rgb(50, 130, 84), rgb(230, 120, 40), rgb(130, 70, 150), rgb(96, 170, 180)]


def way_round(ax, z0, z1, bend=BEND, step=.20):
    """The middle of the line, seen from above: from the back left corner along the left wall to the street, across the window, down the
    right wall and home. Points and directions; closed."""
    xs, zs = ax, (z0, z1)                                     # half its width; the back, the front
    pts = []

    def straight(a, b):
        n = max(1, int(round(math.dist(a, b)/step)))
        pts.extend([(a[0]+(b[0]-a[0])*i/n, a[1]+(b[1]-a[1])*i/n) for i in range(n)])

    def corner(cx, cz, a0):
        for i in range(8):
            a = a0-math.pi/2*i/8
            pts.append((cx+bend*math.cos(a), cz+bend*math.sin(a)))
    b, (za, zb_) = bend, zs
    straight((-xs, za+b), (-xs, zb_-b))
    corner(-xs+b, zb_-b, math.pi)
    straight((-xs+b, zb_), (xs-b, zb_))
    corner(xs-b, zb_-b, math.pi/2)
    straight((xs, zb_-b), (xs, za+b))
    corner(xs-b, za+b, 0)
    straight((xs-b, za), (-xs+b, za))
    corner(-xs+b, za+b, -math.pi/2)
    p = np.array(pts)
    d = np.roll(p, -1, 0)-np.roll(p, 1, 0)
    return p, d/np.linalg.norm(d, axis=1, keepdims=True)


def railway(k, x1, zf, zb):
    """The shelf it runs on, sleepers, rails."""
    ax, z0, z1 = x1-.30, zb+.30, zf-.30
    p, d = way_round(ax, z0, z1)
    p, d = np.concatenate([p, p[:1]]), np.concatenate([d, d[:1]])
    n = np.stack([-d[:, 1], d[:, 0]], 1)                       # to its right hand... which is the wall

    def band(a, b, y, m, up=True):
        k.sheet(np.stack([np.c_[p[:, 0]+n[:, 0]*a, np.full(len(p), y), p[:, 1]+n[:, 1]*a], np.c_[p[:, 0]+n[:, 0]*b, np.full(len(p), y), p[:, 1]+n[:, 1]*b]], 1), m, flip=up, smooth=False)

    def side(a, y0, y1, m, out):
        k.sheet(np.stack([np.c_[p[:, 0]+n[:, 0]*a, np.full(len(p), y0), p[:, 1]+n[:, 1]*a], np.c_[p[:, 0]+n[:, 0]*a, np.full(len(p), y1), p[:, 1]+n[:, 1]*a]], 1), m, flip=not out, smooth=False)
    deck = LINE-.012
    s = 1. if np.dot(n[2], (-1, 0)) > 0 else -1.               # n[2]: on the left wall, whose outside is -x
    a, b = -.13*s, .13*s
    lo, hi = min(a, b), max(a, b)
    band(lo, hi, deck, ('stucco', rgb(150, 142, 128)))         # ballast
    band(lo, hi, deck-.030, CREAM, False)
    side(lo, deck-.030, deck+.010, GREEN, False)
    side(hi, deck-.030, deck+.010, GREEN, True)
    side(lo+.004, deck, deck+.010, GREEN, True)              # the lip from within, and its top
    side(hi-.004, deck, deck+.010, GREEN, False)
    band(lo, lo+.004, deck+.010, GREEN)
    band(hi-.004, hi, deck+.010, GREEN)
    g = things.GAUGE/2
    for q in (-g, g):
        for w in (-.0022, .0022):
            side(q+w, deck+.004, LINE, 'chrome', w > 0)
        band(q-.0022, q+.0022, LINE, 'chrome')
    c = np.cumsum(np.r_[0, np.linalg.norm(np.diff(p, axis=0), axis=1)])
    for t in np.arange(0, c[-1], .085):
        i = min(int(np.searchsorted(c, t, 'right'))-1, len(p)-2)
        f = (t-c[i])/(c[i+1]-c[i])
        q, e = p[i]+(p[i+1]-p[i])*f, d[i]
        with k.at(q[0], deck, q[1], turn=math.degrees(math.atan2(e[0], e[1]))):
            k.box(-.042, 0, -.010, .042, .004, .010, ('oak', rgb(84, 58, 42)), 'd')
    for i, (x, z) in enumerate(((-ax, z0), (-ax, z1), (ax, z1), (ax, z0))):
        k.mark(f'tt_l{i}', x, LINE, z)
    return ax, z0, z1


def shelved(name):
    """What stands on a shelf is made a little plainer than what lies in one's hand."""
    return name+'_l' if name+'_l' in THINGS else name


def bay(k, a, b, r, what, levels, deep=.32, high=2.44):
    """A stretch of shelving in a wall's frame. what: a list of rows from below, each a list of (model, wide, tint or None)."""
    k.box(a, 0, 0, b, high, .015, ('stucco', rgb(224, 204, 160)), 'bd')
    for x in (a, b):
        k.box(x-.014, 0, 0, x+.014, high, deep+.01, PINE, 'bd', bevel=.003)
    for y in levels:
        k.box(a, y-.024, .01, b, y, deep, PINE, 'b')
        k.box(a, y-.030, deep, b, y+.006, deep+.012, PINE, 'b', bevel=.003)
    for y, row in zip(levels, what):
        long = sum(q[1] for q in row)
        gap = (b-a-.04-long)/max(1, len(row))
        x = a+.02+gap/2
        for name, wide, tint in row:
            k.put(shelved(name), x+wide/2, y, deep*.48+r.uniform(-.02, .03), r.uniform(-9, 9), tint=tint)
            x += wide+gap


def tollivers(k):
    s, r = k.site, Random(24)
    w, d = s.w, s.d
    h = min(s.h, 3.50)
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    k.marks.update(eye=(.2, 1.5, -d*.4), name="Tolliver's Toys", height=h)
    k.mark('keeper_oldwoman', 0, 0, 0)
    dx = float(np.clip(s.door+1.55, x1-1.35, x1-1.02))
    door, over = hole(dx-.48, 0, dx+.48, 2.14), hole(dx-.48, 2.24, dx+.48, 2.90)
    ba, bb = x0+.18, dx-.72                                   # the bow
    show = hole(ba+.06, .42, bb-.06, 2.90)
    stone = ('stucco', rgb(222, 206, 178))

    # ------------------------------------------------------------------------------------------ the front
    top = 3.02
    front_wall(k, [door, over, show], RED, y1=top)
    front_wall(k, [], stone, y0=top)
    c = (s.left+s.right)/2
    with k.of(group=FRONT):
        fw = min(6.6, s.right-s.left-.3)
        fh = fw*108/1024
        fh = min(fh, s.head-top-.16)
        fw = fh*1024/108
        k.box(s.left, top, 0, s.right, top+fh+.04, .08, RED, 'b')
        k.picture('tt_fascia', c-fw/2, top+.02, c+fw/2, top+.02+fh, .083, flags=SHINY)
        k.box(s.left, top+fh+.04, 0, s.right, min(s.head, top+fh+.13), .22, RED, 'b', bevel=.03)
        k.box(s.left, top-.05, 0, s.right, top, .12, GOLD, 'b', bevel=.01)
        for x in (s.left+.10, dx-.60, dx+.60, s.right-.10):    # barley sugar: columns with a thread of gold
            k.box(x-.075, s.foot, 0, x+.075, .34, .13, RED, 'b', bevel=.012)
            k.lathe([(.052, .34), (.046, .38), (.046, 2.78), (.056, 2.82), (.060, 2.92)], 12, RED, (x, 0, .065), cap=False)
            t = np.linspace(0, 1, 64)
            k.tube(np.stack([x+.047*np.cos(t*TAU_*7), .40+2.36*t, .065+.047*np.sin(t*TAU_*7)], 1), .006, GOLD, 4, cap=False)
            k.box(x-.075, 2.90, 0, x+.075, top, .14, RED, 'b', bevel=.012)
        if s.right-dx > 2.0:                                   # beyond the door the house goes on: a case on the wall, with a lamp in it
            a, b = dx+.92, min(s.right-.34, dx+2.35)
            k.box(a-.05, .92, 0, b+.05, 2.44, .03, GOLD, 'b', bevel=.008)
            k.boxes([(a, .97, .03, a+.03, 2.39, .17), (b-.03, .97, .03, b, 2.39, .17), (a+.03, .97, .03, b-.03, 1.0, .17), (a+.03, 2.36, .03, b-.03, 2.39, .17), (a+.03, 1.66, .03, b-.03, 1.68, .16)], RED, 'b')
            k.rect(a+.03, 1.0, b-.03, 2.36, .032, CREAM)
            m = (a+b)/2
            k.picture('tt_hospital', m-.36, 1.74, m+.36, 1.74+.47, .036)
            for i, n in enumerate(('tt_k0', 'tt_k1', 'tt_k2')):
                x = a+.05+(b-a-.10)*(i+.5)/3
                ww = min(.40, (b-a-.16)/3)
                k.picture(n, x-ww/2, 1.05+.03*(i % 2), x+ww/2, 1.05+.03*(i % 2)+ww*.65, .04+.03*(i % 2), flags=SHINY)
            k.lamp(m, 2.30, .14, [v*.35 for v in BULB], .05)
            k.tube([(a+.08, 2.34, .14), (b-.08, 2.34, .14)], .008, ('stucco', rgb(255, 236, 200), LIT), 6, ao=.5)
            k.box(a-.05, .30, 0, b+.05, .80, .03, (G, rgb(174, 34, 36), SHINY), 'b', bevel=.01)
        for x in (c-1.9, c+1.9):
            k.tube([(x, top+fh+.13, .08), (x, top+fh+.24, .20), (x, top+fh+.24, .50), (x, top+fh+.14, .58)], .011, GOLD, 6) if s.head > top+fh+.28 else None
            k.lamp(x, top+fh+.04, .62, [v*.8 for v in BULB], .05, (0, -.72, -.69), .0, .6)
    # the bow: five sides, small panes, a lead roof
    plan = [(ba, .0), (ba+.42, .34), (ba+1.05, .50), (bb-1.05, .50), (bb-.42, .34), (bb, .0)]
    for (xa, za), (xb, zb_) in zip(plan[:-1], plan[1:]):
        long = math.hypot(xb-xa, zb_-za)
        turn = -math.degrees(math.atan2(zb_-za, xb-xa))
        with k.at((xa+xb)/2, 0, (za+zb_)/2, turn=turn):
            glazed(k, hole(-long/2, .52, long/2, 2.90), RED, cols=max(1, int(round(long/.36))), rows=5, z=-.03, rim=.032, bar=.022, light=False)
            with k.of(group=FRONT):
                k.box(-long/2-.01, s.foot, -.10, long/2+.01, .44, .0, RED, 'b')
                k.box(-long/2+.05, .08, 0, long/2-.05, .36, .008, (G, rgb(174, 34, 36), SHINY), 'b', bevel=.006)
                k.box(-long/2-.02, .44, -.12, long/2+.02, .52, .05, CREAM, '', bevel=.012)
                k.box(-long/2-.02, 2.90, -.14, long/2+.02, 3.0, .06, RED, 'b', bevel=.014)
        for g in (FRONT, 'room'):                             # the mullion where two sides meet
            with k.of(group=g):
                k.box(xb-.022, .52, zb_-.05, xb+.022, 2.90, zb_-.005, RED, 'd')
    with k.of(group=FRONT):
        roof = [(x, 3.0, z+.03) for x, z in plan]
        for a, b in zip(roof[:-1], roof[1:]):
            k.poly([a, b, (min(bb, max(ba, b[0])), top+.02, .0), (min(bb, max(ba, a[0])), top+.02, .0)], ('slate', rgb(150, 156, 160)))
    k.window(show.lo[0], show.lo[1]+.10, show.hi[0], show.hi[1], -.02, -1, .74)
    k.poly([(x, .435, z-.06) for x, z in reversed(plan)]+[(ba, .435, -.02), (bb, .435, -.02)], PINE, n=(0, 1, 0))
    k.poly([(x, 2.905, z-.06) for x, z in plan], CREAM, n=(0, -1, 0))
    k.solid(ba, 0, bb, .52, -.6, 1.2)
    door_frame(k, door, RED, step='slate')
    steps_out(k, door, 'slate')
    glazed(k, over, RED, cols=3, rows=2, z=-.12, rim=.045, bar=.022, clear=.8)
    i = door_leaf(k, door, RED, glass=(.95, 2.0), left=False, panels=2, letter=True)
    with k.of(group=f'leaf{i}', dark=True, shade=False):
        k.picture('tt_open', dx-.14, 1.52, dx+.14, 1.52+.187, -.0945)
        k.quads([[(dx+.14, 1.52, -.0955), (dx-.14, 1.52, -.0955), (dx-.14, 1.707, -.0955), (dx+.14, 1.707, -.0955)]], ('stucco', rgb(236, 230, 212)))
    hang_shut(k, 'tt', dx, 1.52, -.0910)
    k.use('door', dx, 1.0, -.4)

    # ------------------------------------------------------------------------------------------ the shell
    with k.papered('tt_floor', 1.2, shiny=True):
        k.floor(x0, zb, x1, zf, 0, None)
    k.floor(x0, zb, x1, zf, h, ('stucco', rgb(238, 230, 210)), up=False)
    with k.papered('tt_paper', 1.05):
        for sd, long in (('left', d), ('right', d), ('back', w)):
            with k.against(sd):
                k.plate([(-long/2, 0), (long/2, 0), (long/2, h), (-long/2, h)], [], -.2, 0, None)
        with k.against('front'):
            k.plate([(-w/2, 0), (w/2, 0), (w/2, h), (-w/2, h)], [hole(-q.hi[0], q.lo[1], -q.lo[0], q.hi[1]) for q in (door, show, over)], -.10, 0, None)
    for sd, long in (('left', d), ('right', d), ('back', w), ('front', w)):
        with k.against(sd):
            k.box(-long/2, h-.10, 0, long/2, h, .07, CREAM, 'bu', bevel=.02)
            for a, b in (((-long/2, -dx-.54), (-dx+.54, long/2)) if sd == 'front' else ((-long/2, long/2),)):
                k.box(a, 0, 0, b, .15, .02, GREEN, 'bd', bevel=.006)
    ax, l0, l1 = railway(k, x1, zf, zb)
    # what carries it: brackets, and over the window a viaduct
    for z in np.arange(l1-.75, l0+.4, -.62):
        for sg in (-1, 1):
            with k.at(sg*x1, 0, z, turn=-90*sg):
                k.box(-.012, LINE-.24, 0, .012, LINE-.034, .02, GREEN, 'b')
                k.tube([(0, LINE-.23, .015), (0, LINE-.17, .13), (0, LINE-.046, .30)], .009, GREEN, 6)
    n = int((2*ax-2*BEND)/.5)
    for i in range(n):
        k.put('tt_arches', -(n-1)*.25+.5*i, LINE-.034, l1)
    for x in np.arange(-ax+.7, ax-.4, .75):
        with k.at(x, 0, zb):
            k.box(-.012, LINE-.24, 0, .012, LINE-.034, .02, GREEN, 'b')
            k.tube([(0, LINE-.23, .015), (0, LINE-.17, .13), (0, LINE-.046, .30)], .009, GREEN, 6)
    k.put('tt_hill', -ax, LINE-.016, l0+1.35)
    k.box(x0, LINE-.034, l0+.95, -ax+.32, LINE-.016, l0+1.75, GREEN, '')
    k.put('tt_lighthouse', -ax-.20, LINE-.016, l1-.62)
    k.mark('tt_beam', -ax-.20, LINE-.016, l1-.62)
    k.put('tt_minster', -.55, LINE-.016, zb+.13, 90, scale=.72)
    k.box(-1.0, LINE-.034, zb, -.1, LINE-.016, zb+.22, GREEN, 'b')
    hz = -4.95                                                # Harold's Halt, over the counter
    k.put('tt_halt', ax, LINE-.006, hz, 90)
    k.box(ax+.12, LINE-.034, hz-.42, x1, LINE-.016, hz+.42, GREEN, 'r')
    k.mark('tt_halt', ax, LINE, hz)

    # ------------------------------------------------------------------------------------------ in the window
    k.box(ba, 0, zf-.55, bb, .435, zf+.02, PINE, 'd', bevel=.006)
    k.box(ba, .415, zf, bb, .435, 0, PINE, 'd')
    k.solid(ba-.05, zf-.57, bb+.05, zf, 0, 1.2)
    k.mark('tt_horse', ba+1.18, .436, -.14, 62)
    k.use('tt_horse', ba+1.30, .9, zf-.75, .95)
    with k.at(ba+2.02, .436, .10, turn=8, tilt=-12):
        k.box(-.115, 0, -.006, .115, .122, -.0025, CREAM)
        k.picture('tt_horse', -.113, .001, .113, .121, 0)
    for n_, x, z, t, c_ in (('tt_boat', bb-.52, .12, 120, BRIGHT[1]), ('tt_drum', bb-.30, -.18, 0, None), ('tt_bear', ba+.36, -.02, 24, TINTS[1]), ('tt_blocks', bb-.86, .20, -8, None), ('tt_ball', ba+.52, -.34, 0, None), ('tt_top1', bb-1.02, -.16, 0, None)):
        k.put(n_, x, .436, z, t, tint=c_)
    with k.at(bb-.62, .436, -.36, turn=-10, tilt=-8):
        k.box(-.16, 0, -.05, .16, .24, -.0025, OAK)
        k.picture('tt_g0', -.16, 0, .16, .24, 0, flags=SHINY)

    # ------------------------------------------------------------------------------------------ shelves to the top
    lv = (.42, .80, 1.17, 1.56, 1.98)

    def rows(seed):
        q = Random(seed)
        bear = lambda i: ('tt_bear', .17, TINTS[(seed+i) % 5])
        many = [
            [('tt_pile0', .29, None), ('tt_pile1', .29, None), ('tt_pile2', .29, None)], [('tt_games%d' % (seed % 4), .86, None)], [('tt_kits%d' % (seed % 2), .82, None)], [bear(i) for i in range(5)],
            [('tt_robot', .12, BRIGHT[(seed+i) % 7]) for i in range(6)], [('tt_top0', .13, None), ('tt_top1', .13, None), ('tt_top2', .13, None), ('tt_top0', .13, None), ('tt_drum', .17, None)],
            [('tt_doll', .10, BRIGHT[(seed*2+i) % 7]) for i in range(7)], [('tt_car', .09, BRIGHT[(seed+i) % 7]) for i in range(8)], [('tt_blocks', .17, None), ('tt_duck', .10, None), ('tt_blocks', .17, None), ('tt_jack', .13, None), ('tt_duck', .10, None)],
            [('tt_marbles', .17, None), ('tt_marbles', .17, None), ('tt_jack', .13, None), ('tt_ball', .19, None)], [('tt_games%d' % ((seed+1) % 4), .86, None)], [('tt_pile3', .29, None), bear(1), bear(2), ('tt_pile1', .29, None)]]
        k_ = seed*5 % len(many)
        return [many[(k_+j*5+q.randrange(2)) % len(many)] for j in range(5)]
    with k.against('left'):                                   # x of this frame: from the street to the back
        off = WALL+d/2
        a0, step = -off-(zf-1.25), 1.06
        nb = int((-off-(zb+.35)-a0)/step)
        for i in range(nb):
            bay(k, a0+i*step, a0+(i+1)*step, r, rows(i+1), lv)
            k.box(a0+i*step+.02, .02, .02, a0+(i+1)*step-.02, .38, .31, OAK, 'bd')
            k.boxes([(a0+i*step+.05+.32*j, .06, .31, a0+i*step+.34+.32*j, .34, .322) for j in range(3)], PINE, 'b')
            for j in range(3):
                k.box(a0+i*step+.165+.32*j, .20, .322, a0+i*step+.225+.32*j, .215, .338, GOLD, 'b')
        a1 = a0+nb*step
        k.box(a0-.02, 2.44, 0, a1+.02, 2.47, .36, PINE, 'b', bevel=.006)
        k.solid(a0-.02, 0, a1+.02, .36, 0, 2.4)
        for i in range(nb):
            k.seat('browse', a0+(i+.5)*step, .80, 180, 'ActBrowse' if i % 2 else 'ActWait')
        # the ladder on its rail
        k.tube([(a0, 2.38, .39), (a1, 2.38, .39)], .012, GOLD, 8)
        lx = a0+2.62*step
        for x in (lx-.21, lx+.21):
            k.tube([(x, 0, .74), (x, 2.42, .40)], .020, OAK, 8)
        for j in range(8):
            y = .26+.28*j
            k.box(lx-.21, y, .74-.34*y/2.42-.035, lx+.21, y+.022, .74-.34*y/2.42+.035, OAK)
        k.solid(lx-.24, .30, lx+.24, .80, 0, 1.)
    with k.against('back'):
        bx = -w/2+.10
        bay(k, bx, bx+1.06, r, rows(8), lv)
        bay(k, bx+1.06, bx+2.12, r, rows(9), lv)
        for i in range(2):
            k.box(bx+1.06*i+.02, .02, .02, bx+1.06*(i+1)-.02, .38, .31, OAK, 'bd')
            k.boxes([(bx+1.06*i+.05+.32*j, .06, .31, bx+1.06*i+.34+.32*j, .34, .322) for j in range(3)], PINE, 'b')
        k.box(bx-.02, 2.44, 0, bx+2.14, 2.47, .36, PINE, 'b', bevel=.006)
        k.solid(bx-.02, 0, bx+2.14, .36, 0, 2.4)
        k.seat('browse', bx+1.06, .80, 180, 'ActBrowse')
        plain_door(k, bx+2.72, GREEN, .76, 2.02)
        k.picture('tt_harold', bx+3.42, 1.62, bx+3.42+.50, 1.87, .008)
        k.box(bx+3.405, 1.605, 0, bx+3.935, 1.885, .006, GREEN, 'b')
    # ------------------------------------------------------------------------------------------ the counter
    kx, kz0, kz1 = x1-1.48, zf-3.05, zb+1.15
    long = kz0-kz1
    k.box(kx, 0, kz1, kx+.58, .92, kz0, GREEN, 'd', bevel=.006)
    k.box(kx-.05, .92, kz1-.03, kx+.62, .96, kz0+.03, OAK, '', bevel=.012)
    with k.at(kx, 0, (kz0+kz1)/2, turn=-90):                  # its front: glass, and behind it what costs more
        k.box(-long/2, 0, 0, long/2, .10, .02, DARK, 'bd')
        m = max(2, int(long/1.1))
        for i in range(m):
            a, b = -long/2+long*i/m+.05, -long/2+long*(i+1)/m-.05
            k.box(a-.02, .16, 0, b+.02, .86, .012, CREAM, 'b')
            k.rect(a, .18, b, .84, .0142, ('stucco', rgb(110, 40, 44)))
            for row, (y, hh) in enumerate(((.21, .18), (.43, .18), (.65, .16))):
                k.box(a, y-.014, .012, b, y-.004, .030, PINE, 'b')
                x, q = a+.03, i*5+row*3
                while x < b-.10:                              # lids side by side, and between them what will not lie flat
                    n_ = ('tt_k0', 'tt_g5', 'tt_k3', 'tt_g3', 'tt_k2', 'tt_g1', 'tt_g7', 'tt_k1', 'tt_g4', 'tt_g2')[q % 10]
                    ww = hh/(.65 if n_[3] == 'k' else .75)
                    if x+ww < b-.02:
                        k.picture(n_, x, y, x+ww, y+hh, .018+.002*(q % 2), flags=SHINY)
                    x += ww+.025
                    q += 1
        k.solid(-long/2, -.60, long/2, .06, 0, .98)
        for i in range(3):
            k.seat('queue', -long/2+.65+1.05*i, .44, 180, ('ActWait', 'ActLean', 'ActWait')[i])
        k.use('h_tt_game', long/2-.62, 1.0, .1, 1.2)
        k.use('tt_talk', 0, 1.2, .1, 11.9)
        k.use('tt_hospital', -long/2+.55, 1.0, .1, .8)
    top_ = .961
    gz = kz0-.62
    k.put('tt_gameboard', kx+.27, top_, gz, -90)
    k.mark('tt_game', kx+.27, top_+.0148, gz, -90)
    k.put('tt_patients', kx+.30, top_, kz1+.52, -90)
    k.put('tt_lens', kx+.48, top_, kz1+.86, -110)
    with k.at(kx+.06, top_, kz1+.98, turn=-90, tilt=-12):
        k.box(-.12, 0, -.006, .12, .158, -.0025, CREAM)
        k.picture('tt_hospital', -.118, .001, .118, .155, 0)
    k.mark('tt_walk0', kx+.16, top_, gz-.52)
    k.mark('tt_walk1', kx+.16, top_, kz1+1.22)
    k.box(kx+.34, top_, gz-.95, kx+.60, top_+.11, gz-.62, (G, rgb(150, 40, 36), SHINY), 'd', bevel=.012)      # the till, and a jar for luck
    with k.at(kx+.46, top_+.13, gz-.79, turn=90, tilt=24):
        k.box(-.15, -.02, -.09, .15, .02, .11, (G, rgb(60, 56, 54)))
        k.lying('till', -.135, -.075, .135, .10, .0225)
    k.put('tt_marbles', kx+.20, top_, gz-1.32, 0, scale=.9)
    k.put('telephone', kx+.44, top_, gz-1.30, 80, tint=rgb(196, 40, 40))
    # behind it: the forty drawers, more shelves, a stool
    with k.against('right'):                                  # x of this frame: from the back to the street
        a, b = WALL+d/2+kz1+.05, WALL+d/2+kz0-.05
        k.box(a, 0, 0, b, .98, .24, OAK, 'bd')
        k.box(a-.01, .98, 0, b+.01, 1.01, .27, DARK, 'b', bevel=.006)
        m = max(1, int(round((b-a)/1.45)))
        ww = (b-a)/m
        for i in range(m):
            k.picture('tt_drawers', a+i*ww+.01, .06, a+(i+1)*ww-.01, .96, .2424, flags=SHINY)
        k.solid(a, 0, b, .28, 0, 1.)
        for y in (1.42, 1.80, 2.16):
            k.box(a, y-.022, 0, b, y, .24, PINE, 'b')
        for x in np.linspace(a, b, m+1):
            k.box(x-.012, 1.01, 0, x+.012, 2.40, .24, PINE, 'b')
        q = a+.12
        for j, y in enumerate((1.012, 1.42, 1.80, 2.16)):
            q = a+.14
            while q < b-.12:
                n_, wide, c_ = r.choice((('tt_bear', .19, r.choice(TINTS)), ('tt_robot', .14, r.choice(BRIGHT)), ('tt_car', .11, r.choice(BRIGHT)), ('tt_boat', .13, r.choice(BRIGHT)), ('tt_duck', .13, None), ('tt_jack', .16, None), ('tt_doll', .12, r.choice(BRIGHT))))
                if n_ == 'tt_boat' and j == 3:
                    n_ = 'tt_duck'
                k.put(shelved(n_), q, y, .13, r.uniform(-25, 25) if n_ != 'tt_boat' else 90, tint=c_, scale=.92)
                q += wide+r.uniform(.02, .14)
        k.seat('serve', (a+b)/2+.35, .62, 0, 'ActStand', post='keeper')
        k.seat('serve', a+.75, .60, 0, 'ActStand', post='counter')
        # the lever that has Harold's line on it
        lx = WALL+d/2+zf-2.45
        k.box(lx-.16, .92, 0, lx+.16, 1.46, .05, GREEN, 'b', bevel=.008)
        k.picture('tt_signal', lx-.14, 1.33, lx+.14, 1.42, .052)
        for i in range(3):
            with k.at(lx-.09+.09*i, 1.02, .05, tilt=(24, 9, 24)[i]):
                k.tube([(0, 0, 0), (0, .20, 0)], .008, ('steel', rgb(190, 190, 194)), 7)
                k.lathe([(.012, .19), (.014, .20), (.014, .26), (.009, .27), (0, .27)], 9, (RED, GOLD, (G, rgb(40, 80, 160), SHINY))[i], cap=False)
        k.use('tt_train', lx, 1.2, .5, .95)
    # ------------------------------------------------------------------------------------------ the middle of the floor
    tx, tz = x0+1.95, zf-3.05                                 # a round table with the things that can wait
    k.lathe([(.50, .56), (.52, .57), (.52, .59), (.50, .60)], 30, PINE, (tx, 0, tz))
    k.lathe([(.16, 0), (.10, .04), (.05, .12), (.05, .48), (.12, .56)], 16, OAK, (tx, 0, tz), cap=False)
    k.drum(tx, tz, .50, 0, .62)
    for n_, x, z, t, c_ in (('tt_top0', -.22, .12, 0, None), ('tt_top2', .02, .26, 0, None), ('tt_duck', .22, .14, 40, None), ('tt_robot', -.10, -.18, 20, BRIGHT[1]), ('tt_drum', .20, -.18, 0, None), ('tt_top1', .02, .02, 0, None)):
        k.put(n_, tx+x, .601, tz+z, t, tint=c_)
    k.mark('tt_card', tx+.02, .601, tz-.32, 0)
    for i, a in enumerate((20, 160, 270)):
        q = math.radians(a)
        k.seat('browse', tx+.92*math.cos(q), tz+.92*math.sin(q), math.degrees(math.atan2(-math.cos(q), -math.sin(q))), 'ActBrowse')
    px, pz = x0+1.98, zf-5.35                                 # the house with the light on
    k.box(px-.38, 0, pz-.24, px+.38, .62, pz+.22, GREEN, 'd', bevel=.008)
    k.box(px-.42, .62, pz-.28, px+.42, .65, pz+.26, OAK, '', bevel=.008)
    k.put('tt_dollhouse', px, .651, pz+.14, 0)
    k.lamp(px, .651+.18, pz+.05, [v*.10 for v in BULB], .04)
    k.mark('tt_night', px, .651, pz+.14)
    k.solid(px-.42, pz-.28, px+.42, pz+.26, 0, 1.2)
    bx_, bz = x0+1.62, zf-1.35                                # a tub of balls and two horses' heads on sticks
    k.lathe([(.20, 0), (.24, .02), (.27, .34), (.28, .36), (.26, .35), (.22, .04), (0, .04)], 18, ('cloth', rgb(176, 124, 72)), (bx_, 0, bz), cap=False)
    for x, y, z in ((-.09, .20, .05), (.10, .22, .02), (.0, .26, -.10), (.02, .36, .04)):
        k.put('tt_ball', bx_+x, y, bz+z, r.random()*360, tilt=r.random()*60, scale=.95)
    k.drum(bx_, bz, .28, 0, .7)
    # ------------------------------------------------------------------------------------------ overhead
    for x, z, t, c_ in ((-1.15, zf-2.0, 30, BRIGHT[0]), (.75, zf-3.1, -50, BRIGHT[1]), (-.6, zf-5.2, 200, BRIGHT[4])):
        k.put('tt_kite', x, h, z, t, tint=c_)
    for x, z, t in ((.55, zf-1.75, 160), (-1.5, zf-4.0, 40), (.35, zf-6.2, -30)):
        k.put('tt_biplane', x, h, z, t)
    for i, (x, z) in enumerate(((-1.05, zf-2.9), (-1.05, zf-5.9), (.45, zf-4.4), (.45, zf-7.2), (1.55, zf-1.35))):
        k.tube([(x, h, z), (x, h-.42, z)], .005, GOLD, 5)
        k.lathe([(.03, h-.42), (.11, h-.46), (.145, h-.54), (.13, h-.63), (.07, h-.69), (0, h-.705)][::-1], 20, ('stucco', rgb(255, 232, 196), LIT), (x, 0, z), ao=.17, cap=False)
        k.lamp(x, h-.56, z, [v*1.75 for v in BULB], .13)
    for x in (ba+.7, bb-.7):                                  # and for the horse, when it is dark
        k.lathe([(.05, 2.905), (.045, 2.86), (.02, 2.85)][::-1], 12, GOLD, (x, 0, .12), cap=False)
        k.lathe([(.035, 2.858), (0, 2.850)][::-1], 10, ('stucco', rgb(255, 236, 200), LIT), (x, 0, .12), ao=.8, cap=False)
        k.lamp(x, 2.80, .12, [v*1.0 for v in BULB], .05, (0, -.95, -.30), -.1, .6)
    k.boundary([(dx-.41, dx+.41)])
    k.tread((0, 0, zf+.35), (0, 0, zb), w/2)
    if os.environ.get('ROOM_DEMO'):
        demo(k, ax, l0, l1)


TAU_ = 2*math.pi
TRAIN = (('tt_loco', 0.), ('tt_coach0', .285), ('tt_coach1', .555), ('tt_truck_mouse', .770), ('tt_truck_coal', .930), ('tt_van', 1.090))


def demo(k, ax, l0, l1):
    """What the game puts there, for a picture without the game."""
    p, d = way_round(ax, l0, l1)
    p = np.concatenate([p, p[:1]])
    c = np.cumsum(np.r_[0, np.linalg.norm(np.diff(p, axis=0), axis=1)])

    def at(t):
        t %= c[-1]
        return np.array([np.interp(t, c, p[:, 0]), np.interp(t, c, p[:, 1])])
    for name, back in TRAIN:
        for s in (8.6, 17.6):
            a, b = at(s-back-.07), at(s-back+.07)
            k.put(name, (a[0]+b[0])/2, LINE, (a[1]+b[1])/2, math.degrees(math.atan2(b[0]-a[0], b[1]-a[1])))
            if name == 'tt_loco':
                for i in range(3):
                    c_ = at(s+.09-.10*i)
                    k.put('tt_puff', c_[0], LINE+.15+.045*i, c_[1], 40*i, scale=.6+.35*i)
    m = {n: (q, -1000.-t) for n, q, t in k.uses if t < -500}
    k.put('tt_horse', *m['tt_horse'][0], m['tt_horse'][1])
    if os.environ['ROOM_DEMO'] == 'night':
        k.put('tt_night', *m['tt_night'][0])
        k.put('tt_beam', *m['tt_beam'][0])
    q, yaw = m['tt_game']
    for i, n in enumerate((3, 4, 5)):
        for j in range(n):
            with k.at(*q, turn=yaw):
                k.put(f'tt_ship{i}', (.215+.125*j-.5)*.512, 0, (.155+.195*i-.375)*.512)
    q, yaw = m['tt_card']
    with k.at(*q, turn=yaw, tilt=-12):
        k.box(-.15, 0, -.006, .15, .205, -.001, CREAM)
        k.picture('tt_noegg', -.148, .001, .148, .203, 0)
