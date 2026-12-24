"""The two public houses: the Old Dock among the timbered lanes, and one by the water."""
import math

import numpy as np

import paint_pubs  # noqa: F401
from kit import rgb
from room_kit import FRONT, LIT, SHINY, WALL
from room_parts import (beams, bench, chimney, counter, dado, door_frame, door_leaf, frame, front_wall, glazed, hole, plain_door, shelf, steps_out,
                        table_iron)

BRASS = 'gilt'
OAK = ('oak', rgb(92, 64, 46), SHINY)
BLACKOAK = ('oak', rgb(66, 48, 38))
TOP = ('oak', rgb(128, 76, 44), SHINY)
WARM = (1.0, .77, .55)
CLOTHS = [rgb(110, 26, 28), rgb(110, 26, 28), rgb(36, 64, 48), rgb(116, 30, 30)]


def drinks(k, x, z, y, r, n, wide=.2, deep=.2):
    """What lies on a table before anybody sits down: mats, a glass nobody has fetched. The guests' own glasses are the game's."""
    for i in range(n):
        a = math.tau*(i+r.random()*.6)/max(n, 1)
        px, pz = x+wide*math.cos(a), z+deep*math.sin(a)
        k.put(r.choice(('mat0', 'mat1')), px, y, pz, r.random()*90)
        if i == 0:
            k.put('pint_empty', px+r.uniform(-.01, .01), y+.002, pz+r.uniform(-.01, .01), r.random()*360)


def back_bar(k, long, h, r, till=.1):
    """What is behind a bar, in the frame of its wall: a counter with doors and glasses, a mirror, shelves, optics."""
    k.box(-long/2, 0, 0, long/2, .86, .38, OAK, 'bd')
    k.box(-long/2, .86, 0, long/2, .90, .40, TOP, 'b', bevel=.008)
    n = max(2, int(long/.62))
    for i in range(n):                                      # low cupboards: every other one an icebox with a lit front
        a, b = -long/2+long*i/n+.03, -long/2+long*(i+1)/n-.03
        if i % 3 == 1:
            k.box(a, .10, .38, b, .80, .384, ('gloss', rgb(20, 22, 24)), 'b')
            k.rect(a+.03, .14, b-.03, .76, .386, ('gloss', rgb(150, 170, 176), LIT), .03)
            for row in (.16, .46):
                for j in range(6):
                    k.put(r.choice(('bottle_beer', 'bottle_mixer')), a+.06+(b-a-.12)*j/5, row, .40, 0, tint=r.choice((rgb(190, 60, 40), rgb(210, 190, 70), rgb(60, 110, 80), rgb(220, 214, 200))))
        else:
            k.box(a, .10, .38, b, .80, .396, OAK, 'b', bevel=.006)
            k.box(b-.07, .42, .396, b-.05, .50, .41, BRASS, 'b')
    for x in np.linspace(-long/2+.04, long/2-.04, n//2+2):
        k.box(x-.035, .90, 0, x+.035, h-.10, .15, OAK, 'bd', bevel=.008)
    k.box(-long/2, h-.16, 0, long/2, h-.02, .20, OAK, 'b', bevel=.012)
    k.rect(-long/2, .90, long/2, h-.12, .012, ('gloss', rgb(74, 66, 54), SHINY))
    levels = [y for y in (1.22, 1.52, 1.82) if y < h-.42]
    for y in levels:
        k.box(-long/2+.04, y-.022, .01, long/2-.04, y, .15, OAK, 'b', bevel=.004)
    third = long/2-1.15                                     # spirits only in the middle, the rest is what gathers in a pub
    for lv, y in enumerate(levels):
        x = -long/2+.12
        while x < long/2-.12:
            mid = abs(x-till) < 1.15
            if mid and lv == 0:
                if abs(x-till) > .32:
                    k.put(r.choice(('glass_short', 'glass_wine', 'glass_short')), x, y, .08)
                x += .088
            elif mid:
                k.put(f'bottle{r.randrange(8)}', x, y, .08, r.uniform(-14, 14))
                x += r.uniform(.088, .13)
            elif lv == 0:
                k.put(*r.choice((('tankard',), ('tankard',), ('pint_empty',), ('pint_empty',), ('mug',))), x, y, .08, r.random()*360, tint=rgb(206, 196, 170))
                x += r.uniform(.105, .16)
            elif lv == 1:
                n = r.choice(('toby', 'eggs', 'crisp_box', 'crisp_box', 'books3', None, 'plate_up'))
                if n == 'books3':
                    k.put(n, x, y, .13, scale=.72)
                    x += .30
                elif n:
                    k.put(n, x+.06, y, .08, r.uniform(-12, 12), tint=r.choice((rgb(180, 50, 40), rgb(60, 110, 70), rgb(70, 90, 150), rgb(210, 160, 60))))
                x += r.uniform(.22, .34)
            else:
                n = r.choice(('plate_up', 'toby', 'tankard', None))
                if n:
                    k.put(n, x+.06, y, .07, 0, tint=r.choice((rgb(226, 220, 204), rgb(120, 146, 176))))
                x += r.uniform(.20, .36)
    for i in range(6):                                      # optics in a row, at the height of a hand
        k.put(f'optic{i}', till-.32-i*.125, 1.80, .155)
    cigs = till+.72
    k.picture('cigarettes', cigs-.36, 1.56, cigs+.36, 2.02, .158)
    k.picture('postcards', -long/2+.4, 1.86, -long/2+1.2, 2.2, .152)
    frame(k, 'nuts', long/2-.5, 1.72, .24, .30, BLACKOAK, z=.15)
    # the till, in the middle where everybody can see it
    k.box(till-.20, .90, .06, till+.20, 1.06, .40, ('gloss', rgb(58, 56, 54)), 'd', bevel=.01)
    with k.at(till, 1.06, .20, tilt=-38):
        k.box(-.19, -.02, -.10, .19, .02, .12, ('gloss', rgb(66, 62, 58)), 'd')
        k.lying('till', -.17, -.08, .17, .11, .0215)
    k.box(till-.07, 1.10, .06, till+.07, 1.20, .12, ('gloss', rgb(48, 46, 44)), '', bevel=.006)
    k.picture('till_sum', till-.06, 1.115, till+.06, 1.185, .1215, flags=LIT)
    k.solid(-long/2, 0, long/2, .40, 0, 1.4)


def old_dock(k):
    """The Old Dock: low, black oak, brown plaster, a fire; the bar along the left, the window with its bench to the street."""
    s, r = k.site, k.r
    rnd = __import__('random').Random(5)
    w, d = s.w, s.d
    h = min(s.h, 2.62)
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    plaster, wood = ('stucco', rgb(228, 214, 180)), ('oak', rgb(70, 50, 38))
    paint = ('gloss', rgb(24, 46, 38), SHINY)

    # ---- the front: oak, plaster, a long low window, a door with bottle glass
    dx = float(np.clip(s.door, x0+.65, x1-.65))
    side = 1 if dx < 0 else -1                              # where the long window is
    door = hole(dx-.52, 0, dx+.52, 2.06)
    wa, wb = (dx+.90, x1-.30) if side > 0 else (x0+.30, dx-.90)
    long_ = hole(wa, .92, wb, 2.02)
    front_wall(k, [door, long_], plaster)
    with k.of(group=FRONT):
        top = s.head
        k.box(s.left, 2.16, 0, s.right, 2.62, .05, paint, 'b', bevel=.012)                                # the name board
        fw = min(4.6, s.right-s.left-.5)
        ends = (s.left+.62, s.right-.12) if side > 0 else (s.left+.12, s.right-.62)
        fw = min(fw, ends[1]-ends[0])
        c = (ends[0]+ends[1])/2
        k.picture('fascia_dock', c-fw/2, 2.18, c+fw/2, 2.18+fw*84/1000, .052)
        for y0, y1, z in ((2.62, 2.70, .09), (2.08, 2.16, .06)):
            k.box(s.left, y0, 0, s.right, y1, z, wood, 'b', bevel=.01)
        posts = [s.left+.09, dx-.62, dx+.62, wa-.09 if side > 0 else wb+.09, wb+.09 if side > 0 else wa-.09, s.right-.09]
        for x in posts:
            k.box(x-.085, s.foot, 0, x+.085, 2.08, .045, wood, 'b', bevel=.012)
            k.box(x-.085, 2.70, 0, x+.085, top, .045, wood, 'b', bevel=.012)
        k.box(s.left, s.foot, 0, s.right, .10, .05, wood, 'b')
        a, b = min(wa, wb)-.02, max(wa, wb)+.02
        k.box(a, .10, 0, b, .84, .03, paint, 'b')
        n = int((b-a)/.62)
        k.boxes([(a+(b-a)*i/n+.06, .18, .03, a+(b-a)*(i+1)/n-.06, .76, .042) for i in range(n)], paint, 'b')
        k.box(a-.05, .84, 0, b+.05, .90, .10, wood, 'b', bevel=.012)
        for i in range(3):                                  # swan necks over the board
            x = c+(i-1)*fw*.36
            k.tube([(x, 2.72, .02), (x, 2.92, .10), (x, 2.94, .30), (x, 2.84, .40)], .011, BRASS, 7)
            k.lathe([(.075, -.03), (.05, .03), (.018, .06), (.014, .09)], 14, BRASS, (x, 2.80, .40), cap=False)
            k.lathe([(.0, -.05), (.025, -.03), (.02, .02)], 10, ('stucco', rgb(255, 210, 140), LIT), (x, 2.80, .40), ao=.9, cap=False)
            k.lamp(x, 2.74, .40, tuple(q*.55 for q in WARM), .04, (0, -.86, -.5), .0, .6)
        far = (wb+.2, s.right-.2) if side > 0 else (s.left+.2, wa-.2)
        if far[1]-far[0] > .7:
            frame(k, 'blackboard', (far[0]+far[1])/2, 1.42, .46, .64, wood, z=.01)
        for x in (posts[0]+.30, posts[-1]-.30):
            k.tube([(x, 2.40, .05), (x, 2.42, .30)], .008, ('gloss', rgb(18, 18, 20)), 6)
            for q in range(3):
                a = q*math.tau/3
                k.tube([(x, 2.41, .30), (x+.13*math.cos(a), 1.98, .30+.13*math.sin(a))], .003, ('gloss', rgb(18, 18, 20)), 4, cap=False)
            k.lathe([(.03, 1.80), (.11, 1.86), (.15, 1.96), (.13, 1.98)], 12, 'soil', (x, 0, .30), cap=False)
            for q in range(9):
                with k.at(x, 1.93, .30, turn=q*40, tilt=-18-14*(q % 3)):
                    k.quads([[(-.13, -.10-.05*(q % 2), .08), (.13, -.10-.05*(q % 2), .08), (.13, .16, .02), (-.13, .16, .02)]], 'flowers' if q % 3 else 'leaves', uv=[[(0, 0), (1, 0), (1, 1), (0, 1)]], two=True)
        lx = dx-side*.64
        k.box(lx-.02, 1.86, .04, lx+.02, 1.90, .16, ('gloss', rgb(18, 18, 20)))
        k.lathe([(.045, 1.60), (.07, 1.84)], 6, ('stucco', rgb(255, 206, 130), LIT), (lx, 0, .16), ao=.35, cap=False)
        k.lathe([(.08, 1.84), (.05, 1.90), (.01, 1.95)], 6, ('gloss', rgb(18, 18, 20)), (lx, 0, .16))
        k.lathe([(0, 1.585), (.05, 1.60)], 6, ('gloss', rgb(18, 18, 20)), (lx, 0, .16), cap=False)
        k.lamp(lx, 1.70, .17, tuple(q*.5 for q in WARM), .06)
        frame(k, 'hours', dx+(-.98 if side > 0 else .98) if (dx-.62-s.left > .5 if side > 0 else s.right-dx-.62 > .5) else dx+side*.0, 1.55, .30, .375, wood, z=.03)
        # the board over the street, on an iron arm
        bx = s.left+.30 if side > 0 else s.right-.30
        iron = ('gloss', rgb(18, 18, 20))
        with k.at(bx, 0, 0, turn=90):
            k.tube([(0, 3.10, 0), (-.95, 3.10, 0)], .018, iron, 8)
            k.tube([(-.02, 2.80, 0), (-.30, 2.84, 0), (-.55, 3.06, 0)], .011, iron, 7)
            for q in (-.28, -.82):
                k.tube([(q, 3.10, 0), (q, 3.02, 0)], .007, iron, 5)
            for turn in (0, 180):
                with k.at(-.55, 0, 0, turn=turn):
                    k.picture('hanging_dock', -.30, 2.22, .30, 3.02, .020)
            k.plate(hole(-.88, 2.19, -.22, 3.05), [hole(-.85, 2.22, -.25, 3.02)], -.028, .028, iron, edge=True, back=True)
    door_frame(k, door, wood, step='sandstone')
    steps_out(k, door)
    glazed(k, long_, wood, cols=max(3, int((wb-wa)/.62)), z=-.13, bar=.05, rim=.055, leads=(.155, .20), board=OAK, clear=.72)
    door_leaf(k, door, ('gloss', rgb(24, 46, 38), SHINY), glass=(1.12, 1.86), left=side > 0, panels=2)
    k.use('door', dx, 1.0, -.4)

    # ---- the shell
    with k.papered('oldboards', 1.15):
        k.floor(x0, zb, x1, zf, 0, None)
    with k.papered('plaster', 1.6, rgb(240, 230, 208)):
        k.floor(x0, zb, x1, zf, h, None, up=False)
        for side_, long, holes in (('left', d, ()), ('right', d, ()), ('back', w, ())):
            with k.against(side_):
                k.plate([(-long/2, 0), (long/2, 0), (long/2, h), (-long/2, h)], holes, -.2, 0, None)
        with k.against('front'):
            k.plate([(-w/2, 0), (w/2, 0), (w/2, h), (-w/2, h)], [hole(-q.hi[0], q.lo[1], -q.lo[0], q.hi[1]) for q in (door, long_)], -.12, 0, None)
    beams(k, w, zf, zb, h, BLACKOAK, big=.20, step=2.35, joist=.46)
    bar0, bar1 = -3.7, -min(9.1, d-2.4)                     # the bar's ends along the room
    bx = x0+.36+.86+.56                                     # its edge
    fire_z = -5.5
    with k.against('left'):
        dado(k, d, 1.06, OAK, OAK, gaps=[(-(bar0)-.35-d/2+0-.0-.4, -(bar1)-.35-d/2+.9)])
    with k.against('back'):
        dado(k, w, 1.06, OAK, OAK, gaps=[(-w/2+.42, -w/2+1.42)])
    with k.against('right'):
        dado(k, d, 1.06, OAK, OAK, gaps=[(d/2+.35+fire_z-.98, d/2+.35+fire_z+.98)])
    for z in (zf-.06, -3.45, -7.3, zb+.06):                 # posts in the walls carry the beams
        for x, t in ((x0, .09), (x1, -.09)):
            k.box(min(x, x+t), 1.06, z-.10, max(x, x+t), h-.0, z+.10, BLACKOAK, 'ud', bevel=.012)

    # ---- the bar
    mid, long = (bar0+bar1)/2, bar0-bar1
    with k.against('left'):
        with k.at(-(mid+WALL+d/2)*1., 0, 0):
            back_bar(k, long-.1, h-.12, rnd)
    counter(k, [(bx, bar0), (x0, bar0)], OAK, TOP, wide=.5)
    counter(k, [(bx, bar1), (bx, bar0+.06)], OAK, TOP, wide=.56)
    top = 1.08
    for i, n in enumerate(('bitter', 'best', 'porter')):
        z = mid+.62-i*.30
        k.put('handpump', bx-.30, top, z, 90)
        k.put(f'badge_{n}', bx-.30, top, z, 90)
    k.put('fount', bx-.28, top, mid-.55, 90)
    k.put('fount', bx-.28, top, mid-.85, 90)
    k.lying('towel', bx-.20, mid+.22, bx+.02, mid+.72, top+.002, turn=1)
    k.put('ice', bx-.12, top, mid+1.25)
    k.put('charity', bx-.14, top, bar1+.45, 90)
    k.put('ashtray', bx-.08, top, mid+1.7, tint=rgb(120, 26, 24))
    k.put('ashtray', bx-.10, top, mid-1.6, tint=rgb(196, 190, 176))
    for i in range(5):
        z = bar0-.45-i*(long-.9)/4.2
        k.put('stool_bar', bx+.36, 0, z, rnd.random()*90, tint=CLOTHS[i % 4])
        k.drum(bx+.36, z, .17, 0, .7)
        k.seat('bar', bx+.36, z, -90, 'ActSit', .34, way=(bx+.72, z), cup=(bx-.06, top+.002, z+.05))
        k.put(rnd.choice(('mat0', 'mat1')), bx-.06, top, z+.05, rnd.random()*80)
    for i in range(3):
        k.seat('serve', x0+.36+.44, bar0-.8-i*(long-1.6)/2, 90, 'ActStand')
    k.use('bar', bx+.1, 1.1, mid, 1.3)
    # over the bar: a shelf for glasses, a bell, small lamps
    k.box(bx-.42, h-.44, bar1+.1, bx-.02, h-.41, bar0-.1, OAK, '', bevel=.006)
    for z in np.linspace(bar1+.3, bar0-.3, 5):
        k.box(bx-.24, h-.41, z-.012, bx-.20, h-.02, z+.012, BRASS, 'ud')
    for i in range(int(long/.105)):
        if rnd.random() < .82:
            z = bar1+.2+i*.103
            if z < bar0-.18:
                k.put('pint_empty', bx-.12-(i % 2)*.13, h-.41, z)
    k.put('bell_bar', bx-.30, h-.72, bar0-.20, 90)
    for z in np.linspace(bar1+.7, bar0-.7, 3):
        with k.at(bx-.20, h-.44, z):
            k.lathe([(.05, -.07), (.03, -.02), (.012, 0)], 12, BRASS, cap=False)
            k.lathe([(0, -.075), (.028, -.06), (.022, -.02)], 10, ('stucco', rgb(255, 214, 150), LIT), ao=.8, cap=False)
        k.lamp(bx-.20, h-.53, z, tuple(q*.85 for q in WARM), .04, (0, -1, 0), .0, .7)
    # the way behind it: a flap at the far end
    zf0 = bar1-.02
    k.box(bx-.52, top-.05, zf0-.74, bx+.04, top, zf0, TOP, '', bevel=.012)
    k.box(bx-.10, .12, zf0-.72, bx-.06, top-.06, zf0-.02, OAK, '', bevel=.006)
    k.solid(bx-.14, zf0-.74, bx+.04, zf0, 0, top)
    with k.against('left'):
        plain_door(k, -(bar1-.62+WALL+d/2), OAK, .74, 1.95, frame_m=BLACKOAK)
    k.put('coat', x0+.02, 1.75, bar1-1.25, 90, tint=rgb(70, 74, 60))

    # ---- the fire
    with k.against('right'):
        c = fire_z+WALL+d/2
        with k.at(c, 0, 0):
            chimney(k, 1.86, .40, (1.12, .98), h, ('stucco', rgb(224, 206, 170)))
            for i in range(9):
                k.put('horseshoe', -.62+i*.155, 1.17+.0, .455, tint=None)
            k.box(-.19, 1.52, .40, .19, 1.86, .47, OAK, 'b', bevel=.02)                                     # a clock that is slow on purpose
            with k.at(0, 1.69, .472, tilt=90):
                k.lathe([(.135, 0), (.14, .006), (.13, .012)], 24, BRASS, cap=False)
                k.lathe([(.128, .006), (0, .007)], 24, ('stucco', rgb(236, 228, 204)), cap=False)
            for a, l in ((-62, .10), (38, .072)):
                with k.at(0, 1.69, .482, roll=-a):
                    k.box(-.004, 0, 0, .004, l, .002, ('gloss', rgb(20, 18, 18)))
            for x, n in ((-.78, 'toby'), (-.52, 'mug'), (.50, 'toby'), (.76, 'toby')):
                k.put(n, x, 1.245, .44, rnd.uniform(-20, 20), tint=rgb(196, 160, 96))
            k.put('scuttle', .80, .05, .62)
            k.tube([(-.72, .06, .62), (-.70, .62, .50)], .008, BRASS, 6)
            k.tube([(-.80, .06, .60), (-.76, .60, .50)], .008, BRASS, 6)
        k.use('fire', c, .6, .6)

    # ---- seats: the bench in the window, a settle along the wall, tables
    wx = (min(wa, wb), max(wa, wb))
    pad = ('cloth', rgb(112, 26, 28))
    ta, tb = wx[0]+(wx[1]-wx[0])*.25, wx[0]+(wx[1]-wx[0])*.77
    with k.against('front'):
        a, b = -wx[1], -wx[0]
        bench(k, max(a, -x1+.0), b, OAK, pad, back=.90, table=lambda x: 0 if x > (a+b)/2 else 1, act='ActSit',
              cup=lambda x: (min((-ta, -tb), key=lambda t: abs(t-x))+.3*max(-.6, min(.6, x-min((-ta, -tb), key=lambda t: abs(t-x)))), .722, .46+.30))
    tz = zf-.42-.46
    for i, (tx, wide) in enumerate(((ta, .60), (tb, .74))):
        hh = table_iron(k, tx, tz, wide, round_=i == 0, d=.60)
        drinks(k, tx, tz, hh, rnd, 3, wide=wide*.26, deep=.15)
        k.put('ashtray', tx, hh, tz, tint=rgb(120, 26, 24))
        for q in (-.24, .24):
            k.put('stool_low', tx+q, 0, tz-.58, rnd.random()*90, tint=CLOTHS[(i*2+(q > 0)) % 4])
            k.seat('table', tx+q, tz-.58, 0, 'ActSit', .02, i, (tx+q*1.4, tz-.95), cup=(tx+q*.72, hh+.002, tz-.16))
    k.put('paper', tb+.14, .72, tz+.05, 24)
    k.use('window', tb, .9, tz, 1.3)
    with k.against('right'):
        c = WALL+d/2
        a, b = c+fire_z+1.25, c+zf-.75                      # from the fire to the window
        tz2 = (fire_z+1.25+zf-.75)/2
        bench(k, a, b, OAK, pad, back=1.12, table=2, cup=lambda x: (c+tz2+max(-.36, min(.36, (x-c-tz2)*.5)), .722, .42+.46-.20))
    hh = table_iron(k, x1-.42-.46, tz2, .62, d=.92)
    drinks(k, x1-.88, tz2, hh, rnd, 4, wide=.18, deep=.32)
    k.put('crisps_open', x1-.80, .722, tz2-.02, 70, tint=rgb(210, 212, 214))
    k.put('ashtray', x1-.88, hh, tz2, tint=rgb(196, 190, 176))
    for q in (-.30, .30):
        k.put('chair_wheel', x1-1.55, 0, tz2+q, 90+rnd.uniform(-14, 14), tint=rgb(120, 82, 54))
        k.seat('table', x1-1.55, tz2+q, 90, 'ActSitTalk', .02, 2, (x1-1.98, tz2+q), cup=(x1-1.07, hh+.002, tz2+q*.9))
        k.drum(x1-1.55, tz2+q, .17, 0, .45)
    # beyond the fire: a round table, the machine, the board
    tx, tz3 = x1-1.25, fire_z-2.15
    hh = table_iron(k, tx, tz3, .78, round_=True)
    drinks(k, tx, tz3, hh, rnd, 4, wide=.24, deep=.24)
    k.put('ashtray', tx+.02, hh, tz3, tint=rgb(120, 26, 24))
    for i in range(4):
        a = i*90+38
        px, pz = tx+.66*math.sin(math.radians(a)), tz3+.66*math.cos(math.radians(a))
        k.put('chair_wheel', px, 0, pz, a+180+rnd.uniform(-10, 10), tint=rgb(120, 82, 54))
        k.drum(px, pz, .17, 0, .45)
        k.seat('table', px, pz, a+180, 'ActSitTalk' if i % 2 else 'ActSit', .02, 3, (tx+1.08*math.sin(math.radians(a)), tz3+1.08*math.cos(math.radians(a))),
               cup=(tx+.26*math.sin(math.radians(a+9)), hh+.002, tz3+.26*math.cos(math.radians(a+9))))
    fruit_machine(k, x1-.02, zb+2.25, -90)
    # the oche
    with k.against('back'):
        bx_ = min(w/2-1.05, 1.1)
        with k.at(bx_, 1.73, .004, tilt=90):
            k.lathe([(.36, 0), (.365, .02), (.30, .03), (.235, .034)], 36, ('cloth', rgb(74, 40, 26)), cap=False)
        k.picture('dartboard', bx_-.228, 1.73-.228, bx_+.228, 1.73+.228, .040)
        for x in (-.52, .52):
            k.box(bx_+x-.13, 1.34, 0, bx_+x+.13, 2.10, .02, ('gloss', rgb(22, 24, 24)), 'b')
        k.tube([(bx_-.10, 2.28, .30), (bx_, 2.30, .34), (bx_+.10, 2.28, .30)], .02, BRASS, 7)
        k.tube([(bx_, 2.30, .33), (bx_, 2.34, .16), (bx_, 2.30, .01)], .008, BRASS, 6)
        k.lamp(bx_, 2.24, .36, tuple(q*1.1 for q in WARM), .05, (0, -.72, -.69), .5, .85)
        k.use('darts', bx_, 1.6, 2.2, 1.2)
        k.mark('board', bx_, 1.73, .043)
        frame(k, 'regulars', bx_-1.0, 1.62, .32, .25)
        plain_door(k, -w/2+.92, OAK, .76, 1.96, frame_m=BLACKOAK)
    k.box(bx_-.62, .002, zb, bx_+.62, .010, zb+2.45, ('rubber', rgb(120, 120, 120)), 'd')
    k.box(bx_-.40, .010, zb+2.37, bx_+.40, .022, zb+2.41, BRASS, 'd')
    # ---- walls
    with k.against('right'):
        c = WALL+d/2
        frame(k, 'etching0', c-1.55, 1.62, .42, .31)
        frame(k, 'etching1', c-2.35, 1.56, .34, .25)
        frame(k, 'etching2', c-3.10, 1.64, .42, .31)
        frame(k, 'mirror', c+fire_z-2.62, 1.62, .90, .63, OAK, border=.06, deep=.035)
        lamps = (c-1.05, c-2.75, c+fire_z-1.25, c+fire_z-3.45)
        for x in lamps:
            k.put('sconce', x, 1.86, .015)
            for q in (-.105, .105):
                k.lamp(x+q, 1.97, .15, tuple(v*.32 for v in WARM), .07)
    with k.against('left'):
        c = WALL+d/2
        frame(k, 'blackboard', -(c-1.75), 1.62, .50, .70, BLACKOAK)
        frame(k, 'eighteen', -(c-2.62), 1.60, .30, .20)
        k.put('sconce', -(c-1.05), 1.86, .015)
        for q in (-.105, .105):
            k.lamp(-(c-1.05)+q, 1.97, .11, tuple(v*.32 for v in WARM), .07)
    with k.against('back'):
        k.put('sconce', -w/2+1.75, 1.86, .015)
        for q in (-.105, .105):
            k.lamp(-w/2+1.75+q, 1.97, .11, tuple(v*.32 for v in WARM), .07)
        shelf(k, -w/2+.5, w/2-.3, 2.24, BLACKOAK, .16)
        for i in range(7):
            x = -w/2+.75+i*(w-1.3)/6.5
            with k.at(x, 2.24, .05, tilt=-78):
                k.put('plate', 0, .0, -.125, tint=rnd.choice((rgb(226, 220, 204), rgb(120, 146, 176), rgb(206, 170, 120))))
    for z, x in ((-2.35, bx+1.5), (fire_z-2.15, tx-.2), (zb+1.6, bx+.5)):
        k.put('lantern', x, h-.20, z)
        k.lamp(x, h-.43, z, tuple(q*3.6 for q in WARM), .06)
    k.put('umbrella', dx-side*.66, 0, zf-.14, 0, 7, tint=rgb(24, 26, 34))
    k.boundary([(dx-.45, dx+.45)])
    k.tread((0, 0, zf+.35), (0, 0, zb), w/2+.0)
    k.marks.update(eye=(0., 1.5, -d*.45), name='The Old Dock', height=h)


def fruit_machine(k, x, z, turn):
    """Lucky Tide: a cabinet full of lamps."""
    with k.at(x, 0, z, turn=turn):
        body = ('oak', rgb(60, 40, 30), SHINY)
        k.box(-.33, 0, .02, .33, 1.72, .52, body, 'b', bevel=.012)
        k.box(-.30, .62, .52, .30, .74, .60, 'chrome', 'b', bevel=.01)
        for i in range(6):
            k.box(-.26+i*.092, .665, .60, -.20+i*.092, .705, .612, ('gloss', [rgb(240, 60, 40), rgb(250, 200, 40), rgb(60, 180, 90)][i % 3], LIT), 'b', ao=.05)
        with k.at(0, .76, .523):
            k.picture('fruit_face', -.285, 0, .285, .76, 0, flags=LIT)
            for i in range(3):
                k.mark(f'reel{i}', -.147+i*.157, .222, .004)
        k.box(-.24, .16, .52, .24, .34, .56, 'chrome', 'b', bevel=.008)
        k.box(-.21, .19, .55, .21, .31, .562, ('gloss', rgb(12, 12, 14)), 'b')
        k.box(.20, .80, .52, .28, .94, .545, 'chrome', 'b')
        k.lamp(0, 1.15, .72, (.34, .32, .30), .18, (0, -.1, 1), -.1, .5)
        k.solid(-.33, 0, .33, .56, 0, 1.72)
        k.use('fruit', 0, 1.0, .85, 1.0)
        k.seat('queue', 0, .95, 180, 'ActWait')


DRINKS = tuple(f'{b}{i}' for b in ('bitter', 'lager') for i in range(4))+('pint_empty', 'glass_short', 'glass_wine')      # what the game puts before the guests
PLACES = {'old_dock': dict(build=old_dock, boards=('The Old Dock', 'The Weaver', 'Seven Stars'), zones=('old',), size=(6.7, 11.6, 2.7), kind='pub', raw=('reel',), spare=('dart',)+DRINKS,
                           hours=[(12, 22.5)]+[(11, 15, 17.5, 23)]*4+[(11, 23)]*2)}
