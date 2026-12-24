"""Models for the Lucky Tide, the launderette and the barber's (places_c.py). Metres, the front to +z, standing on y = 0."""
import math
from random import Random

import numpy as np

import paint_c  # noqa: F401
from kit import disc, rect, rgb
from room_kit import LIT, SHINY
from room_things import BLACK, STEEL, TAU, WHITE, dyed, thing

G = 'gloss'
DARK = (G, rgb(22, 22, 28))
GREY = (G, rgb(120, 124, 132))
CREAM = (G, rgb(236, 226, 200))


def glow(k, name, x0, y0, x1, y1, z, ao=.16, tint=None):
    """A picture with a lamp behind it. ao: strength over 8."""
    q = np.array([(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], float)
    return k._put(q, np.tile((0, 0, 1.), (4, 1)), ('@'+name, tint, LIT), ao, np.array([(0, 1), (1, 1), (1, 0), (0, 0)], float), [(0, 1, 2), (0, 2, 3)])


def slab(k, pts, x0, x1, m, faces='lr'):
    """An outline of (z, y) drawn out from x0 to x1: sides of machines. faces: which ends are closed."""
    p = np.asarray(pts, float)
    if (p[:, 0]*np.roll(p[:, 1], -1)-np.roll(p[:, 0], -1)*p[:, 1]).sum() < 0:
        p = p[::-1]
    for i in range(len(p)):                                 # seen from +x, z runs to the left; every face looks outwards
        (za, ya), (zb, yb) = p[i], p[(i+1) % len(p)]
        k.poly([(x0, ya, za), (x1, ya, za), (x1, yb, zb), (x0, yb, zb)], m)
    if 'r' in faces:
        k.poly([(x1, y, z) for z, y in p[::-1]], m)
    if 'l' in faces:
        k.poly([(x0, y, z) for z, y in p], m)


def ball(k, x, y, z, r, m, n=9, up=1., deep=1., rows=5):
    a = np.linspace(-math.pi/2, math.pi/2, rows+1)
    if deep == 1.:
        return k.lathe([(max(1e-6, r*math.cos(t)), r*up*math.sin(t)) for t in a], n, m, (x, y, z), cap=False, sharp=80)
    with k.at(x, y, z, scale=(1., 1., deep)):
        return k.lathe([(max(1e-6, r*math.cos(t)), r*up*math.sin(t)) for t in a], n, m, cap=False, sharp=80)


# ==================================================================================================== the arcade
SIDE = [(-.38, .0), (.24, .0), (.24, .78), (.42, .86), (.42, .91), (.215, 1.01), (-.035, 1.575), (.165, 1.605), (.195, 1.80), (.10, 1.84), (-.38, 1.84)]
TILT = 23.86                                                  # of a tube: city_rooms_c.cpp has the same number
TUBE = (1.290, .076)                                          # height and depth of its middle


def upright(title, wide=False):
    """A video cabinet: sides of painted board, a dark hood, a lit name, a stick and buttons."""
    def make(k):
        for s in (-1, 1):
            slab(k, SIDE, s*.335-.011, s*.335+.011, dyed(G))
            x = s*.3475
            with k.at(x, 0, 0, turn=90*s):                  # a stripe the painter had left
                for i, c in enumerate((rgb(250, 210, 70), rgb(240, 100, 50))):
                    f = -s
                    a = [(-.36*f, .30+i*.12), (.22*f, .62+i*.12), (.22*f, .70+i*.12), (-.36*f, .38+i*.12)]
                    k.poly([(p, q, .001) for p, q in (a if f > 0 else a[::-1])], (G, c, SHINY))
        k.box(-.324, .0, -.375, .324, .10, .20, DARK, 'd')
        k.box(-.324, .10, -.36, .324, .78, .225, dyed(G), 'd')
        k.box(-.324, 1.79, -.375, .324, 1.835, .12, DARK, 'd')
        k.rect(-.324, .0, .324, 1.80, -.36, DARK)
        k.poly([(.324, 0, -.375), (-.324, 0, -.375), (-.324, 1.82, -.375), (.324, 1.82, -.375)], DARK)
        k.poly([(-.324, .78, .225), (.324, .78, .225), (.324, .862, .405), (-.324, .862, .405)], DARK)
        k.poly([(-.324, .862, .405), (.324, .862, .405), (.324, .90, .405), (-.324, .90, .405)], (G, rgb(210, 176, 60), SHINY))
        k.poly([(-.324, .90, .405), (.324, .90, .405), (.324, 1.0, .20), (-.324, 1.0, .20)], (G, rgb(44, 42, 54), SHINY))
        t = math.radians(TILT)
        with k.at(0, TUBE[0], TUBE[1], tilt=-TILT):
            w, h = (.215, .188) if wide else (.150, .193)
            k.plate(rect(0, -.31, .648, .62), [rect(0, -h, 2*w, 2*h)], -.03, -.004, (G, rgb(12, 12, 14), SHINY))
            k.rect(-w, -h, w, h, -.020, (G, rgb(6, 8, 8), SHINY))
            glow(k, 'scr_'+title, -w, -h, w, h, -.018, .13)
            for s in (-1, 1):                               # how to play, too small to read
                if not wide:
                    k.rect(s*.235-.055, -.12, s*.235+.055, .10, -.003, (G, rgb(210, 200, 170) if s < 0 else rgb(170, 40, 50)))
                    k.boxes([(s*.235-.045, .06-.03*i, -.003, s*.235+.045, .07-.03*i, -.0015) for i in range(5)], (G, rgb(40, 40, 60)), 'b')
        k.poly([(-.324, 1.59, -.045), (.324, 1.59, -.045), (.324, 1.600, .15), (-.324, 1.600, .15)][::-1], DARK)
        q = np.array([(-.322, 1.608, .158), (.322, 1.608, .158), (.322, 1.788, .184), (-.322, 1.788, .184)])
        k._put(q, np.tile((0, -.14, .99), (4, 1)), ('@mq_'+title, None, LIT), .20, np.array([(0, 1), (1, 1), (1, 0), (0, 0)], float), [(0, 1, 2), (0, 2, 3)])
        slope = math.degrees(math.atan2(.10, .205))
        with k.at(-.16, .953, .30, tilt=slope):
            k.lathe([(.032, 0), (.030, .006), (.012, .012), (.005, .014), (.005, .060)], 10, BLACK, cap=False)
            ball(k, 0, .072, 0, .017, (G, rgb(214, 30, 34), SHINY), 9)
        for i, c in enumerate((rgb(220, 40, 40), rgb(240, 200, 50), rgb(60, 120, 220))):
            with k.at(.04+i*.075, .953+.010*(i % 2), .30-.02*(i % 2), tilt=slope):
                k.lathe([(.019, 0), (.019, .008), (.014, .011), (.0135, .016), (0, .017)], 10, (G, c, SHINY), cap=False)
        k.box(-.15, .20, .225, .15, .58, .235, (G, rgb(36, 36, 40)), 'b', bevel=.004)
        for x in (-.06, .06):
            k.box(x-.035, .42, .235, x+.035, .53, .244, 'steel', 'b', bevel=.003)
            k.box(x-.012, .45, .244, x+.012, .50, .247, (G, rgb(230, 50, 30), LIT), 'b', ao=.10)
        k.box(-.05, .27, .235, .05, .33, .238, BLACK, 'b')
        assert t
    make.__name__ = 'cab_'+title
    return thing(make)


for _t in ('patrol', 'kelp', 'clipper', 'gull', 'dan', 'alley'):
    upright(_t)

RACE = (1.12, -.52, 12.)                                      # height, depth and tilt of its tube


@thing
def racer(k):
    """COAST ROAD: one sits in it. The driver looks towards -z."""
    red = (G, rgb(196, 26, 34), SHINY)
    k.box(-.38, .0, -.90, .38, .10, .92, DARK, 'd', bevel=.02)
    prof = [(-.90, .10), (-.12, .10), (-.12, .52), (-.30, .80), (-.50, .92), (-.60, 1.40), (-.36, 1.46), (-.33, 1.68), (-.90, 1.68)]
    for s in (-1, 1):
        slab(k, prof, s*.37-.012, s*.37+.012, red)
        with k.at(s*.384, 0, 0, turn=90*s):
            f = -s
            for i, c in enumerate((rgb(250, 214, 80), rgb(244, 240, 230))):
                a = [(-.88*f, .30+.13*i), (-.13*f, .22+.05*i), (-.13*f, .26+.05*i), (-.88*f, .40+.13*i)]
                k.poly([(p, q, 0.) for p, q in (a if f > 0 else a[::-1])], (G, c, SHINY))
    k.poly([(.36, .10, -.895), (-.36, .10, -.895), (-.36, 1.68, -.895), (.36, 1.68, -.895)], DARK)
    k.poly([(-.36, 1.68, -.34), (.36, 1.68, -.34), (.36, 1.68, -.895), (-.36, 1.68, -.895)], DARK)
    k.poly([(-.36, .30, -.13), (.36, .30, -.13), (.36, .52, -.13), (-.36, .52, -.13)], DARK)
    k.poly([(-.36, .52, -.13), (.36, .52, -.13), (.36, .80, -.31), (-.36, .80, -.31)], (G, rgb(30, 30, 36), SHINY))
    k.poly([(-.36, .80, -.31), (.36, .80, -.31), (.36, .91, -.49), (-.36, .91, -.49)], (G, rgb(24, 24, 30)))
    k.rect(-.36, .10, .36, .30, -.55, BLACK)                # where the feet go
    k.poly([(-.36, .30, -.55), (.36, .30, -.55), (.36, .30, -.13), (-.36, .30, -.13)][::-1], BLACK)
    for x in (-.10, .12):
        k.box(x-.045, .12, -.42, x+.045, .24, -.39, 'steel', bevel=.006)
    with k.at(0, RACE[0], RACE[1], tilt=-RACE[2]):
        k.plate(rect(0, -.24, .72, .56), [rect(0, -.177, .404, .354)], -.03, .0, (G, rgb(12, 12, 14), SHINY))
        k.rect(-.202, -.177, .202, .177, -.018, (G, rgb(6, 8, 8), SHINY))
        glow(k, 'scr_road', -.202, -.177, .202, .177, -.016, .13)
    k.poly([(-.36, 1.41, -.58), (.36, 1.41, -.58), (.36, 1.46, -.36), (-.36, 1.46, -.36)][::-1], DARK)
    q = np.array([(-.358, 1.465, -.352), (.358, 1.465, -.352), (.358, 1.672, -.328), (-.358, 1.672, -.328)])
    k._put(q, np.tile((0, -.11, .99), (4, 1)), ('@mq_road', None, LIT), .20, np.array([(0, 1), (1, 1), (1, 0), (0, 0)], float), [(0, 1, 2), (0, 2, 3)])
    with k.at(0, .70, -.12, tilt=62):                       # the wheel
        k.lathe([(.145, -.012), (.158, 0), (.145, .012), (.132, 0), (.145, -.012)], 20, BLACK, cap=False, sharp=95)
        k.lathe([(.05, -.01), (.045, .012), (0, .016)], 12, (G, rgb(210, 176, 60), SHINY), cap=False)
        for a in (0, 120, 240):
            with k.at(0, 0, 0, turn=a+90):
                k.box(.03, -.006, -.014, .138, .006, .014, 'steel')
        k.tube([(0, -.01, 0), (0, -.16, 0)], .028, BLACK, 8)
    vinyl = ('cloth', rgb(34, 34, 40), SHINY)               # a bucket seat
    k.box(-.23, .10, .16, .23, .30, .62, DARK, 'd', bevel=.02)
    k.box(-.22, .30, .12, .22, .40, .62, vinyl, 'd', bevel=.035)
    for s in (-1, 1):
        k.box(s*.25-.045, .30, .16, s*.25+.045, .48, .66, red, 'd', bevel=.03)
    with k.at(0, .38, .62, tilt=13):
        k.box(-.24, .0, .0, .24, .70, .10, red, 'd', bevel=.04)
        k.box(-.18, .04, -.045, .18, .62, .03, vinyl, 'b', bevel=.03)
        k.box(-.13, .66, -.02, .13, .82, .08, vinyl, '', bevel=.03)


def disc_(k, x, y, z, r, t, n, a0, m):
    """A coin with as few corners as a coin can have."""
    a = a0+np.arange(n)*TAU/n
    c, s = np.cos(a), -np.sin(a)
    p = np.stack([x+r*c, np.full(n, 0.), z+r*s], 1)
    top, low = p+(0, y+t, 0), p+(0, y, 0)
    side = np.stack([c, 0*c, s], 1)
    j = np.arange(n)
    i = (j+1) % n
    tri = [(0, q, q+1) for q in range(1, n-1)]+[(n+a, n+b, 2*n+b) for a, b in zip(j, i)]+[(n+a, 2*n+b, 2*n+a) for a, b in zip(j, i)]
    k._put(np.concatenate([top, low, top]), np.concatenate([np.tile((0, 1., 0), (n, 1)), side, side]), m, 1., None, tri)


BED, EDGE = .86, .10                                          # the lower shelf's height; where its edge lies: Penny's z = 0


def coins(k, r, n, x0, x1, z0, z1, y, seed, sides=9, two=.16):
    """n discs strewn, then pushed apart."""
    g = np.random.default_rng(seed)
    p = np.stack([g.uniform(x0+r, x1-r, n), g.uniform(z0+r, z1-r, n)], 1)
    for _ in range(160):
        d = p[:, None]-p[None]
        l = np.linalg.norm(d, axis=2)+np.eye(n)
        over = np.maximum(0, 2*r-l)*(1-np.eye(n))
        p += (d/l[..., None]*over[..., None]).sum(1)*.32
        p = np.clip(p, (x0+r, z0+r), (x1-r, z1-r))
    t = .0026
    for i, (x, z) in enumerate(p):
        top = g.random() < two
        for j in range(2 if top else 1):
            a = g.random()*6
            m = (G, [rgb(196, 104, 52), rgb(160, 80, 40), rgb(216, 130, 70), rgb(128, 70, 40)][g.integers(4)], SHINY)
            xx, zz = x+(g.uniform(-.012, .012) if j else 0), z+(g.uniform(-.010, .004) if j else 0)
            disc_(k, xx, y+j*t, zz, r, t, sides, a, m)


def penny_case(k, seed, full=True, sign='penny_top'):
    """One place at the penny falls: glass, two shelves, a board, a tray. Penny in city_rooms_c_penny.h knows its measures."""
    body, brass = dyed(G, SHINY), (G, rgb(206, 170, 70), SHINY)
    k.box(-.28, 0, -.32, .28, .10, .16, DARK, 'd')
    k.box(-.28, .10, -.32, .28, .70, .22, body, 'dub')
    k.box(-.21, .16, .22, .21, .52, .226, CREAM, 'b', bevel=.004)
    k.picture('penny_panel', -.20, .17, .20, .51, .2265)
    k.box(-.22, .565, .22, .22, .585, .30, 'steel', bevel=.004)       # the tray one's hand goes into
    k.box(-.22, .585, .285, .22, .625, .30, 'steel', bevel=.004)
    for s in (-1, 1):
        k.box(s*.215-.006, .585, .22, s*.215+.006, .64, .295, 'steel')
    k.rect(-.20, .59, .20, .68, .2205, BLACK)
    k.poly([(-.225, .72, .205), (.225, .72, .205), (.225, BED-.004, EDGE), (-.225, BED-.004, EDGE)], ('chrome', rgb(150, 150, 156)))
    k.box(-.225, .70, -.32, .225, BED, EDGE, (G, rgb(180, 184, 190), SHINY), 'dblr')
    k.box(-.225, BED-.012, EDGE-.003, .225, BED-.001, EDGE+.004, brass)
    for s in (-1, 1):
        k.box(s*.2525-.0275, .70, -.32, s*.2525+.0275, 1.44, .215, body, 'dub')
        k.rect(-.32, 0, -.31, 0, 0, DARK)
        with k.at(s*.2249, 0, 0, turn=-90*s):               # looking glass inside, so that it seems twice as much
            k.rect(-.22 if s < 0 else -.32, BED, .32 if s < 0 else .22, 1.44, 0, ('chrome', rgb(120, 120, 130)))
    k.rect(-.225, BED+.064, .225, 1.44, -.20, (G, rgb(30, 60, 130)))
    glow(k, 'penny_back', -.225, .99, .225, 1.44, -.198, .07)
    k.box(-.225, BED+.064, -.202, .225, BED+.074, -.192, brass)
    for j in range(4):
        for i in range(7-j % 2):
            x = (i-(6-j % 2)/2)*.062
            with k.at(x, 1.02+j*.09, -.198, tilt=90):
                k.lathe([(.0045, 0), (.004, .022)], 6, 'gilt')
    k.box(-.28, 1.44, -.32, .28, 1.90, .235, body, 'b', bevel=.012)
    glow(k, sign, -.262, 1.52, .262, 1.83, .236, .17)
    for x in np.linspace(-.255, .255, 9):
        for y in (1.485, 1.865):
            k.lathe([(.012, 0), (.008, .010), (0, .013)], 6, (G, rgb(255, 210, 120), LIT), (x, y, .236), ao=.30, cap=False)
    k.rect(-.225, .725, .225, 1.44, .206, 'glass', uv=[(0, 0), (.45, 0), (.45, .715), (0, .715)])
    k.boxes([(-.28, .70, .205, .28, .728, .225), (-.28, 1.425, .205, .28, 1.45, .225)], brass, 'b')
    for x in (-.17, .17):                                   # slots
        k.box(x-.03, .93, .205, x+.03, 1.05, .232, 'steel', 'b', bevel=.005)
        k.box(x-.003, .955, .232, x+.003, 1.02, .2335, BLACK, 'b')
    if full:
        k.box(-.223, BED, -.32, .223, BED+.062, -.158, (G, rgb(196, 200, 206), SHINY), 'dblr')
        coins(k, .0155, 78, -.223, .223, -.155, EDGE+.006, BED, seed, 8, .3)
        coins(k, .0155, 26, -.223, .223, -.20, -.153, BED+.062, seed+9, 8, .3)


for _i in range(3):
    def _case(k, i=_i):
        penny_case(k, 20+i, True, ('penny_top', 'penny_top1', 'penny_top2')[i])
    _case.__name__ = f'penny{_i}'
    thing(_case)


@thing
def penny_play(k):
    """The one she plays: its coins and its shelf are the game's."""
    penny_case(k, 0, False)


@thing
def penny_shelf(k):
    """The moving shelf: its front edge at z = 0."""
    k.box(-.2225, 0, -.20, .2225, .062, 0, (G, rgb(196, 200, 206), SHINY), 'db')
    k.box(-.2225, .050, -.004, .2225, .0615, .002, (G, rgb(206, 170, 70), SHINY), 'b')


@thing
def penny_coin(k):
    k.lathe([(.0145, 0), (.0155, .0005), (.0155, .0019), (.0145, .0024)], 14, dyed(G, SHINY))
    k.lathe([(.0122, .0024), (.0118, .0028), (0, .0026)], 12, dyed(G, SHINY), cap=False)


@thing
def penny_token(k):
    """A brass whelk on a ring. Nobody needs it, everybody wants it."""
    k.lathe([(.019, 0), (.020, .001), (.019, .0024)], 14, 'gilt')
    k.lathe([(.013, .0024), (.012, .006), (.006, .010), (0, .013)], 9, (G, rgb(230, 90, 90), SHINY), cap=False)


@thing
def crane(k):
    """A glass box, a claw that has never closed properly. The animals inside are copies of their own."""
    body = dyed(G, SHINY)
    k.box(-.40, 0, -.40, .40, .10, .38, DARK, 'd')
    k.box(-.41, .10, -.41, .41, .74, .41, body, 'd', bevel=.012)
    k.box(-.34, .16, .41, -.04, .42, .42, DARK, 'b', bevel=.004)
    k.box(-.31, .19, .42, -.07, .39, .423, ('steel', rgb(150, 150, 150)), 'b')
    k.poly([(-.36, .70, .41), (.36, .70, .41), (.36, .74, .53), (-.36, .74, .53)], body)
    k.poly([(-.36, .74, .53), (.36, .74, .53), (.36, .80, .41), (-.36, .80, .41)], (G, rgb(40, 40, 50), SHINY))
    for x in (-.36, .36):
        k.poly([(x, .70, .41), (x, .74, .53), (x, .80, .41)][::1 if x < 0 else -1], body)
    with k.at(-.12, .77, .47, tilt=26):
        k.lathe([(.03, 0), (.028, .006), (.006, .012), (.006, .06)], 9, BLACK, cap=False)
        ball(k, 0, .07, 0, .017, (G, rgb(240, 200, 50), SHINY), 8)
    with k.at(.12, .77, .47, tilt=26):
        k.lathe([(.026, 0), (.024, .014), (0, .017)], 12, (G, rgb(230, 60, 40), LIT), ao=.10, cap=False)
    for sx in (-1, 1):
        for sz in (-1, 1):
            k.box(sx*.395-.018, .74, sz*.395-.018, sx*.395+.018, 1.66, sz*.395+.018, 'chrome', 'ud')
    k.floor(-.39, -.39, .39, .39, .742, (G, rgb(60, 30, 80)))
    for turn in (0, 90, 270):
        with k.at(0, 0, 0, turn=turn):
            k.rect(-.38, .75, .38, 1.66, .392, 'glass', uv=[(0, 0), (.76, 0), (.76, .9), (0, .9)])
    k.rect(-.38, .74, .38, 1.66, -.388, ('chrome', rgb(150, 150, 160)))
    k.box(-.41, 1.66, -.41, .41, 1.96, .41, body, 'd', bevel=.012)
    k.poly([(-.38, 1.659, -.38), (.38, 1.659, -.38), (.38, 1.659, .38), (-.38, 1.659, .38)], (G, rgb(255, 240, 230), LIT), .05)
    glow(k, 'crane_top', -.37, 1.70, .37, 1.92, .4115, .18)
    for y in (1.62, ):                                      # rails, a trolley, a cable, three fingers
        for x in (-.33, .33):
            k.box(x-.01, y-.01, -.37, x+.01, y+.01, .37, 'steel')
        k.box(-.34, y-.012, .02, .34, y+.012, .06, 'steel')
        k.box(.02, y-.05, -.02, .14, y, .10, DARK, bevel=.006)
    k.tube([(.08, 1.57, .04), (.08, 1.36, .04)], .003, BLACK, 5)
    k.lathe([(.018, 1.30), (.024, 1.33), (.010, 1.365)], 10, 'chrome', (.08, 0, .04), cap=False)
    for i in range(3):
        a = i*TAU/3+.3
        c, s = math.cos(a), math.sin(a)
        k.tube([(.08+.012*c, 1.31, .04+.012*s), (.08+.062*c, 1.27, .04+.062*s), (.08+.058*c, 1.215, .04+.058*s), (.08+.022*c, 1.185, .04+.022*s)], .0045, 'chrome', 5)
    k.lathe([(.10, .742), (.10, .90)], 14, 'glass', (-.24, 0, .24), cap=False)


@thing
def plush_crab(k):
    m, d = ('cloth', rgb(226, 64, 48)), ('cloth', rgb(150, 30, 30))
    ball(k, 0, .065, 0, .085, m, 10, .66, .8)
    for s in (-1, 1):
        ball(k, s*.115, .10, .035, .036, m, 7, 1.1, rows=4)
        ball(k, s*.125, .135, .040, .018, d, 6, 1.4, rows=3)
        k.tube([(s*.03, .11, .05), (s*.034, .145, .055)], .006, m, 5)
        ball(k, s*.034, .155, .058, .018, WHITE, 7, rows=4)
        ball(k, s*.034, .156, .070, .009, BLACK, 6, rows=3)
        for i in range(3):
            k.tube([(s*.07, .05, -.035+i*.03), (s*.115, .045, -.045+i*.036), (s*.125, .005, -.05+i*.038)], .010, d, 5)
    k.tube([(-.025, .068, .066), (0, .058, .072), (.025, .068, .066)], .004, BLACK, 4)


@thing
def plush_squid(k):
    m, d = dyed('cloth'), ('cloth', rgb(246, 190, 210))
    k.lathe([(.055, .07), (.075, .10), (.075, .16), (.05, .22), (.016, .27), (0, .275)], 10, m, cap=False)
    for s in (-1, 1):
        k.poly([(s*.03, .20, 0), (s*.10, .20, -.01), (s*.02, .27, 0)][::s], m)
        k.poly([(s*.03, .20, 0), (s*.10, .20, -.01), (s*.02, .27, 0)][::-s], m)
        ball(k, s*.032, .125, .062, .021, WHITE, 8, rows=4)
        ball(k, s*.032, .125, .080, .010, BLACK, 6, rows=3)
    for i in range(8):
        a = i*TAU/8+.2
        c, s = math.cos(a), math.sin(a)
        k.tube([(.045*c, .08, .045*s), (.075*c, .035, .075*s), (.115*c, .012, .115*s)], [.016, .013, .008], d if i % 2 else m, 5)


@thing
def plush_gull(k):
    """A gull with a chip."""
    w, g, y = ('cloth', rgb(240, 240, 236)), ('cloth', rgb(150, 158, 170)), ('cloth', rgb(240, 180, 40))
    ball(k, 0, .075, 0, .072, w, 10, 1.05)
    ball(k, 0, .165, .02, .050, w, 9)
    for s in (-1, 1):
        ball(k, s*.066, .085, -.01, .045, g, 8, 1.2, 1.1, rows=4)
        ball(k, s*.024, .178, .058, .010, BLACK, 6, rows=3)
        ball(k, s*.03, .006, .05, .024, y, 7, .5, 1.4, rows=3)
    with k.at(0, .158, .062, tilt=84):
        k.lathe([(.017, 0), (.011, .030), (0, .046)], 7, y, cap=False)
    with k.at(0, .150, .095, roll=70):
        k.box(-.007, -.035, -.007, .007, .035, .007, ('cloth', rgb(250, 220, 120)))


@thing
def plush_whale(k):
    m, w = dyed('cloth'), ('cloth', rgb(236, 236, 230))
    with k.at(0, .075, 0, tilt=90):
        k.lathe([(.018, -.15), (.05, -.09), (.085, .0), (.085, .07), (.05, .125), (0, .135)], 11, m, cap=False)
    ball(k, 0, .045, .03, .070, w, 9, .6, 1.2, rows=4)
    for s in (-1, 1):
        k.poly([(0, .09, -.14), (s*.09, .12, -.20), (s*.05, .10, -.13)][::s], m)
        k.poly([(0, .09, -.14), (s*.09, .12, -.20), (s*.05, .10, -.13)][::-s], m)
        ball(k, s*.074, .085, .075, .010, BLACK, 6, rows=3)
        ball(k, s*.09, .035, .02, .032, m, 7, .4, 1.4, rows=3)


def fruiter(i, face, tint):
    def make(k):
        """A fruit machine: more lamps than sense."""
        body = (G, tint, SHINY)
        k.box(-.31, 0, -.28, .31, .08, .24, DARK, 'd')
        k.box(-.32, .08, -.28, .32, 1.86, .26, body, 'd', bevel=.014)
        k.box(-.29, .74, .26, .29, .86, .36, 'chrome', 'b', bevel=.012)
        for j in range(6):
            k.box(-.25+j*.088, .785, .36, -.195+j*.088, .825, .372, (G, [rgb(250, 60, 40), rgb(250, 210, 50), rgb(70, 220, 100), rgb(80, 160, 255)][j % 4], LIT), 'b', ao=.12)
        glow(k, face, -.285, .90, .285, 1.80, .2615, .15)
        for s in (-1, 1):
            k.box(s*.300-.008, .88, .26, s*.300+.008, 1.82, .275, 'gilt', 'b', bevel=.004)
        k.box(-.25, .20, .26, .25, .40, .31, 'chrome', 'b', bevel=.01)
        k.box(-.22, .23, .30, .22, .37, .312, BLACK, 'b')
        k.box(-.26, .46, .26, .26, .70, .264, (G, rgb(20, 20, 26), SHINY), 'b')
        k.boxes([(-.24+.06*j, .50+.05*q, .264, -.20+.06*j, .53+.05*q, .266) for j in range(8) for q in range(4)], (G, rgb(200, 160, 60), LIT), 'b', ao=.05)
    make.__name__ = f'fruit_c{i}'
    return thing(make)


fruiter(0, 'fruit_f0', rgb(90, 16, 26))
fruiter(1, 'fruit_f1', rgb(18, 40, 84))
fruiter(2, 'fruit_f0', rgb(20, 74, 50))
fruiter(3, 'fruit_f3', rgb(150, 70, 20))


@thing
def stool_arcade(k):
    k.lathe([(.20, 0), (.20, .015), (.06, .035), (.035, .05), (.032, .52), (.06, .56)], 16, 'chrome', cap=False)
    k.lathe([(.165, .56), (.178, .575), (.178, .62), (.15, .645), (0, .65)], 18, dyed('cloth', SHINY), cap=False)


@thing
def tub(k):
    """A tub for coppers, with some."""
    k.lathe([(.036, 0), (.048, .085), (.050, .088), (.046, .088), (.040, .03)], 14, dyed(G), cap=False)
    k.lathe([(.043, .05), (0, .062)], 10, (G, rgb(160, 88, 42), SHINY), cap=False)


@thing
def bulbs(k):
    """Ten bulbs along x, 1.2 m."""
    k.box(-.6, -.02, 0, .6, .02, .012, (G, rgb(210, 170, 70), SHINY), 'b')
    for i in range(10):
        with k.at(-.54+i*.12, 0, .012, tilt=90):
            k.lathe([(.012, 0), (.020, .012), (.020, .024), (.010, .036), (0, .038)], 7, (G, rgb(255, 214, 130), LIT), ao=.42, cap=False)


# ==================================================================================================== the launderette
DOOR = (.70, .165)                                            # height of a washer's window, and how wide its glass


@thing
def washer(k):
    """A machine of eleven kilos in enamel and steel, .72 wide; its drum is open to the glass and the game's."""
    e, st = (G, rgb(226, 222, 208), SHINY), ('steel', rgb(210, 212, 214))
    w, h, d = .355, 1.16, .74
    k.box(-w, 0, -d, w, .07, -.05, DARK, 'd')
    k.plate(rect(0, .07, 2*w, .97), [disc(0, DOOR[0], .200, 24)], -.10, 0, e)
    k.box(-w, .07, -d, w, 1.04, -.001, e, 'fd')
    k.box(-w, 1.04, -d, w, h, .03, st, 'b', bevel=.01)
    k.picture('washer_top', -w+.02, 1.055, w-.02, h-.012, .0335)
    with k.at(0, DOOR[0], 0, tilt=90):                      # the drum: holes without number
        k.lathe([(.200, -.04), (.186, -.09), (.186, -.33)], 24, ('steel', rgb(150, 154, 158)), cap=False)
        k.lathe([(.186, -.33), (0, -.335)], 24, ('steel', rgb(120, 124, 128)), cap=False)
        for i in range(3):
            a = i*TAU/3
            with k.at(0, 0, 0, turn=math.degrees(a)):
                k.box(.160, -.32, -.012, .186, -.10, .012, ('steel', rgb(170, 172, 176)))
    k.box(-.30, .11, 0, .30, .30, .006, st, 'b', bevel=.004)
    for x in (-.24, .24):
        k.lathe([(.008, 0), (.006, .004), (0, .005)], 6, STEEL, (x, .2, .006))


def _ring(k):
    with k.at(0, 0, 0, tilt=90):
        k.lathe([(.206, -.004), (.226, .004), (.232, .022), (.214, .034), (.178, .036), (.168, .022), (.166, .008)], 26, 'chrome', cap=False)
        k.lathe([(.168, .012), (.150, -.012), (.10, -.040), (0, -.052)][::-1], 22, 'glass', cap=False)


@thing
def washer_door(k):
    """The round door by itself, its hinge at the origin, to the left: it opens towards the room."""
    with k.at(.225, 0, 0):
        _ring(k)
        k.box(.196, -.045, .024, .252, .045, .048, BLACK, bevel=.01)
        k.box(-.250, -.05, .0, -.205, .05, .022, 'steel')


@thing
def washer_shut(k):
    """The same as it stays shut on the machines nobody uses now."""
    _ring(k)
    k.box(.196, -.045, .024, .252, .045, .048, BLACK, bevel=.01)
    k.box(-.250, -.05, .0, -.205, .05, .022, 'steel')


@thing
def wash_load(k):
    """A heap in the drum, of whatever colour: turns about z."""
    r = Random(3)
    for i in range(7):
        a, d = r.uniform(-2.6, -.5), r.uniform(.05, .115)
        with k.at(d*math.cos(a), d*math.sin(a), -.20+r.uniform(-.05, .06), r.random()*90, r.random()*80, r.random()*80):
            ball(k, 0, 0, 0, r.uniform(.045, .072), dyed('cloth') if i % 3 else ('cloth', rgb(236, 234, 226)), 8, r.uniform(.5, .9), rows=4)


def cloth_lump(name, colour):
    def make(k):
        r = Random(len(name))
        n, m = 9, 5
        g = np.zeros((n+1, m+1, 3))
        for i in range(n+1):
            for j in range(m+1):
                a, b = TAU*(i % n)/n, math.pi*j/m
                q = .068*(1+.22*math.sin(3*a+j)+.16*math.sin(5*a+2.2*j)) if 0 < j < m else .05
                g[i, j] = q*math.sin(b)*math.cos(a), .60*q*math.cos(b), q*math.sin(b)*math.sin(a)*1.15
        k.sheet(g, colour, flip=False, two=True)
        assert r
    make.__name__ = name
    return thing(make)


cloth_lump('lump', dyed('cloth'))


@thing
def sock(k):
    """The red one."""
    m = ('cloth', rgb(200, 20, 28))
    k.tube([(-.02, .075, 0), (-.015, .02, .01), (0, -.02, 0), (.045, -.035, 0), (.075, -.03, .005)], [.022, .021, .024, .022, .012], m, 8)
    k.tube([(-.021, .082, 0), (-.0205, .066, 0)], .024, ('cloth', rgb(240, 236, 226)), 8)


@thing
def sock_c(k):
    """One of a pair, by a peg; the origin is the line."""
    m = dyed('cloth')
    k.tube([(0, -.01, 0), (0, -.10, .004), (.002, -.17, .0), (.03, -.20, 0), (.07, -.205, .004)], [.024, .023, .026, .024, .013], m, 7)
    k.tube([(0, -.008, 0), (0, -.028, 0)], .0262, ('cloth', rgb(236, 232, 222)), 7)
    k.box(-.005, -.03, -.009, .005, .035, .012, ('oak', rgb(210, 170, 120)))


@thing
def clock_wall(k):
    """Its face to +z, the middle at the origin: ten to something."""
    with k.at(0, 0, 0, tilt=90):
        k.lathe([(.16, 0), (.165, .02), (.15, .035), (.142, .030)], 28, dyed(G, SHINY), cap=False)
        k.lathe([(.143, .028), (0, .029)], 28, ('stucco', rgb(240, 236, 224)), cap=False)
    for i in range(12):
        with k.at(0, 0, .030, roll=i*30):
            k.box(-.004 if i % 3 else -.007, .110, 0, .004 if i % 3 else .007, .132, .001, BLACK, 'b')
    for a, l, w in ((-62, .078, .005), (52, .112, .0035)):
        with k.at(0, 0, .0315, roll=a):
            k.box(-w, -.015, 0, w, l, .0015, BLACK, 'b')


@thing
def suds(k):
    """Foam up to a little under the middle of the glass: bubbles in heaps. The paint is the water's."""
    r = Random(8)
    m = dyed('stucco')
    for i in range(32):
        x = r.uniform(-.15, .15)
        y = -.165+r.random()*(.105+.02*math.sin(x*30))
        if x*x+y*y > .163**2:
            continue
        ball(k, x, y, -.040-r.random()*.035, r.uniform(.016, .032), m, 9, rows=4)
    k.poly([(.165*math.cos(a), .165*math.sin(a), -.072) for a in np.linspace(math.pi*1.11, math.pi*1.89, 12)], m)


@thing
def water(k):
    """What stands in the drum behind the foam."""
    k.poly([(.183*math.cos(a), .183*math.sin(a), 0.) for a in np.linspace(math.pi*1.08, math.pi*1.92, 14)], dyed(G, SHINY))
    x = .183*math.cos(math.pi*1.08)
    y = .183*math.sin(math.pi*1.08)
    k.poly([(x, y, 0), (-x, y, 0), (-x, y, -.24), (x, y, -.24)], dyed(G, SHINY))


@thing
def dryer(k):
    """One of the dryers in the wall: .74 wide, .84 high, the glass .36 across; the origin is the middle of the glass."""
    e, st = (G, rgb(224, 216, 192), SHINY), ('steel', rgb(200, 202, 206))
    k.plate(rect(0, -.42, .74, .84), [disc(0, 0, .245, 26)], -.12, 0, e)
    with k.at(0, 0, 0, tilt=90):
        k.lathe([(.245, -.10), (.300, -.11), (.300, -.60)], 26, ('steel', rgb(140, 142, 146)), cap=False)
        k.lathe([(.300, -.60), (0, -.605)], 26, ('steel', rgb(100, 102, 106)), cap=False)
        for i in range(3):
            with k.at(0, 0, 0, turn=i*120+20):
                k.box(.255, -.58, -.012, .300, -.13, .012, ('steel', rgb(170, 172, 176)))
        k.lathe([(.244, -.004), (.268, .004), (.274, .024), (.252, .040), (.205, .042), (.196, .026)], 28, 'chrome', cap=False)
        k.lathe([(.196, .016), (0, .010)][::-1], 24, 'glass', cap=False)
    k.box(.235, -.05, .03, .290, .05, .055, BLACK, bevel=.01)
    k.box(-.36, .315, 0, .36, .405, .012, st, 'b', bevel=.004)
    k.picture('dryer_top', -.35, .322, .35, .398, .0150)


@thing
def seat_orange(k):
    """A shell of orange plastic on a rail, .50 wide; the rail is the row's."""
    m = dyed(G, SHINY)
    g = [(.23, .400), (.22, .428), (.12, .432), (-.06, .420), (-.17, .438), (-.205, .52), (-.235, .70), (-.255, .80), (-.27, .805)]
    n = 7
    a = np.zeros((len(g), n, 3))
    for i, (z, y) in enumerate(g):
        for j in range(n):
            t = -1+2*j/(n-1)
            half = .222-.03*max(0, i-6)
            side = abs(t)**3
            a[i, j] = t*half, y+(.030*side if i < 5 else 0), z+(.045*side if i >= 4 else 0)-(.02*side if i < 2 else 0)
    k.sheet(a[::-1], m, two=True)
    k.box(-.10, .36, -.12, .10, .42, .10, 'steel')


@thing
def bag_wash(k):
    """A service wash in its bag: a bundle, a knot, a ticket."""
    m = dyed('cloth')
    prof = [(.02, 0), (.15, .006), (.20, .06), (.215, .13), (.20, .22), (.155, .31), (.075, .385), (.040, .415), (.045, .435), (.080, .485), (.062, .50)]
    n = 20
    g = np.array([[(r*q*math.cos(a), y+(.012*math.sin(2*a+j) if 0 < j < 6 else 0), -r*q*math.sin(a)) for j, (r, y) in enumerate(prof)
                   for q in (1+(.055*math.sin(3*a+j*1.3)+.035*math.sin(5*a-j*.9) if j < 6 else .16*math.sin(8*a) if j != 7 else 0),)] for a in np.linspace(0, TAU, n+1)])
    k.sheet(g, m, around=True)
    k.lathe([(.040, .415), (.044, .42), (.044, .435), (.040, .44)], 10, ('cloth', rgb(60, 60, 64)), cap=False)
    with k.at(.05, .36, .15, tilt=-30, roll=12):
        k.box(-.035, -.05, 0, .035, .03, .002, ('stucco', rgb(240, 226, 150)))
        k.boxes([(-.026, .012-.016*i, .002, .02, .016-.016*i, .0026) for i in range(3)], (G, rgb(40, 40, 80)), 'b')


@thing
def basket(k):
    """A wire trolley for wet things."""
    m = 'chrome'
    for y in (.52, .80):
        k.line([(-.26, y, -.20), (.26, y, -.20), (.26, y, .20), (-.26, y, .20)], .012, m, closed=True)
    for i in range(9):
        x = -.24+i*.06
        for z in (-.2, .2):
            k.tube([(x, .52, z), (x, .80, z)], .003, m, 4, cap=False)
    for i in range(7):
        z = -.18+i*.06
        for x in (-.26, .26):
            k.tube([(x, .52, z), (x, .80, z)], .003, m, 4, cap=False)
        k.tube([(-.26, .52, z), (.26, .52, z)], .003, m, 4, cap=False)
    for x in (-.25, .25):
        for z in (-.19, .19):
            k.tube([(x, .52, z), (x, .08, z)], .009, m, 6)
            k.box(x-.012, 0, z-.035, x+.012, .07, z+.035, 'rubber', bevel=.010)
        k.tube([(x, .80, 0), (x, 1.50, 0)], .009, m, 6) if x > 0 else None
    k.tube([(.25, 1.50, -.18), (.25, 1.50, .18)], .009, m, 6)


@thing
def folded(k):
    """Four towels as somebody's mother folds them."""
    r = Random(2)
    y = 0.
    for i in range(4):
        h = r.uniform(.030, .044)
        k.box(-.15+r.uniform(-.008, .008), y, -.12, .15+r.uniform(-.008, .008), y+h, .12, dyed('cloth') if i % 2 == 0 else ('cloth', rgb(238, 234, 224)), 'd', bevel=.007)
        y += h+.001


@thing
def folded_pink(k):
    """What was white."""
    r = Random(5)
    y = 0.
    for i in range(4):
        h = r.uniform(.030, .044)
        k.box(-.15+r.uniform(-.008, .008), y, -.12, .15+r.uniform(-.008, .008), y+h, .12, ('cloth', rgb(244, 134+9*i, 164)), 'd', bevel=.014)
        y += h+.001
    with k.at(.02, y+.012, .02, tilt=-90, roll=30):
        k.tube([(-.02, .075, 0), (-.015, .02, .0), (0, -.02, 0), (.045, -.035, 0), (.075, -.03, .0)], [.016, .015, .017, .016, .009], ('cloth', rgb(200, 20, 28)), 7)


@thing
def hair_c(k):
    """One lock on the floor."""
    r = Random(6)
    m = dyed('cloth')
    for i in range(12):
        a, d = r.random()*TAU, .10*math.sqrt(r.random())
        x, z, t, l = d*math.cos(a), d*math.sin(a), r.random()*TAU, r.uniform(.03, .07)
        c, s = math.cos(t)*l, math.sin(t)*l
        k.poly([(x-c, .004, z-s), (x+s*.16, .010, z-c*.16), (x+c, .004, z+s), (x-s*.16, .006, z+c*.16)][::-1], m)


@thing
def powder(k):
    """A box of powder somebody has left."""
    k.box(-.085, 0, -.035, .085, .24, .035, (G, rgb(240, 120, 30)), 'd')
    k.picture('powder_box', -.084, .002, .084, .238, .0355)


@thing
def radio_c(k):
    k.box(-.16, 0, -.05, .16, .17, .05, (G, rgb(38, 38, 42), SHINY), 'd', bevel=.012)
    k.picture('radio_c_face', -.15, .012, .15, .158, .0506)
    k.tube([(-.12, .17, 0), (-.12, .20, 0), (.12, .20, 0), (.12, .17, 0)], .006, BLACK, 5)
    k.tube([(.14, .17, -.03), (.24, .52, -.05)], .002, 'chrome', 4)


# ==================================================================================================== the barber's
@thing
def barber_chair(k):
    """Leather, chrome and porcelain, a foot rest, a lever: older than whoever sits in it. Turns about its foot."""
    lea = dyed('cloth', SHINY)
    chrome, white = 'chrome', (G, rgb(236, 234, 226), SHINY)
    k.lathe([(.30, 0), (.305, .012), (.29, .035), (.16, .07), (.09, .10), (.075, .14)], 24, white, cap=False)
    k.lathe([(.075, .14), (.055, .16), (.055, .30), (.10, .34), (.12, .36)], 16, chrome, cap=False)
    k.box(-.23, .34, -.22, .23, .38, .24, chrome, bevel=.010)
    k.box(-.235, .38, -.20, .235, .50, .28, lea, '', bevel=.045)
    with k.at(0, .46, -.20, tilt=-11):
        k.box(-.225, .02, -.06, .225, .60, .06, lea, '', bevel=.045)
        for x in (-.075, .075):
            k.box(x-.004, .06, .058, x+.004, .56, .063, ('cloth', rgb(30, 18, 14)))
        for s in (-1, 1):
            k.tube([(s*.10, .60, 0), (s*.10, .74, .0)], .009, chrome, 7)
        k.box(-.13, .66, -.035, .13, .80, .045, lea, '', bevel=.032)
        k.box(-.235, .0, -.085, .235, .62, -.055, lea, bevel=.02)
        k.box(-.17, .10, -.094, .17, .52, -.084, white, 'f', bevel=.012)
        k.box(-.06, .22, -.100, .06, .40, -.092, chrome, 'f', bevel=.008)
    for s in (-1, 1):                                       # arms of enamel with leather on them
        k.tube([(s*.255, .40, .20), (s*.275, .62, .22), (s*.275, .655, .16), (s*.265, .66, -.12), (s*.245, .56, -.22)], [.019, .021, .021, .021, .017], white, 9)
        k.box(s*.275-.038, .665, -.12, s*.275+.038, .705, .17, lea, '', bevel=.018)
    k.tube([(-.14, .37, .24), (-.14, .22, .46), (-.14, .15, .60)], .012, chrome, 7)
    k.tube([(.14, .37, .24), (.14, .22, .46), (.14, .15, .60)], .012, chrome, 7)
    with k.at(0, .15, .58, tilt=-28):
        k.box(-.19, -.012, -.10, .19, .012, .12, chrome, bevel=.006)
        k.boxes([(-.16+.04*i, .012, -.085, -.145+.04*i, .016, .105) for i in range(9)], DARK, 'd')
    k.tube([(.10, .20, -.02), (.26, .24, -.04), (.33, .30, -.05)], .010, chrome, 7)
    ball(k, .335, .305, -.05, .020, BLACK, 8)


@thing
def cape(k):
    """The cape on somebody in the chair: from the neck over knees and arms. Seen from inside and in the glass."""
    n, m = 57, 10
    g = np.zeros((n, m, 3))
    for i in range(n):
        a = TAU*(i % (n-1))/(n-1)
        sx, sz = math.cos(a), math.sin(a)
        for j in range(m):
            t = j/(m-1)
            front = max(0., sz)
            y = 1.17-.05*t-.70*t**2.0+(.16*front*math.sin(math.pi*min(1., t*1.15)))
            fold = math.sin(a*11+.8*math.sin(a*3))*(.012+.050*t)*min(1., t*4)
            rx = .075+.27*min(1., t*1.9)**.7+fold
            rz = (.075+(.52 if sz > 0 else .15)*t**.9)+fold*.8
            g[i, j] = rx*sx, y, rz*sz-.02
    k.sheet(g, dyed('cloth'), flip=True, two=True, around=True)
    k.lathe([(.070, 1.155), (.074, 1.16), (.072, 1.195), (.064, 1.20)], 16, ('cloth', rgb(240, 238, 230)), (0, 0, -.02), cap=False)


@thing
def towel_head(k):
    """Under the hot towel: somebody's head, and a plait that is known all over the world. Stands on the cape."""
    skin, hair, t = ('cloth', rgb(212, 158, 122)), ('cloth', rgb(70, 34, 20)), ('cloth', rgb(238, 236, 228))
    k.tube([(0, 1.13, -.02), (0, 1.25, -.015)], [.055, .050], skin, 10)
    with k.at(0, 1.345, -.005):
        ball(k, 0, 0, 0, .092, skin, 14, 1.22, 1.08, rows=8)
        with k.at(0, .018, -.016):
            ball(k, 0, 0, 0, .101, hair, 14, 1.17, 1.05, rows=8)
        for j, (y, r, h) in enumerate(((-.075, .096, .05), (-.035, .108, .05), (.004, .110, .048), (.040, .106, .040))):       # round and round, a nose left out
            k.lathe([(r*.96, y-h/2), (r*1.035, y-h*.25), (r*1.045, y+h*.2), (r*.97, y+h/2)], 20, t, (0, 0, .010+.002*j), cap=False)
        k.box(.02, -.115, .085, .075, .05, .118, t, bevel=.014)
        ball(k, 0, .000, .118, .013, skin, 7, 1.2, rows=4)
    k.tube([(0, 1.34, -.115), (.012, 1.27, -.15), (0, 1.17, -.165), (.008, 1.05, -.17)], [.030, .026, .024, .018], hair, 8)


@thing
def mirror_pane(k):
    """The glass by itself, and its ground edge."""
    k.rect(-.53, -.50, .53, .50, 0, 'glass', uv=[(0, 0), (1.06, 0), (1.06, 1.), (0, 1.)])
    k.boxes([(-.53, -.50, -.001, .53, -.495, .001), (-.53, .495, -.001, .53, .50, .001), (-.53, -.5, -.001, -.525, .5, .001), (.525, -.5, -.001, .53, .5, .001)], 'chrome', 'b')


@thing
def scissors(k):
    """Barber's scissors, half open; the points at the origin, looking down -y."""
    for s in (-1, 1):
        with k.at(0, .10, .0015*s, roll=9*s):
            k.poly([(-.004, 0, 0), (.004, 0, 0), (.0008, -.10, 0), (-.0008, -.10, 0)][::1], 'chrome')
            k.poly([(-.004, 0, 0), (.004, 0, 0), (.0008, -.10, 0), (-.0008, -.10, 0)][::-1], 'chrome')
            k.tube([(0, 0, 0), (s*-.006, .055, 0)], .0032, 'chrome', 6)
            k.tube([(s*-.006+.012*math.cos(a), .072+.016*math.sin(a), 0) for a in np.linspace(0, TAU, 13)], .0028, 'chrome', 5, closed=True)


@thing
def barber_arm(k):
    """A white sleeve, a hand, scissors: the points at the origin, looking to -x; the arm goes out along x."""
    skin, white = ('cloth', rgb(214, 164, 130)), ('cloth', rgb(232, 232, 226))
    for s in (-1, 1):
        with k.at(.085, 0, .0015*s, roll=8*s):
            for f in (1, -1):
                k.poly([(0, -.0045, 0), (0, .0045, 0), (-.095, .001, 0), (-.095, -.001, 0)][::f], 'chrome')
            k.tube([(0, 0, 0), (.05, -.006*s, 0)], .0035, 'chrome', 6)
            k.tube([(.068+.016*math.cos(a), -.008*s+.013*math.sin(a), 0) for a in np.linspace(0, TAU, 11)], .003, 'chrome', 5, closed=True)
    ball(k, .185, .004, 0, .040, skin, 9, .80, .62, rows=5)
    for i in range(4):
        y = .030-.019*i
        k.tube([(.175, y, .018), (.140-.004*i, y+.004, .024), (.128, y+.002, .004), (.140, y, -.012)], [.0095, .0090, .0085, .0075], skin, 6)
    k.tube([(.19, .03, -.01), (.155, .036, -.018), (.135, .022, -.012)], [.011, .010, .008], skin, 6)
    k.tube([(.205, .002, 0), (.27, -.004, 0)], [.027, .031], skin, 9)
    k.tube([(.255, -.003, 0), (.263, -.003, 0), (.36, -.012, .004), (.52, -.05, .0), (.75, -.12, -.03), (1.05, -.20, -.10)], [.036, .044, .047, .056, .066, .075], white, 11)


@thing
def comb(k):
    m = dyed(G, SHINY)
    k.box(-.085, 0, -.002, .085, .012, .002, m)
    k.boxes([(-.083+.0072*i, -.022, -.0014, -.0800+.0072*i, 0, .0014) for i in range(23)], m, 'u')


@thing
def jar_blue(k):
    """Combs in blue."""
    k.lathe([(0, .002), (.042, 0), (.046, .008), (.046, .165), (.050, .17)], 16, 'glass', cap=False)
    k.lathe([(.041, .010), (.041, .135)], 14, (G, rgb(40, 110, 210), SHINY), cap=False)
    k.lathe([(.041, .135), (0, .135)], 14, (G, rgb(90, 160, 235), SHINY), cap=False)
    for i in range(5):
        a = i*1.3
        with k.at(.018*math.cos(a), .02, .018*math.sin(a), turn=i*50, roll=8*math.sin(i*2.)):
            k.box(-.010, 0, -.002, .010, .185+.012*(i % 3), .002, (G, [rgb(20, 20, 24), rgb(120, 60, 30), rgb(200, 190, 160)][i % 3], SHINY))
    k.lathe([(.049, .17), (.049, .185), (.012, .195), (.010, .21), (0, .212)], 14, 'chrome', cap=False)


def tonic(i, glass, cap_, label):
    def make(k):
        k.lathe([(0, .002), (.030, 0), (.033, .006), (.033, .115), (.024, .140), (.011, .152), (.011, .172)], 13, (G, glass, SHINY), cap=False)
        k.lathe([(.0135, .170), (.0135, .195), (.004, .200), (.003, .225), (0, .226)], 10, (G, cap_, SHINY), cap=False)
        a = np.linspace(-1.2, 1.2, 7)
        g = np.array([[(math.sin(t)*.0336, y, math.cos(t)*.0336) for y in (.025, .105)] for t in a])
        k.sheet(g, ('@'+label, None), uv=np.array([[(j/6, 1.), (j/6, 0.)] for j in range(7)]))
    make.__name__ = f'tonic{i}'
    return thing(make)


tonic(0, rgb(40, 104, 70), rgb(220, 216, 200), 'tonic0')
tonic(1, rgb(196, 140, 50), rgb(40, 34, 30), 'tonic1')
tonic(2, rgb(190, 200, 210), rgb(170, 30, 34), 'tonic2')
tonic(3, rgb(96, 36, 30), rgb(200, 170, 90), 'tonic3')


@thing
def clippers(k):
    k.box(-.024, 0, -.075, .024, .036, .075, (G, rgb(30, 30, 34), SHINY), bevel=.010)
    k.box(-.022, .010, .075, .022, .026, .100, 'chrome', bevel=.003)
    k.tube([(0, .018, -.075), (.02, .012, -.12), (.09, .004, -.13), (.13, .004, -.04)], .003, BLACK, 5)


@thing
def brush_neck(k):
    k.lathe([(.010, 0), (.014, .02), (.010, .07), (.016, .10), (.018, .115)], 10, ('oak', rgb(150, 90, 50), SHINY), cap=False)
    k.lathe([(.018, .115), (.030, .17), (.026, .178), (0, .180)], 12, ('cloth', rgb(226, 214, 186)), cap=False)


@thing
def magazine(k):
    k.box(-.105, 0, -.145, .105, .004, .145, ('stucco', rgb(230, 226, 216)), 'd')
    k.lying('mag0', -.104, -.144, .104, .144, .0055)


@thing
def magazine1(k):
    k.box(-.105, 0, -.145, .105, .004, .145, ('stucco', rgb(230, 226, 216)), 'd')
    k.lying('mag1', -.104, -.144, .104, .144, .0055)


@thing
def magazine2(k):
    k.box(-.105, 0, -.145, .105, .004, .145, ('stucco', rgb(230, 226, 216)), 'd')
    k.lying('mag2', -.104, -.144, .104, .144, .0055)


@thing(near=True)
def hair(k):
    """What has come off, swept nowhere yet."""
    r = Random(6)
    m = dyed('cloth')
    for i in range(46):
        a, d = r.random()*TAU, .22*math.sqrt(r.random())
        x, z, t, l = d*math.cos(a), d*math.sin(a), r.random()*TAU, r.uniform(.012, .030)
        c, s = math.cos(t)*l, math.sin(t)*l
        k.poly([(x-c, .002, z-s), (x+s*.16, .004, z-c*.16), (x+c, .002, z+s), (x-s*.16, .003, z+c*.16)][::-1], m)


@thing
def broom(k):
    k.tube([(0, .10, 0), (.03, 1.32, -.10)], .011, ('oak', rgb(180, 140, 90)), 7)
    k.box(-.15, .07, -.028, .15, .105, .028, ('oak', rgb(150, 100, 60)), bevel=.008)
    k.box(-.145, 0, -.024, .145, .07, .024, ('cloth', rgb(60, 48, 40)), 'u')
