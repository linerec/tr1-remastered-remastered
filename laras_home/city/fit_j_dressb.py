"""run.py fit_j_dressb OLD NEW. Seven working fronts on the UPS routes."""
from math import cos, sin, pi, ceil
from pathlib import Path
import sys

import numba
import numpy as np

import addcar
import bodies
import holds
from kit import Kit, Ready, lighten, M, rgb
from pack import MESH, VERTEX
from fit_j_ups import Street, axis, yards, entries

X, Y, Z = np.eye(3)
both = (-1, 1)
names = 'brew mill post buoy high estate airer'.split()


def paint(r, g, b, kind='metal'):
    return kind, rgb(r, g, b)


iron = paint(51, 52, 50)
strap = paint(78, 76, 69)
tin = paint(159, 158, 143, 'alu')
bronze = paint(184, 126, 61)
brass = paint(235, 186, 90, 'gloss')
red = paint(167, 49, 37, 'gloss')
teal = paint(29, 104, 100, 'gloss')
cream = paint(245, 232, 207, 'boards')
oak = paint(177, 126, 84, 'boards')
pale = paint(223, 185, 139, 'boards')
dark = paint(80, 57, 45, 'wood')
ash = paint(196, 172, 142, 'boards')
hemp = paint(189, 151, 102, 'fabric')
linen = paint(234, 219, 185, 'fabric')
mail = paint(167, 46, 32, 'fabric')
blue = paint(49, 119, 162, 'gloss')
leaf = paint(55, 129, 52, 'gloss')
glass = paint(255, 222, 151, 'lamp')


class Front(Kit):
    # Model from the street with the ladder at the origin. Convert both
    # faces and solids through the same basis, reflecting z for the mesh.
    def __init__(self, town, key, level, seat=False):
        super().__init__(level == 0)
        self.town, self.key, self.level = town, key, level
        self.far = level == 2
        self.sides = (16, 9, 5)[level]
        self.name = 'ups_'+key+('_seat' if seat else '')

        def place(name):
            index = town.names.index(name)+town.head[3]
            row, = town.things[town.things['mesh'] == index]
            assert row['yaw'] == 0 and row['scale'] == 4096
            return row['p'].astype(float)

        if key in entries:
            yaw, reach = entries[key][:2]
        else:
            yaw, reach = yards[key][3], {'brew': 6.52, 'mill': 6}.get(key, 0)
        f = axis(yaw)
        self.axes = np.stack([np.cross(f, Y), Y, f])
        self.R = self.axes*[1, 1, -1]
        centre = place('ups_'+key)
        self.origin = centre+reach*M*f
        self.origin[1] = town.ground(*self.origin[::2])
        self.h = (centre[1]-self.origin[1])/M
        if seat:
            self.origin = place(self.name)
        self.o = (self.origin-place(self.name))/M*[1, 1, -1]

    def world(self, q):
        return self.origin+M*(np.asarray(q)@self.axes)

    def ground(self, x, z):
        return (self.town.ground(*self.world((x, 0, z))[::2])-self.origin[1])/M

    def solid(self, x, y, z, w, h, d, matter=10):
        if self.fine:
            # High strips narrower than 25 cm are trim to the physics reader.
            if w > d:
                a, b = [self.world((x, y+h/2, z+i*d/2)) for i in both]
                self.town.solid(a, b, w, h, matter)
            else:
                a, b = [self.world((x+i*w/2, y+h/2, z)) for i in both]
                self.town.solid(a, b, d, h, matter)

    def grip(self, a, b, w=.065):
        if self.fine:
            self.town.grip(self.world(a), self.world(b), holds.BEAM, w)

    def block(self, x, y, z, w, h, d, m, bevel=0, solid=False, ao=1):
        self.box(x-w/2, y-h/2, z-d/2, x+w/2, y+h/2, z+d/2, m, bevel=bevel, ao=ao)
        if solid:
            self.solid(x, y, z, w, h, d)

    def rod(self, a, b, r, m, cap=True):
        self.tube([a, b], r, m, self.sides, cap=cap)

    def rim(self, at, r, thick, m, a=X, b=Y, ratio=1):
        n = (24, 14, 8)[self.level]
        thin = self.fine and r < .14
        if thin:
            n = 16
        path = [at+r*(a*cos(t)+b*sin(t)*ratio) for t in np.linspace(0, 2*pi, n+1)]
        self.tube(path, thick, m, 5 if thin else (8, 5, 4)[self.level], closed=True)

    def wheel(self, x, y, z, r, m, spokes=8, tyre=.08):
        p = np.array([x, y, z])
        self.rim(p, r, tyre, m)
        for i in range(spokes//2):
            t = i*2*pi/spokes
            v = r*(cos(t)*X+sin(t)*Y)
            self.bars(p-v, p+v, tyre*1.5, m)
        self.rod(p-tyre*2*Z, p+tyre*2*Z, tyre*2.2, iron)
        if not self.far:
            self.rod(p+tyre*2*Z, p+tyre*2.6*Z, tyre*1.25, bronze)

    def stage(self, y, a, b, w, m, x=0, solid=True):
        count = ceil(w/.245) if self.fine else 1
        for i in range(count):
            self.block(x+w*((i+.5)/count-.5), y-.065, (a+b)/2, w/count-.006, .13, b-a,
                       (m, ash, oak, pale)[i%4] if self.fine else m, .007)
        if solid:
            self.solid(x, y-.065, (a+b)/2, w, .13, b-a)
        for j in both:
            self.block(x+j*(w/2-.073), y-.19, (a+b)/2, .14, .16, b-a, dark)

    def rail_edge(self, x, a, b, m):
        h = self.h
        for z in np.linspace(a, b, 1+ceil((b-a)/2.1)):
            self.block(x, h+.36, z, .061, 1.13, .061, m)
        for d in (.47, .92):
            self.rod((x, h+d, a), (x, h+d, b), .032, m)

    def top(self, m):
        h = self.h
        if self.key in ('high', 'estate', 'mill'):
            self.block(.33, h+.68, 0, .135, .145, .308, linen, .02)
        if self.key in ('mill', 'brew'):
            a = -.2 if self.key == 'mill' else -.72
            self.stage(h, a-4.12, a, 2.82, ash, solid=False)
            for j in both:
                x = j*1.27
                for z in (a-.15, a-3.97):
                    g = self.ground(x, z)-.08
                    self.block(x, (g+h-.14)/2, z, .165, h-.14-g, .165, m, .012)
                    self.bars((x, h-1.6, z), (x*.23, h-.18, z), .145, dark)
                self.block(x, h-.34, a-2.06, .22, .38, 4.12, dark)
        elif self.key in entries:
            a = -.72 if self.key == 'airer' else -.19
            self.stage(h, a-2.19, a, 1.96, oak, solid=False)
            for j in both:
                self.rail_edge(.92*j, a-2.19, a, m)
                self.bars((.79*j, h-2.4, -.32), (.79*j, h-.2, a-2.19), .13, m)
            b = 1.4-entries[self.key][1]
            beam = self.key == 'post'
            self.stage(h, b, a-2.19, .54 if beam else 1.19, ash, solid=False)
            if not beam:
                self.rail_edge(.55, b, a-2.19, m)
            if self.key != 'airer':
                self.block(-.81, h+.899, a, .28, .082, .28, linen, .018)

    def ladder(self, m, tread, inset=False):
        h = self.h
        for j in both:
            x = .325*j
            self.block(x, h/2+.38, -.027, .077, h+.8, .084, m, .013)
            for y in np.arange(h-.14, 0, -1.96):
                self.block(x, y, -.17, .067, .078, .34, iron)
        for i, y in enumerate(np.arange(h-.15, 0, -.28)):
            if self.far and i%2:
                continue
            if inset:
                for j in both:
                    self.block(.291*j, y, -.06, .046, .048, .20, iron)
            self.block(0, y, .015, .694, .053, .069, tread)
            if self.fine and i%3 != 1:
                self.block(.062*sin(i), y+.003, .051, .34+.09*cos(i), .037, .005, cream)

    def chair(self, m, cushion):
        self.block(0, -.071, 0, 1.54, .142, 1.22, iron, .023)
        self.block(0, .12, 0, 1.11, .24, .58, m, .03)
        self.block(0, .256, 0, 1.13, .045, .56, cushion, .021)
        for j in both:
            x = j*.77
            for z in (-.58, .58):
                self.rod((x, 0, z), (x, .77, z), .029, tin)
            self.rod((x, .77, -.61), (x, .77, .61), .043, m)
            self.block(.85*j, -.075, 0, .17, .105, .12, tin)
            for y in (.14, .46):
                self.block(x, y, 0, .05, .15, 1.17, m, .012)
            if self.key == 'airer':
                self.block(x, .598, 0, .06, .093, 1.17, red)
                for i in range(4):
                    self.block(x, .363, -.4+i*.267, .064, .69, .081, (teal, blue, red, cream)[i], .012)
                self.block(.646*j, .162, .586, .233, .341, .109, teal, .02)
                self.rod((.646*j, .158, .639), (.646*j, .158, .658), .085, brass)
        for i in range(5):
            self.block(0, -.021, .394+.047*i, 1.45, .065, .039, pale)


    def bag(self, x, y, z, size, cloth, solid=True):
        with self.at(x, y, z, scale=size):
            self.lathe([(.29, 0), (.37, .12), (.34, .44), (.27, .7),
                        (.087, .9), (.14, .99)], self.sides, cloth)
            if not self.far:
                self.lathe([(.108, .864), (.103, .917)], self.sides, hemp)
                self.lathe([(.355, .37), (.35, .42)], self.sides, linen)
        if solid:
            self.solid(x, y+.44*size, z, .64*size, .88*size, .64*size)

    def cask(self, x, y, z, size, timber):
        with self.at(x, y, z, roll=90, scale=size):
            self.lathe([(.355, -.63), (.42, -.34), (.444, 0), (.42, .34), (.355, .63)],
                       self.sides, timber)
            if not self.far:
                for a in (-.59, -.31, .31, .59):
                    r = .39 if abs(a) > .5 else .438
                    self.lathe([(r, a-.036), (r, a+.036)], self.sides, strap, cap=False)
                for j in both:
                    self.rod((0, j*.624, 0), (0, j*.64, 0), .307, pale)
            if self.fine:
                for a in np.linspace(0, pi, 10):
                    v = X*cos(a)+Z*sin(a)
                    self.line([r*v+b*Y for r, b in ((.36, -.61), (.423, -.34), (.446, 0),
                                                     (.423, .34), (.36, .61))], .01, dark)
        self.solid(x, y, z, 1.25*size, .88*size, .78*size)

    def guides(self, m, width):
        for j in both:
            x = j*.955
            g = self.ground(x, 0)-.08
            self.block(x, (g+self.h+2.58)/2, 0, width, self.h+2.58-g, width, m, .018)
            self.block(x, g+.25, 0, width+.09, .5, width+.09, iron, .014)
            for dx in (-.088, .1):
                self.rod((x+j*dx, .18, width*.51), (x+j*dx, self.h+2.47, width*.51), .022, tin)
            self.block(x, self.h-.24, -.46, .15, .19, 1, strap)
        self.block(0, self.h+2.52, 0, 2.27, .18, .19, m)

    def brew(self):
        h = self.h
        self.top(dark)
        self.guides(oak, .262)
        # The returning paddles are behind the occupied side of the hoist.
        self.block(0, (h-.51)/2, -1.84, 2.5, h-.35, .14, dark, solid=True)
        for j in both:
            self.block(j*1.27, h/2, -.51, .32, h, 1.48, oak, .023, True)
            self.block(j*1.27, h/2, .224, .19, h, .075, pale, .012)
            self.block(j*.76, (h-.32)/2, -1.33, .088, h-.32, .13, strap)
            self.block(j*1.06, h+1.21, 0, .37, 2.62, .31, oak, .02, True)
            self.block(j*.854, h+1.284, -.87, .344, 2.568, 1.43, dark, solid=True)
        for i, y in enumerate(np.linspace(.32, h-1.49, 6)):
            self.cask(0, y+.43, -1.24, .97, (oak, pale, oak)[i%3])
            self.block(0, y-.062, -1.25, 1.71, .124, .93, pale, .013, True)
            self.block(0, y-.055, -.776, 1.69, .154, .036, brass)
            if self.fine:
                for chip in range(8):
                    self.block(.209*chip-.747, y-.104+.028*sin(i+chip), -.754,
                               .052+.031*cos(i+2*chip), .043, .012, strap)
            for j in both:
                self.block(j*1.13, y+.11, -.42, .68, .229, 1.47, strap, .012)
                self.block(j*.546, y+.072, -1.23, .12, .15, .42, dark)
        self.wheel(0, h+3.47, .16, 1.44, pale, 12, .155)
        self.rim([0, h+3.47, .35], 1.413, .096, oak)
        self.rim([0, h+3.47, -.156], 1.413, .096, oak)
        self.rod((0, h+3.47, -.244), (0, h+3.47, -.185), 1.47, dark)
        self.rod((0, h+3.47, .61), (0, h+3.47, .72), .167, bronze)
        self.block(0, h+2.206, -.21, 2.82, .37, .46, dark, solid=True)
        self.rim([0, h+3.47, .16], 1.484, .077, iron)
        self.block(0, h+3.44, .39, 3.29, .295, .23, strap, .022, True)
        self.rod((0, h+3.47, .44), (0, h+3.47, .63), .239, iron)
        for j in both:
            self.block(1.56*j, h+1.76, .12, .23, 3.55, .44, dark)
            self.bars((j*1.56, h+.12, .12), (j*1.31, h-.64, -.61), .22, oak)
        arc = [(1.59*cos(a), h+3.47+1.59*sin(a), .12) for a in np.linspace(0, pi, 19)]
        self.line(arc, .39, dark, .185, up=Z)
        for i in range(2):
            x = 1.58+.255*i
            self.tube([(1.31, 1+i, -.17), (x, 1+i, -.17), (x+.1, 1.25+i, -.17),
                       (x+.1, h+3.23+i, -.17), (x, h+3.45+i, -.17),
                       (x-.56, h+3.72+i, -.17), (x-.56, h+4.27+i, -.17)], .098, bronze, self.sides)
            for y in np.arange(1.51+i, h+3, 2.55):
                self.rod((x+.1, y, -.17), (x+.1, y+.13, -.17), .134, strap)
        self.stage(h, -2.22, -.35, 1.83, oak, 2.31)
        self.rail_edge(3.16, -2.22, -.35, strap)
        self.cask(2.35, h+.414, -1.18, .94, pale)
        for z in (-2.13, -.46):
            self.bars((1.27, h-1.99, z), (3.07, h-.15, z), .18, dark)
            self.block(2.31, h+.91, z, 1.78, .065, .068, strap)
            self.grip((1.42, h+.91, z), (3.2, h+.91, z))

    def mill(self):
        h = self.h
        self.top(oak)
        self.ladder(strap, tin)
        for j in both:
            x = j*1.27
            self.block(x, .89, -.44, .72, 2.04, .85, 'brick_dark', .022, True)
            self.block(x, 1.79, -.44, .83, .18, .98, 'sandstone', .017, True)
            self.stage(2.18, -1.89, .04, 1.98, dark, x=j*1.57)
            self.block(j*1.57, 1.98, 0, 2.04, .29, .2, pale, .02)
            self.bars((x, .72, -.43), (j*2.44, 2, -.43), .16, oak)
            for a in (.65, 1.59, 2.47):
                self.block(j*a, 2.76, -.07, .117, 1.24, .126, ash)
            for y in (2.61, 3.32):
                self.block(j*1.56, y, -.07, 2.03, .106, .113, cream, .013)
            self.grip((j*.55, 3.37, -.07), (j*2.57, 3.37, -.07))
            self.bars((x, h-3.22, -4.14), (x, h-.27, -.55), .23, oak)
            self.block(x, h+1.63, -1.41, .17, 3.29, 2.57, cream, solid=True)
            for z in (-.115, -2.68):
                self.block(x, h+1.59, z, .225, 3.39, .237, pale, .019)
            self.bars((0, h+4.94, -1.36), (1.55*j, h+3.12, -1.36), 3.03, 'slate', .17, up=Y)
            self.bars((0, h+4.94, .14), (1.55*j, h+3.12, .14), .21, dark, .21)
        self.block(0, h+3.21, -1.36, 2.64, .22, 2.77, dark, solid=True)
        for i in range(9):
            self.block(0, h+3.35+i*.177, -.11, 2.62-.285*i, .184, .142, cream)
        for j in both:
            self.block(j*1.018, h+1.573, -.036, .782, 3.152, .151, ash, solid=True)
            for i in range(15 if not self.far else 1):
                self.board_face(j*1.018, h+.112+i*.209, .043, .765, .198,
                                (cream, linen, cream, pale)[i%4], 'plank_grey')
            self.block(j*.645, h+1.61, .059, .104, 3.215, .124, pale)
            self.block(j*1.395, h+1.61, .061, .102, 3.217, .156, pale)
        self.block(0, h+2.76, -.044, 1.236, .872, .123, dark, solid=True)
        self.block(0, h+2.76, .046, 1.133, .77, .07, 'glass')
        for a in (-.27, .27):
            self.block(a, h+2.76, .108, .054, .79, .052, cream)
        self.block(0, h+2.76, .107, 1.168, .046, .051, cream)
        self.block(0, h+2.305, .066, 1.31, .095, .29, pale)
        self.bars((.67, h+2.65, -.317), (.49, h+2.49, .94), .189, oak, caps=True)
        self.wheel(.51, h+2.29, .848, .241, bronze, 6, .054)
        # The lower chain hangs in the well. The top one ends above her head.
        self.rod((.57, 4.86, -.685), (.57, h-.12, -.685), .034, iron)
        self.tube([(.647, h+2.32, .832), (.647, h+.367, .832), (.647, h+.179, .67),
                   (.647, h+.179, .067)], .029, iron, self.sides)
        self.bag(0, 2.315, -.759, 1.38, hemp)
        self.rim([0, 3.805, -.68], .117, .029, bronze)
        self.bars((0, 3.909, -.68), (.57, 4.93, -.685), .036, hemp)
        for j in both:
            self.bars((0, 3.845, -.69), (.32*j, 2.955, -.416), .034, hemp)
        for i in range(12):
            self.solid(0, h+3.26+i*.148, -1.36, 2.94-.248*i, .193, 3.02)
        self.bag(.883, h, -.594, .95, hemp)
        for i in range(3):
            x, y = .927+.038*sin(i), 2.32+.528*i
            with self.at(x, y+.282, -.68, roll=90, scale=(.71, .862, .836)):
                self.bag(0, -.5, 0, 1, (hemp, linen, hemp)[i], False)
            self.solid(x, y+.276, -.68, .775, .538, .632)
        for j in both:
            self.bars((.57, 4.94, -.685), (.54+j*.852, 2.29, -.421), .043, hemp)
        self.block(.54, 2.275, -.687, 1.648, .081, .75, pale, solid=True)

    def post(self):
        h = self.h
        self.top(iron)
        self.ladder(strap, brass, True)
        self.block(0, .014, .325, 1.33, .152, 1.19, strap, .014)
        self.block(-.15, (h-2)/2, -1.485, 4.46, h-1.75, 2.13, 'stucco', .025, True)
        for i in range(10):
            self.block(-.15, h-1.87+i*.174, -1.49, 4.38-.415*i, .18, 2.12, 'stucco', solid=True)
        for j in both:
            self.bars((-.15, h-.11, -.32), (j*2.52-.15, h-2.08, -.32), .26, dark, .22)
            self.block(j*.77, h/2, -.346, .097, h, .144, dark)
        for i, y in enumerate((2.79, 7.37, 11.95, 16.53)):
            self.block(0, y+1.48, -.39, 2.15, 2.98, .103, dark, .018)
            for j in both:
                for n in range(5):
                    self.block(j*(.101+.197*n), y+1.39, -.315, .188, 2.78, .064,
                               (paint(156, 77, 56, 'boards'), paint(172, 88, 55, 'boards'),
                                paint(132, 64, 49, 'boards'))[(n+i)%3])
                for t in (.36, 2.42):
                    self.block(j*.692, y+t, -.26, .695, .088, .043, iron)
                x = j*1.085
                self.block(x, y-.077, -.111, 1.31, .154, .69, dark, .012, True)
                self.bars((j*1.6, y-.81, -.41), (j*1.6, y-.11, .19), .1, iron)
                for a in (.48, 1.07, 1.66):
                    self.block(j*a, y+.49, .19, .052, 1, .055, strap)
                for t in (.48, .96):
                    self.block(x, y+t, .19, 1.3, .059, .066, iron)
                self.grip((j*.435, y+.99, .19), (j*1.735, y+.99, .19))
        # The old words are on the splayed end of the sorting office.
        with self.at(-4.28, 0, -2.11, turn=10.6):
            self.block(0, 5.84, 0, 4.18, 11.88, .15, 'stucco')
            for i, word in enumerate(('KINGSMERE', 'POST', 'OFFICE')):
                self.letters(word, -.227, 9.44-1.34*i, .08, .88, paint(123, 60, 43, 'gloss'),
                             wide=3.19, deep=.012, lift=.006)
            self.block(1.96, 5.85, .08, .349, 11.86, .218, 'stucco')
        self.block(-2.355, 5.89, -1.526, .133, 11.89, 2.191, 'stucco')
        self.town_sign_wall()
        self.bars((.68, h-1.29, -1.29), (2.89, h-.45, .84), .27, oak, caps=True)
        self.wheel(2.47, h-1.02, .51, .34, strap, 6, .056)
        self.rod((2.57, h-1.05, .52), (2.57, 13.22, .52), .036, hemp)
        self.bag(2.57, 12.05, .52, 1.27, paint(202, 54, 32, 'boards'))

    def town_sign_wall(self):
        if self.fine:
            self.town.solid(self.world((-6.33, 11.78, -1.73)), self.world((-2.23, 11.78, -2.49)),
                            .15, 11.88, 10)

    def buoy(self):
        h = self.h
        self.top(oak)
        self.ladder(pale, cream)
        self.block(1.83, 6.564, -.324, .093, .547, .129, strap)
        for i in range(15):
            y = .54+.874*i
            for j in both:
                self.block(.327*j, y, .018, .084, .106, .066, hemp)
                self.pin(.327*j, y, .054, .021)
        for j in both:
            for z in (-.33, -1.64):
                x = j*(.77 if z > -1 else 1.032)
                g = self.ground(x, z)-.09
                self.rod((x, g, z), (x, h-.11, z), .09, oak)
                if z < -1:
                    self.solid(x, (h+g)/2, z, .17, h-g, .17)
        for i, y in enumerate(np.arange(1.21, h-1.3, 2.88)):
            if i:
                self.stage(y, -1.77, -.245, 2.262, ash)
            else:
                self.stage(y, -1.77, -1.07, 2.262, ash)
                for j in both:
                    self.stage(y, -1.07, -.245, .766, ash, j*.748)
            for j in both:
                self.bars((j*.77, y-.19, -.273), (j*1.032, y-.19, -1.74), .14, oak, .168)
                self.bars((j*.77, y-1.07, -.33), (j*.77, y-.18, -1.52), .096, oak)
            self.bars((-1.032, y-.17, -1.64), (1.032, y+2.69, -1.64), .081, dark)
            self.rod((-.84, y+1.27, -.33), (.84, y+1.27, -.33), .051, pale)
            for j in both:
                for dy in (-.16, 1.27):
                    self.rod((j*.77, y+dy-.068, -.33), (j*.77, y+dy+.068, -.33), .119, hemp)
        self.bars((.77, 6.44, -.33), (2.06, 6.82, -.33), .165, oak, caps=True)
        self.bars((.77, 5.86, -.33), (1.63, 6.7, -.33), .105, dark)
        self.wheel(1.83, 6.33, -.26, .221, pale, 6, .052)
        self.block(1.83, 4.39, -.235, .714, .56, .64, 'paintline', .024, True)
        for j in both:
            self.rod((1.83+j*.12, 6.36, -.26), (1.83+j*.042, 5.06, -.26), .021, hemp)
            self.line([(1.83, 5.1, -.26), (1.83+j*.24, 4.68, .112),
                       (1.83+j*.24, 4.09, .112), (1.83+j*.24, 4.09, -.565),
                       (1.83+j*.24, 4.68, -.565), (1.83, 5.1, -.26)], .037, hemp)


    def high(self):
        h = self.h
        self.top(teal)
        self.ladder(teal, bronze)
        # Narrow shop bay. The steps go up between the two flower boxes.
        for j in both:
            x = .86*j
            g = self.ground(x, -.21)-.055
            self.block(x, (g+h)/2, -.299, .872, h-g, .201, dark, .012, True)
            for i, y in enumerate((.42, 3.07, 5.43)):
                u = x+.046*sin(i*3+j)
                with self.at(u, y, -.141, roll=j*(.8+i*.54)):
                    self.block(0, .97, 0, .78, 1.94, .144, teal, .017)
                    self.block(0, .98, .073, .648, 1.69, .024, 'glass')
                    for a in (.54, 1, 1.46):
                        self.block(0, a, .104, .67, .049, .042, pale)
                    self.block(0, 1, .104, .046, 1.68, .042, pale)
                self.block(x, y+.035, .162, .89, .27, .398, teal, .011, True)
                self.block(x, y+.151, .162, .923, .057, .42, bronze)
                self.grip((x-.431, y+.18, .36), (x+.431, y+.18, .36))
            self.block(x, 2.74, .01, .9, .39, .39, dark, .018, True)
            self.letters('CUT' if j == 1 else 'KEYS', x, 2.645, .202, .212, brass,
                         deep=.014, lift=.009, wide=.75)
        self.block(1.45, 6.94, .61, 2.05, .112, .126, iron, .014)
        self.block(.52, 6.94, .295, .114, .125, .76, iron)
        self.grip((.45, 7, .61), (2.47, 7, .61))
        self.bars((.52, 6.14, 0), (1.55, 6.94, .61), .078, iron)
        self.rod((1.86, 6.94, .61), (1.86, 6.47, .61), .031, strap)
        self.rim([1.86, 5.96, .61], .495, .113, brass)
        self.rod((1.86, 5.52, .61), (1.86, 3.35, .61), .112, brass)
        for y in (5.38, 5.18, 4.12, 3.42):
            self.rod((1.86, y-.048, .61), (1.86, y+.048, .61), .16, bronze)
        for i, w in enumerate((.49, .29, .58)):
            self.block(1.86+w/2, 3.56+.202*i, .61, w, .157, .165, brass, .019)
        self.solid(1.86, 4.42, .61, .24, 2.15, .25, 11)
        self.solid(1.86, 5.96, .61, 1.034, 1.021, .25, 11)
        self.solid(2.15, 3.765, .61, .55, .565, .19, 11)

    def estate(self):
        h = self.h
        self.top(leaf)
        self.ladder(oak, pale)
        for j in both:
            for x in (.465, 1.31):
                g = self.ground(x*j, -.025)-.07
                self.block(x*j, (h+g)/2, -.025, .122, h-g, .134, ash, .009, True)
            for i, y in enumerate(np.arange(.29, h-.58, .64)):
                for s in both:
                    self.bars((.457*j, y+.314*(1-s), -.049*s),
                              (1.32*j, y+.314*(1+s), -.049*s), .041, pale)
            for y in (.41, 2.21, 4.24, 6.31):
                self.block(.892*j, y, -.078, .944, .075, .069, oak)
                self.grip((j*.46, y+.032, -.078), (j*1.32, y+.032, -.078))
        self.block(-.965, h+.263, .053, 1.077, 1.25, .829, pale, .022, True)
        for j in both:
            self.bars((-.965, h+1.36, .051), (-.965+.72*j, h+.833, .051), 1.15, teal, .117)
        for i in range(3):
            for y in (h+.097, h+.6):
                x = -1.27+.306*i
                self.rod((x, y, .461), (x, y, .505), .122, iron)
                self.block(x, y-.132, .505, .309, .061, .111, cream)
        self.block(-.965, h+.995, .087, .67, .212, .65, ash)
        self.block(-.965, h+1.146, .087, .385, .15, .65, ash)

    def airer(self):
        self.top(teal)
        self.guides(blue, .151)
        h = self.h
        self.wheel(0, h+2.97, .045, .926, tin, 24, .03)
        self.rim([0, h+2.97, .045], .986, .056, iron)
        self.block(0, h+2.97, -.091, 2.21, .099, .102, teal)
        for j in both:
            self.block(j*.955, h+2.69, 0, .108, .791, .117, blue)
            self.rod((j*1.066, .54, .067), (j*1.066, h+2.98, .067), .018, hemp)
        for i, y in enumerate(np.arange(3.17, h-1, 5.1)):
            j = (-1)**i
            self.block(.955*j, y, -.439, .11, .11, 1, teal)
            self.block(1.49*j, y, -.925, 3.01, .07, .077, cream)
            if i%3 != 0:
                self.bars((2.81*j, y, -.925), (3.92*j, y+.242, -.925), .047, linen)
                self.rag(3.324*j, y+.117, -.922, 1.076, 1.816, linen if i%2 else mail)
            self.block(.954*j, y-.517, .056, .187, .648, .087, cream)
            self.bars((.955*j, y-1.45, 0), (2.81*j, y, -.925), .068, blue)
            for k in range(3):
                x = j*(.536+.95*k)
                colour = (linen, mail, blue, teal)[(i+k)%4]
                self.rag(x, y, -.916, .912, 1.263+.47*sin(i+k), colour, .23*sin(k+i))
        self.wheel(-1.424, .926, .19, .413, tin, 16, .024)
        self.rim([-1.424, .926, .19], .413, .039, iron)
        self.rod((-1.424, .926, .064), (-1.424, .926, .287), .073, bronze)
        self.bars((-.954, 1.32, .076), (-1.424, .926, .068), .064, teal)
        self.bars((-.954, .558, .076), (-1.424, .926, .068), .064, teal)
        self.rod((-1.018, .946, .179), (-1.018, 3.17, .179), .017, hemp)

    def pin(self, x, y, z, r=.032):
        if self.fine:
            self.tube([(x, y, z), (x, y, z+.031)], r, tin, 6, cap=True)

    def board_face(self, x, y, z, w, h, material, page, vertical=False):
        if self.town.pages and self.fine:
            pages = 'canvas_folds jute coal plank_grey plank_dark linen rope tarpaulin'.split()
            col = 29+pages.index(page)
            xy = np.array([[0, 1], [1, 1], [1, 0], [0, 0]], float)
            if vertical:
                xy = xy[:, ::-1]
            uv = (np.clip(xy, .005, .995)+[col%7, col//7])*[1/7, -1]+[-8, 0]
            self.rect(x-w/2, y-h/2, x+w/2, y+h/2, z, 'poster', uv=uv, ao=.84)
        else:
            self.rect(x-w/2, y-h/2, x+w/2, y+h/2, z, material, ao=[.7, .75, .99, 1])

    def rag(self, x, y, z, w, h, m, bias=0):
        # Pleats draw in at the pegs. The loose hem blows out from the cord.
        a, b = np.meshgrid(np.linspace(0, 1, (10, 7, 3)[self.level]),
                           np.linspace(0, 1, 4 if self.fine else 3))
        u = a-.5
        q = np.stack([x+w*u+b*b*.068*sin(y), y-b*h*(1+bias*u)-.055*(1-4*u*u),
                      z+.039*np.cos(6*pi*a+y+b)+.072*b*b], -1)
        self.sheet(q, m, two=True, ao=.8+.17*b+.03*np.sin(6*pi*a))
        if self.fine:
            for dx in (-.35, .35):
                self.block(x+dx*w, y-.041, z, .034, .152, .065, pale)

    def crate(self, x, z, g, w=.69, h=.55, m=oak):
        self.block(x, g+h/2, z, w, h, .56, m, .012, True)
        for j in both:
            self.block(x+j*(w/2-.039), g+h/2, z, .075, h, .61, pale)
            self.block(x, g+h/2+j*(h/2-.031), z, w, .062, .617, dark)
        self.bars((x-w/2+.06, g+.06, z+.311), (x+w/2-.06, g+h-.06, z+.311),
                  .038, ash, .068, caps=True)
        for i in range(3):
            self.board_face(x, g+h*(i+.5)/3, z+.282, w-.146, h/3-.012, m, 'plank_grey')

    def pail(self, x, y, z, m=tin):
        self.lathe([(.126, 0), (.162, .295), (.178, .303), (.17, .324),
                    (.15, .324), (.14, .26)], self.sides, m, (x, y, z))
        self.rod((x, y+.257, z), (x, y+.266, z), .139, dark)
        self.solid(x, y+.16, z, .296, .32, .299, 11)
        if self.fine:
            self.tube([(x+.159*cos(a), y+.25, z+.18*sin(a)) for a in np.linspace(0, pi, 12)],
                      .011, strap, 6)

    def malt(self):
        copper = paint(87, 139, 116)
        h = self.h
        for j in both:
            for i, y in enumerate(np.linspace(.43, h-1.38, 6)):
                self.board_face(1.27*j, y+1.21, .264, .183, 2.1, oak, 'plank_dark', True)
                for d in (-.218, 0, .218):
                    self.pin(j*1.13+d, y, .321, .043)
                self.pin(j*.694, y-.16, -.75)
            for i in (range(3) if j > 0 else ()):
                x = 1.58+.255*(i%2)+.1
                y = h+1.26+i*.787
                self.rod((x, y, -.17), (x, y+.456, -.17), .104, copper)
            self.block(j*1.21, .37, .405, .291, .79, .54, strap, .031, True)
            self.bars((j*1.21, .58, .591), (j*1.21, 1.24, .135), .19, iron, .146)
            self.pin(j*1.21, .55, .678, .072)
        for i, (x, z) in enumerate(((-2.85, -.17), (-2.84, -1), (2.17, -.29))):
            g = self.ground(x, z)
            self.block(x, g+.044, z, 1, .14, .68, dark, solid=True)
            self.cask(x, g+.448, z, .758, (pale, oak, dark)[i])
        self.cask(-2.84, self.ground(-2.84, -.56)+1.004, -.56, .744, oak)
        for i in range(12):
            self.pin(1.422*cos(i*pi/6), h+3.47+1.422*sin(i*pi/6), .44, .045)
        # Copper receiver with pressure dial and return.
        x, z = -1.98, -.17
        y = self.ground(x, z)
        self.lathe([(.32, -.054), (.426, .32), (.426, 1.52), (.39, 1.64), (.299, 1.73),
                    (.123, 1.79)], self.sides, bronze, (x, y, z))
        self.solid(x, y+.881, z, .799, 1.8, .825, 11)
        for t in (.28, .94, 1.52):
            self.rod((x, y+t, z), (x, y+t+.066, z), .443, strap)
        self.tube([(x, y+1.76, z), (x, 4, z), (-1.85, 4.25, z), (-1.69, 4.34, z),
                   (-1.69, h+2.91, z), (-1.56, h+3.26, z), (-1.28, h+3.36, z)],
                  .102, bronze, self.sides)
        for t in (2.57, 3.76, 4.65, 8.28, 11.32, h+2.77):
            u = x if t < 4 else -1.69
            self.rod((u, t, z), (u, t+.103, z), .139, strap)
            self.block((u-1.3)/2, t+.05, z, -1.29-u, .073, .075, strap)
        self.rod((x, 2.09, z), (x, 2.09, .099), .17, iron)
        self.rod((x, 2.09, .099), (x, 2.09, .119), .135, cream)
        self.bars((x, 2.09, .132), (x+.056, 2.168, .132), .018, red)
        for j in both:
            self.block(j*1.257, h+1.236, .179, .247, 2.41, .19, oak)
            self.block(j*1.251, h+1.94, .187, .436, .212, .31, strap)

    def grain(self):
        h = self.h
        for j in both:
            if not self.far:
                for i in range(15):
                    y = h+.12+i*.214
                    self.block(1.36*j, y, -1.37, .054, .207, 2.55, (cream, ash, cream)[i%3])
                with self.at(1.396*j, h+1.67, -1.37, turn=90*j):
                    self.block(0, 0, 0, 1.05, 1.52, .084, dark)
                    self.block(0, 0, .041, .91, 1.39, .03, 'glass')
                    self.block(0, 0, .069, .053, 1.46, .051, tin)
                    for a in both:
                        self.block(0, .257*a, .074, .969, .048, .048, ash)
                for i in (range(9) if j > 0 else ()):
                    self.board_face(0, h+3.35+i*.177, -.036, 2.62-.285*i, .166,
                                    cream if i%3 else pale, 'plank_grey')
            self.block(1.27*j, .103, -.44, .84, .274, .974, 'granite', .017)
            for i in range(5):
                self.pin(j*(.67+.439*i), 1.98, .103, .046)
            self.bag(1.85*j, 2.18, -.55, .914 if j > 0 else .74, hemp)
            self.crate(1.92*j, -1.37, 2.18, .663, .61, ash)
        if self.fine:
            for i in range(23):
                self.rim([.57, 4.921+i*.267, -.685], .067, .019, bronze, ratio=1.91)
        # The short sack slide down the right-hand end of the loading bay.
        for i in range(6):
            y, z = .18+.325*i, -.677
            x = 4.11-.31*i
            self.block(x, y-.095, z, .31, .149, .856, dark, solid=True)
            self.bars((x+.155, y-.135, z), (x-.155, y+.19, z), .856, ash, .047)
        for j in both:
            self.bars((4.27, .098, -.677+.427*j), (2.37, 2.22, -.677+.427*j), .08, cream, .18, caps=True)
        self.pail(-1.88, self.ground(-1.88, -.45), -.45)
        self.crate(3.61, -1.317, self.ground(3.61, -1.317), .85, .406)
        self.bag(3.61, self.ground(3.61, -1.317)+.407, -1.317, .785, hemp)

    def letters_post(self):
        h = self.h
        for i, y in enumerate((2.79, 7.37, 11.95, 16.53)):
            for j in both:
                for a in (.36, 2.42):
                    for dx in (.43, .921):
                        self.pin(j*dx, y+a, -.237, .022)
                self.block(j*.147, y+1.38, -.224, .094, .364, .062, bronze, .018)
                for t in range(6):
                    self.block(j*(.46+.25*t), y-.127, .213, .074, .186, .142, strap)
                for t in range(6):
                    if self.fine:
                        w = .18+.109*cos(4*i+j+t*.72)
                        self.block(j*(1.98+.087*sin(t*3+i))-.144, y+.758+t*.131+.31*cos(i+j),
                                   -.412, w, .104, .046, paint(162+8*t, 93+7*t, 79+4*t, 'metal'))
        self.block(2.47, h-.764, .492, .121, .449, .18, iron)
        self.bag(2.06, 11.64, .479, .93, paint(189, 45, 32, 'boards'))
        self.rod((2.06, 12.48, .479), (2.57, 13.62, .52), .021, hemp)
        self.block(-1.104, .319, -.049, .879, .82, .698, dark, .024, True)
        for i in range(3):
            self.bag(-1.938 if i == 0 else -1.31+.418*(i-1), .729 if i else self.ground(-1.938, .017),
                     .017, (.68, .64, .537)[i], mail)
        for j in both:
            self.block(j*.548, .07, .367, .094, .048, 1.089, tin)
            self.pin(j*.548, .057, .923, .021)
        if self.fine:
            for i in range(13):
                self.block(0, .089, -.183+i*.08, 1, .01, .017, strap)

    def stone(self):
        # A crouching rain spout with the chisel still beside it.
        x, y, z = -.558, 1.21, -.542
        rock = 'paintline'
        self.block(x, y+.093, z, .421, .186, .551, rock, .023, True)
        self.lathe([(.206, .17), (.196, .43), (.127, .682)], 8, rock, (x, y, z))
        self.solid(x, y+.435, z, .373, .646, .461, 0)
        self.lathe([(.121, .462), (.191, .611), (.173, .743), (.107, .819)],
                   self.sides, rock, (x, y, z+.164))
        for j in both:
            self.bars((x+j*.167, y+.371, z+.014), (x+j*.242, y+.74, z-.21),
                      .128, rock, .144, caps=True)
            self.bars((x+j*.08, y+.576, z-.026), (x+j*.242, y+.74, z-.21),
                      .115, rock, .081, caps=True)
        self.block(x, y+.603, z+.342, .283, .094, .237, rock, .03)
        self.block(x, y+.529, z+.353, .216, .065, .177, iron)
        self.block(x, y+.479, z+.344, .246, .057, .162, rock, .014)
        for j in both:
            self.bars((x+j*.11, y+.693, z+.11), (x+j*.204, y+.887, z+.046), .094, rock, caps=True)
            self.block(x+j*.093, y+.68, z+.337, .063, .061, .042, iron, .014)
            self.bars((x+j*.032, y+.712, z+.365), (x+j*.189, y+.775, z+.354), .057, rock, .069)
            self.bars((x+j*.139, y+.478, z), (x+j*.153, y+.196, z+.32), .099, rock, .119)
            for i in range(3):
                self.block(x+j*(.093+i*.044), y+.193, z+.312, .041, .061, .172, rock)
            self.block(x+j*.097, y+.56, z+.442, .036, .054, .042, rock)
        self.pail(.56, 1.21, -.574)
        self.block(.537, 4.09+.231, -.569, .411, .462, .53, rock, .016, True)
        self.block(.58, 4.09+.613, -.59, .273, .302, .413, rock, .019, True)
        self.bars((.34, 1.89, -.556), (.569, 1.42, -.569), .035, oak)
        self.rag(-.56, 5.36, -.18, .61, 1.12, hemp, .67)
        self.rag(.56, 11.12, -.17, .61, 1.33, linen, -.54)
        self.pail(-.557, 6.97, -.59, dark)
        for i in range(11):
            self.block(-.703+i*.027, 1.314+.016*sin(i), -.246, .03, .046, .071, rock)
        if self.fine:
            for i in range(2):
                for j in both:
                    for v in (1.05, 2.48):
                        for k in (-1, 0, 1):
                            y = v+2.88*i+.046*k
                            self.rim([j*.77, y, -.33], .121, .024, hemp, X, Z)
                    self.bars((j*.77-.098, 1.173+i*2.88, -.243),
                              (j*.77+.101, .927+i*2.88, -.243), .037, hemp)

    def sprig(self, x, y, z, i, blooms=False):
        for a in range(3 if self.fine else 1):
            t = a*2.09+2.41*i
            u = np.array([cos(t), sin(t)*.7+.17, .54])
            v = .057*np.array([-sin(t), cos(t), .26])
            p = np.array([x, y, z])
            tip = p+.194*u
            tip[1] -= .061
            mid = p+.09*u+.034*Z
            for side in both:
                self.quads([[p, p+.094*u+side*v, tip, mid]],
                           leaf if a else paint(109, 153, 65, 'gloss'), two=True)
        if blooms:
            self.lathe([(.028, -.035), (.061, .021), (.029, .069)], 6,
                       (mail, linen, brass, red)[i%4], (x, y+.081, z+.074))

    def keys(self):
        for j in both:
            for k, y in enumerate((.42, 3.07, 5.43)):
                for i in range(8 if self.fine else 4):
                    x = .86*j+.313*sin(2.427*i)
                    self.sprig(x, y+.197+.09*cos(i+2*k), .247, i+k, i%2 == 0)
                for t in (1, 2):
                    self.pin(.86*j+.321*(-1)**t, y+.045, .367)
        self.rim([1.86, 5.96, .68], .488, .027, bronze)
        for t in range(3):
            self.rim([1.86+.228*cos(2.09*t+pi/2), 5.96+.228*sin(2.09*t+pi/2), .62],
                     .167, .057, brass)
        for i in range(3):
            self.rim([1.86, 6.568+i*.133, .617], .065, .021, bronze, ratio=1.39)
        g = self.ground(.952, .27)-.056
        self.block(.952, (.253+g)/2, .27, .787, .253-g, .489, teal, .018, True)
        self.block(.952, .586, .27, .8, .695, .494, dark, .015, True)
        self.block(.952, .932, .27, .85, .053, .536, pale, .012)
        for j in both:
            for i in range(4):
                x = j*(.579+.182*i)
                self.rim([x, 1.945, -.004], .064, .014, bronze)
                self.block(x, 1.772, -.005, .031, .248, .025, brass)
                self.block(x+.028, 1.691, -.005, .079, .042, .029, brass)
                self.block(x, 2.012, -.049, .046, .044, .147, strap)
        for i in range(3):
            y = 2.62+i*2.28
            self.bars((1.213, y, -.119), (1.213, y-.661, -2.09), .132, oak, .152)
            self.block(1.213, y-.164, -1.098, .18, .174, 1.991, teal)
            self.grip((1.213, y-.072, -.149), (1.213, y-.072, -2.041), .18)
        for j in both:
            self.block(.859*j, 7.512, -.023, 1.027, .169, .494, teal, .015, True)
        self.rim([1.142, 6.677, .601], .256, .032, iron)
        self.rim([1.546, 6.797, .601], .144, .029, bronze)
        for i in range(3):
            self.block(.952, .367+.219*i, .533, .727, .194, .038, teal, .011)
            self.block(.952, .367+.219*i, .567, .193, .066, .04, brass)
        for i in range(4):
            x = .698+i*.166
            self.block(x, 1.056, .346, .146, .205, .131, (iron, bronze, strap)[i%3], .016, True)
            self.rim([x, 1.164, .346], .055, .014, brass)

    def garden(self):
        for j in both:
            self.block(.877*j, .267, .07, .846, .602, .23, oak, .013, True)
            self.block(.877*j, .574, .07, .802, .043, .225, 'soil')
            self.bars((.536*j, 6.434, -.032), (.536*j, 7.223, -.942), .081, pale)
            self.block(.536*j, 7.223, -.516, .11, .102, 1.08, teal)
            for k in range(2):
                n = (39, 18, 9)[self.level]
                vine = []
                for i in range(n):
                    y = .49+i*6.57/n
                    x = j*(.684+.395*k+.138*sin(y*4.22+k*2))
                    vine.append((x, y, .102))
                    self.sprig(x, y, .117, k+i, i%7 == 2)
                    if self.fine and i%3 == 1:
                        self.tube([(x, y, .149), (x+.04*j, y-.114, .191),
                                   (x+.034*j, y-.246, .173)], [.01, .022, .007], leaf, 5)
                self.line(vine, .029, leaf)
        g = self.ground(-.97, .378)
        self.block(-.97, g+.332, .404, 1.022, .768, .656, 'concrete', .022, True)
        self.block(-.97, g+.74, .404, 1.067, .078, .692, strap, .017, True)
        self.block(-.97, g+.268, .739, .632, .402, .048, iron, .009)
        self.board_face(-.97, g+.27, .766, .566, .324, strap, 'coal')
        for x in (-1.21, -.733):
            self.block(x, g+.466, .784, .065, .132, .041, tin)
        self.pail(-.981, g+.78, .405, teal)
        for i in range(2):
            x = .796+.034*i
            y = self.ground(.796, .434)+.31*i
            self.block(x, y+.139, .434, .638, .33, .502, blue if i else teal, .014, True)
            for a in range(4):
                self.block(x-.23+a*.155, y+.159, .687, .109, .18, .014, iron)
            if i:
                for t in range(6):
                    self.lathe([(.066, 0), (.064, .137), (.031, .183), (.031, .231)],
                               self.sides, linen if t%3 else tin,
                               (x-.171+.175*(t%3), y+.305, .35+.17*(t//3)))
        self.block(-.977, self.h-.378, .549, 1.136, .077, .373, teal, .009, True)
        self.lathe([(.066, 0), (.107, .11), (.051, .214)], 12, tin,
                   (-1.261, self.h-.341, .641))
        self.rod((-1.261, self.h-.153, .641), (-1.261, self.h-.064, .641), .073, strap)
        self.block(-1.261, self.h-.107, .726, .041, .031, .077, bronze)
        if not self.far:
            for i in range(8):
                self.board_face(-.965, self.h-.288+.15*i, .468, 1.045, .141,
                                pale if i%2 else ash, 'plank_grey')
            for i in range(2):
                # Two birds in different stages of settling on the loft.
                x = -.98+.411*i
                y = self.h+1.44-.28*i
                self.lathe([(.064, -.061), (.126, .07), (.077, .169)], 12, tin, (x, y, .208))
                self.lathe([(.05, -.043), (.074, .036), (.037, .1)], 12, strap,
                           (x-.063, y+.177-i*.064, .24))
                self.bars((x+.036, y+.051, .16), (x+.231, y+.036, .111), .109, iron, .046)
                self.block(x-.14, y+.191-i*.064, .27, .094, .026, .028, bronze)

    def washing(self):
        for j in both:
            self.block(.953*j, 1.24, .126, .203, 2.54, .085, teal, .012)
            if self.fine:
                for t in range(17):
                    self.block(j*(.899+.049*sin(t*3)), .093+.14*t, .17, .028, .013, .005,
                               (tin, bronze, strap)[t%3])
            for i in range(5):
                # Child's painted sun, petals and stalk on each guide.
                x, y = j*.955, .417+i*.425
                self.rod((x, y, .168), (x, y, .18), .044, brass)
                for t in range(6):
                    a = t*pi/3+.19*i
                    self.bars((x, y, .174), (x+.093*cos(a), y+.085*sin(a), .174),
                              .022, (cream, red, blue)[i%3], .026)
        for j in both:
            g = self.ground(j*1.361, -.05)
            self.pail(j*1.361, g, -.05, blue if j == 1 else red)
            self.bars((1.36*j, g+.16, -.05), (1.53*j, g+.62, -.12), .041, oak)
            self.block(1.53*j, g+.612, -.12, .087, .135, .047, teal)
        self.crate(1.366, -.689, self.ground(1.366, -.689), .586, .384, ash)
        self.block(-1.147, .925, .072, .544, .076, .082, bronze)
        for i in range(3):
            self.rim([1.34, self.ground(1.366, -.689)+.415+.041*i, -.689],
                     .186, .024, hemp, X, Z)

    def goods(self):
        if self.key in ('airer', 'post', 'buoy'):
            z, d, w, h = {'post': (3.42, .86, 1.39, .78), 'buoy': (3.04, .93, 1.64, .82),
                          'airer': (3.29, .83, 1.35, .69)}[self.key]
            g = self.ground(0, z)
            if self.key == 'buoy':
                self.block(0, g+h/2-.03, z, w, h+.06, d, 'limestone', .031)
                for j in both:
                    self.block(j*.55, g+h, z, .045, .026, d+.02, strap)
                return
            laundry = self.key == 'airer'
            for j in both:
                for t in both:
                    p = [.483*j*w, g+.154, z+t*(d/2-.13)]
                    self.rod(p-.041*X, p+.041*X, .154, iron)
                    self.rod(p-.053*X, p+.053*X, .075, tin)
            self.block(0, g+.261, z, w, .082, d, dark, .01)
            for j in both:
                self.block(j*(w/2-.027), g+h/2+.15, z, .056, h-.3, d, teal if laundry else red)
                self.block(0, g+.35, z+j*(d/2-.018), w, .148, .044, oak)
            for i in range(3):
                for n in range(2):
                    x = (i-1)*.41
                    self.block(x, g+.392+n*.183, z, .38, .18, d-.14,
                               (linen, mail if not laundry else blue, hemp)[(i+n)%3], .036)
                    self.block(x, g+.396+n*.183, z, .032, .182, d-.127, cream)

    def light(self, x, y, z, back):
        self.block(x, y+.282, (z+back)/2, .074, .065, z-back+.08, iron)
        self.rod((x, y+.137, z), (x, y+.293, z), .036, bronze)
        self.lathe([(.172, .092), (.176, .116), (.063, .184)], self.sides, strap, (x, y, z))
        self.lathe([(.081, -.126), (.124, -.051), (.112, .104)], self.sides, glass, (x, y, z))
        if self.fine:
            self.town.lights.append((*self.world((x, y, z)), int(6.7*M)+.5, 1, .617, .287, 1.19))

    def build(self):
        if self.name.endswith('_seat'):
            if self.key == 'airer':
                self.chair(teal, linen)
            else:
                self.chair(oak, hemp)
            return
        getattr(self, self.key)()
        self.goods()
        {'brew': self.malt, 'mill': self.grain, 'post': self.letters_post, 'buoy': self.stone,
         'high': self.keys, 'estate': self.garden, 'airer': self.washing}[self.key]()
        a, b = {
            'brew': ((1.25, 2.93, .64, .21), (-1.13, self.h+2.62, .916, .06)),
            'mill': ((-1.28, 3.41, .38, -.3), (1.12, self.h+2.56, .83, -.12)),
            'post': ((-1.51, 4.41, .36, -.37), (1.45, 15.16, .33, -.37)),
            'buoy': ((-.79, 2.63, .184, -.33), (.78, 7.35, .423, -.33)),
            'high': ((.858, 2.38, .628, .046), None),
            'estate': ((-1.3, 2.21, .405, 0), None),
            'airer': ((.953, 2.48, .472, 0), (-.95, self.h+1.46, .471, 0))
        }[self.key]
        self.light(*a)
        if b:
            self.light(*b)
        if self.key == 'brew':
            self.light(-1.12, 8.51, .677, .159)
        elif self.key == 'high':
            self.light(2.331, 6.641, .89, .58)
        elif self.key == 'estate':
            self.light(-1.377, self.h+.612, .67, .349)
        elif self.key == 'airer':
            self.light(.961, 23.185, .529, 0)


def fit(old, new):
    if old.resolve() == new.resolve():
        raise ValueError('separate output folder required')
    k = Street(old)
    k.lights = []
    numba.set_num_threads(min(4, numba.get_num_threads()))
    try:
        with (old/'street.tex').open('rb') as f:
            k.pages = int.from_bytes(f.read(12)[8:12], 'little') >= 177
    except (FileNotFoundError, PermissionError):
        k.pages = False
    print('street pictures', k.pages, flush=True)
    sec = k.sec
    mesh = np.frombuffer(sec[b'MESH'], MESH).copy()
    vs, ix = [sec[b'VERT']], [sec[b'INDX']]
    nv, ni = len(vs[0])//VERTEX.itemsize, len(ix[0])//4
    total = np.zeros(3, int)
    before = 0
    for key in names:
        near = 0
        for seat in ([False, True] if key in ('airer', 'brew') else [False]):
            models = []
            for level in range(3):
                m = Front(k, key, level, seat)
                m.build()
                models.append(m)
            row = mesh[k.head[3]+k.names.index(m.name)]
            before += int(row['count'][0])//3
            row['base'] = nv
            row['flags'] = int(row['flags']) | 0x20000
            scale = max(1/16, max(np.abs(m.arrays()[0]).max() for m in models)/32000)
            row['scale'] = scale
            for lod, m in enumerate(models):
                p, n, mat, ao, uv, tri = m.arrays()
                if lod < 2:
                    ao = lighten(p/M, n, tri, ao, 1.65, False, 18 if lod == 0 else 8, floor=.42)
                v, t, _ = Ready((p, n, mat, ao, uv, tri)).finish(scale)
                used, back = np.unique(t, return_inverse=True)
                v = v[used]
                idx = (back.ravel()+nv-int(row['base'])).astype('<u4')
                if not lod:
                    p = v['p'].astype(float)*scale
                    row['c'] = (p.max(0)+p.min(0))/2
                    row['r'] = np.linalg.norm(np.ptp(p, axis=0))/2
                    row['near'] = (26*M+row['r'], 64*M+row['r'], 0)
                row['first'][lod], row['count'][lod] = ni, len(idx)
                vs.append(v.tobytes())
                ix.append(idx.tobytes())
                nv, ni = nv+len(v), ni+len(idx)
            print(m.name, row['count']//3, flush=True)
            total += row['count']//3
            near += int(row['count'][0])//3
        assert 6000 <= near <= 20000, (key, near)
    sec[b'MESH'] = mesh.tobytes()
    sec[b'VERT'], sec[b'INDX'] = b''.join(vs), b''.join(ix)
    sec[b'LAMP'] += np.array(k.lights, '<f4').tobytes()
    sec[b'WALL'] += np.array(k.collision, bodies.WALL).tobytes()
    # Secondary grips keep saved HOLD numbers and the two lift bindings intact.
    rows = np.array(k.grips, holds.HOLD)
    if b'WGRP' in sec:
        rows = np.concatenate((np.frombuffer(sec[b'WGRP'], holds.HOLD), rows))
    else:
        k.order.extend([(b'WGRP', 48), (b'WGCL', 4)])
    x, z = ((rows['a']+rows['b'])[:, ::2]/8192).astype(int).T
    cell = 128*z+x
    order = np.argsort(cell, kind='stable')
    sec[b'WGRP'] = rows[order].tobytes()
    sec[b'WGCL'] = np.searchsorted(cell[order], np.arange(128*128+1)).astype('<u4').tobytes()
    new.mkdir(parents=True, exist_ok=True)
    addcar.save(str(new/'city.trc'), k.head, k.order, sec)
    print('near before', before, 'after by level', total, 'walls', len(k.collision),
          'beams', len(k.grips), 'lamps', len(k.lights))


if __name__ == '__main__':
    fit(*map(Path, sys.argv[1:]))
