"""The Kingsmere Courier: a front office of 1931 with a counter on either side of the stairs, and over it the newsroom, where the
stairs come up in the middle of everybody. places_press_radio.py has Radio Kingsmere 97.1."""
import math
from random import Random

import numpy as np
from shapely.geometry import box as area

import paint_press  # noqa: F401
import things_a  # noqa: F401
import things_b_books  # noqa: F401
import things_cafe  # noqa: F401
import things_press  # noqa: F401
from kit import rgb
from room_kit import ALWAYS, FRONT, LIT, SHINY, WALL
from room_parts import door_frame, door_leaf, frame, front_wall, glazed, hole, radiator, skirting, steps_out

G = 'gloss'
BRASS, STEEL = 'gilt', 'chrome'
BLACKG, IRON, CHAR = (G, rgb(16, 18, 20), SHINY), (G, rgb(28, 30, 32)), (G, rgb(44, 46, 48))
TUBE, BULB, SAFE = (.86, 1., .93), (1., .78, .55), (1., .055, .02)
WALNUT, WALNUTD, OAK, OAKD = ('oak', rgb(168, 112, 74), SHINY), ('oak', rgb(112, 72, 50), SHINY), ('oak', rgb(150, 106, 68)), ('oak', rgb(98, 68, 46))
PAPER, NEWS = ('stucco', rgb(236, 232, 220)), ('stucco', rgb(206, 200, 184))


def times(c, k):
    return tuple(v*k for v in c)


def flip(holes):
    return [hole(-q.hi[0], q.lo[1], -q.lo[0], q.hi[1]) for q in holes]


def pinned(k, name, x, y, w, h, z=.004, roll=0.):
    """Paper on a wall, in its frame, its middle at x, y."""
    with k.at(x, y, z, roll=roll):
        k.picture(name, -w/2, -h/2, w/2, h/2, 0)


def panes(k, x0, x1, y0, y1, n, m, model, wide, high, bar=.04, deep=.05, rows=1):
    """Glass between two parts of a room, in a frame: x0..x1 at z = 0, n panes. The glass is a model, so that the rain keeps off it."""
    w = (x1-x0)/n
    k.boxes([(x0+i*w-bar/2, y0, -deep/2, x0+i*w+bar/2, y1, deep/2) for i in range(n+1)], m)
    k.boxes([(x0, y, -deep/2, x1, y+bar, deep/2) for y in [y0-bar/2]+[y0+(y1-y0)*j/rows-bar/2 for j in range(1, rows)]+[y1-bar/2]], m)
    for i in range(n):
        for j in range(rows):
            k.put(model, x0+(i+.5)*w, y0+(y1-y0)*(j+.5)/rows, 0, scale=(w/wide, (y1-y0)/rows/high, 1.))


# ==================================================================================================== the Kingsmere Courier
CREAM, CREAMD = ('faience', rgb(228, 218, 190), SHINY), ('faience', rgb(196, 182, 150), SHINY)
LOW, HIGH_, LINE = (G, rgb(84, 104, 86)), ('plaster', .85, rgb(236, 226, 194)), (G, rgb(44, 58, 48))
SASH = (G, rgb(38, 50, 46))
STAIRW, RISES, GO, FOOT = .86, 24, .25, -2.90                 # half the stairs' width, how many rises, a tread, where they begin


def courier(k):
    s, r = k.site, Random(31)
    w, d, up = s.w, s.d, s.up
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    h, top = up-.30, up+min(3.35, s.head2-up-.24)
    rise = up/RISES
    sh = FOOT-(RISES-1)*GO                                    # the head of the stairs
    gb = FOOT-8*GO                                            # where the stairs go through
    wz = gb-.14                                               # and the floor above is open
    door, side, fan, shops, sash = outside(k, s, up)
    shell(k, s, h, top, up, sh, wz, gb, [door, *side, *fan, *shops], sash)
    stairs(k, rise, sh, wz, gb, up, h)
    front_office(k, r, x0, x1, zf, gb, h)
    with k.at(0, up, 0):
        newsroom(k, r, x0, x1, zf, zb, sh, wz, top-up, sash)
    k.boundary([(-.50, .50)])
    # where feet can go
    k.tread((0, 0, zf+.35), (0, 0, gb), w/2)
    k.tread((0, up, zf), (0, up, wz), w/2, .28)
    for q in (-1, 1):
        a, b = sorted((q*STAIRW, q*w/2))
        k.tread(((a+b)/2, up, wz), ((a+b)/2, up, sh), (b-a)/2, .28)
    k.tread((0, up, sh), (0, up, zb), w/2, .28)
    open_ = area(x0, zb, x1, zf).difference(area(-STAIRW, sh, STAIRW, wz))
    k.marks.update(eye=(2.4, 1.6, -2.4), name='The Kingsmere Courier', height=h, top=top, open2=open_)


def outside(k, s, up):
    """Nineteen thirty-one: cream tiles, black glass, brass, and more letters than the street needs."""
    top, low = 3.16, foot(s)
    door = hole(-.52, 0, .52, 2.28)
    side = [hole(-1.02, .36, -.60, 2.28), hole(.60, .36, 1.02, 2.28)]
    fan = [hole(-1.02, 2.42, 1.02, top)]
    a, b = max(s.left+.62, -s.w/2+.12), min(s.right-.62, s.w/2-.12)                 # no window reaches past the room behind it
    shops = [hole(a, .62, -1.62, top), hole(1.62, .62, b, top)]
    mid = ((a-1.62)/2, (b+1.62)/2)
    wide = min(3.0, (b-1.62)-.5)
    sash = [hole(m-wide/2, up+.86, m+wide/2, up+2.62) for m in mid]+[hole(-.92, up+.86, .92, up+2.62)]
    front_wall(k, [door, *side, *fan, *shops], CREAM, y0=low, y1=3.30)
    front_wall(k, [], CREAM, y0=3.30)
    front_wall(k, sash, CREAM, y0=s.head, y1=s.head2)
    with k.of(group=FRONT):
        for u, v, t in ((s.left, -1.06, .50), (1.06, s.right, .50), (-1.06, -.54, .34), (.54, 1.06, .34)):                      # black glass at the foot, but not across the door
            k.box(u, low, 0, v, t, .05, BLACKG, 'bd', bevel=.012)
        for x in (-1.32, 1.32, s.left+.31, s.right-.31):       # piers in steps, up to the cornice
            for j, (half, z) in enumerate(((.28, .06), (.19, .12), (.10, .18))):
                k.box(x-half, .50, 0, x+half, s.head2-.42-.12*j, z, (CREAM, CREAM, CREAMD)[j], 'bd', bevel=.012)
        for y, z in ((s.head2-.40, .22), (s.head2-.28, .16), (s.head2-.14, .10)):
            k.box(s.left, y, 0, s.right, y+.12, z, CREAMD if z == .16 else CREAM, 'b', bevel=.012)
        # the name, in a band of black glass between brass
        k.box(s.left, 3.26, 0, s.right, 3.94, .20, BLACKG, 'b', bevel=.01)
        fw = min(7.0, s.right-s.left-1.0)
        k.picture('np_fascia', -fw/2, 3.60-fw*.046, fw/2, 3.60+fw*.046, .2032)
        for y in (3.22, 3.94):
            k.box(s.left, y, 0, s.right, y+.045, .225, BRASS, 'b', bevel=.008)
        k.picture('np_stone', -1.05, up+.36, 1.05, up+.71, .004)
        for q in sash:                                        # sills, and a rib over each window
            k.box(q.lo[0]-.08, q.lo[1]-.09, 0, q.hi[0]+.08, q.lo[1], .11, CREAMD, 'b', bevel=.01)
            k.box(q.lo[0]-.04, q.hi[1], 0, q.hi[0]+.04, q.hi[1]+.10, .05, CREAMD, 'b', bevel=.01)
            for i in range(3):
                k.box(q.lo[0], q.lo[1]-.20-i*.075, 0, q.hi[0], q.lo[1]-.165-i*.075, .022, CREAMD, 'b', bevel=.005)
        for q in shops:
            k.box(q.lo[0]-.06, q.lo[1]-.07, 0, q.hi[0]+.06, q.lo[1], .10, BRASS, 'b', bevel=.01)
        # the sign over the pavement: a blade of iron, a word in red tube on both sides
        sx = s.right-.31
        with k.at(sx, 0, .19):
            k.box(-.10, 3.98, 0, .10, 6.62, .74, IRON, '', bevel=.02)
            for y in (4.02, 6.56):
                k.box(-.115, y, 0, .115, y+.03, .76, BRASS, '', bevel=.004)
            for t in (-90, 90):
                with k.at(math.copysign(.10, -t)*-1, 0, .37, turn=t):
                    for i, c in enumerate('COURIER'):
                        k.letters(c, 0, 6.20-i*.352, .0, .27, ('stucco', rgb(255, 64, 40), ALWAYS), w=.036, deep=.02, lift=.012, backs=False)
        k.lamp(sx-.55, 5.3, .60, (1.3, .17, .10), .5)
        for x in (-2.3, 0, 2.3):                              # troughs that light the name
            k.box(x-.62, 4.00, .22, x+.62, 4.05, .34, IRON, '', bevel=.01)
            k.quads([[(x-.60, 3.998, .24), (x+.60, 3.998, .24), (x+.60, 3.998, .33), (x-.60, 3.998, .33)]], ('stucco', rgb(255, 232, 190), LIT), ao=.35)
            k.lamp(x, 3.96, .34, times(BULB, .8), .3, (0, -.80, -.60), .0, .5)
        # the clock over the door that everybody goes by, although it says what the harbour's says
        with k.at(0, 4.02, .19):
            k.box(-.40, .0, 0, .40, .10, .10, CREAMD, 'b', bevel=.01)
        # news bills behind wire, on both sides of the door
        for i, x in enumerate((-1.32, 1.32)):
            with k.at(x, 1.02, .185):
                k.box(-.20, -.30, 0, .20, .30, .02, IRON, 'b', bevel=.006)
                k.picture(f'np_bill{i}', -.18, -.27, .18, .27, .0226)
                for j in range(6):
                    k.tube([(-.18+j*.072, -.29, .032), (-.18+j*.072, .29, .032)], .0022, STEEL, 4, cap=False)
                k.tube([(-.19, .0, .032), (.19, .0, .032)], .0022, STEEL, 4, cap=False)
        with k.at(-1.32, 1.92, .185):
            k.picture('np_hours', -.13, -.22, .13, .12, .002)
        for x, words in ((mid[0], 'SMALL  ADVERTISEMENTS'), (mid[1], 'NEWS  AND  BACK  NUMBERS')):
            k.letters(words, x, 2.52, -.126, .15, 'gilt', w=.021, deep=.0, lift=.0, backs=False)
        g0, g1 = ground(s, 4.35-.52, .62), ground(s, 4.35+.56, .62)                      # it leaves at five; before that it stands in everybody's way
        with k.at(4.35-.52, g0, .62, turn=4, roll=math.degrees(math.atan2(g1-g0, 1.08))):
            k.put('np_bike', .52, 0, 0)
        k.solid(3.55, .40, 5.15, .84, min(g0, g1), 1.)
        # a flap for news at any hour
        k.box(1.13, 1.62, .185, 1.51, 1.76, .20, BRASS, 'b', bevel=.004)
        k.box(1.17, 1.66, .20, 1.47, 1.715, .206, IRON, 'b')
    door_frame(k, door, SASH, z=-.12, wide=.05, step=None)
    steps_out(k, door, 'granite')
    for q in side:
        glazed(k, q, SASH, cols=1, rows=3, z=-.14, bar=.03, rim=.045)
    glazed(k, fan[0], SASH, cols=6, rows=1, z=-.14, bar=.03, rim=.045)
    for q in shops:
        glazed(k, q, SASH, cols=4, rows=1, z=-.14, bar=.034, rim=.05, transoms=(2.40,), clear=.84)
    for q in sash:
        glazed(k, q, SASH, cols=5 if q.w > 2.2 else 3, rows=1, z=-.15, bar=.030, rim=.045, transoms=(q.lo[1]+.46, q.lo[1]+1.28), clear=.78, board=(G, rgb(206, 200, 176)))
    door_leaf(k, door, SASH, glass=(.30, 2.10), wide=.05, panels=1, left=True, knob=BRASS)
    k.use('door', 0, 1.0, -.4)
    # what the windows show the street: famous mornings, on glass shelves, and bundles that have not gone yet
    for q, m in zip(shops, (-1, 1)):
        with k.of(group=FRONT):
            for i in range(4):
                x = q.lo[0]+(q.hi[0]-q.lo[0])*(i+.5)/4
                name = f'np_framed{i}' if m < 0 else ('np_bill2', 'np_framed1', 'np_map', 'np_bill1')[i]
                wide = .42 if name != 'np_map' else .72
                tall = wide*(220/160 if 'framed' in name else 210/150 if 'bill' in name else 300/420)
                with k.at(x, 1.10+(.12 if i % 2 else 0), -.17):
                    k.box(-wide/2-.02, -.02, -.012, wide/2+.02, tall+.02, 0, OAKD, '')
                    k.picture(name, -wide/2, 0, wide/2, tall, .0026)
                    for e in (-1, 1):
                        k.tube([(e*wide*.4, tall+.02, -.006), (e*wide*.4, q.hi[1]-1.10-(.12 if i % 2 else 0)-.05, -.006)], .0015, STEEL, 4, cap=False)
    return door, side, fan, shops, sash


def shell(k, s, h, top, up, sh, wz, gb, holes, sash):
    """Floors, walls, ceilings. Under the newsroom's back half is the paper store; nobody gets in there but Des."""
    w, d = s.w, s.d
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    with k.papered('np_terrazzo', .98, 0xFFFFFFFF, True):
        k.floor(x0, gb, x1, zf, 0, None)
    k.lying('np_roundel', -.92, zf-2.34, .92, zf-.50, .0026, flags=SHINY)
    ceil_ = ('stucco', rgb(238, 230, 206))
    k.floor(x0, wz, x1, zf, h, ceil_, up=False)
    for a, b in ((x0, -STAIRW), (STAIRW, x1)):
        k.floor(a, gb, b, wz, h, ceil_, up=False)
    dado, cream = 1.32, ('stucco', rgb(226, 216, 186))
    c = (zf+gb)/2
    for x, t in ((x0, 90), (x1, -90)):
        with k.at(x, 0, c, turn=t):
            long = zf-gb
            k.rect(-long/2, dado, long/2, h, 0, cream)
            veneer(k, long, dado)
    with k.at(0, 0, gb):                                      # the back wall, open where the stairs go through it
        o = hole(-STAIRW, 0, STAIRW, h-.30)
        k.plate([(x0, 0), (x1, 0), (x1, h), (x0, h)], [o], -.14, 0, cream, reveal=cream, back=True)
        for q in (-1, 1):
            a, b = sorted((q*(STAIRW+.05), q*w/2))
            with k.at((a+b)/2, 0, 0):
                veneer(k, b-a, dado)
        for j, g in enumerate((.0, .09, .18)):                 # the opening is framed in steps
            m = (CREAM, CREAMD, CREAM)[j]
            for q in (-1, 1):
                a, b = sorted((q*(STAIRW+.05+g), q*(STAIRW+.14+g)))
                k.box(a, 0, 0, b, h-.30+g+.09, .10-.03*j, m, 'bd', bevel=.008)
            k.box(-STAIRW-.05-g, h-.30+g, 0, STAIRW+.05+g, h-.30+g+.09, .10-.03*j, m, 'b', bevel=.008)
    with k.against('front'):
        k.plate([(-w/2, 0), (w/2, 0), (w/2, h), (-w/2, h)], flip(holes), -.12, 0, cream, reveal=CREAMD)
    for j in range(3):                                        # a cove in three steps
        q = .10*(3-j)
        for a, b, e, f in ((x0, x1, zf-q, zf), (x0, x1, gb, gb+q)):
            k.box(a, h-.09*(j+1), e, b, h-.09*j, f, ceil_, 'ulr')
        for a, b in ((x0, x0+q), (x1-q, x1)):
            k.box(a, h-.09*(j+1), gb+q, b, h-.09*j, zf-q, ceil_, 'ufb')
    # ---- upstairs
    with k.papered('np_lino', 1.7):
        k.floor(x0, wz, x1, zf, up, None)
        k.floor(x0, sh, -STAIRW, wz, up, None)
        k.floor(STAIRW, sh, x1, wz, up, None)
        k.floor(x0, zb, x1, sh, up, None)
    with k.papered('whitewash', .95, rgb(238, 230, 204)):
        k.floor(x0, zb, x1, zf, top, None, up=False)
    belt = 1.24
    for side, long, cut in (('left', d, ()), ('right', d, ()), ('back', w, ()), ('front', w, flip(sash))):
        with k.against(side), k.at(0, up, 0):
            q = [t.moved(0, -up) for t in cut]
            H = top-up
            below = [t for t in q]
            for y0, y1, m in ((0, belt, LOW), (belt, H, HIGH_)):
                xs = sorted({-long/2, long/2, *(v for t in below for v in (t.lo[0], t.hi[0]))})
                for a, b in zip(xs[:-1], xs[1:]):
                    free = [(y0, y1)]
                    for t in below:
                        if t.lo[0] < (a+b)/2 < t.hi[0]:
                            free = [e for u, v in free for e in ((u, min(v, t.lo[1])), (max(u, t.hi[1]), v)) if e[1]-e[0] > .002]
                    for u, v in free:
                        if m is LOW:
                            k.rect(a, u, b, v, 0, m)
                        else:
                            with k.papered(*m):
                                k.rect(a, u, b, v, 0, None)
            for t in q:                                       # the depth of the wall round a window
                a, b, u, v = t.lo[0], t.hi[0], t.lo[1], t.hi[1]
                k.quads([[(a, u, -.19), (a, u, 0), (a, v, 0), (a, v, -.19)][::-1], [(b, u, 0), (b, u, -.19), (b, v, -.19), (b, v, 0)][::-1], [(a, v, 0), (b, v, 0), (b, v, -.19), (a, v, -.19)][::-1]], (G, rgb(214, 206, 176)))
            gaps = [(t.lo[0], t.hi[0]) for t in q if t.lo[1] < belt]
            x = -long/2
            for a, b in sorted(gaps)+[(long/2, long/2)]:
                if a-x > .03:
                    k.box(x, belt-.014, 0, a, belt+.014, .006, LINE, 'b')
                x = b
            skirting(k, long, LINE, .16)


def veneer(k, long, high):
    """Walnut in broad sheets, the figure turned at every joint, bands of steel and black."""
    n = max(1, int(round(long/.92)))
    for i in range(n):
        a, b = -long/2+long*i/n, -long/2+long*(i+1)/n
        k.box(a+.004, .16, 0, b-.004, high-.10, .022, ('oak', rgb(176, 118, 78) if i % 2 else rgb(156, 102, 68), SHINY), 'b', bevel=.004)
    k.box(-long/2, 0, 0, long/2, .16, .034, BLACKG, 'bd', bevel=.006)
    k.box(-long/2, high-.10, 0, long/2, high-.03, .030, BLACKG, 'b', bevel=.004)
    k.box(-long/2, high-.03, 0, long/2, high, .040, STEEL, 'b', bevel=.004)
    k.box(-long/2, .16, 0, long/2, .172, .036, STEEL, 'b')


def stairs(k, rise, sh, wz, gb, up, h):
    """Straight up from the door into the noise: treads of rubber, a steel rail polished by a hundred thousand people in a hurry."""
    W = STAIRW
    tread, riser = ('rubber', rgb(92, 40, 34)), ('oak', rgb(120, 80, 56), SHINY)
    for i in range(RISES-1):
        y, z = rise*(i+1), FOOT-GO*i
        k.box(-W, y-.036, z-GO-.02, W, y, z+.020, tread, 'lr', bevel=.006)
        k.box(-W, y-.020, z+.016, W, y-.004, z+.0225, BRASS, 'lrb')
        k.box(-W, y-rise-.03, z-.018, W, y-.030, z, riser, 'lrdb')
    k.box(-W, up-rise-.03, sh-.018, W, up-.03, sh, riser, 'lrdb')
    line = lambda z: rise*(1+(FOOT-z)/GO)                     # noqa: E731    the noses of the treads
    cream = ('stucco', rgb(222, 212, 182))
    for q in (-1, 1):
        x = q*W
        # in the front office: a solid string, walnut, going up; it ends at the wall
        a = [(FOOT+.12, 0), (gb, 0), (gb, line(gb)+.10), (FOOT+.02, rise+.12), (FOOT+.12, rise+.12)]
        for off, turn in ((.05, 1), (0, -1)):
            p = [(x+q*off, y, z) for z, y in a]
            k.poly(p if (q > 0) == (turn > 0) else p[::-1], WALNUT if turn > 0 else cream)
        p, e = [(x, y, z) for z, y in a[2:]], [(x+q*.05, y, z) for z, y in a[2:]]
        for i in range(2):
            c = [p[i], p[i+1], e[i+1], e[i]]
            k.poly(c if q > 0 else c[::-1], STEEL)
        k.quads([[(x, 0, FOOT+.12), (x+q*.05, 0, FOOT+.12), (x+q*.05, rise+.12, FOOT+.12), (x, rise+.12, FOOT+.12)][::q]], WALNUT)
        # behind the wall: plaster on both sides, up to the newsroom's floor
        c = [(x, 0, gb), (x, 0, sh), (x, up, sh), (x, up, gb)]
        k.poly(c if q < 0 else c[::-1], cream)
        # the rail: steel, on posts as far as the wall, on brackets after it
        hx = x-q*.06
        path = [(hx, .93, FOOT+.22), (hx, .97, FOOT+.10)]+[(hx, line(z)+.86, z) for z in np.linspace(FOOT-.05, sh+.05, 4)]+[(hx, up+.92, sh-.10)]
        k.tube(path, .022, STEEL, 10)
        for i in range(3):
            z = FOOT-.10-i*1.05
            if z > gb+.1:
                k.tube([(hx, line(z)-.02, z), (hx, line(z)+.84, z)], .012, STEEL, 8)
        for i in range(3):
            z = gb-.55-i*.95
            k.tube([(x, line(z)+.80, z), (hx, line(z)+.80, z), (hx, line(z)+.85, z)], .008, STEEL, 6)
        k.lathe([(.05, 0), (.05, .02), (.022, .03), (.022, .91), (.040, .93), (.046, .96), (.036, .99), (0, 1.0)], 18, STEEL, (hx, 0, FOOT+.24), cap=False)
        k.solid(min(x, x+q*.05), gb, max(x, x+q*.05), FOOT+.28, 0, 2.2)
        for i in range(5):                                    # the string stops people beside the stairs, on them the walls do
            za, zc = gb+(sh-gb)*i/5, gb+(sh-gb)*(i+1)/5
            k.solid(min(x, x+q*.12), zc, max(x, x+q*.12), za, line(za)-.4 if i else 0, up-.32, i == 0)
        pinned_side(k, x-q*.004, q, line, gb)
    k.tread((0, 0, FOOT+.02), (0, up, sh+.02), W)
    k.stairs((0, 0, FOOT+.36), (0, 0, FOOT+.06), (0, up, sh-.02), (0, up, sh-.42))
    for i in range(6):                                        # solid under the flight
        za, zc = FOOT+(sh-FOOT)*i/6, FOOT+(sh-FOOT)*(i+1)/6
        if i:
            k.solid(-W, zc, W, za, 0, line(za)-rise-.30)
    # the edge of the opening: a kerb, a rail with wire behind it, and coats on the rail
    y = up
    for q in (-1, 1):
        x = q*(W+.05)
        k.box(min(q*W, q*(W+.10)), h, sh, max(q*W, q*(W+.10)), y+.10, wz+.10, LINE, 'd', bevel=.008)
        k.tube([(x, y+1.0, sh+.02), (x, y+1.0, wz+.05)], .020, STEEL, 10)
        k.tube([(x, y+.55, sh+.02), (x, y+.55, wz+.05)], .010, STEEL, 7)
        n = 5
        for i in range(n):
            z = sh+.02+(wz+.03-sh)*i/(n-1)
            k.tube([(x, y+.10, z), (x, y+1.0, z)], .013, STEEL, 8)
        k.solid(min(x-.05, x+.05), sh, max(x-.05, x+.05), wz+.10, y-.3, y+1.0)
        m = 22
        k.bars([(x, y+.12, sh+(wz-sh)*i/m) for i in range(m)], [(x, y+.98, sh+(wz-sh)*i/m) for i in range(m)], .004, CHAR)
    k.box(-W, h-.01, wz-.004, W, y, wz+.02, cream, 'lru')
    k.box(-W-.10, y-.02, wz, W+.10, y+.10, wz+.10, LINE, 'd', bevel=.008)
    k.tube([(-W-.05, y+1.0, wz+.05), (W+.05, y+1.0, wz+.05)], .020, STEEL, 10)
    k.tube([(-W-.05, y+.55, wz+.05), (W+.05, y+.55, wz+.05)], .010, STEEL, 7)
    k.bars([(-W+2*W*i/14, y+.12, wz+.05) for i in range(15)], [(-W+2*W*i/14, y+.98, wz+.05) for i in range(15)], .004, CHAR)
    k.solid(-W-.10, wz, W+.10, wz+.10, y-.3, y+1.0)
    k.box(-W, h, sh-.03, W, y+.002, sh, LINE, 'bu')
    for i, (x, z, c) in enumerate(((-W-.05, sh+.9, rgb(70, 66, 56)), (W+.05, wz-.7, rgb(44, 50, 62)))):
        k.sheet([[(x+q*(.026+(.012+.034*v)*abs(math.sin(t*5.5+q))), y+1.022-.62*v*(1-.08*math.cos(t*4.3+q)*(v > .5)), z+.24*t*(1+.12*v)) for t in np.linspace(-1, 1, 15)]
                 for q, v in ((-1, 1), (-1, .7), (-1, .35), (-1, .03), (1, .03), (1, .35), (1, .62), (1, .86))], ('cloth', c), two=True)
        e = 1 if x > 0 else -1                                # one sleeve hangs out
        k.tube([(x+e*.050, y+.96, z-.20), (x+e*.078, y+.72, z-.235), (x+e*.066, y+.44, z-.215)], [.036, .046, .040], ('cloth', c), 8)


def pinned_side(k, x, q, line, gb):
    """Framed on the way up: other mornings."""
    with k.at(x, 0, 0, turn=-90*q):
        for i, far in enumerate((.35, 1.05, 2.51) if q < 0 else (.35, 1.05)):          # two on the wall, one wired to the rail
            z = gb-far
            u, y = z*q, line(z)+1.62
            frame(k, f'np_framed{(i+(q > 0)*2) % 4}', u, y, .30, .41, OAKD, border=.022)
            if far > 2:
                k.box(u-.172, y-.227, -.010, u+.172, y+.227, -.001, OAKD, '')


def front_office(k, r, x0, x1, zf, gb, h):
    """Left: small advertisements. Right: everything there has been since 1836."""
    w = k.site.w
    high = 1.08
    zc = -3.66                                                # the counters' faces to the public
    for q in (-1, 1):
        a, b = 1.62, x1-.84                                   # from the stairs outwards, in |x|; the staff goes in at the wall, where the flap is up
        lo, hi = sorted((q*a, q*b))
        with k.at((lo+hi)/2, 0, zc):
            l = hi-lo
            n = int(l/.80)
            k.box(-l/2, .12, -.56, l/2, high-.06, 0, WALNUT, 'ud', bevel=.0)
            for i in range(n):
                u, v = -l/2+l*i/n, -l/2+l*(i+1)/n
                k.box(u+.004, .20, 0, v-.004, high-.20, .014, ('oak', rgb(178, 120, 80) if i % 2 else rgb(152, 100, 66), SHINY), 'b', bevel=.004)
            for y in (.17, high-.17, high-.13):
                k.box(-l/2, y, 0, l/2, y+.014, .022, STEEL, 'b')
            k.box(-l/2, 0, -.52, l/2, .12, -.06, BLACKG, 'ud')
            k.box(-l/2-.02, high-.06, -.60, l/2+.02, high, .06, BLACKG, '', bevel=.018)
            k.solid(-l/2, -.60, l/2, .06, 0, high)
        k.box(min(q*b, q*(b+.045)), high-.04, zc-.56, max(q*b, q*(b+.045)), high+.74, zc+.02, BLACKG, '', bevel=.008)
        k.box(min(q*b, q*(b+.03)), 0, zc-.55, max(q*b, q*(b+.03)), high-.06, zc, WALNUTD, 'd')
        k.solid(min(q*(STAIRW+.02), q*w/2), -WALL-k.site.d, max(q*(STAIRW+.02), q*w/2), gb-.02, 0, k.site.up-.35, True)       # behind the wall: Des and his paper
        e = q*a                                               # its rounded end by the stairs
        with k.at(e, 0, zc-.28):
            t = np.linspace(-math.pi/2, math.pi/2, 13)
            for r0, y0, y1, m in ((.28, .12, high-.06, WALNUT), (.294, .17, .184, STEEL), (.294, high-.17, high-.156, STEEL), (.294, high-.13, high-.116, STEEL), (.22, 0, .12, BLACKG), (.34, high-.06, high, BLACKG)):
                g = [[(-q*r0*math.cos(u), y, r0*math.sin(u)) for u in t] for y in (y0, y1)]
                k.sheet(g, m, flip=q > 0)
            p = [(-q*.34*math.cos(u), high, .34*math.sin(u)) for u in t]
            k.poly(p if q > 0 else p[::-1], BLACKG)
            k.drum(0, 0, .28, 0, high)
        # a flap at the wall
    top = high
    # ---- what lies on the left one: the pad, the pen on its chain, the till that takes forty pence
    k.put('telephone', -2.35, top, zc-.36, 196, tint=rgb(196, 186, 156))
    k.put('np_tray', -4.72, top, zc-.32, 172)
    k.put('np_spike', -3.05, top, zc-.38)
    k.put('np_sheet1', -3.62, top, zc-.16, 6)
    k.put('np_sheet0', -3.92, top, zc-.20, -12)
    k.put('mug', -2.72, top, zc-.42, 40, tint=rgb(196, 60, 50))
    k.put('np_pc3', -4.22, top, zc-.36, 176)
    k.put('ck_bell', -2.02, top, zc-.10)
    for i in range(3):
        k.seat('serve', -2.55-i*1.05, zc-.92, 0, 'ActStand', post='clerk')
    k.use('h_np_hours', -3.6, 1.1, zc+.1, 1.4)
    with k.at(0, 0, gb):                                      # the wall behind it: pigeonholes, the mouth of the pneumatic post, the prices
        nx, ny, a, b, c0, c1 = 9, 4, -5.35, -3.35, 1.42, 2.36
        k.box(a-.03, c0-.03, 0, b+.03, c1+.03, .26, WALNUTD, 'b', bevel=.004)
        k.boxes([(a+(b-a)*i/nx+.008, c0+(c1-c0)*j/ny+.008, .2601, a+(b-a)*(i+1)/nx-.008, c0+(c1-c0)*(j+1)/ny-.008, .2624) for i in range(nx) for j in range(ny)], ('oak', rgb(48, 34, 28)), 'blrud')
        for i in range(nx):
            for j in range(ny):
                if r.random() < .62:
                    u, v = a+(b-a)*(i+.5)/nx, c0+(c1-c0)*j/ny+.012
                    for t in range(r.randrange(1, 4)):
                        k.box(u-.075, v+t*.022, .20, u+.075+r.uniform(-.02, .0), v+t*.022+.014, .268+r.uniform(-.004, .02), r.choice((PAPER, NEWS, ('stucco', rgb(240, 214, 130)), ('stucco', rgb(190, 214, 226)))), 'bd')
        k.picture('np_rates', -2.95, 1.62, -1.75, 2.50, .03)
        k.box(-2.98, 1.59, 0, -1.72, 2.53, .028, STEEL, 'b')
        k.put('np_clockface', 3.30, 2.86, .0)
        k.mark('np_clock0', 3.30, 2.86, .040)
    # ---- the right one: bound years, a volume open on the counter, a chair for whoever finds his grandfather
    with k.at(0, 0, gb):
        a, b = 1.80, x1-.30
        for j in range(5):
            y = .18+j*.46
            k.box(a, y-.03, 0, b, y, .44, WALNUTD, 'b', bevel=.004)
            if j < 4:
                x = a+.05
                while x < b-.08:
                    t = r.uniform(.050, .078)
                    c = r.choice(((74, 34, 30), (74, 34, 30), (40, 50, 44), (50, 44, 60), (96, 70, 40)))
                    hh = r.uniform(.36, .405)
                    k.box(x, y, .06, x+t-.003, y+hh, .40+r.uniform(-.012, .012), ('cloth', rgb(*c)), 'bd')
                    k.box(x+.008, y+hh*.70, .412, x+t-.011, y+hh*.78, .4135, BRASS, 'b')
                    x += t
                    if r.random() < .05:
                        x += r.uniform(.05, .16)
        for x in (a, (a+b)/2, b):
            k.box(x-.018, 0, 0, x+.018, 2.05, .45, WALNUTD, 'bd')
        k.picture('np_back', (a+b)/2-.62, 2.16, (a+b)/2+.62, 2.50, .012)
        k.box((a+b)/2-.65, 2.13, 0, (a+b)/2+.65, 2.53, .010, STEEL, 'b')
        k.solid(a, 0, b, .45, 0, 2.1, True)
    k.put('np_volume', 3.05, top, zc-.26, 90)
    with k.at(4.08, top, zc-.24, tilt=0):
        k.box(-.44, 0, -.30, .44, .030, .30, NEWS, 'd')
        k.box(-.46, 0, -.31, .46, .010, .31, ('cloth', rgb(74, 34, 30)), 'd')
        for e in (-1, 1):
            k.sheet([[(e*x, .030+.030*math.sin(min(1, x/.10)*1.57)*(1-.7*x/.42), z) for z in (-.29, .29)] for x in np.linspace(0, .42, 7)], NEWS, flip=e > 0)
        k.lying('np_framed0', -.41, -.28, -.02, .28, .0625)
        k.lying('np_framed1', .02, -.28, .41, .28, .0625)
    k.put('np_crane', 4.82, top, zc-.44, 196, tint=rgb(40, 64, 56))
    k.lamp(4.70, top+.42, zc-.28, times(BULB, .75), .05, (0, -1, .1), -.2, .6)
    # ---- before the counters: today's paper on its pile, a table with the files, chairs with steel legs
    k.put('np_bundle', -5.05, 0, -1.20, 88)
    k.put('np_bundle', -5.05, .215, -1.17, 93)
    k.put('np_bundle', -5.05, 0, -1.72, 90)
    k.solid(-5.30, -1.95, -4.80, -.95, 0, .5)
    px, pz = -3.55, -1.25                                     # a stand in steps: chrome, black, walnut
    for y, m, half in ((0, BLACKG, .30), (.05, WALNUT, .27), (.74, STEEL, .285), (.76, BLACKG, .29)):
        hh = {0: .05, .05: .69, .74: .02, .76: .03}[y]
        k.box(px-half*1.25, y, pz-half, px+half*1.25, y+hh, pz+half, m, '', bevel=.006)
    k.solid(px-.37, pz-.30, px+.37, pz+.30, 0, .8)
    for i in range(9):
        k.box(px-.195+r.uniform(-.004, .004), .79+i*.011, pz-.15, px+.195+r.uniform(-.004, .004), .79+(i+1)*.011-.001, pz+.15, NEWS, 'd')
    k.mark('paper_top', px, .892, pz+.145, 0)
    k.use('paper', px, .95, pz+.10, 1.25)
    for x, z, t in ((3.0, -1.02, 180), (3.72, -1.02, 184), (4.44, -1.02, 176)):
        k.put('np_wait', x, 0, z, t, tint=rgb(120, 34, 30))
        k.solid(x-.27, z-.28, x+.27, z+.28, 0, .45)
        k.seat('bench', x, z+.02, 180, 'ActSitRead', .02, way=(x, z-.52))
    k.put('coat', x1-.02, 1.72, -2.6, -90, tint=rgb(84, 76, 58))
    k.put('umbrella', x1-.16, 0, -2.95, 0, 7, tint=rgb(24, 26, 34))
    with k.at(x0, 0, -2.4, turn=90):
        frame(k, 'np_map', 0, 2.10, 1.40, 1.0, WALNUTD, border=.04)
        k.tube([(-.30, 2.66, .02), (-.30, 2.80, .16), (.30, 2.80, .16), (.30, 2.66, .02)], .008, STEEL, 6)
        k.tube([(-.34, 2.80, .16), (.34, 2.80, .16)], .022, STEEL, 10)
        k.lamp(0, 2.74, .19, times(BULB, .45), .2, (0, -.95, -.3), .0, .6)
    with k.at(x1, 0, -2.4, turn=-90):
        for i in range(4):
            frame(k, f'np_framed{i}', -.93+i*.62, 2.10, .42, .58, WALNUTD, border=.03)
        radiator(k, -.70, .70, .14, .86, (G, rgb(214, 204, 172)))
    for x, z, t in ((-2.1, -3.45, 180), (2.5, -3.45, 180), (3.6, -3.45, 180)):
        k.seat('queue', x, z, t, 'ActWait')
    for x, z in ((-3.55, -2.30), (0, -1.55), (3.55, -2.30)):
        k.put('np_deco', x, h, z)
        k.lamp(x, h-.72, z, times(BULB, 5.2), .22)
    k.lamp(-3.6, 2.55, gb+.9, times(BULB, .9), .2)
    k.lamp(3.6, 2.55, gb+.9, times(BULB, .9), .2)
    k.lamp(0, 3.30, gb-1.25, times(BULB, 1.5), .1)            # on the stairs


def newsroom(k, r, x0, x1, zf, zb, sh, wz, H, sash):
    """In the frame of its floor: windows to the street, the editor in his glass box, reporters left and right of the stairs,
    tomorrow on the back wall, the morgue in one corner and the darkroom in the other."""
    # ------------------------------------------------------------------------------------------ overhead
    beam = (G, rgb(214, 206, 176))
    for z in (-4.35, -9.10):                                  # steel under plaster, and what stands under it
        k.box(x0, H-.26, z-.14, x1, H+.02, z+.14, beam, 'ulr', bevel=.012)
        for x in (-1.34, 1.34):
            k.box(x-.075, 0, z-.075, x+.075, H-.24, z+.075, beam, 'ud', bevel=.014)
            k.box(x-.085, 0, z-.085, x+.085, 1.24, z+.085, LOW, 'd', bevel=.014)
            k.solid(x-.085, z-.085, x+.085, z+.085, 0, H)
    bx0, bz = 2.42, -3.96                                     # the editor's corner
    tubes = [[(bx0+.42, 2.5, bz+.085), (bx0+.42, H-.42, bz+.085), (bx0+.42, H-.36, bz-.10), (bx0+.42, H-.36, -9.6), (bx0+.42, H-.36, zb+.20), (bx0+.42, H-.42, zb+.085), (bx0+.42, .0, zb+.085)],
             [(x0+.10, H-.44, zf-.05), (x0+.10, H-.44, zb+2.9)], [(x0+.22, H-.40, zf-.05), (x0+.22, H-.40, zb+2.9)]]
    k.tube(tubes[0], .040, BRASS, 12, cap=False)
    for z in (-4.9, -6.4, -7.9, -9.4, -10.9):
        k.box(bx0+.36, H-.41, z-.012, bx0+.48, H, z+.012, IRON, 'u')
    for t in tubes[1:]:
        k.tube(t, .020, (G, rgb(196, 188, 158)), 7, cap=False)
    lit = ((-3.4, -1.95), (.75, -2.55), (-3.85, -5.35), (-3.85, -7.35), (4.05, -5.35), (4.05, -7.45), (-1.45, -10.35), (1.35, -10.35))
    for i, (x, z) in enumerate(lit):
        dead = i == 3
        k.put('np_batten_dead' if dead else 'np_batten', x, H, z, 0 if i not in (6, 7) else 0)
        for e in ((-.40, .40) if not dead else (0,)):
            k.lamp(x+e, H-.47, z, times(TUBE, 1.55), .22)

    # ------------------------------------------------------------------------------------------ the editor
    partition = (G, rgb(206, 198, 166))
    with k.at(bx0, 0, (zf+bz)/2, turn=-90):                   # the side to the newsroom's windows end
        l = zf-bz
        k.box(-l/2, 0, -.03, l/2, 1.02, .03, partition, 'd', bevel=.004)
        k.boxes([(-l/2+l*i/4+.05, .16, .03, -l/2+l*(i+1)/4-.05, .92, .042) for i in range(4)], partition, 'b')
        k.boxes([(-l/2+l*i/4+.05, .16, -.042, -l/2+l*(i+1)/4-.05, .92, -.03) for i in range(4)], partition, 'f')
        panes(k, -l/2, l/2, 1.04, 2.34, 4, partition, 'np_pane', .9, 1.3)
        k.solid(-l/2, -.04, l/2, .04, 0, 2.4)
    ax, bx = bx0+.95, bx0+1.83                                # his door, in the side to the newsroom
    with k.at(0, 0, bz):
        for a, b, n in ((bx0, ax, 0), (bx, x1, 2)):
            k.box(a, 0, -.03, b, 1.02 if n else 2.36, .03, partition, 'd', bevel=.004)
            if n:
                panes(k, a, b, 1.04, 2.34, n, partition, 'np_pane', .9, 1.3)
            k.solid(a, -.04, b, .04, 0, 2.4)
        k.box(bx0-.05, 0, -.05, bx0+.05, 2.42, .05, partition, 'd', bevel=.006)
        with k.at((bx0+ax)/2, 0, -.031, turn=180):            # his one wall of wood, from outside: what one would not say to his face
            pinned(k, 'np_bill0', .22, 1.72, .30, .42, .003, 2)
            pinned(k, 'np_copy1', -.16, 1.80, .19, .265, .003, -3)
            for i, (u, v) in enumerate(((-.30, 1.46), (-.09, 1.44), (.12, 1.36), (-.24, 2.08))):
                pinned(k, f'np_note{(i*2+1) % 6}', u, v, .15, .15, .004, (5, -4, 3, -6)[i])
            k.put('umbrella', .36, 0, .06, 0, 6, tint=rgb(24, 26, 34))
        k.box(ax-.04, 0, -.04, ax+.02, 2.38, .04, partition, 'd')
        k.box(bx-.02, 0, -.04, bx+.04, 2.38, .04, partition, 'd')
        k.box(ax, 2.08, -.03, bx, 2.36, .03, partition, '')
        for t in (0, 180):
            with k.at((ax+bx)/2, 2.13, 0, turn=t):
                k.picture('np_editor', -.33, 0, .33, .17, .032)
    with k.at(bx-.03, 0, bz+.03, turn=-72):                   # it stands open; he says that it is always open
        k.box(0, .01, -.02, .82, .98, .02, partition, '', bevel=.003)
        k.boxes([(0, .98, -.02, .07, 2.04, .02), (.75, .98, -.02, .82, 2.04, .02), (.07, 1.97, -.02, .75, 2.04, .02)], partition)
        k.put('np_pane', .41, 1.475, 0, scale=(.70/.9, .99/1.3, 1))
    k.solid(bx-.06, bz, bx+.24, bz+.80, 0, 2.)
    k.boxes([(bx0-.03, 2.34, bz-.03, bx0+.03, 2.40, zf)], partition)
    k.box(bx0, 2.34, bz-.03, x1, 2.40, bz+.03, partition, '')
    ex, ez = 4.28, -1.92
    with k.at(ex, 0, ez):                                     # his desk came with the building and cannot leave without it
        k.box(-.92, .74, -.46, .92, .79, .46, WALNUTD, '', bevel=.012)
        k.box(-.88, .791, -.42, .88, .794, .42, ('cloth', rgb(40, 66, 50)), 'd')
        for q in (-1, 1):
            a, b = sorted((q*.88, q*.44))
            k.box(a, .06, -.42, b, .74, .42, WALNUT, 'ud', bevel=.008)
            for j in range(3):
                k.box(a+.03, .10+j*.21, .42, b-.03, .28+j*.21, .434, WALNUT, 'b', bevel=.005)
                k.box((a+b)/2-.05, .18+j*.21, .434, (a+b)/2+.05, .195+j*.21, .45, BRASS, 'b')
        k.box(-.44, .20, -.42, .44, .74, -.40, WALNUT, 'u')
        k.box(-.90, 0, -.44, .90, .06, .44, BLACKG, 'u')
        k.solid(-.92, -.46, .92, .46, 0, .8)
        k.put('banker', -.62, .794, .10, 190)
        k.put('telephone', .68, .794, .12, 20, tint=rgb(28, 28, 30))
        k.put('telephone', .66, .794, -.20, 12, tint=rgb(150, 26, 24))
        k.put('np_heap1', .22, .794, -.18, 8)
        k.put('np_heap2', -.20, .794, .18, 186)
        k.put('np_spike', -.34, .794, -.26)
        k.put('mug', .42, .794, .20, 200, tint=rgb(226, 220, 200))
        k.put('np_sheet0', .02, .794, .26, 176)
        k.put('ashtray', -.60, .794, -.24, tint=rgb(196, 190, 176))
        k.mark('press_desk', 0, .796, -.02, 180)
    k.lamp(ex-.60, .794+.30, ez+.06, times(BULB, .95), .05, (0, -1, 0), -.25, .6)
    k.lamp(ex-.60, .794+.40, ez+.06, (.05, .16, .07), .09)
    k.put('np_chair', ex, 0, ez+.92, 176, tint=rgb(92, 46, 34))
    k.seat('work', ex, ez+.90, 180, 'ActSit', .02, 40, (ex+1.0, ez+.86), post='editor')
    k.put('chair_wheel', ex-.55, 0, ez-.98, 10, tint=rgb(120, 82, 54))
    k.drum(ex-.55, ez-.98, .18, 0, .5)
    k.use('np_editor', ex+.15, .95, ez-.78, 1.2)
    with k.at(x1, 0, -2.2, turn=-90):                         # behind him: what the paper has won, a map, a cupboard with nothing in it
        k.box(-1.35, 0, 0, .55, .82, .36, WALNUT, 'b', bevel=.008)
        k.boxes([(-1.30+i*.62, .08, .36, -.74+i*.62, .76, .372) for i in range(3)], WALNUTD, 'b')
        k.solid(-1.35, 0, .55, .36, 0, .85)
        k.put('ra_trophy', -1.15, .82, .18, 10)
        k.put('np_files1', -.44, .82, .30, scale=.86)
        k.put('np_heap3', .34, .82, .20, 88, scale=.85)
        frame(k, 'np_framed2', -.95, 1.72, .34, .47, OAKD)
        frame(k, 'np_framed3', -.48, 1.72, .34, .47, OAKD)
        frame(k, 'np_toll', .02, 1.72, .33, .44, OAKD)
    k.put('ck_hatstand', x1-.38, 0, zf-.42, 30)
    k.drum(x1-.38, zf-.42, .16, 0, 1.7)
    with k.at(bx0+.42, 0, bz+.03):                            # the pneumatic post, by his door
        k.put('np_station', 0, 1.72, .0)
    k.mark('np_tube', bx0+.42, 1.76, bz+.14, 0)

    # ------------------------------------------------------------------------------------------ the subs' table, under the left window
    tx, tz = -3.45, -1.95
    with k.at(tx, 0, tz):
        k.box(-1.75, .74, -.60, 1.75, .785, .60, OAK, '', bevel=.008)
        k.box(-1.72, .7852, -.57, 1.72, .788, .57, ('lino', rgb(60, 74, 62)), 'd')
        for x in (-1.6, 0, 1.6):
            for z in (-.48, .48):
                k.box(x-.035, 0, z-.035, x+.035, .74, z+.035, OAK, 'ud')
        k.box(-1.6, .16, -.02, 1.6, .20, .02, OAK)
        k.box(-1.62, .62, -.55, 1.62, .74, -.53, OAK, 'u')
        k.box(-1.62, .62, .53, 1.62, .74, .55, OAK, 'u')
        k.solid(-1.75, -.60, 1.75, .60, 0, .8)
        y = .788
        with k.at(-.62, y, 0, turn=2):                        # a page on its board, half pasted: the hole is where the duck goes
            k.box(-.24, 0, -.31, .24, .012, .31, ('oak', rgb(206, 186, 140)), 'd')
            k.box(-.215, .012, -.29, .215, .0145, .29, PAPER, 'd')
            k.lying('np_galley', -.205, -.18, -.120, .24, .0168)
            k.lying('np_galley', -.112, -.02, -.027, .28, .0168)
            k.lying('np_front', -.205, -.285, .205, -.20, .0168)
            k.lying('np_photo3', .0, -.18, .20, .06, .0168)
        with k.at(.62, y, .05, turn=184):
            k.box(-.24, 0, -.31, .24, .012, .31, ('oak', rgb(206, 186, 140)), 'd')
            k.box(-.215, .012, -.29, .215, .0145, .29, PAPER, 'd')
            k.lying('np_galley', -.205, -.26, -.120, .16, .0168)
            k.lying('np_photo1', -.10, -.20, .06, .02, .0168)
        k.put('np_strip', -.02, y, -.22, 74)
        k.put('np_strip', .10, y+.001, .26, -82)
        k.put('np_heap0', -1.42, y, .22, 20)
        k.put('np_heap3', 1.40, y, -.20, -12)
        k.put('np_spike', 1.05, y, .36)
        k.put('np_spike', -1.05, y, -.36)
        k.put('telephone', -1.48, y, -.26, 8, tint=rgb(196, 186, 156))
        k.put('mug', 1.10, y, -.36, 70, tint=rgb(60, 80, 130))
        k.put('mug', -1.12, y, .40, 140, tint=rgb(200, 180, 60))
        for x, z, t in ((-.12, -.42, 90), (.22, .44, 84)):    # a steel rule, a pot of paste
            with k.at(x, y, z, turn=t-90):
                k.box(-.20, 0, -.014, .20, .003, .014, STEEL, 'd')
        k.lathe([(.034, 0), (.036, .06), (.030, .066), (.030, .072), (0, .074)], 14, (G, rgb(226, 220, 196), SHINY), (.24, y, -.40), cap=False)
        for x, t in ((-1.28, 40), (1.30, 216)):
            k.put('np_crane', x, y, .02, t, tint=rgb(180, 40, 34) if t < 90 else rgb(60, 66, 70))
        k.lamp(-1.12, y+.40, .16, times(BULB, .7), .05, (.2, -1, .2), -.2, .6)
        k.lamp(1.14, y+.40, -.14, times(BULB, .7), .05, (-.2, -1, -.2), -.2, .6)
    for i, (x, z, t) in enumerate(((-4.35, -.98, 180), (-3.05, -1.0, 186), (-4.15, -2.92, 4), (-2.75, -2.92, -8))):
        k.put('np_chair', x, 0, z, t, tint=(rgb(70, 84, 72), rgb(110, 48, 38), rgb(60, 66, 84), rgb(70, 84, 72))[i])
        k.seat('work' if i < 2 else 'stand', x, z, t, 'ActSitRead' if i % 2 else 'ActSit', .03, 41, (x+(.0), z+(.42 if z > -2 else -.42)) if i >= 2 else (x+.62, z), post='reporter' if i < 2 else '')
        k.drum(x, z, .20, 0, .5) if i == 3 else None

    # ------------------------------------------------------------------------------------------ the news desk, in the middle window
    desk(k, .72, -1.42, 0, 1, rgb(116, 122, 116), ('np_pc0', .10, -.05, 180+0), r, phone=(-.48, -.06, 170), heap=(.48, .02, 2))
    k.seat('work', .72, -.66, 180, 'ActSit', .03, 42, (1.5, -.72), post='reporter')

    # ------------------------------------------------------------------------------------------ four desks left of the stairs
    reporters(k, r)
    # ------------------------------------------------------------------------------------------ right of them: sport, the wire, the old typewriter
    desk(k, 4.72, -5.72, 0, 1, rgb(104, 96, 80), ('np_golf', -.06, .02, 0), r, phone=(.50, -.08, -14), heap=(-.50, -.04, 0), paint=rgb(120, 146, 150))
    desk(k, 3.28, -5.72, 0, 1, rgb(116, 122, 116), ('np_pc2', .0, -.10, 0), r, phone=(-.50, -.02, 12), heap=(.48, .04, 1))
    desk(k, 4.72, -6.49, 180, -1, rgb(116, 122, 116), None, r, phone=(.50, -.04, 188), heap=(-.46, .0, 3))
    desk(k, 3.28, -6.49, 180, -1, rgb(96, 104, 112), ('np_pc3', .0, -.10, 180), r, phone=None, heap=(-.50, .06, 2))
    k.put('np_camera', 4.90, .741, -6.58, 150)
    for i, (x, z, t, c, a) in enumerate(((4.72, -4.98, 180, rgb(70, 84, 72), 'ActSitRead'), (3.28, -4.96, 176, rgb(110, 48, 38), 'ActSit'), (3.28, -7.26, 0, rgb(60, 66, 84), 'ActSit'), (4.80, -7.30, -20, rgb(70, 84, 72), ''))):
        k.put('np_chair', x, 0, z, t, tint=c)
        if a:
            k.seat('work', x, z, t, a, .03, 43, (x, z+(.45 if z > -6 else -.45)), post='reporter')
        else:
            k.drum(x, z, .20, 0, .5)
    k.put('np_ticker', 1.92, 0, -7.35, 90)
    k.solid(1.62, -7.70, 2.22, -7.0, 0, 1.)
    k.mark('press_ticker', 1.92, .80, -7.35, 90)
    k.use('np_ticker', 2.20, 1.05, -7.35, 1.1)
    k.put('np_bin', x1-.20, 0, -7.45)
    k.put('np_bin', x0+.56, 0, -7.95)
    # the shrine: a small table under a lamp of its own
    ox, oz = x1-.34, -8.35
    with k.at(ox, 0, oz, turn=-90):
        k.box(-.36, .68, -.26, .36, .715, .26, OAKD, '', bevel=.006)
        k.boxes([(sx*.31-.025, 0, sz*.21-.025, sx*.31+.025, .68, sz*.21+.025) for sx in (-1, 1) for sz in (-1, 1)], OAKD, 'ud')
        k.put('np_old', 0, .715, .0, 0)
        k.solid(-.36, -.26, .36, .26, 0, .95)
        k.mark('np_oldpage', 0, .94, -.13, 0)
        pinned(k, 'np_note5', -.27, 1.34, .16, .16, -.325, 3)
        frame(k, 'np_framed1', .14, 1.62, .30, .41, OAKD, z=-.336)
    k.use('np_old', ox-.30, 1.0, oz, .9)
    k.lamp(ox-.10, 1.75, oz, times(BULB, .5), .05, (0, -1, 0), .1, .7)

    # ------------------------------------------------------------------------------------------ the walls
    with k.at(x0, 0, 0, turn=90):                             # left: pigeon-holes of paper, the rules, the tea
        z = lambda v: -v                                      # noqa: E731    along the wall
        pinned(k, 'np_style', z(-3.55), 1.86, .50, .66)
        pinned(k, 'np_rota', z(-4.75), 1.80, .52, .36, roll=1.5)
        for i in range(6):
            pinned(k, f'np_note{i}', z(-6.05-.24*(i % 3)+r.uniform(-.02, .02)), 1.98-.26*(i//3)+r.uniform(-.02, .02), .17, .17, .0065, r.uniform(-7, 7))
        k.box(z(-5.95)-.12, 1.52, 0, z(-6.65)+.12, 2.16, .004, ('cloth', rgb(150, 110, 70)), 'b')
        k.box(z(-7.10), 0, 0, z(-8.50), .92, .34, STEELB, 'b', bevel=.006)
        k.put('np_files0', z(-7.80), .92, .28, scale=.92)
        k.put('np_heap1', z(-8.30), .92, .19, 88, scale=.8)
        k.solid(z(-7.10), 0, z(-8.50), .34, 0, 1.)
        radiator(k, z(-4.45)-.45, z(-4.45)+.45, .14, .80, (G, rgb(196, 188, 158)))
    with k.at(x1, 0, 0, turn=-90):
        z = lambda v: v                                       # noqa: E731
        radiator(k, z(-6.1)-.55, z(-6.1)+.55, .14, .80, (G, rgb(196, 188, 158)))
        frame(k, 'np_map', z(-6.1), 1.85, 1.05, .75, OAKD, border=.03)
        pinned(k, 'np_note1', z(-7.25), 1.72, .17, .17, roll=5)
        pinned(k, 'np_bill2', z(-7.25), 2.14, .32, .45, roll=-1)
    with k.at(0, 0, zb):                                      # the back wall: tomorrow
        k.box(-2.62, .92, 0, 2.62, 2.36, .018, ('cloth', rgb(158, 118, 76)), 'b')
        for y in (.90, 2.36):
            k.box(-2.66, y-.03, 0, 2.66, y+.015, .032, OAKD, 'b', bevel=.004)
        for x in (-2.64, -.30, 2.64):
            k.box(x-.022, .88, 0, x+.022, 2.37, .032, OAKD, 'b')
        k.box(-2.40, 1.12, .018, -.60, 2.14, .030, (G, rgb(40, 52, 46)), 'b')
        k.mark('press_board', -1.50, 1.63, .033, 0)
        k.box(-2.40, 1.08, .018, -.60, 1.12, .075, OAKD, 'b')
        for i in range(4):
            k.box(-1.9+i*.13, 1.12, .040, -1.83+i*.13, 1.128, .052, ('stucco', rgb(244, 244, 238)), 'b')
        for i in range(3):
            x = .24+i*.80
            k.mark(f'np_page{i}', x, 1.625, .024, 0)
            k.box(x-.36, 1.10, .018, x+.36, 2.15, .0215, PAPER, 'b')
        k.use('np_pages', 1.04, 1.5, .45, 1.45)
        k.use('np_board', -1.50, 1.5, .45, 1.15)
        k.box(-2.5, 2.56, .16, 2.5, 2.62, .26, IRON, '', bevel=.01)
        for x in (-2.2, 0, 2.2):
            k.box(x-.012, 2.58, 0, x+.012, 2.60, .18, IRON)
        k.quads([[(-2.46, 2.558, .18), (2.46, 2.558, .18), (2.46, 2.558, .245), (-2.46, 2.558, .245)]], ('stucco', rgb(255, 236, 200), LIT), ao=.35)
        for x in (-1.5, 1.05):
            k.lamp(x, 2.52, .24, times(BULB, 1.15), .5, (0, -.93, -.36), .0, .6)
        for i, n in enumerate(('KINGSMERE', 'LONDON', 'HARBOUR')):
            x = -1.0+i*1.0
            k.put('np_clockface', x, 2.90, 0)
            k.mark(f'np_clock{i+1}', x, 2.90, .040)
            k.box(x-.20, 2.665, 0, x+.20, 2.71, .012, BLACKG, 'b')
            k.letters(n, x, 2.674, .012, .026, BRASS, w=.0045, deep=.0, lift=.001, backs=False)
    k.mark('press_pile', 1.90, .74, zb+.42, 0)
    with k.at(1.90, 0, zb+.40):                               # under tomorrow: a table with yesterday
        k.box(-.62, .70, -.30, .62, .74, .30, OAK, '', bevel=.006)
        k.boxes([(sx*.56-.028, 0, sz*.24-.028, sx*.56+.028, .70, sz*.24+.028) for sx in (-1, 1) for sz in (-1, 1)], OAK, 'ud')
        k.put('np_bundle', -.34, .74, 0, 3)
        k.put('np_heap0', .22, .74, .02, -8)
        k.put('np_bundle', .0, 0, .0, 90)
        k.solid(-.62, -.30, .62, .30, 0, .95)

    clutter(k, r, x0, x1, zf, zb, H)
    morgue(k, r, x1, zb)
    darkroom(k, r, x0, zb)


def clutter(k, r, x0, x1, zf, zb, H):
    """What ninety years of being in a hurry leave behind."""
    for n, x, z in (('subs', -3.45, -2.55), ('news', -3.85, -6.1), ('sport', 4.0, -6.1)):
        k.put('np_sign', x, H, z)
        k.put(f'np_sign_{n}', x, H, z)
    with k.at(x0, 0, 0, turn=90):                             # left wall; x of this frame is -z
        k.put('np_proofs', 1.80, 2.32, 0)
        pinned(k, 'np_planner', 7.72, 2.02, 1.10, .655, .004, -.6)
        for i, (u, v) in enumerate(((5.28, 2.62), (5.72, 2.64), (6.16, 2.60))):
            frame(k, f'np_framed{(i+1) % 4}', u, v, .27, .37, OAKD, border=.02, z=.002)
        k.use('np_proofs', 1.80, 1.6, .55, 1.0)
        for i, c in enumerate((rgb(70, 66, 56), rgb(44, 50, 62), rgb(96, 74, 52))):
            k.put('coat', 8.72+i*.17, 1.74, .02, 0, tint=c)
        k.box(8.60, 1.72, 0, 9.18, 1.78, .02, OAKD, 'b', bevel=.004)
    with k.at(x1, 0, 0, turn=-90):                            # right wall; x of this frame is z
        pinned(k, 'np_league', -5.05, 1.82, .52, .70, .004, -.8)
        k.put('np_proofs', -7.62, 2.40, 0, scale=.78)
    for x, z, t, n in ((1.62, -8.9, 0, 3), (-1.70, -8.95, 90, 2), (-1.72, -9.42, 86, 4)):               # bundles, wherever there was floor
        for i in range(n):
            k.put('np_bundle', x+r.uniform(-.02, .02), i*.2155, z+r.uniform(-.02, .02), t+r.uniform(-7, 7))
        k.solid(x-.2, z-.2, x+.2, z+.2, 0, .22*n)
    # along the rail: low shelves on one side, a trolley and somebody's coat on the other
    with k.at(-STAIRW-.14, 0, -6.55, turn=-90):
        k.box(-1.05, 0, 0, 1.05, .05, .27, STEELB, 'bd')
        for y in (.05, .40, .76):
            k.box(-1.05, y, 0, 1.05, y+.02, .28, STEELB, '')
        k.box(-1.05, .05, -.012, 1.05, .76, 0, STEELB, '')
        for x in (-1.04, -.35, .35, 1.04):
            k.box(x-.012, .05, 0, x+.012, .76, .28, STEELB, 'ud')
        for i, (x, y, n) in enumerate(((-.70, .072, 0), (.0, .072, 2), (.70, .072, 1), (-.70, .422, 1), (.70, .422, 0))):
            k.put(f'np_files{n}', x, y, .27, 0, scale=(.68, .80, .95))
        k.put('np_heap3', .0, .42, .14, 90)
        k.put('np_heap1', -.78, .78, .14, 84)
        k.put('np_heap2', .30, .78, .14, 96)
        k.put('np_tray', .82, .78, .14, 90, scale=.8)
        k.put('telephone', -.30, .78, .14, 8, tint=rgb(196, 186, 156))
        k.put('np_clips', .05, .78, .20, 30)
        k.put('mug', -.08, .78, .10, 60, tint=rgb(120, 40, 36))
        k.solid(-1.05, 0, 1.05, .28, 0, .8)
    k.put('np_trolley', -1.85, 0, zb+.40, 2)
    k.solid(-2.42, zb, -1.28, zb+.72, 0, 1.)
    k.put('ck_hatstand', 1.32, 0, -5.35, 10)
    k.drum(1.32, -5.35, .20, 0, 1.7)
    k.put('coat', 1.46, 1.66, -5.35, 90, tint=rgb(110, 96, 70), scale=.95)
    k.put('np_cooler', -1.62, 0, zf-.24, 176)
    k.solid(-1.80, zf-.42, -1.44, zf, 0, 1.4)
    k.put('np_plant', 1.55, .862, zf+.06, 30)
    k.put('np_plant', x0+.54, .0, -3.55, 80, scale=1.4)
    k.drum(x0+.50, -3.55, .16, 0, .5)
    for x, z, t in ((2.40, -7.95, -20), (x0+.42, -4.30, 86)):
        k.put('carton_b', x, 0, z, t)
        k.drum(x, z, .22, 0, .3)
    k.put('np_heap3', 2.40, .26, -7.95, 14)
    steel = ('metal', rgb(150, 150, 142))                     # a duct over the floor, and tape where it was not long enough
    k.box(-1.52, .001, -8.0, -1.44, .022, -4.6, steel, 'd', bevel=.006)
    k.box(-3.1, .001, -4.60, -1.44, .022, -4.52, steel, 'd', bevel=.006)
    for i in range(16):
        k.box(2.62+i*.02, .0012, -4.62+.04*i, 2.66+i*.02, .0022, -4.58+.04*i, (G, rgb(240, 200, 40) if i % 2 else rgb(30, 30, 30)), 'd')
    for i, (x, z, t, n) in enumerate(((x0+.36, -5.05, 90, 1), (-1.85, -7.3, 4, 0), (2.55, -5.95, 80, 3), (x1-.42, -4.35, 100, 2), (-2.30, -.62, 95, 1))):                     # and heaps on the floor, each somebody's system
        k.put(f'np_heap{n}', x, .0, z, t, scale=1.1)
        k.put(f'np_heap{(n+1) % 4}', x+.02, .075, z+.02, t+20)
    for i, (x, z) in enumerate(((.10, -9.8), (-4.9, -4.1), (3.9, -4.55), (5.0, -8.95), (-.6, -1.1))):    # what fell
        k.put(f'np_sheet{i % 2}', x, .001, z, 40*i+17)
    k.box(-.93, .861, zf-.02, -.55, .885, zf+.13, NEWS, 'd')
    for i in range(3):
        k.put('mug', .10+i*.11, .862, zf+.04, i*50, tint=(rgb(226, 220, 200), rgb(120, 40, 36), rgb(60, 80, 130))[i])


STEELB = (G, rgb(104, 114, 106))


def desk(k, x, z, turn, side, tint, machine, r, phone=None, heap=None, paint=None):
    """One desk with what is on it. machine: (model, x, z, turn). All in the desk's own frame: who sits there is at +z."""
    with k.at(x, 0, z, turn=turn):
        y = .741
        k.put('np_desk', 0, 0, 0, tint=tint)
        k.solid(-.70, -.38, .70, .38, 0, .75)
        if machine:
            m, mx, mz, mt = machine
            k.put(m, mx, y, mz, 0, tint=paint)
        if phone:
            k.put('telephone', phone[0], y, phone[1], phone[2]-turn, tint=r.choice((rgb(196, 186, 156), rgb(196, 186, 156), rgb(60, 62, 66), rgb(150, 60, 40))))
        if heap:
            k.put(f'np_heap{heap[2]}', heap[0], y, heap[1], r.uniform(-14, 14))
        k.put('mug', -.30*side+.06, y, -.24, r.random()*360, tint=r.choice((rgb(226, 220, 200), rgb(120, 40, 36), rgb(60, 80, 130), rgb(196, 150, 60))))


def reporters(k, r):
    """NEWS: two and two, faces to each other over a wall of paper."""
    cx = -3.85
    rows = (('np_pc1', .02, -.10, rgb(196, 186, 156)), ('np_golf', .0, .02, rgb(90, 96, 104)), ('np_pc0', -.04, -.10, 0), None)
    k.put('np_heap3', cx, .741, -6.10, 40)
    for i, (x, z, t) in enumerate(((cx-.72, -5.72, 0), (cx+.72, -5.72, 0), (cx-.72, -6.49, 180), (cx+.72, -6.49, 180))):
        m = rows[i]
        desk(k, x, z, t, 1 if i % 2 else -1, (rgb(116, 122, 116), rgb(104, 96, 80), rgb(116, 122, 116), rgb(110, 118, 112))[i], m and (*m[:3], t), r, phone=((-.50, .50)[i % 2], -.06, t+(14, -14)[i % 2]) if i != 1 else (.52, -.10, -20),
             heap=((.50, -.50)[i % 2], (.02, -.02)[i % 2], (1, 2, 0, 3)[i]), paint=m[3] if m and m[0] == 'np_golf' else None)
    for i, (x, z, t, a) in enumerate(((cx-.72, -4.97, 180, 'ActSit'), (cx+.72, -4.97, 184, 'ActSitTalk'), (cx-.72, -7.24, 0, 'ActSitRead'), (cx+.74, -7.28, -6, 'ActSit'))):
        k.put('np_chair', x, 0, z, t, tint=(rgb(70, 84, 72), rgb(60, 66, 84), rgb(110, 48, 38), rgb(70, 84, 72))[i])
        k.seat('work', x, z, t, a, .03, 44, (x, z+(.45 if z > -6 else -.45)), post='reporter')
    k.mark('np_phone0', cx-.72-.50, .741, -5.78, 14)
    k.use('np_phone0', cx-.72-.50, .95, -5.50, .95)
    k.mark('np_phone1', 4.72+.50, .741, -5.80, -14)
    k.use('np_phone1', 4.72+.40, .95, -5.50, .95)


def morgue(k, r, x1, zb):
    """What everybody has ever done, cut out and dated. In the right corner behind a row of cabinets."""
    a = 2.96
    for i in range(3):                                        # a wall of cabinets towards the room, a gap to go in
        x = x1-.24-i*.47
        k.put('np_cabinet', x, 0, -9.42, 0, tint=rgb(84, 104, 86) if i != 1 else rgb(110, 112, 104))
        k.solid(x-.235, -9.74, x+.235, -9.10, 0, 1.35)
        k.put(('np_heap1', 'np_bundle', 'np_heap3')[i], x, 1.32, -9.42, (90 if i == 1 else 0)+r.uniform(-8, 8), scale=.85 if i == 1 else 1.)
    with k.at(x1-.73, 1.36, -9.10):
        k.box(-.42, 0, -.004, .42, .19, 0, BLACKG, '')
        k.picture('np_morgue', -.40, .012, .40, .178, .0026)
    with k.at(0, 0, zb):                                      # shelves to the ceiling along the back
        n, wide = 6, (x1-a)/3                                 # three yards of files, or what the house has room for
        for j in range(n):
            y = .12+j*.405
            k.box(a, y-.024, 0, x1, y, .33, STEELB, 'b')
            if j < n-1:
                for i in range(3):
                    if (i, j) != (1, 1):
                        k.put(f'np_files{(i+j) % 3}', a+(i+.5)*wide, y+.002, .31, 0 if (i+j) % 2 else .5, scale=((wide-.03)/.945, 1., 1.))
        for x in (a+.01, a+wide, a+2*wide, x1-.01):
            k.box(x-.012, 0, 0, x+.012, 2.18, .335, STEELB, 'bd')
        k.solid(a, 0, x1, .34, 0, 2.2, True)
    # the table: a drawer has been carried to it, the lamp is on, a file lies open
    tx, tz = x1-1.18, -10.72
    with k.at(tx, 0, tz):
        k.box(-.72, .70, -.40, .72, .74, .40, OAK, '', bevel=.006)
        k.boxes([(sx*.66-.028, 0, sz*.34-.028, sx*.66+.028, .70, sz*.34+.028) for sx in (-1, 1) for sz in (-1, 1)], OAK, 'ud')
        k.solid(-.72, -.40, .72, .40, 0, .8)
        k.put('np_drawer', .34, .745, -.30, 0, tint=rgb(84, 104, 86))
        with k.at(-.19, .741, .04, turn=-5):                  # a folder as fat as a loaf
            k.box(-.17, 0, -.24, .17, .010, .24, ('stucco', rgb(196, 150, 92)), 'd')
            for i in range(9):
                k.box(-.145+r.uniform(-.012, .012), .010+i*.0022, -.20+r.uniform(-.012, .012), .14+r.uniform(-.014, .014), .012+i*.0022, .20+r.uniform(-.014, .014), NEWS if i % 3 else PAPER, 'd')
            k.lying('np_framed2', -.12, -.18, .02, .02, .0322, turn=0)
            k.lying('np_photo0', .03, -.14, .12, -.02, .0322)
            k.quads([[(-.17, .010, -.24), (-.17, .010, .24), (-.49, .016, .24), (-.49, .016, -.24)][::-1]], ('stucco', rgb(196, 150, 92)), two=True)
        k.put('np_crane', -.62, .741, -.28, 58, tint=rgb(40, 64, 56))
        k.lamp(-.44, 1.14, -.14, times(BULB, .62), .05, (.25, -1, .15), -.25, .6)
    k.use('np_morgue', tx-.28, .95, tz+.30, 1.1)
    k.put('chair_wheel', tx+.05, 0, tz+.80, 186, tint=rgb(120, 82, 54))
    k.drum(tx+.05, tz+.80, .18, 0, .5)
    k.lamp(x1-1.2, 2.5, -10.9, times(TUBE, 1.1), .25)
    k.put('np_batten_dead', x1-1.35, k_high(k), -10.72, 0)


def k_high(k):
    return k.marks['h2']


def darkroom(k, r, x0, zb):
    """Two and a half metres square, the only quiet place in the house. The lamp is red, the water runs, something is coming up."""
    ax, az = x0+2.78, -9.52                                   # its corner
    H = k_high(k)
    wall = ('stucco', rgb(116, 70, 62))
    out = (G, rgb(196, 188, 158))
    # the wall to the newsroom, closed; the one to the pages with the way in, behind a curtain
    o = hole(.14, 0, 1.08, 2.06)                              # along z from the front corner backwards
    with k.at((x0+ax)/2, 0, az):
        l = ax-x0
        k.rect(-l/2, 0, l/2, 1.24, 0, LOW)
        k.rect(-l/2, 1.24, l/2, H, 0, out)
        k.box(-l/2, 1.226, 0, l/2, 1.254, .006, LINE, 'b')
        k.box(-l/2, 0, 0, l/2, .16, .018, LINE, 'bd', bevel=.006)
        k.solid(-l/2, -.10, l/2, 0, 0, H, True)
        pinned(k, 'np_dark', .72, 1.72, .50, .30, .005)
        k.put('np_safe', -.10, 2.32, 0)
        k.lamp(-.10, 2.32, .22, times(SAFE, .55), .08, (0, -.2, 1), -.3, .6)
        frame(k, 'np_photo2', -.72, 1.74, .28, .385, OAKD, mount=rgb(226, 220, 204))
        k.box(-1.30, 0, 0, -.35, .80, .36, STEELB, 'b', bevel=.006)
        k.solid(-1.30, 0, -.35, .36, 0, .8)
        k.put('np_heap2', -1.05, .80, .18, 12)
        k.put('np_bundle', -.62, .80, .18, 92, scale=.9)
    l = az-zb
    with k.at(ax, 0, az, turn=90):                            # x of this frame runs from the front corner to the back wall
        for u0, u1, y0, y1 in ((0, o.lo[0], 0, H), (o.hi[0], l, 0, H), (o.lo[0], o.hi[0], o.hi[1], H)):
            k.rect(u0, max(y0, 1.24), u1, y1, 0, out)
            if y0 < 1.24:
                k.rect(u0, y0, u1, 1.24, 0, LOW)
        for q in (o.lo[0], o.hi[0]):
            k.box(q-.05, 0, -.10, q+.05, o.hi[1]+.05, .012, LINE, 'd')
        k.box(o.lo[0]-.05, o.hi[1], -.10, o.hi[0]+.05, o.hi[1]+.06, .012, LINE, '')
        k.solid(0, -.10, o.lo[0], 0, 0, H, True)
        k.solid(o.hi[0], -.10, l, 0, 0, H, True)
        n = 9                                                 # felt, pushed to one side
        k.sheet([[(o.hi[0]-.29+.28*i/(2*n), y, -.05+.032*math.cos(i*math.pi/1.5)) for i in range(2*n+1)] for y in (.03, 1.0, 2.05)], ('felt', rgb(34, 32, 34)), two=True)
        k.tube([(o.lo[0], 2.05, -.05), (o.hi[0], 2.05, -.05)], .010, STEEL, 6)
        k.solid(o.hi[0]-.24, -.09, o.hi[0], 0, 0, 2.)
    # inside: red-brown walls, a bench along the back with three dishes, the sink, the enlarger
    k.quads([[(x0+.004, 0, az-.10), (x0+.004, 0, zb), (x0+.004, H, zb), (x0+.004, H, az-.10)], [(x0, 0, zb+.004), (ax-.10, 0, zb+.004), (ax-.10, H, zb+.004), (x0, H, zb+.004)],
             [(ax-.10, 0, az-.10), (x0, 0, az-.10), (x0, H, az-.10), (ax-.10, H, az-.10)]], wall)
    with k.at(ax-.10, 0, az, turn=-90):
        for u0, u1, y0, y1 in ((-l, -o.hi[0], 0, H), (-o.lo[0], -.10, 0, H), (-o.hi[0], -o.lo[0], o.hi[1], H)):
            k.rect(u0, y0, u1, y1, 0, wall)
    k.floor(x0, zb, ax-.10, az-.10, H-.002, ('stucco', rgb(60, 42, 40)), up=False)
    k.floor(x0, zb, ax-.10, az-.10, .002, ('rubber', rgb(80, 72, 70)))
    bench = .88
    with k.at(0, 0, zb):
        k.box(x0, bench-.04, .0, ax-.10, bench, .62, OAK, 'b', bevel=.005)
        k.box(x0, 0, .02, ax-.10, bench-.04, .50, OAKD, 'b')
        k.solid(x0, 0, ax-.10, .62, 0, bench)
        c = (x0+ax-.10)/2
        for i, t in enumerate((rgb(190, 46, 38), rgb(210, 200, 170), rgb(226, 224, 214))):
            k.put('np_dish', c-.62+i*.58, bench, .32, (2, -1, 1)[i], tint=t)
        k.put('np_tongs', c-.40, bench, .36, 14)
        k.put('np_tongs', c+.16, bench, .34, -10)
        k.mark('np_bath', c-.62, bench+.0400, .32, 0)
        k.use('np_bath', c-.50, 1.05, .70, .95)
        k.box(x0+.02, 1.62, 0, ax-.12, 1.645, .20, OAK, 'b', bevel=.004)
        for i in range(9):
            if i != 5:
                k.put('np_jug_dark', x0+.16+i*.27, 1.645, .10, r.uniform(-20, 20))
        k.tube([(x0+.05, 2.08, .42), ((x0+ax)/2, 2.05, .42), (ax-.15, 2.08, .42)], .002, ('fabric', rgb(226, 220, 200)), 4, cap=False)
        for i in range(6):
            k.put(f'np_print{(i*3+1) % 4}', x0+.28+i*.40, 2.060, .42, r.uniform(-7, 7))
        k.put('np_safe', c-.30, 2.44, 0)
        k.lamp(c-.30, 2.44, .24, times(SAFE, 2.3), .10, (0, -.5, .86), -.45, .5)
    with k.at(x0, 0, (az-.10+zb+.62)/2+.10, turn=90):
        k.box(-.62, .80, 0, .62, .84, .56, OAK, 'b', bevel=.005)
        k.boxes([(sx*.56-.028, 0, .48, sx*.56+.028, .80, .536) for sx in (-1, 1)], OAK, 'ud')
        k.solid(-.62, 0, .62, .56, 0, .84)
        k.put('np_enlarger', -.10, .84, .30, 0)
        k.put('np_sheet1', .42, .84, .30, 20)
        k.put('np_safe', .20, 2.10, 0)
        k.lamp(.20, 2.10, .20, times(SAFE, .9), .10, (0, -.5, .86), -.45, .5)
    k.lamp(x0+1.3, 1.9, az-.9, times(SAFE, .55), .3)
    k.seat('work', x0+1.95, zb+.98, 180, 'ActWork', post='photographer')


def pane_models():
    """A sheet of glass between two rooms."""
    from room_things import thing

    @thing
    def np_pane(k):
        k.rect(-.45, -.65, .45, .65, 0, 'glass', uv=[(0, 0), (.9, 0), (.9, 1.3), (0, 1.3)])

    @thing
    def np_wait(k):
        """A chair for the public, 1931: a loop of steel tube, a red seat."""
        for q in (-1, 1):
            k.tube([(q*.24, .82, -.24), (q*.24, .46, -.20), (q*.24, .43, .18), (q*.24, .40, .235), (q*.24, .05, .235), (q*.24, .014, .20), (q*.24, .014, -.24)], .0125, STEEL, 8)
        k.tube([(-.24, .014, -.24), (.24, .014, -.24)], .0125, STEEL, 8)
        from room_things import dyed
        k.box(-.22, .435, -.20, .22, .485, .22, dyed('cloth'), '', bevel=.02)
        with k.at(0, .66, -.245, tilt=-6):
            k.box(-.23, -.15, -.02, .23, .17, .02, dyed('cloth'), '', bevel=.018)


pane_models()


def on_ground(name, table):
    """site= for a place found by rule: as rooms.choose finds it, and with the height of the pavement, s.ground(x, z) in the room's metres."""
    def site(town, lots, taken):
        from lotsof import M, S
        from rooms import choose
        q, s, m, floor = choose(town, lots, name, {a: b for a, b in table[name].items() if a != 'site'}, taken)
        n = np.array([q.d[1], -q.d[0]])
        s.ground = lambda x, z: (float(town.height(*(q.a+q.d*m+(q.d*x+n*z)*M/S)))-floor)/M
        return q, s, m, floor
    return site


def ground(s, x, z):
    return s.ground(x, z) if hasattr(s, 'ground') else -s.step


def foot(s):
    """The lower edge of a front: under the lowest flagstone before it."""
    return min([s.foot]+[ground(s, x, .15) for x in np.linspace(s.left, s.right, 9)])-.05


def courier_kit(k):
    k.marks['h2'] = min(3.35, k.site.head2-k.site.up-.24)
    courier(k)


OPEN = [(14, 23)]+[(8, 24)]*5+[(9, 17)]
PLACES = {'courier_news': dict(build=courier_kit, kinds=('office',), zones=('city',), size=(11.7, 11.9, 3.7), kind='works', walk='office', hours=OPEN, storeys=2, least=3.3, near=lambda town: (290.4, 351.5),
                               fronts=('grand_door',), spare=('np_hand_h', 'np_hand_m', 'np_carrier'))}
PLACES['courier_news']['site'] = on_ground('courier_news', PLACES)
