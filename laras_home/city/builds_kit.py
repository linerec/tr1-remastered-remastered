"""Street buildings, in metres. An occupied box records its footprint in the same frame."""
import math
import numpy as np
import kit
from kit import rgb

M = kit.M
INK = 'gloss', rgb(29, 49, 57)
MILK = 'gloss', rgb(242, 231, 200)
RED = 'gloss', rgb(159, 39, 36)
JADE = 'gloss', rgb(32, 88, 77)
GOLD = 'gloss', rgb(242, 182, 59)
BLUE = 'gloss', rgb(46, 94, 148)
LIT = 'lamp', rgb(255, 219, 151)
DARK = 'gloss', rgb(38, 34, 32)
IRON = 'plating', rgb(51, 72, 72)
PALE = 'plating', rgb(197, 202, 187)
OAK = 'boards', rgb(138, 94, 58)
UV = [(0, 1), (1, 1), (1, 0), (0, 0)]


class Works(kit.Kit):
    def __init__(self, town, fine):
        super().__init__(fine, 1886)
        self.town = town

    def local(self, x, y, z):
        return np.asarray((x, y, z)) @ self.R + self.o

    def ground(self, x, z):
        return self.town.ground(*self.local(x, 0, z)[[0, 2]]) - self.o[1]

    def body(self, x0, y0, z0, x1, y1, z1, kind='prism'):
        if self.fine:
            p = np.array([self.local(x, y, z) for x,y,z in
                          [(x0,y0,z0),(x1,y0,z0),(x1,y1,z1),(x0,y1,z1)]])
            self.town.body(p, kind)

    def solid(self, x0, y0, z0, x1, y1, z1, mat, kind='prism', **kw):
        self.box(x0, y0, z0, x1, y1, z1, mat, **kw)
        self.body(x0, y0, z0, x1, y1, z1, kind)

    def name(self, text, x, y, z, width, height, base=JADE, ink=MILK):
        self.box(x-width/2, y, z-.08, x+width/2, y+height, z, base)
        if self.fine:
            self.letters(text, x, y+.21*height, z, .58*height, ink, wide=width*.92, deep=.009, lift=.009)

    def bulb(self, x, y, z, r=6., power=1.):
        if self.fine:
            self.town.light(self.local(x,y,z), r, power)

    def stripe(self, a, b, width, mat, lift=.055):
        a,b = np.asarray(a),np.asarray(b)
        d = b-a
        n = np.array([-d[1],d[0]])*(width*.5/np.linalg.norm(d))
        p = [(x,self.ground(x,z)+lift,z) for x,z in [a-n,a+n,b+n,b-n]]
        self.poly(p, mat)

    def bench(self):
        for x in (-.77,.77):
            self.box(x-.07,-.15,-.17,x+.07,.42,.17,IRON)
            self.box(x-.045,.4,-.22,x+.045,.91,-.16,IRON)
        for i in range(4):
            self.box(-1,.4,-.22+i*.12,1,.46,-.115+i*.12,OAK)
        for y in (.56,.73):
            self.box(-1,y,-.16,1,y+.14,-.11,OAK)
        self.body(-1,0,-.21,1,.46,.25,'tread')

    def railings(self, a, b, z, h=1.5):
        self.solid(a,-.24,z-.11,b,.23,z+.11,'brick_blue','wall')
        for y in (.33,h-.12):
            self.box(a,y,z-.045,b,y+.055,z+.045,IRON)
        xs=np.linspace(a,b,1+int((b-a)/(.155 if self.fine else 1.5)))
        self.boxes([(x-.018,.2,z-.018,x+.018,h,z+.018) for x in xs],IRON,'d')
        self.body(a,.22,z-.04,b,h,z+.04,'wall')

    def pole(self, x, z, h, r=.055, mat=IRON):
        self.tube([(x,-.12,z),(x,h,z)],r,mat,8 if self.fine else 4)
        self.body(x-r, -.12, z-r, x+r, h, z+r,'wall')
