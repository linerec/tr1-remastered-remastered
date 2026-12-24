"""Marlowe Books, two floors: a canyon of shelves four metres high, a stair that has become one of them, and upstairs an armchair at the window."""
import math

import numpy as np
from shapely.geometry import box as area

import paint_b_books  # noqa: F401
import paint_pubs  # noqa: F401
import things_b_books  # noqa: F401
from kit import rgb
from room_kit import FRONT, LIT, SHINY, WALL
from room_parts import door_frame, door_leaf, frame, front_wall, glazed, hole, plain_door, radiator, skirting, steps_out
from things_card import hang_shut

BLUE = ('gloss', rgb(34, 52, 84), SHINY)
BLACKOAK, OAK, PINE, GREEN, PALE = ('oak', rgb(92, 66, 50)), ('oak', rgb(158, 112, 76)), ('oak', rgb(206, 160, 104)), ('gloss', rgb(74, 92, 70)), ('gloss', rgb(206, 196, 172))
WARM = (1.0, .76, .52)
ROW = .94


def shelves(k, r, x0, x1, y0, levels, wood, pitch=.304, deep=.25, bay=.98, top=True, loose=.3, base=True):
    """Shelves full of books in the frame of a wall. levels: how many, or a function of the middle of a bay."""
    n = max(1, int(round((x1-x0)/bay)))
    w = (x1-x0)/n
    many = levels if callable(levels) else lambda x: levels
    last = -1
    for i in range(n):
        a, b = x0+w*i, x0+w*(i+1)
        m = many((a+b)/2)
        if not m:
            continue
        hh = y0+pitch*m
        for x in ((a, b) if i == 0 or many(a-.5*w) != m else (b,)):
            k.box(x-.013, 0 if base else y0-.03, 0, x+.013, hh+.012, deep, wood, 'bd' if base else 'b')
        k.rect(a, y0-.02, b, hh, .004, wood, .4)
        for j in range(m+(1 if top else 0)):
            y = y0+pitch*j
            k.box(a+.013, y-.022, .004, b-.013, y, deep-.006, wood, 'blr' if j else 'blrd')
            if j == m:
                continue
            q = r.choice([q for q in range(8) if q != last])
            last = q
            name = f'gaps_b{r.randrange(6)}' if r.random() < loose else f'shelf_b{q}'
            if y > 1.75:                                      # over everybody's head
                name = f'high_b{r.randrange(4)}'
            k.put(name, (a+b)/2, y+.001, deep-.028, scale=(w-.03)/ROW)
        if base:
            k.box(a, 0, 0, b, y0-.022, deep-.03, wood, 'bd')


def card(k, n, x, y, z, turn=0., roll=0., wide=.27):
    """A card in his hand, pinned."""
    with k.at(x, y, z, turn=turn, roll=roll):
        k.picture(f'card_b{n}', -wide/2, 0, wide/2, wide*.342, 0)


def marlowe(k):
    s = k.site
    r = __import__('random').Random(23)
    w, d, up = s.w, s.d, s.up
    h, top = up-.30, up+min(2.62, s.head2-up-.25)
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    # ------------------------------------------------------------------------------------------ the front
    dx = float(np.clip(s.door, -.30, .30))
    door = hole(dx-.48, 0, dx+.48, 2.10)
    head = 2.66
    left, right = hole(max(x0, s.left)+.10, .74, dx-.62, head), hole(dx+.62, .74, min(x1, s.right)-.10, head)
    over = hole(dx-.48, 2.20, dx+.48, head)
    wx = min(1.28, w/2-.85)
    sash = [hole(q-.50, up+.62, q+.50, up+2.24) for q in (-wx, wx)]
    brick = ('brick_stock', rgb(214, 204, 196))
    front_wall(k, [door, left, right, over], BLUE, y1=2.78)
    front_wall(k, [], brick, y0=2.78)
    front_wall(k, sash, brick, y0=s.head, y1=s.head2)
    with k.of(group=FRONT):
        c, fw = (s.left+s.right)/2, min(5.6, s.right-s.left-.5)
        k.box(s.left, 2.76, 0, s.right, 3.36, .10, BLUE, 'b', bevel=.012)
        k.picture('fascia_marlowe', c-fw/2, 3.06-fw*104/1024/2, c+fw/2, 3.06+fw*104/1024/2, .102)
        for a, b, z in ((3.36, 3.44, .26), (3.44, 3.49, .18), (2.70, 2.77, .13)):
            k.box(s.left, a, 0, s.right, b, z, BLUE, 'b', bevel=.014)
        for x in (s.left+.12, dx-.55, dx+.55, s.right-.12):   # pilasters, each a little its own way
            k.box(x-.075, s.foot, 0, x+.075, 2.72, .06, BLUE, 'b', bevel=.012)
            k.box(x-.095, s.foot, 0, x+.095, .30, .08, BLUE, 'b', bevel=.012)
            k.box(x-.095, 2.52, 0, x+.095, 2.60, .085, BLUE, 'b', bevel=.01)
        for q in (left, right):
            a, b = q.lo[0]-.02, q.hi[0]+.02
            n = max(1, int((b-a)/.55))
            k.boxes([(a+(b-a)*i/n+.05, .16, 0, a+(b-a)*(i+1)/n-.05, .62, .022) for i in range(n)], BLUE, 'b')
            k.box(a-.04, .68, 0, b+.04, .74, .09, BLUE, 'b', bevel=.012)
        for q, lintel in zip(sash, (-1, 1)):                  # stone over and under the windows of the first floor
            k.box(q.lo[0]-.12, q.hi[1], 0, q.hi[0]+.12, q.hi[1]+.20, .03, ('sandstone', rgb(236, 226, 206)), 'b', bevel=.008)
            k.box(q.lo[0]-.10, q.lo[1]-.10, 0, q.hi[0]+.10, q.lo[1], .10, ('sandstone', rgb(236, 226, 206)), 'b', bevel=.01)
        # the ledge under the left window: fifty pence each, money through the letter box
        lx0, lx1 = left.lo[0]+.05, left.hi[0]-.05
        k.box(lx0, .34, .0, lx1, .37, .24, PINE, 'b', bevel=.004)
        k.box(lx0, .37, .215, lx1, .44, .235, PINE, 'd', bevel=.003)
        for x in (lx0+.1, lx1-.12):
            k.box(x, s.foot, .02, x+.03, .34, .20, PINE, 'bd')
        k.picture('card_b14', (lx0+lx1)/2-.2, .23, (lx0+lx1)/2+.2, .23+.137, .242)
        with k.at((lx0+lx1)/2, .375, .195, tilt=-22):         # their backs to the pavement
            long = min(.94, lx1-lx0-.1)
            for q, (n, o) in enumerate(((3, 0), (0, .09))):
                with k.at(0, o*.4, -o):
                    k.picture(f'books_b{n}', -long/2, -.02, long/2, -.02+.262*long/.94, 0)
                    k.rect(-long/2, -.02, long/2, .17, -.002, ('stucco', rgb(196, 180, 150)))
        # an open book for a sign
        bx = s.right-.42
        k.tube([(bx, 3.95, 0), (bx, 3.95, .86)], .014, ('gloss', rgb(20, 20, 22)), 7)
        k.tube([(bx, 3.62, 0), (bx, 3.74, .4), (bx, 3.95, .7)], .009, ('gloss', rgb(20, 20, 22)), 6)
        for t in (0, 180):
            with k.at(bx, 3.52, .48, turn=90+t):
                k.box(-.31, 0, 0, .31, .34, .012, ('gloss', rgb(110, 26, 28), SHINY), 'b', bevel=.004)
                for q in (-1, 1):
                    k.sheet([[(q*x, y, .016+.022*math.sin(min(1, x/.10)*1.57)*(1-.5*x/.29)) for y in (.02, .32)] for x in np.linspace(0, .29, 7)], ('stucco', rgb(236, 224, 190)), flip=q < 0)
                    k.boxes([(q*.15-.10, .06+i*.045, .030, q*.15+.10, .068+i*.045, .034) for i in range(5)], ('gilt', rgb(255, 255, 255)), 'b')
        for q in (.26, .70):
            k.tube([(bx, 3.95, q), (bx, 3.86, q)], .004, ('gloss', rgb(20, 20, 22)), 4)
        for q in (-1.5, 1.5):                                 # two brass lamps on the board
            k.tube([(c+q, 3.46, .10), (c+q, 3.62, .22), (c+q, 3.58, .40), (c+q, 3.50, .44)], .010, 'gilt', 7)
            k.lathe([(.075, -.02), (.05, .03), (.016, .06), (.012, .09)], 14, 'gilt', (c+q, 3.42, .44), cap=False)
            k.lathe([(0, -.03), (.03, -.02), (.02, .02)], 10, ('stucco', rgb(255, 214, 150), LIT), (c+q, 3.42, .44), ao=.7, cap=False)
            k.lamp(c+q, 3.37, .44, tuple(v*.7 for v in WARM), .04, (0, -.84, -.54), .1, .7)
        k.picture('hours_marlowe', left.hi[0]-.36, .84, left.hi[0]-.06, .84+.376, -.118)
        k.picture('post_b', right.lo[0]+.05, .80, right.lo[0]+.05+.24, .98, -.118)
    door_frame(k, door, BLUE, step='sandstone')
    steps_out(k, door)
    glazed(k, left, BLUE, cols=2, rows=1, z=-.13, rim=.055, bar=.035, transoms=(2.22,), clear=.72)
    glazed(k, right, BLUE, cols=2, rows=1, z=-.13, rim=.055, bar=.035, transoms=(2.22,), clear=.72)
    glazed(k, over, BLUE, cols=1, z=-.13, rim=.05, clear=.72)
    for q in sash:
        white = ('gloss', rgb(222, 214, 194))
        glazed(k, q, white, cols=2, rows=1, z=-.16, rim=.05, bar=.028, transoms=((q.lo[1]+q.hi[1])/2,), board=white, clear=.76)
    door_leaf(k, door, BLUE, glass=(.98, 1.88), left=True, panels=2, letter=True)
    hang_shut(k, 'marlowe', dx, 1.42)
    k.use('door', dx, 1.0, -.4)
    with k.against('front'):
        for a, b, y, hh in ((left.hi[0]-.36, left.hi[0]-.06, .84, .376), (right.lo[0]+.05, right.lo[0]+.29, .80, .18)):
            k.rect(-b, y, -a, y+hh, -(WALL-.145), ('stucco', rgb(226, 216, 190)))

    # ------------------------------------------------------------------------------------------ the shell
    sw, rise = .88, up/22                                     # the stair: along the right wall, away from the street
    go = min(.236, (d-4.6)/21)
    sx, sz = x1-sw, zf-2.75
    sh = sz-21*go                                             # its head
    wz = sz-8.8*go                                            # where the floor above begins to be open
    with k.papered('oldboards', 1.3, rgb(255, 236, 214)):
        k.floor(x0, zb, x1, zf, 0, None)
        for a, b, c_, e in ((x0, wz, x1, zf), (x0, sh, sx, wz), (x0, zb, x1, sh)):
            k.floor(a, b, c_, e, up, None)
    plaster = rgb(238, 222, 186)
    with k.papered('plaster', 1.6, plaster):
        for a, b, c_, e in ((x0, wz, x1, zf), (x0, sh, sx, wz), (x0, zb, x1, sh)):
            k.floor(a, b, c_, e, h, None, up=False)
        k.floor(x0, zb, x1, zf, top, None, up=False)
        for side, long in (('left', d), ('right', d), ('back', w)):
            with k.against(side):
                k.plate([(-long/2, 0), (long/2, 0), (long/2, h+.02), (-long/2, h+.02)], [], -.2, 0, None)
        with k.against('front'):
            k.plate([(-w/2, 0), (w/2, 0), (w/2, h+.02), (-w/2, h+.02)], [hole(-q.hi[0], q.lo[1], -q.lo[0], q.hi[1]) for q in (door, left, right, over)], -.12, 0, None)
    with k.papered('paper_marlowe', .7):
        for side, long in (('left', d), ('right', d), ('back', w)):
            with k.against(side):
                k.plate([(-long/2, h), (long/2, h), (long/2, top), (-long/2, top)], [], -.2, 0, None)
        with k.against('front'):
            k.plate([(-w/2, h), (w/2, h), (w/2, top), (-w/2, top)], [hole(-q.hi[0], q.lo[1], -q.lo[0], q.hi[1]) for q in sash], -.12, 0, None, reveal=('gloss', rgb(222, 214, 194)))
    # beams under the upper floor, one of them propped since 1954
    for z in np.linspace(zf-1.1, zb+1.0, 5):
        far = sx-.02 if sh < z < wz else x1
        with k.at(0, 0, 0, roll=r.uniform(-.35, .35)):
            k.box(x0, h-.20, z-.09, far, h+.03, z+.09, BLACKOAK, 'ulr', bevel=.02)
    for a, b, c_, e in ((sx-.03, sh, sx, wz), ):              # the edges of the opening
        k.box(a, h-.03, b-.03, c_, up+.012, e+.03, BLACKOAK, '', bevel=.004)
    k.box(sx-.03, h-.03, wz, x1, up+.012, wz+.03, BLACKOAK, 'r', bevel=.004)
    k.box(sx-.03, h-.03, sh-.05, x1, up+.004, sh, BLACKOAK, 'r', bevel=.004)
    for z in np.linspace(zf-.9, zb+1.2, 4):                   # upstairs they are the roof's
        with k.at(0, 0, 0, roll=r.uniform(-.5, .5)):
            k.box(x0, top-.16, z-.07, x1, top+.04, z+.07, BLACKOAK, 'ulr', bevel=.02)
    with k.against('front'):
        with k.at(0, up, 0):
            skirting(k, w, PALE, .16)

    # ------------------------------------------------------------------------------------------ the stair
    for i in range(21):
        y, z = rise*(i+1), sz-go*i
        k.box(sx, y-.034, z-go, x1, y, z+.022, OAK, 'r', bevel=.006)
        k.box(sx+.02, y-rise, z-.018, x1, y-.034, z, ('gloss', rgb(176, 164, 136)), 'rdb')
    k.box(sx+.02, up-rise, sh-.018, x1, up-.03, sh, ('gloss', rgb(176, 164, 136)), 'rdb')
    # the string, and what closes the triangle under it
    a, b = sz+.02, sh
    line = lambda z: rise*(1+(sz-z)/go)                       # noqa: E731    the noses of the treads
    k.quads([[(sx-.028, line(a)-.30, a), (sx-.028, line(a)-.02, a), (sx-.028, up+.0, b), (sx-.028, up-.30, b)][::-1]], ('gloss', rgb(150, 138, 110)), two=True)
    k.quads([[(sx-.028, line(a)-.02, a), (sx+.004, line(a)-.02, a), (sx+.004, up, b), (sx-.028, up, b)]], ('gloss', rgb(150, 138, 110)), two=True)
    k.quads([[(sx, line(a)-.30-.02, a), (x1, line(a)-.30-.02, a), (x1, up-.30, b), (sx, up-.30, b)]], PALE, two=True)             # the slope over the low shelves
    rail_ = [(sx-.012, line(z)+.86, z) for z in (sz-.02, (sz+wz)/2, wz+.1)]
    k.tube([(sx-.012, line(sz)+.92, sz+.06)]+rail_+[(sx-.012, line(wz)+.86, wz+.02)], .024, BLACKOAK, 9)
    for z in np.arange(sz-.05, wz-.02, -go*.5):
        k.box(sx-.024, line(z)-.03, z-.011, sx-.002, line(z)+.85, z+.011, PALE, 'ud')
    k.box(sx-.055, 0, sz+.01, sx+.035, 1.16, sz+.10, BLACKOAK, 'd', bevel=.012)
    k.lathe([(.03, 1.16), (.055, 1.20), (.05, 1.25), (0, 1.275)], 14, BLACKOAK, (sx-.01, 0, sz+.055), cap=False)
    for i in range(0, 20):                                    # books on the wall side of it, on most of the treads
        if i % 7 == 3 or r.random() < .16:
            continue
        k.put(f'pile_b{r.choice((0, 0, 1, 3)) if i < 14 else r.choice((0, 3))}', x1-.150, rise*(i+1)+.001, sz-go*(i+.5), 90+r.uniform(-8, 8), scale=.88)
    k.tread((x1-sw/2, 0, sz+.02), (x1-sw/2, up, sh+.02), sw/2)
    k.stairs((x1-sw/2-.06, 0, sz+.34), (x1-sw/2-.10, 0, sz+.04), (x1-sw/2-.10, up, sh-.02), (x1-sw/2-.10, up, sh-.40))
    n = 7                                                     # solid under it, and a rail beside it
    for i in range(n):
        za, zb_ = sz-21*go*i/n, sz-21*go*(i+1)/n
        if i:
            k.solid(sx, zb_, x1, za, 0, max(.05, line(za)-rise-.28))
        k.solid(sx-.05, zb_, sx-.01, za, 0 if i else .0, line(za)+(.80 if za > wz else -.1))
    # shelves under the stair, as high as each place allows
    with k.at(sx-.02, 0, 0, turn=-90):                        # x of this frame runs along z
        x_a, x_b = sh+.10, sz-.62
        under = lambda x: max(0, int((line(x+.49)-.30-.10)/.304))                 # noqa: E731
        with k.at(0, 0, -.24):
            shelves(k, r, x_a, x_b, .09, under, OAK, deep=.25, loose=.4, top=True)
        card(k, 4, x_b-.6, 1.30 if under(x_b-.6) > 3 else .92, .02, roll=-2, wide=.22)
        for x in np.linspace(x_a+.2, x_b-1.6, 2):
            k.seat('browse', x, .62, 180, 'ActBrowse')

    # ------------------------------------------------------------------------------------------ the left wall, four metres of it
    with k.against('left'):                                   # x of this frame: from the street to the back
        c = WALL+d/2
        a, b = -c-(zf-.62), d/2-.02
        cut = a+2.05
        with k.at((a+cut)/2, 0, 0, roll=.5):
            shelves(k, r, a-(a+cut)/2, cut-(a+cut)/2-.02, .10, 12, BLACKOAK, deep=.25, loose=.2)
        m1 = cut+(b-cut)*.5
        for q0, q1, wood, t, lv in ((cut, m1, OAK, -.35, 12), (m1, b, PINE, .4, 11)):
            with k.at((q0+q1)/2, 0, 0, roll=t):
                shelves(k, r, q0-(q0+q1)/2+.01, q1-(q0+q1)/2-.01, .10, lv, wood, deep=.25, loose=.3)
        k.tube([(cut+.05, 3.02, .33), (b-.6, 3.02, .33)], .014, 'gilt', 8)                              # the ladder's rail
        for x in np.linspace(cut+.1, b-.65, 5):
            k.tube([(x, 3.02, .33), (x, 3.02, .25)], .009, 'gilt', 6)
        lx = cut+(b-cut)*.42
        with k.at(lx, 0, .33):
            k.put('steps_b', 0, 0, 0)
        k.solid(lx-.24, .30, lx+.24, .98, 0, 3.)
        for n_, x, y in ((7, cut+.52, 1.60), (1, cut+1.7, 1.90), (0, m1+.7, 1.58), (8, m1+2.0, 1.90), (3, cut+2.6, 1.28)):
            if x < b-.1:
                card(k, n_, x, y, .256, roll=r.uniform(-3, 3))
        for x in (cut+.55, m1+.5, m1+1.9):
            if x < b-.3:
                k.seat('browse', x, .66, 180, 'ActBrowse')
        for x in (cut+.95, lx+.75, m1+1.15):                  # heaps along its foot
            k.put(f'pile_b{r.randrange(1, 6)}', x, 0, .37, r.uniform(-20, 20))
            k.solid(x-.13, .26, x+.13, .48, 0, .3)
    k.solid(x0, zb, x0+.26, zf-.62, 0, 3.7)

    # ------------------------------------------------------------------------------------------ the desk: his chair, his lamp, the till
    dz = zf-1.72
    ex0, ex1 = x0+.98, x0+1.58
    with k.at((ex0+ex1)/2, 0, dz, turn=2.4):
        hw, hd = .31, .78
        k.box(-hw, .73, -hd, hw, .77, hd, OAK, '', bevel=.008)
        k.box(-hw+.03, .771, -hd+.05, hw-.03, .774, hd-.05, ('cloth', rgb(48, 74, 56)), 'd')
        for q in (-1, 1):
            k.box(-hw+.03, .04, q*(hd-.22)-.19, hw-.03, .73, q*(hd-.22)+.19, OAK, 'ud', bevel=.006)
            for j in range(3):
                k.box(-hw+.016, .10+j*.205, q*(hd-.22)-.16, -hw+.03, .28+j*.205, q*(hd-.22)+.16, OAK, 'r', bevel=.004)
        k.box(hw-.05, .30, -hd+.4, hw-.03, .73, hd-.4, OAK, 'ud')
        k.solid(-hw, -hd, hw, hd, 0, .8)
        k.put('till_old', .02, .774, .50, 90)
        k.put('banker', -.13, .774, -.05, 62)
        k.put('book_open', -.09, .774, .16, 268)
        k.put('spike_b', .20, .774, .20)
        k.put('mug', .20, .774, -.02, 30, tint=rgb(60, 80, 130))
        for x, z, n_ in ((.14, -.60, 1), (-.12, -.62, 3), (.16, -.34, 0)):
            k.put(f'pile_b{n_}', x, .774, z, r.uniform(-30, 30))
        k.put('ashtray', -.02, .774, -.30, tint=rgb(120, 60, 30))
        k.lying('post_b', .10, -.24, .22, -.15, .776)
    k.lamp((ex0+ex1)/2-.10, .774+.28, dz-.02, (.95, .74, .46), .05, (0, -1, 0), -.25, .6)
    k.lamp((ex0+ex1)/2-.10, .774+.36, dz-.02, (.05, .16, .07), .09)
    card(k, 12, ex1+.006+.012, .56, dz+.02, turn=92.4, wide=.26)
    card(k, 11, sx-.031, 1.02, sz-.30, turn=-90, roll=0, wide=.24)
    k.put('chair_wheel', x0+.62, 0, dz, 90, tint=rgb(120, 82, 54))
    k.seat('serve', x0+.62, dz, 90, 'ActSitRead', .02)
    k.use('marlowe_tide', ex1+.05, 1.0, dz+.45, .95)
    k.use('marlowe_talk', x0+.62, 1.0, dz-.1, 11.7)
    k.mark('keeper_oldwoman', 0, 0, 0)
    with k.against('front'):                                  # the tide table hangs on its nail by the window
        for a_, b_ in ((left, 1), (right, -1)):
            q0, q1 = -a_.hi[0]-.04, -a_.lo[0]+.06
            k.box(q0, .70, 0, q1, .74, .40, OAK, '', bevel=.006)                                       # the windows' shelves
            k.solid(q0, 0, q1, .40, 0, .75)
            k.box(q0+.02, 0, .0, q1-.02, .70, .30, ('gloss', rgb(180, 168, 140)), 'bd')
            n_ = max(1, int((q1-q0)/.98))
            k.put(f'gaps_b{r.randrange(6)}', (q0+q1)/2, .741, .17, 180)
            for i in range(4):
                x = q0+(q1-q0)*(i+.5)/4
                with k.at(x, .741, .10+.05*(i % 2), turn=180, tilt=-12):
                    k.box(-.075, 0, -.014, .075, .22, 0, ('stucco', rgb(210, 196, 164)), 'f')
                    k.picture(f'cover_b{(i*3+(b_ > 0)*2) % 8}', -.075, 0, .075, .228, .001)
            k.put(f'pile_b{2 if b_ > 0 else 5}', q0+.18, .741, .27, 20)
            if b_ < 0:
                k.put('carton_b', q1-.34, 0, .56, 4)
    for q in (left, right):                                  # and cards for the street
        card(k, 15 if q is right else 5, (q.lo[0]+q.hi[0])/2+.1, 1.62, -.15, roll=1.5, wide=.30)

    # ------------------------------------------------------------------------------------------ the right of the door: radiator, cat, paperbacks
    with k.against('right'):                                  # x of this frame: from the back to the street
        c = WALL+d/2
        rz = zf-1.75
        x = c+rz
        radiator(k, x-.52, x+.52, .12, .74, ('gloss', rgb(206, 196, 166)))
        k.box(x-.60, .775, 0, x+.60, .80, .26, PINE, 'b', bevel=.005)
        k.put('cushion_b', x+.02, .80, .145, 2)
        k.mark('cat', x+.02, .848, .135)
        k.use('marlowe_cat', x+.02, 1.0, .30, 1.0)
        card(k, 15, x+.02, 1.06, .004, roll=-1.5, wide=.27)
        with k.at(x, 0, 0, roll=-.6):
            shelves(k, r, -.80, .80, 1.62, 6, GREEN, deep=.23, bay=.80, loose=.35, base=False)
        frame(k, 'map_marlowe', c+sz-.95, 2.42, .56, .71, BLACKOAK, border=.035)
        frame(k, 'etching0', c+sz-1.75, 3.10, .42, .31, BLACKOAK)
    k.put('spinner_b', sx-.42, 0, zf-1.20, 20)
    k.drum(sx-.42, zf-1.20, .22, 0, 1.6)
    k.seat('browse', sx-.42, zf-1.20-.62, 0, 'ActBrowse')

    # ------------------------------------------------------------------------------------------ the case in the middle
    iz0, iz1 = zf-3.55, max(zb+2.1, zf-3.55-3.0)
    ix = (x0+.26+sx-.27)/2+.06
    long = iz0-iz1
    for turn, wood in ((-90, OAK), (90, OAK)):
        with k.at(ix, 0, (iz0+iz1)/2, turn=turn+1.2):
            shelves(k, r, -long/2, long/2, .10, 7, wood, deep=.24, loose=.35)
    with k.at(ix, 0, iz0, turn=1.2):                          # its end: a slope with a book on it, cards over cards
        k.box(-.25, 0, -.02, .25, 2.26, .012, OAK, 'bd', bevel=.004)
        with k.at(0, 1.02, .012, tilt=24):
            k.box(-.21, -.02, 0, .21, 0, .30, OAK, '', bevel=.004)
            k.box(-.21, 0, .285, .21, .02, .30, OAK, 'd', bevel=.003)
            k.put('book_open', 0, .001, .15)
        k.box(-.15, .70, .012, .15, 1.0, .10, OAK, 'b', bevel=.004)
        for n_, x, y, t in ((9, 0, 1.92, 1.5), (10, -.02, 1.74, -2), (12, .02, 1.56, 1)):
            card(k, n_, x, y, .014, roll=t, wide=.24)
        k.use('marlowe_knots', 0, 1.1, .32, .95)
        k.tube([(0, 2.20, .01), (0, 2.26, .10), (0, 2.22, .20)], .006, 'gilt', 6)       # a lamp off a picture
        k.tube([(-.11, 2.21, .20), (.11, 2.21, .20)], .018, 'gilt', 8)
        k.lamp(0, 2.17, .21, (.55, .43, .29), .06, (0, -.93, -.36), .1, .7)
    with k.at(ix, 0, iz1, turn=181.2):
        k.box(-.25, 0, -.02, .25, 2.26, .012, OAK, 'bd', bevel=.004)
        card(k, 13, 0, 1.6, .014, roll=-2, wide=.24)
    k.solid(ix-.27, iz1-.02, ix+.27, iz0+.02, 0, 2.3)
    for i in range(5):                                        # and what does not fit goes on top
        k.put(f'pile_b{i}', ix+r.uniform(-.06, .06), 2.24, iz0-.3-i*(long-.5)/4, r.uniform(0, 360))
    for q in (-1, 1):
        for i in range(2):
            k.seat('browse', ix+q*(.25+.40), iz0-long*(.28+.45*i), -90*q, 'ActBrowse')

    # ------------------------------------------------------------------------------------------ the back wall
    with k.against('back'):
        bx = sx-.02
        shelves(k, r, x0+.27, bx-.36, .10, 12, BLACKOAK, deep=.24, loose=.35)
        k.solid(x0+.26, 0, bx-.36, .26, 0, 3.7)
        plain_door(k, (bx-.30+x1)/2+.02, GREEN, .74, 1.98, frame_m=BLACKOAK)
        card(k, 6, (bx-.30+x1)/2+.02, 1.50, .022, roll=1, wide=.26)
        card(k, 2, x0+1.0, 1.60, .246, roll=2)
        k.put('carton_b', x1-.34, 0, .30, 80)
        k.put('pile_b5', x1-.30, .0, .72, 40)
        k.drum(x1-.32, .35, .26, 0, .4)
        k.seat('browse', x0+1.4, .62, 180, 'ActBrowse')
    # light downstairs
    for x, z, q in ((dx+.18, zf-1.75, 3.2), ((x0+.26+ix-.24)/2, iz0-.45, 4.0), ((x0+.26+ix-.24)/2, iz1+.2, 4.0), ((ix+.24+sx-.27)/2, (iz0+iz1)/2, 3.6), (.2, zb+1.1, 3.0)):
        k.put('shade_b', x, h, z)
        k.lamp(x, h-1.045, z, tuple(v*q for v in WARM), .04, (0, -1, 0), -.32, .34)

    # ================================================================================================ upstairs
    with k.at(0, up, 0):
        upstairs(k, r, sx, sh, wz, wx, top-up)
    k.boundary([(dx-.43, dx+.43)])
    # where feet can go: the ground floor under the stair's head too; above, everything but the opening
    k.tread((0, 0, zf+.35), (0, 0, zb), w/2)
    k.tread((0, up, zf), (0, up, wz), w/2, .28)
    k.tread(((x0+sx)/2, up, wz), ((x0+sx)/2, up, sh), (sx-x0)/2, .28)
    k.tread((0, up, sh), (0, up, zb), w/2, .28)
    k.marks.update(eye=(ix-.95, 1.6, -d*.5), name='Marlowe Books', height=h, top=top, open2=area(x0, zb, x1, zf).difference(area(sx, sh, x1, wz)))


def upstairs(k, r, sx, sh, wz, wx, high):
    """In the frame of the upper floor."""
    s = k.site
    w, d = s.w, s.d
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    n = int((high-.30)/.304)
    # ---- the fire on the left, an alcove of books each side
    fz = zf-2.15
    with k.against('left'):                                   # x: from the street to the back
        c = WALL+d/2
        f = -c-fz
        k.plate([(f-.62, 0), (f+.62, 0), (f+.62, high), (f-.62, high)], [], 0, .32, ('gloss', rgb(196, 180, 146)))
        for q in (-1, 1):
            with k.at(f+q*.62, 0, 0, turn=q*90):
                k.rect(-.32 if q > 0 else 0, 0, 0 if q > 0 else .32, high, 0, ('gloss', rgb(196, 180, 146)))
        tiles = ('faience', rgb(96, 120, 96), SHINY)
        k.box(f-.52, 0, .32, f+.52, .92, .345, tiles, 'b', bevel=.004)
        k.box(f-.66, .92, .30, f+.66, .965, .50, BLACKOAK, 'b', bevel=.01)
        k.box(f-.60, 0, .32, f-.50, .92, .38, BLACKOAK, 'bd', bevel=.008)
        k.box(f+.50, 0, .32, f+.60, .92, .38, BLACKOAK, 'bd', bevel=.008)
        k.box(f-.60, 0, .345, f+.60, .025, .78, tiles, 'bd', bevel=.006)
        k.put('gas_fire', f, .0, .345)
        k.lamp(f, .32, .60, (1.9, .72, .20), .16, (0, .1, 1), -.3, .5, name='fire')
        k.solid(f-.66, 0, f+.66, .52, 0, high)
        k.solid(f-.60, .5, f+.60, .74, 0, .3)
        frame(k, 'etching1', f, 1.62, .60, .45, ('gilt', rgb(200, 180, 140)), z=.32, border=.05)
        for x, m, t in ((-.52, 'toby', 14), (.50, 'plate_up', 0), (.30, 'mug', 60)):
            k.put(m, f+x, .966, .42 if m != 'plate_up' else .40, t, tint=rgb(196, 160, 96) if m != 'plate_up' else rgb(120, 146, 176))
        k.put('pile_b0', f-.24, .966, .405, 6, scale=.9)
        a = -d/2+.03
        if f-.66-a > .5:
            shelves(k, r, a, f-.64, .10, n, PALE, deep=.24, bay=.80, loose=.35)
            k.solid(a, 0, f-.62, .25, 0, high)
        b = d/2-.02
        shelves(k, r, f+.64, b, .10, n, PALE, deep=.24, loose=.35)
        k.solid(f+.62, 0, b, .25, 0, high)
        # two cases stand out into the room and make bays
        for i, (x, n_) in enumerate(((f+2.45, 6), (f+4.35, 2))):
            if x > b-.9:
                continue
            for turn, back_ in ((90, True), (-90, True)):
                with k.at(x, 0, .25+.98, turn=turn+(-1.2, .9)[i]):
                    shelves(k, r, -.96, .96, .10, 6, (OAK, GREEN)[i], deep=.22, loose=.4)
            with k.at(x, 0, .25+1.95, turn=(-1.2, .9)[i]):
                k.box(-.235, 0, -.02, .235, 1.95, .012, (OAK, GREEN)[i], 'bd', bevel=.004)
                card(k, n_, 0, 1.52, .014, roll=(2, -2)[i], wide=.26)
            k.solid(x-.24, .25, x+.24, 2.22, 0, 2.)
            for j in range(3):
                k.put(f'pile_b{(i*3+j) % 6}', x, 1.945, .55+j*.62, r.uniform(0, 360))
            k.seat('browse', x-.24-.42, 1.35, 90, 'ActBrowse')
    # ---- the chair at the window, a lamp, a table with a cup
    ax, az = wx-.12, zf-1.25
    k.put('wing_chair', ax, 0, az, -52)
    k.drum(ax, az, .40, 0, .9)
    k.seat('bench', ax-.02, az+.0, -52, 'ActSitRead', .02, 20, (ax-.62, az-.42))
    k.use('marlowe_novel', ax-.30, 1.0, az-.10, 1.0)
    k.put('lamp_tall', min(ax+.62, x1-.27), 0, az-.52)
    k.drum(min(ax+.62, x1-.27), az-.52, .16, 0, 1.3)
    k.lamp(min(ax+.62, x1-.27), 1.44, az-.52, (1.25, .92, .58), .07)
    tx, tz = ax-.62, az+.55
    k.lathe([(.23, .50), (.24, .505), (.24, .522), (.23, .528), (0, .528)], 20, OAK, (tx, 0, tz), cap=False)
    k.lathe([(.022, .06), (.03, .25), (.02, .50)], 10, OAK, (tx, 0, tz), cap=False)
    for i in range(3):
        t = math.tau*i/3
        k.tube([(tx+.02*math.cos(t), .12, tz+.02*math.sin(t)), (tx+.12*math.cos(t), .07, tz+.12*math.sin(t)), (tx+.19*math.cos(t), .0, tz+.19*math.sin(t))], .014, OAK, 6)
    k.drum(tx, tz, .2, 0, .5)
    k.put('cup', tx+.08, .529, tz+.04, 200, tint=rgb(226, 220, 204))
    k.put('pile_b0', tx-.07, .529, tz-.04, 60, scale=.9)
    k.lying('rug_b', -1.25, fz-.92+.0, -1.25+1.34, fz+1.08, .008)
    # ---- the right wall as far as the stair
    with k.against('right'):                                  # x: from the back to the street
        c = WALL+d/2
        a, b = c+wz+.10, c+az-1.05
        if b-a > .7:
            shelves(k, r, a, b, .10, n, OAK, deep=.24, loose=.3)
            k.solid(a, 0, b, .25, 0, high)
            card(k, 5, (a+b)/2, 1.60, .246, roll=2)
            k.seat('browse', (a+b)/2, .66, 180, 'ActBrowse')
        frame(k, 'etching2', c+wz-.9, 1.70, .42, .31, BLACKOAK)
        frame(k, 'etching0', c+wz-1.7, 1.62, .42, .31, BLACKOAK)
        k.put('sconce', c+sh+.55, 1.75, .015)
        for q in (-.105, .105):
            k.lamp(c+sh+.55+q, 1.86, .11, tuple(v*.34 for v in WARM), .07)
        a2, b2 = -d/2+.30, c+sh-1.0
        if b2-a2 > .6:
            shelves(k, r, a2, b2, .10, n, PINE, deep=.24, loose=.4)
            k.solid(a2, 0, b2, .25, 0, high)
    # ---- round the opening of the stair: low shelves for a rail
    lng = wz-sh
    with k.at(sx-.02, 0, (wz+sh)/2, turn=-90):
        with k.at(0, 0, .0):
            shelves(k, r, -lng/2+.0, lng/2, .10, 3, PINE, deep=.25, loose=.4)
    k.box(sx-.02, 0, sh, sx-.004, 1.03, wz, PINE, 'd')
    k.solid(sx-.28, sh, sx, wz+.02, 0, 1.1)
    k.box(sx-.02, 0, wz-.0, x1, 1.0, wz+.03, PINE, 'd', bevel=.004)
    k.solid(sx-.28, wz, x1, wz+.05, 0, 1.1)
    with k.at((sx+x1)/2, 0, wz+.03):
        k.picture('card_b11', -.17, .72, .17, .72+.116, .002)
    for i in range(4):
        k.put(f'pile_b{(i*2+1) % 6}', sx-.14, 1.036, wz-.35-i*(lng-.6)/3, 90+r.uniform(-15, 15))
    # ---- the back wall
    with k.against('back'):
        shelves(k, r, x0+.27, sx-.10, .10, n, OAK, deep=.24, loose=.4)
        k.solid(x0+.26, 0, sx-.10, .25, 0, high)
        card(k, 8, x0+1.2, 1.60, .246, roll=-2)
        k.put('chair_wheel', sx-.40, 0, .74, 200, tint=rgb(120, 82, 54))
        k.put('pile_b2', sx-.40, .458, .74, 10)
        k.drum(sx-.40, .74, .2, 0, .8)
        # his great-aunt's typewriter, on a trunk, with a guide of 1911 beside it
        k.box(sx+.12, .0, .06, sx+.84, .46, .52, ('gloss', rgb(74, 52, 40)), 'd', bevel=.02)
        for q in (.20, .72):
            k.box(sx+q, -.0, .055, sx+q+.05, .463, .525, ('oak', rgb(160, 110, 70)), 'd')
        k.solid(sx+.10, .04, sx+.86, .54, 0, .5)
        k.put('typewriter_b', sx+.34, .463, .28, 8)
        k.put('book_open', sx+.70, .463, .34, -6)
        k.use('marlowe_guide', sx+.62, 1.0, .42, .95)
        frame(k, 'etching1', sx+.46, 1.52, .42, .31, BLACKOAK)
    k.put('bulb', (x0+.26+sx-.3)/2-.2, high-.03, zb+1.4)
    k.lamp((x0+.26+sx-.3)/2-.2, high-.49, zb+1.4, tuple(v*2.1 for v in WARM), .04)
    k.put('bulb', .15, high-.03, sh+1.6)
    k.lamp(.15, high-.49, sh+1.6, tuple(v*2.1 for v in WARM), .04)
    for x, z, m, t in ((x0+.55, zf-3.55, 2, 10), (-.1, zf-3.4, 5, 70), (x0+2.32, zb+.62, 4, 30)):
        k.put(f'pile_b{m}', x, 0, z, t)
        k.drum(x, z, .13, 0, .4)
    # ---- the windows' curtains, what the sun has left of them
    for q in (-wx, wx):
        k.tube([(q-.66, 2.36, zf-.10), (q+.66, 2.36, zf-.10)], .012, 'gilt', 8)
        for sd in (-1, 1):
            g = np.array([[(q+sd*(.42+.24*u), y, zf-.100-.028*math.sin(u*22)*(1-.2*y/2.4)) for y in (.30, 1.3, 2.35)] for u in np.linspace(0, 1, 22)])
            k.sheet(g, ('cloth', rgb(140, 84, 60)), two=True)


assert FRONT
