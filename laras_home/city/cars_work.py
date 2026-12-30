"""Vehicles with something to do: a coach, a minibus, an ice-cream van, a breakdown lorry, a tractor with its plough and a trailer of
bales; and two things that go with accidents, a warning triangle and a wheeled stretcher. Drawn as those of cars_heavy.py are.
"""
import math
from random import Random

import numpy as np
from shapely.geometry import box

from bodywork import (AMBER, BLACK, BLUE, CHROME, CLEAR, GREY, INSIDE, LINING, MM, PAINT, RED, RUBBER, SEAT, SILVER, WHITE, Line, Shell, bar, both, circle,
                      cube, dye, prism, put, rect, shape, turned)
from carbody import HIRE, HOLE, STEEL, Car, blot, plate, seat, steering, wheel
from cars_heavy import ALU, BIG, CREAM, FRAME, ORANGE, PLANK, WHITEWASH, YELLOW, Loose, big_mirrors, bus_seats, chassis, lorry_cab, mudguard, solid, tail, van_front
from kit import strokes
from mesh import Mesh

PLUSH, STRAW = dye(96, 28, 34, .95, False, True), 'grass'
PINK, MINT, WAFER = dye(236, 150, 168, .25), dye(150, 206, 180, .25), dye(206, 150, 82, .6)
IRON = dye(60, 58, 56, .7)


def paint(c, text, a, y, high, mat, where='side', side=1, cabin=False, w=None, wide=None, out=3.):
    """A word along the surface with its middle at a (z from the side, else x), standing on y."""
    if c.lod > 1 or (c.lod and high < 160):
        return
    lines, l = strokes(text, high)
    if wide and l > wide:
        high *= wide/l
        lines, l = strokes(text, high)
    w = w or high*.17
    way = -side if where == 'side' else 1 if where == 'front' else -1        # which way the words run as one reads them
    for q in lines:
        for p0, p1 in zip(q[:-1], q[1:]):
            d = (p1-p0)/max(np.linalg.norm(p1-p0), 1e-6)*w*.5
            n = np.array([-d[1], d[0]])
            e = np.array([p0-d*.98-n, p1+d*.98-n, p1+d*.98+n, p0-d*.98+n])
            p = c.at(a+way*e[:, 0], y+e[:, 1], where, cabin, out)
            if where == 'side':
                p = p*(side, 1, 1)
            put(c.one, mat, p if _faces(p, where, side) else p[::-1])


def _faces(p, where, side):
    n = np.cross(p[1]-p[0], p[2]-p[0])
    return n[0]*side > 0 if where == 'side' else n[2] > 0 if where == 'front' else n[2] < 0


# ------------------------------------------------------------------------------------------------ for many people
def coach(lod=0):
    """Forty-nine seats and a sea view: the Corporation's coach for outings, about 1989."""
    f = lod == 0
    body = Shell(Line((300, 1195), (370, 1240, 30), (1000, 1250), (2700, 1230), (3280, 1120)), Line((300, 5000), (480, 5100, 60), (1100, 5140, 200), (3100, 4700)),
                 Line((300, -5060), (480, -5110, 40), (3100, -4980)), -4850, 4500, Line((-5200, 3230), (4300, 3240, 300), (5200, 3150)), nf=4.2, nr=8., crown=60, rho=160, bowf=190, bowr=50, at=900)
    c = Car(lod, body, None, 5900, 500, 290, 1225, low=320, gap=(80, 76), axles=[(2700, 1), (-2900, 2)], wheels='truck', rim=.56)
    c.side(box(-BIG, 0, BIG, 520), BLACK)
    c.side(shape((-BIG, 620), (-1200, 620), (2600, 1300), (BIG, 1300), (BIG, 1440), (2500, 1440), (-1300, 770), (-BIG, 770)), CREAM)       # a sweep of cream
    c.side(shape((-BIG, 830), (-1360, 830), (2440, 1500), (BIG, 1500), (BIG, 1540), (2400, 1540), (-1400, 880), (-BIG, 880)), dye(196, 160, 60, .3))
    c.front(box(-10, 1000, BIG, 1140), CREAM)
    c.rear(box(-10, 620, BIG, 770), CREAM)
    k = dict(body=True)
    c.window(box(-4860, 1640, 3420, 2620).buffer(-40).buffer(40), 'side', 20, HOLE, **k)                                                      # one band of glass
    if f:
        for z in (-3480, -2060, -640, 780, 2200):
            c.side(box(z-26, 1640, z+26, 2620), BLACK, 2.)
        for z in range(-4400, 3400, 1420):
            c.side(box(z, 2320, z+1160, 2334), BLACK, 2.)
        for a, b in ((-1500, -300), (-240, 960), (1020, 2000)):
            c.gap([(a, 560), (a, 1180), (b, 1180), (b, 560), (a, 560)], 8.)
            c.side(box((a+b)/2-60, 700, (a+b)/2+60, 740), BLACK, 3.)
    c.window(shape((3700, 1400), (3700, 2620), (4330, 2620), (4560, 1400), r=50), 'side', 24, HOLE, side=-1, **k)
    c.window(rect(3640, 420, 4440, 2620, 50), 'side', 24, HOLE, side=1, **k)
    if f:
        c.side(box(3650, 1180, 4430, 1230), PAINT, 3., side=1)
    c.window(shape((-10, 1240), (1130, 1240), (1080, 2700), (-10, 2730), r=0), 'front', 26, HOLE, **k)
    c.window(rect(-90, 1720, 980, 2560, 80), 'rear', 24, HOLE, **k)
    c.front(box(-10, 2790, 640, 3010), HOLE, -2.)
    c.lamp(c.on_front(rect(640, 700, 1040, 880, 30)), CLEAR, 2.)
    c.lamp(c.round(1080, 4700, 700, 880), AMBER)
    c.lamp(c.on_rear(box(960, 900, 1090, 1260)), RED)
    c.lamp(c.on_rear(box(960, 780, 1090, 890)), AMBER)
    if f:
        for y in range(820, 1500, 56):
            c.rear(box(-10, y, 820, y+24), HOLE, -4.)
    c.bumper(True, 420, [(-20, 320), (34, 330), (50, 600), (-10, 620)], 3400)
    c.bumper(False, 420, [(-20, 320), (30, 330), (44, 580), (-10, 600)], -3500)
    c.lip(BLACK)
    c.shadow(z0=-5000, z1=4950, spread=260)
    m = c.one
    if lod < 2:
        c.text(HIRE, -600, 2805, 600, 2995, 'front', False, 4., 6)
        for s in (-1, 1):
            paint(c, 'KINGSMERE COACHWAYS', -900, 1290, 210, CREAM, side=s, wide=3300)
        paint(c, 'SEA VIEW GUARANTEED ON FINE DAYS', 0, 1420, 86, CREAM, 'rear', wide=1700)
    c.number(True, 440, 0, out=9)
    c.number(False, 480, 0, out=9)
    if f:
        put(m, LINING, [(-1200, 1080, -5000), (-1200, 1080, 3560), (1200, 1080, 3560), (1200, 1080, -5000)], .6)
        put(m, LINING, [(-1200, 1080, 3560), (-1200, 520, 3560), (1200, 520, 3560), (1200, 1080, 3560)], .5)
        put(m, LINING, [(-1200, 520, 3560), (-1200, 520, 4860), (1200, 520, 4860), (1200, 520, 3560)], .6)
        bus_seats(m, [-4500+i*800 for i in range(10)], 1190, 1080, PLUSH)
        tubes = dye(248, 244, 228, .25, False, True)
        for s in (-1, 1):                                               # racks and ceiling strips over the seats
            cube(m, LINING, s*1190 if s < 0 else 860, 2660, -4800, -860 if s < 0 else 1190, 2720, 3400, '')
            cube(m, tubes, min(s*572, s*668), 3085, -4600, max(s*572, s*668), 3112, 3600, 'u')
        seat(m, -620, 3950, 900, 520, 680)
        prism(m, INSIDE, [(4400, 520), (4360, 1180), (4900, 1180), (4900, 520)], -1150, -100)
        steering(m, -620, 1445, 4320, 240, 46.)
        cube(m, INSIDE, 180, 520, 4500, 1000, 760, 4860, '')
    c.wipers(((200, 1260), (950, 1760)), ((-950, 1260), (-200, 1760)), r=9.)
    big_mirrors(c, 1150, 2350, 4780, 380, 220)
    c.sockets.update(door=(1244, 520, 4040), seat_driver=(-620, 1180, 3950), exhaust=(-900, 380, -5110))
    c.extent = (5140, -5110, 3240)
    return c


def minibus(lod=0):
    """The community's: sixteen seats, and a step that folds."""
    c = van_front(lod, -2590)
    panes = ((-60, -1080), (-1210, -2440))
    for a, b in panes:
        c.window(rect(b+20, 1300, a-20, 2030, 50), 'side', 18)
    c.window(rect(80, 1400, 720, 1960, 40, 1), 'rear', 16)
    c.lamp(c.on_rear(box(840, 860, 940, 1100)), RED)
    c.lamp(c.on_rear(box(840, 740, 940, 856)), AMBER)
    c.side(box(-BIG, 880, BIG, 940), WHITEWASH, 1.)
    c.bumper(False, 480, [(-20, 330), (60, 336), (70, 480), (-10, 500)], -1500-376)
    if c.fine:
        c.gap([(110, 420), (110, 1880), (-1130, 1880), (-1130, 420), (110, 420)], side=1)
        c.wall.add(c.on(box(-2380, 1210, -1130, 1236), True), BLACK, -3., side=1)
        c.gap([(0, 420), (0, 2200)], 9., 'rear', True, True)
        m = c.one
        put(m, GREY, [(-880, 560, -2500), (-880, 560, 60), (880, 560, 60), (880, 560, -2500)], .7)
        for z in (-1880, -1200, -520):
            for x in (-560, 100, 560):
                seat(m, x, z, 640, 430, 640, PLUSH)
        cube(m, dye(200, 180, 60, .6), 700, 300, -900, 960, 340, -200, '')
    for s in (-1, 1):
        paint(c, 'KINGSMERE COMMUNITY TRANSPORT', -1180, 700, 130, WHITEWASH, side=s, wide=2300)
    c.lip()
    c.shadow()
    c.number(False, 640, 0)
    c.sockets['exhaust'] = (-600, 300, -2660)
    return c


def ice_van(lod=0):
    """Chimes, a hatch on the kerb's side, and a cone on the roof that can be seen from the next bay."""
    f = lod == 0
    c = van_front(lod, -2590)
    m = c.one
    c.side(box(-BIG, 0, BIG, 760), PINK, .5)
    c.front(box(-10, 0, BIG, 660), PINK, .5)
    c.rear(box(-10, 0, BIG, 760), PINK, .5)
    if lod < 2:                                             # scallops where the pink begins
        for i in range(14):
            z = 1100-270*i
            c.side(circle(z, 760, 135, 12 if f else 6), PINK, 1.)
    c.window(rect(-1900, 1300, -420, 2020, 40), 'side', 18, HOLE, side=1)
    c.window(rect(-1900, 1300, -420, 2020, 40), 'side', 18, side=-1)
    c.window(rect(80, 1400, 720, 1960, 40, 1), 'rear', 16)
    cube(m, WHITEWASH, 880, 1225, -1960, 1180, 1262, -360, '', 10 if f else 0)            # the counter
    a = [(905, 2080, -1960), (905, 2080, -360), (1380, 2010, -360), (1380, 2010, -1960)]                                                    # and its awning
    n = 8 if f else 1
    for i in range(n):
        q = [tuple(np.array(a[0])+(np.array(a[1])-a[0])*i/n), tuple(np.array(a[0])+(np.array(a[1])-a[0])*(i+1)/n), tuple(np.array(a[3])+(np.array(a[2])-a[3])*(i+1)/n), tuple(np.array(a[3])+(np.array(a[2])-a[3])*i/n)]
        k = PINK if i % 2 else WHITEWASH
        put(m, k, q)
        put(m, k, [(x, y-6, z) for x, y, z in q[::-1]], .6)
    # The cone: wafer, two swirls, a flake.
    s = 14 if f else 7
    cube(m, WHITEWASH, -330, 2200, -1300, 570, 2300, -500, 'd', 16 if f else 0)
    x, y, z = 120, 2290, -900
    upright(m, [(110, 0), (300, 560), (330, 570), (330, 640)], s, WAFER, (x, y, z))
    if f:
        for i in range(5):                                  # the pattern pressed into it
            upright(m, [(131+34*i+2, 60+100*i), (131+34*i+8, 72+100*i)], s, dye(150, 100, 50, .7), (x, y, z))
    upright(m, [(330, 640), (352, 720), (262, 840), (292, 900), (190, 1010), (212, 1060), (90, 1170), (0, 1260)], s, CREAM, (x, y, z))
    bar(m, dye(82, 48, 28, .8), [(x+90, y+860, z+40), (x+270, y+1260, z+120)], 38, 6 if f else 4)
    for k in (-1, 1):                                       # the horns of the chimes
        turned(m, [(30, -80), (50, -20), (120, 80)] if k > 0 else [(120, -80), (50, 20), (30, 80)], 10 if f else 5, GREY, (x+k*260, 2360, -260), ao=.9)
    c.lamp(c.on_rear(box(840, 860, 940, 1100)), RED)
    c.lamp(c.on_rear(box(840, 790, 940, 856)), AMBER)
    for k in (-1, 1):
        paint(c, "TUMBLE'S ICES", 470 if k > 0 else -1150, 960, 210 if k < 0 else 120, dye(180, 40, 60, .3), side=k, wide=2200 if k < 0 else 900)
    paint(c, 'MIND THAT CHILD', 0, 1080, 130, dye(180, 40, 60, .3), 'rear', wide=1500)
    paint(c, 'ICES', 0, 2060, 110, dye(180, 40, 60, .3), 'front', cabin=True)
    if f:
        r = Random(3)                                       # what there is, stuck round the hatch
        for i in range(7):
            z, y = -2060-(i % 2)*150, 1330+190*(i//2)
            col = r.choice((dye(236, 90, 60, .4), dye(80, 150, 210, .4), dye(240, 200, 70, .4), dye(120, 190, 90, .4)))
            c.wall.add(c.on(rect(z-60, y, z+60, y+150, 12), True), WHITEWASH, 2., side=1)
            c.wall.add(c.on(rect(z-34, y+30, z+34, y+130, 20), True), col, 3., side=1)
        put(m, GREY, [(-880, 560, -2500), (-880, 560, 60), (880, 560, 60), (880, 560, -2500)], .7)
        cube(m, WHITEWASH, -860, 560, -2400, -300, 1240, -300, 'd')
        cube(m, ALU, -760, 1240, -1700, -380, 1760, -1300, 'd', 12)                      # the machine
        cube(m, ALU, 380, 560, -1900, 840, 1210, -420, 'd')
        turned(m, [(60, 0), (90, 240)], 9, WAFER, (520, 1262, -1500))
    c.bumper(False, 480, [(-20, 330), (60, 336), (70, 480), (-10, 500)], -1500-376)
    c.lip()
    c.shadow()
    c.number(False, 640, 1)
    c.sockets.update(exhaust=(-600, 300, -2660), hatch=(1060, 1262, -1160))
    return c


def breakdown(lod=0):
    """Comes when nobody else does: a short lorry with a jib, a winch and a sense of humour."""
    f = lod == 0
    axles = [(1650, 1), (-1550, 2)]
    c = lorry_cab(lod, 1100, 2800, 1600, 700, 2420, 3200, 440, 260, axles)
    z0, z1, y = -2850, 1080, 980
    chassis(c, z0+100, 1500, y-30, 400)
    m = c.one
    w = 1160
    for s in (-1, 1):                                       # lockers along both sides
        cube(m, PAINT, min(s*w, s*(w-420)), y-60, z0, max(s*w, s*(w-420)), y+560, z1, 'd', 18 if f else 0)
        if lod < 2:
            for i in range(4):
                a, b = z0+110+950*i, z0+990+950*i
                q = [(s*(w+3), y+40, a), (s*(w+3), y+40, b), (s*(w+3), y+470, b), (s*(w+3), y+470, a)]
                put(m, WHITEWASH, q[::-1] if s > 0 else q)
                if f:
                    cube(m, BLACK, min(s*w, s*(w+22)), y+230, (a+b)/2-60, max(s*w, s*(w+22)), y+260, (a+b)/2+60, '')
        for i in range(6 if lod < 2 else 0):               # chevrons behind
            a = 60+180*i
            if a+180 < w:
                put(m, dye(196, 30, 26, .4) if i % 2 else YELLOW, [(s*a, y-60, z0-3), (s*(a+180), y-60, z0-3), (s*(a+90), y+230, z0-3), (s*(a-90 if a > 90 else 0), y+230, z0-3)][::(1 if s < 0 else -1)])
    cube(m, FRAME, -w+420, y-60, z0, w-420, y+30, z1, 'd')
    cube(m, PAINT, -w+420, y+30, z1-240, w-420, y+900, z1, 'd', 16 if f else 0)          # the headboard, with work lamps
    foot, tip = np.array((0., y+120, 300.)), np.array((0., 2720., -3250.))
    for s in (-1, 1):                                       # the jib
        bar(m, YELLOW, [foot+(s*330, 0, 0), tip+(s*70, 0, 0)], 62, 6 if f else 4)
        bar(m, YELLOW, [(s*330, y+100, -900), foot+(tip-foot)*.52+(s*190, -40, 0)], 48, 6 if f else 4)
    for t in (.3, .55, .8) if lod < 2 else ():
        p = foot+(tip-foot)*t
        bar(m, YELLOW, [p-(330-260*t, 0, 0), p+(330-260*t, 0, 0)], 34, 5 if f else 4)
    turned(m, [(0, -60), (120, -60), (120, 60), (0, 60)], 12 if f else 6, IRON, tuple(tip))
    bar(m, IRON, [tip, tip+(0, -1350, -40)], 13, 4)
    bar(m, IRON, [tip+(0, -1350, -40), tip+(0, -1470, 20), tip+(0, -1540, -40), tip+(0, -1480, -110)], 24, 5 if f else 4)
    if f:
        bar(m, IRON, [(-260, y+220, 260), (260, y+220, 260)], 100, 10)
        for x in (-270, 270):
            cube(m, FRAME, x-20, y+30, 90, x+20, y+420, 430, 'd')
        for i in range(2):                                  # tyres, a broom
            turned(m, [(180, -60), (300, -60), (300, 60), (180, 60), (180, -60)], 12, RUBBER, (-400+20*i, y+90+30*i, -1500-60*i), ao=.8)
        bar(m, PLANK, [(480, y+90, -2300), (520, y+640, 700)], 18, 5)
    for s in (-1, 1):
        cube(m, AMBER, min(s*300, s*760), 2440, 1500, max(s*300, s*760), 2560, 1640, 'd', 14 if f else 0)             # beacons: they go with the indicators
        cube(m, WHITE, min(s*300, s*430), y+920, z1-120, max(s*300, s*430), y+1030, z1-50, '', 8 if f else 0)
    bar(m, BLACK, [(-820, 2425, 1570), (820, 2425, 1570)], 26, 4)
    mudguard(m, FRAME, -1550, 440, 700, 1170, lod)
    tail(c, z0-10, 640, 1080)
    cube(m, FRAME, -700, 520, z0-240, 700, 640, z0, '', 10 if f else 0)
    for s in (-1, 1):
        paint(c, 'NIGHT AND DAY', 2050, 1240, 120, WHITEWASH, side=s, wide=900)
    if lod < 2:
        for s in (-1, 1):
            q, l = strokes('RECOVERY', 300)
            for g in q:
                for p0, p1 in zip(g[:-1], g[1:]):
                    d = (p1-p0)/max(np.linalg.norm(p1-p0), 1e-6)*25
                    n = np.array([-d[1], d[0]])
                    e = np.array([p0-d-n, p1+d-n, p1+d+n, p0-d+n])
                    put(m, dye(196, 30, 26, .4), _side(e, s, w+7., y+110, (z0+z1)/2))
    blot(m, 1080, -2800, 2700, spread=240)
    c.sockets.update(exhaust=(-700, 460, -700), tow=(0, 580, z0-240), hook=tuple(tip+(0, -1500, -40)))
    c.extent = (2800, z0-240, 2790)
    return c


def _side(e, s, x, y, z):
    p = np.stack([np.full(4, s*x), y+e[:, 1], z-s*e[:, 0]], 1)
    return p if _faces(p, 'side', s) else p[::-1]


# ------------------------------------------------------------------------------------------------ on the land
def bare(kind, R, T, lod, rim):
    """A wheel one sees from behind, too, and with bars across its tread if it is a big one."""
    m = wheel(kind, R, T, lod, rim)
    n = (16, 8, 6)[lod]
    put(m, IRON, [(-T/2+30, .93*R*math.cos(a), .93*R*math.sin(a)) for a in np.linspace(math.tau, 0, n+1)[:-1]], .6)
    if R > 450 and lod < 2:
        k = 15 if lod == 0 else 10
        for i in range(k):
            for s in (-1, 1):
                a, b = math.tau*(i+(s > 0)*.5)/k, math.tau*(i+(s > 0)*.5)/k+.22
                g = [(x, r*math.sin(t), r*math.cos(t)) for x, t in ((s*T*.02, b), (s*T*.48, a), (s*T*.48, a+.10), (s*T*.02, b+.10)) for r in (R+34,)]
                h = [(x, y*(R-6)/(R+34), z*(R-6)/(R+34)) for x, y, z in g]
                o = 1 if s > 0 else -1
                put(m, RUBBER, g[::-o], 1.)
                for j in range(4):
                    e = [g[j], g[(j+1) % 4], h[(j+1) % 4], h[j]]
                    put(m, RUBBER, e[::o], .8)
    return m


def upright(m, profile, n, mat, at):
    """A turned piece standing on at: (radius, height)."""
    q = turned(Mesh(), profile, n, mat, (0, 0, 0))
    o = np.asarray(at, float)*MM
    for p, nn, k, ao, uv in q.f:                            # what turned about x turns about y
        m.f.append((np.stack([-p[:, 1], p[:, 0], p[:, 2]], 1)+o, np.stack([-nn[:, 1], nn[:, 0], nn[:, 2]], 1), k, ao, uv))


class Rolling(Loose):
    """Without a shell, but with wheels of its own at each axle: (z, wheels a side, radius, width, half the track)."""

    def __init__(self, lod, axles, looks='steel'):
        super().__init__(lod)
        self.axles, self.wheels, self.rim = [a[:2] for a in axles], looks, .60
        self.sizes = [a[2:] for a in axles]
        self.R, self.T, self.wide = self.sizes[-1]

    def finish(self, wheels=True):
        m = super().finish()
        if wheels:
            for i, (z, _) in enumerate(self.axles):
                R, T, wide = self.sizes[i]
                k = bare(self.wheels, R, T, self.lod, self.rim)
                for s in (1, -1):
                    m.add(k, np.array([s*(wide-T/2), R-5, z])*MM, 0 if s > 0 else 180)
        return m


def tractor(lod=0):
    """About 1980, three owners, one of them careful."""
    f = lod == 0
    c = Rolling(lod, [(1250, 1, 480, 230, 860), (-950, 1, 800, 430, 1010)], 'white')
    m = c.one
    # engine and gearbox, the bonnet over them
    cube(m, IRON, -190, 460, -950, 190, 930, 1500, '', 20 if f else 0)
    prism(m, PAINT, [(180, 900), (180, 1330), (1540, 1240), (1660, 1180), (1660, 780), (1500, 760), (300, 860)], -285, 285)
    put(m, BLACK, [(-240, 800, 1663), (240, 800, 1663), (240, 1150, 1663), (-240, 1150, 1663)])
    if f:
        for i in range(8):
            put(m, GREY, [(-230, 822+40*i, 1666), (230, 822+40*i, 1666), (230, 838+40*i, 1666), (-230, 838+40*i, 1666)])
        for s in (-1, 1):
            q = [(s*287, 1000, 560), (s*287, 960, 1380), (s*287, 1080, 1380), (s*287, 1130, 560)]
            put(m, BLACK, q[::-1] if s > 0 else q)
    for s in (-1, 1):                                       # lamps in the grille
        (name, uv), x = CLEAR, s*160
        m.poly(np.array([(x-64, 1010, 1668), (x+64, 1010, 1668), (x+64, 1120, 1668), (x-64, 1120, 1668)], float)*MM, name, 1., [(uv[0]+u, v) for u, v in ((-.4, 0), (.4, 0), (.4, 1), (-.4, 1))])
    cube(m, FRAME, -260, 520, 1500, 260, 800, 1720, '', 16 if f else 0)                 # weights
    cube(m, IRON, -640, 440, 1180, 640, 540, 1320, '')                                  # front axle
    cube(m, IRON, -790, 700, -1050, 790, 900, -850, '')
    bar(m, BLACK, [(210, 1290, 760), (210, 2150, 760), (210, 2230, 700)], 42, 7 if f else 4)            # the stack
    # cab
    x, z0, z1, y0, y1 = 720, -1180, 170, 1120, 2480
    cube(m, PAINT, -x-60, y1, z0-60, x+60, y1+90, z1+110, '', 26 if f else 0)
    for s in (-1, 1):
        for z in (z0, z1):
            cube(m, BLACK, min(s*x, s*(x-60)), y0, z-30, max(s*x, s*(x-60)), y1, z+30, 'ud')
        cube(m, BLACK, min(s*x, s*(x-50)), y0, -420, max(s*x, s*(x-50)), y1, -370, 'ud')
        q = [(s*(x-20), y0+60, z0+30), (s*(x-20), y0+60, z1-30), (s*(x-20), y1, z1-30), (s*(x-20), y1, z0+30)]
        put(m, ('carglass', (0., 0.)) if f else ('carglass', (-7., 0.)), q[::-1] if s > 0 else q)
        # mudguards over the big wheels, a step
        mudguard_one(m, PAINT, s, -950, 800, x-20, 1040, lod)
        cube(m, FRAME, min(s*430, s*760), 560, 120, max(s*430, s*760), 600, 420, '')
        for k, (code, xx) in enumerate(((RED, 900), (AMBER, 780))):
            a = s*xx
            m.poly(np.array([(a+50, 1500, -1500), (a-50, 1500, -1500), (a-50, 1600, -1500), (a+50, 1600, -1500)], float)*MM, code[0], 1., [(code[1][0]+u, v) for u, v in ((-.4, 0), (.4, 0), (.4, 1), (-.4, 1))])
        cube(m, BLACK, min(s*710, s*960), 1490, -1500, max(s*710, s*960), 1610, -1460, 'b')
        cube(m, AMBER, min(s*600, s*700), 2370, z1+40, max(s*600, s*700), 2430, z1+130, '')
    for z, n in ((z1-10, 1), (z0+10, -1)):
        q = [(-x+60, y0+(230 if n > 0 else 60), z), (x-60, y0+(230 if n > 0 else 60), z), (x-60, y1, z), (-x+60, y1, z)]
        put(m, ('carglass', (0., 0.)) if f else ('carglass', (-7., 0.)), q[::n])
    cube(m, PAINT, -x, 880, z0, x, y0+60, -400, 'u')
    put(m, INSIDE, [(-x, 1010, -400), (-x, 1010, z1), (x, 1010, z1), (x, 1010, -400)], .7)
    put(m, INSIDE, [(-x+40, y1-4, z0), (x-40, y1-4, z0), (x-40, y1-4, z1), (-x+40, y1-4, z1)], .7)
    if f:
        seat(m, 0, -640, 1250, 460, 420)
        steering(m, 0, 1640, -70, 210, 38.)
        cube(m, INSIDE, -210, 1300, 60, 210, 1580, 150, '')
        bar(m, CHROME, [(-x-30, 1500, z1), (-x-260, 1560, z1+120), (-x-260, 2050, z1+120)], 11, 4, False)
        for s in (-1, 1):
            cube(m, BLACK, min(s*(x+190), s*(x+330)), 1880, z1+110, max(s*(x+190), s*(x+330)), 2120, z1+135, '')
            bar(m, BLACK, [(s*x, 2060, z1), (s*(x+260), 2040, z1+120)], 10, 4, False)
    for s in (-1, 1):                                       # the arms of the hitch
        bar(m, IRON, [(s*260, 560, -900), (s*420, 500, -1650)], 30, 5 if f else 4)
        bar(m, IRON, [(s*300, 980, -1150), (s*400, 520, -1500)], 20, 4)
    bar(m, IRON, [(0, 960, -1000), (0, 900, -1600)], 24, 4)
    if lod < 2:
        plate(m, 1040, z0-64, False, 2, True)
    blot(m, 820, -1500, 1650, .5)
    c.sockets = dict(seat_driver=(0, 1500, -640), exhaust=(210, 2230, 700), tow=(0, 450, -1560), plate_rear=(0, 1040, z0-64), plate_front=(0, 700, 1720))
    c.extent = (1720, -1650, 2570)
    return c


def mudguard_one(m, mat, s, z, R, x0, x1, lod, r=70):
    n = 7 if lod == 0 else 3
    t = np.linspace(math.pi*.06, math.pi*.86, n+1)
    for a, b in zip(t[:-1], t[1:]):
        q = [(s*x1, R+(R+r)*math.sin(a), z+(R+r)*math.cos(a)), (s*x1, R+(R+r)*math.sin(b), z+(R+r)*math.cos(b)), (s*x0, R+(R+r)*math.sin(b), z+(R+r)*math.cos(b)), (s*x0, R+(R+r)*math.sin(a), z+(R+r)*math.cos(a))]
        q = q if s < 0 else q[::-1]
        put(m, mat, q, .85)
        put(m, mat, q[::-1], .5)
        e = [(s*x0, R+(R+r)*math.sin(a), z+(R+r)*math.cos(a)), (s*x0, R+(R+r)*math.sin(b), z+(R+r)*math.cos(b)), (s*x0, R*.98, z)]
        put(m, mat, e if s < 0 else e[::-1], .7)


def plough(lod=0):
    """Four furrows, mounted. Its origin: the ground under the pins of the tractor's arms."""
    c = Loose(lod)
    m, f = c.one, c.fine
    blue, share_ = dye(40, 70, 130, .5), dye(150, 152, 150, .25, True)
    for s in (-1, 1):
        bar(m, IRON, [(s*420, 500, 0), (s*330, 560, -260)], 34, 5 if f else 4)
    bar(m, blue, [(0, 1000, -60), (-300, 620, -240)], 36, 4)
    bar(m, blue, [(0, 1000, -60), (300, 620, -240)], 36, 4)
    cube(m, blue, -420, 560, -300, 420, 670, -180, '', 8 if f else 0)
    a, b = np.array((-420., 640., -240.)), np.array((620., 640., -2700.))
    bar(m, blue, [a, b], 62, 5 if f else 4)
    for i in range(4):
        p = a+(b-a)*(.12+.27*i)
        bar(m, blue, [p, p+(30, -330, -160)], 40, 4)
        k = p+(60, -640, -140)
        # the board that turns the earth over, and its share
        n = 5 if f else 2
        g = [[k+np.array((-40+330*u, 30+430*v+40*u, 330-620*u-60*v))+np.array((150*v*u*u, 0, 40*v)) for v in np.linspace(0, 1, 3)] for u in np.linspace(0, 1, n+1)]
        for q0, q1 in zip(g[:-1], g[1:]):
            for j in range(2):
                q = [q0[j], q1[j], q1[j+1], q0[j+1]]
                put(m, share_ if j == 0 else blue, q, .9)
                put(m, IRON, q[::-1], .6)
        put(m, share_, [k+(-60, 0, 380), k+(120, -10, 60), k+(20, 40, 60)])
        put(m, share_, [k+(20, 40, 60), k+(120, -10, 60), k+(-60, 0, 380)])
        turned(m, [(0, -8), (190, -8), (190, 8), (0, 8)], 10 if f else 6, share_, tuple(p+(-60, -430, 260)))
    turned(m, [(0, -50), (230, -50), (230, 50), (0, 50)], 12 if f else 6, RUBBER, (700, 235, -2300))
    bar(m, blue, [(620, 640, -2500), (700, 235, -2300)], 28, 4)
    c.extent = (0, -2760, 1000)
    return c


def farm_trailer(lod=0):
    """Flat, with bales. Its eye is 3.35 m ahead of its middle, .45 m up."""
    f = lod == 0
    c = Rolling(lod, [(-1050, 1, 400, 230, 1080), (-150, 1, 400, 230, 1080)], 'red')
    m, r = c.one, Random(6)
    y, w, z0, z1 = 940, 1120, -2350, 2300
    for s in (-1, 1):
        cube(m, IRON, min(s*430, s*530), y-190, z0+60, max(s*430, s*530), y-40, z1, '')
        bar(m, IRON, [(s*430, y-120, z1), (0, 450, 3220)], 46, 5 if f else 4)
        for code, x in ((RED, 980), (AMBER, 850)):
            m.poly(np.array([(s*x+50, y-170, z0-3), (s*x-50, y-170, z0-3), (s*x-50, y-70, z0-3), (s*x+50, y-70, z0-3)], float)*MM, code[0], 1., [(code[1][0]+u, v) for u, v in ((-.4, 0), (.4, 0), (.4, 1), (-.4, 1))])
    n = 9 if f else 1
    for i in range(n):
        a = -w+2*w*i/n
        cube(m, PLANK, a+(4 if f else 0), y-40, z0, a+2*w/n-(4 if f else 0), y, z1, '')
    solid(m, IRON, w, y-60, z0-4, y+4, z0+30, 1)
    turned(m, [(40, -30), (90, -30), (90, 30), (40, 30), (40, -30)], 10 if f else 6, IRON, (0, 450, 3300))
    cube(m, IRON, -40, 420, 3150, 40, 480, 3260, '')
    for lay in range(4):                                    # small bales, bonded like bricks
        for i in range(4 if lay < 3 else 3):
            for j in range(2):
                z, x = z0+590+1120*i+(560 if lay == 3 else 0)+r.uniform(-20, 20), (-540 if j == 0 else 540)*(1 if lay < 3 else .55)+r.uniform(-20, 20)
                h = y+8+410*lay
                cube(m, STRAW, x-(500 if lay < 3 else 280), h, z-530, x+(500 if lay < 3 else 280), h+395, z+530, 'd', 26 if f else 0, .82+.18*(lay == 3))
                if f:
                    for t in (-190, 190):
                        q = 500 if lay < 3 else 280
                        cube(m, dye(200, 110, 60, .7), x-q-3, h, z+t-6, x+q+3, h+399, z+t+6, 'dfb')
    if lod < 2:
        plate(m, y-330, z0-4, False, 2)
        cube(m, IRON, -220, y-340, z0-2, 220, y-60, z0+20, '')
    blot(m, 1050, z0+100, z1-100, .6)
    c.sockets = dict(tow=(0, 450, 3300), plate_rear=(0, y-330, z0-4))
    c.extent = (3390, z0-4, y+1660)
    return c


# ------------------------------------------------------------------------------------------------ on the road, on wheels
def triangle(fine):
    """A warning triangle on its wire feet, red and gleaming, half a metre."""
    m = Mesh()
    o, i, y0 = 250, 172, 30
    corner = lambda r, k: np.array((r*math.sin(k*math.tau/3), y0+.5*o+r*math.cos(k*math.tau/3)))
    red, white = dye(214, 30, 24, .2), dye(232, 232, 226, .4)
    for z, s in ((9, 1), (-9, -1)):
        for k in range(3):
            a, b, c, d = corner(o, k), corner(o, k+1), corner(i, k+1), corner(i, k)
            put(m, red, [(p[0], p[1], z) for p in (a, d, c, b)][::s])
            a, b, c, d = corner(i, k), corner(i, k+1), corner(i-26, k+1), corner(i-26, k)
            put(m, white, [(p[0], p[1], z*.8) for p in (a, d, c, b)][::s])
    for k in range(3) if fine else ():
        a, b = corner(o, k), corner(o, k+1)
        put(m, red, [(a[0], a[1], -9), (b[0], b[1], -9), (b[0], b[1], 9), (a[0], a[1], 9)], .8)
        put(m, red, [(a[0], a[1], 9), (b[0], b[1], 9), (b[0], b[1], -9), (a[0], a[1], -9)], .8)
    for s in (-1, 1):
        bar(m, GREY, [(s*170, 4, 130), (s*120, y0+8, 0), (s*170, 4, -130)], 7, 4)
    return m


def stretcher(fine):
    """An ambulance trolley: 1.95 x .55 m, one lies .75 m up; its head is behind (-z)."""
    m = Mesh()
    n = 8 if fine else 4
    for s in (-1, 1):
        bar(m, SILVER, [(s*250, 690, -940), (s*250, 690, 940)], 16, 6 if fine else 4)
        for a, b in ((-560, 520), (520, -560)):
            bar(m, SILVER, [(s*235, 680, a), (s*235, 170, b)], 14, 5 if fine else 4)
        bar(m, SILVER, [(s*250, 860, -500), (s*250, 860, 360)], 12, 5 if fine else 4)
        for z in (-480, -60, 340):
            bar(m, SILVER, [(s*250, 690, z), (s*250, 860, z)], 9, 4)
        for z in (-560, 520):
            q = Mesh()
            turned(q, [(0, -16), (85, -16), (85, 16), (0, 16)], 12 if fine else 6, RUBBER, (0, 0, 0))
            m.add(q, np.array((s*235, 88, z))*MM)
    for z in (-940, 940):
        bar(m, SILVER, [(-250, 690, z), (250, 690, z)], 16, 6 if fine else 4)
    bar(m, SILVER, [(-250, 950, -1010), (250, 950, -1010)], 15, 6 if fine else 4)                 # the bar one pushes
    for s in (-1, 1):
        bar(m, SILVER, [(s*250, 690, -940), (s*250, 950, -1010)], 13, 4)
    cube(m, dye(40, 60, 96, .8), -245, 700, -920, 245, 750, 930, '', 16 if fine else 0)
    cube(m, WHITEWASH, -190, 750, -900, 190, 800, -640, 'd', 20 if fine else 0)
    for z in (-250, 300):
        cube(m, dye(200, 60, 30, .8), -252, 700, z-22, 252, 757, z+22, 'd')
    return m


def on_duty(out):
    """Some of the large vans and lorries that stand about in the city are these instead: the same length, another trade. out: pack.City."""
    n, u = out.number, lambda t: np.array((float(t['p'][0]), float(t['p'][2])))/1024
    vans, lorries = ([t for t in out.things if int(t['mesh']) == n[k] and t['far'] > 0] for k in ('van_large', 'lorry_skip'))

    def turns(t, kind, tint):
        t['mesh'], t['tint'] = n[kind], tint
    for at in ((337.4, 87.5), (110., 250.), (404., 290.)):      # by the pier, by the meadows, by the ferry
        if vans:
            k = min(range(len(vans)), key=lambda i: np.linalg.norm(u(vans[i])-at))
            turns(vans.pop(k), 'ice_van', 0xFCD6E8EE)
    for i, t in enumerate(vans[4::9]):
        turns(t, 'minibus', 0xFB783E1E)
    for t in lorries[1::4]:
        turns(t, 'breakdown', 0xF716A0D6)


WORK = dict(motorcoach=coach, minibus=minibus, ice_van=ice_van, breakdown=breakdown, tractor=tractor, farm_trailer=farm_trailer)


def _alone(make):
    return lambda fine: make(0 if fine else 1).finish()


PROPS = {'tractor_plough': (_alone(plough), 160, None), 'triangle': (triangle, 60, None), 'stretcher': (stretcher, 90, None)}
