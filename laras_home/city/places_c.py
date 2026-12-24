"""The arcade by the sea, the launderette and the barber's."""
import math
from random import Random

import numpy as np

import paint_c  # noqa: F401
import room_things
import things_c
from kit import Hole, M, rect, rgb, strokes
from room_kit import FRONT, LIT, ROOM, SHINY, WALL, RoomKit, Site
from room_parts import door_frame, door_leaf, frame, front_wall, glazed, hole, plain_door, radiator, shelf, skirting, steps_out
from things_c import TILT, TUBE, G, ball, glow, slab

PINK, GOLD, SKY, BLUE, VIOLET, LIME, RED = rgb(255, 70, 150), rgb(255, 190, 70), rgb(90, 220, 255), rgb(60, 110, 255), rgb(180, 100, 255), rgb(120, 255, 120), rgb(255, 60, 50)
NIGHT, CREAM, BRASS = (G, rgb(26, 24, 58), SHINY), (G, rgb(240, 228, 196), SHINY), 'gilt'
WARM, TUBE_ = (1.0, .77, .55), (.86, 1.0, .93)


def linear(c):
    return [(v/255)**2.2 for v in (c & 255, c >> 8 & 255, c >> 16 & 255)]


def neon(k, pts, c, r=.022, ao=.34, n=5, closed=False):
    """A glass tube with a gas in it."""
    k.tube(pts, r, (G, c, LIT), n, ao=ao, cap=False, closed=closed)


def ring(cx, cz, r, y, n=28):
    return [(cx+r*math.cos(math.tau*i/n), y, cz+r*math.sin(math.tau*i/n)) for i in range(n+1)]


def neon_word(k, text, x, y, z, high, wide, block, tube, deep=.12):
    """Painted letters standing off a wall, a tube along each."""
    lines, l = strokes(text, high)
    if l > wide:
        high *= wide/l
        lines, l = strokes(text, high)
    k.letters(text, x, y, z, high, block, deep=deep, lift=.05, w=high*.17)
    for q in lines:
        k.tube([(x+a, y+b, z+.05+deep+.045) for a, b in q], high*.024, (G, tube, LIT), 5, ao=.42, cap=False)
    return high


# ==================================================================================================== the Lucky Tide
def tide_site(town, lots, taken):
    """It takes the whole place of the open hall in landmarks.py: thing arcade_b, 20 x 13 m."""
    from lotsof import S, Lot
    row, (u, v), y, yaw = town.things('arcade_b')[0]
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    d, f = np.array([c, s]), M/S
    a = np.array([u, v])-d*10.*f
    n = np.array([-d[1], d[0]])
    ring_ = np.array([a, a+d*20*f, a+d*20*f+n*13*f, a+n*13*f])
    floor = y+.15*M                                        # the ground behind lies a hand higher than in front
    lot = Lot(front=-1, cell=0, a=a, d=d, wide=20*f, tall=10.6*M, base=y, ring=ring_, prism=-1, low=y, high=y+10.6*M, names=[], boards=[], door=10*f, place=-1, kind='arcade', zone='wharf', seed=7)
    site = Site(w=18.4, d=11.6, h=3.45, left=-10., right=10., foot=-.30, head=10.4, step=.15, door=0., thing=row, seed=7)
    return lot, site, 10*f, floor


BAYS = [(-8.95, -3.30), (-2.80, 2.80), (3.30, 8.95)]
HEAD = 3.02


def tide_front(k):
    s = k.site
    top = [(x, 9.05+.42*abs(math.sin(x*math.pi/4.+math.pi/2))+(.95 if abs(x) < 2. else 0)*math.cos(x*math.pi/4)) for x in np.linspace(s.right, s.left, 41)]
    holes = [hole(a, 0, b, HEAD) for a, b in BAYS]
    wall = (G, rgb(30, 30, 74), SHINY)
    with k.of(group=FRONT):
        k.plate(Hole([(s.left, s.foot), (s.right, s.foot)]+top), holes, -.25, 0, wall, reveal=(G, rgb(70, 66, 90)))
        # a rim of gilt along the crest, and what holds it from behind
        k.tube([(x, y, .02) for x, y in top], .05, (G, rgb(230, 190, 90), SHINY), 6)
        with k.of(shade=False):
            with k.at(0, 0, -.25, turn=180):
                k.plate(Hole([(s.left, 6.7), (s.right, 6.7)]+top), [], 0, .001, (G, rgb(70, 68, 78)))
            for x in np.linspace(s.left+1, s.right-1, 7):
                k.bars([(x, 6.8, -2.2)], [(x, 8.9, -.28)], .09, 'steel')
            for a, x in ((-90, s.left), (90, s.right)):     # brick sides, a slate-grey roof
                with k.at(x, 0, -6.5, turn=a):
                    k.wall(-6.5, s.foot, 6.5, 6.95, 0, 'brick_stock', [], .3)
                    k.box(-6.5, 6.95, -.32, 6.5, 7.05, .04, 'limestone')
                    for i, q in enumerate((-4.4, -1.4, 1.6, 4.6)):  # blind windows with boards of the season
                        k.box(q-.9, 1.2, 0, q+.9, 3.5, .05, (G, rgb(38, 50, 92)), 'b')
                        k.box(q-.98, 3.5, 0, q+.98, 3.66, .09, 'limestone', 'b')
                        k.box(q-.98, 1.08, 0, q+.98, 1.2, .10, 'limestone', 'b')
                    k.tube([(6.1, s.foot, .09), (6.1, 6.9, .09)], .055, 'steel', 8)
            with k.at(0, 0, -13., turn=180):
                k.wall(s.left, s.foot, s.right, 6.95, 0, 'brick_stock', [], .3)
                k.box(-3.4, s.foot, 0, -2.2, 2.0, .05, (G, rgb(60, 84, 72)), 'b')
                k.box(s.left, 6.95, -.32, s.right, 7.05, .04, 'limestone')
            k.slab([(s.left, -.25), (s.right, -.25), (s.right, -13.), (s.left, -13.)], 6.72, 'felt')
            for x, z in ((-5, -5), (3, -8)):
                k.box(x-.6, 6.72, z-.5, x+.6, 7.5, z+.5, 'steel', 'd')
        # ---- the canopy over the pavement, bulbs under it and along it
        k.box(-9.5, HEAD+.10, 0, 9.5, HEAD+.46, 1.15, (G, rgb(180, 26, 60), SHINY), 'b', bevel=.03)
        k.box(-9.54, HEAD+.10, 1.12, 9.54, HEAD+.13, 1.19, BRASS)
        k.box(-9.54, HEAD+.43, 1.12, 9.54, HEAD+.46, 1.19, BRASS)
        glow(k, 'canopy', -8.6, HEAD+.145, 0, HEAD+.415, 1.156, .12)
        glow(k, 'canopy', 0, HEAD+.145, 8.6, HEAD+.415, 1.156, .12)
        # piers of looking glass, gilt at their edges
        for x0, x1 in ((s.left+.02, BAYS[0][0]), (BAYS[0][1], BAYS[1][0]), (BAYS[1][1], BAYS[2][0]), (BAYS[2][1], s.right-.02)):
            k.box(x0+.02, s.foot, 0, x1-.02, HEAD+.10, .05, NIGHT, 'b')
            n = max(1, round((x1-x0-.16)/.17))
            q = [(x0+.08+(x1-x0-.16)*i/n+.004, .12+.2*j, .05, x0+.08+(x1-x0-.16)*(i+1)/n-.004, .312+.2*j, .056) for i in range(n) for j in range(14)]
            k.boxes(q, ('chrome', rgb(210, 214, 224)), 'b')
            for x in (x0+.04, x1-.04):
                k.box(x-.02, .02, .05, x+.02, HEAD+.08, .075, BRASS, 'b')
        for i in range(15):
            k.put('bulbs', -8.4+i*1.2, HEAD+.075, .55, tilt=90)
        for i in range(15):
            k.put('bulbs', -8.4+i*1.2, HEAD+.60, 1.06)
        for i in range(16):
            k.put('bulbs', -9.0+i*1.2, 8.35, .03)
            k.put('bulbs', -9.0+i*1.2, 5.32, .03)
        for x in (-9.66, 9.66):
            for i in range(4):
                k.put('bulbs', x, 4.35+i*1.2, .03, roll=90)
        # ---- the words
        neon_word(k, 'LUCKY TIDE', 0, 5.75, 0, 2.25, 16.6, CREAM, PINK, .16)
        neon_word(k, 'AMUSEMENTS', 0, 4.10, 0, .92, 10.5, (G, rgb(250, 206, 80), SHINY), GOLD, .10)
        for x in (-7.4, 7.4):                               # a coin with rays on either side
            with k.at(x, 4.55, .03):
                neon(k, [(.40*math.cos(a), .40*math.sin(a), .06) for a in np.linspace(0, math.tau, 25)], GOLD, .022, closed=True)
                for i in range(10):
                    a = i*math.tau/10
                    neon(k, [(.50*math.cos(a), .50*math.sin(a), .06), (.68*math.cos(a), .68*math.sin(a), .06)], RED if i % 2 else GOLD, .016)
                neon(k, [(-.10, .10, .06), (0, .18, .06), (.10, .10, .06), (-.12, -.17, .06), (.13, -.17, .06)], SKY, .018)
        x = np.linspace(-9.3, 9.3, 75)
        for i, c in enumerate((SKY, BLUE, VIOLET)):         # three seas
            y = 8.72+i*.23+.17*np.abs(np.sin(x*math.pi/4+math.pi/2))*(1+.4*i)-.06
            neon(k, [(a, b, .09) for a, b in zip(x, y)], c, .024)
        neon(k, ring_up(0, 9.62, .30), GOLD, .024, closed=True)          # and a moon that pulls them
        # ---- what it throws on the wall and on whoever stands under it
        for x in (-5.6, 0., 5.6):
            k.lamp(x, 6.7, 1.5, [v*4.6 for v in linear(PINK)], .60)
        for x in (-5., 0., 5.):
            k.lamp(x, 9.0, 1.0, [v*1.6 for v in linear(SKY)], .40)
        k.lamp(0, 4.7, 1.4, [v*2.4 for v in linear(GOLD)], .50)
        for x in (-6.1, 0, 6.1):
            k.lamp(x, HEAD-.10, .60, [v*2.4 for v in WARM], .25)
    # ---- the threshold: terrazzo that slopes to the promenade
    stone = (G, rgb(168, 150, 132))
    with k.of(group=FRONT):
        k.poly([(-9.2, 0, 0), (9.2, 0, 0), (9.2, -s.step-.02, .85), (-9.2, -s.step-.02, .85)][::-1], stone)
        for x in (-9.2, 9.2):
            k.poly([(x, 0, 0), (x, -s.step-.2, 0), (x, -s.step-.02, .85)][::1 if x < 0 else -1], stone)
    k.floor(-9.2, -WALL, 9.2, 0, 0, stone)
    for a, b in BAYS:
        k.box(a, 0, -.20, b, .008, -.14, 'steel', 'd')
    k.tread((0, 0, -.02), (0, -s.step, .85), 9.2)
    # ---- the shutters: one leaf for all three
    with k.leaf('shutter', 0, 0, -.17, swing=2.94, slide=True) as leaf:
        for (a, b), c in zip(BAYS, (rgb(60, 110, 170), rgb(206, 70, 90), rgb(60, 110, 170))):
            n = 30
            y = np.linspace(.02, HEAD+.03, n+1)
            for back in (False, True):
                q = []
                for i in range(n):
                    z0, z1, z2 = -.170, -.150, -.170
                    m = (y[i]+y[i+1])/2
                    for (ya, za), (yb, zb) in (((y[i], z0), (m, z1)), ((m, z1), (y[i+1], z2))):
                        f = [(a, ya, za), (b, ya, za), (b, yb, zb), (a, yb, zb)]
                        q.append([(p, u, -.34-w) for p, u, w in f][::-1] if back else f)
                k.quads(q, (G, c))
            k.box(a, .0, -.19, b, .07, -.145, 'steel')
        neck = [(p, 1.55+.34*math.sin(p*1.1), -.145) for p in np.linspace(-8.8, 8.8, 60)]
        for a, b in BAYS:
            p = [q for q in neck if a+.1 < q[0] < b-.1]
            k.line(p, .22, (G, rgb(250, 214, 90)), .01, up=(0, 0, 1))
    for a, b in BAYS:
        k.window(a, 0, b, HEAD, -.17, leaf, 1.)
        for x in (a+.03, b-.03):
            with k.of(group=FRONT):
                k.box(x-.03, 0, -.22, x+.03, HEAD, -.12, 'steel', 'ud')
    k.marks['door'] = (0., 5.6, HEAD)
    k.mark('gate', 17.9, 0, 0)                              # the engine: a shutter as wide as this, up in the morning, down at night
    k.use('door', 0, 1.0, -.4)


def ring_up(cx, cy, r, z=.09, n=25):
    return [(cx+r*math.cos(a), cy+r*math.sin(a), z) for a in np.linspace(0, math.tau, n)]


def cab(k, name, x, z, turn, tint, mark=None, seat=True, act='ActBrowse', stop=True):
    """A cabinet, and somebody before it. mark: the name the game knows its tube by."""
    with k.at(x, 0, z, turn=turn):
        k.put('cab_'+name, 0, 0, 0, tint=tint)
        if stop:
            k.solid(-.35, -.38, .35, .42, 0, 1.8)
        if mark:
            k.mark(mark, 0, TUBE[0], TUBE[1])
        if seat:
            k.seat('browse', 0, .68, 180, act)


def tide(k):
    """Noise you can see."""
    s, rnd = k.site, Random(11)
    w, d, h = s.w, s.d, s.h
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    k.marks.update(eye=(0., 1.5, -d*.4), name='Lucky Tide', height=h)
    tide_front(k)
    # ---- the shell
    k.floor(x0, -1.95, x1, zf, 0, ('lino', rgb(120, 112, 124)))
    k.boxes([(x0, 0, -.55-i*.09, x1, .006, -.50-i*.09) for i in range(15)], 'rubber', 'dlr')
    with k.papered('carpet_space', 2.5):
        k.floor(x0, zb, x1, -1.95, 0, None)
    k.box(x0, 0, -1.975, x1, .010, -1.925, BRASS, 'd')
    with k.papered('ceiling_star', 2.4):
        k.floor(x0, zb, x1, zf, h, None, up=False)
    paint = (G, rgb(66, 34, 92))
    for side, long in (('left', d), ('right', d), ('back', w)):
        with k.against(side):
            k.plate([(-long/2, 0), (long/2, 0), (long/2, h), (-long/2, h)], [], -.2, 0, paint)
            skirting(k, long, (G, rgb(20, 18, 26)), .16)
            # a band of looking glass, a wave of neon over it
            n = int(long/1.18)
            k.boxes([(-long/2+.06+i*(long-.12)/n+.008, 2.12, 0, -long/2+.06+(i+1)*(long-.12)/n-.008, 2.72, .012) for i in range(n)], ('chrome', rgb(196, 190, 214)), 'b')
            k.boxes([(-long/2, 2.08, 0, long/2, 2.115, .03), (-long/2, 2.725, 0, long/2, 2.76, .03)], BRASS, 'b')
            q = np.linspace(-long/2+.2, long/2-.2, int(long*5))
            neon(k, [(a, 2.98+.10*math.sin(a*2.2), .06) for a in q], PINK if side != 'right' else SKY, .018, .30)
            neon(k, [(a, 3.16+.10*math.sin(a*2.2+1.1), .06) for a in q], BLUE if side != 'right' else VIOLET, .018, .30)
    with k.against('front'):
        k.plate([(-w/2, 0), (w/2, 0), (w/2, h), (-w/2, h)], [hole(-b, 0, -a, HEAD) for a, b in BAYS], -.12, 0, paint)
    for a, b in ((x0-.5, x0), (x1, x1+.5)):                 # walls nobody sees and nobody walks through
        k.solid(a, -13., b, 0, -.6, h, True)
    k.solid(x0-.5, -13., x1+.5, zb, -.6, h, True)
    k.boundary(BAYS)
    k.tread((0, 0, zf+.35), (0, 0, zb), w/2)

    # ---- overhead: planets
    for cx, cz, r, c, e in ((0, -5.4, 1.55, GOLD, PINK), (-6.0, -4.6, 1.05, PINK, SKY), (6.0, -4.6, 1.05, SKY, PINK), (-5.6, -9.3, .85, VIOLET, LIME), (5.6, -9.3, .85, LIME, VIOLET)):
        k.lathe([(r*.86, h-.10), (r*.86, h-.001)], 28, (G, rgb(40, 34, 80)), (cx, 0, cz), cap=False)
        k.lathe([(0, h-.10), (r*.86, h-.10)], 28, (G, rgb(52, 44, 100), SHINY), (cx, 0, cz), cap=False)
        neon(k, ring(cx, cz, r, h-.05), c, .026, .36, closed=True)
        neon(k, ring(cx, cz, r*.62, h-.125, 22), e, .020, .34, closed=True)
        with k.at(cx, h-.16, cz, turn=cx*9, roll=7):
            neon(k, [(r*1.42*math.cos(a), 0, r*.40*math.sin(a)) for a in np.linspace(0, math.tau, 33)], e, .018, .30, closed=True)
        v = [1.25*p+.65*q for p, q in zip(linear(c), linear(e))]
        k.lamp(cx, h-.30, cz, [q*1.9*(r/1.05) for q in v], r*.55)
    for x in (-3.0, 3.0):                                   # two beams with bulbs along them
        k.box(x-.14, h-.17, zb, x+.14, h, zf, (G, rgb(120, 24, 60), SHINY), 'ufb')
        for i in range(9):
            k.put('bulbs', x, h-.182, zf-.75-i*1.2, turn=90, tilt=90)
    for x, z in ((-7.5, -2.4), (-7.5, -7.2), (7.5, -2.6), (7.5, -7.0), (0, -2.2), (0, -8.9)):
        with k.at(x, h, z):
            k.lathe([(.10, -.06), (.085, 0)][::1], 14, (G, rgb(30, 28, 40)), cap=False)
            k.lathe([(0, -.045), (.082, -.045)], 14, (G, rgb(255, 226, 180), LIT), ao=.5, cap=False)
        k.lamp(x, h-.09, z, [v*1.9 for v in WARM], .06, (0, -1, 0), .20, .85)

    # ---- the left wall: cabinets from the days when a game had one idea
    row = [('gull', rgb(40, 90, 170)), ('dan', rgb(170, 40, 50)), ('patrol', rgb(40, 70, 160)), ('kelp', rgb(30, 140, 110)), ('alley', rgb(150, 40, 90)), ('clipper', rgb(200, 150, 60)), ('dan', rgb(90, 100, 120)),
           ('gull', rgb(170, 100, 40))]
    counts = {}
    for i, (n, c) in enumerate(row):
        z = -2.55-i*.98
        if n in ('patrol', 'kelp'):
            cab(k, n, x0+.42, z, 90, c, 'tube_'+n, False)
            k.use('lt_'+n, x0+1.25, 1.2, z, .95)
        else:
            j = counts.get(n, 0)
            counts[n] = j+1
            cab(k, n, x0+.42, z, 90, c, f'anim_{n}{j}', i != 1, 'ActBrowse' if i % 2 else 'ActWait')
    for z in (-3.0, -5.6, -8.4):
        k.lamp(x0+1.15, 1.45, z, (.42, .50, .70), .25)
    k.put('stool_arcade', x0+1.05, 0, -2.55-5*.98, 0, tint=rgb(150, 26, 40))
    # ---- the back wall: two to sit in, two more to stand at, the booth, the cove, a door
    for i, x in enumerate((-2.95, -3.98)):
        z = zb+1.02
        k.put('racer', x, 0, z)
        k.solid(x-.39, z-.9, x+.39, z-.10, 0, 1.7)
        k.solid(x-.30, z+.02, x+.30, z+.95, 0, .9)
        with k.at(x, 0, z):
            k.mark(f'tube_road{i}', 0, things_c.RACE[0], things_c.RACE[1])
            if i:
                k.seat('bench', 0, .30, 180, 'ActSit', -.03, way=(0, 1.30))
    k.use('lt_road', -2.95, .9, zb+1.9, 1.15)
    k.lamp(-3.45, 1.35, zb+1.15, (.50, .34, .30), .25, (0, 0, 1), -.3, .6)
    for i, (n, c) in enumerate((('alley', rgb(150, 40, 40)), ('clipper', rgb(40, 100, 170)), ('gull', rgb(210, 200, 180)))):
        j = counts.get(n, 0)
        counts[n] = j+1
        cab(k, n, -5.2-i*.92, zb+.42, 0, c, f'anim_{n}{j}', i != 2, 'ActLean' if i else 'ActBrowse')
    booth(k, zb)
    k.mark('keeper_woman', 0, 0, 0)
    with k.against('back'):                                 # everything here in the back wall's frame: x as seen from the front
        cove(k, 3.75)
        plain_door(k, 6.05, (G, rgb(96, 60, 110)), .80, 2.0, word='staff_c', frame_m=(G, rgb(40, 34, 60)))
        vending(k, 7.35)
        frame(k, 'keenest', 8.45, 1.50, .52, .69, (G, rgb(30, 28, 34)))
    # ---- coppers: an island, five a side
    ix, iz = -3.55, -5.75
    k.box(ix-.36, 1.44, iz-1.42, ix+.36, 2.30, iz+1.42, (G, rgb(150, 26, 40), SHINY), 'd')
    for t, q in ((90, 1.42), (-90, 1.42)):
        with k.at(ix, 0, iz, turn=t):
            for j in (-1, 0, 1):
                glow(k, 'penny_top', j*.94-.44, 1.93, j*.94+.44, 2.26, .365, .13)
    for t in (0, 180):
        with k.at(ix, 0, iz, turn=t):
            glow(k, 'penny_top', -.33, 1.95, .33, 2.25, 1.425, .13)
    for y in (1.915, 2.29):
        for t in (90, -90):
            with k.at(ix, y, iz, turn=t):
                for j in (-.6, .6):
                    k.put('bulbs', j, 0, .366)
    cases = [rgb(196, 40, 50), rgb(40, 80, 170), rgb(230, 170, 50), rgb(40, 130, 100), rgb(130, 50, 150)]
    for i in range(5):
        for sd in (-1, 1):
            z = iz+(i-2)*.57
            play = sd > 0 and i == 3
            k.put('penny_play' if play else f'penny{(i+(sd > 0)) % 3}', ix+sd*.34, 0, z, 90*sd, tint=cases[(i*2+sd) % 5])
            if play:
                with k.at(ix+.34, 0, z, turn=90):
                    k.mark('penny', 0, things_c.BED, things_c.EDGE)
                k.use('lt_penny', ix+1.15, 1.05, z, .72)
            elif i in (0, 2, 4) if sd < 0 else i in (0, 1):
                k.seat('browse', ix+sd*.98, z, -90*sd, ('ActBrowse', 'ActLean', 'ActBrowse')[i % 3])
    for sd in (-1, 1):
        k.put(f'penny{(sd+1)//2}', ix, 0, iz+sd*1.74, 0 if sd > 0 else 180, tint=cases[2+sd])
        k.seat('browse', ix, iz+sd*2.40, 180 if sd > 0 else 0, 'ActBrowse')
        k.lamp(ix+sd*.95, 1.45, iz-.7*sd, (1.0, .78, .44), .25)
        k.lamp(ix+sd*.05, 1.45, iz+sd*2.35, (.70, .54, .30), .25)
        k.solid(ix-.60, iz-1.98, ix+.60, iz+1.98, 0, 1.9)
    k.put('tub', ix+.62, .73, iz+.38, 0, tint=rgb(230, 60, 60))
    k.put('tub', ix-.60, .72, iz-.2, 0, tint=rgb(60, 120, 220))
    # ---- claws
    cx, cz = 3.55, -3.85
    kinds = ['plush_crab', 'plush_squid', 'plush_gull', 'plush_whale']
    for i, (dx, dz, t) in enumerate(((-.42, .42, 0), (.42, .42, 0), (-.42, -.42, 180), (.42, -.42, 180))):
        with k.at(cx+dx, 0, cz+dz, turn=t):
            k.put('crane', 0, 0, 0, tint=[rgb(230, 70, 130), rgb(60, 90, 200), rgb(240, 170, 50), rgb(80, 170, 120)][i])
            pile(k, rnd, kinds, 22 if i < 2 else 14)
            if i % 3 == 0:
                k.seat('browse', 0, .82, 180, 'ActLean' if i else 'ActBrowse')
        k.solid(cx+dx-.42, cz+dz-.42, cx+dx+.42, cz+dz+.42, 0, 1.95)
    k.lamp(cx, 1.60, cz+.98, (.95, .62, .80), .25, (0, -.3, 1), -.4, .5)
    k.lamp(cx, 1.60, cz-.98, (.95, .62, .80), .25, (0, -.3, -1), -.4, .5)
    puck(k, 3.55, -7.55)
    # ---- the right wall: for those over eighteen
    for i in range(8):
        z = -2.95-i*.86
        with k.at(x1-.30, 0, z, turn=-90):
            k.put(f'fruit_c{(0, 1, 3, 2, 0, 1, 2, 0)[i]}', 0, 0, 0)
            k.solid(-.33, -.3, .33, .36, 0, 1.86)
            k.put('stool_arcade', 0, 0, .84, 0, tint=[rgb(120, 20, 30), rgb(26, 26, 32)][i % 2])
            if i == 2:
                for j in range(3):
                    k.mark(f'reel{j}', -.1562+j*.1562, 1.218, .2635)
                k.use('fruit', 0, 1.1, 1.0, .85)
            else:
                k.drum(0, .84, .19, 0, .66)
                if i in (0, 3, 4, 6):
                    k.seat('bar', 0, .84, 180, 'ActSit', .21, way=(0, 1.32))
    for z in (-3.4, -5.6, -7.8):
        k.lamp(x1-1.1, 1.50, z, (.86, .52, .32), .25)
    with k.at(6.95, h, -2.55):
        for x in (-.5, .5):
            k.tube([(x, 0, 0), (x, -.62, 0)], .006, 'chrome', 5)
        k.box(-.62, -1.12, -.02, .62, -.60, .02, (G, rgb(30, 26, 34)), '')
        for t in (0, 180):
            with k.at(0, 0, 0, turn=t):
                glow(k, 'over18', -.60, -1.10, .60, -.62, .021, .10)
    for x, z in ((6.35, -2.45), (6.35, -4.2)):              # a rope one could step over
        k.lathe([(.15, 0), (.15, .02), (.03, .04), (.022, .06), (.022, .92), (.04, .95), (0, .99)], 12, BRASS, (x, 0, z), cap=False)
        k.drum(x, z, .13, 0, .95)
    k.tube([(6.35, .90, -2.45), (6.35, .74, -2.95), (6.35, .70, -3.32), (6.35, .74, -3.7), (6.35, .90, -4.2)], .020, ('cloth', rgb(140, 16, 40)), 7)
    k.solid(6.30, -4.2, 6.40, -2.45, .5, .95)
    photo_booth(k, -8.15, -1.28)
    tug(k, 8.0, -1.28)
    # ---- what else there is: notices, bins, ashtrays, people who only watch
    for x, z in ((1.9, -2.6), (-1.35, -8.8)):
        k.lathe([(.13, 0), (.13, .02), (.115, .04), (.115, .62), (.13, .64), (.13, .67), (.10, .655), (0, .65)], 14, 'chrome', (x, 0, z), cap=False)
        k.drum(x, z, .12, 0, .66)
    k.lathe([(.17, 0), (.19, .02), (.21, .60), (.22, .62), (.20, .62), (.19, .1), (0, .1)], 14, (G, rgb(40, 90, 70)), (-6.15, 0, -1.55), cap=False)
    k.drum(-6.15, -1.55, .2, 0, .62)
    with k.against('front'):                                # by the way out, seen from inside
        frame(k, 'hours_tide', 3.05, 1.62, .34, .40, (G, rgb(210, 170, 70), SHINY), z=.0)
        frame(k, 'lost_c', -3.05, 1.60, .32, .42, (G, rgb(40, 40, 50)), z=.0)
    k.seat('queue', .55, zb+2.75, 180, 'ActWait')
    k.seat('queue', -.75, zb+3.15, 170, 'ActListen')
    k.seat('stand', -5.9, -3.7, 60, 'ActTalk', table=7)
    k.seat('stand', -5.35, -3.2, -130, 'ActLaugh', table=7)
    k.seat('stand', 1.1, -4.2, 200, 'ActStand')
    k.seat('stand', -6.2, -8.0, 150, 'ActLookUp')
    k.seat('queue', .1, zb+3.6, 185, 'ActWait')
    k.seat('stand', 5.45, -5.6, -30, 'ActPhone')
    k.lamp(3.75, 1.6, zb+1.5, (.70, .62, .42), .25, (0, 0, 1), -.3, .5)


def span(name, *lies):
    """How far a model reaches from its foot when it lies like this: (least, most), x y z."""
    q = RoomKit(None, 1)
    room_things.THINGS[name][0](q)
    q.put(name, 0, 0, 0, *lies)
    p = np.concatenate([a[0] for a in q.parts])@q.copies[-1][1]
    return p.min(0), p.max(0)


def pile(k, rnd, kinds, n):
    """Animals on animals, as deep as they came out of the box."""
    spots = []
    for i in range(n):
        for _ in range(60):
            x, z = rnd.uniform(-.30, .30), rnd.uniform(-.30, .30)
            if x < -.10 and z > .08:                        # the shaft they come out of, if they come out
                continue
            y = 0.
            for a, b, c in spots:
                q = math.hypot(a-x, b-z)
                if q < .15:
                    y = max(y, c+.10*(1-q/.30))
            if y < .22:
                break
        else:
            continue
        spots.append((x, z, y))
        c = rnd.choice((rgb(150, 90, 210), rgb(80, 150, 230), rgb(240, 130, 170), rgb(90, 190, 170), rgb(250, 180, 70)))
        name, lies = rnd.choice(kinds), (rnd.uniform(-70, 70), rnd.uniform(-28, 28), rnd.uniform(-30, 30), rnd.uniform(.88, 1.05))
        lo, hi = span(name, *lies)                          # with nose and tail inside the glass
        k.put(name, float(np.clip(x, -.376-lo[0], .376-hi[0])), .745+y, float(np.clip(z, -.376-lo[2], .376-hi[2])), *lies, tint=c)


def booth(k, zb):
    """CHANGE: glass, a lamp too bright, somebody who has heard every question."""
    z1, w = zb+1.55, 1.35
    panel, red = (G, rgb(180, 30, 50), SHINY), (G, rgb(250, 206, 70), SHINY)
    for x in (-w, w):
        s = 1 if x > 0 else -1
        k.box(x-.05, 0, zb, x+.05, 2.55, z1, panel, 'bd')
        k.box(x+s*.05-.004, .10, zb+.1, x+s*.05+.008, 2.4, z1-.1, ('chrome', rgb(200, 200, 214)), 'l' if s > 0 else 'r')
    k.box(-w, 0, z1-.10, w, .98, z1, panel, 'db')
    k.boxes([(-w+.10+i*.51, .16, z1, -w+.10+i*.51+.42, .84, z1+.012) for i in range(5)], red, 'b')
    k.boxes([(-w+.13+i*.51, .19, z1+.012, -w+.10+i*.51+.39, .81, z1+.016) for i in range(5)], panel, 'b')
    k.box(-w-.02, .98, z1-.45, w+.02, 1.02, z1+.16, ('oak', rgb(120, 70, 44), SHINY), bevel=.010)
    k.box(-w, 2.10, z1-.10, w, 2.55, z1, panel, '')
    glow(k, 'change_sign', -.98, 2.145, .98, 2.51, z1+.004, .16)
    for i in (-1, 0, 1):
        if i == 0:
            continue
        k.put('bulbs', i*.62, 2.58, z1-.02)
    for x in (-.45, .45):
        k.box(x-.02, 1.02, z1-.06, x+.02, 2.10, z1-.02, 'chrome', 'ud')
    for a, b, lo in ((-w+.05, -.47, 1.02), (.47, w-.05, 1.02), (-.43, .43, 1.20)):
        k.box(a, lo, z1-.043, b, lo+.012, z1-.035, 'chrome')
    k.lathe([(.16, 0), (.15, .012), (0, .013)], 18, 'chrome', (0, 1.02, z1-.02), cap=False)
    k.floor(-w, zb, w, z1, 2.55, (G, rgb(60, 20, 36)))
    k.floor(-w+.05, zb, w-.05, z1-.1, 2.45, (G, rgb(236, 230, 214)), up=False)
    # inside: a wall of prizes, bags of coppers, a mug
    k.rect(-w+.05, 0, w-.05, 2.45, zb+.012, (G, rgb(236, 214, 150)))
    oak = ('oak', rgb(150, 100, 64))
    r = Random(3)
    for y in (1.18, 1.50, 1.82):
        k.box(-w+.08, y-.02, zb+.012, w-.08, y, zb+.24, oak, 'b')
        x = -w+.18
        while x < w-.18:
            n = r.choice(('plush_crab', 'plush_squid', 'plush_gull', 'plush_whale', 'tub', 'mug', None))
            if n:
                k.put(n, x, y, zb+.13, r.uniform(-20, 20), tint=r.choice((rgb(150, 90, 210), rgb(80, 150, 230), rgb(240, 130, 170), rgb(250, 180, 70), rgb(230, 230, 220))), scale=.92 if n.startswith('plush') else 1.)
            x += r.uniform(.17, .24)
    with k.at(0, 0, zb+.02):
        frame(k, 'booth_rules', -.82, 2.05, .20, .26, oak)
        frame(k, 'keenest', .80, 2.05, .22, .28, oak)
    for i in range(7):
        k.lathe([(.040, 0), (.052, .02), (.050, .09), (.030, .12), (.034, .14)], 9, ('cloth', rgb(196, 180, 140)), (-.95+i*.11+(.06 if i > 3 else 0), 1.02, z1-.34), cap=False)
    k.box(.32, 1.02, z1-.40, .74, 1.13, z1-.10, (G, rgb(60, 60, 68)), 'd', bevel=.01)
    k.boxes([(.35+.062*i, 1.13, z1-.37, .40+.062*i, 1.135, z1-.13) for i in range(6)], (G, rgb(160, 90, 44), SHINY), 'd')
    k.put('mug', .92, 1.02, z1-.28, 40, tint=rgb(240, 236, 226))
    k.put('ashtray', 1.10, 1.02, z1-.22, tint=rgb(120, 26, 24))
    k.box(-.62, 2.40, zb+.5, .62, 2.45, zb+.64, (G, rgb(255, 250, 236), LIT), 'u', ao=.30)
    for x in (-.4, .4):
        k.lamp(x, 2.34, zb+.62, [v*1.15 for v in TUBE_], .10)
    k.seat('serve', -.12, zb+.75, 0, 'ActStand')
    k.seat('serve', .62, zb+.72, -10, 'ActStand')
    k.solid(-w-.05, zb, w+.05, zb+.02, 0, 2.5)
    for x in (-w, w):
        k.solid(x-.05, zb, x+.05, z1, 0, 2.5)
    k.solid(-w-.02, z1-.45, w+.02, z1+.14, 0, 2.5)
    k.use('lt_change', 0, 1.2, z1+.55, 1.0)


def cove(k, x):
    """Four places at one long bed, in the back wall's frame."""
    w = 1.12
    body, brass = (G, rgb(16, 74, 84), SHINY), (G, rgb(206, 170, 70), SHINY)
    with k.at(x, 0, .02):
        k.box(-w, 0, 0, w, .10, .82, (G, rgb(20, 20, 24)), 'bd')
        k.box(-w, .10, 0, w, .72, .90, body, 'bdu')
        k.box(-w, .72, .60, w, .76, .96, brass, bevel=.008)
        for i in range(4):
            c = -w+(i+.5)*w/2
            k.box(c-.22, .20, .90, c+.22, .58, .906, (G, rgb(236, 206, 120)), 'b')
            k.picture('penny_panel', c-.21, .21, c+.21, .57, .907)
            k.box(c-.16, .60, .90, c+.16, .68, .93, 'steel', 'b', bevel=.004)
            k.box(c-.035, .765, .84, c+.035, .86, .92, 'steel', 'd', bevel=.006)
            k.box(c-.004, .862, .86, c+.004, .8625, .905, (G, rgb(10, 10, 10)), 'd')
        k.box(-w, .72, 0, w, .80, .62, (G, rgb(190, 194, 200), SHINY), 'bd')
        k.box(-w, .80, 0, w, .87, .34, (G, rgb(200, 204, 210), SHINY), 'bd')
        things_c.coins(k, .018, 330, -w+.03, w-.03, .345, .625, .80, 31, 7, .3)
        things_c.coins(k, .018, 110, -w+.03, w-.03, .235, .338, .87, 32, 7, .25)
        k.rect(-w, .87, w, 1.62, .23, (G, rgb(30, 80, 110)))
        for i in range(5):                                  # stalactites and a lantern each
            c = -w+(i+.5)*2*w/5
            k.lathe([(.0, -.26-.05*(i % 2)), (.05, -.10), (.11, 0)], 7, 'slate', (c, 1.62, .26), cap=False)
        for i in range(4):
            c = -w+(i+.5)*w/2
            k.lathe([(.02, 0), (.028, .02), (.028, .06), (.01, .085)], 9, (G, rgb(255, 190, 90), LIT), (c, 1.30, .30), ao=.4, cap=False)
        for s in (-1, 1):
            k.box(s*w-.03, .72, 0, s*w+.03, 1.62, .92, body, 'b', bevel=.008)
        k.box(-w-.03, 1.62, 0, w+.03, 2.06, .86, body, 'b', bevel=.012)
        glow(k, 'cove_top', -w+.03, 1.66, w-.03, 2.03, .862, .15)
        k.box(-w, 1.605, .80, w, 1.62, .86, brass)
        k.solid(-w-.03, -.02, w+.03, .96, 0, 2.0)
        for i in (0, 1, 3):
            k.seat('browse', -w+(i+.5)*w/2, 1.26, 180, 'ActBrowse' if i else 'ActLean')
        k.lamp(0, 1.45, .55, (.55, .75, .70), .25)


def vending(k, x):
    with k.at(x, 0, .02):
        k.box(-.44, 0, 0, .44, 1.84, .72, (G, rgb(150, 16, 34), SHINY), 'b', bevel=.015)
        glow(k, 'orbit_vend', -.40, .42, .28, 1.78, .722, .16)
        k.box(.30, .70, .72, .42, 1.66, .728, (G, rgb(30, 28, 32)), 'b')
        for i in range(5):
            k.box(.325, 1.12+i*.085, .728, .395, 1.18+i*.085, .736, (G, [rgb(220, 40, 40), rgb(240, 160, 40), rgb(80, 180, 90), rgb(220, 220, 220), rgb(60, 60, 200)][i], LIT), 'b', ao=.08)
        k.box(-.34, .14, .72, .22, .32, .735, (G, rgb(24, 22, 26)), 'b', bevel=.006)
        k.solid(-.45, -.02, .45, .74, 0, 1.84)
        k.seat('queue', 0, 1.12, 180, 'ActWait')
        k.lamp(0, 1.2, .95, (.62, .22, .22), .22, (0, 0, 1), -.2, .5)


def puck(k, x, z):
    """A table of air; the puck is under the crane, as always."""
    blue, dark = (G, rgb(30, 60, 160), SHINY), (G, rgb(24, 24, 30))
    with k.at(x, 0, z):
        k.box(-.62, .62, -1.14, .62, .80, 1.14, blue, '', bevel=.03)
        k.lying('puck_top', -.54, -1.06, .54, 1.06, .8015, flags=SHINY)
        k.boxes([(-.60, .80, -1.12, -.545, .845, 1.12), (.545, .80, -1.12, .60, .845, 1.12), (-.545, .80, -1.12, .545, .845, -1.06), (-.545, .80, 1.06, .545, .845, 1.12)], (G, rgb(230, 230, 236), SHINY), 'd')
        for s in (-1, 1):
            k.box(-.16, .795, s*1.09-.031, .16, .835, s*1.09+.031, dark)
            k.box(-.40, .0, s*.72-.20, .40, .62, s*.72+.20, dark, 'ud', bevel=.02)
            k.lathe([(.055, 0), (.055, .012), (.022, .018), (.020, .05), (.026, .062), (0, .066)], 14, (G, rgb(230, 50, 50) if s > 0 else rgb(250, 200, 60), SHINY), (.16*s, .802, .78*s), cap=False)
        for x_ in (-.48, .48):                              # a frame with a lamp and the score
            k.box(x_*1.27-.03, .70, -.03, x_*1.27+.03, 2.05, .03, 'chrome', 'd')
        k.box(-.64, 1.98, -.09, .64, 2.18, .09, blue, '', bevel=.012)
        k.box(-.58, 1.965, -.06, .58, 1.98, .06, (G, rgb(240, 246, 255), LIT), 'u', ao=.35)
        for t in (0, 180):
            with k.at(0, 0, 0, turn=t):
                for i, q in enumerate(((-.34, 7), (.34, 4))):
                    k.box(q[0]-.10, 2.01, .09, q[0]+.10, 2.15, .092, dark, 'b')
                    seg(k, q[0], 2.03, .0935, .10, q[1], RED)
        k.solid(-.62, -1.14, .62, 1.14, 0, .84)
        k.seat('stand', -.1, 1.52, 180, 'ActWait', table=8)
        k.seat('stand', .1, -1.52, 0, 'ActLaugh', table=8)
        k.lamp(0, 1.90, 0, [v*.95 for v in TUBE_], .12, (0, -1, 0), .0, .6)


def seg(k, x, y, z, h, n, c):
    """A figure of seven strokes."""
    on = ('abcdef', 'bc', 'abged', 'abgcd', 'fgbc', 'afgcd', 'afgedc', 'abc', 'abcdefg', 'abcdfg')[n]
    w, t = h*.5, h*.10
    b = dict(a=(-w/2, h-t, w/2, h), d=(-w/2, 0, w/2, t), g=(-w/2, h/2-t/2, w/2, h/2+t/2), b=(w/2-t, h/2, w/2, h), c=(w/2-t, 0, w/2, h/2), f=(-w/2, h/2, -w/2+t, h), e=(-w/2, 0, -w/2+t, h/2))
    k.boxes([(x+b[q][0], y+b[q][1], z, x+b[q][2], y+b[q][3], z+.001) for q in on], (G, c, LIT), 'budlr', ao=.35)


def photo_booth(k, x, z):
    """Four poses while you blink. The curtain is a little open, nobody is in it."""
    red, cream = (G, rgb(214, 44, 56), SHINY), (G, rgb(240, 232, 212), SHINY)
    with k.at(x, 0, z):
        k.box(-.92, 0, -.42, .92, .10, .42, (G, rgb(30, 28, 32)), 'd')
        k.box(-.92, 1.86, -.42, .92, 2.06, .42, red, 'd', bevel=.012)
        k.box(-.92, .10, -.42, .92, 1.86, -.38, cream, 'ud')
        k.box(-.92, .10, -.42, -.88, 1.86, .42, cream, 'ud')
        k.box(.02, .10, -.38, .92, 1.86, .42, cream, 'udb')
        glow(k, 'photo_side', .08, .98, .88, 1.78, .4215, .09)
        k.box(.14, .30, .42, .34, .74, .432, (G, rgb(60, 58, 66)), 'b', bevel=.004)
        k.box(.18, .34, .432, .30, .54, .434, (G, rgb(12, 12, 14)), 'b')
        k.box(.50, .40, .42, .82, .84, .43, 'steel', 'b', bevel=.004)
        for s in (0, 180):
            with k.at(0, 0, 0, turn=s):
                k.box(-.80, 1.90, .42, .80, 2.02, .426, (G, rgb(255, 240, 200), LIT), 'b', ao=.12)
        with k.at(.92, 0, 0, turn=90):                      # its end towards the room
            k.picture('photo_side', -.40, .94, .40, 1.74, .002)
        # the curtain, in folds
        q = np.linspace(-.56, .02, 25)
        g = np.array([[(a, y, .39+.022*math.sin(a*70)+.004*math.sin(y*5)) for y in (.50, 1.86)] for a in q])
        k.sheet(g, ('cloth', rgb(40, 60, 130)), two=True)
        k.tube([(-.90, 1.80, .39), (.02, 1.80, .39)], .008, 'chrome', 6)
        k.lathe([(.14, .52), (.15, .53), (.15, .555), (0, .56)], 16, (G, rgb(40, 40, 46), SHINY), (-.50, 0, -.06), cap=False)
        k.lathe([(.022, .10), (.022, .52)], 9, 'chrome', (-.50, 0, -.06), cap=False)
        k.rect(-.88, .10, .02, 1.86, -.378, ('cloth', rgb(214, 120, 40)))
        k.floor(-.88, -.38, .02, .42, .102, 'rubber')
        k.solid(-.92, -.42, .92, .42, 0, 2.0)


def tug(k, x, z):
    """The good ship NIPPER: twenty pence, two minutes, no lifebelts."""
    red, white, blue = (G, rgb(206, 40, 44), SHINY), (G, rgb(240, 238, 230), SHINY), (G, rgb(40, 90, 170), SHINY)
    with k.at(x, 0, z, turn=-24):
        k.box(-.34, 0, -.62, .34, .16, .62, (G, rgb(250, 200, 60), SHINY), 'd', bevel=.03)
        k.lathe([(.09, .16), (.07, .20), (.07, .34)], 12, 'steel', cap=False)
        n = 21                                              # a round little hull
        rows = [(.36, .10, .34), (.42, .22, .50), (.54, .27, .60), (.66, .29, .64), (.70, .29, .64)]
        g = np.array([[(b*math.copysign(abs(math.sin(a))**.8, math.sin(a)), y, l*math.copysign(abs(math.cos(a))**.72, math.cos(a))+(.06*(y-.36)/.3 if math.cos(a) > 0 else 0)) for y, b, l in rows] for a in np.linspace(0, math.tau, n)])
        k.sheet(g[:, :3], blue, around=True, flip=False)
        k.sheet(g[:, 2:], red, around=True, flip=False)
        k.poly([(p[0]*.96, .60, p[2]*.96) for p in g[:-1, 3]][::1], ('oak', rgb(200, 150, 90)))
        k.sheet(np.stack([g[:, 4]*(.96, 1, .96)-(0, .10, 0), g[:, 4]], 1), white, around=True, two=True)
        k.box(-.17, .60, .06, .17, .94, .34, white, 'd', bevel=.02)
        k.box(-.20, .94, .02, .20, .98, .38, red, bevel=.012)
        k.boxes([(-.12, .72, .34, -.02, .86, .345), (.02, .72, .34, .12, .86, .345)], (G, rgb(20, 40, 60), SHINY), 'b')
        k.lathe([(.055, .98), (.055, 1.16), (.065, 1.17), (.065, 1.20), (.045, 1.20)], 12, (G, rgb(250, 200, 60), SHINY), (0, 0, .20), cap=False)
        k.box(-.15, .62, -.36, .15, .76, -.14, ('cloth', rgb(40, 40, 46), SHINY), 'd', bevel=.02)
        k.box(-.15, .76, -.40, .15, 1.0, -.34, ('cloth', rgb(40, 40, 46), SHINY), 'd', bevel=.02)
        with k.at(0, .84, -.03, tilt=60):
            k.lathe([(.075, -.007), (.082, 0), (.075, .007), (.068, 0), (.075, -.007)], 14, (G, rgb(20, 20, 24)), cap=False, sharp=95)
        k.solid(-.34, -.66, .34, .70, 0, 1.0)
    k.box(x+.55, 0, z-.40, x+.80, 1.05, z-.18, (G, rgb(250, 200, 60), SHINY), 'd', bevel=.012)
    k.box(x+.60, .72, z-.18, x+.75, .96, z-.172, 'steel', 'b')
    k.solid(x+.55, z-.40, x+.80, z-.18, 0, 1.05)


# ==================================================================================================== the launderette
ORANGE, BROWN, BUTTER = rgb(232, 106, 30), rgb(92, 52, 30), rgb(240, 222, 176)
WASHERS = 9


def tubes(k, x, y, z, turn=0., power=1.5):
    """A pair of tubes in a tray under a ceiling; two lamps along them."""
    with k.at(x, y, z, turn=turn):
        k.put('tube_light', 0, 0, 0)
        for s in (-.34, .34):
            k.lamp(s, -.13, 0, [v*power*.5 for v in TUBE_], .10)


def amber(k):
    """Amber: orange plastic, warm lint, seven drums. The washers along the window's side, the dryers at the back."""
    s, rnd = k.site, Random(4)
    w, d = s.w, s.d
    h = min(s.h, 2.85)
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    k.marks.update(eye=(0., 1.5, -d*.45), name='Amber', height=h)
    k.mark('keeper_oldwoman', 0, 0, 0)
    k.mark('steam', 0, 0, 0)
    dx = float(np.clip(s.door, x0+.62, x1-.62))
    side = 1 if dx < 0 else -1                              # where the window and the washers are
    door = hole(dx-.50, 0, dx+.50, 2.30)
    wa, wb = (dx+.72, min(x1-.10, s.right-.22)) if side > 0 else (max(x0+.10, s.left+.22), dx-.72)
    show = hole(wa, .48, wb, 2.58)
    alu = ('alu', rgb(200, 200, 204), SHINY)
    front_wall(k, [door, show], ('stucco', rgb(226, 214, 190)))
    with k.of(group=FRONT):
        c = (s.left+s.right)/2
        fw = min(6.4, s.right-s.left-.3)
        f0, f1 = 2.80, 2.80+fw*92/1024+.06
        k.box(s.left, f0, 0, s.right, f1, .14, (G, rgb(246, 236, 210), SHINY), 'b', bevel=.01)
        glow(k, 'amber_fascia', c-fw/2, f0+.03, c+fw/2, f1-.03, .142, .085)
        k.box(s.left, f1, 0, s.right, f1+.05, .19, alu, 'b')
        k.box(s.left, f0-.05, 0, s.right, f0, .19, alu, 'b')
        if s.head-f1 > .4:                                  # where the lint goes: louvres, two pipes that breathe, what they have left on the wall
            y0, y1 = f1+.14, min(s.head-.12, f1+.62)
            for a, b in ((s.left+.3, c-1.0), (c+1.0, s.right-.3)):
                k.box(a, y0, 0, b, y1, .02, (G, rgb(120, 116, 108)), 'b')
                k.boxes([(a+.03, y0+.03+.075*i, .02, b-.03, y0+.075+.075*i, .035) for i in range(int((y1-y0-.05)/.075))], (G, rgb(206, 198, 180)), 'b')
            for x in (c-.45, c+.45):
                with k.at(x, (y0+y1)/2, 0, tilt=90):
                    k.lathe([(.13, 0), (.13, .22), (.11, .22), (.10, .10), (0, .10)], 16, ('alu', rgb(170, 170, 172)), cap=False)
                k.box(x-.10, f1+.055, .001, x+.10, (y0+y1)/2-.12, .003, ('stucco', rgb(150, 138, 118)), 'budlr')
        n = int((s.right-s.left)/.152)                      # brown tiles below, one or two gone
        q = [(s.left+(s.right-s.left)*i/n+.0015, -.02+.152*j, 0, s.left+(s.right-s.left)*(i+1)/n-.0015, .1305+.152*j, .012) for i in range(n) for j in range(3)
             if not (dx-.62 < s.left+(s.right-s.left)*(i+.5)/n < dx+.62) and (i*7+j*3) % 41]
        k.boxes(q, (G, BROWN, SHINY), 'b')
        k.box(s.left, s.foot, 0, s.right, -.02, .012, ('concrete', rgb(150, 146, 140)), 'b')
        for x, a in ((s.left+.03, 0), (s.right-.03, 0)):
            k.box(x-.05, .44, 0, x+.05, f0-.05, .02, (G, ORANGE, SHINY), 'b')
        k.lamp(c-1.8, 3.1, .85, (.7, .58, .4), .3)
        k.lamp(c+1.8, 3.1, .85, (.7, .58, .4), .3)
    door_frame(k, door, alu, step='concrete')
    steps_out(k, door, 'concrete')
    glazed(k, show, alu, cols=3, z=-.12, bar=.04, rim=.05, sill='concrete', board=(G, rgb(240, 232, 212), SHINY), clear=.82)
    door_leaf(k, door, alu, glass=(.42, 2.12), left=side > 0, panels=1, knob='chrome')
    k.use('door', dx, 1.0, -.4)
    with k.at((wa+wb)/2, 0, -.135):                         # on the inside of the glass: posters, their backs to us
        a = (wb-wa)/2
        for x, n, ww, hh, y in ((-a+.38, 'poster_wash', .40, .545, 1.62), (a-.42, 'service_c', .56, .28, 1.92)):
            k.picture(n, x-ww/2, y-hh/2, x+ww/2, y+hh/2, 0)
            with k.at(x, 0, -.002, turn=180):
                k.rect(-ww/2, y-hh/2, ww/2, y+hh/2, 0, ('stucco', rgb(232, 226, 212)))
    # ---- the shell
    with k.papered('lino_amber', 1.22, shiny=True):
        k.floor(x0, zb, x1, zf, 0, None)
    cream, wall = (G, rgb(236, 226, 200)), ('stucco', rgb(238, 226, 196))
    tile = (.605, .605)
    k.floor(x0, zb, x1, zf, h, ('stucco', rgb(226, 222, 208)), up=False)
    for i in range(1, int(w/tile[0])+1):
        k.box(x0+i*tile[0]-.012, h-.006, zb, x0+i*tile[0]+.012, h, zf, (G, rgb(240, 238, 230)), 'ufb')
    for i in range(1, int(d/tile[1])+1):
        k.box(x0, h-.006, zf-i*tile[1]-.012, x1, h, zf-i*tile[1]+.012, (G, rgb(240, 238, 230)), 'ulr')
    for i, j, c in ((2, 4, rgb(196, 170, 120)), (6, 9, rgb(206, 186, 140)), (3, 12, rgb(188, 160, 110))):          # tiles that know about the bath upstairs
        k.floor(x0+i*tile[0]+.012, zf-(j+1)*tile[1]+.012, x0+(i+1)*tile[0]-.012, zf-j*tile[1]-.012, h-.002, ('stucco', c), up=False)
    for sd, long in (('left', d), ('right', d), ('back', w)):
        with k.against(sd):
            k.plate([(-long/2, 0), (long/2, 0), (long/2, h), (-long/2, h)], [], -.2, 0, wall)
            skirting(k, long, (G, BROWN), .12)
            k.box(-long/2, .12, 0, long/2, 1.02, .004, (G, rgb(222, 164, 84), SHINY), 'budlr')
            k.box(-long/2, 1.02, 0, long/2, 1.05, .012, (G, BROWN, SHINY), 'b')
    with k.against('front'):
        k.plate([(-w/2, 0), (w/2, 0), (w/2, h), (-w/2, h)], [hole(-q.hi[0], q.lo[1], -q.lo[0], q.hi[1]) for q in (door, show)], -.12, 0, wall)
        skirting(k, w, (G, BROWN), .12, [(-dx-.55, -dx+.55)])

    # ---- the washers, on a kerb of tile; behind them a splashback, a shelf, pipes
    wash = 'right' if side > 0 else 'left'
    talk = 'left' if side > 0 else 'right'
    pitch = .745
    first = -1.22 if d > 8.6 else -1.0
    n = min(WASHERS, int((d-3.2)/pitch))
    kinds = ['run', 'load', 'run', 'lara', 'open', 'run', 'still', 'load', 'still'][:n]
    with k.against(wash):
        def along(z):
            return (z-(zf+zb)/2) if side > 0 else -(z-(zf+zb)/2)
        a, b = sorted((along(first+.42), along(first-(n-1)*pitch-.42)))
        k.box(a, 0, 0, b, .10, .90, ('faience', rgb(200, 170, 130)), 'bd', bevel=.008)
        m = int((b-a)/.151)
        k.boxes([(a+(b-a)*i/m+.002, 1.30+.151*j, 0, a+(b-a)*(i+1)/m-.002, 1.449+.151*j, .010) for i in range(m) for j in range(4)], (G, BUTTER, SHINY), 'b')
        k.boxes([(a, 1.92+.10*i, .0, b, 2.00+.10*i, .006) for i in range(3)], (G, ORANGE), 'b')
        k.boxes([(a, 2.00, .0, b, 2.02, .006), (a, 2.10, 0, b, 2.12, .006)], (G, rgb(240, 160, 50)), 'b')
        k.tube([(a, 1.255, .05), (b, 1.255, .05)], .022, 'copper', 8)
        k.tube([(a, 1.205, .05), (b, 1.205, .05)], .016, ('steel', rgb(170, 172, 176)), 7)
        for i, kind in enumerate(kinds):
            x = along(first-i*pitch)
            with k.at(x, .10, .86):
                k.put('washer', 0, 0, 0)
                k.tube([(.12, 1.10, -.60), (.12, 1.155, -.76), (.12, 1.155, -.81)], .012, ('rubber', rgb(120, 120, 120)), 6)
                if kind in ('run', 'load', 'still'):
                    k.put('washer_shut', 0, things_c.DOOR[0], 0)
                if kind == 'load':
                    k.put('wash_load', 0, things_c.DOOR[0], 0, tint=rgb(70, 90, 150))
                if kind == 'still':
                    k.put('wash_load', 0, things_c.DOOR[0], 0, roll=30, tint=rgb(120, 50, 60))
                if kind == 'open':
                    with k.at(-.225, things_c.DOOR[0], .008, turn=-118):
                        k.put('washer_door', 0, 0, 0)
                if kind == 'run':
                    k.mark(f'wash{kinds[:i].count("run")}', 0, things_c.DOOR[0], 0)
                if kind == 'lara':
                    k.mark('wash_hers', 0, things_c.DOOR[0], 0)
                    k.use('wash_put', 0, 1.0, .75, .62)
                if kind == 'open':
                    k.use('wash_feel', 0, 1.0, .75, .62)
            k.solid(x-pitch/2, 0, x+pitch/2, .93, 0, 1.27)
            if kind in ('run', 'still'):
                k.seat('browse', x+.05, 1.34, 180, ('ActWait', 'ActBrowse', 'ActLean')[i % 3])
        shelf(k, a, b, 1.90, (G, rgb(230, 226, 214)), .20, .022)
        q = a+.15
        while q < b-.2:
            o = rnd.choice(('powder', 'folded', 'bottle_c', None, None, 'powder'))
            if o == 'bottle_c':
                k.put('sauce', q, 1.90, .10, 0, tint=rnd.choice((rgb(140, 190, 230), rgb(240, 240, 236), rgb(90, 160, 110))))
            elif o:
                k.put(o, q+.06, 1.90, .11, rnd.uniform(-16, 16), tint=rnd.choice((rgb(230, 150, 120), rgb(140, 170, 200), rgb(190, 200, 150))), scale=.8 if o == 'folded' else 1.)
            q += rnd.uniform(.26, .55)
        sk = along(first-(n-1)*pitch-1.02)                  # a sink for what must not go in a machine, a mop that lives in it
        china = (G, rgb(232, 230, 220), SHINY)
        k.boxes([(sk-.30, .52, .06, sk+.30, .56, .54), (sk-.30, .56, .06, sk-.25, .84, .54), (sk+.25, .56, .06, sk+.30, .84, .54), (sk-.25, .56, .06, sk+.25, .84, .10), (sk-.25, .56, .49, sk+.25, .84, .54)], china)
        for q in (-.24, .24):
            k.box(sk+q-.05, 0, .10, sk+q+.05, .52, .48, ('brick_red', rgb(230, 210, 200)), 'ud')
        k.tube([(sk, 1.22, .0), (sk, 1.22, .10), (sk, 1.14, .14)], .012, BRASS, 7)
        k.solid(sk-.31, 0, sk+.31, .56, 0, .86)
        k.tube([(sk+.12, .60, .30), (sk+.20, 1.55, .04)], .012, ('oak', rgb(190, 150, 96)), 7)
        k.lathe([(.0, .56), (.10, .57), (.085, .66), (.02, .70)], 10, ('cloth', rgb(190, 186, 170)), (sk+.11, 0, .30), cap=False)
        for x, nm, ww in ((a+.9, 'wash_steps', .44), (b-.9, 'wash_rules', .32)):
            frame(k, nm, x, 2.42, ww, ww*(208/256 if nm == 'wash_steps' else 208/176)*.9, (G, rgb(230, 230, 226)), z=.0, border=.014)

    # ---- the dryers, two rows in the back wall; the lower left one is having a rest
    nd = max(3, min(4, int((w-2.35)/.75)))
    dw = nd*.75
    dc = side*(w/2-dw/2-.02)
    with k.at(dc, 0, zb+.70):
        k.box(-dw/2-.02, 0, -.70, dw/2+.02, .10, -.02, (G, BROWN), 'bd')
        k.box(-dw/2-.02, 1.80, -.70, dw/2+.02, h, 0, (G, rgb(228, 220, 198)), 'b')
        k.box(-dw/2, .10, -.70, dw/2, 1.80, -.62, (G, rgb(60, 60, 62)), 'bdlr')
        for s_ in (-1, 1):
            k.box(s_*(dw/2+.01)-.012, 0, -.70, s_*(dw/2+.01)+.012, h, .005, (G, rgb(228, 220, 198)), 'b')
        for i in range(3):
            k.box(-dw/2, 2.02+i*.13, 0, dw/2, 2.11+i*.13, .004, (G, (ORANGE, rgb(240, 160, 50), BROWN)[i]), 'b')
        run = 0
        for j, y in enumerate((.52, 1.37)):
            for i in range(nd):
                x = -dw/2+(i+.5)*.75
                k.put('dryer', x, y, 0)
                if (i, j) == (0 if side > 0 else nd-1, 0):
                    k.picture('out_of_order', x-.13, y-.10, x+.13, y+.09, .046)
                    k.boxes([(x-.15, y+.07, .0462, x-.09, y+.11, .0468), (x+.09, y+.07, .0462, x+.15, y+.11, .0468)], (G, rgb(214, 200, 150)), 'b')
                elif (i+j*2) % 3 != 1 and run < 3:
                    k.mark(f'dry{run}', x, y, 0)
                    run += 1
                else:
                    k.put('wash_load', x, y-.05, -.10, scale=1.35, tint=rgb(180, 150, 90) if i else rgb(90, 130, 120))
        k.solid(-dw/2-.03, -.71, dw/2+.03, .05, 0, h)
        k.seat('browse', -dw/2+.45, .62, 180, 'ActWait')
        k.seat('browse', dw/2-.5, .66, 180, 'ActBrowse')
    # ---- the hatch for service washes: a counter across the corner that is left, shelves of bags, Mrs Amber
    ca, cb = (x0, dc-dw/2-.05) if side > 0 else (dc+dw/2+.05, x1)
    cw = cb-ca
    cx = (ca+cb)/2
    form = (G, rgb(236, 150, 60), SHINY)
    k.box(ca, 0, zb+1.42, cb, .98, zb+1.52, form, 'db')
    k.boxes([(ca+.06+i*(cw-.12)/3, .14, zb+1.52, ca+.06+(i+1)*(cw-.12)/3-.05, .84, zb+1.528) for i in range(3)], (G, BUTTER, SHINY), 'b')
    k.box(ca, .98, zb+1.06, cb, 1.02, zb+1.60, (G, rgb(240, 232, 210), SHINY), bevel=.010)
    k.solid(ca, zb+1.08, cb, zb+1.58, 0, 1.02)
    with k.at(cx, 0, zb+.02):
        for i, y in enumerate((.42, 1.02, 1.62)):
            k.box(-cw/2+.04, y-.02, 0, cw/2-.04, y, .46, (G, rgb(226, 220, 204)), 'b')
            for j in range(int(cw/.42)):
                if rnd.random() < .86:
                    k.put('bag_wash', -cw/2+.28+j*(cw-.5)/max(1, int(cw/.42)-1), y, .23, rnd.uniform(-60, 60), scale=rnd.uniform(.84, 1.), tint=rnd.choice((rgb(60, 90, 160), rgb(230, 226, 214), rgb(180, 50, 50), rgb(60, 120, 90), rgb(200, 180, 140))))
        frame(k, 'calendar97', cw/2-.24, 2.24, .22, .30, (G, rgb(230, 230, 226)), z=.0, border=.004)
        k.solid(-cw/2, 0, cw/2, .48, 0, 2.)
    k.put('bag_wash', cx+.32, 1.02, zb+1.36, 20, tint=rgb(230, 226, 214), scale=.8)
    k.put('radio_c', cx-.42, 1.02, zb+1.28, 14)
    k.put('mug', cx-.10, 1.02, zb+1.24, 70, tint=rgb(250, 190, 60))
    k.seat('serve', cx-.05, zb+.84, 0, 'ActStand')
    k.seat('serve', cx+.36, zb+.80, 0, 'ActStand')
    k.seat('queue', cx+.05, zb+2.05, 180, 'ActWait')
    k.use('wash_talk', cx, 1.2, zb+1.0, 11.5)
    k.box(ca, 2.12, zb+1.44, cb, 2.46, zb+1.52, form, '', bevel=.01)
    k.picture('service_c', cx-.34, 2.13, cx+.34, 2.45, zb+1.524)

    # ---- the other wall: orange seats, what they look at, powder, change, the table for folding
    with k.against(talk):
        def lane(z):
            return -(z-(zf+zb)/2) if side > 0 else (z-(zf+zb)/2)
        z = -1.35 if d > 8.6 else -1.15
        seats = 5
        a, b = sorted((lane(z+.28), lane(z-(seats-1)*.55-.28)))
        k.box(a, .33, .22, b, .37, .30, 'steel')
        for q in (a+.15, (a+b)/2, b-.15):
            k.box(q-.03, 0, .10, q+.03, .34, .42, 'steel', 'd')
        for i in range(seats):
            q = lane(z-i*.55)
            k.put('seat_orange', q, 0, .30, 0, tint=ORANGE if i != 3 else rgb(196, 84, 30))
            k.seat('bench', q, .34, 0, ('ActSitRead', 'ActSit', 'ActSit', 'ActSitRead', 'ActSit')[i], -.02, i//2, (q, .88))
        k.solid(a, 0, b, .56, 0, .8)
        k.put('magazine2', lane(z-3*.55), .432, .30, 30)
        k.put('basket', lane(z-seats*.55-.10), 0, .36, 8)
        k.solid(lane(z-seats*.55-.10)-.28, .12, lane(z-seats*.55-.10)+.28, .60, 0, .8)
        # a sunset of stripes, painted when that was new
        for i, c in enumerate((BROWN, ORANGE, rgb(240, 160, 50), BUTTER)):
            r0, r1 = 1.02-.17*i, 1.02-.17*(i+1)+.03
            q = (a+b)/2+.55
            t = np.linspace(0, math.pi, 25)
            g = np.array([[(q+r*math.cos(v), 1.02+r*math.sin(v), .004+.001*i) for r in (r0, r1)] for v in t])
            k.sheet(g, (G, c), smooth=False)
            for sg in (1, -1):
                xa, xb = sorted((sg*r0, sg*r1))
                k.rect(q+xa, .12, q+xb, 1.02, .006+.001*i, (G, c))
        frame(k, 'notices', a+.55, 1.68, .72, .48, ('oak', rgb(150, 104, 66)), border=.025)
        k.put('clock_wall', lane(z-seats*.55-1.05), 2.32, .0, tint=ORANGE)
        zz = lane(z-seats*.55-1.05)
        for q, nm, ww, hh in ((zz, 'powder_vend', .48, .80), (zz-.62 if side < 0 else zz+.0, None, 0, 0)):
            if nm:
                k.box(q-ww/2-.03, .72, 0, q+ww/2+.03, .72+hh+.06, .22, (G, rgb(226, 220, 204), SHINY), 'b', bevel=.012)
                k.picture(nm, q-ww/2, .75, q+ww/2, .75+hh, .2215)
                k.solid(q-ww/2, 0, q+ww/2, .24, .5, 1.6)
        k.box(zz-.52-.19, .98, 0, zz-.52+.19, 1.50, .16, (G, rgb(40, 66, 104), SHINY), 'b', bevel=.01) if side < 0 else k.box(zz+.52-.19, .98, 0, zz+.52+.19, 1.50, .16, (G, rgb(40, 66, 104), SHINY), 'b', bevel=.01)
        q = zz-.52 if side < 0 else zz+.52
        k.picture('change_c', q-.18, 1.0, q+.18, 1.48, .1615)
        # the table
        t0 = lane(z-seats*.55-1.95)
        t1 = lane(zb+2.5)
        a, b = sorted((t0, t1))
        if b-a > .9:
            k.box(a, .82, .02, b, .86, .74, (G, rgb(240, 232, 210), SHINY), bevel=.008)
            k.box(a, .80, .72, b, .862, .745, (G, ORANGE, SHINY))
            for q in (a+.05, b-.05):
                for zz_ in (.08, .68):
                    k.box(q-.02, 0, zz_-.02, q+.02, .82, zz_+.02, (G, rgb(150, 152, 156)), 'ud')
            k.solid(a, 0, b, .76, 0, .86)
            q = a+.24
            while q < b-.2:
                k.put(rnd.choice(('folded', 'folded', 'bag_wash')), q, .86, .36, rnd.uniform(-14, 14), tint=rnd.choice((rgb(230, 150, 120), rgb(140, 170, 210), rgb(200, 190, 120), rgb(170, 120, 170))), scale=.86)
                q += rnd.uniform(.36, .6)
            k.seat('stand', (a+b)/2-.2, 1.06, 180, 'ActBrowse')
            k.tube([(a, 1.92, .03), ((a+b)/2, 1.82, .05), (b, 1.92, .03)], .003, (G, rgb(240, 240, 236)), 4)      # single, looking for the same
            for i in range(int((b-a)/.19)):
                q = a+.12+i*.19
                y = 1.92-.10*math.sin(math.pi*(q-a)/(b-a))
                k.put('sock_c', q, y-.005, .045, rnd.uniform(-12, 12), roll=rnd.uniform(-5, 5), tint=rnd.choice((rgb(60, 80, 150), rgb(230, 226, 214), rgb(90, 130, 90), rgb(120, 60, 120), rgb(200, 160, 60), rgb(70, 70, 76), rgb(220, 130, 150))))
            k.picture('yours', (a+b)/2-.17, 2.02, (a+b)/2+.17, 2.14, .006)
        plain = (a+b)/2
    # ---- the middle: a bench of slats, what people bring and what they forget
    bx, bz = side*.10, zf-2.95
    slat, leg = ('oak', rgb(196, 150, 96), SHINY), ('steel', rgb(120, 124, 130))
    k.boxes([(bx-.20+.105*i, .41, bz-1.05, bx-.115+.105*i, .44, bz+1.05) for i in range(4)], slat)
    for q in (-.85, .85):
        k.box(bx-.17, 0, bz+q-.02, bx+.17, .41, bz+q+.02, leg, 'd')
    k.solid(bx-.21, bz-1.06, bx+.21, bz+1.06, 0, .45)
    k.put('bag_wash', bx, .44, bz-.72, 30, tint=rgb(60, 90, 160), scale=.92)
    k.put('magazine', bx+.02, .441, bz-.18, 70)
    k.put('mug', bx-.12, .441, bz+.14, 20, tint=rgb(240, 238, 230))
    for i, q in enumerate((.42, .84)):
        k.seat('bench', bx, bz+q, -90*side*(-1 if i else 1), ('ActSitRead', 'ActSit')[i], -.02, 6, (bx-.55*side*(-1 if i else 1), bz+q))
    k.put('basket', bx+side*.30, 0, bz-1.75, 76)
    k.put('bag_wash', bx+side*.30, .53, bz-1.75, 10, tint=rgb(230, 226, 214), scale=.8)
    k.solid(bx+side*.30-.22, bz-2.05, bx+side*.30+.22, bz-1.45, 0, .8)
    # ---- underfoot, overhead
    for x, z, r in ((side*(w/2-1.35), first-1.4*pitch, .34), (side*(w/2-1.25), first-4.4*pitch, .24)):          # what the door seals let go
        a = np.linspace(0, math.tau, 15)[:-1]
        rr = [r*(1+.28*math.sin(3*t+r*9)+.12*math.sin(5*t)) for t in a]
        k.poly([(x+q*math.cos(t), .0025, z-q*.8*math.sin(t)) for q, t in zip(rr, a)], (G, rgb(96, 74, 52), SHINY))
    sx, sz = side*(w/2-1.72), first-1.9*pitch               # the yellow board that says so
    for t in (0, 180):
        with k.at(sx, 0, sz, turn=t+20):
            with k.at(0, .60, .0, tilt=16):
                k.box(-.14, -.60, .0, .14, 0, .012, (G, rgb(250, 206, 40), SHINY))
                k.boxes([(-.09, -.24, .012, .09, -.21, .013), (-.06, -.30, .012, .06, -.27, .013), (-.10, -.36, .012, .10, -.33, .013)], (G, rgb(30, 28, 30)), 'b')
    k.drum(sx, sz, .15, 0, .6)
    for i in range(3):
        for x in (-w*.24, w*.24):
            tubes(k, x, h-.006, zf-1.1-i*(d-2.0)/2.05, 90 if i < 2 else 0, 1.55)
    k.lamp(cx, 2.05, zb+.9, [v*.8 for v in WARM], .12)
    k.tube([(side*(w/2-.30), h-.20, zf-.5), (side*(w/2-.30), h-.20, zb+.72)], .10, ('alu', rgb(206, 206, 210), SHINY), 12)
    for i in range(4):
        z = zf-1.2-i*(d-2.4)/3
        k.box(side*(w/2-.30)-.115, h-.32, z-.02, side*(w/2-.30)+.115, h, z+.02, 'steel', 'u')
    if side*dx < 0:                                         # a plant that has given up, in the window
        px = wa+.35 if side > 0 else wb-.35
    k.boundary([(dx-.43, dx+.43)])
    k.tread((0, 0, zf+.35), (0, 0, zb), w/2)


# ==================================================================================================== the barber's
MAHOGANY = ('oak', rgb(104, 52, 34), SHINY)


def looking_glass(k, plane, first, copies, lamps, skip=(), keep=None):
    """What a wall of mirrors shows: the room once more on the other side of x = plane. first, copies, lamps: where the lists stood before
    the room was furnished; skip: spans of parts that are the glass itself; keep: which corners are worth it."""
    n = len(k.parts)
    for i in range(first, n):
        tag = k.tag[i]
        if any(a <= i < b for a, b in skip) or tag['group'] == FRONT:
            continue
        p, nn, m, ao, uv, tri = k.parts[i]
        if keep is not None:
            tri = tri[keep(p[tri].mean(1))]
        if not len(tri):
            continue
        used, back = np.unique(tri.ravel(), return_inverse=True)
        k.parts.append((p[used]*(-1, 1, 1)+(2*plane, 0, 0), nn[used]*(-1, 1, 1), m[used], ao[used], uv[used], back.reshape(-1, 3)[:, ::-1]))
        k.tag.append(dict(tag, group='room' if tag['group'].startswith('leaf') else tag['group'] if tag['group'] == 'glass' else 'room', dark=tag['dark']))
    f = np.diag((-1., 1., 1.))
    for name, R, o, tint, seed in k.copies[copies:]:
        if keep is not None and not keep(np.asarray(o)[None]+(0, .05, 0))[0]:
            continue
        k.copies.append((name, f@R@f, np.asarray(o)*(-1, 1, 1)+(2*plane, 0, 0), tint, seed))
    for q in k.lamps[lamps:]:
        aim = None if q.aim is None else (-q.aim[0], q.aim[1], q.aim[2])
        k.lamps.append(type(q)((2*plane-q.p[0], *q.p[1:]), tuple(v*.92 for v in q.c), q.r, aim, q.lo, q.hi, q.name))


def ballantyne(k):
    """Ballantyne: two chairs of 1931, a wall of glass, men who wait and say nothing about the Rovers."""
    s, rnd = k.site, Random(9)
    w, d = s.w, s.d
    h = min(s.h, 2.75)
    x0, x1, zf, zb = -w/2, w/2, -WALL, -WALL-d
    k.marks.update(eye=(0., 1.5, -d*.45), name='Ballantyne', height=h)
    k.mark('keeper_oldman', 0, 0, 0)
    dx = float(np.clip(s.door, x0+.62, x1-.62))
    if x1-dx < 1.35 or dx-x0 < 1.35:                        # near a corner
        pass
    else:
        dx = x1-.75 if dx > 0 else x0+.75
    side = 1 if dx < 0 else -1                              # the window's side: there hang the glasses, there stand the chairs
    door = hole(dx-.47, 0, dx+.47, 2.42)
    wa, wb = (dx+.66, x1-.12) if side > 0 else (x0+.12, dx-.66)
    show = hole(wa, .72, wb, 2.36)
    paint, cream = (G, rgb(50, 19, 22), SHINY), (G, rgb(232, 220, 190), SHINY)
    front_wall(k, [door, show], ('stucco', rgb(216, 204, 180)))
    with k.of(group=FRONT):
        c = (s.left+s.right)/2
        fw = min(5.2, s.right-s.left-.3)
        f0, f1 = 2.62, 2.62+fw*92/1024+.10
        k.box(s.left, f0-.10, 0, s.right, f0, .16, paint, 'b', bevel=.02)
        k.box(s.left, f0, 0, s.right, f1, .07, paint, 'b')
        k.picture('ball_fascia', c-fw/2, f0+.04, c+fw/2, f1-.06, .073)
        k.box(s.left, f1, 0, s.right, f1+.10, .20, paint, 'b', bevel=.03)
        if s.head-f1 > .5:
            k.box(s.left+.35, f1+.24, 0, s.right-.35, s.head-.14, .025, paint, 'b', bevel=.012)
            k.box(s.left+.45, f1+.34, .025, s.right-.45, s.head-.24, .03, (G, rgb(76, 26, 28), SHINY), 'b')
        for x in (s.left+.11, dx-.60, dx+.60, s.right-.11):
            k.box(x-.09, s.foot, 0, x+.09, f0-.10, .07, paint, 'b', bevel=.014)
            k.box(x-.055, .30, .07, x+.055, f0-.32, .078, (G, rgb(76, 26, 28), SHINY), 'b')
            k.box(x-.11, s.foot, 0, x+.11, .24, .09, paint, 'b', bevel=.014)
        a, b = min(wa, wb)-.03, max(wa, wb)+.03
        k.box(a, s.foot, 0, b, .66, .04, paint, 'b')
        m = max(2, int((b-a)/.8))
        k.boxes([(a+(b-a)*i/m+.07, .16, .04, a+(b-a)*(i+1)/m-.07, .56, .05) for i in range(m)], (G, rgb(76, 26, 28), SHINY), 'b')
        for x in (c-1.4, c+1.4):                            # two lamps on necks over the board
            k.tube([(x, f1+.10, .05), (x, f1+.26, .14), (x, f1+.26, .40), (x, f1+.14, .48)], .011, BRASS, 6)
            k.lathe([(.085, -.05), (.05, .03), (.016, .07)], 12, BRASS, (x, f1+.10, .48), cap=False)
            k.lathe([(0, -.045), (.03, -.03), (.02, .02)], 8, ('stucco', rgb(255, 214, 150), LIT), (x, f1+.10, .48), ao=.8, cap=False)
            k.lamp(x, f1+.02, .50, [v*.8 for v in WARM], .05, (0, -.8, -.6), .0, .6)
    door_frame(k, door, paint, step='slate')
    steps_out(k, door, 'slate')
    glazed(k, show, paint, cols=2, z=-.13, bar=.05, rim=.055, board=MAHOGANY, clear=.8, transoms=(1.96,))
    door_leaf(k, door, paint, glass=(1.02, 2.10), left=side > 0, panels=2)
    k.use('door', dx, 1.0, -.4)
    pole(k, dx-side*.0-(.60 if side > 0 else -.60), 1.86)

    first, copies, lamps = len(k.parts), len(k.copies), len(k.lamps)
    # ---- the shell. The wall of glass is x = plane
    plane = side*w/2
    glasses = 'right' if side > 0 else 'left'
    waits = 'left' if side > 0 else 'right'
    wall = ('stucco', rgb(222, 206, 166))
    with k.papered('lino_check', 1.32, shiny=True):
        k.floor(x0, zb, x1, zf, 0, None)
    k.floor(x0, zb, x1, zf, h, ('stucco', rgb(232, 220, 190)), up=False)
    for sd, long in ((waits, d), ('back', w)):
        with k.against(sd):
            k.plate([(-long/2, 0), (long/2, 0), (long/2, h), (-long/2, h)], [], -.2, 0, wall)
            skirting(k, long, MAHOGANY, .16)
            k.box(-long/2, .16, 0, long/2, 1.08, .006, (G, rgb(150, 176, 160), SHINY), 'budlr')
            k.box(-long/2, 1.08, 0, long/2, 1.13, .022, MAHOGANY, 'b', bevel=.006)
    with k.against('front'):
        k.plate([(-w/2, 0), (w/2, 0), (w/2, h), (-w/2, h)], [hole(-q.hi[0], q.lo[1], -q.lo[0], q.hi[1]) for q in (door, show)], -.12, 0, wall)
        skirting(k, w, MAHOGANY, .16, [(-dx-.52, -dx+.52)])
    for a, b in ((x0, x1), ):
        k.box(a, h-.07, zf-.07, b, h, zf, cream, 'b', bevel=.02)
        k.box(a, h-.07, zb, b, h, zb+.07, cream, 'b', bevel=.02)
    k.box(min(-plane, -plane+side*.07), h-.07, zb, max(-plane, -plane+side*.07), h, zf, cream, bevel=.02)
    # a half curtain in the window, on its rail, so that nobody is seen with half a head
    q = np.linspace(min(wa, wb)+.06, max(wa, wb)-.06, 110)
    g = np.array([[(a, y, -.20+.022*math.sin(a*52+math.sin(a*7))+.006*math.sin(a*17+y*3)) for y in (.80, 1.42)] for a in q])
    k.sheet(g, ('cloth', rgb(196, 188, 166)), two=True)
    k.tube([(q[0]-.04, 1.42, -.20), (q[-1]+.04, 1.42, -.20)], .009, BRASS, 7)

    # ---- the wall of glass: a marble shelf with two basins, mahogany, two mirrors
    chairs = (zf-1.62, zf-3.42) if d > 6.2 else (zf-1.45, zf-3.10)
    span = len(k.parts)
    with k.against(glasses):
        def along(z):
            return (z-(zf+zb)/2) if side > 0 else -(z-(zf+zb)/2)
        mirrors = [rect(along(z), 1.14, 1.06, 1.00) for z in chairs]
        k.plate([(-d/2, 0), (d/2, 0), (d/2, h), (-d/2, h)], mirrors, -.012, 0, wall)
        for q in mirrors:                                   # frames with an arch of gilt over them; dust and years on the glass
            k.plate(q.grown(.075), [q], 0, .035, MAHOGANY, edge=True)
            k.plate(q.grown(.012), [q.grown(-.012)], .035, .042, BRASS, edge=True)
            k.box(q.lo[0]-.12, q.hi[1]+.075, 0, q.hi[0]+.12, q.hi[1]+.12, .075, MAHOGANY, 'b', bevel=.014)
    glass_ = (span, len(k.parts))
    with k.against(glasses):
        a, b = sorted((along(chairs[0]+.86), along(chairs[1]-.86)))
        marble = (G, rgb(214, 210, 204), SHINY)
        holes = [rect(along(z), .10, .46, .30) for z in chairs]
        k.box(a, .10, 0, b, .84, .40, MAHOGANY, 'bdu')
        k.box(a, 0, 0, b, .10, .35, (G, rgb(24, 18, 18)), 'bd')
        m = 6
        k.boxes([(a+(b-a)*i/m+.03, .16, .40, a+(b-a)*(i+1)/m-.03, .60, .414) for i in range(m)]+[(a+(b-a)*i/m+.03, .64, .40, a+(b-a)*(i+1)/m-.03, .79, .414) for i in range(m)], MAHOGANY, 'b')
        for i in range(m):
            for y in (.715, .46):
                x = a+(b-a)*(i+.5)/m+(0 if y > .6 else .16 if i % 2 == 0 else -.16)
                k.box(x-.022, y-.008, .414, x+.022, y+.008, .428, BRASS, 'b', bevel=.004)
        with k.at(0, .84, .47, tilt=-90):                   # the slab, two openings, two bowls
            k.plate([(a, 0), (b, 0), (b, .47), (a, .47)], holes, 0, .035, marble, edge=True)
        k.box(a, .875, 0, b, .99, .02, marble, 'b')
        for i, q in enumerate(holes):
            cx, cz = q.c[0], .47-q.c[1]
            r0 = np.array([(cx+u*.23, cz+v*.15) for u, v in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
            r1 = np.array([(cx+u*.15, cz+v*.08) for u, v in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
            china = (G, rgb(240, 238, 230), SHINY)
            for j in range(4):
                e, f = j, (j+1) % 4
                k.poly([(r0[f][0], .872, r0[f][1]), (r0[e][0], .872, r0[e][1]), (r1[e][0], .72, r1[e][1]), (r1[f][0], .72, r1[f][1])], china)
            k.poly([(p[0], .72, p[1]) for p in r1][::-1], china)
            for t in (-.07, .07):
                k.lathe([(.016, 0), (.012, .05), (.020, .055), (.020, .068), (0, .072)], 8, 'chrome', (cx+t, .875, .055), cap=False)
            k.tube([(cx, .875, .05), (cx, .985, .05), (cx, 1.0, .09), (cx, .965, .135)], .010, 'chrome', 7)
        # what stands on it
        used = [q.c[0] for q in holes]
        x = a+.09
        while x < b-.08:
            if all(abs(x-u) > .30 for u in used):
                n = rnd.choice(('tonic0', 'tonic1', 'tonic2', 'tonic3', 'tonic1', 'jar_blue', 'brush_neck'))
                k.put(n, x, .876, rnd.uniform(.08, .15), rnd.uniform(-20, 20), tint=rgb(230, 224, 210))
            x += rnd.uniform(.10, .15)
        for u in used:
            k.put('jar_blue', u+.31, .876, .12)
            k.put('clippers', u-.33, .876, .30, 70)
            k.put('comb', u-.30, .882, .40, 20, tilt=90, tint=rgb(40, 30, 28))
            k.put('scissors', u+.30, .880, .34, 30, tilt=88)
            k.put('brush_neck', u+.40, .876, .28, 0)
            k.box(u-.26, .876, .36, u-.02, .885, .45, ('cloth', rgb(240, 238, 230)), 'd')
        for u in (a+.10, (a+b)/2, b-.10):                   # opal lamps beside the glasses
            k.box(u-.045, 1.66, 0, u+.045, 1.84, .02, BRASS, 'b', bevel=.006)
            k.tube([(u, 1.75, .02), (u, 1.72, .09), (u, 1.76, .13)], .008, BRASS, 6)
            k.lathe([(.022, 1.76), (.046, 1.775), (.062, 1.81), (.067, 1.86), (.060, 1.91), (.044, 1.95), (.022, 1.965)], 18, ('stucco', rgb(255, 218, 164), LIT), (u, 0, .13), ao=.17, cap=False)
            k.lamp(u, 1.87, .15, [v*.78 for v in WARM], .06)
        frame(k, 'prices_b', b+.36 if side < 0 else a-.36, 1.68, .36, .46, MAHOGANY)
        k.solid(a, 0, b, .47, 0, 1.0)
    # ---- the two chairs
    for i, z in enumerate(chairs):
        x = plane-side*1.42
        with k.at(x, 0, z, turn=90*side):
            k.put('barber_chair', 0, 0, 0, 0 if i == 0 else -14, tint=rgb(104, 24, 26))
            if i == 0:
                k.mark('bchair', 0, 0, 0)
                k.use('barber_chair', 0, .9, -.1, .95)
        k.drum(x, z, .36, 0, 1.0)
        k.seat('serve', x-side*.72, z+(.10 if i else -.12), 90*side, 'ActStand')
        if i:                                               # somebody is under the sheet already: one can only sit in the other
            k.seat('table', x, z, 90*side-14, 'ActSit', .06, 3, (x-side*.1, z-.75))
    k.mark('looking', plane, 1.6, chairs[0])
    # ---- those who wait
    with k.against(waits):
        def lane(z):
            return -(z-(zf+zb)/2) if side > 0 else (z-(zf+zb)/2)
        z1 = zf-1.32
        a, b = sorted((lane(z1), lane(z1-2.55)))
        lea = ('cloth', rgb(60, 78, 64), SHINY)
        k.box(a, .10, .03, b, .38, .40, MAHOGANY, 'bd', bevel=.006)
        n = 4
        for i in range(n):
            p, q = a+(b-a)*i/n, a+(b-a)*(i+1)/n
            k.box(p+.006, .38, .04, q-.006, .47, .46, lea, 'd', bevel=.03)
            k.box(p+.006, .54, .0, q-.006, .96, .075, lea, 'b', bevel=.028)
            k.seat('bench', (p+q)/2, .30, 0, ('ActSitRead', 'ActSit', 'ActSitTalk', 'ActSitRead')[i], .02, 1+i//2, ((p+q)/2, .82))
        for x in (a, b):
            k.box(x-.025, 0, 0, x+.025, .64, .46, MAHOGANY, 'd', bevel=.012)
        k.solid(a, 0, b, .46, 0, .6)
        # over their heads
        c = (a+b)/2
        frame(k, 'team63', c-.55, 1.66, .56, .373, ('oak', rgb(70, 46, 34), SHINY))
        frame(k, 'styles', c+.36, 1.66, .47, .60, (G, rgb(180, 176, 168)), border=.014)
        k.use('barber_card', c+.36, 1.6, 1.0, .65)
        for x, n_, t in ((c-1.10, 'pennant_r', -6), (c-.55, 'pennant_k', 3), (c+1.02, 'pennant_p', 5)):
            with k.at(x, 2.20 if n_ != 'pennant_k' else 2.22, .008, roll=t):
                q = np.array([(-.19, .12, 0), (-.19, -.12, 0), (.27, 0, 0)])
                k._put(q, np.tile((0, 0, 1.), (3, 1)), ('@'+n_, None, 0), 1., np.array([(0, 0), (0, 1), (1, .5)], float), [(0, 1, 2)])
                k.box(-.20, -.125, -.003, -.186, .125, .008, ('oak', rgb(150, 110, 70)))
        for x, n_, ww, hh, y in ((c+.98, 'clip63', .30, .40, 1.62), (c-1.22, 'hours_b', .001, .001, 1.6), (c+1.52, 'bout', .34, .50, 1.66)):
            if ww > .01 and x+ww/2 < d/2-.1:
                frame(k, n_, x, y, ww, hh, ('oak', rgb(60, 40, 30), SHINY), border=.018)
        # a rack of coats, a low table, the reading matter
        r = lane(zf-.62)
        k.box(r-.28, 1.72, 0, r+.28, 1.82, .025, MAHOGANY, 'b', bevel=.006)
        for i in range(4):
            k.tube([(r-.21+i*.14, 1.77, .02), (r-.21+i*.14, 1.75, .09), (r-.21+i*.14, 1.80, .10)], .006, BRASS, 5)
        k.put('coat', r-.21, 1.78, .02, 0, tint=rgb(90, 84, 70))
        k.put('coat', r+.07, 1.78, .02, 0, tint=rgb(46, 52, 70))
        k.put('umbrella', r+.24, 0, .10, 0, 7, tint=rgb(24, 26, 34))
    tx, tz = -plane+side*.95, z1-2.98
    k.box(tx-.24, .36, tz-.22, tx+.24, .40, tz+.22, MAHOGANY, bevel=.008)
    k.boxes([(tx+u*.20-.018, 0, tz+v*.18-.018, tx+u*.20+.018, .36, tz+v*.18+.018) for u in (-1, 1) for v in (-1, 1)], MAHOGANY, 'ud')
    k.solid(tx-.25, tz-.23, tx+.25, tz+.23, 0, .4)
    for i, n in enumerate(('magazine', 'magazine1', 'magazine2', 'magazine', 'magazine1')):
        k.put(n, tx+rnd.uniform(-.06, .06), .401+.0045*i, tz+rnd.uniform(-.04, .04), rnd.uniform(-40, 60))
    k.put('ashtray', tx+.17, .401, tz+.15, tint=rgb(196, 190, 176))
    # ---- the back: a desk with the till, a door to the kettle, a radio that knows about football
    with k.against('back'):
        e = -side*(w/2-.52)
        plain_door(k, side*(w/2-.62), MAHOGANY, .74, 2.0, frame_m=MAHOGANY)
        k.box(e-.46, 0, .02, e+.46, .92, .50, MAHOGANY, 'bd', bevel=.008)
        k.box(e-.50, .92, .0, e+.50, .955, .54, ('oak', rgb(130, 70, 44), SHINY), 'b', bevel=.008)
        k.boxes([(e-.40, .14, .50, e-.03, .80, .512), (e+.03, .14, .50, e+.40, .80, .512)], MAHOGANY, 'b')
        k.solid(e-.50, 0, e+.50, .54, 0, .96)
        k.box(e-.40, .955, .12, e-.06, 1.12, .46, (G, rgb(70, 62, 52), SHINY), 'd', bevel=.02)          # brass keys, a bell
        k.boxes([(e-.37+.045*i, 1.12+.0*j, .34-.05*j, e-.345+.045*i, 1.14, .365-.05*j) for i in range(7) for j in range(3)], (G, rgb(236, 230, 214)), 'd')
        k.box(e-.36, 1.12, .14, e-.10, 1.26, .22, BRASS, 'd', bevel=.01)
        k.put('radio_c', e+.22, .955, .20, -10)
        k.put('mug', e+.40, .955, .40, 40, tint=rgb(150, 24, 30))
        frame(k, 'calendar97', e+.30, 1.72, .22, .305, (G, rgb(226, 222, 210)), border=.004)
        shelf(k, e-.46, e+.10, 1.52, MAHOGANY, .16)
        for i, n in enumerate(('tonic3', 'tonic0', 'tonic0', 'tonic1', 'folded')):
            k.put(n, e-.40+.09*i+(.08 if n == 'folded' else 0), 1.52, .09, rnd.uniform(-15, 15), tint=rgb(226, 222, 210), scale=.6 if n == 'folded' else 1.)
        frame(k, 'hours_b', side*.05, 1.66, .20, .26, MAHOGANY)
        k.put('clock_wall', side*.05-.0, 2.16, .0, tint=rgb(90, 46, 30))
        k.seat('queue', e-.05*side, 1.16, 180, 'ActWait')
    k.put('broom', side*(w/2-1.18), 0, zb+.10, 20)
    with k.against('front'):                                # warmth under the window, two things in it that want dusting
        radiator(k, *sorted((-max(wa, wb)+.45, -min(wa, wb)-.75)), y1=.62, m=(G, rgb(206, 200, 178)))
    for i, x in enumerate(np.linspace(min(wa, wb)+.2, max(wa, wb)-.2, 7)):
        k.put(('tonic0', 'brush_neck', 'tonic2', 'jar_blue', 'tonic1', 'tonic3', 'tonic0')[i], x, .725, -.31, i*37, tint=rgb(230, 224, 210))
    sx, sz = plane-side*.42, chairs[1]-1.45                  # the steamer for the towels
    k.lathe([(.17, 0), (.17, .02), (.05, .04), (.03, .06), (.03, .70), (.16, .74), (.17, .76), (.17, 1.14), (.15, 1.20), (.05, 1.24), (.03, 1.27), (0, 1.28)], 20, 'chrome', (sx, 0, sz), cap=False)
    k.lathe([(.174, .92), (.178, .93), (.174, .94)], 20, BRASS, (sx, 0, sz), cap=False)
    k.box(sx-side*.19-.02, .86, sz-.05, sx-side*.19+.02, .90, sz+.05, (G, rgb(30, 24, 22)))
    k.drum(sx, sz, .18, 0, 1.2)
    # ---- what has fallen
    for i, z in enumerate(chairs):
        for j in range(3 if i else 2):
            k.put('hair', plane-side*(1.75+.24*(j % 2)), .0, z-.25+.24*j, j*70+i*40, tint=(rgb(120, 112, 104), rgb(70, 46, 32), rgb(40, 34, 32))[(i+j) % 3])
    # ---- overhead
    for x, z in ((-side*.35, zf-1.9), (-side*.35, zb+1.6)):
        k.put('pendant', x, h, z)
        k.lamp(x, h-.40, z, [v*1.25 for v in WARM], .09)

    def worth(p):
        return ~((p[:, 0]*side > w/2-.55) & (p[:, 1] < .86)) & (p[:, 1] > -.01)
    looking_glass(k, plane, first, copies, lamps, (glass_,), worth)
    with k.against(glasses):
        for q in mirrors:                                   # a sheet of glass before what is not there
            k.put('mirror_pane', q.c[0], q.c[1], -.004)
    k.use('barber_talk', plane-side*2.1, 1.2, chairs[0], 11.4)
    k.boundary([(dx-.40, dx+.40)])
    k.tread((0, 0, zf+.35), (0, 0, zb), w/2)


def pole(k, x, y):
    """Red, white, blue in a glass on two brass arms. The leaf 'spin' is for the engine to turn: once round in three seconds."""
    with k.of(group=FRONT):
        for t in (-.36, .36):
            k.tube([(x, y+t, .07), (x, y+t, .20)], .014, BRASS, 7)
            k.box(x-.045, y+t-.045, .06, x+.045, y+t+.045, .085, BRASS, 'b', bevel=.01)
        k.lathe([(.02, -.46), (.055, -.42), (.070, -.38), (.070, -.32), (.062, -.31)], 16, BRASS, (x, y, .20), cap=False)
        k.lathe([(.062, .31), (.070, .32), (.070, .38), (.045, .42), (.030, .44)], 16, BRASS, (x, y, .20), cap=False)
        k.lathe([(.030, .44), (.055, .47), (.062, .505), (.045, .545), (0, .56)], 14, ('stucco', rgb(255, 236, 206), LIT), (x, y, .20), ao=.22, cap=False)
    with k.leaf('spin', x, y, .20, swing=360.):
        n, m = 24, 17
        t = np.arange(n+1)*math.tau/n
        cols = (rgb(196, 24, 34), rgb(244, 240, 230), rgb(30, 60, 150), rgb(244, 240, 230))
        for c in range(4):
            q = []
            for i in range(n):
                if i*4//n != c:
                    continue
                for j in range(m-1):
                    ya, yb = -.31+.62*j/(m-1), -.31+.62*(j+1)/(m-1)
                    f = [(t[i]+ya*7.6, ya), (t[i+1]+ya*7.6, ya), (t[i+1]+yb*7.6, yb), (t[i]+yb*7.6, yb)]
                    q.append([(x+.056*math.sin(a), y+v, .20+.056*math.cos(a)) for a, v in f])
            k.quads(q, (G, cols[c], SHINY))


assert slab and TILT and ball and rect

PLACES = {
    'lucky_tide': dict(build=tide, site=tide_site, size=(18.4, 11.6, 3.45), kind='arcade', hours=[(10, 22)]*7, raw=('reel', 'cab_frames'), spare=('penny_coin', 'penny_shelf', 'penny_token')),
    'ballantyne': dict(build=ballantyne, boards=('Ballantyne',), size=(5.1, 7.2, 2.75), kind='shop', hours=[(), ()]+[(9, 17.5)]*5, near=lambda town: (96.6, 376.8), spare=('cape', 'towel_head', 'barber_arm', 'hair_c')),
    'amber': dict(build=amber, boards=('Amber Dry Cleaners',), size=(6.7, 9.6, 2.85), kind='shop', hours=[(7, 21)]*7, near=lambda town: (204.7, 440.3), spare=('washer_door', 'lump', 'sock', 'suds', 'water', 'folded_pink')),
}
