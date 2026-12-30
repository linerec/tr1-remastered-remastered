"""Everything that stands in the streets and on the roofs. Local axes: y up, z the front. Level units (1 m is 434).

PROPS: name -> (maker(fine), last distance in blocks, body). body describes the thing to the physics:
None is scenery, ('fixed', ...) stops Lara and cars, ('loose', shape, mass, ...) can be knocked about.
"""
import math
from random import Random

import numpy as np

import market
import trees
from mesh import FRAME, PAINT, TRIM, Mesh

M = 434.


def _ring(n, r, y=0., a0=0.):
    return [(r*math.cos(a0+2*math.pi*k/n), y, r*math.sin(a0+2*math.pi*k/n)) for k in range(n)]


# ---------------------------------------------------------------- lighting and signs
def lamp_tall(fine):
    m = Mesh()
    n = 10 if fine else 5
    m.lathe([(95, 0), (95, 40), (70, 60), (62, 420), (46, 440), (40, 3300), (30, 3700)], n, 'metal')
    m.tube([(0, 3600, 0), (0, 3800, 90), (0, 3880, 330), (0, 3890, 620)], [30, 28, 24, 22], 'metal', 8 if fine else 4)
    m.box(-62, 3830, 560, 62, 3900, 900, 'metal', bevel=16 if fine else 0)
    m.poly([(-46, 3826, 600), (46, 3826, 600), (46, 3826, 880), (-46, 3826, 880)], 'lamp', n=(0, -1, 0))
    return m


def lamp_double(fine):
    m = Mesh()
    m.lathe([(110, 0), (110, 40), (80, 70), (72, 460), (50, 480), (42, 3700), (30, 4100)], 10 if fine else 5, 'metal')
    # These columns stand on the outer verges. The LAMP record is on the road side.
    for s in (1,):
        m.tube([(0, 4000, 0), (0, 4180, s*110), (0, 4250, s*380), (0, 4260, s*720)], [30, 28, 24, 22], 'metal', 8 if fine else 4)
        m.box(-66, 4200, min(s*660, s*1020), 66, 4272, max(s*660, s*1020), 'metal', bevel=16 if fine else 0)
        z0, z1 = sorted((s*700, s*1000))
        m.poly([(-50, 4196, z0), (50, 4196, z0), (50, 4196, z1), (-50, 4196, z1)], 'lamp', n=(0, -1, 0))
    return m


def lamp_old(fine):
    m = Mesh()
    n = 12 if fine else 5
    m.lathe([(100, 0), (104, 50), (84, 70), (92, 130), (70, 170), (56, 380), (64, 400), (44, 430), (36, 1300), (30, 1720), (44, 1740),
             (28, 1770), (34, 1800)], n, 'metal')
    if fine:
        m.tube([(-210, 1640, 0), (210, 1640, 0)], 11, 'metal', 6)
        for s in (-1, 1):
            m.lathe([(8, 0), (20, 14), (8, 28)], 6, 'metal', (s*210, 1626, 0))
    # a six-sided lantern
    for k in range(6):
        a, b = 2*math.pi*k/6, 2*math.pi*(k+1)/6
        r0, r1 = 62., 104.
        p = [(r0*math.cos(a), 1830, -r0*math.sin(a)), (r0*math.cos(b), 1830, -r0*math.sin(b)),
             (r1*math.cos(b), 2090, -r1*math.sin(b)), (r1*math.cos(a), 2090, -r1*math.sin(a))]
        m.poly(p, 'lamp')
        if fine:
            m.tube([p[0], p[3]], 6, 'metal', 4)
    m.lathe([(66, 1800), (70, 1830)], 6, 'metal')
    m.lathe([(118, 2090), (120, 2104), (54, 2190), (60, 2200), (40, 2240), (14, 2270), (22, 2300), (0, 2330)], 6, 'metal')
    return m


def lamp_quay(fine):
    m = Mesh()
    n = 10 if fine else 5
    m.lathe([(90, 0), (90, 30), (60, 50), (50, 200), (34, 230), (30, 1500), (40, 1520), (26, 1560)], n, 'metal')
    for s in (-1, 1):
        m.tube([(0, 1420, 0), (s*120, 1400, 0), (s*230, 1480, 0), (s*230, 1560, 0)], 14, 'metal', 6 if fine else 4)
        m.lathe([(30, 1560), (90, 1610), (112, 1690), (90, 1770), (30, 1815)], n, 'lamp', (s*230, 0, 0))
        m.lathe([(44, 1812), (20, 1836), (0, 1870)], n, 'metal', (s*230, 0, 0))
    m.lathe([(34, 1560), (100, 1620), (124, 1710), (100, 1800), (34, 1850)], n, 'lamp')
    m.lathe([(48, 1846), (22, 1870), (0, 1910)], n, 'metal')
    return m


def traffic_light(fine):
    m = Mesh()
    n = 10 if fine else 5
    m.lathe([(66, 0), (66, 20), (44, 34), (40, 1560)], n, 'metal')
    m.box(-105, 1010, 40, 105, 1540, 90, 'metal', bevel=10 if fine else 0)
    for i, y in enumerate((1440, 1275, 1110)):
        # uv.x names the lens for the shader: red, amber, green
        m.poly([(54*math.cos(a), y+54*math.sin(a), 96) for a in np.linspace(0, 2*math.pi, 13 if fine else 7)[:-1]], 'lamp',
               uv=[(1+i, 0)]*(12 if fine else 6))
        if fine:
            arc = np.linspace(0, math.pi, 7)
            for a, b in zip(arc[:-1], arc[1:]):
                p = [(64*math.cos(a), y+64*math.sin(a), 90), (64*math.cos(b), y+64*math.sin(b), 90),
                     (60*math.cos(b), y+56*math.sin(b), 170), (60*math.cos(a), y+56*math.sin(a), 170)]
                m.poly(p, 'metal')
                m.poly(p[::-1], 'metal', .6)
    m.box(-60, 560, 40, 60, 760, 76, 'paintline', bevel=6 if fine else 0)
    return m


def _paint(m, text, x, y, z, high, ink='rubber', side=1):
    """Flat enamel lettering. Read left to right on the back too."""
    from kit import strokes
    for line in strokes(text, high)[0]:
        for a, b in zip(line, line[1:]):
            d = (b-a)*(.074*high/max(1.e-6, np.linalg.norm(b-a)))
            n = np.array([-d[1], d[0]])
            m.poly([(x+side*u, y+v, z*side) for u, v in (a-d-n, b+d-n, b+d+n, a-d+n)], ink)


def signpost(fine):
    m = Mesh()
    m.lathe([(40, 0), (34, 20), (28, 1500), (40, 1510), (0, 1570)], 8 if fine else 5, 'metal')
    for i, word in enumerate(('EAST', 'NORTH', 'WEST', 'SOUTH')):
        y = 1330-130*i
        arm = Mesh()
        arm.lathe([(44, 6), (44, 98)], 8, 'metal')
        arm.box(24, 0, -9, 560, 104, 9, PAINT, bevel=4 if fine else 0)
        for side in (-1, 1):
            z = side*11
            arm.poly([(52, 10, z), (548, 10, z), (548, 94, z), (52, 94, z)][::side], 'paintline')
            if fine:
                _paint(arm, word, 265, 25, 14, 54, side=side)
                arm.poly([(471, 25, 14*side), (519, 52, 14*side), (471, 79, 14*side)][::side], 'rubber')
        m.add(arm, (0, y, 0), 90*i)
    return m


def bus_stop(fine):
    """The Corporation's pole: a flag on top, both sides alike, and the timetable in its case. City_life.cpp puts them where the routes stop."""
    m = Mesh()
    m.lathe([(44, 0), (40, 16), (26, 40), (24, 1130), (30, 1136), (0, 1160)], 8 if fine else 5, 'metal')
    m.box(24, 880, -11, 268, 1100, 11, PAINT, bevel=4 if fine else 0)
    for s in (-1, 1):
        for a, b, c, d in ((44, 1040, 250, 1078), (44, 902, 250, 926)):
            q = [(a, b, 12.*s), (c, b, 12.*s), (c, d, 12.*s), (a, d, 12.*s)]
            m.poly(q if s > 0 else q[::-1], 'stucco', .5)
        if fine:                                        # a bus, as small boys draw them
            q = [(92, 946, 12.*s), (208, 946, 12.*s), (208, 1022, 12.*s), (92, 1022, 12.*s)]
            m.poly(q if s > 0 else q[::-1], 'stucco', .5)
            for y in (960, 990):
                for x in range(4):
                    p = [(100+x*27, y, 13.*s), (120+x*27, y, 13.*s), (120+x*27, y+20, 13.*s), (100+x*27, y+20, 13.*s)]
                    m.poly(p if s > 0 else p[::-1], 'rubber', .5)
    m.box(-86, 470, 22, 86, 740, 44, 'metal', bevel=4 if fine else 0)
    m.poly([(-74, 482, 45), (74, 482, 45), (74, 728, 45), (-74, 728, 45)], 'stucco', .5)
    for i in range(9 if fine else 0):
        m.poly([(-62, 700-i*22, 46), (62-(i % 3)*14, 700-i*22, 46), (62-(i % 3)*14, 708-i*22, 46), (-62, 708-i*22, 46)], 'rubber', .5)
    return m


def billboard(fine):
    m = Mesh()
    for x in (-900, 900):
        m.box(x-40, 0, -40, x+40, 900, 40, 'steel')
        if fine:
            m.tube([(x, 60, -700), (x, 860, -40)], 26, 'steel', 6)
    m.box(-1500, 860, -60, 1500, 2100, 30, 'steel', bevel=12 if fine else 0)
    m.poly([(-1430, 930, 34), (1430, 930, 34), (1430, 2030, 34), (-1430, 2030, 34)], 'poster', uv=[(0, 0), (2, 0), (2, 1), (0, 1)])
    for x in (-900, 0, 900) if fine else ():
        m.tube([(x, 2100, 0), (x, 2230, 60), (x, 2230, 330)], 12, 'metal', 5)
        m.box(x-90, 2170, 330, x+90, 2220, 430, 'metal')
        m.poly([(x-80, 2168, 340), (x+80, 2168, 340), (x+80, 2168, 420), (x-80, 2168, 420)], 'lamp', n=(0, -1, 0))
    return m


# ---------------------------------------------------------------- street furniture
def bench(fine):
    m = Mesh()
    for x in (-300, 300):
        m.box(x-22, 0, -110, x+22, 180, -70, 'metal', bevel=5 if fine else 0)
        m.box(x-22, 0, 80, x+22, 180, 120, 'metal', bevel=5 if fine else 0)
        m.box(x-22, 160, -120, x+22, 190, 130, 'metal')
        m.box(x-22, 180, -130, x+22, 420, -100, 'metal')
        if fine:
            m.tube([(x, 190, 120), (x, 290, 110), (x, 300, -110)], 12, 'metal', 6)
    for i in range(5):
        m.box(-380, 190, -96+44*i, 380, 208, -60+44*i, 'planks', bevel=5 if fine else 0)
    for i in range(3):
        m.box(-380, 250+58*i, -100, 380, 294+58*i, -84, 'planks', bevel=5 if fine else 0)
    return m


def bench_stone(fine):
    m = Mesh()
    m.box(-420, 150, -110, 420, 205, 110, 'granite', bevel=12 if fine else 0)
    for x in (-300, 300):
        m.box(x-60, 0, -80, x+60, 150, 80, 'granite', 'u', bevel=8 if fine else 0)
    return m


def bin_street(fine):
    m = Mesh()
    n = 14 if fine else 7
    m.lathe([(110, 0), (118, 12), (112, 40), (120, 330), (128, 340), (128, 370), (110, 370), (108, 330)], n, PAINT, cap=False)
    for x in (-100, 100):
        m.box(x-10, 363, -18, x+10, 446, 18, 'metal')
    m.lathe([(138, 440), (138, 462), (90, 520), (30, 540), (0, 545)], n, PAINT)
    m.lathe([(110, 334), (0, 335)], n, 'rubber')
    if fine:
        for turn in (0, 180):
            plate = Mesh().box(-82, 212, 85, 82, 278, 121, PAINT, bevel=5)
            _paint(plate, 'LITTER', 0, 230, 123, 30, 'paintline')
            m.add(plate, turn=turn)
    return m


def bollard(fine):
    m = Mesh()
    m.lathe([(62, 0), (62, 60), (46, 74), (40, 330), (54, 344), (54, 370), (38, 384), (46, 410), (34, 440), (0, 452)], 12 if fine else 6, 'metal')
    return m


def bollard_quay(fine):
    m = Mesh()
    m.lathe([(130, 0), (130, 30), (84, 50), (72, 160), (96, 210), (118, 232), (110, 262), (60, 284), (0, 290)], 14 if fine else 7, 'rust')
    return m


def phone_box(fine):
    """Kingsmere Telephones paint theirs in a dark municipal green. What src/machine_models.cpp draws close by, for a
    distance: one tall pane a side, a solid back, a lit band, and a roof like an upturned boat."""
    m = Mesh()
    for x in (-192, 192):
        for z in (-192, 192):
            m.box(x-25, 42, z-25, x+25, 988, z+25, PAINT, 'bt', bevel=9 if fine else 0)
    m.box(-218, 0, -218, 218, 42, 218, 'concrete', 'd')
    m.box(-172, 56, -204, 172, 972, -186, PAINT, 'du')
    for x in (-192, 192):
        m.box(x-8, 56, -170, x+8, 268, 170, PAINT, 'd')
        m.box(x-12, 262, -172, x+12, 286, 172, PAINT, 'd')
        m.box(x-12, 940, -172, x+12, 972, 172, PAINT, 'u')
        m.poly([(x, 280, -170), (x, 280, 170), (x, 944, 170), (x, 944, -170)][::1 if x < 0 else -1], 'glass', uv=[(-7, 0)]*4)
    m.box(-164, 56, 182, 164, 240, 202, PAINT, 'd')
    m.box(-172, 940, 180, 172, 972, 204, PAINT, 'u')
    m.poly([(-164, 240, 192), (164, 240, 192), (164, 944, 192), (-164, 944, 192)], 'glass', uv=[(-7, 0)]*4)
    m.box(-222, 968, -222, 222, 988, 222, PAINT)
    m.box(-212, 987, -212, 212, 1079, 212, 'lamp', 'du')
    m.box(-222, 1078, -222, 222, 1098, 222, PAINT)
    n = 10 if fine else 5
    hull = Mesh()
    arch = [(236*np.cos(np.pi*i/n), 1096+112*np.sin(np.pi*i/n)) for i in range(n+1)]
    hull.extrude(arch, -238, 238, PAINT, smooth=True, caps=False)
    for side in (-1, 1):
        hull.poly([(238*side, y, z) for z, y in arch][::-side], PAINT)
    hull.box(-238, 1092, -236, 238, 1096, 236, PAINT, 'u')
    m.add(hull, turn=90)
    if fine:
        for turn in range(0, 360, 90):
            band = Mesh()
            _paint(band, 'TELEPHONE', 0, 1011, 216, 45)
            m.add(band, turn=turn)
        for x in (-192, 192):
            for y in (385, 752):
                m.box(x-13, y, -172, x+13, y+16, 172, PAINT)
            m.box(x-11, 282, -7, x+11, 942, 7, PAINT)
        for x in (-154, 154):
            m.box(x-12, 46, 178, x+12, 958, 206, PAINT)
        m.box(-159, 373, 192, 159, 398, 206, PAINT)
        m.tube([(135, 417, 204), (135, 417, 233), (135, 547, 233), (135, 547, 204)], 8, 'steel')
    m.box(-66, 520, -186, 66, 740, -136, 'metal', 'b')
    return m


def post_box(fine):
    m = Mesh()
    n = 18 if fine else 8
    m.lathe([(112, 0), (112, 60), (98, 70), (98, 560), (112, 572), (116, 610), (104, 640), (60, 664), (0, 672)], n, PAINT)
    m.box(-52, 480, 90, 52, 500, 104, 'rubber')
    if fine:
        m.box(-44, 300, 90, 44, 400, 101, 'paintline', bevel=3)
        m.box(-61, 500, 82, 61, 508, 118, PAINT, bevel=3)
        _paint(m, 'POST', 0, 533, 102, 21, 'paintline')
        for j in range(6):
            m.rect(-33, 314+j*13, 30-j%3*6, 318+j*13, 103, 'rubber')
    m.lathe([(114, 0), (114, 58), (112, 67)], n, 'rubber')
    return m


def shelter(fine):
    m = Mesh()
    for x in (-780, 0, 780):
        m.box(x-22, 0, -250, x+22, 1080, -206, 'alu')
    m.box(-840, 1060, -270, 840, 1100, 330, 'alu', bevel=10 if fine else 0)
    for x0, x1 in ((-758, -22), (22, 758)):
        m.box(x0, 110, -234, x1, 1000, -222, 'glass')
    m.box(-800, 200, 0, -780, 1000, 260, 'alu')
    m.poly([(-776, 230, 10), (-776, 230, 250), (-776, 970, 250), (-776, 970, 10)][::-1], 'poster', uv=[(0, 0), (1, 0), (1, 1), (0, 1)][::-1])
    m.poly([(-804, 230, 10), (-804, 230, 250), (-804, 970, 250), (-804, 970, 10)], 'poster', uv=[(1, 0), (2, 0), (2, 1), (1, 1)])
    m.box(-560, 190, -200, 560, 214, -60, 'planks', bevel=6 if fine else 0)
    for x in (-400, 400):
        m.box(x-14, 0, -150, x+14, 190, -110, 'alu')
    m.box(-720, 1100, 300, 720, 1210, 330, 'rubber')
    m.box(-700, 1108, 330, 700, 1200, 333, 'paintline')
    _paint(m, 'KINGSMERE BUSES', 0, 1122, 336, 62)
    return m


def railing(fine):
    """One block of railing along the water."""
    m = Mesh()
    # Leave a short capped return either side of a ladder opening.
    for x in (-457, 0, 457):
        m.lathe([(34, 0), (34, 24), (20, 40), (20, 420), (30, 430), (30, 460), (0, 478)], 8 if fine else 4, 'metal', (x, 0, 0))
    for y, r in ((400, 16), (270, 11), (140, 11)):
        m.tube([(-512, y, 0), (512, y, 0)], r, 'metal', 6 if fine else 3, cap=True)
    return m


def fence_park(fine):
    m = Mesh()
    m.box(-512, 0, -40, 512, 110, 40, 'brick_dark', 'dlr')
    m.box(-512, 110, -50, 512, 140, 50, 'sandstone', 'lr')
    for y in (200, 560):
        m.box(-512, y, -10, 512, y+22, 10, 'metal', 'lr')
    n = 12 if fine else 6
    for i in range(n):
        x = -512+1024*(i+.5)/n
        m.box(x-7, 140, -7, x+7, 640, 7, 'metal', 'ud' if fine else 'udb')
        if fine:
            m.lathe([(15, 640), (15, 648), (0, 700)], 4, 'metal', (x, 0, 0))
    return m


def planter(fine):
    m = Mesh()
    m.lathe([(150, 0), (160, 30), (190, 260), (210, 270), (210, 310)], 16 if fine else 8, 'concrete')
    m.lathe([(200, 296), (150, 330), (0, 345)], 10, 'soil')
    r = Random(3)
    for k in range(18 if fine else 7):
        a, d = r.random()*6.28, r.random()*150
        _card(m, (d*math.cos(a), 320, d*math.sin(a)), 170, 230, r.random()*180, 'flowers')
    return m


def hydrant(fine):
    m = Mesh()
    n = 12 if fine else 6
    m.lathe([(84, 0), (84, 24), (54, 36), (54, 250), (70, 262), (70, 290), (56, 330), (24, 356), (24, 380), (0, 384)], n, PAINT)
    for t in (0, 90, 180):
        arm = Mesh().tube([(0, 210, 40), (0, 210, 104)], 28, PAINT, 8)
        m.add(arm, turn=t)
    return m


def cafe(fine):
    m = Mesh()
    n = 16 if fine else 8
    m.lathe([(100, 0), (100, 12), (16, 24), (16, 300), (0, 301)], n, 'metal')
    m.lathe([(190, 300), (194, 308), (190, 318), (0, 319)], n, 'alu')
    for t in (20, 200):
        c = Mesh()
        for x in (-78, 78):
            c.tube([(x, 0, 80), (x, 190, 74)], 8, 'metal', 5)
            c.tube([(x, 0, -96), (x, 190, -74), (x, 400, -104)], 8, 'metal', 5)
        c.box(-90, 186, -84, 90, 200, 84, 'planks', bevel=4 if fine else 0)
        for y in (280, 350):
            c.box(-84, y, -104, 84, y+36, -92, 'planks')
        m.add(c, (0, 0, 0), t).f
        k = len(c.f)
        a = math.radians(t)
        m.f[-k:] = [(p+(270*math.sin(a+math.pi), 0, 270*math.cos(a+math.pi)), nn, mm, ao, uv) for p, nn, mm, ao, uv in m.f[-k:]]
    return m


def parasol(fine):
    m = Mesh()
    m.lathe([(130, 0), (130, 50), (22, 60), (18, 1120), (0, 1130)], 10 if fine else 5, 'metal')
    n = 8
    for k in range(n):
        a, b = 2*math.pi*k/n, 2*math.pi*(k+1)/n
        tip, p, q = (0, 1110, 0), (620*math.cos(a), 900, -620*math.sin(a)), (620*math.cos(b), 900, -620*math.sin(b))
        uv = [(k*.5, 0), (k*.5+.5, 0), (k*.5+.25, 1)]
        m.poly([p, q, tip], 'fabric', uv=uv)
        m.poly([q, p, tip], 'fabric', .6, uv=[uv[1], uv[0], uv[2]])
        hem = [(p[0], 850, p[2]), (q[0], 850, q[2]), q, p]
        uv = [(k*.5, 0), (k*.5+.5, 0), (k*.5+.5, .1), (k*.5, .1)]
        m.poly(hem, 'fabric', uv=uv)
        m.poly(hem[::-1], 'fabric', .64, uv=uv[::-1])
        if fine:
            m.tube([(0, 1098, 0), (p[0], 895, p[2])], 6, 'wood', 4)
    return m


def newsstand(fine):
    m = Mesh()
    b = 8 if fine else 0
    m.box(-700, 0, -420, 700, 1040, 420, PAINT, 'df', bevel=0)
    m.box(-700, 0, 380, 700, 380, 440, PAINT, 'd', bevel=b)
    # The 'shop' and 'sign' materials pick an unrelated shop at draw time.
    m.box(-699, 370, -20, 699, 1040, 20, 'wood', ao=.45)
    for x in (-670, 670):
        m.box(x-30, 380, 16, x+30, 1040, 420, PAINT)
    if fine:
        for j in range(3):
            y = 425+j*195
            m.box(-650, y, 20, 650, y+12, 134, 'planks', ao=.65)
            for i in range(8):
                x = i*154-539
                m.box(x-68, y+12, 24, x+68, y+177, 80, 'paintline', ao=.72)
                m.rect(x-63, y+141, x+63, y+170, 82, ('rust', 'metal', 'rubber')[(i+2*j)%3])
                m.rect(x-58, y+36, x+4, y+120, 82, 'slate')
                for r in range(5):
                    m.rect(x+14, y+37+r*18, x+54, y+44+r*18, 82, 'rubber')
    m.box(-740, 380, 340, 740, 410, 560, 'planks', bevel=b)
    for i in range(6):
        x = -560+224*i
        y = 440+14*(i % 3)
        m.box(x-90, 410, 420, x+90, y, 540, 'paintline', 'd', ao=.8)
        if fine:
            m.box(x-7, 409, 419, x+7, y+2, 542, 'wood')
            m.box(x-83, y, 427, x+83, y+1, 455, 'rubber')
    m.box(-820, 1040, -480, 820, 1110, 640, PAINT, bevel=b)
    m.box(-680, 1110, 600, 680, 1290, 640, PAINT)
    _paint(m, 'DAILY PAPERS', 0, 1140, 644, 113, 'paintline')
    return m


def kiosk_clock(fine):
    m = Mesh()
    n = 12 if fine else 6
    m.lathe([(150, 0), (150, 60), (110, 90), (90, 380), (110, 400), (60, 440), (48, 1500), (70, 1520), (40, 1560)], n, PAINT)
    m.box(-200, 1560, -200, 200, 1960, 200, PAINT, bevel=20 if fine else 0)
    for t in range(4):
        f = Mesh().poly([(150*math.cos(a), 1760+150*math.sin(a), 204) for a in np.linspace(0, 2*math.pi, 21)[:-1]], 'lamp', uv=[(5, 0)]*20)
        f.box(-6, 1756, 206, 6, 1880, 210, 'rubber')
        f.box(-4, 1752, 206, 90, 1764, 210, 'rubber')
        m.add(f, turn=90*t)
    m.lathe([(250, 1960), (250, 1990), (90, 2100), (30, 2160), (0, 2240)], 4, PAINT)
    return m


# ---------------------------------------------------------------- things that fall over
def crate(fine):
    m = Mesh()
    m.box(-150, 0, -150, 150, 300, 150, 'planks', bevel=6 if fine else 0)
    for z in (-156, 144):
        for y in (0, 262):
            m.box(-156, y, z, 156, y+38, z+12, 'planks', bevel=3 if fine else 0)
        for x in (-156, 118):
            m.box(x, 38, z, x+38, 262, z+12, 'planks', bevel=3 if fine else 0)
    return m


def barrel(fine):
    m = Mesh()
    n = 16 if fine else 8
    m.lathe([(118, 0), (124, 6), (124, 120), (131, 126), (131, 134), (124, 140), (124, 250), (131, 256), (131, 264), (124, 270), (124, 376),
             (118, 382), (112, 382), (112, 374)], n, PAINT, sharp=30, cap=False)
    m.lathe([(113, 374), (0, 374.5)], n, PAINT, cap=False)
    m.lathe([(118, 0), (118, 10)], n, 'metal')
    if fine:
        for y in (126, 256):
            m.lathe([(132, y), (132, y+8)], n, 'metal', cap=False)
        m.lathe([(18, 374), (18, 382)], 8, 'metal', (72, 0, 0))
    return m


def cone(fine):
    m = Mesh()
    m.box(-90, 0, -90, 90, 18, 90, 'plastic', bevel=5 if fine else 0)
    n = 14 if fine else 7
    m.lathe([(66, 18), (46, 130)], n, 'plastic', cap=False)
    m.lathe([(46, 130), (32, 220)], n, 'paintline', cap=False)
    m.lathe([(32, 220), (16, 320), (0, 322)], n, 'plastic')
    return m


def barrier(fine):
    m = Mesh()
    for x in (-430, 430):
        m.tube([(x, 0, -150), (x, 440, 0), (x, 0, 150)], 14, 'metal', 6 if fine else 4)
    for y in (210, 350):
        m.box(-512, y, -14, 512, y+90, 14, 'paintline', bevel=4 if fine else 0)
        for i in range(5):
            x = -512+205*i+30
            m.poly([(x, y+4, 16), (x+90, y+4, 16), (x+130, y+86, 16), (x+40, y+86, 16)], 'plastic')
    return m


def wheelie(fine):
    m = Mesh()
    b = 10 if fine else 0
    m.poly([(-110, 40, 110), (110, 40, 110), (128, 420, 150), (-128, 420, 150)], PAINT)
    m.poly([(110, 40, -110), (-110, 40, -110), (-128, 420, -130), (128, 420, -130)], PAINT)
    m.poly([(110, 40, 110), (110, 40, -110), (128, 420, -130), (128, 420, 150)], PAINT)
    m.poly([(-110, 40, -110), (-110, 40, 110), (-128, 420, 150), (-128, 420, -130)], PAINT)
    m.box(-138, 420, -150, 138, 452, 164, PAINT, bevel=b)
    m.tube([(-120, 440, -170), (120, 440, -170)], 13, PAINT, 6)
    for x in (-120, 104):
        w = Mesh().lathe([(46, 0), (46, 20), (0, 21)], 12 if fine else 6, 'rubber')
        w.f = [(p[:, [1, 0, 2]]*(1, -1, 1), n[:, [1, 0, 2]]*(1, -1, 1), mm, ao, uv) for p, n, mm, ao, uv in w.f]
        m.add(w, (x, 46, -104))
    return m


def bags(fine):
    m = Mesh()
    r = Random(11)
    for x, z, s in ((-120, 0, 1.), (110, 40, 1.1), (0, -120, .9), (-10, 130, .8)):
        n = 9 if fine else 6
        prof = [(60, 0), (130, 40), (140, 110), (100, 190), (40, 230), (22, 250), (50, 300), (0, 302)]
        m.add(Mesh().lathe([(a*s*(.92+.16*r.random()), b*s) for a, b in prof], n, 'rubber'), (x, 0, z), r.random()*90)
    return m


def pallet(fine):
    m = Mesh()
    for i in range(6):
        z = -230+92*i-34
        m.box(-260, 70, z, 260, 84, z+68, 'planks', bevel=3 if fine else 0)
    for x in (-240, 0, 240):
        m.box(x-22, 14, -260, x+22, 70, 260, 'planks', 'u')
    for z in (-240, 0, 240):
        m.box(-260, 0, z-24, 260, 14, z+24, 'planks')
    return m


def skip(fine):
    m = Mesh()
    a = [(-560, 60, 320), (560, 60, 320), (760, 560, 380), (-760, 560, 380)]
    for s in (0, 180):
        q = Mesh().poly(a, PAINT)
        q.poly([(560, 60, 320), (560, 60, -320), (760, 560, -380), (760, 560, 380)], PAINT)
        for x in (-400, -130, 130, 400) if fine else ():
            q.box(x-20, 100, 330, x+20, 520, 386, PAINT, 'b')
        m.add(q, turn=s)
    m.box(-560, 40, -320, 560, 60, 320, PAINT)
    for side in (-1, 1):
        m.box(-537, 0, side*232-38, 537, 41, side*232+38, 'rust', bevel=5 if fine else 0)
        m.box(-770, 545, side*365-25, 770, 575, side*365+25, PAINT)
        m.box(side*745-25, 545, -340, side*745+25, 575, 340, PAINT)
        m.box(-727, 460, side*345-14, 727, 550, side*345+14, 'rust')
        m.box(side*713-16, 460, -345, side*713+16, 550, 345, 'rust')
    r = Random(2)
    pts = [(x, 470+r.random()*90, z) for z in (-350, 0, 350) for x in (-700, -350, 0, 350, 700)]
    for j in range(2):
        for i in range(4):
            k = j*5+i
            m.poly([pts[k+5], pts[k+6], pts[k+1], pts[k]], 'gravel')
    return m


def container(fine):
    """A shipping container: 6 m by 2.4 m."""
    m = Mesh()
    L, W, H = 1310., 530., 1125.
    m.box(-L, 0, -W, L, H, W, 'corrugated', 'd', bevel=0)
    for x in (-L, L):
        for z in (-W, W):
            m.box(x-40, 0, z-40, x+40, H+8, z+40, PAINT, bevel=6 if fine else 0)
    for z in (-W, W):
        m.box(-L, 0, z-30, L, 70, z+30, PAINT)
        m.box(-L, H-60, z-30, L, H+6, z+30, PAINT)
    for x in (-L, L):
        m.box(x-30, 0, -W, x+30, 70, W, PAINT)
        m.box(x-30, H-60, -W, x+30, H+6, W, PAINT)
    for z in (-380, -150, 150, 380) if fine else ():
        m.tube([(L+34, 60, z), (L+34, H-60, z)], 13, 'steel', 6)
    return m


# ---------------------------------------------------------------- roofs
def chimney_pot(fine):
    return Mesh().lathe([(58, 0), (62, 14), (50, 30), (44, 190), (56, 206), (56, 226), (40, 228)], 10 if fine else 5, 'tiles', cap=False)


def dormer(fine):
    m = Mesh()
    w, h, d = 330., 760., 700.
    m.box(-w, 0, -d, -w+70, h, 60, 'copper', 'db')
    m.box(w-70, 0, -d, w, h, 60, 'copper', 'db')
    m.rect(-w+70, 0, w-70, 130, 40, TRIM)
    m.poly([(-w+70, 130, 10), (w-70, 130, 10), (w-70, h, 10), (-w+70, h, 10)], 'glass', uv=[(.2, .2), (.8, .2), (.8, .9), (.2, .9)])
    m.box(-12, 130, 10, 12, h, 34, FRAME, 'b')
    m.box(-w+70, h*.55, 10, w-70, h*.55+26, 34, FRAME, 'b')
    for x in (-w+70, w-96):
        m.box(x, 130, 10, x+26, h, 36, FRAME, 'b')
    m.extrude([(-d, h), (90, h), (110, h+20), (110, h+50), (60, h+100), (-d, h+190)], -w-50, w+50, 'copper')
    return m


def rooflight(fine):
    """A small window lying in the slope of a roof, hinged at its top."""
    m = Mesh()
    a = math.radians(-38)
    c, s = math.cos(a), math.sin(a)

    def p(x, t, up):
        return x, t*-s+up*c, -t*c-up*s
    for x0, x1 in ((-190, -160), (160, 190)):
        m.poly([p(x0, 0, 40), p(x1, 0, 40), p(x1, 520, 40), p(x0, 520, 40)], 'metal')
    for t0, t1 in ((0, 30), (490, 520)):
        m.poly([p(-190, t0, 42), p(190, t0, 42), p(190, t1, 42), p(-190, t1, 42)], 'metal')
    m.poly([p(-160, 30, 30), p(160, 30, 30), p(160, 490, 30), p(-160, 490, 30)], 'glass', uv=[(-7, 0)]*4)
    m.poly([p(-190, 0, -30), p(190, 0, -30), p(190, 0, 40), p(-190, 0, 40)], 'metal')
    return m


def ac_unit(fine):
    m = Mesh()
    b = 10 if fine else 0
    m.box(-330, 40, -260, 330, 520, 260, 'alu', bevel=b)
    m.box(-280, 0, -240, -200, 40, 240, 'steel')
    m.box(200, 0, -240, 280, 40, 240, 'steel')
    for x in (-160, 160):
        m.lathe([(130, 520), (130, 548), (112, 548), (112, 530), (0, 531)], 14 if fine else 7, 'steel', (x, 0, 0))
        if fine:
            for t in range(4):
                m.add(Mesh().box(-108, 534, -12, 108, 538, 12, 'metal'), (x, 0, 0), 45*t)
    m.rect(-290, 90, 290, 470, 262, 'corrugated')
    return m


def vent(fine):
    m = Mesh()
    n = 12 if fine else 6
    m.lathe([(90, 0), (90, 260), (140, 300), (150, 360), (120, 420), (0, 440)], n, 'alu')
    return m


def duct(fine):
    m = Mesh()
    m.box(-900, 90, -130, 700, 340, 130, 'alu', bevel=10 if fine else 0)
    m.box(700, 0, -150, 960, 360, 150, 'alu', bevel=10 if fine else 0)
    for x in (-800, -300, 200):
        m.box(x-20, 0, -140, x+20, 90, 140, 'steel')
        m.box(x-16, 84, -138, x+16, 348, 138, 'steel')
    return m


def skylight(fine):
    m = Mesh()
    m.box(-520, 0, -360, 520, 160, 360, 'concrete', 'd')
    for s in (0, 180):
        q = Mesh().poly([(-500, 160, 340), (500, 160, 340), (500, 420, 0), (-500, 420, 0)], 'glass', uv=[(-7, 0)]*4)
        for x in (-500, -170, 160, 480) if fine else (-500, 480):
            q.poly([(x, 172, 346), (x+22, 172, 346), (x+22, 434, 4), (x, 434, 4)], FRAME)
        m.add(q, turn=s)
    for x in (-500, 500):
        t = [(x, 160, 340), (x, 160, -340), (x, 420, 0)]
        m.poly(t if x > 0 else t[::-1], FRAME)
    return m


def water_tank(fine):
    m = Mesh()
    n = 18 if fine else 9
    for x in (-300, 300):
        for z in (-300, 300):
            m.box(x-30, 0, z-30, x+30, 700, z+30, 'steel')
    m.box(-420, 700, -420, 420, 760, 420, 'steel')
    m.lathe([(420, 760), (420, 1560), (440, 1570), (0, 1840)], n, 'planks')
    for y in (860, 1080, 1300, 1500) if fine else ():
        m.lathe([(424, y), (430, y+8), (430, y+24), (424, y+32)], n, 'rust', cap=False)
    return m


def aerial(fine):
    m = Mesh()
    m.tube([(0, 0, 0), (0, 1500, 0)], 14, 'alu', 5)
    for y, w in ((1480, 260), (1380, 330)):
        m.tube([(0, y, -420), (0, y, 420)], 9, 'alu', 4)
        for i in range(6 if fine else 3):
            z = -380+760*i/(5 if fine else 2)
            m.tube([(-w, y, z), (w, y, z)], 6, 'alu', 3)
    return m


def mast(fine):
    m = Mesh()
    h = 6000.
    for x, z in ((-160, -160), (160, -160), (0, 190)):
        m.tube([(x, 0, z), (x*.25, h, z*.25)], 26, 'steel', 5)
    for i in range(9 if fine else 4):
        t = i/(9 if fine else 4)
        k = 1-.75*t
        ring = [(-160*k, h*t, -160*k), (160*k, h*t, -160*k), (0, h*t, 190*k)]
        for a, b in zip(ring, ring[1:]+ring[:1]):
            m.tube([a, b], 14, 'steel', 4)
    m.tube([(0, h, 0), (0, h+1400, 0)], 20, 'metal', 5)
    m.lathe([(46, h+1400), (60, h+1440), (46, h+1480), (0, h+1500)], 8, 'lamp', cap=True)
    return m


# ---------------------------------------------------------------- green
def _card(m, at, w, h, turn, material='flowers', lean=0., ao=1., n=None):
    c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    a = np.array([c, 0, s])*w/2
    up = np.array([-s*math.sin(lean), math.cos(lean), c*math.sin(lean)])*h
    o = np.asarray(at, float)
    q = [o-a, o+a, o+a+up, o-a+up]
    u0, v0, u1, v1 = trees.CELLS['oval'] if material == 'leaves' else (0, 0, 1, 1)
    uv = [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]
    m.poly(q, material, ao, uv=uv, n=n)
    m.poly(q[::-1], material, ao, uv=uv[::-1], n=n)


def hedge(fine):
    m = Mesh()
    m.box(-512, 0, -170, 512, 520, 170, 'hedge', 'dlr', bevel=50 if fine else 0)
    r = Random(4)
    for k in range(26 if fine else 0):
        x = -490+980*r.random()
        s = r.choice((-1, 1))
        _card(m, (x, 260+230*r.random(), s*160), 260, 200, r.choice((0, 180))+r.uniform(-30, 30), 'leaves', 0, .8, n=(0, .5, s*.86))
    return m


def bed(fine):
    """A round flower bed."""
    m = Mesh()
    m.lathe([(760, 0), (760, 70), (700, 90), (690, 60)], 24 if fine else 12, 'sandstone', cap=False)
    m.lathe([(700, 60), (400, 120), (0, 150)], 16, 'soil')
    r = Random(9)
    for k in range(60 if fine else 24):
        a, d = r.random()*6.28, 640*math.sqrt(r.random())
        _card(m, (d*math.cos(a), 90, d*math.sin(a)), 230, 260, r.random()*180, 'flowers')
    return m


# ---------------------------------------------------------------- set pieces
def fountain(fine):
    m = Mesh()
    n = 40 if fine else 16
    m.lathe([(2300, 0), (2300, 60), (2200, 70), (2160, 330), (2230, 350), (2230, 420), (2040, 420), (2040, 200)], n, 'limestone', cap=False)
    m.lathe([(2040, 330), (0, 330.5)], n, 'water')
    m.lathe([(560, 200), (520, 500), (360, 620), (300, 900), (420, 1000), (1050, 1120), (1130, 1180), (1100, 1200)], n, 'limestone', cap=False)
    m.lathe([(1100, 1170), (0, 1170.5)], n, 'water')
    m.lathe([(230, 1170), (200, 1500), (150, 1700), (520, 1830), (560, 1880), (530, 1890)], n//2, 'limestone', cap=False)
    m.lathe([(530, 1868), (0, 1868.5)], n//2, 'water')
    m.lathe([(110, 1868), (90, 2100), (150, 2160), (90, 2260), (0, 2330)], n//2, 'copper')
    return m


def column(fine):
    """The memorial in Exchange Square: a Tuscan column with a bronze globe."""
    m = Mesh()
    b = 14 if fine else 0
    for i, (w, h) in enumerate(((1500, 140), (1300, 140), (1100, 140))):
        m.box(-w, 140*i, -w, w, 140*(i+1), w, 'granite', 'd', bevel=b)
    m.box(-700, 420, -700, 700, 1500, 700, 'limestone', 'd', bevel=b)
    m.box(-780, 1500, -780, 780, 1640, 780, 'limestone', bevel=b)
    n = 28 if fine else 12
    m.lathe([(560, 1640), (600, 1740), (520, 1820), (500, 1900), (470, 6200), (420, 9400), (470, 9450), (470, 9520), (620, 9680)], n, 'limestone')
    m.box(-680, 9680, -680, 680, 9840, 680, 'limestone', bevel=b)
    m.lathe([(260, 9840), (200, 10000), (240, 10100)], n, 'copper')
    m.lathe([(560*math.sin(a), 10640-560*math.cos(a)) for a in np.linspace(.35, math.pi, 14 if fine else 7)], n, 'copper', cap=False)
    m.lathe([(630, 10600), (660, 10640), (630, 10680)], n, 'copper', cap=False)
    return m


def chimney(fine):
    """A power station's stack, set on the roof of the boiler house."""
    m = Mesh()
    n = 24 if fine else 10
    m.lathe([(900, -9000), (820, 0), (700, 12000), (640, 19000), (700, 19100), (700, 19700), (640, 19800)], n, 'brick_stock', cap=False)
    for y in (14000, 16500):
        m.lathe([(690, y), (700, y+20), (690, y+500)], n, 'sandstone', cap=False)
    m.lathe([(600, 19790), (0, 19791)], n, 'rubber')
    return m


def spire(fine):
    """An octagonal needle of stone with crockets and a gilt cross."""
    m = Mesh()
    r, h = 1650., 15000.
    m.lathe([(r*1.06, 0), (r*1.06, 500), (r, 600), (r*.04, h)], 8, 'sandstone', cap=False)
    for k in range(8):
        a = 2*math.pi*k/8
        for i in range(11 if fine else 5):
            t = (i+.5)/(11 if fine else 5)
            q = r*(1-t*.96)*1.02
            m.box(q*math.cos(a)-60*(1-t), 600+(h-600)*t, -q*math.sin(a)-60*(1-t), q*math.cos(a)+60*(1-t), 760+(h-600)*t, -q*math.sin(a)+60*(1-t), 'limestone')
    for k in range(4):
        q = Mesh()
        q.box(-330, 500, r*.7, 330, 2100, r*1.1, 'sandstone', 'b')
        q.poly([(-190, 700, r*1.11), (190, 700, r*1.11), (190, 1700, r*1.11), (0, 2000, r*1.11), (-190, 1700, r*1.11)], 'rubber')
        q.poly([(-380, 2100, r*1.12), (380, 2100, r*1.12), (0, 3000, r*1.12)], 'limestone')
        q.poly([(380, 2100, r*1.12), (380, 2100, r*.3), (0, 3000, r*.3), (0, 3000, r*1.12)], 'slate')
        q.poly([(-380, 2100, r*.3), (-380, 2100, r*1.12), (0, 3000, r*1.12), (0, 3000, r*.3)], 'slate')
        m.add(q, turn=90*k)
    m.box(-22, h-100, -22, 22, h+900, 22, 'copper')
    m.box(-230, h+480, -20, 230, h+530, 20, 'copper')
    return m


def pinnacle(fine):
    m = Mesh()
    m.box(-230, -400, -230, 230, 900, 230, 'sandstone', 'd', bevel=30 if fine else 0)
    m.lathe([(330, 900), (330, 980), (240, 1010), (16, 3300), (50, 3330), (50, 3390), (0, 3430)], 4, 'limestone', cap=False)
    return m


def cross(fine):
    """The butter cross: a stepped base, eight pillars under a stone crown."""
    m = Mesh()
    n = 8
    for i, r in enumerate((1500, 1300, 1100)):
        m.lathe([(r, 110*i), (r, 110*(i+1))], n, 'sandstone')
    for k in range(8):
        a = 2*math.pi*(k+.5)/8
        m.lathe([(90, 330), (100, 360), (66, 400), (60, 1300), (96, 1360), (96, 1400)], 10 if fine else 5, 'sandstone', (850*math.cos(a), 0, 850*math.sin(a)))
    m.lathe([(150, 330), (120, 500), (110, 1300), (220, 1450)], 10, 'sandstone')
    m.lathe([(700, 1400), (1050, 1400), (1050, 1650), (980, 1680), (700, 2050), (300, 2500), (230, 2600), (200, 3300), (260, 3340), (30, 4100), (0, 4110)], n, 'limestone')
    m.poly(_ring(8, 1000, 1400)[::1], 'sandstone', .5)
    m.box(-14, 4080, -14, 14, 4500, 14, 'copper')
    m.box(-120, 4290, -12, 120, 4320, 12, 'copper')
    return m


def crane_tower(fine):
    """A tower crane over the building sites."""
    m = Mesh()
    H, w = 21000., 260.

    def lattice(length, side, step):
        q = Mesh()
        for x in (-side, side):
            for z in (-side, side):
                q.box(x-28, 0, z-28, x+28, length, z+28, PAINT, 'du')
        k = int(length/step)
        for i in range(k):
            y0, y1 = length*i/k, length*(i+1)/k
            for t in range(4):
                s = Mesh().tube([(-side, y0 if i % 2 else y1, side), (side, y1 if i % 2 else y0, side)], 15, PAINT, 3, cap=False)
                q.add(s, turn=90*t)
        return q
    m.box(-900, 0, -900, 900, 260, 900, 'concrete', 'd')
    m.add(lattice(H, w, 1100 if fine else 2200), (0, 260, 0))
    top = H+260
    m.box(-420, top, -420, 420, top+300, 420, PAINT)
    m.box(300, top+300, 60, 900, top+1200, 700, 'alu')
    m.box(860, top+620, 100, 906, top+1100, 660, 'glass')
    arm = lattice(15000, 200, 1000 if fine else 2000)
    arm.f = [(p[:, [1, 0, 2]]*(1, -1, 1), n[:, [1, 0, 2]]*(1, -1, 1), mm, ao, uv) for p, n, mm, ao, uv in arm.f]
    m.add(arm, (0, top+700, 0))
    back = lattice(4600, 200, 1000 if fine else 2300)
    back.f = [(p[:, [1, 0, 2]]*(-1, 1, 1), n[:, [1, 0, 2]]*(-1, 1, 1), mm, ao, uv) for p, n, mm, ao, uv in back.f]
    m.add(back, (0, top+700, 0))
    m.box(-4700, top-300, -330, -3500, top+560, 330, 'concrete')
    m.box(-120, top+300, -120, 120, top+3000, 120, PAINT)
    for x in (9500, -4200):
        m.tube([(0, top+2960, 0), (x, top+900, 0)], 24, 'metal', 4)
    m.tube([(10800, top+500, 0), (10800, top-7000, 0)], 14, 'metal', 4)
    m.box(10640, top-7400, -90, 10960, top-7000, 90, PAINT)
    return m


PROPS = {
    'lamp_tall': (lamp_tall, 170, ('fixed', 60)), 'lamp_double': (lamp_double, 190, ('fixed', 70)),
    'lamp_old': (lamp_old, 120, ('fixed', 60)), 'lamp_quay': (lamp_quay, 130, ('fixed', 60)),
    'traffic_light': (traffic_light, 90, ('fixed', 50)), 'signpost': (signpost, 60, ('fixed', 40)), 'bus_stop': (bus_stop, 90, None),
    'billboard': (billboard, 260, None), 'bench': (bench, 60, ('loose', 'box', 70)), 'bench_stone': (bench_stone, 60, ('fixed', 0)),
    'bin_street': (bin_street, 55, ('loose', 'cylinder', 38)), 'bollard': (bollard, 40, ('fixed', 50)),
    'bollard_quay': (bollard_quay, 50, ('fixed', 110)), 'phone_box': (phone_box, 90, ('fixed', 0)), 'post_box': (post_box, 60, ('fixed', 100)),
    'shelter': (shelter, 100, ('fixed', 0)), 'railing': (railing, 70, None), 'fence_park': (fence_park, 80, None),
    'planter': (planter, 60, ('loose', 'cylinder', 160)), 'hydrant': (hydrant, 40, ('loose', 'cylinder', 60)),
    'cafe': (cafe, 45, ('loose', 'box', 24)), 'parasol': (parasol, 60, ('loose', 'cylinder', 18)), 'newsstand': (newsstand, 80, ('fixed', 0)),
    'stall': (market.stall, 90, ('loose', 'box', 240)), 'kiosk_clock': (kiosk_clock, 110, ('fixed', 120)),
    'crate': (crate, 50, ('loose', 'box', 22)), 'barrel': (barrel, 50, ('loose', 'cylinder', 26)), 'cone': (cone, 40, ('loose', 'cylinder', 3)),
    'barrier': (barrier, 45, ('loose', 'box', 14)), 'wheelie': (wheelie, 45, ('loose', 'box', 16)), 'bags': (bags, 40, ('loose', 'box', 9)),
    'pallet': (pallet, 45, ('loose', 'box', 20)), 'skip': (skip, 80, ('fixed', 0)), 'container': (container, 260, ('fixed', 0)),
    'chimney_pot': (chimney_pot, 60, None), 'rooflight': (rooflight, 60, None), 'dormer': (dormer, 150, None), 'ac_unit': (ac_unit, 90, None), 'vent': (vent, 70, None),
    'duct': (duct, 90, None), 'skylight': (skylight, 90, None), 'water_tank': (water_tank, 200, None), 'aerial': (aerial, 80, None),
    'mast': (mast, 600, None),
    'tree_a': (trees.tree('tree_a'), 150, ('fixed', 100)), 'tree_b': (trees.tree('tree_b'), 160, ('fixed', 115)),
    'tree_c': (trees.tree('tree_c'), 160, ('fixed', 95)), 'hedge': (hedge, 80, None), 'bed': (bed, 80, None),
    'chimney': (chimney, 900, None), 'spire': (spire, 900, None), 'pinnacle': (pinnacle, 400, None), 'cross': (cross, 200, ('fixed', 0)),
    'fountain': (fountain, 200, ('fixed', 0)), 'column': (column, 600, ('fixed', 0)), 'crane_tower': (crane_tower, 800, ('fixed', 0)),
}

if __name__ == '__main__':
    for n, (make, far, body) in PROPS.items():
        a, b = make(True).finish(), make(False).finish()
        print(f'{n:14s} {len(a[1])//3:5d} {len(b[1])//3:5d} tris  scale {a[2]:.3f}')


def folded_shade(fine):
    """Tied round the pole outside a narrow shop. Same weighted foot as the open shade."""
    m = Mesh()
    m.lathe([(130, 0), (130, 50), (22, 60), (18, 1120), (0, 1130)], 10 if fine else 5, 'metal')
    for j in range(8):
        cloth = Mesh()
        cloth.poly([(-46, 514, 106), (0, 496, 88), (0, 1076, 29), (-14, 1076, 32)], 'fabric')
        cloth.poly([(0, 496, 88), (46, 524, 106), (14, 1076, 32), (0, 1076, 29)], 'fabric', .78)
        m.add(cloth, turn=j*45)
    m.lathe([(111, 516), (32, 1082), (18, 1106)], 8, 'fabric', ao=.7)
    m.lathe([(88, 710), (84, 738)], 12, 'rubber', cap=False)
    return m


def stop_tap(fine):
    m = Mesh()
    m.box(-53, -3, -65, 53, 3, 65, 'rubber', 'd', bevel=2)
    m.box(-45, 3, -56, 45, 5, 56, 'rubber', 'd')
    m.box(-41, 5, -50, 41, 7, 50, 'slate', 'd', ao=.72)
    if fine:
        m.box(-13, 7, 27, 13, 8, 36, 'rubber')
        for x in (-25, 25):
            m.box(x-8, 5, -57, x+8, 10, -39, 'steel')
        for x in (-22, 0, 22):
            m.box(x-2, 7, -23, x+2, 9, 11, 'rubber')
    return m


def dropped_glove(fine):
    m = Mesh()
    m.box(-21, 0, -24, 21, 7, 16, 'cloth', bevel=3)
    m.box(-20, 0, -44, 20, 9, -22, 'cloth', bevel=3)
    m.box(-20, 8, -39, 20, 10, -35, 'fabric')
    for i, length in enumerate((22, 34, 38, 31)):
        digit = Mesh().box(-5, 0, -5, 5, 6, length, 'cloth', bevel=2 if fine else 0)
        m.add(digit, (i*10-15, 0, 14), 6*i-9)
    m.add(Mesh().box(-6, 0, -5, 6, 7, 24, 'cloth', bevel=2), (19, 0, -6), 50)
    return m


def brick_ends(fine):
    m = Mesh()
    for x, z, angle, w in ((0, 0, 15, 41), (-44, 34, -28, 29), (23, 40, 54, 16)):
        piece = Mesh().box(-w/2, 0, -w/3, w/2, w*.46, w/3, 'brick_red', bevel=3 if fine else 0)
        if fine:
            piece.box(-w*.33, w*.45, -w*.26, w*.4, w*.5, w*.08, 'rustic')
        m.add(piece, (x, 0, z), angle)
    return m
