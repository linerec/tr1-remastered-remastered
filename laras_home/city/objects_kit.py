"""Small workshops, in metres. Front is +z. Keep the load-bearing shapes at both distances."""
from math import cos, sin, pi
from kit import Kit, rgb
import numpy as np


def paint(r, g, b, surface='gloss'):
    return surface, rgb(r, g, b)


iron = paint(51, 57, 56)
black = paint(31, 31, 33)
chalk = paint(221, 218, 201)
red = paint(160, 47, 32)
gold = paint(214, 156, 42)
blue = paint(45, 81, 110)
green = paint(33, 80, 64)
zinc = paint(133, 141, 141)
clay = paint(158, 87, 60)
oak, stone, rubber = 'wood', 'limestone', 'rubber'
pair = (-1, 1)
uv = [(0, 0), (1, 0), (1, 1), (0, 1)]


class Shop(Kit):
    def __init__(self, fine, style, photos):
        super().__init__(fine, 228+style)
        self.s = style
        self.trim = (green, blue)[style]
        self.body = (red, gold)[style]
        self.wood = (oak, 'planks')[style]
        self.photos = photos
        self.parts_body = []
        self.matter = 'steel'

    def solid(self, x, y, z, w, h, d, round_=False):
        self.parts_body.append((x, y, z, w, h, d, round_))

    def block(self, x, y, z, w, h, d, m, bevel=0, ao=1):
        self.box(x-w/2, y, z-d/2, x+w/2, y+h, z+d/2, m, bevel=bevel, ao=ao)

    def drum(self, x, y, z, r, h, m, top=None, n=12):
        self.lathe([(r, 0), (r if top is None else top, h)], n if self.fine else 6, m, (x, y, z))

    def ball(self, x, y, z, r, m, h=None):
        h = h or r
        self.lathe([(r*cos(a), h*sin(a)) for a in np.linspace(-pi/2, pi/2, 6 if self.fine else 4)],
                   8 if self.fine else 5, m, (x, y, z))

    def rod(self, a, b, w, m, d=None):
        self.bars(a, b, w, m, d=d, caps=self.fine)

    def sign(self, word, x, y, z, h, m=chalk):
        if self.fine:
            self.letters(word, x, y, z, h, m, deep=0, lift=.003, backs=False)

    def feet(self, w, d, h, m, thick=.06, y=-.035):
        for a in pair:
            for b in pair:
                self.block(a*w/2, y, b*d/2, thick, h-y, thick, m)

    def foliage(self, x, y, z, w, h, key='shrub_2', bloom=False):
        # No alpha image required for a solid crown. Cutouts have depth in three directions.
        if key in self.photos:
            for i in range(3 if not self.fine else 5):
                with self.at(x, y, z, turn=i*111, tilt=(i%3-1)*8):
                    p = w*(.5-.025*i)
                    self.quads([[(-p, 0, 0), (p, 0, 0), (p, h, 0), (-p, h, 0)]],
                               self.photos[key], uv=[uv], two=True, ao=[.55, .55, 1, 1])
        else:
            for i in range(5 if self.fine else 1):
                r = w*(.34 if i and self.fine else .48)
                a = 2.4*i
                dx, dz = (.24*w*cos(a), .24*w*sin(a)) if i else (0, 0)
                self.ball(x+dx, y+h*(.43 if i else .5), z+dz, r, (green, paint(69, 96, 43), paint(96, 114, 54))[i%3], h*(.37 if i else .5))
                if self.fine and bloom:
                    self.ball(x+dx, y+h*(.76+.16*cos(a)), z+dz, .042, (red, chalk, gold)[i%3])

    def wheel(self, x, y, z, r, width, m=zinc):
        with self.at(x, y, z, roll=90):
            if self.fine:
                self.lathe([(r*.55, -width*.5), (r*.91, -width*.5), (r, -width*.37),
                            (r, width*.37), (r*.91, width*.5), (r*.55, width*.5)], 14, rubber)
                self.drum(0, -width*.53, 0, r*.55, width*1.06, m)
                self.drum(0, -width*.57, 0, r*.23, width*1.14, iron)
            else:
                self.drum(0, -width/2, 0, r, width, rubber)

    def railings(self, w, h, z, y=0, m=iron, points=False):
        for a in pair:
            self.block(a*w/2, y-.02, z, .065, h+.09, .065, m, .006)
        for b in (.13, h-.09):
            self.block(0, y+b, z, w, .042, .052, m)
        n = int(w/.125) if self.fine else 6
        for i in range(1, n):
            x = w*(i/n-.5)
            self.block(x, y+.1, z, .022, h-.1, .022, m)
            if self.fine and points:
                self.drum(x, y+h-.025, z, .034, .102, m, .002, 4)

