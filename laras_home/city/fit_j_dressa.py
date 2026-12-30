"""run.py fit_j_dressa OLD NEW. Seven street fronts for UPS, after dark."""
from math import sin, cos, pi, ceil
from pathlib import Path
import sys

import numpy as np
import addcar
import bodies
import holds
from kit import Kit, Ready, M, rgb, lighten, strokes
from pack import MESH, VERTEX
from fit_j_ups import Street, axis, ends, entries, yards, marks, X, Y, Z
from fit_j_line2 import iron, green, brick, cream, zinc, boards

sides = (-1, 1)
tau = 2*pi
milk = 'gloss', rgb(255, 241, 204)
snow = 'fabric', rgb(255, 250, 222)
berry = 'fabric', rgb(208, 49, 41)
honey = 'gloss', rgb(249, 182, 66)
gold = 'metal', rgb(221, 161, 84)
jade = 'metal', rgb(81, 162, 136)
pine = 'gloss', rgb(24, 79, 67)
wine = 'gloss', rgb(137, 56, 81)
sea = 'gloss', rgb(119, 184, 208)
sky = 'fabric', rgb(72, 149, 188)
tar = 'metal', rgb(40, 46, 50)
oak = 'wood', rgb(98, 69, 49)
ash = 'wood', rgb(198, 163, 115)
clay = 'wood', rgb(182, 86, 52)
hemp = 'fabric', rgb(240, 203, 146)
glass = 'gloss', rgb(42, 64, 73)
leaf = 'fabric', rgb(57, 111, 42)
lime = 'fabric', rgb(126, 158, 59)
pink = 'fabric', rgb(255, 121, 150)
skyline = 'flowers market prom tide square central park'.split()


def point(x, y, z):
    return np.array([x, y, z], float)


def ray(t):
    return X*sin(t)+Z*cos(t)


class Front(Kit):
    # The climb is x=z=0. Positive z goes out to the street.
    def __init__(self, town, key, stage):
        super().__init__(fine=stage == 0)
        self.detail = stage < 2
        self.town = town
        self.near = stage == 0
        self.key = key
        if key in entries:
            yaw, d = entries[key][:2]
            up = 1.63 if key == 'flowers' else 5.8
            anchor = ends(key)[0]
        else:
            u, v, y, yaw = yards[key][:4]
            anchor = marks([(u, v, y)])[0]
            d, up = 6., 0.
        f = axis(yaw)
        self.axes = np.array([np.cross(Y, f), Y, f])
        self.origin = anchor+M*d*f
        self.origin[1] = town.ground(*self.origin[::2])
        self.h = (anchor[1]-self.origin[1])/M+up
        self.R = self.axes*[1, 1, -1]
        self.o = (d*Z-self.h*Y+up*Y)@self.R
        self.n = (16, 8, 6)[stage]
        self.lights = []

    def world(self, p):
        return self.origin+M*(p@self.axes)

    def land(self, x, z):
        a, _, b = self.world(point(x, 0, z))
        return (self.town.ground(a, b)-self.origin[1])/M

    def block(self, x, z, w, d, lo, hi, matter=10):
        if w >= d:
            self.strip(point(x-w/2, hi, z), point(x+w/2, hi, z), d, hi-lo, matter)
        else:
            self.strip(point(x, hi, z-d/2), point(x, hi, z+d/2), w, hi-lo, matter)

    def strip(self, a, b, w, depth, matter=10):
        if self.near:
            self.town.solid(self.world(a), self.world(b), w, depth, matter)

    def beam(self, a, b, w=.06):
        if self.near:
            self.town.grip(self.world(a), self.world(b), holds.BEAM, w)

    def bar(self, a, b, width, mat, depth=None):
        self.bars(a, b, width, mat, depth, caps=True)

    def box_at(self, p, w, h, d, mat, bevel=0., ao=1):
        half = point(w, h, d)*.5
        self.box(*(p-half), *(p+half), mat, bevel=bevel, ao=ao)

    def post(self, x, z, bottom, top, width, mat):
        self.box_at(point(x, (bottom+top)/2, z), width, top-bottom, width, mat)

    def lettering(self, text, at, high, mat):
        if self.detail:
            for line in strokes(text, high)[0]:
                self.line([at+point(-x, y, 0) for x, y in line], high*.153, mat)

    def globe(self, p, length=.29, reach=5, power=1.15, paint=iron):
        self.post(p[0], p[2], p[1]+.04, p[1]+length, .036, paint)
        self.lathe([(.055, -.135), (.122, -.072), (.114, .06)], self.n, 'lamp', p)
        self.lathe([(.184, .024), (.175, .053), (.052, .16)], self.n, paint, p)
        if self.near:
            self.lights.append([*self.world(p-.105*Y), int(reach*M)+.5, 1., .63, .29, power])

    def grain(self, q, i, dark=False):
        # One strip per board along the long edge. Quay cells 172 and 173.
        v = .09+.071*(i%10)
        xy = np.array([[.01, v], [.99, v], [.99, v+.091], [.01, v+.091]])
        col = 33 if dark else 32
        uv = (xy+[col%7, col//7])*[1/7, -1]+[-8, 0]
        self.quads([q], 'poster', uv=uv, ao=.69+.1*sin(i*4))

    def deck(self, a, b, width, trim):
        y = self.h
        n = ceil(width/.205) if self.detail else 1
        for i in range(n):
            self.box_at(point(width*((i+.5)/n-.5), y-.064, (a+b)/2),
                        width/n-.005, .128, b-a, boards[(3*i+i//3)%4], .006)
            if self.detail:
                x = width*(i/n-.5)+.01
                p = point(x, self.h+.002, a+.022)
                u, v = Z*(b-a-.044), X*(width/n-.02)
                self.grain([p, p+u, p+u+v, p+v], i, self.key == 'market')
        for j in sides:
            self.box_at(point(j*(width/2-.036), y-.154, (a+b)/2), .09, .29, b-a, trim)
        for z in (a+.066, b-.066):
            self.box_at(point(0, y-.202, z), width, .16, .138, trim, .015)

    def ladder(self, mat, tread):
        h = self.h
        for j in sides:
            x = j*.325
            self.post(x, 0, self.land(x, 0)-.035, h+.78, .072, mat)
            self.box_at(point(x, .092, 0), .098, .206, .088, iron, .009)
            for i in np.arange(.14, h, 1.96):
                if i > .4 and self.key in ('square', 'central'):
                    continue
                if j > 0:
                    self.bar(point(-1.27, h-i, -.33), point(1.27, h-i, -.33), .064, mat)
                self.bar(point(x, h-i, 0), point(x, h-i, -.33), .061, iron)
                if self.near:
                    self.box_at(point(x, h-i, .04), .061, .055, .014, gold, .006)
                    self.box_at(point(x+.038*j, h-i-.072, 0), .008, .09, .043, 'rust')
        for i in np.arange(.15, h, .28):
            a = (h-i)*Y
            if self.near:
                self.tube([a-.323*X, a+.323*X], .024, tread, 16, cap=False)
            else:
                self.bar(a-.323*X, a+.323*X, .046, tread)
        self.box_at(point(-.33, h+.68, 0), .135, .145, .308, snow, .019)
        if self.detail:
            for i in sides:
                self.box_at(point(-.33, h+.68+.043*i, 0), .14, .019, .311, mat)

    def rail(self, a, b, mat, bars=6, base=.92):
        for d in (0, -.51):
            self.bar(a+d*Y, b+d*Y, .062, mat)
        for v in np.linspace(a, b, bars+1 if self.detail else 3):
            self.bar(v-base*Y, v, .042, mat)
        self.beam(a, b)

    def wrap(self):
        p = point(.81, self.h+.899, -.19)
        self.box_at(p, .28, .082, .28, snow, .018)
        self.box_at(p-.153*Y, .065, .31, .24, snow)

    def window(self, x, y, z, w, h, mat):
        self.box_at(point(x, y, z), w, h, .053, glass)
        for j in (-1, 0, 1):
            if not j and not self.detail:
                continue
            t = .066 if j else .029
            self.box_at(point(x+j*w*.5, y, z+.047), t, h, t, mat)
            self.box_at(point(x, y+j*h*.5, z+.047), w+.072, t, t, mat)

    def gable(self, x, y, z, w, rise, d, mat, trim):
        for j in sides:
            a = point(x, y+rise, z)
            b = point(x+j*w/2, y, z)
            self.bar(a, b, d, mat, .097)
            for s in sides:
                self.bar(a+s*Z*d/2, b+s*Z*d/2, .083, trim, .139)
            self.box_at(b, .101, .14, d, trim)
            # A narrow set of solid bands follows the roof pitch.
            for i in range(5):
                self.block(x+j*(i+.5)*w/10, z, w/10, d, y-.1, y+rise*(.9-.2*i)+.045)
        for j in sides:
            with self.at(x, y, z+j*(d/2-.095), turn=90-90*j):
                self.poly([(-w/2, 0, 0), (w/2, 0, 0), (0, rise, 0)], trim)

    def shade(self, x, y, z, w, d, mat, n=10):
        for i in range(n):
            a = point(x-w/2+i*w/n, y, z)
            col = mat if i%2 else snow
            b = a+d*Z-.39*Y
            self.bar(a+X*w/(2*n), b+X*w/(2*n), w/n, col, .036)
            c = b+X*w/(2*n)
            edge = [c+X*w/(2*n)*cos(t)-Y*(.11+.083*sin(t)) for t in np.linspace(0, pi, 7)]
            self.plate([(v[0], v[1]) for v in [b, b+w/n*X, *edge]], [], c[2]-.018, c[2]+.008, col, edge=True, back=True)
        for j in sides:
            p = point(x+j*(w/2-.04), y, z)
            self.bar(p-.95*Y, p+d*Z-.405*Y, .032, iron)
        for i in range(4):
            self.block(x, z+d*(i+.5)/4, w, d/4, y-.39*(i+1)/4-.03, y-.39*i/4)


def bloom(m, p, r, col):
    # A cup of petals turned out round a gold eye.
    axis = np.array([.12*sin(p[1]*17), .28, 1.])
    phase = p[1]*3+p[0]
    ring = [r*(X*cos(t)+Y*sin(t)) for t in phase+np.arange(10)*tau/10]
    rim = [p+v*(.76 if i%2 else 1)+(.49 if i%2 else .35)*r*axis for i, v in enumerate(ring)]
    m.quads([[a, b, p+.29*ring[(i+1)%10]+.19*r*axis, p+.29*ring[i]+.19*r*axis]
             for i, (a, b) in enumerate(zip(rim, rim[1:]+rim[:1]))], col, ao=[1, 1, .74, .74], two=True)
    m.poly([p+.32*v+.21*r*axis for v in ring[::2]], honey)
    m.quads([[b, a, p+.34*ring[i]-.48*r*axis, p+.34*ring[(i+1)%10]-.48*r*axis]
             for i, (a, b) in enumerate(zip(rim, rim[1:]+rim[:1]))], col)


def bunch(m, base, colour, hanging=False):
    if hanging:
        m.lathe([(.093, 0), (.189, .073), (.236, .242)], m.n, oak, base)
        for j in (-1, 0, 1):
            a = base+.212*ray(tau*j/3)
            m.bar(a+.22*Y, base+.87*Y, .014, gold)
    else:
        m.lathe([(.12, 0), (.169, .38), (.188, .39), (.186, .427)], m.n, zinc, base)
        m.block(base[0], base[2], .29, .29, base[1], base[1]+.43, 11)
    p = base+(.24 if hanging else .48)*Y
    m.lathe([(.155, -.053), (.256, .062), (.12, .203)], 7, leaf, p)
    for i in range(6 if m.near else 3):
        q = p+(.185+.048*sin(4*i))*ray(i*2.4)+(.132+.094*cos(3*i))*Y
        if m.near:
            m.bar(p, q, .022, lime)
            bloom(m, q, .112, colour if i%4 else pink)
        else:
            m.box_at(q, .145, .12, .13, colour)


def flowers(m):
    h = m.h
    m.deck(-2.38, -.19, 1.96, wine)
    m.deck(-8.34, -2.38, 1.19, wine)
    m.rail(point(-.55, h+.92, -8.34), point(-.55, h+.92, -2.38), wine, 12)
    for j in sides:
        m.rail(point(j*.92, h+.92, -2.38), point(j*.92, h+.92, -.19), wine)
        a = point(j*.77, h-.34, -2.21)
        m.bar(a, a-.25*j*X+1.86*Z-1.37*Y, .088, jade)
        m.bar(a, a-.27*j*X-3.92*Z, .108, pine, .16)
    m.wrap()
    # Two rings for the baskets. The back bay leaves the street lamp outside.
    polygon = [(.77, -.33), (-.77, -.33), (-1.32, -.91), (-1.32, -1.68),
               (-.57, -2.32), (.54, -2.32), (1.31, -1.57), (1.31, -.91)]
    for i, (x, z) in enumerate(polygon):
        a = point(x, 0, z)
        b = point(polygon[(i+1)%8][0], 0, polygon[(i+1)%8][1])
        y = m.land(x, z)-.042
        m.tube([a+y*Y, a+(h+.31)*Y], .069, wine, m.n, cap=False)
        if i >= 2:
            m.block(x, z, .14, .14, y, h+.31, 11)
        m.box_at(a+(y+.242)*Y, .234, .484, .234, wine, .025)
        m.box_at(a+(y+.245)*Y, .162, .315, .244, jade)
        if i < 2:
            m.bar(a+(h+.24)*Y, point(0, h+.24, -.33), .065, gold)
        m.block(x, z, .235, .235, y, y+.48, 11)
        for k in range(1, 4):
            v = a+k*h/3*Y
            u = b+k*h/3*Y
            m.bar(v-.088*Y, u-.088*Y, .135, pine, .155)
            m.bar(v+.255*Y, u+.255*Y, .073, wine)
            m.bar(v, u, .147, jade, .045)
            if m.detail:
                m.lathe([(.079, -.522), (.124, -.477), (.077, -.443), (.12, -.136)],
                        8, wine, v, cap=False)
                m.lathe([(.099, -.54), (.111, -.482)], 8, gold, v, cap=False)
                arc = [(1-t)*v+t*u-Y*(.175+.32*(2*t-1)**2) for t in np.linspace(0, 1, 6)]
                m.line(arc, .054, wine)
                for t in (.5,):
                    p = (1-t)*v+t*u+.13*Y
                    q = (b-a)*.21
                    m.line([p-q, p+.126*Y, p+q, p-.126*Y], .034, jade, closed=True)
            if i in (1, 7) or (i == 0 and k < 3):
                bunch(m, (u+v)/2-1.04*Y+.054*Z, [pink, snow, berry][(i+k)%3], True)
        if i in (2, 7):
            vine = [a+.141*ray(t*9)+t*Y for t in np.linspace(.4, h-.2, 42)]
            m.line(vine, .048, leaf)
            for n, v in enumerate(vine[::2]):
                m.bar(v, v+point(.136*cos(n), .16, .06), .086, lime if n%3 else leaf, .026)
                if n%2 == 0:
                    bloom(m, v+.1*Z, .144, pink if n%3 else berry)
        # The cap is cut back front and rear over the walk, like a dormer.
        # Its inner ridge leaves a head-high passage above the centre boards.
        if i not in (0, 4):
            left, right = a+(h+.81)*Y, b+(h+.81)*Y
            tip = point(.46*np.sign(x), h+2.071, -1.32)
            ridge = point(0, h+2.225, -1.32)
            m.bar(left, right, .109, pine)
            m.bar(a+(h+.237)*Y, left, .065, wine)
            m.bar(left, tip, .058, jade)
            m.bar(tip, ridge, .084, jade)
            m.quads([[left, right, tip+.083*(b-a), tip]], ('metal', rgb(195, 103, 63)), two=True)
            m.bar((left+right)/2, tip, .033, gold)
            m.bar(right, tip, .053, jade)
            m.bar(b+(h+.237)*Y, right, .056, wine)
            m.beam(left, right)
        m.lathe([(.092, .78), (.047, .901), (.079, .94), (.011, 1.062)], 8, jade, a+h*Y)
    # Fold a shallow copper cap over the slot between the two slopes.
    for j in sides:
        a = point(j*.46, h+2.071, -1.32)
        b = point(0, h+2.225, -1.32)
        m.bar(a-.038*Y, b-.038*Y, 1.34, ('metal', rgb(195, 103, 63)), .07)
        for k in sides:
            m.bar(a+k*.67*Z, b+k*.67*Z, .067, jade)
            m.bar(a, a+k*.67*Z, .046, gold)
    m.lathe([(.129, 2.171), (.127, 2.275), (.057, 2.39), (.015, 2.684)], m.n, jade,
            point(0, h, -1.32))
    for i in range(5):
        x, z = [(-1.12, -.26), (-1.43, -.44), (1.13, -.28), (1.48, -.53), (.52, -1.31)][i]
        bunch(m, point(x, m.land(x, z)-.017, z), (honey, pink, berry, pink, snow)[i])
    m.tube([-.024*Y, (h+.161)*Y, (h+.243)*Y-.11*Z, (h+.243)*Y-.31*Z], .079, ('metal', rgb(215, 125, 69)), m.n)
    for i in np.arange(.24, h, .347):
        if abs(i-h*round(i*3/h)/3) < .18:
            m.box_at(i*Y-.169*Z, .074, .061, .331, iron)
            m.bar(point(-.77, i, -.33), point(.77, i, -.33), .067, wine)
        m.lathe([(.091, -.026), (.098, .028)], m.n, gold, i*Y, cap=False)
        m.bar(i*Y-.146*X, i*Y+.146*X, .067, gold)
    for j in sides:
        y = h*(1 if j < 0 else 3)/3
        m.bar(point(j*1.27, y-.103, -1.26), point(j*.921, y-.103, -.65), .065, wine)
        m.globe(point(j*.921, y-.458, -.65), .355, 5.3, 1.96)


def crate(m, x, y, z, a=.58, b=.54):
    p = point(x, y+b/2, z)
    m.box_at(p, a, b, a, boards[1], .015)
    for j in sides:
        m.box_at(p+.5*j*(b-.061)*Y, a+.035, .064, a+.035, oak)
        m.box_at(p+.5*j*(a-.061)*X, .063, b, a+.042, ash)
    m.bar(p-.42*(a*X+b*Y)+.51*a*Z, p+.42*(a*X+b*Y)+.51*a*Z, .057, ash)
    m.block(x, z, a, a, y, y+b)


def market(m):
    h = m.h
    m.deck(-4.32, -.2, 2.82, oak)
    m.ladder(boards[1], ash)
    # The store sets out a little at every floor. The stairs turn under
    # the front beams, behind the separate ladder for the hoist man.
    m.block(0, -3.31, 2.75, 1.71, -.13, h)
    for j in sides:
        for z in (-.35, -4.17):
            m.post(1.27*j, z, m.land(1.27*j, z)-.05, h, .146, oak)
        end = -4.32 if j < 0 else -2.724
        m.rail(point(1.354*j, h+.92, -.2), point(1.354*j, h+.92, end), ash, 8)
    rise = h/5
    for i in range(5):
        j = (-1)**i
        y = i*rise
        w = 2.68+.061*i
        m.box_at(point(0, y+rise/2-.053, -3.31), w, rise+.12, 1.704, ('stucco', rgb(221, 190, 146)))
        for k in sides:
            p = point(k*w/2, y, -2.42)
            m.bar(p, p+rise*Y, .149, oak)
            m.bar(p, p-1.78*Z, .162, oak)
            m.bar(p-.12*Z, p+rise*Y-1.57*Z, .137, boards[2])
            m.bar(p, p+rise*Y-.76*k*X, .114, oak)
        m.box_at(point(0, y, -2.45), w+.15, .189, .215, oak)
        q = point(j*.79, y+.916, -2.355)
        m.box_at(q, 1.01, 1.82, .121, oak, .018)
        for k in range(7 if m.detail else 1):
            m.box_at(q+(k-3)*.124*X+.069*Z, .118, 1.66, .04, boards[(i+k)%4])
        for k in sides:
            m.box_at(q+k*.65*Y+.101*Z, .94, .079, .032, iron)
        m.window(-j*.64, y+1.45, -2.39, .83, 1.03, ash)
        # Alternate the two depths so one flight never cuts the next.
        if i == 4:
            break
        z = -.834 if j > 0 else -1.86
        a, b = point(1.05*j, y, z), point(-1.05*j, y+rise, z)
        for k in range(10):
            p = a+(b-a)*(k+.5)/10+rise*.05*Y
            m.box_at(p-.057*Y, .222, .114, 1.02, boards[(i+k)%4], .009)
            m.box_at(p+.093*j*X-.024*Y, .049, .05, 1.023, ash)
            if m.detail:
                v = p+point(-.097, .002, -.499)
                m.grain([v, v+.998*Z, v+.998*Z+.194*X, v+.194*X], k+3*i, True)
            low = p[1]-.114
            if i == 0:
                # The closed cupboard below the bottom flight keeps a run
                # at the ladder from ducking under the fourth tread.
                m.box_at(point(p[0], (low-.094)/2, z), .209, low+.094, .953, boards[(k+1)%4])
                m.box_at(point(p[0], (low-.094)/2, z+.48), .026, low+.094, .038, ash)
                low = -.094
            m.block(p[0], p[2], .216, 1.02, low, p[1])
        for k in sides:
            o = k*.465*Z
            m.bar(a+o-.064*Y, b+o-.064*Y, .109, oak, .184)
        side = .45
        o = side*Z+.905*Y
        m.bar(a+o, b+o, .105, milk)
        m.bar(a+.499*Z, b+.499*Z, .096, ash, .217)
        m.beam(a+o, b+o, .105)
        for p in np.linspace(a, b, 11 if m.detail else 4):
            m.bar(p+side*Z, p+o, .061, ash)
        p = b-.455*j*X+(-1.341-z)*Z
        m.box_at(p-.09*Y, .93, .18, 2.065, boards[3])
        m.block(p[0], p[2], .93, 2.065, p[1]-.18, p[1])
        m.bar(p-.407*j*X+.997*Z, p-.407*j*X+.997*Z+.93*Y, .094, milk)
        m.bar(p-.425*j*X-.82*Y-.486*Z, p-.425*j*X+.86*Y+.466*Z, .098, oak)
        m.rail(p-.41*j*X+.996*Z+.86*Y, p-.41*j*X-.96*Z+.86*Y, ash, 6)
    # Return outside the last landing, clear of the underside of the roof.
    x = 2.123
    m.box_at(point(x, h-rise-.092, -.818), .944, .184, 1.014, ash)
    m.block(x, -.818, .944, 1.014, h-rise-.184, h-rise)
    for i in range(11):
        a = point(x, h-rise+(i+1)*rise/11, -1.427-i*.207)
        m.box_at(a-.061*Y, .969, .122, .216, boards[i%4], .012)
        m.block(x, a[2], .98, .21, a[1]-.122, a[1])
    a, b = point(2.545, h-rise, -1.301), point(2.545, h, -3.656)
    m.bar(a, b, .099, oak, .201)
    m.rail(a+.869*Y, b+.869*Y, milk, 11)
    m.box_at(point(1.912, h-.093, -3.991), 1.377, .186, .736, ash)
    m.block(1.912, -3.991, 1.377, .736, h-.19, h)
    for z in (-3.95, -.869):
        y = h if z < -2 else h-rise
        m.bar(point(1.29, y-1.14, z), point(2.5, y-.178, z), .135, oak)
    m.shade(1.458, rise*1.98, -.29, 1.875, 1.136, berry, 9)
    # Leave the sack at the foot alone.
    m.box_at(point(1.477, .039, -.795), .725, .106, .857, ash)
    m.block(1.477, -.795, .725, .857, -.04, .092)
    p = point(-.96, h, -1.38)
    m.box_at(p+.976*Y, .83, 1.95, 1.68, boards[2])
    m.block(-.96, -1.38, .83, 1.68, h, h+1.95)
    m.gable(-.96, h+1.95, -1.38, 1.07, .517, 1.88, 'tiles', oak)
    m.window(-.96, h+.98, -.523, .578, 1.4, oak)
    # Project the beam along the side. Keep the bale outside the run-up.
    q = p+point(-1.748, 2.253, .48)
    m.bar(q, q+1.813*X, .215, ash)
    m.bar(q+.44*X, q+1.424*X-.81*Y, .139, ash)
    m.tube([q-.16*Z, q+.16*Z], .164, iron, m.n)
    m.bar(q, q-1.42*Y, .039, hemp)
    for j in sides:
        m.bar(q-1.42*Y, q-1.91*Y+.34*j*X, .039, hemp)
    m.box_at(q-2.22*Y, .77, .748, .69, ('fabric', rgb(185, 148, 96)), .126)
    m.block(q[0], q[2], .77, .69, q[1]-2.594, q[1]-1.846)
    for j in sides:
        m.box_at(q-2.22*Y+j*.22*X, .047, .766, .708, oak)
    for i in range(2):
        crate(m, -.92, m.land(-.92, .25)+.44*i, .25, .49, .44)
    p = point(-1.54, m.land(-1.54, .29), .29)
    m.lathe([(.303, 0), (.354, .47), (.295, .92)], m.n, boards[2], p)
    for y in (.08, .39, .79):
        r = .332 if y != .39 else .365
        m.lathe([(r, y), (r, y+.067)], m.n, iron, p, cap=False)
    m.block(p[0], p[2], .6, .6, p[1], p[1]+.92)
    m.globe(point(1.19, rise*1.98-.573, .16), .365, 6, 1.95)
    m.bar(point(-1.369, h-2.74, -.34), point(-1.369, h-2.74, .47), .084, iron)
    m.globe(point(-1.369, h-3.149, .47), .41, 7.4, 2.36)
    m.bar(point(.539, rise*1.98, -.29), point(2.39, rise*1.98, -.29), .118, ash)
    for j in sides:
        m.bar(point(j*1.273, rise*1.98, -.34), point(j*1.273, rise*1.98, -2.42), .134, oak)


def prom(m):
    h = m.h
    m.deck(-4.32, -.2, 2.82, milk)
    m.ladder(sea, zinc)
    cx, cz = -.43, -2.29
    c = point(cx, 0, cz)
    m.lathe([(.843, -.07), (.843, h-.094)], 20, sea, c)
    for k in range(5):
        x = (k-2)*.33
        m.block(cx+x, cz, .33, 2*(.844**2-x*x)**.5, -.07, h-.14)
    for i in range(24 if m.detail else 8):
        a = c+.839*ray(i*tau/(24 if m.detail else 8))
        m.bar(a, a+h*Y, .028, sky)
    for j in sides:
        for z in (-.35, -4.17):
            x = j*1.27
            m.post(x, z, m.land(x, z)-.04, h-.08, .129, milk)
            m.bar(point(x, h-1.01, z), point(x*.51, h-.19, z), .089, milk)
        for y in (3.66, 7.74):
            m.window(cx, y, cz+.839, .49, .99, milk)
    # The last straight flight runs outside the drip edge. Its upper
    # landing returns sideways, keeping the whole take-off deck intact.
    count, straight = 45, 10
    dh = h/(count+straight)
    angles = np.linspace(-pi/2+tau*1.75, -pi/2, count+1)
    steps = [(c+.845*ray(t), c+1.876*ray(t)) for t in angles]
    for i in range(1, straight+1):
        steps.append((point(-1.462, 0, cz+i*.25), point(-2.31, 0, cz+i*.25)))
    path = []
    for i, (a, b) in enumerate(steps):
        top = dh*i
        q = b+(top+.916)*Y
        path.append(q)
        if not i:
            continue
        l, r = steps[i-1]
        u, v = (a+l)/2+top*Y, (b+r)/2+top*Y
        length = np.linalg.norm(b-r)
        m.bar(u-.054*Y, v-.054*Y, length, sea, .108)
        m.strip(u, v, max(.26, length), .108, 11)
        m.bar(b+(top-.118)*Y, r+(top-dh-.118)*Y, .094, milk, .224)
        if m.detail:
            m.bar(l+(top-.029)*Y, r+(top-.029)*Y, .048, milk)
            m.bar(q, q-1.069*Y, .034, milk)
            if m.near and i%2:
                o = (r-b)*.75
                m.line([q-.54*Y, q-.21*Y, q+.5*o-.142*Y, q+o-.3*Y, q+o-.78*Y], .022, milk)
        if i%4 == 0:
            m.beam(path[i-4], q)
        if i == count+straight and i%4:
            m.beam(path[i-i%4], q)
    m.tube(path, .055, milk, 16 if m.near else 6)
    m.box_at(point(-1.789, h-.082, -.238), 1.15, .164, .885, milk)
    m.block(-1.789, -.238, 1.15, .885, h-.164, h)
    for j in sides:
        x = 1.344*j
        m.rail(point(x, h+1, -4.24), point(x, h+1, -.76), milk, 13, 1.)
        m.post(x, -.75, h-.2, h+2.681, .062, milk)
        m.lathe([(.054, 0), (.096, .059), (.038, .158)], m.n, gold, point(x, h+2.661, -.75))
    # Bowed front railing, leaving the centre open for the ladder.
    for j in sides:
        arc = [point(j*(.447+1.037*sin(t)), h, -.757+.547*cos(t)) for t in np.linspace(0, pi/2, 11)]
        for y in (.087, 1.005):
            m.tube([a+y*Y for a in arc], .039, milk, 10)
        m.bar(arc[-1]+Y, point(j*1.344, h+1, -.75), .07, milk)
        for a in arc[::2]:
            m.bar(a-.113*Y, a+1.039*Y, .045, milk)
            m.lathe([(.044, .813), (.073, .874), (.044, .924)], 8, gold, a)
        m.bar(arc[-1], arc[-1]-.702*Y-.304*j*X, .085, milk)
        m.beam(arc[0]+Y, arc[5]+Y)
        m.beam(arc[5]+Y, arc[-1]+Y)
    m.rail(point(-2.274, h+.916, .179), point(-1.299, h+.916, .179), milk, 4)
    for j in (.35, .82):
        m.bar(point(-2.249, h-.121, -j), point(-1.27, h-1.066, -.35), .106, milk)
    peak = point(0, h+3.967, -.75)
    for j in sides:
        m.bar(point(j*1.344, h+2.675, -.75), peak, .044, milk)
    m.lathe([(.049, -.09), (.127, .006), (.108, .105), (.018, .164)], m.n, gold, peak)
    bunting = [peak+x*X-Y*(1.292*abs(x)/1.344+.128*abs(sin(pi*x/1.344)))
               for x in np.linspace(-1.344, 1.344, 13)]
    m.line(bunting, .024, oak)
    for i, (a, b) in enumerate(zip(bunting, bunting[1:])):
        m.quads([[a, b, (a+b)/2-.339*Y+.107*Z, a-.022*Y]], (brick, milk, sea, honey, jade)[i%5], two=True)
    p = point(.99, h, -1.41)
    m.lathe([(.222, 0), (.22, .097), (.077, .17), (.079, 1.25), (.153, 1.39)], m.n, iron, p)
    m.block(.99, -1.41, .25, .25, h, h+1.5, 11)
    t = point(.837, .23, -.353)
    p += 1.421*Y
    m.tube([p-.47*t, p-.42*t, p-.26*t, p+.36*t, p+.46*t], [.069, .099, .159, .193, .19], zinc, m.n)
    m.tube([p+.46*t, p+.492*t], .158, tar, m.n)
    for d, radius in ((.346, .208), (-.218, .178)):
        m.tube([p+d*t, p+(d+.067)*t], radius, gold, m.n, cap=False)
    m.box_at(p-.416*Y, .236, .313, .195, gold, .039)
    m.box_at(p-.416*Y+.109*Z, .121, .028, .034, tar)
    # A kiosk faced in tongue and groove. The hatch is below its own awning.
    x, z = 2.09, -.12
    m.box_at(point(x, 1.153, z), 1.72, 2.39, 1.84, sea, .112)
    m.block(x, z, 1.72, 1.84, -.04, 2.33)
    for i in range(11 if m.detail else 2):
        m.post(1.33+.153*i, .81, .08, 2.33, .021, sky)
    m.window(x, 1.64, .83, 1.215, 1.12, milk)
    m.box_at(point(x, 1.035, .925), 1.63, .099, .424, milk, .024)
    m.block(x, .925, 1.63, .424, .98, 1.085)
    p = point(x, 2.33, z)
    n = 16
    for i in range(n):
        a, b = ray(i*tau/n), ray((i+1)*tau/n)
        col = sky if i%2 else snow
        m.quads([[p+1.272*a, p+1.272*b, p+.87*Y+.09*b, p+.87*Y+.09*a]], col, two=True)
        v = p+1.272*(a+b)/2
        m.bar(v+.636*(a-b)-.097*Y, v-.636*(a-b)-.097*Y, .038, col, .205)
        m.tube([v-.025*(a+b)-.19*Y, v+.025*(a+b)-.19*Y], .187, col, 12 if m.detail else 5)
    m.lathe([(.154, .82), (.072, .98), (.108, 1.06), (.032, 1.179)], m.n, gold, p)
    for i in range(5):
        width = 1.2-.232*i
        for dx in range(-2, 3):
            m.block(x+.4*dx*width, z, .406*width, 2*width*(1-(dx*.4)**2)**.5,
                    2.3+.166*i, 2.47+.166*i)
    for i in range(3):
        v = point(1.806+i*.227, 1.08, 1.008)
        m.lathe([(.027, 0), (.076, .196+.066*(i%2))], m.n, honey, v)
        m.lathe([(.074, .18), (.09, .241), (.056, .3), (.018, .324)], m.n, (pink, snow, clay)[i],
                v+Y*.066*(i%2))
    m.globe(point(x, 2.03, .963), .36, 4.65, 1.76, gold)
    for j in sides:
        m.post(x+.788*j, .838, .099, 2.328, .085, milk)
        m.box_at(point(x, .201 if j < 0 else 2.155, .849), 1.741, .111, .096, milk, .018)
    m.lettering('ICES', point(x, .483, .855), .304, milk)
    m.bar(point(-.31, h-.152, -.671), point(-.31, h-.107, -.671), .117, iron)
    m.globe(point(-.31, h-.681, -.671), .56, 7.1, 2.24, milk)


def tide(m):
    h = m.h
    m.deck(-2.38, -.19, 1.96, milk)
    m.wrap()
    for j in sides:
        x = j*.77
        for z in (-.33, -1.91):
            y = m.land(x, z)
            m.post(x, z, y-.036, h-.114, .179, milk)
            if z < -1:
                m.block(x, z, .18, .18, y, h-.114)
            m.box_at(point(x, y+.134, z), .239, .302, .23, iron, .021)
            for k in range(3):
                m.box_at(point(x, .255+k*2.28, z), .199, .128, .202, green)
                if m.near:
                    v = point(x, .247+k*2.28, z+.11)
                    m.tube([v-.019*Z, v+.019*Z], .035, zinc, 16)
        for k in range(3):
            m.bar(point(x, .25+2.28*k, -.33), point(x, .25+2.28*(k+1), -1.91), .124, ash)
            m.bar(point(x*1.14, .25+2.28*k, -1.91), point(x*1.14, .25+2.28*(k+1), -.33), .121, green)
        for k in range(3):
            m.bar(point(j*.77, .265+2.28*k, -.33), point(j*.383, 1.018+2.28*k, -.308), .091, milk)
            m.bar(point(j*.77, 2.491+2.28*k, -.33), point(j*.383, 1.71+2.28*k, -.308), .091, milk)
        m.rail(point(.92*j, h+.92, -.19), point(.92*j, h+.92, -2.38), green, 10)
        for k in (1, 2):
            z = -.185+.039*j
            m.bar(point(x, .25+2.28*k, z), point(-x, .25+2.28*(k+1), z), .097, ash, .043)
            m.box_at(point(x, .25+2.28*k, -.234), .206, .145, .225, ash)
            m.tube([point(x, .25+2.28*k, -.132), point(x, .25+2.28*k, -.094)], .047, iron, m.n)
        m.bar(point(0, 4.81, -.18), point(x, 4.81, -.18), .111, ash)
        m.rail(point(.92*j, h+.92, -.19), point(.443*j, h+.92, -.19), green, 3)
        m.post(.416*j, -.23, -.031, h, .093, green)
    # The rope lies over the boarded face. The battens disappear under
    # the deck at the same point as the knotted fall.
    m.box_at(point(0, h/2, -.36), .84, h, .099, pine)
    m.block(0, -.36, .85, .106, -.05, h)
    for y in np.arange(.163, h, .29):
        m.box_at(point(0, y, -.251), .838, .091, .165, milk, .017)
    m.tube([-.022*Y, (h+.138)*Y, (h+.156)*Y-.27*Z], .068, hemp, m.n)
    m.post(0, -.266, h-.1, h+.189, .107, pine)
    if m.near:
        for j in sides:
            m.tube([point(.052*cos(t)*j, .125+.044*t, .052*sin(t)*j) for t in
                    np.linspace(0, (h-.21)/.044, 307)], .021, ash, 5, cap=False)
    for y in (.16, 2.49, 4.83, h-.071):
        m.lathe([(.059, -.114), (.138, -.07), (.135, .064), (.069, .123)], m.n, hemp, y*Y)
        if m.detail:
            for j in sides:
                m.tube([point(.109*sin(t), y+.063*cos(t)+.052*j, .108*cos(t))
                        for t in np.linspace(0, tau, 17)], .042, snow, 8, closed=True)
    # The open-ended lookout straddles the painted chute.
    for j in sides:
        x = j*.815
        m.block(x, -1.592, .113, 1.441, h, h+2.149)
        for i in range(14):
            m.box_at(point(x, h+.078+.15*i, -1.592), .112, .146, 1.449, milk)
        m.box_at(point(j*.692, h+1.059, -.875), .334, 2.126, .104, milk)
        m.block(.692*j, -.875, .334, .11, h, h+2.12)
        m.post(.507*j, -.814, h, h+2.185, .087, green)
        for k in range(14):
            m.box_at(point(.834*j, h+.078+.15*k, -.808), .631, .145, .072, milk, .006)
        m.block(.834*j, -.81, .63, .08, h, h+2.11)
        m.post(1.131*j, -.805, h-.04, h+2.16, .069, green)
        m.box_at(point(1.084*j, h-.132, -1.24), .265, .265, 2.117, milk)
        m.block(1.084*j, -1.24, .265, 2.117, h-.267, h)
        m.rail(point(1.152*j, h+.92, -.19), point(.915*j, h+.92, -.19), green, 1)
        m.bar(point(1.152*j, h+.92, -.19), point(1.152*j, h+.92, -.79), .081, green)
        with m.at(x+.072*j, h+1.211, -1.596, turn=90*j):
            m.window(0, 0, 0, .912, .879, green)
    m.gable(0, h+2.141, -1.592, 2.493, .747, 1.853, 'slate', green)
    m.shade(0, h+2.386, -.796, 2.061, .597, green)
    p = point(-.951, h+.557, -.132)
    for i in range(8):
        m.tube([p+.313*(X*sin(t)+Y*cos(t)) for t in np.linspace(i*pi/4, (i+1)*pi/4, 6)],
               .096, milk if i%2 else ('gloss', rgb(254, 46, 25)), m.n, cap=False)
    m.tube([p+.434*(X*sin(t)+Y*cos(t)) for t in np.linspace(0, tau, 25)], .015, hemp, 6, closed=True)
    m.post(.93, -.878, h+1.36, h+3.822, .055, ash)
    m.lathe([(.047, 0), (.086, .051), (.024, .13)], m.n, gold, point(.93, h+3.778, -.878))
    for i in range(8):
        a = point(.93-.132*i, h+3.745-.021*i, -.878+.1*sin(i))
        b = point(.93-.132*(i+1), h+3.724-.021*i, -.878+.1*sin(i+1))
        m.quads([[a, b, b-.499*Y, a-.499*Y]], honey, two=True)
    for i in range(3):
        p = point(-1.059, 0, -.38-i*.398)
        p[1] = m.land(p[0], p[2])-.016
        m.lathe([(.144, 0), (.162, .287), (.169, .315)], m.n, zinc, p)
        m.lathe([(.153, .313), (.153, .32)], m.n, (milk, green, brick)[i], p)
        m.bar(p+.269*Y, p+.543*Y+X*.072*cos(i*4), .037, ash)
        m.block(p[0], p[2], .29, .29, p[1], p[1]+.32, 11)
    m.bar(point(-.81, h+2.23, -.928), point(.81, h+2.23, -.928), .094, pine)
    m.globe(point(.304, h+1.849, -.928), .39, 5.1, 1.74, pine)
    m.bar(point(-.776, 2.912, -.33), point(-.776, 2.912, .355), .071, green)
    m.globe(point(-.776, 2.562, .355), .35, 6.32, 2.06, pine)


def arches(m, paint, trim, width, rise, glasshouse=False):
    h = m.h
    for j in sides:
        x = 1.27*j
        for z in (-.35, -4.17):
            p = point(x, m.land(x, z)-.05, z)
            m.lathe([(.148, 0), (.148, .154), (.104, .24), (.094, .66),
                     (.067, .751), (.067, h-rise-.494), (.126, h-rise-.36)], m.n, paint, p)
            for y in (.182, .682, h-rise-.462):
                m.lathe([(.112, y), (.115, y+.051)], m.n, trim, p, cap=False)
            m.post(x, z, h-rise-.46, h-.159, .132, paint)
            for dir_ in (-j*X, Z*(-1 if z > -1 else 1)):
                a = point(x, h-rise-.216, z)
                arc = [a+dir_*.928*(1-cos(t))-.86*Y*(1-sin(t)) for t in np.linspace(0, pi/2, 10)]
                m.line(arc, .075, paint)
                if m.detail:
                    m.tube([a+.159*dir_-.153*Y+.134*(dir_*cos(t)+Y*sin(t))
                            for t in np.linspace(0, tau, 17)], .019, trim, 6, closed=True)
        m.box_at(point(x, h-rise-.177, -2.251), .119, .212, 4.07, paint)
    n = 16 if m.detail else 8
    def roof(x, z):
        return point(x, h-rise*(x/width)**2, z)
    for i in range(n):
        a, b = np.linspace(-width, width, n+1)[i:i+2]
        p, q = roof(a, -2.26), roof(b, -2.26)
        col = ('gloss', rgb(126, 165, 175)) if glasshouse else (jade, green, jade, ('metal', rgb(96, 155, 129)))[i%4]
        m.bar(p-.06*Y, q-.06*Y, 4.23, col, .12)
        m.bar(p-.139*Y, q-.139*Y, 4.23, trim if not glasshouse else glass, .047)
        m.bar(p+2.102*Z, p-2.102*Z, .044, paint)
        if abs((a+b)/2) > 1.41:
            m.block((a+b)/2, -2.26, b-a, 4.23, min(p[1], q[1])-.154, (p[1]+q[1])/2)
    for z in np.linspace(-4.353, -.167, 7 if m.detail else 2):
        arc = [roof(x, z)-.063*Y for x in np.linspace(-width, width, n+1)]
        m.line(arc, .079, paint, .204)
        if z < -4 or z > -.5:
            m.line([p+.077*Y for p in arc], .088, trim, .039)
            m.box_at(point(0, h-rise-.163, z), 2*width, .137, .101, paint)
    for j in sides:
        x = width*j
        m.tube([point(x, h-rise-.061, -4.414), point(x, h-rise-.061, -.098)], .086, paint, m.n)
        for z in (-.35, -4.17):
            m.bar(point(x, h-rise-.158, z), point(j*1.27, h-rise-.216, z), .106, paint)
    m.ladder(paint, trim)


def square(m):
    arches(m, pine, ('metal', rgb(162, 99, 61)), 2.273, .41)
    # Newspaper hatch faces the square. The existing handcart stands opposite.
    x, z = -1.23, -1.092
    m.box_at(point(x, 1.21, z), 1.355, 2.55, 1.329, green, .058)
    m.block(x, z, 1.355, 1.33, -.069, 2.485)
    for j in sides:
        m.post(x+j*.651, -.43, -.05, 2.49, .093, gold)
    m.window(x, 1.537, -.411, 1.171, 1.06, pine)
    m.box_at(point(x, 2.245, -.358), 1.331, .322, .135, pine, .028)
    m.lettering('NEWS', point(x, 2.124, -.277), .242, milk)
    for i in range(3):
        a = point(x+(i-1)*.349, 1.386+.071*sin(i*4), -.312)
        m.box_at(a, .309, .572, .045, hemp if i%2 else milk, .014)
        m.box_at(a+.157*Y+.027*Z, .253, .105, .023, (brick, sky, green)[i])
        m.box_at(a-.022*Y+.027*Z, .192, .168, .021, (sea, oak, gold)[i])
        for k in range(2):
            m.box_at(a-(.172+.032*k)*Y+.027*Z, .224, .015, .022, tar)
    m.box_at(point(x, .924, -.246), 1.436, .081, .534, oak, .024)
    m.block(x, -.246, 1.436, .534, .883, .965)
    for i in range(4):
        a = point(x-.48+i*.316, .979, -.167)
        n = (5, 3, 6, 4)[i]
        for k in range(n if m.detail else 1):
            m.box_at(a+.028*k*Y+.011*sin(k)*X, .287, .027, .31, snow if k%2 else hemp)
        m.box_at(a+.028*(n-1 if m.detail else 0)*Y, .042, .034, .321, brick if i%2 else pine)
    for i in range(3):
        with m.at(x+(i-1)*.395, .495, -.301, tilt=-13):
            m.box_at(0*X, .36, .51, .037, snow, .008)
            m.box_at(.173*Y+.021*Z, .298, .078, .014, (brick, pine, sky)[i])
            if m.detail:
                for k in range(5):
                    m.box_at((.089-.057*k)*Y+.02*Z, .277 if k%2 else .23, .021, .014, iron)
    for z in (-.35, -4.17):
        m.box_at(point(0, m.h-.455, z), 2.322, .376, .137, pine, .035)
        m.box_at(point(0, m.h-.569, z), 3.983, .129, .178, jade, .024)
        for j in sides:
            p = point(1.251*j, m.h-.397, z+.259)
            for side in sides:
                bracket = p+.58*side*X-.136*Y
                m.bar(bracket-.265*Z, bracket, .058, gold)
            m.box_at(p, 1.51, .39, .071, green, .027)
            m.box_at(p+.19*Y, 1.543, .048, .081, gold)
            m.lettering('TRAMS' if j > 0 else 'SQUARE', p-.124*Y+.041*Z, .236, milk)
            if m.detail:
                for i in range(3):
                    m.box_at(p+.266*Y+i*.054*Y, 1.171-.221*i, .044, .046, jade)
    # Timber seat down the long side.
    for i in range(5):
        m.box_at(point(1.205+i*.101, .427, -2.219), .096, .077, 2.131, boards[i%4], .013)
    for z in (-1.403, -3.046):
        m.post(1.431, z, -.09, .41, .11, pine)
    m.block(1.403, -2.219, .514, 2.131, -.06, .465)
    m.bar(point(-1.784, 2.61, -.145), point(-1.784, 2.768, -.35), .061, gold)
    m.bar(point(.875, 2.788, -.145), point(.875, 2.788, -.35), .051, gold)
    m.globe(point(-1.784, 2.232, -.138), .384, 4.6, 1.48, gold)
    m.globe(point(.875, 2.506, -.146), .282, 5.65, 1.86, gold)


def central(m):
    arches(m, iron, milk, 1.68, .186, True)
    red = 'gloss', rgb(242, 44, 22)
    # Cab behind the load. The open rear and one parcel halfway through.
    m.box_at(point(0, .482, -2.36), 1.735, .293, 3.738, tar, .081)
    for j in sides:
        for z in (-1.302, -3.52):
            a = point(.851*j, m.land(.851*j, z)+.339, z)
            m.tube([a-.122*j*X, a+.092*j*X, a+.13*j*X], [.342, .342, .282], 'rubber', m.n)
            for d, r, col in ((.133, .219, zinc), (.153, .15, tar), (.172, .111, zinc)):
                m.tube([a+(d-.023)*j*X, a+d*j*X], r, col, m.n)
            if m.near:
                for i in range(6):
                    v = a+.178*j*X+.082*(Y*sin(i*tau/6)+Z*cos(i*tau/6))
                    m.tube([v-.012*j*X, v+.016*j*X], .018, iron, 16, cap=False)
        m.box_at(point(.863*j, 1.368, -1.843), .119, 1.571, 2.784, red, .053)
        m.block(.863*j, -1.843, .122, 2.784, .42, 2.153, 11)
        m.box_at(point(.927*j, 1.477, -1.843), .019, .095, 2.708, milk)
        for y in (.822, 1.877):
            m.tube([point(.979*j, y, -.424), point(.979*j, y+.149, -.424)], .044, zinc, m.n)
        m.box_at(point(.858*j, .603, -.397), .102, .278, .072, berry, .019)
        m.box_at(point(.858*j, .742, -.397), .113, .104, .074, honey, .012)
        m.box_at(point(.922*j, 1.073, -3.589), .036, .062, .194, zinc, .012)
        m.box_at(point(.635*j, .869, -4.37), .326, .171, .083, milk, .04)
    m.box_at(point(0, 2.13, -2.263), 1.857, .157, 3.636, red, .073)
    m.box_at(point(0, .635, -1.788), 1.721, .106, 2.772, boards[1])
    m.box_at(point(0, .846, -3.638), 1.83, .655, 1.451, red, .096)
    m.box_at(point(0, 1.532, -3.452), 1.763, .814, 1.051, glass, .115)
    m.box_at(point(0, 1.987, -3.47), 1.795, .217, 1.071, red, .074)
    m.box_at(point(0, 1.415, -2.96), 1.703, 1.466, .132, red)
    m.box_at(point(0, .369, -.347), 1.908, .133, .211, tar, .039)
    m.block(0, -3.472, 1.799, 1.16, -.01, 2.17, 11)
    m.block(0, -4.2, 1.798, .32, .476, 1.129, 11)
    m.block(0, -1.718, 1.81, 2.89, .32, .683, 11)
    m.block(0, -1.718, 1.81, 2.56, 2.045, 2.203, 11)
    for i in range(6):
        x = (-.487, .079, .573)[i%3]
        z = (-.719, -1.182, -.978)[i%3]
        y = .686+.361*(i//3)
        p = point(x, y+.18, z)
        m.box_at(p, .448, .358, .499, hemp if i%2 else ash, .017)
        m.box_at(p, .048, .362, .509, oak)
        m.box_at(p+.103*X+.253*Z, .137, .08, .012, snow)
        m.block(x, z, .45, .5, y, y+.36)
    for j in sides:
        p = point(.893*j, 3.432, -.46)
        m.box_at(p, .998, .421, .145, brick, .028)
        m.box_at(p-.186*Y, .996, .043, .154, gold)
        m.lettering('MAIL' if j > 0 else 'BAY', p-.098*Y+.082*Z, .211, milk)
        # Doors pinned back at an angle, with inset panels and latch bars.
        with m.at(.951*j, .658, -.431, turn=j*53):
            m.box_at(point(.429*j, .736, 0), .869, 1.47, .083, red, .03)
            m.box_at(point(.426*j, .743, .04), .736, 1.289, .022, brick, .018)
            m.box_at(point(.426*j, .744, .053), .682, 1.237, .026, red)
            m.box_at(point(.426*j, .862, .066), .691, .097, .025, milk)
            m.post(.686*j, .088, .077, 1.4, .035, zinc)
            m.box_at(point(.61*j, .618, .109), .194, .054, .051, iron)
        a = point(.952*j, 2.13, -.427)
        m.strip(a, a+.863*point(.6018*j, 0, -.7986), .103, 1.475, 11)
        m.box_at(point(.864*j, 1.429, -.414), .15, 1.417, .081, red, .021)
        m.box_at(point(.864*j, 1.308, -.371), .087, .14, .029, honey, .019)
    # A sack trolley, clear of the ladder foot.
    p = point(1.892, m.land(1.892, .075), .075)
    m.box_at(p+.162*Y, .606, .057, .559, iron, .018)
    for j in sides:
        a = p+.264*j*X-.152*Z
        m.tube([a-.049*X+.155*Y, a+.049*X+.155*Y], .157, 'rubber', m.n)
        m.bar(a+.15*Y, a+1.186*Y-.245*Z, .043, red)
        m.bar(a+1.186*Y-.245*Z, a+1.227*Y-.417*Z, .055, tar)
    m.block(p[0], p[2], .604, .555, p[1], p[1]+.927)
    for i in range(2):
        q = p+(.373+.368*i)*Y-.056*i*Z
        m.box_at(q, .479, .368, .438, ash if i else hemp, .024)
        m.box_at(q, .06, .373, .449, brick)
        m.box_at(q+.123*X+.223*Z, .129, .11, .01, snow)
    for j in sides:
        x = 1.041*j
        m.post(x, -.46, 3.601, 4.254, .045, iron)
        m.bar(point(x, 3.256, -.441), point(x, 3.256, -.56), .046, iron)
        m.globe(point(x, 2.936, -.559), .32, 5.17, 1.82)


def park(m):
    h = m.h
    m.deck(-4.32, -.2, 2.82, pine)
    m.ladder(green, gold)
    # The upper room spans the path. Recess the door under the overhang.
    m.block(0, -3.374, 2.58, 1.708, -.05, 2.379)
    m.block(0, -2.46, 2.58, 3.531, 2.379, h-.25)
    m.box_at(point(0, 1.161, -3.374), 2.564, 2.453, 1.708, green)
    m.box_at(point(0, (h+2.133)/2, -2.46), 2.564, h-2.625, 3.53, pine)
    for i in range(4):
        m.box_at(point(0, 2.407, -.762-i*.501), 2.648, .158, .136, oak)
    for j in sides:
        for z in (-.35, -4.17):
            m.post(j*1.27, z, m.land(j*1.27, z)-.04, h-.119, .145, milk)
        with m.at(1.294*j, 0, -2.46, turn=90*j):
            m.window(.926*j, 1.631, 0, 1.22, 1.086, milk)
            m.window(0, 3.609, 0, .888, .845, milk)
        m.window(.776*j, 3.605, -.662, .591, .972, milk)
        m.box_at(point(j*1.27, 2.521, -2.26), .174, .119, 3.884, milk)
    for i in range(29 if m.detail else 10):
        y = .085+.167*i
        if y < 2.3:
            m.box_at(point(0, y, -2.512), 2.579, .162, .072, green if i%3 else pine)
        if 2.37 < y < 2.79 or y > 4.251:
            m.box_at(point(0, y, -.673), 2.579, .162, .072, green if i%3 else pine)
    m.box_at(point(0, 1.083, -2.451), 1.03, 2.227, .129, boards[2], .025)
    m.window(0, 1.608, -2.371, .713, .674, milk)
    m.box_at(point(0, 2.597, -.368), 2.663, .305, .092, pine)
    for j in sides:
        m.lettering('DECK' if j > 0 else 'CHAIRS', point(j*.866, 2.507, -.311), .157, milk)
        m.box_at(point(j*.81, 4.796, -.42), .856, .159, .572, milk, .018)
        m.bar(point(j*1.267, 4.133, -.351), point(j*.614, 4.766, -.351), .093, milk)
    # The keeper has put the folded chairs under the roses.
    for i in range(4):
        with m.at(-1.115+.084*i, .024, -.162+i*.127, tilt=-9+i*3, roll=2-i):
            for j in sides:
                m.box_at(point(.278*j, .751, 0), .048, 1.555, .065, ash, .011)
                m.tube([point(.278*j, .81, 0), point(.317*j, .81, 0)], .031, zinc, m.n)
            for y in (.104, 1.437):
                m.box_at(point(0, y, 0), .548, .051, .058, oak)
            for n in range(7):
                m.box_at(point((n-3)*.074, .783, 0), .074, 1.307, .031, snow if n%2 else (sky, berry, green, honey)[i])
    m.block(-.987, -.079, .83, .592, -.026, 1.448)
    for z in (-.254, -.684):
        arc = [point(1.579*cos(t), 1.862+1.432*sin(t), z) for t in np.linspace(0, pi, 25)]
        m.line([arc[0]-1.90*Y, *arc, arc[-1]-1.90*Y], .079, pine)
        for j in sides:
            m.block(j*1.579, z, .087, .088, -.04, 1.92, 11)
        if z > -.3:
            for i, a in enumerate(arc):
                if i%3 == 0:
                    m.bar(a, a-.43*Z, .043, green)
                m.bar(a-.14*X+.065*Y, a+.14*X-.065*Y, .139, leaf if i%2 else lime)
                if m.detail:
                    bloom(m, a+.105*Z, .142+.021*cos(i), pink if i%3 else berry)
            for j in sides:
                for k in range(10):
                    p = point(j*1.579+.077*sin(k*2), .156+k*.179, z)
                    m.bar(p-.115*Y, p+.118*Y, .133, leaf)
                    if k%2:
                        bloom(m, p+.109*Z, .112, berry)
    # A gilt bird rides the wind over the corner of the flat roof.
    v = point(1.117, h, -.842)
    m.lathe([(.168, 0), (.127, .19), (.039, .282), (.038, 1.432), (.093, 1.51), (.021, 1.693)], m.n, gold, v)
    m.block(v[0], v[2], .13, .13, h, h+1.54, 11)
    m.bar(v+.858*Y-.643*X, v+.858*Y+.643*X, .043, iron)
    with m.at(*v):
        m.plate([(-.487, 1.461), (-.277, 1.34), (-.096, 1.417), (.108, 1.619), (.268, 1.57),
                 (.414, 1.438), (.242, 1.452), (.136, 1.181), (-.124, 1.099), (-.418, 1.23)],
                [], -.031, .031, gold, back=True, edge=True)
    for i in range(3):
        p = point(.85+.16*cos(i*2.1), 0, .098+.33*sin(i*2.1))
        p[1] = m.land(p[0], p[2])-.027
        bunch(m, p, (berry, snow, pink)[i])
    for j in sides:
        m.bar(point(.989*j, 2.498, -.374), point(.989*j, 2.498, -.104), .051, gold)
        m.globe(point(.989*j, 2.197, -.104), .304, 5.61, 1.93, green)


def fit(old, new):
    if old.resolve() == new.resolve():
        raise ValueError('use a separate output folder')
    town = Street(old)
    sec = town.sec
    mesh = np.frombuffer(sec[b'MESH'], MESH).copy()
    vs, ts = [sec[b'VERT']], [sec[b'INDX']]
    nv, nt = len(vs[0])//VERTEX.itemsize, len(ts[0])//4
    lamps = []
    for key, build in zip(skyline, (flowers, market, prom, tide, square, central, park)):
        name = 'ups_'+key
        kind = town.head[3]+town.names.index(name)
        assert name in town.rows and (town.things['mesh'] == kind).sum() == 1
        row = mesh[kind]
        before = int(row['count'][0])//3
        row['base'] = nv
        row['flags'] = int(row['flags']) | 0x20000
        row['near'] = (23*M, 54*M, 0)
        shapes = []
        for stage in range(3):
            m = Front(town, key, stage)
            build(m)
            lamps.extend(m.lights)
            shapes.append(m.arrays())
        p = np.concatenate([s[0] for s in shapes])
        scale = max(abs(p).max()/32000., 1/16.)
        row['scale'] = scale
        row['c'] = (p.min(0)+p.max(0))/2
        row['r'] = np.linalg.norm(p-row['c'], axis=1).max()+2
        for j, data in enumerate(shapes):
            p, n, mat, ao, uv, tri = data
            if j < 2:
                ao[:] = lighten(p/M, n, tri, ao, reach=1.1, ground=False,
                                floor=.61, rays=18 if not j else 9)
            ao *= np.clip(1.+.084*n[:, 1], .87, 1.)
            if not (np.isfinite(n).all() and np.isfinite(p).all()):
                raise ValueError('bad surface in '+name)
            v, t, _ = Ready(data).finish(scale)
            used, remap = np.unique(t, return_inverse=True)
            row['first'][j], row['count'][j] = nt, t.size
            vs.append(v[used].tobytes())
            ts.append((remap.ravel()+(nv-int(row['base']))).astype('<u4').tobytes())
            nv += len(used)
            nt += t.size
        assert 18000 <= row['count'][0] <= 60000, (name, row['count'])
        print(name, before, '->', *(int(t)//3 for t in row['count']), flush=True)
    sec[b'MESH'] = mesh.tobytes()
    sec[b'VERT'], sec[b'INDX'] = b''.join(vs), b''.join(ts)
    sec[b'WALL'] += np.array(town.collision, bodies.WALL).tobytes()
    rows = np.concatenate((np.frombuffer(sec[b'HOLD'], holds.HOLD), np.array(town.grips, holds.HOLD)))
    x, z = ((rows['a']+rows['b'])[:, ::2]/8192).astype(int).T
    cells = x+128*z
    order = np.argsort(cells, kind='stable')
    sec[b'HOLD'] = rows[order].tobytes()
    sec[b'HCEL'] = np.searchsorted(cells[order], np.arange(129*129)).astype('<u4').tobytes()
    sec[b'LAMP'] += np.array(lamps, '<f4').tobytes()
    print('new walls, grips, lamps', len(town.collision), len(town.grips), len(lamps))
    new.mkdir(parents=True, exist_ok=True)
    addcar.save(str(new/'city.trc'), town.head, town.order, sec)


if __name__ == '__main__':
    fit(*map(Path, sys.argv[1:]))
