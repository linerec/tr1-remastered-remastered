"""Oxley the tobacconist, since 1868, and since 1974 also newsagent, confectioner, seller of ices and of hope on Wednesdays and Saturdays.
Mahogany and brass under fluorescent tubes; whoever comes in for one thing stands in front of four hundred."""
import math

import numpy as np

import paint_b_news  # noqa: F401
import paint_pubs  # noqa: F401
import things_b_news  # noqa: F401
from kit import rgb
from room_kit import FRONT, LIT, SHINY, WALL
from room_parts import door_frame, door_leaf, front_wall, glazed, hole, panels, plain_door, skirting, steps_out
from things_card import hang_shut

MAHOG, DARK = ('oak', rgb(150, 80, 50), SHINY), ('oak', rgb(98, 54, 38), SHINY)
WHITE, GREY = ('gloss', rgb(230, 228, 218)), ('gloss', rgb(150, 148, 142))
TUBE, WARM = (.86, 1., .93), (1., .77, .55)


def pilaster(k, x, y0, y1, m, wide=.07, deep=.05, z=0.):
    k.box(x-wide, y0, z, x+wide, y1, z+deep, m, 'b', bevel=.008)
    k.box(x-wide-.02, y0, z, x+wide+.02, y0+.16, z+deep+.015, m, 'b', bevel=.008)
    k.box(x-wide-.02, y1-.10, z, x+wide+.02, y1, z+deep+.02, m, 'b', bevel=.008)
    for q in (-.030, 0, .030):
        k.box(x+q-.006, y0+.22, z+deep, x+q+.006, y1-.16, z+deep+.005, m, 'b')


def oxley(k):
    s = k.site
    r = __import__('random').Random(31)
    w, d = s.w, s.d
    h = min(s.h, 3.16)
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    # ------------------------------------------------------------------------------------------ the front
    dx = float(np.clip(s.door, -.25, .25))
    door = hole(dx-.47, 0, dx+.47, 2.06)
    head = 2.42
    left, right = hole(max(x0, s.left)+.10, .62, dx-.60, head), hole(dx+.60, .62, min(x1, s.right)-.10, head)
    over = hole(dx-.47, 2.14, dx+.47, head)
    front_wall(k, [door, left, right, over], MAHOG, y1=2.52)
    front_wall(k, [], ('sandstone', rgb(255, 214, 160)), y0=2.52)
    with k.of(group=FRONT):
        c, fw = (s.left+s.right)/2, s.right-s.left-.30
        k.box(s.left, 2.50, 0, s.right, 3.05, .09, ('gloss', rgb(18, 16, 18), SHINY), 'b', bevel=.008)
        k.picture('fascia_oxley', c-fw/2, 2.775-fw*104/1024/2, c+fw/2, 2.775+fw*104/1024/2, .0915, flags=SHINY)
        for a, b, z in ((3.05, 3.12, .24), (3.12, 3.17, .17), (2.45, 2.52, .12)):
            k.box(s.left, a, 0, s.right, b, z, MAHOG, 'b', bevel=.014)
        for x in (s.left+.11, dx-.535, dx+.535, s.right-.11):
            pilaster(k, x, s.foot, 2.46, MAHOG, .06, .06)
        for x in (s.left+.11, s.right-.11):                   # carved brackets under the cornice
            k.box(x-.07, 2.70, .09, x+.07, 3.05, .20, MAHOG, 'b', bevel=.03)
        for q in (left, right):
            a, b = q.lo[0]-.02, q.hi[0]+.02
            with k.at((a+b)/2, 0, 0):
                panels(k, b-a, .06, .54, MAHOG, .5)
            k.box(a-.03, .56, 0, b+.03, .62, .08, MAHOG, 'b', bevel=.01)
        # enamel, a bill behind wire, the pipe
        k.picture('enamel1', left.lo[0]+.10, .14, left.lo[0]+.10+.62, .14+.31, .030, flags=SHINY)
        q0 = right.lo[0]+.55
        with k.at(q0, .02, .22, tilt=-14):                    # it leans against the panels
            k.box(-.27, 0, -.02, .27, .66, 0, ('gloss', rgb(20, 50, 120)), bevel=.006)
            k.picture('bill_courier', -.235, .03, .235, .63, .002)
            for i in range(7):
                k.box(-.24+i*.08-.0015, .02, .004, -.24+i*.08+.0015, .64, .007, GREY, 'b')
            for i in range(6):
                k.box(-.25, .08+i*.10, .004, .25, .083+i*.10, .007, GREY, 'b')
        bx = s.left+.40
        k.tube([(bx, 3.52, 0), (bx, 3.52, 1.0)], .016, ('gloss', rgb(20, 20, 22)), 8)
        k.tube([(bx, 3.24, 0), (bx, 3.34, .42), (bx, 3.52, .72)], .009, ('gloss', rgb(20, 20, 22)), 6)
        with k.at(bx, 3.52, .55, turn=90):
            things_b_news.pipe_sign(k)
        for q in (-1.35, 1.35):                               # two globes at the board
            k.tube([(c+q, 3.10, .10), (c+q, 3.26, .20), (c+q, 3.26, .42)], .011, 'gilt', 7)
            k.lathe([(.05, 3.22), (.03, 3.245), (.012, 3.26)], 12, 'gilt', (c+q, 0, .42), cap=False)
            k.lathe([(0, 3.05), (.055, 3.07), (.085, 3.13), (.06, 3.20), (.045, 3.225)], 16, ('stucco', rgb(255, 232, 190), LIT), (c+q, 0, .42), ao=.55, cap=False)
            k.lamp(c+q, 3.10, .44, tuple(v*.75 for v in WARM), .08, (0, -.8, -.6), -.2, .6)
        k.picture('hours_oxley', right.hi[0]-.30, .72, right.hi[0]-.04, .72+.331, -.118)
        k.picture('flutter', left.hi[0]-.36, .70, left.hi[0]-.05, .70+.413, -.118)
        k.picture('enamel2', left.lo[0]+.05, 1.98, left.lo[0]+.05+.34, 2.32, -.118, flags=SHINY)
    door_frame(k, door, MAHOG, step='slate')
    steps_out(k, door, 'slate')
    glazed(k, left, MAHOG, cols=1, z=-.13, rim=.05, transoms=(1.92,), bar=.035, clear=.72)
    glazed(k, right, MAHOG, cols=1, z=-.13, rim=.05, transoms=(1.92,), bar=.035, clear=.72)
    glazed(k, over, MAHOG, cols=1, z=-.13, rim=.045, clear=.72)
    i = door_leaf(k, door, MAHOG, glass=(.92, 1.86), left=True, panels=2, letter=True)
    with k.of(group=f'leaf{i}', dark=True, shade=False):
        k.picture('two_children', dx-.15, 1.62, dx+.15, 1.77, -.119)
    hang_shut(k, 'oxley', dx, 1.40)
    k.use('door', dx, 1.0, -.4)
    k.put('bell_b', dx-.30, 2.10, zf-.02, 180)
    with k.against('front'):
        for a, b, y, hh in ((right.hi[0]-.30, right.hi[0]-.04, .72, .331), (left.hi[0]-.36, left.hi[0]-.05, .70, .413), (left.lo[0]+.05, left.lo[0]+.39, 1.98, .34)):
            k.rect(-b, y, -a, y+hh, -(WALL-.145), ('stucco', rgb(228, 222, 204)))

    # ------------------------------------------------------------------------------------------ the shell
    with k.papered('lino_oxley', 1.8):
        k.floor(x0, zb, x1, zf, 0, None)
    with k.papered('anaglypta', .8, rgb(255, 250, 236)):
        k.floor(x0, zb, x1, zf, h, None, up=False)
    paint = ('stucco', rgb(226, 208, 164))
    for side, long in (('left', d), ('right', d), ('back', w)):
        with k.against(side):
            k.plate([(-long/2, 0), (long/2, 0), (long/2, h), (-long/2, h)], [], -.2, 0, paint)
            skirting(k, long, DARK, .16)
            k.box(-long/2, h-.14, 0, long/2, h, .09, ('gloss', rgb(232, 220, 190)), 'bu', bevel=.03)
    with k.against('front'):
        k.plate([(-w/2, 0), (w/2, 0), (w/2, h), (-w/2, h)], [hole(-q.hi[0], q.lo[1], -q.lo[0], q.hi[1]) for q in (door, left, right, over)], -.12, 0, paint)
        k.box(-w/2, h-.14, 0, w/2, h, .09, ('gloss', rgb(232, 220, 190)), 'bu', bevel=.03)
    k.box(dx-.5, .001, zf-.80, dx+.5, .012, zf-.12, ('cloth', rgb(76, 62, 46)), 'd')
    for q in (left, right):                                  # the floor of the windows
        k.box(q.lo[0]-.08, 0, zf-.36, q.hi[0]+.06, .64, zf, MAHOG, 'd', bevel=.006)
        k.solid(q.lo[0]-.08, zf-.38, q.hi[0]+.06, zf, 0, .7)
    # in the left one pipes and tins and the sun; in the right one toys and postcards
    k.put('tins_b', left.lo[0]+.42, .641, zf-.12, 2)
    k.put('tins_b', left.lo[0]+.86, .641, zf-.24, -6)
    k.tube([(right.lo[0]+.05, 2.30, zf-.16), (right.hi[0]-.05, 2.30, zf-.16)], .008, 'gilt', 6)
    k.put('toys_b', right.lo[0]+.36, 2.29, zf-.17, 180)
    k.put('toys_b', right.lo[0]+1.0, 2.29, zf-.17, 180)
    for i in range(7):
        x = right.lo[0]+.12+i*(right.hi[0]-right.lo[0]-.24)/6
        with k.at(x, .64, zf-.12-.06*(i % 2), tilt=-12):
            k.box(-.058, 0, -.004, .058, .16, 0, ('stucco', rgb(238, 234, 222)), 'f')
            k.picture(f'greet{i}', -.058, 0, .058, .16, .001)

    # ------------------------------------------------------------------------------------------ the counter
    cx, cz0, cz1 = x1-1.34, zf-1.38, max(zb+1.35, zf-1.38-3.85)          # its front edge, its ends
    long, mid = cz0-cz1, (cz0+cz1)/2
    with k.at(cx, 0, mid, turn=-90):                          # x of this frame along the room towards the street, z to the customers
        k.box(-long/2, .10, -.50, long/2, .93, 0, MAHOG, 'du')
        k.box(-long/2, 0, -.50, long/2, .10, -.04, DARK, 'du')
        panels(k, long, .12, .88, MAHOG, .64)
        k.box(-long/2-.03, .93, -.53, long/2+.03, .975, .05, DARK, '', bevel=.012)
        for x in (-long/2+.05, long/2-.05):
            pilaster(k, x, .02, .92, MAHOG, .045, .03)
        k.solid(-long/2, -.52, long/2, .05, 0, 1.)
        # papers at its foot
        a, b = long/2-2.0, long/2-.10
        k.box(a, .26, 0, b, .29, .34, DARK, 'b', bevel=.004)
        k.box(a, .29, .32, b, .335, .34, DARK, 'd', bevel=.003)
        for x in (a+.02, b-.05):
            k.box(x, 0, .02, x+.03, .26, .30, DARK, 'd')
        for i in range(4):
            x = a+.24+i*.46
            if i < 3:
                k.put(f'rags_b{i}', x, .291, .165, r.uniform(-2, 2))
            else:                                             # the Courier has the best place
                k.box(x-.19, .291, .165-.145, x+.19, .41, .165+.145, ('stucco', rgb(206, 200, 186)), 'd', bevel=.006)
                for q in range(6):
                    k.box(x-.191, .30+q*.018, .165-.146, x+.191, .301+q*.018, .165+.146, ('stucco', rgb(150, 144, 132)), 'ud')
                k.mark('paper_top', x, .4115, .165+.143)
                k.use('paper', x, 1.0, .32, 1.05)
                k.picture('enamel1', x-.20, .60, x+.20, .80, .034, flags=SHINY)
        k.solid(a, 0, b, .35, 0, .45)
        # on it: bars, a jar for charity, the till
        for i in range(3):
            x = long/2-.42-i*.62
            with k.at(x, .975, -.20):
                k.box(-.29, 0, -.12, .29, .05, .14, ('gloss', rgb(60, 40, 34)), 'd')
                with k.at(0, .05, .14, tilt=-62):
                    k.picture('bars', -.285, 0, .285, .27, .001)
                    k.box(-.29, 0, -.03, .29, .275, 0, ('gloss', rgb(60, 40, 34)), 'f')
        tx = -long/2+1.42
        k.box(tx-.20, .975, -.42, tx+.20, 1.11, -.06, ('gloss', rgb(58, 56, 54)), 'd', bevel=.01)
        with k.at(tx, 1.13, -.26, turn=180, tilt=24):         # its keys to whoever sells
            k.box(-.19, -.02, -.10, .19, .02, .12, ('gloss', rgb(66, 62, 58)), 'd')
            k.lying('till', -.17, -.08, .17, .11, .0215)
        k.box(tx-.08, 1.12, -.10, tx+.08, 1.22, -.04, ('gloss', rgb(48, 46, 44)), '', bevel=.006)
        k.picture('till_sum', tx-.07, 1.135, tx+.07, 1.205, -.038, flags=LIT)
        k.put('scale_b', -long/2+.74, .975, -.24, 6)
        k.put('charity', -long/2+1.08, .975, -.05, 10)
        k.put('jar_b1', -long/2+.22, .975, -.14, 20)
        k.put('jar_b2', -long/2+.36, .975, -.28, -10)
        k.lying('two_children', long/2-2.42, -.10, long/2-2.12, .04, .977)
        for i in range(2):
            k.seat('serve', tx+.1-i*1.4, -.50-.34, 0, 'ActStand')
        k.seat('queue', tx-.05, .05+.36, 180, 'ActWait')
        k.seat('queue', tx-.75, .05+.44, 170, 'ActStand')
        k.seat('browse', a+.70, .34+.40, 180, 'ActBrowse')
        k.use('oxley_talk', tx, 1.0, -.6, 11.8)
    k.mark('keeper_oldwoman', 0, 0, 0)

    # ------------------------------------------------------------------------------------------ behind it: mahogany to the ceiling
    with k.against('right'):                                  # x from the back to the street
        c = WALL+d/2
        a, b = c+cz1-.25, c+cz0+.10
        n = max(2, int(round((b-a)/.98)))
        bw = (b-a)/n
        k.box(a, 0, 0, b, .86, .24, MAHOG, 'bd')
        k.box(a, .86, 0, b, .89, .28, DARK, 'b', bevel=.008)
        for i in range(n):
            x = a+bw*(i+.5)
            k.picture('drawers', x-bw/2+.03, .20, x+bw/2-.03, .20+(bw-.06)*.5, .242)
        k.box(a, .86, 0, b, 2.60, .012, DARK, 'b')
        for i in range(n+1):
            pilaster(k, a+bw*i, .89, 2.56, MAHOG, .032, .20)
        for y in (1.16, 1.43, 1.70):
            k.box(a, y-.022, 0, b, y, .185, MAHOG, 'b', bevel=.004)
        for i in range(n):
            p, q = a+bw*i+.045, a+bw*(i+1)-.045
            if i == n//2:                                     # packets, behind the till
                k.picture('cigarettes', p, .90, q, .90+(q-p)*.65, .19)
                k.box(p, .89, .0, q, .90+(q-p)*.65+.02, .188, DARK, 'b')
                ys = (1.70,)
            else:
                ys = (.89, 1.16, 1.43, 1.70)
            for y in ys:
                m = int((q-p)/.122)
                for j in range(m):
                    if r.random() < .94:
                        k.put(f'jar_b{r.randrange(8)}', p+(q-p)*(j+.5)/m, y+.001, .10, r.uniform(-14, 14))
            k.put('tins_b', (p+q)/2, 1.96+.001, .09, r.uniform(-2, 2), scale=1.15)
        k.box(a, 1.938, 0, b, 1.96, .185, MAHOG, 'b', bevel=.004)
        k.box(a-.05, 2.52, 0, b+.05, 2.66, .26, MAHOG, 'b', bevel=.03)
        k.box(a-.08, 2.66, 0, b+.08, 2.71, .32, DARK, 'b', bevel=.012)
        for i in range(n):                                    # small lamps that nobody has asked to be off
            x = a+bw*(i+.5)
            k.box(x-.28, 2.500, .13, x+.28, 2.515, .17, ('stucco', rgb(255, 226, 170), LIT), ao=.40)
            for t in (-.18, .18):
                k.lamp(x+t, 2.46, .22, tuple(v*.34 for v in WARM), .07, (0, -1, -.1), -.2, .5)
        k.solid(a, 0, b, .26, 0, 2.6)
        # by the window the draw, twice a week, and over it what people want
        x = c+zf-.95
        k.put('stand_b', x+.06, .98, 0)
        k.picture('flutter', x-.17+.06, 1.36, x+.17+.06, 1.36+.453, .012)
        k.solid(x-.18, 0, x+.30, .26, .9, 1.4)
        k.use('oxley_flutter', x+.06, 1.1, .3, .85)
        # a clock advertising a tobacco that stopped, and so did the clock
        x = a-.42
        if x > -d/2+.30:
            with k.at(x, 2.18, .0, tilt=90):
                k.lathe([(.20, 0), (.21, .02), (.19, .035)], 28, MAHOG, cap=False)
                k.lathe([(.188, .030), (0, .031)], 28, ('stucco', rgb(240, 232, 208)), cap=False)
            for i in range(12):
                with k.at(x, 2.18, .033, roll=i*30):
                    k.box(-.005, .145, 0, .005, .172, .002, ('gloss', rgb(30, 24, 22)))
            for t, l, b_ in ((-118, .10, .007), (54, .15, .005)):
                with k.at(x, 2.18, .035, roll=t):
                    k.box(-b_, -.02, 0, b_, l, .002, ('gloss', rgb(30, 24, 22)))
            k.picture('enamel0', x-.20, 1.32, x+.20, 1.32+.56, .006, flags=SHINY)

    # ------------------------------------------------------------------------------------------ the left wall: four hundred magazines
    with k.against('left'):                                   # x from the street to the back
        c = WALL+d/2
        a, b = -c-(zf-1.30), min(d/2-1.05, -c-(zf-1.30)+4.75)
        n = max(2, int(round((b-a)/1.20)))
        bw = (b-a)/n
        k.box(a, 0, 0, b, .30, .46, MAHOG, 'bd', bevel=.006)
        for lv in range(6):                                   # steps, each further back than the last
            y, z = .30+lv*.265, .46-lv*.055
            k.box(a, y-.02, 0, b, y, z, ('gloss', rgb(206, 196, 170)), 'b')
            k.box(a, y, z-.012, b, y+.055, z, ('gloss', rgb(206, 196, 170)), 'd', bevel=.002)
            for i in range(n):
                k.put(f'mags_b{(i*3+lv*5+r.randrange(2)) % 8}', a+bw*(i+.5), y+.001, z-.03, scale=(bw-.03)/1.18 if bw < 1.2 else 1.)
        for i in range(n+1):
            x = a+bw*i
            with k.at(x, 0, 0, turn=-90):
                k.plate([(0, 0), (.47, 0), (.47, .32), (.17, 1.92), (.17, 2.34), (0, 2.34)], [], -.009, .009, MAHOG, back=True, edge=True)
        # the top shelf: brown paper up to the eyes, and higher than any boy of fourteen
        k.box(a, 2.06, 0, b, 2.08, .17, MAHOG, 'b', bevel=.004)
        k.box(a, 2.08, .158, b, 2.20, .17, ('gloss', rgb(206, 196, 170)), 'd')
        for i in range(int((b-a)/.215)):
            x = a+.11+i*.215
            with k.at(x, 2.082, .10, tilt=-8, roll=r.uniform(-1, 1)):
                k.box(-.10, 0, -.012, .10, .272, 0, ('stucco', r.choice((rgb(120, 116, 112), rgb(30, 28, 30), rgb(150, 30, 50), rgb(40, 40, 70)))), 'b')
                k.box(-.102, 0, .0, .102, .20, .002, ('stucco', rgb(176, 138, 92)), 'b')
        k.box(a, 2.44, 0, b, 2.60, .06, MAHOG, 'b', bevel=.012)
        for i in range(n):
            k.box(a+bw*i+.06, 2.45, .06, a+bw*(i+1)-.06, 2.59, .064, ('gloss', rgb(18, 16, 18), SHINY), 'b')
            k.picture(f'shelf_oxley{i % 4}', a+bw*(i+.5)-.42, 2.462, a+bw*(i+.5)+.42, 2.578, .066)
        k.box(a, 2.60, 0, b, 2.62, .30, MAHOG, 'b', bevel=.004)  # over it, what has not been put out yet
        x = a+.16
        while x < b-.3:
            q = r.random()
            if q < .55:
                k.put('crisp_box', x, 2.622, .15, r.uniform(-9, 9), scale=1.45, tint=r.choice((rgb(180, 50, 40), rgb(60, 110, 70), rgb(70, 90, 150), rgb(210, 160, 60), rgb(150, 60, 120))))
                if r.random() < .5:
                    k.put('crisp_box', x+.01, 2.622+.247, .14, r.uniform(-9, 9), scale=1.2, tint=r.choice((rgb(180, 50, 40), rgb(60, 110, 70), rgb(210, 160, 60))))
                x += .33
            elif q < .8:
                k.put('boxes_b', x+.03, 2.622, .15, r.uniform(-12, 12), scale=.46)
                x += .30
            else:
                x += .26
        k.solid(a, 0, b, .47, 0, 2.3)
        for i in range(n):
            k.seat('browse', a+bw*(i+.5), .47+.36, 180, 'ActBrowse')
        # beside the window the cards
        x = -c-(zf-.72)
        k.box(x-.40, 1.10, 0, x+.44, 1.78, .02, MAHOG, 'b', bevel=.008)
        k.picture('board_oxley', x-.37, 1.13, x+.41, 1.13+.572, .021)
        k.use('oxley_board', x, 1.1, .5, .95)
        # behind the magazines a door to where the kettle is
    with k.against('left'):
        x = d/2-.52
        k.box(x-.42, 0, 0, x+.42, 2.06, .03, DARK, 'bd', bevel=.006)
        k.rect(x-.36, 0, x+.36, 2.0, .032, ('gloss', rgb(20, 14, 12)))
        k.tube([(x-.38, 1.99, .06), (x+.38, 1.99, .06)], .012, MAHOG, 7)
        for i in range(24):                                   # a curtain of beads
            q = x-.35+i*.70/23
            t = r.choice((rgb(180, 50, 50), rgb(230, 170, 60), rgb(60, 120, 110), rgb(230, 214, 180), rgb(120, 60, 40)))
            k.tube([(q, 1.98, .06), (q+r.uniform(-.006, .006), 1.0, .062+r.uniform(-.008, .008)), (q+r.uniform(-.012, .012), .10, .06)], .0075, ('gloss', t, SHINY), 5)

    # ------------------------------------------------------------------------------------------ the back wall: cards, the cold, a wireless
    with k.against('back'):
        # the refrigerator: Orbit, and what is not Orbit
        x = x1-.50
        k.box(x-.33, .0, .02, x+.33, 1.92, .60, ('gloss', rgb(234, 116, 30), SHINY), 'bd', bevel=.014)
        k.box(x-.33, 1.92, .02, x+.33, 2.16, .56, ('gloss', rgb(30, 40, 110), SHINY), 'bd', bevel=.010)
        k.picture('enamel2', x-.115, 1.925, x+.115, 2.155, .562, flags=LIT)
        k.box(x-.27, .24, .60, x+.27, 1.84, .604, ('gloss', rgb(24, 26, 30)), 'b')
        k.rect(x-.25, .26, x+.25, 1.82, .606, ('gloss', rgb(170, 190, 200), LIT), .035)
        for j in range(5):
            y = .30+j*.30
            k.box(x-.25, y-.006, .606, x+.25, y, .700, GREY, 'b')
            for i in range(6):
                k.put('can' if j > 1 else r.choice(('bottle_mixer', 'bottle_beer')), x-.21+i*.084, y+.001, .655, 0, tint=((rgb(240, 120, 30), rgb(240, 120, 30), rgb(30, 60, 150), rgb(230, 210, 60), rgb(60, 160, 80))[j] if j != 2 else rgb(30, 60, 150)))
        for x_ in (x-.27, x+.255):
            k.box(x_, .24, .60, x_+.015, 1.84, .71, STEEL_, 'b')
        k.box(x-.27, .225, .60, x+.27, .24, .71, STEEL_, 'b')
        k.box(x-.27, 1.84, .60, x+.27, 1.855, .71, STEEL_, 'b')
        k.box(x+.20, .90, .712, x+.215, 1.30, .74, STEEL_)
        with k.of(shade=False):
            k.rect(x-.255, .24, x+.255, 1.84, .708, 'glass')
        k.lamp(x, 1.1, .80, (.34, .42, .46), .2, (0, 0, 1), -.1, .5)
        k.solid(x-.34, 0, x+.34, .72, 0, 2.1)
        # cards for all occasions
        a, b = x0+1.12, x-.44
        if b-a > .7:
            k.box(a, 0, 0, b, .34, .34, MAHOG, 'bd', bevel=.006)
            for lv in range(7):
                y, z = .36+lv*.215, .32-lv*.030
                k.box(a, y-.016, 0, b, y, z, ('gloss', rgb(206, 196, 170)), 'b')
                k.box(a, y, z-.010, b, y+.035, z, ('gloss', rgb(206, 196, 170)), 'd')
                m = max(1, int(round((b-a)/1.02)))
                for i in range(m):
                    k.put(f'greets_b{(lv+i) % 3}', a+(b-a)*(i+.5)/m, y+.001, z-.02, scale=min(1., ((b-a)/m-.02)/1.16))
            for q in (a, b):
                k.box(q-.012, 0, 0, q+.012, 1.98, .20, MAHOG, 'bd')
            k.box(a-.03, 1.98, 0, b+.03, 2.04, .24, DARK, 'b', bevel=.01)
            k.put('radio_b', a+.30, 2.04, .13, 12)
            k.put('boxes_b', b-.22, 2.04, .16, 5, scale=.62)
            for j in range(3):
                k.put('crisp_box', a+.74+j*.27, 2.04, .13, r.uniform(-6, 6), scale=1.3, tint=(rgb(70, 90, 150), rgb(180, 50, 40), rgb(60, 110, 70))[j])
            k.solid(a, 0, b, .35, 0, 2.)
            k.seat('browse', (a+b)/2, .35+.38, 180, 'ActBrowse')
        k.picture('enamel0', x0+.42, 2.12, x0+.42+.40, 2.12+.56, .006, flags=SHINY)

    # ------------------------------------------------------------------------------------------ what stands in the way
    fx, fz = left.lo[0]+.62, zf-.72
    k.put('freezer_b', fx, 0, fz, 180)
    k.solid(fx-.58, fz-.32, fx+.58, fz+.32, 0, .85)
    # tubes, badly put up under a ceiling that had better days
    for i, z in enumerate((zf-1.45, zf-3.55, zf-5.65)):
        if z < zb+.7:
            continue
        x = -.55+.10*(i % 2)
        k.put('tube_light', x, h-.02, z, 90+1.5*(i-1))
        for t in (-.40, 0, .40):
            k.lamp(x, h-.12, z+t, tuple(v*1.0 for v in TUBE), .10)
        k.box(x-.012, h-.03, z+.62, x+.012, h-.005, z+1.48, WHITE, 'u')
    k.tube([(.35, h, mid+.4), (.35, h-.34, mid+.4)], .010, 'gilt', 6)                                  # the gas went off in 1931, its arm is still there
    k.tube([(.05, h-.34, mid+.4), (.65, h-.34, mid+.4)], .008, 'gilt', 6)
    for x in (.05, .65):
        k.lathe([(.055, h-.46), (.040, h-.37), (.012, h-.34)], 12, ('gloss', rgb(236, 230, 210)), (x, 0, mid+.4), cap=False)
    k.put('bucket_b', x0+.62, 0, zb+.30, 0, tint=rgb(60, 90, 140))                                     # rolls of wrapping paper: robins
    k.drum(x0+.62, zb+.30, .16, 0, .6)
    k.tube([(x1-.20, .02, zb+.92), (x1-.05, 1.32, zb+1.02)], .012, ('oak', rgb(190, 150, 100)), 7)      # a broom, resting
    k.box(x1-.36, 0, zb+.86, x1-.08, .07, zb+.94, ('cloth', rgb(120, 60, 40)), 'd', bevel=.02)
    k.boundary([(dx-.42, dx+.42)])
    k.tread((0, 0, zf+.35), (0, 0, zb), w/2)
    k.marks.update(eye=(-.3, 1.6, -d*.5), name='Oxley, Tobacconist', height=h)


STEEL_ = 'chrome'
assert math and plain_door
