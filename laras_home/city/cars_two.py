"""A motorcycle, a moped, a bicycle. They stand upright; the parked ones lean on their stands (cars.lean).

What turns lies in meshes of its own, so that the game can ride them: Two.part(name, at) opens one, at is what it turns about.
Two.rake: how far back the steering head leans. The rider's places are among the sockets (millimetres; peg: the middle of a foot rest)."""
import math

import numpy as np

from bodywork import AMBER, CHROME, CLEAR, GREY, MM, PAINT, RED, SILVER, Line, Shell, bar, cube, dye, prism, put, turned
from carbody import ALLOY, HOLE, TYRE, blot, plate
from cars_heavy import Loose, _beam
from mesh import Mesh

ENGINE, HIDE = dye(96, 98, 102, .4, True), dye(20, 20, 21, .6)


class Two(Loose):
    """fork: bars, lamp, front mudguard. The front wheel hangs on it."""
    def __init__(self, lod):
        super().__init__(lod)
        self.loose, self.rake = {}, 0.

    def part(self, name, at):
        self.loose[name] = Mesh(), np.array(at, float)
        return self.loose[name][0]

    def frame(self):                    # what does not turn
        return super().finish()

    def finish(self, wheels=True):
        m = self.frame()
        for q, _ in self.loose.values():
            m.add(q)
        return m


def ring(m, R, T, n, rim=PAINT, k=.80):
    """A tyre round as a sausage, with its rim, both sides alike."""
    h = T/2
    turned(m, [(R*k, -h*.55), (R-h*.75, -h), (R, 0), (R-h*.75, h), (R*k, h*.55)], n, TYRE, sharp=80)
    turned(m, [(R*k, h*.55), (R*k-14, h*.42), (R*k-14, -h*.42), (R*k, -h*.55)], n, rim, sharp=30)


def cast(m, R, T, n, k=.80, spokes=5, hub=46, mat=ALLOY):
    """A bike's cast wheel."""
    ring(m, R, T, n, mat, k)
    turned(m, [(0, T*.55), (hub, T*.5), (hub, -T*.5), (0, -T*.55)][::-1], max(6, n//2), mat, sharp=40)
    for i in range(spokes):
        a = 2*math.pi*i/spokes
        c, s = math.cos(a), math.sin(a)
        q0, q1 = np.array([0, c, s])*hub*.8, np.array([0, c, s])*(R*k-8)
        d = np.array([0, -s, c])
        x = np.array([1., 0, 0])
        w0, w1, t = 24, 17, T*.16
        f = [q0-d*w0, q1-d*w1, q1+d*w1, q0+d*w0]
        put(m, mat, [p+x*t for p in f][::-1])
        put(m, mat, [p-x*t for p in f])
        for i0, i1 in ((0, 1), (2, 3)):
            e = [f[i0]+x*t, f[i1]+x*t, f[i1]-x*t, f[i0]-x*t]
            put(m, mat, e, .8)


def brake(m, r, x, n):
    turned(m, [(r, x-3), (r, x+3), (r*.6, x+3)], n, CHROME, sharp=20)
    turned(m, [(r*.6, x-3), (r, x-3)], n, CHROME, sharp=20)


def blob(c, mat, shell, low, tol=None, lid=None):
    """A small shell of one material."""
    for s in shell.sheets(tol or (1.6, 9., 30.)[c.lod], low, rolls=2 if c.fine else 1):
        s.bend = (.3, .8, 1.2)[c.lod]
        s.add(s.domain, mat)
        s.emit(c.half)


def lamp(m, c, at, r, deep, mat=CLEAR, shellmat=CHROME, front=True, n=12):
    """A round lamp looking ahead or behind."""
    n = n if c.fine else 6
    s = 1 if front else -1
    q = Mesh()
    turned(q, [(0, -deep), (r*.6, -deep*.8), (r, 0)], n, shellmat, sharp=60)
    name, (code, _) = mat
    a = [2*math.pi*i/n for i in range(n)]
    q.poly(np.array([(r*.03, r*.93*math.cos(t), r*.93*math.sin(t)) for t in a])*MM, name, 1., [(code+.38*math.sin(t), .5+.48*math.cos(t)) for t in a])
    # turned round x; its outside must look along z
    q.f = [(np.stack([-p[:, 2]*s, p[:, 1], p[:, 0]*s], 1), np.stack([-v[:, 2]*s, v[:, 1], v[:, 0]*s], 1), k, ao, uv) for p, v, k, ao, uv in q.f]
    m.add(q, np.array(at)*MM)


def wheels(c, R, zf, zr, T, make):
    for k, z, t in (('wheel_front', zf, T[0]), ('wheel_rear', zr, T[1])):
        q = Mesh()
        make(q, z, t)
        c.part(k, (0, R-4, z)).add(q, (0, (R-4)*MM, z*MM))


def motorcycle(lod=0):
    """A big four-cylinder roadster of about 1990."""
    c = Two(lod)
    f, m, n = c.fine, c.one, (20, 10, 6)[lod]
    R, zf, zr = 318, 760, -720
    h, c.rake = c.part('fork', (0, 960, 362)), 28.2
    if lod < 2:
        wheels(c, R, zf, zr, (110, 150), lambda q, z, t: cast(q, R, t, n, spokes=5 if f else 3))
    else:
        for k, z, t in (('wheel_front', zf, 110), ('wheel_rear', zr, 150)):
            q = Mesh()
            turned(q, [(0, -t/2), (R, -t/2), (R, t/2), (0, t/2)], 8, TYRE)
            c.part(k, (0, R, z)).add(q, (0, R*MM, z*MM))
    # the fork, leaning back
    top, axle = np.array([0, 985, 400]), np.array([0, R-4, zf])
    d = (top-axle)/np.linalg.norm(top-axle)
    k = 7 if f else 4
    for s in (-1, 1):
        x = np.array([s*95, 0, 0])
        bar(h, ENGINE, [axle+x-d*20, axle+x+d*330], 29, k)
        bar(h, CHROME, [axle+x+d*330, axle+x+d*735], 20, k, False)
        if f:
            q = Mesh()
            brake(q, 148, s*66, 18)
            h.add(q, (0, (R-4)*MM, zf*MM))
            cube(h, HIDE, s*66-20, R+60, zf-190, s*66+20, R+150, zf-110)
    for y in (300, 660):
        if lod < 2:
            p = axle+d*y
            cube(h, HIDE, -120, p[1]-20+60, p[2]-34, 120, p[1]+22+60, p[2]+34)
    a = np.linspace(.26, .94, 10 if f else 5)*math.pi                              # front mudguard
    for t0, t1 in zip(a[:-1], a[1:]):
        g = lambda t, x: (x, R+(R+13)*math.sin(t), zf+(R+13)*math.cos(t))
        for q in ([g(t0, 62), g(t0, -62), g(t1, -62), g(t1, 62)],):
            put(h, PAINT, q)
            put(h, HIDE, q[::-1])
    bar(m, ENGINE, [(0, 895, 211), (0, 910, 394), (0, 789, 456)], 42, k)
    bar(m, HIDE, [(0, 808, -657), (0, 640, -790)], 27, k)
    bar(m, HIDE, [(-186, 640, -790), (186, 640, -790)], 10, k)
    lamp(h, c, (0, 860, 560), 92, 130, n=14)
    if lod < 2:
        for s in (-1, 1):
            turned(h, [(0, -30), (46, -30), (46, 34), (0, 34)], 8 if f else 5, HIDE, (s*56, 1010, 440))
        bar(h, CHROME, [(-370, 1050, 250), (-210, 1085, 370), (0, 1040, 400), (210, 1085, 370), (370, 1050, 250)], 12, 5 if f else 3)
        for s in (-1, 1):
            bar(h, HIDE, [(s*270, 1072, 325), (s*385, 1046, 238)], 19, 6 if f else 4)
            cube(h, HIDE, s*300-50, 1170, 350, s*300+50, 1240, 372, '', 8 if f else 0)
            put(h, CHROME, [(s*300-42, 1176, 349), (s*300-42, 1234, 349), (s*300+42, 1234, 349), (s*300+42, 1176, 349)])
            if f:
                bar(h, HIDE, [(s*240, 1080, 350), (s*300, 1180, 362)], 6, 4, False)
                bar(h, HIDE, [(s*80, 840, 470), (s*200, 840, 480)], 8, 4, False)
                bar(m, HIDE, [(s*60, 640, -790), (s*170, 640, -800)], 8, 4, False)
            for o, y, z, w in ((h, 840, 500, 210), (m, 640, -790, 180)):
                cube(o, AMBER, s*w-34, y-24, z-28, s*w+34, y+24, z+28, '', 8 if f else 0)
    tank = Shell(Line((700, 60), (780, 118, 40), (860, 140, 40), (960, 126)), Line((700, 230), (820, 292, 60), (960, 270)), Line((700, -170), (960, -190)), -60, 120,
                 Line((-200, 905), (-60, 965, 80), (120, 1000, 100), (300, 960)), nf=2.6, nr=3.4, crown=26, rho=46, at=860,
                 taper=Line((-190, 44), (60, 0, 160), (300, 10)))
    blob(c, PAINT, tank, 700)
    prism(m, HIDE, [(-150, 800), (-160, 880), (-320, 860), (-420, 880), (-760, 925), (-800, 890), (-480, 800)], -118, 118)       # the seat
    prism(m, PAINT, [(-500, 720), (-480, 800), (-800, 890), (-900, 870), (-860, 800)], -92, 92)
    for s in (-1, 1):
        q = [(s*108, 640, -80), (s*112, 800, -110), (s*108, 800, -420), (s*104, 660, -330)]
        put(m, PAINT, q if s < 0 else q[::-1])
    cube(m, RED, -70, 800, -915, 70, 862, -880, '', 6 if f else 0)
    prism(m, HIDE, [(-880, 800), (-860, 820), (-1010, 470), (-1030, 470)], -90, 90)
    if lod < 2:
        plate(m, 510, -1034, False, 1, square=True, tilt=-26)
    # engine: a crankcase, four cylinders across, fins
    cube(m, ENGINE, -215, 270, -210, 215, 440, 230, '', 34 if f else 0)
    q = Mesh()
    cube(q, ENGINE, -170, 430, -20, 170, 640, 170)
    if f:
        for i in range(7):
            cube(q, ALLOY, -192, 446+i*26, -44, 192, 456+i*26, 196)
    cube(q, HIDE, -185, 640, -30, 185, 700, 150, 'd', 16 if f else 0)
    m.add(q)
    for x in (-132, -44, 44, 132) if lod < 2 else (0,):
        bar(m, CHROME, [(x, 560, 190), (x, 530, 270), (x*.9, 380, 330), (x*.7, 260, 240), (x*.4-20, 235, -60)] if f else [(x, 560, 190), (x*.9, 380, 330), (x*.4-20, 235, -60)],
            19, 6 if f else 3, False)
        if f:
            cube(m, HIDE, x-28, 560, -120, x+28, 620, -20)
    bar(m, CHROME, [(-60, 235, -60), (-150, 260, -260), (-190, 300, -420), (-196, 380, -880)], [30, 34, 48, 52], 10 if f else 5)
    for s in (-1, 1):
        _beam(m, ENGINE, (s*112, 380, -200), (s*112, R-4, zr), 34, 62)
        bar(m, CHROME, [(s*122, 350, zr+90), (s*122, 760, -500)], 26, 6 if f else 4)
        bar(m, HIDE, [(s*60, 900, 330), (s*120, 420, 260), (s*120, 250, 100), (s*120, 250, -200)] if lod < 2 else [(s*60, 900, 330), (s*120, 260, 100)], 17, 5 if f else 3)
        if lod < 2:
            bar(m, HIDE, [(s*150, 300, -120), (s*250, 300, -130)], 14, 5 if f else 4)
    if lod < 2:
        a = np.linspace(.25, .95, 5)*math.pi
        for t0, t1 in zip(a[:-1], a[1:]):
            g = lambda t, x: (x, R+(R+40)*math.sin(t), zr+(R+40)*math.cos(t))
            put(m, HIDE, [g(t0, 80), g(t0, -80), g(t1, -80), g(t1, 80)])
        bar(m, ENGINE, [(120, 277, 60), (120, 250, 60)], 17, 4)
        bar(c.part('stand', (120, 250, 60)), HIDE, [(120, 250, 60), (222, 22, 150)], 11, 4)
        cube(c.loose['stand'][0], HIDE, 200, 19, 122, 244, 29, 172)
    blot(c.part('shade', (0, 0, 0)), 60, -900, 950, .75, 110)
    c.axles = [(zf, 1), (zr, 1)]
    c.R, c.T, c.wide = R, 130, 65
    c.sockets = dict(seat_driver=(0, 880, -330), seat_rear=(0, 925, -620), exhaust=(-196, 380, -880), grip_left=(340, 1056, 270), grip_right=(-340, 1056, 270),
                     peg_left=(210, 312, -126), peg_right=(-210, 312, -126), foot=(222, 22, 150),
                     plate_rear=(0, 510, -1034))
    c.extent = (1080, -1040, 1240)
    return c


def moped(lod=0):
    """Fifty cubic centimetres and a leg shield."""
    c = Two(lod)
    f, m, n = c.fine, c.one, (16, 9, 6)[lod]
    R, zf, zr = 212, 590, -590
    h, c.rake = c.part('fork', (0, 940, 342)), 17.
    if lod < 2:
        wheels(c, R, zf, zr, (84, 90), lambda q, z, t: cast(q, R, t, n, .70, 3 if f else 2, 60, GREY))
    else:
        for k, z in (('wheel_front', zf), ('wheel_rear', zr)):
            q = Mesh()
            turned(q, [(0, -42), (R, -42), (R, 42), (0, 42)], 7, TYRE)
            c.part(k, (0, R, z)).add(q, (0, R*MM, z*MM))
    shield = [(330, 300), (420, 330), (470, 620), (390, 900), (330, 960), (350, 860), (410, 620), (370, 380)]
    prism(m, PAINT, shield, -190, 190)
    prism(m, PAINT, [(470, 330), (640, 420), (700, 470), (560, 520), (470, 640)], -92, 92)                 # the nose over the wheel
    cube(m, HIDE, -170, 250, -260, 170, 310, 380, '', 12 if f else 0)                                       # the floor
    tail_ = Shell(Line((300, 120), (420, 166, 60), (640, 150, 40), (760, 120)), Line((300, -160), (760, -150)), Line((300, -560), (460, -760, 80), (760, -820)), -520, -300,
                  Line((-840, 760), (-140, 720)), nf=4., nr=2.6, crown=10, rho=22, at=520)
    blob(c, PAINT, tail_, 300)
    prism(m, HIDE, [(-150, 720), (-140, 790), (-260, 810), (-420, 800), (-760, 850), (-800, 800), (-780, 750)], -122, 122)
    bar(m, ENGINE, [(0, 330, 420), (0, 940, 330)], 34, 6 if f else 4)
    for s in (-1, 1):
        bar(h, ENGINE, [(s*62, R, zf), (s*62, 430, zf-70)], 20, 5 if f else 3)
    prism(h, PAINT, [(250, 930), (440, 930), (470, 1000), (400, 1040), (260, 1030)], -110, 110)
    lamp(h, c, (0, 985, 462), 66, 60)
    if lod < 2:
        for s in (-1, 1):
            bar(h, CHROME, [(s*90, 985, 350), (s*250, 1010, 300), (s*330, 1000, 240)], 11, 5 if f else 3)
            bar(h, HIDE, [(s*240, 1010, 305), (s*345, 998, 230)], 18, 5 if f else 4)
            cube(h, AMBER, s*170-34, 940, 440, s*170+34, 990, 480, '', 6 if f else 0)
            cube(m, AMBER, s*130-30, 600, -800, s*130+30, 650, -770)
        bar(h, HIDE, [(-270, 1010, 300), (-300, 1130, 310)], 6, 4, False)
        turned(h, [(0, -8), (52, -8), (52, 8), (0, 8)], 8, HIDE, (-306, 1160, 310))
        cube(m, HIDE, -90, 250, -480, 40, 420, -180, '', 14 if f else 0)
        cube(m, ENGINE, 40, 180, -700, 150, 330, -260, '', 26 if f else 0)
        bar(m, HIDE, [(-120, 230, -200), (-170, 230, -400), (-170, 260, -760)], [16, 40, 40], 8 if f else 5)
        for s in (-1, 1):
            bar(c.part('stand', (0, 250, -120)) if s < 0 else c.loose['stand'][0], HIDE, [(s*60, 250, -120), (s*150, 3, -170)], 10, 4)
        plate(m, 420, -842, False, 2, square=True, tilt=-24)
        prism(m, HIDE, [(-800, 640), (-790, 660), (-850, 410), (-862, 410)], -90, 90)
        bar(m, CHROME, [(-90, 780, -760), (-90, 880, -900), (90, 880, -900), (90, 780, -760)], 8, 4)
    cube(m, RED, -66, 660, -828, 66, 730, -790, '', 6 if f else 0)
    blot(c.part('shade', (0, 0, 0)), 60, -700, 700, .75, 110)
    c.axles = [(zf, 1), (zr, 1)]
    c.R, c.T, c.wide = R, 86, 43
    c.sockets = dict(seat_driver=(0, 800, -330), exhaust=(-170, 260, -760), grip_left=(310, 1002, 256), grip_right=(-310, 1002, 256), plate_rear=(0, 420, -842),
                     peg_left=(118, 318, 170), peg_right=(-118, 318, 170), foot=(150, 3, -170))
    c.extent = (820, -905, 1210)
    return c


def bicycle(lod=0, style='roadster'):
    """A diamond frame, mudguards, a stand at the back wheel."""
    c = Two(lod)
    f, m = c.fine, c.one
    low_step = style in ('shopper', 'post')
    rough = style == 'trail'
    n = (32, 16, 8)[lod]
    R, zf, zr = 342, 520, -510
    o, c.rake = c.part('fork', (0, 830, 330)), 17.9
    for k, z in (('wheel_front', zf), ('wheel_rear', zr)):
        q = Mesh()
        if lod < 2:
            width = 26 if rough else 11 if style == 'club' else 17
            turned(q, [(R-22, -width), (R, -.58*width), (R, .58*width), (R-22, width)], n, TYRE, sharp=80)
            turned(q, [(R-22, 15), (R-38, 11), (R-38, -11), (R-22, -15)], n, SILVER, sharp=20)
            turned(q, [(0, -34), (18, -34), (18, 34), (0, 34)], 6, SILVER)
            for i in range(32 if f else 8):
                a = 2*math.pi*i/(32 if f else 8)
                s = 28 if i % 2 else -28
                p = [np.array([s, 16*math.cos(a-.5), 16*math.sin(a-.5)]), np.array([0, (R-34)*math.cos(a), (R-34)*math.sin(a)])]
                bar(q, SILVER, p, 1.6 if f else 3, 3, False)
        else:
            turned(q, [(R, -12), (R, 12)], 10, TYRE)
            turned(q, [(R-44, 12), (R-44, -12)], 10, SILVER)
        if f and style != 'club':
            cube(q, AMBER, -5, 191, -14, 5, 254, 14)
        c.part(k, (0, R, z)).add(q, (0, R*MM, z*MM))
    bb, seat_, head, low = np.array([0, 290, -70]), np.array([0, 800, -245]), np.array([0, 830, 330]), np.array([0, 700, 372])
    k = 7 if f else 4
    for a, b, r in ((bb, seat_, 16), (seat_+(0, -335, 115) if low_step else seat_+(0, -110, 38) if rough else seat_+(0, -30, 10), head, 15), (bb, low, 18), (low-(0, 26, -9), head+(0, 26, -9), 19)):
        bar(m, PAINT, [a, b], r, k)
    for s in (-1, 1):
        x = np.array([s*52, 0, 0])
        bar(m, PAINT, [bb+x*.5, np.array([0, R, zr])+x], 10, 5 if f else 3)
        bar(m, PAINT, [seat_-(0, 40, -14)+x*.3, np.array([0, R, zr])+x], 8, 5 if f else 3)
        bar(o, PAINT, [low+x*.8-(0, 20, -8), np.array([0, 540, 420])+x*.9, np.array([0, R, zf])+x*.9], [14, 12, 9], 6 if f else 3)
    bar(m, SILVER, [seat_, seat_+(0, 159, -55)], 13, 6 if f else 4)
    bar(o, SILVER, [head, head+(0, 130, -44), head+(0, 150, 20)], 13, 6 if f else 4)
    saddle = seat_+(0, 130, -45)
    prism(m, HIDE, [(saddle[2]+160, saddle[1]+14), (saddle[2]+150, saddle[1]+44), (saddle[2]-72, saddle[1]+60), (saddle[2]-78, saddle[1]+10)], -32, 32)
    prism(m, HIDE, [(saddle[2]-10, saddle[1]+20), (saddle[2]-20, saddle[1]+52), (saddle[2]-78, saddle[1]+62), (saddle[2]-82, saddle[1]+14)], -72, 72)
    h = head+(0, 150, 20)
    if style == 'club':
        for sign in (-1, 1):
            x = 210*sign
            bar(o, HIDE, [h, h+(x, 0, 4), h+(x, -12, 78), h+(x, -75, 100),
                          h+(x, -135, 65), h+(x, -145, -106)], 14, k)
            bar(o, SILVER, [h+(x, -8, 70), h+(x, -102, 126)], 7, 4)
    elif rough:
        bar(o, SILVER, [h+(-294, 0, -24), h, h+(294, 0, -24)], 12, k)
    else:
        bar(o, SILVER, [h+(-258, 46, -196), h+(-238, 44, -90), h+(-130, 22, 12), h, h+(130, 22, 12), h+(238, 44, -90), h+(258, 46, -196)], 11, 5 if f else 3)
    if lod < 2:
        for s in (-1, 1):
            if rough:
                bar(o, HIDE, [h+(s*190, 0, -16), h+(s*300, 0, -24)], 17, k)
                bar(o, SILVER, [h+(s*178, 0, -15), h+(s*224, -26, 39), h+(s*275, -27, 26)], 6, 4)
            elif style != 'club':
                bar(o, HIDE, [h+(s*243, 44, -112), h+(s*261, 46, -210)], 16, 6 if f else 4)
                bar(o, SILVER, [h+(s*222, 42, -82), h+(s*206, 25, -180)], 6, 4)
            bar(m, SILVER, [(s*50, R, zr), (s*19, 576, zr-263)], 4, 3)
        bar(m, SILVER, [(0, 570, zr-260), (0, 590, zr-321)], 10, 4)
        bar(o, SILVER, [(0, 801, 330), (0, 801, 428)], 10, 4)
        bar(m, ENGINE, [(-70, 290, -70), (70, 290, -70)], 16, 6)
        w = c.part('crank', bb)
        turned(w, [(0, -46), (92, -46), (92, -40), (0, -40)], 16 if f else 8, GREY, tuple(bb))
        for s in (-1, 1):
            e = bb+(s*66, 0, s*-163)                                               # level, the right one ahead
            _beam(w, SILVER, bb+(s*66, 0, 0), e, 14, 24)
            cube(c.part('pedal_left' if s > 0 else 'pedal_right', e+(s*52, 0, 0)), HIDE, e[0]+s*52-46, e[1]-12, e[2]-34, e[0]+s*52+46, e[1]+12, e[2]+34)
        for y in (88, -88):                                               # the chain
            _beam(m, HOLE, bb+(-43, y, 0), np.array([-43, R+y*.5, zr]), 6, 8)
        turned(m, [(0, -46), (44, -46), (44, -38), (0, -38)], 10 if f else 6, HOLE, (0, R, zr))
        for q, z, a0, a1 in ((o, zf, .30, .88), (m, zr, .10, .90)):                    # mudguards
            a = np.linspace(a0, a1, 11 if f else 5)*math.pi
            for t0, t1 in zip(a[:-1], a[1:]):
                g = lambda t, x: (x, R+(R+9)*math.sin(t), z+(R+9)*math.cos(t))
                put(q, PAINT, [g(t0, 24), g(t0, -24), g(t1, -24), g(t1, 24)])
                put(q, HIDE, [g(t0, 24), g(t1, 24), g(t1, -24), g(t0, -24)])
        cube(m, RED, -22, 560, zr-332, 22, 610, zr-310)
        lamp(o, c, (0, 800, 430), 34, 50, n=8)
        bar(c.part('stand', (46, 250, -330)), SILVER, [(46, 250, -330), (168, 22, -300)], 9, 5 if f else 3)
        cube(c.loose['stand'][0], HIDE, 155, 19, -317, 181, 34, -283)
    if lod < 2:
        fittings(c, style)
    if f:                                                                              # brake cables
        for s in (-1, 1):
            bar(o, HIDE, [h+(s*210, 0, 10) if rough or style == 'club' else h+(s*236, 34, -70), h+(s*140, 0, 90), h+(s*20, -150, 60)], 3, 3, False)
    blot(c.part('shade', (0, 0, 0)), 16, -700, 700, .7, 60)
    c.axles = [(zf, 1), (zr, 1)]
    c.R, c.T, c.wide = R, 30, 15
    c.sockets = dict(seat_driver=(0, 985, -290), grip_left=(252, 1025, 188), grip_right=(-252, 1025, 188), crank=tuple(bb),
                     peg_left=tuple(bb+(118, 0, -163)), peg_right=tuple(bb+(-118, 0, 163)), foot=(168, 22, -300))
    if rough or style == 'club':
        x, y, z = (245, 980, 330) if rough else (210, 970, 411)
        c.sockets.update(grip_left=(x, y, z), grip_right=(-x, y, z))
    c.extent = (865, -855, 1010)
    return c


TWO = dict(motorcycle=motorcycle, moped=moped, bicycle=bicycle)

def fittings(c, style):
    m, o = c.one, c.loose['fork'][0]
    old = dye(121, 66, 40, .8)
    if style in ('shopper', 'post'):
        # A wire basket with a rolled lip, braced back to both fork blades.
        wicker = dye(148, 99, 55, .72) if style == 'shopper' else GREY
        cube(o, wicker, -154, 840, 401, 154, 850, 620)
        for y in (852, 921, 1015):
            bar(o, wicker, [(-154, y, 401), (154, y, 401), (154, y, 620), (-154, y, 620), (-154, y, 401)], 6, 4)
        for s in (-1, 1):
            bar(o, GREY, [(s*42, 650, 392), (s*100, 845, 553)], 7, 4)
            for x in range(-150, 151, 38 if c.fine else 75):
                z = 620 if s > 0 else 401
                bar(o, wicker, [(x, 846, z), (x, 1017, z)], 4, 3)
            for z in range(401, 621, 44 if c.fine else 110):
                bar(o, wicker, [(154*s, 846, z), (154*s, 1017, z)], 4, 3)
            bar(m, old if style == 'shopper' else GREY, [(s*52, 342, -510), (s*62, 730, -690), (s*62, 730, -384), (0, 815, -250)], 7, 4)
        cube(m, GREY, -66, 724, -690, 66, 734, -384)
        if style == 'post':
            for s in (-1, 1):
                cube(m, dye(147, 24, 28, .72), s*137-61, 436, -695, s*137+61, 734, -438, '', 14)
                cube(m, HIDE, s*137-64, 675, -701, s*137+64, 741, -431)
            cube(o, dye(201, 173, 120, .85), -119, 851, 424, 110, 1046, 589)
    if c.fine:
        for s in (-1, 1):
            bar(m, old if style == 'roadster' else GREY, [(s*50, 341, -510), (s*51, 320, -510)], 11, 5)
        bar(o, GREY, [(131, 980, 341), (131, 1008, 341)], 7, 5)
        bar(o, GREY, [(131, 1005, 341), (131, 1030, 341)], 18, 7)
        for i in range(8):
            a = i*math.pi/4
            cube(m, SILVER, -49, 284+63*math.sin(a), -76+63*math.cos(a), -44, 296+63*math.sin(a), -64+63*math.cos(a))


def parked(c, degrees, lock=True):
    """Only the sleeping mesh has a lock. Keep the hinge and the rolling parts unturned in TWOS."""
    m = c.frame()
    pivot = c.loose['fork'][1]*MM
    axis = np.array([0., math.cos(math.radians(c.rake)), -math.sin(math.radians(c.rake))])
    a = math.radians(degrees)
    def turn(p):
        return p*math.cos(a)+np.cross(axis, p)*math.sin(a)+np.outer(p@axis, axis)*(1-math.cos(a))
    for name, (q, _) in c.loose.items():
        if name in ('fork', 'wheel_front'):
            m.f.extend((turn(p-pivot)+pivot, turn(n), k, ao, uv) for p, n, k, ao, uv in q.f)
        else:
            m.add(q)
    if lock and 'crank' in c.loose:
        bar(m, HIDE, [(64, 446, -524), (68, 540, -310), (45, 606, -258), (-44, 606, -258),
                      (-69, 540, -310), (-64, 446, -524), (64, 446, -524)], 10, 5)
        cube(m, GREY, -82, 429, -541, 82, 463, -507)
        cube(m, dye(222, 161, 43, .4), 45, 425, -545, 69, 467, -503)
    return m

def helmet(lod):
    """The courier's fibreglass shell, rubber bead and smoked visor."""
    m = Mesh()
    ivory, glass = dye(224, 219, 199, .28), dye(37, 50, 64, .12, True)
    band = dye(135, 27, 17, .4)
    # Rings from neck to crown. The chin piece projects beyond the visor.
    rows = [(-137, 90, 108, 21), (-125, 118, 148, 24), (-109, 125, 155, 25),
            (-73, 135, 157, 18), (-59, 136, 157, 16), (-46, 137, 158, 13),
            (14, 141, 162, 5), (46, 138, 161, 3), (55, 136, 157, 1),
            (67, 132, 151, 0), (80, 126, 143, 0), (117, 103, 115, -4),
            (143, 72, 83, -5), (158, 38, 45, -7), (162, 1, 1, -7)]
    sides = 24 if not lod else 12
    def at(i, j):
        y, w, d, z = rows[i]
        a = j*math.tau/sides
        return w*math.sin(a), y, z+d*math.cos(a)
    for i in range(len(rows)-1):
        for j in range(sides):
            front = math.cos((j+.5)*math.tau/sides) > .12
            mat = HIDE if i == 0 else band if i == 9 else ivory
            if front and 3 <= i <= 7:
                mat = glass if 4 <= i <= 6 else HIDE
            put(m, mat, [at(i,j), at(i,j+1), at(i+1,j+1), at(i+1,j)])
    for s in (-1,1):
        bar(m, ENGINE, [(s*132, 1, 14), (s*146, 1, 14)], 16)
    return m


def hot_box(lod):
    """Insulated box and carrier, fitted on the delivery run only."""
    m = Mesh()
    for s in (-1,1):
        bar(m, ENGINE, [(s*114, 650, -670), (s*114, 815, -890)], 11)
        bar(m, ENGINE, [(s*114, 732, -563), (s*114, 815, -653)], 11)
    cube(m, HIDE, -205, 800, -944, 205, 826, -553)
    cube(m, dye(160, 32, 18, .5), -222, 826, -960, 222, 1112, -540, '', 12 if not lod else 0)
    cube(m, HIDE, -226, 1086, -965, 226, 1101, -535)
    cube(m, dye(217, 187, 106, .45), -225, 936, -963, 225, 973, -537)
    return m
