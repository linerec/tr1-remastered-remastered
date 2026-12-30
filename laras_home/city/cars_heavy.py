"""Large vans, buses, lorries, a milk float, a caravan and a trailer. See carbody.py for the way they are drawn."""
import math
from random import Random

import numpy as np
from shapely.geometry import box

from bodywork import (AMBER, BLACK, BLUE, CHROME, CLEAR, GREY, INSIDE, LINING, MM, PAINT, RED, RUBBER, SEAT, SILVER, WHITE, Line, Shell, bar, both, circle,
                      cube, dye, prism, put, rect, shape, turned)
from carbody import AMBULANCE, BLIND, FIRE, HOLE, STEEL, Car, blot, plate, seat, wheel, words
from mesh import Mesh

BIG = 19000
CREAM, WHITEWASH = dye(226, 214, 176, .16), dye(222, 222, 216, .16)
ORANGE, NAVY, GOLD, YELLOW = dye(222, 84, 20, .3), dye(20, 32, 84, .3), dye(206, 160, 40, .3), dye(214, 160, 22, .4)
FRAME, PLANK, ALU = dye(34, 35, 37, .7), dye(108, 88, 62, .9), dye(168, 170, 172, .4)
CLOTH = dye(120, 44, 40, .95, False, True)


def solid(m, mat, x, y0, z0, y1, z1, lod=0, bevel=14., skip=''):
    """A box across the vehicle's middle."""
    return cube(m, mat, -x, y0, z0, x, y1, z1, skip, bevel if lod == 0 else 0.)


def big_mirrors(c, x, y, z, h=300, w=190):
    """Upright mirrors on arms, for whoever sits high."""
    if c.fine:
        bar(c.half, BLACK, [(x-20, y+h*.55, z-30), (x+90, y+h*.6, z+20), (x+110, y, z+20), (x-20, y-h*.55, z-30)], 11, 4, False)
    cube(c.half, BLACK, x+40, y-h/2, z-10, x+40+w, y+h/2, z+50, '', 12 if c.fine else 0)
    if c.fine:
        put(c.half, CHROME, [(x+52, y-h/2+14, z-11), (x+52, y+h/2-14, z-11), (x+28+w, y+h/2-14, z-11), (x+28+w, y-h/2+14, z-11)])


def mudguard(m, mat, z, R, x0, x1, lod, r=70, a0=.08, a1=.92):
    """A sheet bent over a wheel."""
    n = 8 if lod == 0 else 4
    t = np.linspace(math.pi*a0, math.pi*a1, n+1)
    for s in (1, -1):
        for a, b in zip(t[:-1], t[1:]):
            q = [(s*x1, R+(R+r)*math.sin(a), z+(R+r)*math.cos(a)), (s*x1, R+(R+r)*math.sin(b), z+(R+r)*math.cos(b)),
                 (s*x0, R+(R+r)*math.sin(b), z+(R+r)*math.cos(b)), (s*x0, R+(R+r)*math.sin(a), z+(R+r)*math.cos(a))]
            q = q if s < 0 else q[::-1]
            put(m, mat, q, .8)
            if lod == 0:
                put(m, mat, q[::-1], .5)


def tail(c, z, y, w, age=1, bar_=True):
    """A lorry's rear: a beam with lamps and the plate."""
    m = c.one
    solid(m, FRAME, w, y, z, y+130, z+60, 1)
    for s in (-1, 1):
        for x, k in ((w-90, RED), (w-200, AMBER), (w-310, WHITE)):
            if c.lod < 2:
                name, uv = k
                m.poly(np.array([(s*x+50, y+16, z-3), (s*x-50, y+16, z-3), (s*x-50, y+114, z-3), (s*x+50, y+114, z-3)], float)*MM, name, 1.,
                       [(uv[0]+u, v) for u, v in ((-.4, 0), (.4, 0), (.4, 1), (-.4, 1))])
    if c.lod < 2:
        plate(m, y+10, z-4, False, age)
    c.sockets['plate_rear'] = (0, y+10, z-4)


# ------------------------------------------------------------------------------------------------ vans
def van_front(lod, back, wheels='steel', age=1, wb=3000):
    """The large van's front; back: where its body ends."""
    zf = wb/2
    body = Shell(Line((230, 905), (300, 950, 20), (700, 978, 90), (1000, 972, 60), (1210, 948)),
                 Line((230, zf+680), (420, zf+790, 40), (700, zf+800, 60), (980, zf+730)), Line((230, back+30), (420, back, 20), (1210, back+2)), back+240, zf+400,
                 Line((back-30, 1190), (zf-200, 1180, 100), (zf+60, 1150, 100), (zf+550, 1040, 200), (zf+820, 930)),
                 nf=5.5, nr=16., crown=26, rho=44, taper=Line((back, 6), (back+1100, 0, 700), (zf-400, 0, 600), (zf+800, 90)), bowf=70, bowr=6, at=700)
    cabin = Shell(Line((1130, 930), (1600, 912, 250), (2230, 852)), Line((1150, zf+300), (1550, zf, 220), (2180, zf-380)), Line((1150, back+16), (2180, back+50)),
                  back+170, zf-500, Line((back, 2196), (back+290, 2230, 100), (zf-1100, 2250, 500), (zf-600, 2236, 250), (zf-260, 2150)),
                  nf=7., nr=18., crown=40, rho=62, bowf=70, bowr=6, at=1160)
    c = Car(lod, body, cabin, wb, 330, 195, 930, low=250, gap=(46, 42), wheels=wheels)
    ws = lambda y, k=0.: float(cabin.front(y))-76-k
    d0, d1 = zf-410, zf-1360
    c.side(box(-BIG, 0, BIG, 330), BLACK)
    c.gap([(d0, 250), (d0, 1130), (ws(1130, 60), 1130), (ws(1880, 60), 1880), (d1, 1880), (d1, 250)])
    c.window(shape((ws(1230, 130), 1230), (ws(1830, 128), 1830), (d1+66, 1830), (d1+66, 1230), r=26))
    c.window(shape((-10, 1206), (800, 1206), (716, 1850), (-10, 1872), r=0), 'front', 24, HOLE)
    c.front(shape((-10, 700), (470, 700), (480, 900), (-10, 910)), HOLE, -6.)
    if c.fine:
        for y in (724, 766, 808, 850):
            c.front(box(-10, y, 470, y+18), BLACK, -2.)
    c.lamp(c.on_front(rect(500, 700, 780, 900, 20)), CLEAR)
    c.lamp(c.round(792, zf+560, 710, 900), AMBER)
    c.lid_gap([(0, zf+690), (560, zf+640), (780, zf+480), (820, zf+240)])
    c.gap([(0, 930), (BIG, 930)], 7., 'front', False)
    c.bumper(True, 480, [(-20, 300), (30, 306), (62, 340), (70, 520), (60, 600), (-10, 616)], zf+390)
    c.side(box(back, 560, zf-400, 610).difference(c.holes.buffer(20)), BLACK, 8.)
    c.number(True, 420, age)
    c.handles((d1+130,), 1080)
    c.inside(d1-40, zf+100, 520, 1190, 860, (zf-850, 440), None, (zf-30, 1200), INSIDE, h=640, wide=540)
    c.wipers(((-160, 1206), (-690, 1236)), ((560, 1206), (30, 1232)))
    if c.fine:
        put(c.one, GREY, [(-900, 520, d1-40), (900, 520, d1-40), (850, 2200, d1-40), (-850, 2200, d1-40)], .8)       # bulkhead
    big_mirrors(c, 930, 1370, zf-60, 240, 170)
    return c


def van_large(lod=0):
    """A long panel van with a sliding door, about 1992."""
    c = van_front(lod, -2590)
    if c.fine:
        c.gap([(110, 420), (110, 1880), (-1130, 1880), (-1130, 420), (110, 420)], side=1)
        c.wall.add(c.on(box(-2380, 1500, -1130, 1530), True), BLACK, -3., side=1)
        for a, b in ((-60, -1080), (-1210, -2440)):
            c.wall.add(c.on(rect(b, 1290, a, 2060, 50).difference(rect(b+8, 1298, a-8, 2052, 44)), True), dye(70, 70, 72, .5), -3.)
        c.gap([(0, 1190), (0, 2200)], 9., 'rear', True, False)
        c.gap([(0, 420), (0, 1200)], 9., 'rear', False)
        for y in (820, 1300, 2000):
            cube(c.half, BLACK, 800, y, -2604, 930, y+44, -2570, 'f')
        c.rear(box(-90, 960, 90, 1040), BLACK, 4.)
    c.window(rect(80, 1400, 720, 1960, 40, 1), 'rear', 16)
    c.lamp(c.on_rear(box(840, 860, 940, 1100)), RED)
    c.lamp(c.on_rear(box(840, 740, 940, 856)), AMBER)
    c.bumper(False, 480, [(-20, 330), (60, 336), (70, 480), (-10, 500)], -1500-376)
    c.lip()
    c.shadow()
    c.number(False, 640, 1)
    if c.fine:
        bar(c.one, GREY, [(-600, 300, -2200), (-600, 300, -2660)], 28, 7)
    c.sockets['exhaust'] = (-600, 300, -2660)
    return c


def ambulance(lod=0, apart=False):
    """A van's front with a box for the patient. apart: its rear doors by themselves, in .loose."""
    c = van_front(lod, 60, 'white', 2, 3300)
    shell = Shell(Line((430, 1020), (500, 1050, 30), (1500, 1056), (2640, 1030)), 210, Line((430, -2960), (2640, -2930)), -2800, 60, Line((-3000, 2690), (200, 2700)),
                  nf=12., nr=12., crown=22, rho=70, at=700)
    b = Car(lod, shell, None, 3300, 330, 195, 1034, low=430, gap=(60, 60), axles=[(-1650, 1)], wheels='white')
    for y0, y1, k in ((900, 1090, ORANGE), (1100, 1124, NAVY)):
        b.side(box(-BIG, y0, BIG, y1), k, 1.)
        b.rear(box(-10, y0, BIG, y1), k, 1.)
    b.side(box(-BIG, 0, BIG, 560), BLACK)
    b.window(rect(-1700, 1500, -900, 1960, 40), 'side', 18, body=True)
    b.window(rect(90, 1450, 760, 2020, 40), 'rear', 18, body=True)
    b.gap([(0, 560), (0, 2580)], 9., 'rear')
    b.gap([(0, 2580), (880, 2580), (880, 560)], 8., 'rear')
    b.gap([(-250, 560), (-250, 2330), (-1000+230, 2330), (-1000+230, 560)], side=1)
    b.behind['door_rear'] = (b.on_rear(box(0, 566, 874, 2574)), (872., 0., float(shell.rear(1200))+20), 100.)
    b.lamp(b.on_rear(box(910, 860, 1010, 1080)), RED)
    b.lamp(b.on_rear(box(910, 740, 1010, 856)), AMBER)
    b.lamp(b.on_side_box(-2700, 2430, -2560, 2520), BLUE, 6., look='z')
    b.lamp(b.on_side_box(-120, 2430, 20, 2520), BLUE, 6., look='z')
    b.lip(BLACK)
    if lod < 2:
        b.text(AMBULANCE, -1000, 2120, -2700, 2360, 'side', False, 6., 2, 1)
        b.text(AMBULANCE, -2700, 2120, -1000, 2360, 'side', False, 6., 2, -1)
        word, b.one = b.one, Mesh()
        b.text(AMBULANCE, 640, 2160, -640, 2340, 'rear', False, 6., 2)                                          # half of it on either door
        word, b.one = b.one, word
        if not apart:
            b.one.add(word)
        c.text(AMBULANCE, -560, 1950, 560, 2070, 'front', True, 5., 4)
        if c.fine:                                                      # inside: a floor, a couch, lockers
            for q in ([(-1000, 700, -2900), (-1000, 700, 150), (1000, 700, 150), (1000, 700, -2900)],):
                put(b.one, GREY, q, .7)
            cube(b.one, SEAT, -350, 1000, -2700, 300, 1120, -700, '')
            cube(b.one, dye(200, 200, 194, .5), -1020, 700, -2700, -640, 1900, -300, 'l')
    for s in (-1, 1):                                                   # blue lights over the cab
        x0, x1 = sorted((s*300, s*860))
        cube(c.one, BLUE, x0, 2700, -60, x1, 2830, 110, 'd', 16 if c.fine else 0)
    b.shadow(z0=-2900, z1=-300)
    cab = c
    cab.lip()
    cab.axles = [cab.axles[0], (-1650, 1)]
    cab.sizes = [(330, 195, 930), (330, 195, 1034)]
    cab.sockets.update(beacon_left=(580, 2765, 25), beacon_right=(-580, 2765, 25), exhaust=(-700, 330, -1200))
    solid(b.one, BLACK, 980, 430, -3080, 556, -2930, lod)               # the step, with the plate on it
    b.number(False, 437, 2, out=-3080*-1-2954)
    if c.fine:
        put(b.one, GREY, [(-1000, 556, -2935), (1000, 556, -2935), (1000, 700, -2900), (-1000, 700, -2900)][::-1], .8)
    cab.shadow(z0=300)
    if apart:
        body, cab.loose = b.split()
        for f in word.f if lod < 2 else ():
            m, at, *_ = cab.loose['door_rear_left' if f[0][:, 0].mean() > 0 else 'door_rear_right']
            m.f.append((f[0]-np.array(at)*MM, *f[1:]))
        cab.one.add(body)
    else:
        cab.one.add(b.finish(wheels=False))
    cab.extent = (2475, -3080, 2830)
    return cab


# ------------------------------------------------------------------------------------------------ milk
def milk_float(lod=0):
    """Electric, open at the sides, gone by breakfast."""
    f = lod == 0
    shell = Shell(Line((300, 780), (360, 812, 20), (900, 826, 60), (2060, 780)), Line((300, 2330), (900, 2360, 200), (1900, 2230)), 1290, 1300, 2150,
                  Line((1200, 2110), (2400, 2110)), nf=5., nr=20., crown=26, rho=70, bowf=60, bowr=2, at=700)
    c = Car(lod, shell, None, 2700, 262, 155, 800, low=300, gap=(40, 44), arched=1, wheels='steel')
    c.window(shape((-10, 1130), (690, 1130), (650, 1900), (-10, 1920), r=0), 'front', 20, body=True)
    c.gap([(2010, 330), (2010, 2000)])
    c.window(shape((2120, 1150), (2090, 1890), (1420, 1890), (1420, 1150), r=30), 'side', 18, body=True)
    c.gap([(1350, 330), (1350, 2000), (2010, 2000)])
    c.lamp(c.on_front(circle(560, 720, 84, 14 if f else 8)), CLEAR, 3.)
    c.lamp(c.on_front(circle(560, 560, 40, 10 if f else 6)), AMBER, 3.)
    c.front(box(-10, 940, BIG, 975), CREAM, 2.)
    c.side(box(-BIG, 940, BIG, 975), CREAM, 2.)
    c.bumper(True, 420, [(-20, 340), (40, 346), (50, 450), (-10, 460)], 1660)
    c.lip()
    c.number(True, 470, 0, out=9)
    c.inside(1300, 2230, 520, 1120, 760, (1620, 340), None, (2230, 1080), INSIDE, h=560, wide=460)
    c.wipers(((60, 1134), (-420, 1160)),)
    m = c.one
    z0, z1 = -2350, 1280
    solid(m, PAINT, 850, 640, z0, 800, z1, 1)                                 # the deck, batteries under it
    solid(m, FRAME, 700, 300, -700, 640, 900, 1)
    solid(m, CREAM, 870, 2060, z0-60, 2130, z1+20, lod, 20)
    for z in (z0+30, -560, z1-60):
        for s in (-1, 1):
            cube(m, SILVER, s*820-18, 800, z-18, s*820+18, 2060, z+18, 'ud')
    if lod < 2:
        r = Random(3)
        crate = [dye(40, 70, 130, .6), dye(150, 40, 34, .6), dye(40, 96, 62, .6)]
        for j in range(8 if f else 4):
            z = z0+60+(j if f else 2*j)*440
            for i in range(5):
                n = r.choice((2, 3, 3, 2, 1))
                if r.random() < .12:
                    continue
                x = -800+i*324
                k = r.choice(crate)
                for t in range(n if f else 1):
                    y = 805+t*290
                    h = 285 if f else 290*n-5
                    cube(m, k, x, y, z, x+305, y+h, z+(415 if f else 855), 'd')
                if f:
                    for q in range(3):
                        cube(m, WHITEWASH, x+30+q*90, 805+n*290-8, z+30, x+95+q*90, 805+n*290+26, z+385, 'd')
    tail(c, z0-30, 560, 760, 0)
    mudguard(m, FRAME, -1350, 262, 640, 850, lod, 50)
    big_mirrors(c, 800, 1500, 2120, 220, 150)
    blot(m, 800, -2300, 2250)
    c.sockets['exhaust'] = (0, 0, 0)
    c.extent = (2360, z0-60, 2130)
    return c


# ------------------------------------------------------------------------------------------------ buses
def bus_seats(m, rows, x, y, mat=CLOTH, w=860):
    for z in rows:
        for s in (-1, 1):
            c = s*(x-w/2)
            prism(m, mat, [(z+220, y+360), (z+230, y+450), (z-160, y+440), (z-230, y+950), (z-290, y+950), (z-230, y+360)], c-w/2, c+w/2, .8)


def slab(m, mat, x0, z0, x1, z1, y, ao=.62, under=None):
    """A floor, and the ceiling it is for those below."""
    put(m, mat, [(x0, y, z0), (x0, y, z1), (x1, y, z1), (x1, y, z0)], ao)
    put(m, under or mat, [(x0, y-32, z0), (x1, y-32, z0), (x1, y-32, z1), (x0, y-32, z1)], ao)


def double_inside(m):
    """Both decks as one sees them from a seat: floors, the stair behind the driver, bulkheads, poles, lights in the ceilings."""
    from carbody import steering
    wear, step, tubes = dye(58, 60, 66, .9, False, True), dye(150, 150, 146, .5, False, True), dye(232, 232, 222, .5, False, True)
    slab(m, wear, -1205, -3880, 1205, 4640, 700, .6)
    hole = (-1205, 1650, -560, 3050)                        # x z x z: where the stair comes up
    for x0, z0, x1, z1 in ((-1205, -4480, 1205, hole[1]), (hole[2], hole[1], 1205, hole[3]), (-1205, hole[3], 1205, 4600)):
        slab(m, wear, x0, z0, x1, z1, 2420, .6, LINING)
    # the lower deck
    put(m, LINING, [(-1205, 700, -3870), (1205, 700, -3870), (1205, 1480, -3870), (-1205, 1480, -3870)], .7)
    put(m, LINING, [(-1205, 1480, -4540), (-1205, 1480, -3870), (1205, 1480, -3870), (1205, 1480, -4540)], .75)          # the engine's lid
    bus_seats(m, [-3300+i*790 for i in range(6)], 1190, 700)
    for s, z in ((1, -2650), (-1, -2650), (1, 2350)):       # over the wheels
        cube(m, LINING, min(s*640, s*1206), 700, z-590, max(s*640, s*1206), 1110, z+590, 'd', 30)
    prism(m, CLOTH, [(1750, 1060), (1760, 1150), (1370, 1140), (1300, 1650), (1240, 1650), (1300, 1060)], 330, 1190, .8)
    n = 8                                                   # eight steps up, forwards to rearwards, under them a cupboard
    for i in range(n):
        y0, y1, z = 700+215*i, 915+215*i, 3180-190*i
        put(m, step, [(-1200, y1, z-200), (-1200, y1, z), (-590, y1, z), (-590, y1, z-200)], .8)
        put(m, YELLOW, [(-1200, y1+2, z-26), (-1200, y1+2, z), (-590, y1+2, z), (-590, y1+2, z-26)], .9)
        put(m, wear, [(-1200, y0, z), (-1200, y1, z), (-590, y1, z), (-590, y0, z)][::-1], .7)
        for x, k in ((-588, 1), (-592, -1)):
            put(m, LINING, [(x, y0, z-200), (x, y1+60, z-200), (x, y1+60, z), (x, y0, z)][::k], .8)
        if i:
            put(m, LINING, [(-588, 700, z-200), (-588, y0, z-200), (-588, y0, z), (-588, 700, z)], .8)
    put(m, LINING, [(-1205, 700, 1650), (-1205, 2390, 1650), (-588, 2390, 1650), (-588, 700, 1650)], .7)
    seat(m, -620, 3850, 1000, 500, 640)
    prism(m, INSIDE, [(4300, 700), (4260, 1240), (4640, 1240), (4640, 700)], -1150, -150)
    cube(m, INSIDE, -1190, 700, 3420, -100, 2200, 3450)
    cube(m, INSIDE, -160, 700, 3450, -100, 1500, 4200)
    cube(m, GREY, -110, 1240, 4180, 190, 1560, 4400, '', 14)                               # the ticket machine
    steering(m, -620, 1475, 4240, 235, 46.)
    for x, zz in ((1100, 3440), (100, 3440), (1000, 2900), (-300, 1000), (300, -1200), (300, 1000), (-300, -1200)):
        bar(m, YELLOW, [(x, 700, zz), (x, 2380, zz)], 17, 5, False)
    for s in (-1, 1):
        bar(m, YELLOW, [(s*300, 2200, -3600), (s*300, 2200, 1500 if s < 0 else 3300)], 15, 5, False)
        cube(m, tubes, min(s*560, s*640), 2372, -3400, max(s*560, s*640), 2388, 1500, 'u')
    # the upper deck
    bus_seats(m, [-4000+i*800 for i in range(7)], 1190, 2420)
    for z in (1600, 2400, 3200, 3950):                      # beside the stair there are seats on one side only
        prism(m, CLOTH, [(z+220, 2780), (z+230, 2870), (z-160, 2860), (z-230, 3370), (z-290, 3370), (z-230, 2780)], 330, 1190, .8)
    prism(m, CLOTH, [(4170, 2780), (4180, 2870), (3790, 2860), (3720, 3370), (3660, 3370), (3720, 2780)], -1190, -330, .8)
    for x0, z0, x1, z1 in ((hole[0], hole[1], hole[2], hole[1]), (hole[2], hole[1], hole[2], hole[3])):       # the rail round the hole
        bar(m, YELLOW, [(x0, 3300, z0), (x1, 3300, z1)], 17, 5)
        for t in (0, .5, 1):
            bar(m, YELLOW, [(x0+(x1-x0)*t, 2420, z0+(z1-z0)*t), (x0+(x1-x0)*t, 3300, z0+(z1-z0)*t)], 15, 5, False)
        q = [(x0, 2430, z0), (x1, 2430, z1), (x1, 3150, z1), (x0, 3150, z0)]
        put(m, LINING, q, .8)
        put(m, LINING, q[::-1], .8)
    for s in (-1, 1):
        cube(m, tubes, min(s*700, s*780), 4222, -4000, max(s*700, s*780), 4240, 4000, 'u')
        for z in (-3200, -1600, 0):
            bar(m, YELLOW, [(s*330, 2900, z), (s*330, 4240, z)], 14, 5, False)
    bar(m, YELLOW, [(-1100, 2980, 4560), (1100, 2980, 4560)], 17, 5)                        # and before the front seats
    cube(m, INSIDE, -1150, 2420, 4500, 1150, 2760, 4600, '')


def bus_double(lod=0):
    """The town's double-decker: entrance ahead of the front wheels, engine behind."""
    f = lod == 0
    body = Shell(Line((320, 1195), (390, 1244, 30), (4000, 1238), (4350, 1180)), Line((320, 4800), (480, 4880, 60), (1000, 4900, 100), (2300, 4870, 200), (4350, 4760)),
                 Line((320, -4560), (480, -4600, 40), (4350, -4550)), -4350, 4380, Line((-4700, 4330), (5000, 4330)),
                 nf=4.6, nr=9., crown=56, rho=130, bowf=110, bowr=24, at=900)
    c = Car(lod, body, None, 5000, 490, 280, 1225, low=330, gap=(80, 76), axles=[(2350, 1), (-2650, 2)], wheels='truck', rim=.56)
    c.side(box(-BIG, 0, BIG, 560), BLACK)
    c.side(box(-BIG, 2130, BIG, 2720), CREAM)
    c.front(box(-10, 2130, BIG, 2720), CREAM)
    c.rear(box(-10, 2130, BIG, 2720), CREAM)
    c.side(box(-BIG, 1150, BIG, 1180), CREAM)
    k = dict(body=True)
    # lower windows: the driver's side whole, the door on the other
    zs = [(-4260, -3080), (-2990, -1780), (-1690, -480), (-390, 820), (910, 2120), (2210, 3380)]
    for i, (a, b) in enumerate(zs):
        if i == 0:
            c.window(rect(a+400, 1290, b, 2050, 70), 'side', 22, side=0, **k)
        else:
            c.window(rect(a, 1230, b, 2050, 70), 'side', 22, **k)
        if f and i:
            c.side(box(a+30, 1810, b-30, 1822), SILVER, 2.)
    c.window(shape((3560, 1230), (3560, 2050), (4380, 2050), (4540, 1230), r=50), 'side', 22, side=-1, **k)
    c.window(rect(3480, 460, 3920, 2090, 50), 'side', 26, side=1, **k)
    c.window(rect(3970, 460, 4410, 2090, 50), 'side', 26, side=1, **k)
    for a, b in ((-4280, -3080), (-2990, -1780), (-1690, -480), (-390, 820), (910, 2120), (2210, 3380), (3470, 4460)):
        c.window(rect(a, 2800, b, 3560, 70), 'side', 22, **k)
        if f:
            c.side(box(a+30, 3330, b-30, 3342), SILVER, 2.)
    c.window(shape((30, 1160), (1130, 1160), (1130, 2060), (30, 2090), r=60), 'front', 24, **k)
    c.window(shape((30, 2790), (1130, 2790), (1100, 3560), (30, 3600), r=60), 'front', 24, **k)
    c.window(rect(-90, 2800, 960, 3520, 70), 'rear', 24, **k)
    c.window(rect(-90, 1500, 860, 2050, 70), 'rear', 24, **k)
    c.front(box(-10, 2210, 800, 2560), HOLE, -2.)
    c.front(shape((-10, 640), (420, 640), (380, 840), (-10, 840)), HOLE, -3.)
    c.lamp(c.on_front(circle(840, 730, 95, 14 if f else 8)), CLEAR, 2.)
    c.lamp(c.on_front(circle(620, 730, 80, 14 if f else 8)), CLEAR, 2.)
    c.lamp(c.on_front(circle(1030, 760, 50, 10 if f else 6)), AMBER, 2.)
    c.lamp(c.on_rear(box(960, 900, 1080, 1180)), RED)
    c.lamp(c.on_rear(box(960, 760, 1080, 890)), AMBER)
    if f:
        for y in range(640, 1400, 64):
            c.rear(box(-10, y, 860, y+26), HOLE, -4.)
        c.gap([(-4540, 1450), (-3900, 1450), (-3900, 600)], 8.)
        for a, b in ((-1700, -400), (-300, 1000)):
            c.gap([(a, 620), (a, 1100), (b, 1100), (b, 620)], 7.)
    c.bumper(True, 420, [(-20, 330), (24, 340), (30, 540), (-10, 560)], 3000)
    c.bumper(False, 420, [(-20, 330), (24, 340), (30, 540), (-10, 560)], -3300)
    c.lip(BLACK)
    c.shadow(z0=-4500, z1=4750, spread=260)
    m = c.one
    if lod < 2:
        c.text(BLIND, -740, 2260, 740, 2510, 'front', False, 4., 6)
        c.text(BLIND, 500, 2260, -500, 2440, 'rear', False, 4., 2)
        for s in (-1, 1):                                             # advertisements between the decks
            for i in range(3):
                a = 1900-i*1450
                q = [(s*1249, 2170, a), (s*1249, 2170, a-1200), (s*1248, 2690, a-1200), (s*1248, 2690, a)]
                q = q if s > 0 else [q[1], q[0], q[3], q[2]]
                m.poly(np.array(q)*MM, 'poster', 1., [(i, 0), (i+1, 0), (i+1, 1), (i, 1)])
    c.number(True, 420, 1, out=8)
    c.number(False, 640, 1, out=14)
    if f:
        double_inside(m)
    c.wipers(((250, 1120), (900, 1500)), ((-900, 1120), (-250, 1500)), r=9.)
    big_mirrors(c, 1160, 1900, 4760, 330, 200)
    c.sockets.update(door=(1244, 560, 3950), seat_driver=(-620, 1250, 3850), exhaust=(-900, 400, -4600))
    c.extent = (4900, -4600, 4330)
    return c


def bus_single(lod=0):
    """A single-decker of about 1991, large panes, a deep windscreen."""
    f = lod == 0
    body = Shell(Line((300, 1195), (370, 1240, 30), (1000, 1250), (2500, 1236), (3020, 1160)), Line((300, 5000), (480, 5090, 60), (1000, 5120, 150), (2900, 4960)),
                 Line((300, -5060), (480, -5110, 40), (2900, -5050)), -4850, 4600, Line((-5200, 2980), (5200, 2980)), nf=4.2, nr=8., crown=50, rho=150, bowf=150, bowr=40, at=900)
    c = Car(lod, body, None, 5400, 480, 270, 1225, low=310, gap=(80, 76), axles=[(2550, 1), (-2750, 2)], wheels='truck', rim=.56)
    c.side(box(-BIG, 0, BIG, 540), BLACK)
    c.side(box(-BIG, 860, BIG, 1010), CREAM)
    c.front(box(-10, 860, BIG, 1010), CREAM)
    c.rear(box(-10, 860, BIG, 1010), CREAM)
    k = dict(body=True)
    for i, (a, b) in enumerate(((-4880, -3420), (-3360, -1720), (-1660, -20), (40, 1680), (1740, 3380))):
        c.window(rect(a, 1230, b, 2400, 60), 'side', 26, HOLE, **k)
        if f:
            c.side(box(a+30, 2080, b-30, 2094), BLACK, 2.)
    c.window(shape((3480, 1230), (3480, 2400), (4560, 2400), (4700, 1230), r=50), 'side', 26, HOLE, side=-1, **k)
    c.window(rect(3520, 430, 3980, 2440, 40), 'side', 26, HOLE, side=1, **k)
    c.window(rect(4030, 430, 4490, 2440, 40), 'side', 26, HOLE, side=1, **k)
    c.window(shape((-10, 1130), (1140, 1130), (1120, 2320), (-10, 2340), r=0), 'front', 26, HOLE, **k)
    c.window(rect(-90, 1450, 1020, 2300, 70), 'rear', 26, HOLE, **k)
    c.front(box(-10, 2420, 820, 2720), HOLE, -2.)
    c.lamp(c.on_front(rect(700, 640, 1060, 800, 30)), CLEAR, 2.)
    c.lamp(c.round(1080, 4700, 640, 800), AMBER)
    c.lamp(c.on_rear(box(960, 760, 1090, 1100)), RED)
    c.lamp(c.on_rear(box(960, 620, 1090, 750)), AMBER)
    if f:
        for y in range(620, 850, 50):
            c.rear(box(-10, y, 800, y+20), HOLE, -4.)
        for a, b in ((-1700, -400), (-300, 1000)):
            c.gap([(a, 600), (a, 850), (b, 850), (b, 600)], 7.)
    c.bumper(True, 420, [(-20, 310), (30, 320), (44, 560), (-10, 580)], 3200)
    c.bumper(False, 420, [(-20, 310), (30, 320), (44, 560), (-10, 580)], -3400)
    c.lip(BLACK)
    c.shadow(z0=-5000, z1=4950, spread=260)
    m = c.one
    if lod < 2:
        c.text(BLIND, -780, 2450, 780, 2690, 'front', False, 4., 6)
        c.text(BLIND, 510, 2430, -510, 2640, 'rear', False, 4., 2)
    c.number(True, 430, 2, out=9)
    c.number(False, 480, 2, out=9)
    if f:
        tubes = dye(248, 246, 234, .25, False, True)
        slab(m, dye(52, 54, 60, .92, False, True), -1205, -5000, 1205, 4740, 640, .6)
        put(m, LINING, [(-1205, 640, -4980), (1205, 640, -4980), (1205, 1455, -4980), (-1205, 1455, -4980)], .7)
        slab(m, LINING, -1030, -4680, 1030, 4350, 2852, .8)
        for s in (-1, 1):
            cube(m, tubes, min(s*570, s*670), 2832, -4550, max(s*570, s*670), 2862, 3900, 'u')
        bus_seats(m, [-4450+i*800 for i in range(9)], 1190, 640, dye(44, 60, 104, .95, False, True))
        seat(m, -620, 4000, 900, 500, 640)
        prism(m, INSIDE, [(4450, 640), (4410, 1180), (4840, 1180), (4840, 640)], -1150, -100)
        cube(m, INSIDE, -1190, 640, 3500, -100, 1700, 3530)
        cube(m, INSIDE, -160, 640, 3530, -100, 1480, 4300)
        cube(m, GREY, -110, 1180, 4240, 180, 1500, 4460, '', 14)
        from carbody import steering
        steering(m, -620, 1445, 4330, 235, 46.)
        for x, zz in ((1100, 3440), (100, 3440), (-300, 1000), (300, -1200)):
            bar(m, YELLOW, [(x, 640, zz), (x, 2900, zz)], 17, 5, False)
    c.wipers(((200, 1150), (950, 1560)), ((-950, 1150), (-200, 1560)), r=9.)
    big_mirrors(c, 1150, 2050, 4860, 330, 200)
    c.sockets.update(door=(1244, 540, 4000), seat_driver=(-620, 1150, 4000), exhaust=(-900, 380, -5110))
    c.extent = (5120, -5110, 2980)
    return c


# ------------------------------------------------------------------------------------------------ lorries
def lorry_cab(lod, half, front, deep, low, top, wb, R, T, axles, age=1, crew=0, white=False):
    """A cab over the engine. deep: its length, crew: how much longer behind the doors."""
    back = front-deep-crew
    h = top-low
    glass0, glass1 = low+h*.50, low+h*.86
    body = Shell(Line((low, half-40), (low+60, half, 20), (glass0, half), (top, half-90)), Line((low, front-30), (low+140, front, 40), (glass0, front-20, 80), (top, front-240)),
                 Line((low, back), (top, back+10)), back+110, front-260, Line((back, top-10), (front-900, top, 300), (front, top-50)),
                 nf=5., nr=16., crown=30, rho=90, bowf=50, bowr=2, at=low+h*.3)
    c = Car(lod, body, None, wb, R, T, half-10, low=low, gap=(70, 66), axles=axles, arched=1, wheels='truck', rim=.60)
    zf = axles[0][0]
    d0, d1 = front-190, front-deep+120
    k = dict(body=True)
    c.window(shape((-10, glass0), (half-130, glass0), (half-200, glass1), (-10, glass1+16)), 'front', 24, HOLE, **k)
    c.window(shape((d0-60, glass0), (d0-60, glass0+h*.10), (d0-210, glass1-10), (d1+80, glass1-10), (d1+80, glass0), r=30), 'side', 20, HOLE, **k)
    c.gap([(d0, low+h*.12), (d0, glass0), (d0-150, glass1+50), (d1, glass1+50), (d1, low+h*.16)])
    if crew:
        c.window(rect(d1-crew+20, glass0, d1-90, glass1-10, 30), 'side', 20, HOLE, **k)
        c.gap([(d1-20, glass1+50), (d1-crew-20, glass1+50), (d1-crew-20, low+h*.14)])
    c.front(shape((-10, low+h*.15), (half*.62, low+h*.15), (half*.62, low+h*.40), (-10, low+h*.40)), HOLE, -4.)
    if c.fine:
        for i in range(5):
            y = low+h*(.165+.048*i)
            c.front(box(-10, y, half*.62, y+h*.022), GREY, -1.)
        c.gap([(0, low+h*.44), (half-60, low+h*.44)], 7., 'front')
    c.bumper(True, low+100, [(-20, low-170), (30, low-164), (52, low+30), (44, low+130), (-10, low+140)], zf+R+110, BLACK if not white else WHITEWASH)
    z = c.face(True, low-120, low+80)+2
    for s in (-1, 1):
        for x, w, mat in ((half-330, 200, CLEAR), (half-150, 100, AMBER)):
            name, uv = mat
            if lod < 2:
                a = s*x
                q = np.array([(a-w/2, low-110, z), (a+w/2, low-110, z), (a+w/2, low+20, z), (a-w/2, low+20, z)], float)
                c.one.poly(q*MM, name, 1., [(uv[0]+u, v) for u, v in ((-.4, 0), (.4, 0), (.4, 1), (-.4, 1))])
    c.lip(BLACK)
    c.number(True, low-110, age, out=4)
    c.handles((d1+110,), low+h*.40)
    c.inside(back+30, front-140, low+80, glass0-10, half-110, (zf-60, half*.52), None, (front-260, glass0-10), INSIDE, h=640, wide=480)
    c.wipers(((-half*.1, glass0+6), (-half*.72, glass0+60)), ((half*.7, glass0+6), (half*.08, glass0+60)), r=8.)
    big_mirrors(c, half-30, low+h*.66, front-230, 340, 190)
    if c.fine:
        for y in (low-90, low-300) if low > 700 else (low-90,):       # steps, behind the wheel
            cube(c.half, FRAME, half-240, y, zf-R-430, half-20, y+30, zf-R-110, '')
    c.sockets['seat_driver'] = (-half*.52, low+330, zf-60)
    return c


def chassis(c, z0, z1, y, w=420):
    """Rails, tanks and the prop shaft's shadow."""
    for s in (-1, 1):
        cube(c.one, FRAME, s*w-40, y-200, z0, s*w+40, y, z1, '')
    if c.lod < 2:
        a = c.axles[0][0]-1500
        cube(c.one, FRAME, -1040, y-520, a-700, -560, y-120, a, '', 30 if c.fine else 0)
        turned(c.one, [(0, 560), (210, 560), (210, 1030), (0, 1030)], 12 if c.fine else 6, SILVER, (0, y-330, a-350))
    solid(c.one, RUBBER, w, y-230, z0, y-205, z1, 1)


def lorry_box(lod=0):
    """Seven and a half tons, a box body: removals, fish, furniture."""
    f = lod == 0
    axles = [(1750, 1), (-1850, 2)]
    c = lorry_cab(lod, 1060, 2900, 1620, 640, 2360, 3600, 395, 235, axles)
    z0, z1, w, y0, y1 = -3350, 1160, 1190, 940, 3240
    chassis(c, z0+60, 1500, y0)
    m = c.one
    solid(m, WHITEWASH, w, y0, z0, y1, z1, lod, 26)
    if f:
        for s in (-1, 1):
            cube(m, ALU, s*w-14, y0-16, z0-6, s*w+14, y0+70, z1+6, '')
            cube(m, ALU, s*w-18, y1-66, z0-6, s*w+18, y1+8, z1+6, '')
            for z in (z0, z1):
                cube(m, ALU, s*w-20, y0, z-20, s*w+20, y1, z+20, 'ud')
        for i in range(1, 9):                                          # a shutter at the back
            y = y0+90+(y1-y0-160)*i/9
            put(m, dye(120, 122, 124, .5), [(1060, y, z0-2), (-1060, y, z0-2), (-1060, y+9, z0-2), (1060, y+9, z0-2)])
        cube(m, BLACK, -90, y0+110, z0-16, 90, y0+160, z0-2, 'f')
    for s in (-1, 1):                                                  # the owner's colour along the side
        q = [(s*(w+2), 1980, z1-60), (s*(w+2), 1980, z0+60), (s*(w+2), 2320, z0+60), (s*(w+2), 2320, z1-60)]
        put(m, PAINT, q if s > 0 else q[::-1])
        q = [(s*(w+2), 1880, z1-60), (s*(w+2), 1880, z0+60), (s*(w+2), 1930, z0+60), (s*(w+2), 1930, z1-60)]
        put(m, PAINT, q if s > 0 else q[::-1])
    prism(m, WHITEWASH, [(1500, 2360), (1500, 3160), (1700, 3130), (2380, 2420), (2380, 2350)], -900, 900)       # the wind deflector
    for s in (-1, 1):                                                  # side guards
        for y in (520, 720):
            cube(m, ALU, s*1120-12, y, -1300, s*1120+12, y+90, 1100, '')
    mudguard(m, FRAME, -1850, 395, 660, 1130, lod)
    tail(c, z0-10, 560, 1100)
    blot(m, 1080, -3300, 2800, spread=240)
    c.sockets.update(exhaust=(-700, 420, -900), tow=(0, 600, z0))
    c.extent = (2900, z0-10, y1)
    return c


def lorry_tipper(lod=0):
    """Seventeen tons of gravel, or less."""
    f = lod == 0
    axles = [(1900, 1), (-1750, 2)]
    c = lorry_cab(lod, 1200, 3180, 1720, 860, 2760, 3650, 505, 290, axles)
    z0, z1, y = -3000, 1300, 1150
    chassis(c, z0+100, 1700, y-40)
    m = c.one
    w0, w1, h = 1120, 1200, 1000
    steel = PAINT
    for s in (-1, 1):
        q = [(s*w0, y, z1), (s*w0, y, z0), (s*w1, y+h, z0), (s*w1, y+h, z1)]
        put(m, steel, q if s > 0 else q[::-1])
        q = [(s*(w0-60), y+60, z1-60), (s*(w1-60), y+h, z1-60), (s*(w1-60), y+h, z0+60), (s*(w0-60), y+60, z0+60)]
        put(m, STEEL, q if s > 0 else q[::-1], .6)
        q = [(s*(w1-60), y+h, z1), (s*w1, y+h, z1), (s*w1, y+h, z0), (s*(w1-60), y+h, z0)]
        put(m, steel, q if s > 0 else q[::-1])
        if lod < 2:
            for i in range(9 if f else 5):
                z = z0+60+(z1-z0-160)*i/(8 if f else 4)
                q = [(s*(w0+4), y, z), (s*(w0+74), y+70, z), (s*(w1+60), y+h-20, z), (s*(w1+4), y+h, z)]
                e = [(a, b, z+80) for a, b, _ in q]
                put(m, steel, [q[1], e[1], e[2], q[2]][::-s])
                put(m, steel, q[::s])
                put(m, steel, e[::-s])
        cube(m, steel, s*(w1+30)-50, y+h-60, z0, s*(w1+30)+50, y+h+40, z1, '')
    for z, k in ((z1, 1), (z0, -1)):
        q = [(-w0, y, z), (w0, y, z), (w1, y+h+(260 if k > 0 else 0), z), (-w1, y+h+(260 if k > 0 else 0), z)]
        put(m, steel, q[::k])
        q = [(a, b, z-k*60) for a, b, z in q]
        put(m, STEEL, q[::-k], .6)
    if lod < 2:                                                        # the load, heaped
        r = Random(5)
        nx, nz = (6, 8) if f else (3, 4)
        g = [[(-w1+80+(2*w1-160)*i/nx, y+h*.62+260*math.sin(math.pi*i/nx)*math.sin(math.pi*j/nz)+r.uniform(-30, 30)*(0 < i < nx), z0+80+(z1-z0-160)*j/nz)
              for i in range(nx+1)] for j in range(nz+1)]
        for j in range(nz):
            for i in range(nx):
                put(m, 'gravel', [g[j][i], g[j+1][i], g[j+1][i+1]])
                put(m, 'gravel', [g[j][i], g[j+1][i+1], g[j][i+1]])
        prism(m, steel, [(z1, y+h+200), (z1, y+h+260), (z1+700, y+h+300), (z1+700, y+h+250)], -1000, 1000)       # over the cab
    else:
        put(m, 'gravel', [(-w1, y+h*.8, z0), (-w1, y+h*.8, z1), (w1, y+h*.8, z1), (w1, y+h*.8, z0)])
    mudguard(m, FRAME, -1750, 505, 700, 1230, lod)
    tail(c, z0-60, 720, 1100)
    blot(m, 1180, -2950, 3050, spread=260)
    c.sockets.update(exhaust=(-900, 600, -300), tow=(0, 800, z0))
    c.extent = (3180, z0-60, y+h+300)
    return c


def lorry_skip(lod=0):
    """Lays skips down and picks them up: two arms, four chains."""
    f = lod == 0
    axles = [(1850, 1), (-1750, 2)]
    c = lorry_cab(lod, 1180, 3120, 1650, 840, 2640, 3600, 490, 280, axles)
    m = c.one
    y, z0 = 1080, -2950
    chassis(c, z0, 1700, y)
    solid(m, FRAME, 1160, y, z0, y+60, 1250, 1)
    rust, arm = dye(196, 142, 24, .6), PAINT
    p = [(-2050, y+60), (-2650, y+1050), (900, y+1050), (300, y+60)]                    # the skip, seen from the side
    if lod < 2:
        prism(m, rust, p, -880, 880, caps=True)
        put(m, HOLE, [(-820, y+1052, -2560), (-820, y+1052, 820), (820, y+1052, 820), (820, y+1052, -2560)], .5)
        r = Random(9)
        for i in range(14 if f else 6):
            x, z, s = r.uniform(-650, 650), r.uniform(-2350, 600), r.uniform(90, 260)
            k = r.choice((PLANK, dye(150, 146, 138, .9), dye(120, 56, 40, .9), dye(196, 192, 184, .8)))
            cube(m, k, x-s, y+880, z-s*1.3, x+s, y+1060+r.uniform(0, 260), z+s*1.3, 'd')
        for s in (-1, 1):
            for z in (-2300, -1500, -700, 100) if f else ():
                cube(m, rust, s*880-30, y+160, z-40, s*880+30, y+1050, z+40, '')
            cube(m, rust, s*890-50, y+980, -2680, s*890+50, y+1070, 930, '')
    else:
        prism(m, rust, p, -880, 880)
    for s in (-1, 1):
        x = s*1090
        a, b, e = (x, y+140, -500), (x, y+1500, -1150), (x, y+1720, -250)
        for q0, q1 in ((a, b), (b, e)):
            _beam(m, arm, q0, q1, 90, 150)
        _beam(m, SILVER, (x, y+200, 700), (x, y+1050, -900), 60, 60)
        cube(m, arm, x-80, y-20, -700, x+80, y+260, -250, '')
        if f:
            for z in (-2300, 560):
                bar(m, GREY, [e, (s*930, y+900, z)], 17, 4, False)
            cube(m, FRAME, x-90, 500, z0+40, x+90, y, z0+220, '')                       # stabiliser
    solid(m, arm, 1090, y+60, 1090, y+700, 1220, 1)
    mudguard(m, FRAME, -1750, 490, 680, 1200, lod)
    tail(c, z0-40, 660, 1080)
    blot(m, 1160, -2900, 3000, spread=260)
    if lod < 2:
        turned(m, [(0, -90), (90, -90), (90, 90), (0, 90)], 8, AMBER, (0, 2700, 2000))
    c.sockets.update(exhaust=(-900, 600, -300), beacon=(0, 2700, 2000), tow=(0, 700, z0))
    c.extent = (3120, z0-40, y+1720)
    return c


def _beam(m, mat, a, b, w, h):
    """A box from a to b in a plane beside the vehicle; w across it, h thick."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    d = (b-a)/np.linalg.norm(b-a)
    n = np.array([0, -d[2], d[1]])*h/2
    x = np.array([w/2, 0, 0])
    q = [[p+n+x, p+n-x, p-n-x, p-n+x] for p in (a, b)]
    for i in range(4):
        j = (i+1) % 4
        f = [q[0][i], q[0][j], q[1][j], q[1][i]]
        o = np.cross(f[1]-f[0], f[2]-f[0]) @ (sum(f)/4-(a+b)/2)
        put(m, mat, f if o > 0 else f[::-1])
    for k, s in ((0, -1), (1, 1)):
        f = q[k]
        o = np.cross(f[1]-f[0], f[2]-f[0]) @ d*s
        put(m, mat, f if o > 0 else f[::-1])


def fire_engine(lod=0):
    """A water tender with a crew cab, shutters along the sides and a ladder on the roof."""
    f = lod == 0
    axles = [(2150, 1), (-1750, 2)]
    c = lorry_cab(lod, 1200, 3500, 1550, 800, 2720, 3900, 480, 280, axles, 2, 1050, True)
    m = c.one
    z0, z1, w, y0, y1 = -3350, 880, 1230, 760, 3020
    band = lambda y, h, k: (c.side(box(-BIG, y, BIG, y+h), k, 1.), c.front(box(-10, y, BIG, y+h), k, 1.))
    band(1540, 40, GOLD)
    chassis(c, z0+60, 1000, 1000)
    solid(m, PAINT, w, y0, z0, y1, z1, lod, 40)
    for s in (-1, 1):
        q = lambda a, b, y, h, out: [(s*(w+out), y, a), (s*(w+out), y, b), (s*(w+out), y+h, b), (s*(w+out), y+h, a)][::s]
        put(m, WHITEWASH, q(z1-10, z0+10, 1190, 170, 2))
        put(m, GOLD, q(z1-10, z0+10, 1370, 30, 2))
        for a, b in ((z1-90, z1-1240), (z1-1330, z1-2830), (z1-2920, z0+90)):          # roller shutters
            low = 860 if a > -1000 or b < -2500 else 1560
            put(m, ALU, q(a, b, 1500 if low > 1000 else 1420, y1-1660 if low < 1000 else y1-1740, 3))
            if f:
                n = 14
                for i in range(n):
                    y = 1500+(y1-1700)*i/n
                    put(m, GREY, q(a, b, y, 12, 5))
                cube(m, CHROME, s*(w+16)-14, 1500, b+300, s*(w+16)+14, 1530, a-300, '')
        if lod < 2:
            a, b = (330, -220) if s > 0 else (-220, 330)
            words(m, FIRE, [(s*(w+8), 880, a), (s*(w+8), 880, b), (s*(w+8), 1095, b), (s*(w+8), 1095, a)])
        cube(m, SILVER, s*560-40, y1, z0+100, s*560+40, y1+90, z1-100, 'd')
        for a in (-330, 330):                                                         # ladders
            if s > 0:
                for x in (a-190, a+190):
                    cube(m, ALU, x-22, y1+110, z0-60, x+22, y1+210, z1-300, '')
                for i in range(14 if f else 0):
                    z = z0+100+i*270
                    bar(m, ALU, [(a-190, y1+160, z), (a+190, y1+160, z)], 15, 4, False)
    if lod < 2:
        zc = 3500-880
        for s in (-1, 1):
            x0, x1 = sorted((s*330, s*980))
            cube(m, BLUE, x0, 2716, zc-90, x1, 2866, zc+90, 'd', 18 if f else 0)
            cube(m, BLUE, s*1080-70, y1, z0+60, s*1080+70, y1+150, z0+200, 'd', 14 if f else 0)
        solid(m, SILVER, 330, 2716, zc-70, 2820, zc+70, 1, skip='d')
        put(m, ALU, [(900, 1250, z0-3), (-900, 1250, z0-3), (-900, 2500, z0-3), (900, 2500, z0-3)])
        if f:
            for i in range(13):
                y = 1250+1250*i/13
                put(m, GREY, [(900, y, z0-5), (-900, y, z0-5), (-900, y+12, z0-5), (900, y+12, z0-5)])
        words(m, FIRE, [(430, 2600, z0-4), (-430, 2600, z0-4), (-430, 2820, z0-4), (430, 2820, z0-4)])
    mudguard(m, BLACK, -1750, 480, 700, 1240, lod, 40)
    tail(c, z0-40, 600, 1130, 2)
    blot(m, 1180, -3300, 3380, spread=260)
    c.sockets.update(exhaust=(-900, 560, -900), beacon_left=(650, 2800, 2620), beacon_right=(-650, 2800, 2620), tow=(0, 620, z0))
    c.extent = (3500, z0-60, y1+210)
    return c


# ------------------------------------------------------------------------------------------------ behind a car
def caravan(lod=0):
    """Two berths and a sink, resting between holidays."""
    f = lod == 0
    body = Shell(Line((380, 980), (460, 1040, 30), (1500, 1050), (2480, 1010)), Line((380, 1900), (900, 2150, 260), (1700, 2120, 300), (2400, 1700)),
                 Line((380, -1980), (900, -2130, 260), (1700, -2100, 300), (2400, -1800)), -1500, 1500, Line((-2100, 2420), (-1500, 2500, 300), (1500, 2500, 300), (2100, 2400)),
                 nf=9., nr=9., crown=30, rho=70, bowf=24, bowr=24, at=1000)
    c = Car(lod, body, None, 0, 295, 165, 1020, low=390, gap=(60, 60), axles=[(-150, 1)], wheels='steel')
    c.side(box(-BIG, 1090, BIG, 1180), dye(150, 84, 36, .3), 1.)
    c.side(box(-BIG, 1196, BIG, 1226), dye(196, 130, 50, .3), 1.)
    c.front(box(-10, 1090, BIG, 1180), dye(150, 84, 36, .3), 1.)
    c.rear(box(-10, 1090, BIG, 1180), dye(150, 84, 36, .3), 1.)
    k = dict(body=True)
    c.window(rect(700, 1330, 1500, 1960, 50), 'side', 22, **k)
    c.window(rect(-1500, 1330, -700, 1960, 50), 'side', 22, **k)
    c.window(rect(-400, 1330, 300, 1960, 50), 'side', 22, side=-1, **k)
    c.window(rect(-10, 1330, 800, 1960, 50), 'front', 22, **k)
    c.window(rect(-10, 1330, 700, 1960, 50), 'rear', 22, **k)
    c.gap([(330, 480), (330, 2280), (-330, 2280), (-330, 480), (330, 480)], 8., side=1)
    if f:
        c.window(rect(-200, 1400, 200, 1900, 40), 'side', 18, side=1, **k)
        c.side(rect(-280, 1120, -200, 1180, 8), BLACK, 6., side=1)
    c.lamp(c.on_rear(box(740, 700, 900, 900)), RED)
    c.lamp(c.on_rear(box(740, 600, 900, 690)), AMBER)
    c.lip()
    m = c.one
    for s in (-1, 1):
        _strut(m, (s*640, 420, 1900), (0, 420, 3000), 36)
    turned(m, [(0, -110), (90, -110), (90, 110), (0, 110)], 10 if f else 6, RUBBER, (120, 95, 2700))
    bar(m, GREY, [(120, 95, 2700), (120, 700, 2700)], 24, 6 if f else 4)
    cube(m, GREY, -70, 400, 2920, 70, 500, 3110, '', 10 if f else 0)
    if lod < 2:
        turned(m, [(0, -150), (150, -150), (150, 150), (0, 150)], 10 if f else 6, dye(180, 60, 36, .4), (-250, 600, 2250), ao=.9)     # gas
        cube(m, WHITEWASH, -500, 2490, -300, 0, 2570, 260, 'd', 20 if f else 0)
    c.number(False, 720, 0, out=8)
    if f:                                              # what one sees through the windows
        put(m, dye(120, 96, 66, .8), [(-930, 640, -1760), (-930, 640, 1760), (930, 640, 1760), (930, 640, -1760)], .7)
        for z0, z1 in ((-2000, -1000), (1000, 2000)):
            for s in (-1, 1):
                cube(m, dye(150, 110, 60, .95, False, True), s*960 if s < 0 else 420, 640, z0, -420 if s < 0 else 960, 1100, z1, 'd')
        cube(m, dye(140, 100, 60, .6), -300, 1250, 1100, 300, 1290, 1900)
        cube(m, dye(140, 100, 60, .6), -1000, 640, -500, -520, 1300, 500, 'dl')
        for z in (720, 1480, -720, -1480):
            for s in (-1, 1):
                cube(m, dye(196, 160, 90, .95, False, True), s*985-12, 1300, z-60, s*985+12, 1990, z+60, 'ud')
    c.shadow(z0=-1900, z1=1850)
    c.sockets.update(tow=(0, 440, 3100))
    c.extent = (3110, -2130, 2570)
    return c


def _strut(m, a, b, r):
    a, b = np.asarray(a, float), np.asarray(b, float)
    bar(m, GREY, [a, b], r, 4)


class Loose:
    """What has no shell: collects pieces and answers to finish() like a Car."""
    fine = True

    def __init__(self, lod):
        self.lod, self.fine, self.one, self.half, self.sockets, self.axles = lod, lod == 0, Mesh(), Mesh(), {}, []

    def finish(self, wheels=True):
        return both(Mesh(), self.half).add(self.one)


def trailer(lod=0):
    """A small trailer with a sheet over somebody's rubble."""
    c = Loose(lod)
    f, m = c.fine, c.one
    w, z0, z1, y0, y1 = 620, -1000, 900, 470, 860
    body = dye(120, 124, 126, .55)
    cube(m, body, -w, y0, z0, w, y1, z1, 'u', 0)
    tub(m, w-22, y0+30, z0+22, y1, z1-22)
    for s in (-1, 1):
        cube(m, FRAME, s*(w-6)-20, y1-30, z0-6, s*(w-6)+20, y1+18, z1+6)
        for z in (-600, -50, 500) if f else ():
            cube(m, body, s*(w+10)-14, y0, z-22, s*(w+10)+14, y1-20, z+22)
        name, uv = RED
        for x, k in ((s*500, RED), (s*350, AMBER)):
            if lod < 2:
                m.poly(np.array([(x+60, 380, z0-14), (x-60, 380, z0-14), (x-60, 480, z0-14), (x+60, 480, z0-14)], float)*MM, k[0], 1.,
                       [(k[1][0]+u, v) for u, v in ((-.4, 0), (.4, 0), (.4, 1), (-.4, 1))])
        _strut(m, (s*400, 430, 700), (0, 430, 1750), 30)
    solid(m, FRAME, w, 370, z0-12, 490, z0+20, 1)
    if lod < 2:
        plate(m, 375, z0-15, False, 1)
        n = 6 if f else 3                                       # the sheet
        r = Random(4)
        g = [[(-w+2*w*i/n, y1+8+210*math.sin(math.pi*i/n)*(.35+.65*math.sin(math.pi*j/n))+r.uniform(-26, 26)*(0 < i < n), z0+(z1-z0)*j/n) for i in range(n+1)] for j in range(n+1)]
        for j in range(n):
            for i in range(n):
                put(m, 'fabric', [g[j][i], g[j+1][i], g[j+1][i+1], g[j][i+1]])
    cube(m, GREY, -55, 400, 1700, 55, 480, 1880, '', 8 if f else 0)
    turned(m, [(0, -30), (80, -30), (80, 30), (0, 30)], 8, RUBBER, (90, 80, 1500))
    bar(m, GREY, [(90, 80, 1500), (90, 620, 1500)], 16, 4)
    k = wheel('steel', 262, 140, lod)
    for s in (1, -1):
        m.add(k, np.array([s*760, 255, -60])*MM, 0 if s > 0 else 180)
    mudguard(m, BLACK, -60, 262, 680, 840, lod, 45, .02, .98)
    blot(m, 700, z0+50, z1-20, .6)
    c.axles = [(-60, 1)]
    c.R, c.T, c.wide = 262, 140, 830
    c.sockets = dict(tow=(0, 440, 1850), plate_rear=(0, 375, z0-15))
    c.extent = (1880, z0-15, y1+230)
    return c


def tub(m, w, y0, z0, y1, z1):
    from bodywork import tub as t
    return t(m, GREY, w, y0, z0, y1, z1, ao=.7)


HEAVY = dict(van_large=van_large, ambulance=ambulance, milk_float=milk_float, bus_double=bus_double, bus_single=bus_single, lorry_box=lorry_box,
             lorry_tipper=lorry_tipper, lorry_skip=lorry_skip, fire_engine=fire_engine, caravan=caravan, trailer=trailer)
