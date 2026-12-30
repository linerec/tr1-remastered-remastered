"""run.py fit_j_dressc OLD NEW. Six UPS approaches, after UPS and DARK."""
from math import sin, cos, pi, ceil
from pathlib import Path
import sys

import numpy as np
import addcar
import bodies
import holds
from kit import Kit, M, Ready, lighten, rgb
from pack import MESH, VERTEX
from fit_j_ups import Street, entries, yards, axis, X, Y, Z
from fit_j_lantern import occupancy


def paint(r, g, b, kind='metal'):
    return kind, rgb(r, g, b)


iron = paint(57, 62, 63)
black = paint(31, 35, 38)
steel = paint(100, 112, 120)
silver = paint(171, 177, 170, 'alu')
chalk = paint(241, 227, 198, 'gloss')
marine = paint(35, 55, 84, 'gloss')
claret = paint(125, 44, 49, 'gloss')
blue = paint(131, 185, 213, 'gloss')
green = paint(41, 94, 78, 'gloss')
signal = paint(189, 52, 34, 'gloss')
brass = paint(209, 147, 68)
ochre = paint(237, 172, 58, 'gloss')
oxide = paint(126, 76, 49)
hemp = paint(213, 169, 106, 'fabric')
linen = paint(241, 234, 211, 'fabric')
rope = paint(79, 173, 211, 'gloss')
glass = paint(255, 222, 160, 'lamp')
timber = [paint(*c, 'cloth') for c in [(108, 82, 58), (140, 116, 85), (128, 103, 82), (159, 136, 105)]]
sides = (-1, 1)
zero = X*0


def pt(x, y, z):
    return np.array([x, y, z], float)


def strip(page, xy):
    # CLOSE's quay strips, street pages 169 to 176.
    col = page-140
    return (np.clip(xy, .005, .995)+[col%7, col//7])*[1/7, -1]+[-8, 0]


class Site(Kit):
    """In metres, standing at the bottom facing the climb. Left, up, out."""
    def __init__(self, town, key, origin, level, seat=False):
        super().__init__(fine=level == 0)
        self.mid = level < 2
        self.level = level
        self.town = town
        self.key = key
        self.seat = seat
        if key in yards:
            yaw = yards[key][3]
            reach = 6.52 if key == 'hospital' else 6.
        else:
            yaw, reach = entries[key][:2]
        f = axis(yaw)
        self.basis = np.array([np.cross(Y, f), Y, f])
        self.R = self.basis*[1, 1, -1]
        self.base = origin.copy().astype(float)
        if not seat:
            self.base += M*f*reach
            self.base[1] = town.ground(*self.base[::2])
        self.h = (origin[1]-self.base[1])/M
        self.o = (self.base-origin)*[1, 1, -1]/M
        self.n = (20, 10, 6)[level]

    def world(self, p):
        return self.base+M*(np.asarray(p)@self.basis)

    def ground_at(self, x, z):
        v = self.world((x, 0, z))
        return (self.town.ground(*v[::2])-self.base[1])/M

    def solid(self, c, w, h, d, matter=11):
        if self.fine:
            q = np.array(c)+h/2*Y
            # The town culls high strips under 25 cm wide as trim. A
            # tread is short along the flight and wide across it.
            if w < d:
                self.town.solid(self.world(q-w/2*X), self.world(q+w/2*X), d, h, matter)
            else:
                self.town.solid(self.world(q-d/2*Z), self.world(q+d/2*Z), w, h, matter)

    def block(self, c, w, h, d, mat, bevel=0, solid=False, ao=1.):
        c = np.array(c)
        half = pt(w, h, d)*.5
        self.box(*(c-half), *(c+half), mat, bevel=bevel, ao=ao)
        if solid:
            self.solid(c, w, h, d)
        if self.fine and mat in (claret, green, marine, chalk, ochre, iron, steel) and max(w, h) > .55:
            # A sliver of bare edge and the rust stain below it. Work
            # inside the bevel. Vary which end of the edge is worn.
            u = sin(c@[7.2, 3.07, 8.6])
            for i in range(2 if h > 1.7 else 1):
                x = (.32-.68*i)*w if h > w else .32*u*w
                y = (.26-.41*i+.11*u)*h if h > w else .26*h
                q = c+pt(x, y, d*.5+.002)
                a, b = min(.092, .17*w), min(.14+.063*u, .137*h)
                self.poly([q, q-b*Y, q+.47*a*X-.11*b*Y], oxide, .71)
                self.poly([q-a*.36*X, q+.71*a*X, q+.031*Y*min(1., h)], silver)

    def bar(self, a, b, w, colour, d=None):
        self.bars(a, b, w, colour, d, caps=True)

    def rod(self, a, b, r, colour, cap=True):
        self.tube([a, b], r, colour, self.n if r >= .07 else (16, 8, 5)[self.level], cap=cap)

    def turn(self, c, profile, mat, cap=True):
        self.lathe(profile, self.n, mat, c, cap=cap)

    def bolt(self, c, r=.028, mat=silver, out=Z):
        if self.fine:
            self.tube([c-.005*out, c+.55*r*out], r, mat, 6)

    def cable(self, a, b, sag, r, mat):
        self.tube([a+(b-a)*u-4*u*(1-u)*sag*Y for u in np.linspace(0, 1, (10, 5, 3)[self.level])],
                  r, mat, (8, 6, 4)[self.level], cap=False)

    def lamp(self, c, support, reach=5, power=.77):
        self.bar(support, c+.19*Y, .048, iron)
        self.turn(c, [(.064, -.13), (.105, -.06), (.105, .088)], glass)
        self.turn(c, [(.174, .079), (.171, .102), (.064, .163), (.053, .21)], green)
        if self.mid:
            self.turn(c, [(.1, -.134), (.11, -.1)], brass)
        if self.fine:
            for a in np.arange(6)*pi/3:
                d = .111*(X*cos(a)+Z*sin(a))
                self.bar(c+d-.1*Y, c+d+.08*Y, .012, iron)
            self.town.lights.append([*self.world(c-.12*Y), int(reach*M)+.5, 1., .60, .27, power])

    def board(self, x, y, a, b, w, i):
        mat = timber[i%4]
        c = pt(x, y-.061, (a+b)/2)
        self.block(c, w, .12, b-a, mat, .006)
        if self.mid:
            q = [pt(x+u*(w/2-.006), y, z) for u, z in [(-1, a+.01), (-1, b-.01), (1, b-.01), (1, a+.01)]]
            if self.town.pages:
                cut = .4+.29*sin(i*7.)
                uv = strip(173 if self.key == 'sail' else 172, [[0, cut], [1, cut], [1, cut+.13], [0, cut+.13]])
                self.poly(q, 'poster', .86+.12*sin(i*1.73), uv)
            elif self.fine:
                for j in range(3):
                    p = pt(x+.33*w*cos(i+2*j), y+.001, a+.06+(b-a)*.17*j)
                    self.poly([p, p+.43*(b-a)*Z, p+.007*X+.13*Z], timber[(i+1)%4], .66)

    def deck(self, a, b, width, mat, rails=()):
        n = ceil(width/.24) if self.mid else 1
        for i in range(n):
            self.board(((i+.5)/n-.5)*width, self.h, a, b, width/n-.005, i)
        for j in sides:
            x = j*(width/2-.072)
            self.block((x, self.h-.216, (a+b)/2), .142, .206, b-a, mat, .012)
            if j in rails:
                x = j*(width/2-(.06 if width > 1.8 else .04))
                for z in np.linspace(a, b, ceil((b-a)/2.1)+1):
                    self.block((x, self.h+.38, z), .085, 1.15, .085, mat)
                for y in (.48, .92):
                    self.bar((x, self.h+y, a), (x, self.h+y, b), .073, mat)
        for z in (a+.06, b-.06):
            self.block((0, self.h-.17, z), width+.04, .26, .12, mat, .013)

    def ladder(self, mat, wide=.65):
        for side in sides:
            x = side*wide/2
            self.block((x, self.h/2+.37, 0), .077, self.h+.82, .09, mat, .012)
            for d in np.arange(.14, self.h, 1.96):
                c = pt(x, self.h-d, 0)
                self.bar(c, c-.35*Z, .061, iron)
                self.bolt(c+.044*Z)
        for i, d in enumerate(np.arange(.15, self.h, .28)):
            y = self.h-d
            if self.fine:
                self.rod((-wide/2, y, 0), (wide/2, y, 0), .024, silver, False)
            else:
                self.block((0, y, 0), wide, .042, .045, silver)
        if self.key == 'football':
            self.block((-.33, self.h+.68, 0), .135, .145, .308, linen, .02)


def approach(m, mat):
    if m.key in yards:
        m.deck(-4.32, -.72 if m.key == 'hospital' else -.2, 2.82, mat)
    else:
        relay = m.key == 'relay'
        front = -.72 if relay else -.19
        m.deck(front-2.19, front, 1.96, mat, sides)
        if relay:
            for a, b in [(-14.88, -9.85), (-8.46, -2.91)]:
                m.deck(a, b, 1.74, mat, (-1,))
        else:
            m.deck(1.4-entries[m.key][1], front-2.19, .54, mat)
            m.block((.81, m.h+.9, front), .28, .082, .28, linen, .012)
            m.block((.864, m.h+.852, front), .07, .1, .095, mat)


def football(m):
    h = m.h
    approach(m, claret)
    m.ladder(claret)
    # The ticket office stops short of the two flights. From the second
    # landing the last flight goes up the side of the score box.
    m.block((.239, h/2-.14, -3.44), 3.708, h, 1.72, 'brick_red', solid=True)
    for y in (.15, h-.29):
        m.block((.239, y, -3.44), 3.78, .32, 1.78, 'sandstone', .016, True)
    for j in sides:
        x = j*1.27
        g = m.ground_at(x, -.35)
        m.block((x, (h+g)/2, -.35), .148, h-g+.05, .15, claret, .011)
        m.block((x, g+.16, -.35), .25, .37, .25, iron, .016, True)
        for y in np.arange(h-.14, 0, -1.96):
            m.bar((x, y, -.35), (0, y, -.35), .084, claret)
            m.block((x, y, -.35), .186, .14, .19, oxide)
        m.lamp(pt(j*1.27, 2.28, -.09), pt(x, 2.47, -.35), 5.2)
        # Return the ticket rail to the pier. The middle stays clear.
        m.block((1.781*j, .127, -.35), .924, .267, .269, 'sandstone', .019, True)
        m.solid((1.781*j, .956, -.35), .924, 1.581, .078)
        for i in range(5):
            x = j*(1.417+i*.185)
            m.block((x, .988, -.35), .055, 1.575, .055, blue)
            m.turn(pt(x, 1.78, -.35), [(.041, -.04), (.057, 0), (.012, .112)], claret)
        for y in (.318, 1.653):
            m.block((1.781*j, y, -.35), .947, .065, .066, claret)
    a = pt(1.08, 0, -2.51)
    m.block(a+1.13*Y, 1.13, 2.27, .155, black, solid=True)
    for i in range(8):
        m.block(a+pt(0, .18+.255*i, .099), 1.05, .055, .064, steel)
    for j in sides:
        m.block(a+pt(j*.61, 1.09, .07), .16, 2.24, .27, 'brick_stock')
        m.block(a+pt(j*.27, 1.09, .14), .054, 2.24, .064, iron)
    for t in np.linspace(-1.48, 1.48, 15):
        with m.at(*(a+pt(.621*sin(t), 2.09+.42*cos(t), .07)), roll=-t*43):
            m.block(zero, .126, .199, .215, 'brick_stock' if abs(t) < .1 else oxide)
    # Outer stringers and the claret handrails follow each rise.
    x0 = 1.56
    y0 = m.ground_at(-x0, -1.92)
    corners = [(pt(-x0, y0, -1.92), pt(x0, 2.73, -1.92), Z),
               (pt(x0, 2.73, -.92), pt(-x0, 5.47, -.92), Z),
               (pt(-2.13, 5.47, -1.3), pt(-2.13, h, -3.59), -X)]
    for k, (a, b, out) in enumerate(corners):
        step = (b-a)/15
        for i in range(15):
            q = a+(i+.5)*step
            p = q+.5*step[1]*Y
            w, d = (.94, abs(step[2])) if k == 2 else (abs(step[0]), .938)
            m.block(p-.093*Y, w, .186, d, claret, solid=True)
            if m.mid:
                m.block(p-.02*Y, w+.008, .04, d+.008, silver)
            if m.mid or not i%3:
                m.block(q+.445*out+.465*Y, .042, 1.01, .042, blue)
        for lift, w in ((-.14, .13), (.94, .084)):
            t = .445*out+lift*Y
            m.bar(a+t, b+t, w, claret)
        if m.fine:
            m.town.grip(m.world(a+t), m.world(b+t), holds.BEAM, .084)
    for x, y, z, w, d in [(2.04, 2.73, -1.42, .96, 1.94), (-2.13, 5.47, -.87, 1.14, .99),
                          (-2.005, h, -3.956, 1.19, .73)]:
        m.block((x, y-.105, z), w, .21, d, claret, .016, True)
        if y == h:
            m.block((x, y+.936, z-d*.46), w, .087, .087, claret)
            for j in sides:
                m.block((x+j*w*.46, y+.468, z-d*.46), .076, .943, .076, claret)
            continue
        for j in sides:
            m.bar((x+j*w*.42, y-.16, z-.44*d), (x*.82+j*w*.17, y-.79, -2.64), .118, iron)
        for t in np.linspace(-.46, .46, 7):
            m.bar((x+t*w, y, z+d*.46), (x+t*w, y+1, z+d*.46), .044, blue)
        m.block((x, y+1, z+d*.46), w, .086, .087, claret)
    # Dial, stepped brass bezel and cast minute batons.
    c = pt(1.204, h-1.377, -.129)
    m.solid(c-.08*Z, 1.14, 1.14, .247)
    m.lamp(pt(1.27, h-.53, .239), pt(1.27, h-.34, -.35), 5.55, .93)
    m.rod(c-.2*Z, c, .661, iron)
    m.rod(c, c+.041*Z, .582, chalk)
    for i in range(12):
        t = i*pi/6
        n = sin(t)*X+cos(t)*Y
        m.bar(c+.413*n+.055*Z, c+.535*n+.055*Z, .049 if i%3 else .073, black)
    for t, r in ((-.98, .29), (1.04, .403)):
        m.bar(c+.071*Z, c+.071*Z+r*(cos(t)*Y+sin(t)*X), .047, black)
    m.rod(c+.07*Z, c+.112*Z, .065, brass)
    # The empty scores stay above a standing head at the ladder mouth.
    for j in sides:
        m.block((1.67*j, h+1.99, -.33), .156, 4.42, .171, claret, .012, True)
        m.bar((1.67*j, h+.21, -.33), (1.27*j, h-.18, -.35), .18, claret)
        for i in range(6):
            m.block((j*(.55+.197*i), h+.53, -.29), .052, 1.09, .05, blue)
        m.block((j*1.08, h+1.08, -.29), 1.206, .091, .104, claret)
    m.block((0, h+3.142, -.33), 3.29, 1.816, .204, black, .029, True)
    for i in range(4):
        y = h+2.25+.594*i
        m.block((0, y, -.201), 3.26, .069, .105, steel)
        for x in np.linspace(-1.58, 1.58, 9):
            m.bolt(pt(x, y, -.149), .027, brass)
    # Floodlight bank on one side of the board.
    c = pt(1.213, h+4, -.36)
    for j in sides:
        m.bar(c+j*.19*X, c+j*.119*X+1.83*Y, .063, iron)
        for i in range(4):
            m.bar(c+j*.16*X+.45*i*Y, c-j*.16*X+.45*(i+1)*Y, .032, steel)
    for i in range(3):
        v = c+(1.82+i*.254)*Y
        m.block(v, 1.36, .064, .062, iron)
        for j in range(6):
            a = v+(j-2.5)*.248*X
            if m.mid:
                m.tube([a, a+.167*Z], [.065, .116], steel, m.n)
                m.rod(a+.167*Z, a+.184*Z, .097, glass)
            else:
                m.block(a, .208, .21, .146, silver)


def bucket(m, p, colour, r=.147):
    m.turn(p, [(.73*r, 0), (r, 1.61*r), (r*1.071, 1.68*r), (.93*r, 1.7*r), (.86*r, 1.31*r)], colour)
    m.turn(p, [(.88*r, 1.32*r), (.87*r, 1.34*r)], steel)
    if m.mid:
        m.tube([p+r*(1.49*Y+cos(t)*X+sin(t)*(.94*Y+.38*Z)) for t in np.linspace(0, pi, 12)], .009, iron)


def cloth(m, p):
    # A wet chamois doubled over a side rail. Give each hem its own fall.
    section = [(-.075, -.27), (-.049, -.019), (-.04, .037), (0, .059),
               (.04, .049), (.063, .001), (.103, -.354), (.108, -.396)]
    mesh = [[p+pt(x+.017*cos(17*u), y+.015*sin(22*u), u) for x, y in section]
            for u in np.linspace(-.16, .16, 14 if m.fine else 7)]
    m.sheet(mesh, linen, two=True)
    m.line(np.array(mesh)[:, -1], .015, chalk)


def seat(m):
    wash = m.key == 'hospital'
    mat = green if wash else claret
    if wash:
        m.block((0, -.037, 0), 1.54, .073, 1.22, iron, .013)
    else:
        m.block((0, -.07, 0), 1.54, .14, 1.22, iron, .025)
    m.block((0, .118, 0), 1.11, .241, .58, mat, .032)
    m.block((0, .252, 0), 1.13, .054, .56, timber[1] if wash else oxide, .02)
    for j in sides:
        x = .77*j
        for z in (-.577, .577):
            v = pt(x, 0, z)
            m.rod(v-.12*Y, v+.78*Y, .034, mat)
            m.bolt(v+.035*Z, .034, brass)
        for y in (.37, .77):
            m.rod((x, y, -.61), (x, y, .61), .036, mat)
        m.block((x, -.047, 0), .286, .118, .13, silver, .015)
        m.block((x, .406, 0), .082, .79, .087, mat)
        m.block((x, .757, 0), .274, .085, .097, brass)
        if wash:
            bucket(m, pt(j*.546, 0, .419), silver if j == 1 else steel, .127)
            for i in range(5):
                m.rod((j*.915, .69+i*.05, 0), (j*.915, .74+i*.05, 0), .068, hemp)
            m.block((j*.619, .634, .618), .23, .201, .039, chalk, .007)
            m.bolt(pt(.619*j, .634, .64), .032, brass)
    if wash:
        # Exposed sole boards, corner shoes and two rubbing strips under
        # the cradle are seen first from the far pavement.
        for i in range(7):
            m.block(((i-3)*.202, -.092, 0), .195, .041, 1.165, timber[(i%3)+1], .004)
        for j in sides:
            m.block((0, -.12, j*.424), 1.503, .039, .081, brass)
            m.block((0, -.056, j*.606), 1.494, .074, .033, green, .009)
            for t in sides:
                m.bolt(pt(t*.612, -.068, j*.631), .031, brass, j*Z)
        # Short front returns leave the centre open for boarding.
        for j in sides:
            m.block((j*.592, .374, .587), .066, .758, .065, green)
            for y in (.046, .37, .77):
                m.block((j*.645, y, .587), .312, .057, .069, green, .007)
            m.block((j*.695, -.004, .611), .137, .161, .036, oxide, .005)
            m.bolt(pt(j*.695, .011, .631))
            m.tube([pt(j*.769, .77, .535), pt(j*.887, 1.154, .027),
                    pt(j*.769, .77, -.529)], .027, hemp, m.n)
        cloth(m, pt(-.77, .77, .26))
        m.bar((.54, .18, .44), (.73, .92, .3), .028, timber[2])
        m.block((.73, .92, .3), .059, .05, .33, iron)
    else:
        m.block((0, .284, 0), 1.03, .039, .535, green, .014)
        for i in range(7):
            m.block(((i-3)*.147, .31, 0), .127, .026, .511, green, .011)


def sheave(m, v, r, colour):
    m.rod(v-.094*X, v+.094*X, r*.84, iron)
    for j in sides:
        t = j*.095*X
        m.rod(v+t, v+t*1.32, r, colour)
        m.rod(v+t, v+t*1.78, r*.36, brass)


def hospital(m):
    h = m.h
    approach(m, green)
    # A thin soffit under the landing with green rolled edges.
    m.block((0, h-.167, -2.52), 2.784, .062, 3.56, green)
    for i in range(7):
        m.block(((i-3)*.404, h-.215, -2.52), .035, .046, 3.546, silver)
    m.lamp(pt(0, h-.51, -.85), pt(0, h-.22, -.85), 6.47, .94)
    # Four weighted steady lines replace the uprights. The chair runs
    # between the two thicker falls on the projecting roof davits.
    for j in sides:
        x = .955*j
        for z in (-4.69, -.87):
            p = pt(1.27*j, m.ground_at(1.27*j, z), z)
            m.rod(p, pt(p[0], h-.12, z), .061, steel)
            m.block(p+.168*Y, .243, .386, .242, green, .016, True)
            m.block((p[0], h-.36, z), .242, .389, .242, iron)
        g = m.ground_at(x, 0)
        v = pt(x, h+1.336, 0)
        m.rod((x, g+.112, 0), v, .065, paint(252, 199, 118, 'cloth'))
        if m.mid:
            # Twisted strands cross the lit edge of the guide.
            a = np.linspace(0, 161*pi, 541 if m.fine else 241)
            helix = [pt(x+.061*cos(t), y, .061*sin(t)) for t, y in zip(a, np.linspace(.16, h+1.25, len(a)))]
            m.line(helix, .021, hemp)
        m.rod((x+.088*j, g+.16, -.16), v+.088*j*X-.16*Z, .023, iron)
        m.block((x, g+.123, 0), .277, .27, .424, green, .017, True)
        heel = pt(j*1.354, h+.097, -4.477)
        m.bar(heel, v, .191, green)
        m.bar(heel-.27*Y, v-.24*Y, .135, iron)
        m.block(heel, .378, .412, .49, green, .027, True)
        for i in range(5):
            q = heel+(v-heel)*(.05+.2*i)
            m.bar(q-.29*Y, q, .128, brass if not i else green)
        m.bar(heel-.19*Y, pt(j*1.27, h-.22, -4.69), .184, iron)
        sheave(m, v, .22, oxide)
        m.bar(v+.18*Y, heel+.21*Y, .06, hemp)
        for t in range(4):
            m.rod(v-(.26+t*.071)*Y, v-(.199+t*.071)*Y, .088, hemp)
        m.lamp(pt(x, 2.13, .242), pt(x, 2.32, 0), 4.64, .56)
        # Clean water, dirty water, two short handles and a pair of rags.
        p = pt(1.27*j, m.ground_at(1.27*j, -.48), -.48)
        bucket(m, p, silver if j > 0 else green, .181)
        m.bar(p+.1*Y, p+.71*Y-.16*Z+j*.067*X, .031, timber[1])
        m.block(p+.71*Y-.16*Z+j*.067*X, .34, .047, .071, black)
        m.solid(p+.15*Y, .32, .3, .32)
        if j > 0:
            cloth(m, p+.28*Y+.16*X)


def wheel(m, p, r, side=X):
    m.rod(p-.063*side, p+.063*side, r, 'rubber')
    if m.mid:
        m.rod(p-.068*side, p+.068*side, r*.72, steel)
        m.rod(p-.095*side, p+.095*side, r*.34, brass)


def luggage(m):
    p = pt(-2.53, m.ground_at(-2.53, -.47), -.47)
    m.block(p+.266*Y, 1.52, .097, .926, steel, .017)
    m.solid(p+.681*Y, 1.48, 1.37, .916, 10)
    for j in sides:
        for side in sides:
            q = p+pt(.603*j, .117, side*.358)
            wheel(m, q, .123, Z)
            m.block(q+.119*Y, .092, .171, .115, iron)
    m.tube([p+pt(-.689, y, z) for y, z in [(.29, -.37), (1.07, -.37), (1.17, -.28),
                                            (1.17, .28), (1.07, .37), (.29, .37)]], .036, iron, m.n)
    for i in range(3):
        w = 1.24-.169*i
        d = .807-.104*i
        c = p+pt(.035+.059*sin(4*i), .487+i*.349, 0)
        mat = [oxide, timber[0], paint(151, 86, 47)][i]
        m.block(c, w, .346, d, mat, .036)
        if m.mid:
            m.block(c+.07*Y, w+.012, .025, d+.012, black)
            for j in sides:
                a = c+.354*w*j*X
                m.block(a, .061, .353, d+.021, timber[1])
                m.block(a+.06*Y+(d/2+.018)*Z, .084, .093, .034, brass, .006)
                m.bolt(a+.06*Y+(d/2+.036)*Z, .015, iron)
            q = c+d*.5*Z
            m.tube([q-.15*X, q-.132*X+.06*Z, q+.132*X+.06*Z, q+.15*X], .022, black, 10)


def ocean(m):
    h = m.h
    approach(m, marine)
    m.ladder(chalk)
    m.block((-.33, h+.68, 0), .135, .145, .308, linen, .02)
    # The passengers climb across the quay. The crew have their own way
    # up the end of the carriage. Both land on the old take-off deck.
    for j in sides:
        for z in (-4.17, -.35):
            x = j*1.27
            m.block((x, (h+.29)/2, z), .175, h-.29, .183, chalk, .014, True)
            m.block((x, .385, z), .29, .277, .34, marine, .017, True)
            wheel(m, pt(x, .178, z), .182, Z)
        m.block((1.27*j, .48, -2.26), .19, .224, 4.01, marine, solid=True)
        if j < 0:
            m.lamp(pt(j*1.27, 2.4, -.06), pt(j*1.27, 2.59, -.35), 6.52, .97)
        # The carriage carries the end of the passenger roof, with a
        # rolled coaming and a folded navy apron around the two ends.
        if j < 0:
            m.block((0, h-.512, -2.26), 2.56, .196, .223, marine)
        m.bar((1.27*j, 6.81, -.35), (1.27*j, h-.28, -4.17), .159, chalk)
        m.bar((1.27*j, h-1.94, -.35), (.411*j, h-.34, -.35), .153, marine)
        m.block((j*.9, h-.48, -.243), .89, .625, .165, marine, .024, True)
        for i in range(7):
            m.block((j*(.509+.126*i), h-.466, -.15), .038, .53, .021, steel)
        for y in (h-.181, h-.78):
            m.block((j*.9, y, -.145), .89, .049, .061, chalk)
    for z in (-4.17, -.35):
        m.block((0, .18, z), 2.63, .074, .073, iron, solid=True)
    for d in np.arange(.14, h-.35, 1.96):
        m.block((0, h-d, -.35), 2.61, .094, .116, marine)
    # Repeated bows pull a shallow ridge in each bay of the canvas.
    start = pt(13.05, 0, -2.12)
    end = pt(1.41, h, -2.12)
    delta = (end-start)/56
    for i in range(56):
        c = start+(i+.5)*delta+.5*delta[1]*Y
        m.block(c-.105*Y, -delta[0], .21, 3, marine, solid=True)
        if m.mid:
            m.block(c-.022*Y, .219, .044, 3.02, chalk)
            if m.fine:
                for k in range(4):
                    m.block(c+pt(.105, -.045, .5*cos(i*k+1)+.17*k), .013, .035, .22, oxide)
    for j in sides:
        z = 1.49*j*Z
        for y, w, colour in [(-.33, .23, marine), (-.15, .16, chalk), (.42, .054, chalk),
                             (.94, .083, marine), (2.26, .091, chalk)]:
            v = z+y*Y
            m.bar(start+v, end+v, w, colour)
        if m.fine:
            m.town.grip(m.world(start+v-1.32*Y), m.world(end+v-1.32*Y), holds.BEAM, .083)
        for i in (8, 29, 49):
            p = start+i*delta+z
            q = p-p[1]*Y
            m.block(q+(.5*p[1]+.021)*Y, .17, p[1]-.572, .184, chalk, .014, True)
            m.block(q+.371*Y, .415, .187, .219, marine, .012, True)
            wheel(m, q+.177*Y, .179, Z)
            if i > 8:
                m.bar(p-1.4*Y, p+.751*X+.42*Y, .122, steel)
    for i in range(9):
        c = start+i*7*delta
        bow = [c+pt(0, 2.29+.363*cos(a), 1.49*sin(a)) for a in np.linspace(-pi/2, pi/2, 11)]
        for j in sides:
            p = c+j*1.49*Z
            m.bar(p-.31*Y, p+2.29*Y, .079, chalk)
            m.block(p+.94*Y, .121, .109, .128, brass)
            m.bolt(p+.94*Y+.066*Z)
        m.line(bow, .057, steel)
        if i == 8:
            break
        fabric = [[v+7*u*delta+Y*(.05-.26*u*(1-u)) for v in bow] for u in np.linspace(0, 1, 6 if m.mid else 2)]
        m.sheet(fabric, linen if i%2 else paint(219, 211, 188, 'fabric'), two=True)
        if i in (1, 5):
            m.lamp(c+2.04*Y, c+2.65*Y, 5.73, .93)
        for j in sides:
            m.bar(c+2.22*Y+j*1.52*Z, c+delta*7+2.22*Y+j*1.52*Z, .039, marine, .155)
            # Double scallops along the eaves with a navy bound hem.
            edge = [c+delta*7*t+j*1.55*Z+(2.205-.159*abs(sin(2*pi*t)))*Y
                    for t in np.linspace(0, 1, 13 if m.mid else 5)]
            m.sheet([edge, [c+delta*7*t+j*1.505*Z+2.321*Y for t in np.linspace(0, 1, len(edge))]],
                    linen, two=True)
            m.line(edge, .034, marine, .067)
        if m.fine:
            for k in range(7):
                q = c+delta*(k+.5)
                for j in sides:
                    m.solid(q+pt(0, 2.44, 1.187*j), -delta[0], .105, .651)
                m.solid(q+2.581*Y, -delta[0], .127, 1.726)
    luggage(m)


def sail(m):
    h = m.h
    approach(m, timber[0])
    for j in sides:
        p = pt(.77*j, m.ground_at(.77*j, -.33), -.33)
        m.block(p+h*.5*Y, .213, h+.042, .221, timber[1 if j > 0 else 0], .018, True)
        m.block(p+.211*Y, .308, .436, .32, iron, .017, True)
        m.bar(p+(h-1.54)*Y, p+(h-.23)*Y-1.89*Z, .173, timber[2])
        m.lamp(p+2.44*Y+.523*Z, p+2.63*Y, 5.19, .81)
        m.bar(p+(h-3.68)*Y, p+(h-1.4)*Y-1.72*Z, .127, timber[0])
        m.bar(p+(h-.20)*Y-1.73*Z, p+(h-1.52)*Y-1.73*Z, .169, timber[2])
        m.bar(p+(h-1.52)*Y-1.73*Z, p+(h-1.52)*Y, .154, timber[1])
        for i in range(4):
            m.bolt(p+pt(.058*(-1)**i, .064+.077*i, .159), .029, brass)
    # Nets hung to dry over the outside of the wharf rail. Taper the
    # folds and leave the bottom of the arch open to pedestrians.
    m.lamp(pt(-.909, h-.651, -.486), pt(-.909, h-.182, -.486), 5.36)
    for i in range(3):
        a = pt(-.936, h+.51-1.153*i, -.29)
        b = pt(-.941, h+.74-1.087*i, -2.248)
        if i:
            m.bar(a, a+.17*X, .053, iron)
            m.bar(b, b+pt(.17, 1.14*i, .07), .046, hemp)
        for k in range(4 if m.mid else 2):
            v = -.058*k*X
            m.cable(a+v, b+v, 1.91+.19*k, .025, hemp if k%2 else timber[1])
        c = (a+b)*.5-2.132*Y-.111*X
        m.turn(c, [(.052, -.19), (.121, -.117), (.132, .122), (.055, .179)], brass)
    for j in sides:
        p = pt(.77*j, m.ground_at(.77*j, -.33), -.33)
        for y in (.38, h-1.41, h-.23):
            m.block(p+y*Y, .238, .149, .254, oxide)
            m.bolt(p+y*Y+.13*Z, .046)
    # A wide net is seized to the old knotted fall, which remains the
    # centre rope. The two outside falls can be climbed independently.
    for i in range(-2, 3):
        x = i*.34
        m.rod((x, 0, 0), (x, h+.096, 0), .046 if not i else .033, rope)
        m.bar((x, h+.096, 0), (x, h+.096, -.325), .062, hemp)
        if abs(i) == 2:
            m.block((x, .09, 0), .224, .197, .241, brass, .012, True)
            if m.fine:
                m.town.grip(m.world((x, 0, 0)), m.world((x, h, 0)), holds.ROPE, normal=m.basis[2])
                q = list(m.town.grips[-1])
                q[4] |= holds.TOP
                m.town.grips[-1] = tuple(q)
        if m.mid:
            for j in range(4):
                m.rod((x, h-.31+.068*j, 0), (x, h-.25+.068*j, 0), .061, hemp)
    for row, y in enumerate(np.arange(h-.34, .05, -.519)):
        m.cable(pt(-.68, y, 0), pt(.68, y, 0), .046, .039, rope)
        m.rod((-.271, y-.046, 0), (.271, y-.046, 0), .044, hemp, False)
        if m.mid:
            for i in range(-2, 3):
                c = pt(i*.34, y-.046*(1-(i/2)**2), 0)
                m.bar(c-.049*X-.041*Y, c+.049*X+.041*Y, .084, hemp)
                if m.fine:
                    m.bar(c-.055*X+.026*Y, c+.047*X-.052*Y, .064, chalk, .106)
        if row%2 == 1:
            c = pt(.68*(-1 if row%4 == 1 else 1), y-.24, 0)
            m.turn(c, [(.064, -.139), (.107, -.093), (.11, .084), (.069, .134)], brass if row%3 else oxide)
            if m.mid:
                m.turn(c, [(.11, .022), (.111, .055)], hemp, False)
    # The face sits just behind the centre of the fall. A solid sticking
    # out in front of it intercepts the hand ray and starts a wall climb.
    m.solid((0, h/2, -.048), 1.41, h, .058, 10)
    # Gaff foot and heel pin on the outer rail. The topping lift parts
    # at the beak, leaving a double block above the alley.
    heel = pt(-.892, h+.079, -1.75)
    peak = heel+pt(-1.346, 2.97, 2.93)
    mast = pt(.86, h+1.81, -.48)
    m.rod(heel-.23*Y, peak, .141, timber[2])
    m.rod(mast-1.993*Y, mast, .136, timber[0])
    for f in (.026, .158, .61, .906, .964):
        c = heel+f*(peak-heel)
        m.rod(c, c+.034*(peak-heel), .166, silver if f == .61 else iron)
    for i in range(5):
        m.rod(mast-i*.058*Y, mast-(i+.88)*.058*Y, .168, hemp)
    for i in (0, 1):
        m.cable(mast-.23*i*Y, peak-.111*Y, .233-.146*i, .024, hemp)
    m.rod(peak, peak-.49*Y, .037, iron)
    sheave(m, peak-.718*Y, .245, timber[1])
    for j in sides:
        m.rod(peak-.71*Y+.203*j*Z, peak-1.53*Y+.063*j*Z, .022, hemp)
    sheave(m, peak-1.54*Y, .114, brass)
    m.cable(peak-.66*Y, heel+.51*Y, .419, .019, hemp)


def coal_cart(m):
    p = pt(0, m.ground_at(0, 3.64), 3.64)
    m.block(p+.496*Y, 1.49, .475, 1.029, oxide, .028)
    m.block(p+.291*Y, 1.54, .106, 1.09, iron, .014)
    m.block(p+.765*Y, 1.548, .091, 1.079, brass, .01)
    m.block(p+.811*Y, 1.451, .04, .984, black)
    for j in sides:
        m.block(p+pt(.665*j, .012, 0), .085, .039, 2.98, steel, .008)
        for t in (-1.366, 1.366):
            m.block(p+pt(.665*j, .055, t), .144, .094, .167, oxide, .01)
    for z in np.linspace(-1.38, 1.38, 8):
        m.block(p+pt(0, .001, z), 1.61, .033, .115, timber[0])
    for j in sides:
        for t in sides:
            a = p+pt(j*.666, .151, t*.357)
            wheel(m, a, .156)
            v = p+pt(j*.502, .488, t*.517)
            m.block(v, .084, .454, .051, iron)
            for y in (-.146, .145):
                m.bolt(v+y*Y+t*.03*Z, .028, silver, t*Z)
    m.block(p+pt(0, .366, .557), .194, .181, .184, iron, .022)
    a = p+pt(0, .291, .66)
    m.tube([a+.099*(X*cos(t)+Y*sin(t)) for t in np.linspace(0, 2*pi, m.n+1)], .023, oxide, 8, closed=True)
    for i in range(54 if m.fine else 20):
        x, z = (i%9-4)*.156, (i//9-2.5)*.15
        if not m.fine:
            x, z = (i%5-2)*.271, (i//5-1.5)*.233
        r = .134 if m.fine else .209
        a = p+pt(x+.023*sin(i), .813, z+.028*cos(i))
        if abs(x) < .42 and abs(z) < .3:
            m.lathe([(.164, .023), (.129, .131), (.044, .163+.047*sin(i))], 6, iron if i%4 else black,
                    a, a0=i)
        m.lathe([(r, -.019), (r*.81, .046), (r*.24, .091+.039*sin(2*i)-.07*abs(x))],
                5+i%3, black if i%4 else iron, a, a0=i, cap=False)
    m.solid(p+.927*Y, 1.37, .148, .927)


def steam(m):
    h = m.h
    approach(m, iron)
    m.ladder(ochre)
    coal_cart(m)
    # Riveted spine with the two existing stanchions as edge angles.
    # The open landing on the back of the ladder is also a step.
    yellow = paint(255, 185, 58, 'gloss')
    m.block((0, h/2-.123, -.709), 1.48, h-.18, .701, steel, .025, True)
    m.block((0, .311, -.648), 1.827, .664, 1.011, iron, .04, True)
    m.block((0, h-.267, -1.189), 2.031, .281, 2.28, iron, .021, True)
    for j in sides:
        x = .77*j
        m.block((x, h/2, -.33), .169, h+.068, .166, iron, .013)
        m.block((.584*j, h/2-.168, -.328), .214, h-.26, .113, brass, .016)
        m.lamp(pt(.864*j, 3.24, .197), pt(x, 3.43, -.33), 6.14, .97)
        for i in range(25):
            v = pt(.59*j, .781+.366*i, -.27)
            m.bolt(v, .047, iron)
            m.bolt(v+.175*j*X+.029*Z, .036, silver)
        for i in range(4):
            c = pt(j*.824, .232, -.325-.164*i)
            m.block(c+.174*Y, .212, .367, .076, oxide, .006)
            m.bolt(c+.342*Y+j*.105*X, .033, brass, j*X)
        for d in np.arange(.14, h, 1.96):
            m.block((.385*j, h-d, -.35), .77, .079, .084, steel)
        for y in (4.21, 8.05):
            m.block((1.204*j, y-.11, -.687), .983, .222, 1.12, iron, .015, True)
            m.block((1.204*j, y-.034, -.119), .98, .083, .064, brass)
            m.bar((.784*j, y-1.246, -.69), (1.584*j, y-.165, -.69), .159, steel)
            for z in (-.164, -1.177):
                v = pt(1.604*j, y, z)
                m.rod(v, v+.961*Y, .043, iron)
                m.turn(v+.964*Y, [(.057, -.06), (.074, .01), (.032, .073)], brass)
                for t in (.426, .934):
                    m.cable(v+t*Y, v+t*Y-.82*j*X, .104, .029, iron)
                    if z > -.4:
                        m.cable(v+t*Y, v+t*Y-1.01*Z, .119, .027, iron)
            m.block((j*.785, y+.426, -.704), .109, 1.152, 1.108, steel, solid=True)
    # Open the front of the guard around the lamp and at both landings.
    m.lamp(pt(.806, 7.49, .17), pt(.773, 7.68, -.33), 6.14, .93)
    for y in (2.249, 4.17, 6.16, 8.02, h-.07):
        arc = [pt(.634*cos(t), y, -.054+.741*sin(t)) for t in np.linspace(0, pi, m.n+1)]
        m.line(arc, .063, yellow, .077)
        for j in sides:
            m.bar((.634*j, y, -.054), (.77*j, y, -.33), .076, iron)
    for t in (0, .33, pi-.33, pi):
        c = pt(.634*cos(t), 2.249, -.054+.741*sin(t))
        m.bar(c, c+(h-2.319)*Y, .048, iron)


def semaphore(m, p, j):
    # A spectacle, pivot, blade and white band down each side of the chair.
    colour = signal if j > 0 else ochre
    m.block(p, .305, .522, .214, iron, .043)
    for t in sides:
        q = p+t*.129*Y
        m.rod(q+.108*Z, q+.155*Z, .117, brass)
        lens = paint(231, 49, 23, 'lamp') if t == j else paint(46, 188, 133, 'lamp')
        m.rod(q+.155*Z, q+.18*Z, .09, lens if t > 0 else ('gloss', lens[1]))
        m.rod(q+.181*Z, q+.185*Z, .068, (lens[0], lens[1]) if t > 0 else black)
        if m.fine:
            for angle in np.arange(6)*pi/3:
                m.bolt(q+.156*Z+.102*(cos(angle)*X+sin(angle)*Y), .011, iron)
        m.block(q+.118*Y+.16*Z, .227, .021, .141, black)
    v = pt(j*.635, .772, 0) if j > 0 else pt(-.214, .976, 0)
    m.bar(p-.159*Z, p, .113, iron)
    for a, b, mat in [(0, .79, colour), (.79, 1.061, chalk), (1.061, 1.48, colour)]:
        # A fixed up vector keeps the painting on the same broad face
        # even when the blade is very nearly vertical.
        m.bars(p+a*v, p+b*v, .224, mat, .056, up=Z, caps=True)
    if m.fine:
        edge = pt(v[1], -v[0], 0)
        for i in range(13):
            a = p+.03*Z+v*(.171+.099*i)+edge*(.096*(-1)**i)
            m.poly([a, a+.009*edge, a+(.026+.013*sin(i*4))*v], silver if i%3 else oxide)
    for i in (.275, .712, 1.304):
        m.bolt(p+v*i+.033*Z, .021, silver)


def relay(m):
    h = m.h
    approach(m, green)
    for j in sides:
        x = j*.955
        g = m.ground_at(x, 0)
        m.block((x, (h+2.58+g)/2, 0), .161, h+2.64-g, .154, green, .012)
        m.rod((x, .33, -.124), (x, h+2.58, -.124), .027, silver)
        m.rod((x+.097*j, .31, 0), (x+.097*j, h+2.58, 0), .029, oxide)
        m.block((x, .19+g, 0), .257, .421, .256, black, .013, True)
        for i in range(10):
            m.block((x, 1.37+3.313*i, 0), .193, .166, .199, chalk)
        c = pt(x, h+2.58, 0)
        m.bar(c-.107*Y, c-.917*Y, .189, steel)
        m.bar(c-.726*Y, c-j*.72*X, .09, iron)
        m.bar(c-2.77*Y, c-2.77*Y-.921*Z, .154, steel)
        sheave(m, c, .267, claret)
        semaphore(m, pt(x, 1.301+.214*j, .182), j)
        semaphore(m, pt(x, h+2.6, .176), j)
        m.lamp(pt(x, 2.8+.24*j, .319), pt(x, 2.99+.24*j, 0), 4.63, .669)
        # The signalman's box and the fitter's smaller red tool roll.
        a = pt(x, m.ground_at(x, .47), .457)
        m.block(a+.197*Y, .361, .424, .644, green if j > 0 else claret, .025, True)
        m.block(a+.344*Y, .38, .034, .666, black)
        m.block(a+.343*Y+.34*Z, .092, .135, .025, brass, .007)
        m.tube([a+pt(0, y, z) for y, z in [(.39, -.149), (.49, -.12), (.49, .12), (.39, .149)]],
               .019, iron, 12)
        p = pt(x, .72, .164)
        m.rod(p-.125*Z, p+.125*Z, .134, iron)
        m.rod(p+.126*Z, p+.149*Z, .126, claret)
        m.rod(p+.15*Z, p+.18*Z, .041, brass)
        m.cable(pt(.56*j, h-.25, -14.7), pt(.56*j, h-.25, -2.29), .975, .053, steel)
    m.block((0, h+2.58, 0), 2.17, .191, .195, green, .014, True)
    # A pole carrying the bell clamp on the approach side of the mast.
    p = pt(.947, 2.324, .488)
    m.turn(p, [(.208, -.13), (.208, -.116), (.197, -.092)], paint(134, 79, 28))
    m.turn(p, [(.135, .028), (.141, .054), (.129, .063)], brass)
    m.bar(p+.19*Y, p+.468*Y-.456*Z, .039, iron)
    m.tube([p+.101*Y+.165*X, p+.182*Y+.155*X, p+.224*Y], .014, iron, 12)
    m.bar(p+.209*Y, p+.209*Y-.486*Z, .052, black)
    m.turn(p, [(.201, -.12), (.198, -.086), (.143, -.039), (.117, .114),
               (.074, .161), (.033, .172), (.034, .221)], brass, False)
    m.rod(p-.04*Y, p-.145*Y, .016, iron)
    m.turn(p, [(.021, -.195), (.046, -.166), (.023, -.121)], oxide)
    for z in (-9.98, -8.32):
        c = pt(-.83, h, z)
        m.bar(c-.29*Y, c+1.84*Y, .061, steel)
        for y in np.arange(1.15, 1.81, .19):
            m.block(c+y*Y, .045, .039, .827, chalk)


def pack(town, meshes, streams, key, make, moving=False):
    name = 'ups_'+key+('_seat' if moving else '')
    idx = town.head[3]+town.names.index(name)
    row = meshes[idx]
    instance, = town.things[town.things['mesh'] == idx]
    assert instance['yaw'] == 0 and instance['scale'] == 4096
    old = int(row['count'][0])//3
    row['flags'] = int(row['flags']) | 0x20000
    verts, indices, nv, ni = streams
    row['base'] = nv
    size = None
    for level in range(3):
        m = Site(town, key, instance['p'], level, moving)
        make(m)
        p, n, mat, ao, uv, tri = m.arrays()
        pts = (p/M-m.o)
        if level < 2:
            ao = lighten(pts, n, tri, ao, ground=not moving, reach=1.63, rays=18 if m.fine else 8, floor=.38)
        if level == 0:
            size = max(.0625, np.max(abs(p))/31100)
            row['scale'] = size
            row['c'] = (p.min(0)+p.max(0))*.5
            row['r'] = np.linalg.norm(np.ptp(p, axis=0))*.5+2
            row['near'] = (30*M+row['r']*.6, 72*M, 0)
        v, t, _ = Ready((p, n, mat, ao, uv, tri)).finish(size)
        used, back = np.unique(t, return_inverse=True)
        row['first'][level], row['count'][level] = ni, len(t)
        verts.append(v[used].tobytes())
        indices.append((back.ravel()+nv-int(row['base'])).astype('<u4').tobytes())
        nv += len(used)
        ni += len(t)
    streams[2:] = nv, ni
    print(name, old, 'to', *list(map(int, row['count']//3)), flush=True)
    return np.array(row['count']//3, int)


def fit(old, new):
    if old.resolve() == new.resolve():
        raise ValueError('use separate folders')
    import numba
    numba.set_num_threads(min(4, numba.get_num_threads()))
    town = Street(old)
    town.pages = False
    for directory in (new, old):
        try:
            with (directory/'street.tex').open('rb') as f:
                town.pages = int.from_bytes(f.read(12)[8:12], 'little') >= 177
            if town.pages:
                break
        except (FileNotFoundError, PermissionError):
            pass
    print('CLOSE pages', town.pages)
    town.lights = []
    sec = town.sec
    meshes = np.frombuffer(sec[b'MESH'], MESH).copy()
    streams = [[sec[b'VERT']], [sec[b'INDX']], len(sec[b'VERT'])//VERTEX.itemsize, len(sec[b'INDX'])//4]
    total = np.zeros(3, int)
    for key, make in [('football', football), ('hospital', hospital), ('ocean', ocean),
                      ('sail', sail), ('steam', steam), ('relay', relay)]:
        counts = pack(town, meshes, streams, key, make)
        if key in ('hospital', 'relay'):
            counts += pack(town, meshes, streams, key, seat, True)
        total += counts
        print(key, 'total', counts)
    sec[b'MESH'] = meshes.tobytes()
    sec[b'VERT'], sec[b'INDX'] = b''.join(streams[0]), b''.join(streams[1])
    sec[b'WALL'] += np.array(town.collision, bodies.WALL).tobytes()
    # Leave the numbered holds alone. The wall grips have a separate index.
    if b'WGRP' not in sec:
        town.order.extend([(b'WGRP', 48), (b'WGCL', 4)])
    grips = np.concatenate((np.frombuffer(sec.get(b'WGRP', b''), holds.HOLD),
                            np.array(town.grips, holds.HOLD)))
    x, z = ((grips['a']+grips['b'])[:, ::2]/8192).astype(int).T
    cell = 128*z+x
    order = np.argsort(cell, kind='stable')
    sec[b'WGRP'] = grips[order].tobytes()
    sec[b'WGCL'] = np.searchsorted(cell[order], np.arange(16385)).astype('<u4').tobytes()
    before = occupancy(np.frombuffer(sec[b'LAMP'], '<f4').reshape(-1, 8))
    sec[b'LAMP'] += np.array(town.lights, '<f4').tobytes()
    after = occupancy(np.frombuffer(sec[b'LAMP'], '<f4').reshape(-1, 8))
    print('busiest changed square', after[after > before].max())
    print('dressc', total, 'walls', len(town.collision), 'grips', len(town.grips), 'lamps', len(town.lights))
    new.mkdir(parents=True, exist_ok=True)
    addcar.save(str(new/'city.trc'), town.head, town.order, sec)


if __name__ == '__main__':
    fit(*map(Path, sys.argv[1:]))
