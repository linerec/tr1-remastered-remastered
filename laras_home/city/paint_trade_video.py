"""Victory Video (places_trade.py): boxes of films nobody ever made, their posters, and what Kelvin has written on cards.

FILMS holds the shop's stock: key, title, what it says under it, genre, certificate, letters, a picture. The same words stand in
src/city_rooms_trade_video.cpp, where Lara reads the backs."""
import math
from random import Random

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from room_paint import Pen, arr, cloud, font, mixc, periodic, picture, tile

UP = 4                                                        # everything is drawn so much larger, and then made small
W, H = 98, 176
BLACK, WHITE = (12, 11, 14), (246, 244, 238)


class Art:
    """A canvas 1 wide and t high, whatever its dots."""

    def __init__(self, w, h, seed=1):
        self.k = w*UP
        self.t = h/w
        self.im = Image.new('RGB', (w*UP, h*UP))
        self.d = ImageDraw.Draw(self.im)
        self.r = Random(seed)

    def sky(self, *stops, y0=0., y1=None):
        """Colours from the top down."""
        y1 = self.t if y1 is None else y1
        a, b = int(y0*self.k), int(y1*self.k)
        n = max(1, b-a)
        s = np.linspace(0, len(stops)-1.0001, n)
        c = np.array(stops, float)
        i = s.astype(int)
        q = c[i]*(1-(s-i))[:, None]+c[i+1]*(s-i)[:, None] if len(stops) > 1 else np.tile(c[0], (n, 1))
        self.im.paste(arr(np.repeat(q[:, None], self.im.width, 1)), (0, a))
        return self

    def poly(self, pts, c):
        self.d.polygon([(x*self.k, y*self.k) for x, y in pts], fill=c)

    def box(self, x0, y0, x1, y1, c, r=0.):
        if r:
            self.d.rounded_rectangle([x0*self.k, y0*self.k, x1*self.k, y1*self.k], r*self.k, fill=c)
        else:
            self.d.rectangle([x0*self.k, y0*self.k, x1*self.k, y1*self.k], fill=c)

    def disc(self, x, y, r, c, ry=None):
        ry = r if ry is None else ry
        self.d.ellipse([(x-r)*self.k, (y-ry)*self.k, (x+r)*self.k, (y+ry)*self.k], fill=c)

    def arc(self, x, y, r, a, b, c, w=.02, ry=None):
        ry = r if ry is None else ry
        self.d.arc([(x-r)*self.k, (y-ry)*self.k, (x+r)*self.k, (y+ry)*self.k], a, b, fill=c, width=max(1, int(w*self.k)))

    def line(self, pts, c, w=.02):
        self.d.line([(x*self.k, y*self.k) for x, y in pts], fill=c, width=max(1, int(w*self.k)), joint='curve')

    def beams(self, x, y, c, n=14, a0=0., much=.5):
        """Rays from a point."""
        lay = Image.new('L', self.im.size)
        d = ImageDraw.Draw(lay)
        for i in range(n):
            a = a0+math.tau*i/n
            b = a+math.tau/n*.5
            d.polygon([(x*self.k, y*self.k), ((x+4*math.cos(a))*self.k, (y+4*math.sin(a))*self.k), ((x+4*math.cos(b))*self.k, (y+4*math.sin(b))*self.k)], fill=int(255*much))
        self.im.paste(Image.new('RGB', self.im.size, c), (0, 0), lay)
        self.d = ImageDraw.Draw(self.im)

    def glow(self, x, y, r, c, much=.8):
        n = self.im.size
        yy, xx = np.mgrid[0:n[1]:4, 0:n[0]:4]
        g = np.exp(-(((xx/self.k-x)**2+(yy/self.k-y)**2)/(r*r)))*255*much
        lay = Image.fromarray(g.astype(np.uint8)).resize(n, Image.BILINEAR)
        self.im.paste(Image.new('RGB', n, c), (0, 0), lay)
        self.d = ImageDraw.Draw(self.im)

    def words(self, text, x0, y0, x1, y1, face='poster', c=WHITE, shade=None, align='centre', lean=0., edge=None):
        size = 400*self.k/392
        bw, bh = (x1-x0)*self.k, (y1-y0)*self.k
        while size > 6:
            f = font(face, size)
            b = self.d.multiline_textbbox((0, 0), text, font=f, spacing=size*.02, align='center')
            if b[2]-b[0] <= bw and b[3]-b[1] <= bh:
                break
            size *= .94
        lay = Image.new('L', self.im.size)
        d = ImageDraw.Draw(lay)
        x = {'left': x0*self.k, 'right': x1*self.k-(b[2]-b[0])}.get(align, ((x0+x1)*self.k-(b[2]-b[0]))/2)-b[0]
        y = ((y0+y1)*self.k-(b[3]-b[1]))/2-b[1]
        d.multiline_text((x, y), text, font=f, fill=255, spacing=size*.02, align='left' if align == 'left' else 'center')
        if lean:
            lay = lay.rotate(lean, center=((x0+x1)/2*self.k, (y0+y1)/2*self.k), resample=Image.BICUBIC)
        if edge:
            e = max(3, int(size*.10) | 1)
            self.im.paste(Image.new('RGB', self.im.size, edge), (0, 0), lay.filter(ImageFilter.MaxFilter(min(e, 15))))
        if shade:
            o = max(2, int(size*.06))
            self.im.paste(Image.new('RGB', self.im.size, shade), (o, o), lay)
        self.im.paste(c if isinstance(c, Image.Image) else Image.new('RGB', self.im.size, c), (0, 0), lay)
        self.d = ImageDraw.Draw(self.im)

    def grain(self, much=.10, seed=2):
        g = np.random.default_rng(seed)
        a = np.asarray(self.im, np.float32)
        self.im = arr(a*(1-much/2+much*cloud(self.im.width, self.im.height, g, 6, 4)[..., None]))
        self.d = ImageDraw.Draw(self.im)

    # small actors, in black or any colour: x y the middle of their feet, s their height
    def man(self, x, y, s, c, hat=0, arms=0., wide=1., legs=.16):
        w = s*.13*wide
        for q in (-1, 1):
            self.line([(x+q*w*.35, y-s*.46), (x+q*s*legs, y)], c, s*.075)
        self.poly([(x-w, y-s*.80), (x+w, y-s*.80), (x+w*.72, y-s*.42), (x-w*.72, y-s*.42)], c)
        for q in (-1, 1):
            a = math.radians(70-arms*110)
            sx, sy = x+q*w*.9, y-s*.77
            self.line([(sx, sy), (sx+q*s*.18*math.cos(a), sy+s*.18*math.sin(a)), (sx+q*s*.30*math.cos(a), sy+s*.34*math.sin(a))], c, s*.055)
        self.disc(x, y-s*.90, s*.075, c, s*.088)
        if hat == 1:                                           # flat
            self.box(x-s*.11, y-s*.985, x+s*.11, y-s*.95, c)
            self.box(x-s*.07, y-s*1.03, x+s*.07, y-s*.96, c)
        if hat == 2:                                           # a nun's veil
            self.poly([(x-s*.10, y-s*.98), (x+s*.10, y-s*.98), (x+s*.17, y-s*.62), (x-s*.17, y-s*.62)], c)
            self.disc(x, y-s*.96, s*.10, c)
        if hat == 3:                                           # pointed: whoever has the birthday
            self.poly([(x-s*.07, y-s*.97), (x+s*.07, y-s*.97), (x, y-s*1.16)], c)

    def copter(self, x, y, s, c, blade=WHITE):
        self.disc(x, y, s*.30, c, s*.17)
        self.poly([(x+s*.12, y-s*.10), (x+s*.92, y-s*.13), (x+s*.92, y-s*.06), (x+s*.12, y+s*.09)], c)
        self.poly([(x+s*.86, y-s*.08), (x+s*.98, y-s*.30), (x+s*1.02, y-s*.30), (x+s*.96, y-s*.02)], c)
        self.box(x-s*.03, y-s*.27, x+s*.03, y-s*.12, c)
        self.box(x-s*.72, y-s*.285, x+s*.72, y-s*.262, c)
        for q in (-.15, .13):
            self.line([(x+s*q, y+s*.12), (x+s*q, y+s*.24)], c, s*.025)
        self.line([(x-s*.32, y+s*.245), (x+s*.28, y+s*.245)], c, s*.03)
        self.disc(x-s*.13, y-s*.02, s*.12, blade, s*.085)

    def gull(self, x, y, s, c):
        self.line([(x-s, y-s*.25), (x-s*.45, y-s*.45), (x, y), (x+s*.45, y-s*.45), (x+s, y-s*.25)], c, s*.13)

    def house(self, x, y, w, h, c, lit=(255, 214, 110), rows=2, cols=2, roof=.45):
        self.box(x, y-h, x+w, y, c)
        self.poly([(x-w*.06, y-h), (x+w*1.06, y-h), (x+w/2, y-h-w*roof)], c)
        for i in range(cols):
            for j in range(rows):
                if self.r.random() < .7:
                    self.box(x+w*(i+.28)/cols, y-h+h*(j+.22)/rows, x+w*(i+.72)/cols, y-h+h*(j+.68)/rows, lit)


FILMS = {}


def film(key, title, tag, genre, cert, mins, face='poster', ink=WHITE, edge=None, shade=None, at=(.06, .10, .94, .50), low=1.36, tagc=WHITE, tagf='gillr', lean=0.):
    """The picture is drawn by the function under it; title, tag and small print come on top of it."""
    def keep(f):
        FILMS[key] = dict(title=title, tag=tag, genre=genre, cert=cert, mins=mins, art=f, face=face, ink=ink, edge=edge, shade=shade, at=at, low=low, tagc=tagc, tagf=tagf, lean=lean)
        picture('vv_'+key, W, H)(lambda p, k=key: p.take(sleeve(k, W, H)))
        return f
    return keep


CERT = {'U': (30, 130, 60), 'PG': (222, 178, 30), '12': (206, 90, 30), '15': (190, 40, 90), '18': (180, 20, 24), 'E': (70, 80, 96)}


def sleeve(key, w, h, poster=False, clean=False):
    q = FILMS[key]
    a = Art(w, h, sum(map(ord, key)))
    q['art'](a)
    if not clean:
        a.grain(.12, len(key))
    x0, y0, x1, y1 = q['at']
    a.words(q['title'], x0, y0, x1, y1, q['face'], q['ink'], q['shade'], lean=q['lean'], edge=q['edge'])
    low = min(q['low'], a.t-(.36 if '\n' in q['tag'] else .30)) if poster else q['low']
    a.words(q['tag'], .07, low, .93, low+(.10 if '\n' not in q['tag'] else .17), q['tagf'], q['tagc'])
    y = a.t-.17
    if poster:
        for j in range(3):                                     # who did it, in the narrow letters such names are printed in
            x = .10+.03*j
            while x < .90-.03*j:
                l = a.r.uniform(.02, .07)
                a.box(x, y+.02+j*.034, min(x+l, .9-.03*j), y+.036+j*.034, mixc(q['tagc'], (90, 90, 90), .3))
                x += l+.012
    else:
        a.box(0, y, 1, a.t, BLACK)
        for j in range(2):
            x = .05
            while x < .66:
                l = a.r.uniform(.02, .07)
                a.box(x, y+.045+j*.042, min(x+l, .67), y+.062+j*.042, (150, 148, 150))
                x += l+.014
        a.disc(.86, y+.082, .066, CERT[q['cert']])
        a.words(q['cert'], .805, y+.045, .915, y+.119, 'plain', WHITE)
        a.box(0, 0, .035, a.t, mixc(a.im.getpixel((a.im.width//2, a.im.height//3)), (0, 0, 0), .5))       # the fold to the back
    im = a.im.resize((w, h), Image.LANCZOS)
    return im


# ==================================================================================================== the stock
@film('red', 'THE RED BILL\nOF GASWORKS\nROAD', 'He had fourteen days.', 'NEW', '15', 118, ink=(250, 240, 230), at=(.08, .08, .92, .56))
def _(a):
    a.sky((40, 4, 8), (150, 12, 18), (226, 40, 30))
    a.beams(.5, .98, (255, 90, 50), 18, .1, .20)
    a.poly([(.24, .78), (.80, .70), (.84, 1.04), (.28, 1.12)], (250, 246, 236))           # an envelope with a window
    a.poly([(.24, .78), (.80, .70), (.56, .95)], (226, 218, 206))
    a.poly([(.34, .98), (.56, .95), (.57, 1.02), (.35, 1.05)], (206, 40, 34))
    a.man(.52, 1.52, .62, (20, 6, 8), arms=.1)
    a.poly([(0, 1.45), (1, 1.45), (1, 1.8), (0, 1.8)], (20, 6, 8))


@film('nuns', 'ELEVEN NUNS\nOF ST AGNES\nROAD', 'The helicopter seats ten.', 'ACTION', '12', 104, face='slab', ink=WHITE, edge=(20, 60, 96), at=(.05, .05, .95, .46), low=1.43)
def _(a):
    """A village under water, a chapel roof with ten of them on it in a row, and a very small yellow helicopter, full of the eleventh."""
    a.sky((70, 160, 210), (150, 210, 232), (222, 240, 236))
    for x, y, c in ((-.1, 1.02, (120, 176, 150)), (.42, 1.06, (96, 156, 128)), (.80, .98, (120, 176, 150))):
        a.poly([(x-.35, 1.22), (x, y-.14), (x+.12, y-.06), (x+.45, 1.22)], c)
    a.box(0, 1.20, 1, 1.8, (62, 122, 146))                    # the valley
    for i in range(9):
        y = 1.25+.052*i
        a.line([(a.r.uniform(0, .5), y), (a.r.uniform(.55, 1), y)], (110, 170, 184), .006)
    stone, slate, habit = (226, 214, 190), (92, 100, 118), (30, 30, 40)
    a.box(.76, .96, .90, 1.34, stone)                         # the tower, its bell
    a.poly([(.74, .96), (.92, .96), (.83, .80)], slate)
    a.disc(.83, 1.04, .035, (40, 40, 50), .05)
    a.poly([(.10, 1.32), (.18, 1.16), (.76, 1.16), (.76, 1.32)], slate)
    a.box(.13, 1.32, .76, 1.37, stone)
    for i in range(10):                                       # by height, as for a photograph
        x, h = .215+.055*i, .125+.004*(i*7 % 5)
        a.poly([(x-.024, 1.165), (x-.014, 1.165-h*.72), (x+.014, 1.165-h*.72), (x+.024, 1.165)], habit)
        a.disc(x, 1.165-h*.84, .017, habit, .022)
        a.disc(x+.003, 1.165-h*.82, .010, (250, 214, 184), .013)
    yellow = (250, 206, 40)
    a.copter(.40, .73, .40, yellow, (190, 226, 240))
    a.box(.11, .614, .69, .626, (60, 60, 70))
    a.disc(.348, .722, .024, habit, .032)                     # her
    a.disc(.351, .726, .014, (250, 214, 184), .019)
    a.line([(.52, .70), (.68, .685)], (210, 60, 50), .018)


def towel(a, x, y, s, check):
    """What he has tied round his head: a tea towel, folded, checked, its hem showing, its label not cut off."""
    linen, hem = (246, 242, 228), mixc(check, (246, 242, 228), .45)
    a.poly([(x+s*.84, y-s*.15), (x+s*1.24, y-s*.36), (x+s*1.36, y-s*.08), (x+s*1.10, y-s*.04), (x+s*1.34, y+s*.20), (x+s*1.12, y+s*.32), (x+s*.84, y+s*.05)], linen)
    for u, v, p, q in ((.94, -.20, 1.04, -.02), (1.08, -.27, 1.18, -.06), (.94, .10, 1.05, -.02), (1.06, .22, 1.20, .06)):
        a.line([(x+s*u, y+s*v), (x+s*p, y+s*q)], check, s*.035)
    a.line([(x+s*1.24, y-s*.36), (x+s*1.36, y-s*.08)], hem, s*.05)
    a.line([(x+s*1.34, y+s*.20), (x+s*1.12, y+s*.32)], hem, s*.05)
    a.box(x-s*.92, y-s*.17, x+s*.92, y+s*.06, linen)
    for i in range(13):
        q = x+s*(-.86+.143*i)
        a.line([(q, y-s*.17), (q, y+s*.06)], check, s*.035)
    for q in (-.105, -.02):
        a.line([(x-s*.92, y+s*q), (x+s*.92, y+s*q)], mixc(check, linen, .25), s*.030)
    a.line([(x-s*.92, y+s*.045), (x+s*.92, y+s*.045)], hem, s*.04)
    a.box(x-s*.60, y+s*.03, x-s*.44, y+s*.13, (252, 252, 250))


def sponge(a, x, y, s, band=(40, 86, 168), lids=(.02, .0)):
    """The Sergeant's head: a steamed sponge, golden, under custard, with a cherry. x y its middle, s half its width."""
    gold, dark, custard = (238, 186, 92), (206, 146, 62), (255, 236, 150)
    a.poly([(x-s*.80, y-s*.62), (x+s*.80, y-s*.62), (x+s, y+s*.66), (x+s*.90, y+s*.80), (x-s*.90, y+s*.80), (x-s, y+s*.66)], gold)
    for i in range(16):                                      # crumb
        q = a.r.uniform(-.85, .85)
        a.disc(x+s*q, y+s*a.r.uniform(-.2, .72), s*a.r.uniform(.02, .05), dark)
    a.disc(x, y-s*.60, s*.80, custard, s*.24)
    for q, l in ((-.72, .30), (-.44, .10), (-.12, .22), (.22, .06), (.50, .26), (.74, .12)):
        a.line([(x+s*q, y-s*.58), (x+s*q, y-s*.40+s*l*.6)], custard, s*.24)
        a.disc(x+s*q, y-s*.40+s*l*.6, s*.12, custard)
    a.disc(x+s*.06, y-s*.92, s*.17, (214, 24, 40))
    a.disc(x+s*.01, y-s*.98, s*.05, (255, 170, 170))
    a.line([(x+s*.08, y-s*1.06), (x+s*.20, y-s*1.30)], (90, 110, 40), s*.05)
    towel(a, x, y, s, band)
    for q, l in ((-.34, lids[0]), (.34, lids[1])):
        a.disc(x+s*q, y+s*.26, s*.15, (252, 250, 244), s*.11)
        a.disc(x+s*q, y+s*.27, s*.06, BLACK)
        a.line([(x+s*(q-.19), y+s*(.10+(.10 if q > 0 else 0))), (x+s*(q+.19), y+s*(.10+(0 if q > 0 else .10)))], (120, 70, 30), s*.07)
    a.line([(x-s*.26, y+s*.58), (x+s*.24, y+s*.52)], (120, 60, 30), s*.06)


@film('pudding', 'SERGEANT\nPUDDING', 'They retired him.\nThen they reheated him.', 'ACTION', '15', 96, ink=(255, 255, 255), edge=(20, 20, 24), at=(.05, .07, .95, .42), low=1.33)
def _(a):
    a.sky((24, 34, 44), (60, 84, 90), (170, 150, 90))
    a.beams(.5, .95, (255, 220, 130), 16, .2, .22)
    sponge(a, .5, 1.0, .33)
    a.box(.10, 1.27, .90, 1.31, (226, 226, 222), .02)


@film('pudding2', 'SERGEANT\nPUDDING II', 'SECONDS', 'ACTION', '15', 99, ink=(255, 210, 50), edge=(30, 10, 10), at=(.05, .07, .95, .42), tagf='poster', low=1.38)
def _(a):
    a.sky((60, 10, 40), (190, 50, 40), (255, 150, 60))
    for i in range(7):
        x = a.r.uniform(.05, .95)
        a.disc(x, a.r.uniform(.6, 1.2), a.r.uniform(.06, .16), (255, a.r.randrange(120, 220), 40))
    sponge(a, .72, 1.08, .17, (40, 130, 80))
    sponge(a, .34, 1.06, .24, (196, 40, 40))
    a.box(0, 1.27, 1, 1.32, BLACK)


@film('bollard', 'THE BOLLARD\nOF CAPSTAN\nROAD', 'He does not move.', 'ACTION', '15', 92, face='slab', ink=(255, 220, 40), shade=BLACK, at=(.06, .08, .94, .46))
def _(a):
    a.sky((14, 18, 30), (40, 60, 90), (120, 140, 150))
    a.poly([(0, 1.3), (1, 1.2), (1, 1.8), (0, 1.8)], (40, 44, 50))
    a.poly([(.36, 1.42), (.38, .84), (.62, .84), (.64, 1.42)], (30, 30, 34))
    a.disc(.5, .80, .16, (36, 36, 40), .10)
    a.box(.37, .96, .63, 1.02, (230, 180, 30))
    a.box(.365, 1.12, .635, 1.18, (230, 180, 30))
    a.poly([(.66, 1.30), (.98, 1.12), (1., 1.12), (1, 1.36), (.70, 1.42)], (150, 24, 24))      # what has driven into it
    a.poly([(.64, 1.28), (.74, 1.16), (.80, 1.24), (.70, 1.40)], (190, 190, 196))
    for i in range(9):
        t = a.r.uniform(2.6, 5.2)
        a.line([(.66, 1.25), (.66+.25*math.cos(t), 1.25+.25*math.sin(t))], (255, 220, 120), .008)


@film('forklift', 'THE FORKLIFT\nOF WHARF ROAD', 'One man. Two forks.', 'ACTION', '12', 88, ink=(240, 240, 240), edge=(20, 30, 60), lean=6, at=(.04, .10, .96, .50))
def _(a):
    a.sky((20, 30, 70), (60, 90, 150), (240, 150, 90))
    a.disc(.74, .86, .13, (255, 220, 160))
    y = 1.28
    c = (236, 160, 20)
    a.poly([(.30, y), (.30, .98), (.44, .96), (.48, .80), (.74, .80), (.78, y)], c)
    a.poly([(.49, .84), (.70, .84), (.72, 1.0), (.47, 1.0)], (24, 30, 50))
    a.disc(.60, .93, .045, (24, 18, 22))
    a.box(.22, .62, .26, y, (40, 40, 46))
    a.box(.04, 1.16, .24, 1.19, (60, 60, 66))
    for i in range(3):
        a.box(.05, 1.05-.12*i, .21, 1.15-.12*i, ((150, 100, 60), (180, 40, 40), (90, 60, 40))[i])
    for x in (.38, .69):
        a.disc(x, y+.02, .085, (20, 20, 24))
        a.disc(x, y+.02, .035, (200, 200, 200))
    a.poly([(0, 1.36), (1, 1.36), (1, 1.8), (0, 1.8)], (16, 18, 30))


@film('yellow', 'DOUBLE YELLOW\nON KINGSWAY', 'He parked in the wrong town.', 'ACTION', '15', 101, ink=(255, 224, 40), at=(.08, .08, .92, .48))
def _(a):
    a.sky((10, 10, 16), (30, 30, 40), (60, 50, 60))
    a.poly([(.36, .72), (.64, .72), (1.3, 1.8), (-.3, 1.8)], (48, 48, 54))
    for q in (-.10, -.055):
        a.poly([(.42+q*.3, .72), (.425+q*.3, .72), (.20+q*2+.05, 1.8), (.20+q*2, 1.8)], (250, 214, 40))
    a.man(.56, 1.28, .52, (8, 8, 12), 1, .0)
    a.glow(.56, .78, .25, (255, 220, 140), .5)
    a.poly([(.66, 1.0), (.76, .98), (.77, 1.08), (.67, 1.10)], (250, 240, 200))


@film('crane', 'CRANE STYLE,\nGANTRY ROAD', 'By day he drives one.', 'ACTION', '18', 86, face='BRUSHSCI.TTF', ink=(230, 30, 24), at=(.04, .10, .96, .44), tagc=(30, 20, 18))
def _(a):
    a.sky((246, 232, 196), (240, 206, 140))
    a.disc(.5, .84, .30, (220, 40, 30))
    c = (24, 18, 18)
    a.line([(.80, 1.6), (.80, .50)], c, .035)
    a.line([(.10, .56), (.94, .56)], c, .03)
    a.line([(.80, .42), (.12, .55)], c, .010)
    for i in range(8):
        a.line([(.12+i*.085, .56), (.16+i*.085, .62)], c, .008)
    a.line([(.24, .57), (.24, .80)], c, .008)
    a.man(.42, 1.34, .52, c, 0, .95, legs=.05)
    a.line([(.40, 1.10), (.58, .98), (.70, .95)], c, .035)       # one leg up


# ---- horror
@film('limpets', 'ATTACK\nOF THE\nLIMPETS', 'They are coming.\nSlowly.', 'HORROR', '15', 164, ink=(150, 240, 90), shade=(10, 30, 10), at=(.08, .06, .92, .58), low=1.34)
def _(a):
    a.sky((8, 20, 24), (20, 60, 60), (70, 110, 90))
    a.poly([(0, .98), (.3, .88), (.62, .96), (1, .84), (1, 1.8), (0, 1.8)], (30, 34, 36))
    for i in range(9):
        x, y, s = .10+.40*(i % 3)+.08*(i//3), .98+.16*(i//3), .10+.035*(i//3)
        a.poly([(x-s, y+s*.4), (x-s*.35, y-s*.8), (x, y-s), (x+s*.35, y-s*.8), (x+s, y+s*.4)], (150-20*(i % 2), 140, 110))
        for q in (-.6, -.2, .2, .6):
            a.line([(x+s*q*.2, y-s*.9), (x+s*q, y+s*.36)], (80, 76, 60), .008)
        a.disc(x-s*.25, y, s*.14, (255, 40, 30))
        a.disc(x+s*.25, y, s*.14, (255, 40, 30))


@film('cardigan', 'THE CARDIGAN\nOF NEEDLE\nALLEY', 'Somebody knitted it.', 'HORROR', '18', 91, face='old', ink=(236, 226, 210), at=(.08, .08, .92, .48))
def _(a):
    a.sky((14, 8, 20), (50, 20, 60), (20, 10, 26))
    a.glow(.5, .95, .42, (150, 90, 160), .6)
    c = (150, 110, 70)
    a.poly([(.34, .66), (.66, .66), (.86, 1.24), (.74, 1.28), (.68, 1.0), (.68, 1.36), (.32, 1.36), (.32, 1.0), (.26, 1.28), (.14, 1.24)], c)
    a.poly([(.44, .66), (.56, .66), (.5, .92)], (14, 8, 20))
    for i in range(16):
        a.line([(.33, .72+i*.04), (.67, .72+i*.04)], (120, 84, 50), .006)
    for i in range(4):
        a.disc(.5, 1.0+i*.09, .016, (240, 60, 40))
    a.disc(.45, .74, .016, (255, 240, 120))
    a.disc(.55, .74, .016, (255, 240, 120))


@film('damp', 'THE DAMP IN\nLAUNDRY STREET', 'Upstairs. Behind the wardrobe.', 'HORROR', '18', 97, ink=(200, 220, 190), at=(.08, .10, .92, .36))
def _(a):
    a.sky((120, 110, 90), (150, 140, 110), (100, 90, 70))
    for i in range(12):
        a.line([(i/11, .4), (i/11, 1.3)], (136, 124, 98), .012)
    for i in range(60):
        t, d = a.r.random()*6.28, a.r.random()**.7*.34
        a.disc(.52+d*math.cos(t)*.8, .84+d*math.sin(t)*1.2, .06, (54, 62, 44))
    a.disc(.44, .76, .035, (20, 24, 16), .05)
    a.disc(.60, .76, .035, (20, 24, 16), .05)
    a.disc(.52, .98, .08, (20, 24, 16), .12)
    a.poly([(0, 1.30), (1, 1.30), (1, 1.8), (0, 1.8)], (40, 30, 24))


@film('budgie', 'THE BUDGERIGAR\nOF PLOVER ROAD', 'It has been listening.', 'HORROR', '15', 88, face='slab', ink=(250, 230, 60), shade=(20, 20, 20), at=(.05, .08, .95, .40))
def _(a):
    a.sky((10, 30, 20), (20, 70, 60), (10, 24, 30))
    a.disc(.5, 1.0, .20, (70, 190, 90), .34)
    a.disc(.5, .74, .16, (240, 226, 90))
    for q in (.43, .57):
        a.disc(q, .73, .035, (255, 30, 20))
        a.disc(q, .73, .014, BLACK)
    a.poly([(.46, .77), (.54, .77), (.5, .87)], (70, 60, 60))
    for i in range(9):
        a.line([(.10+i*.10, .48), (.10+i*.10, 1.34)], (190, 190, 170), .010)
    a.line([(.06, 1.32), (.94, 1.32)], (190, 190, 170), .02)


@film('scone', 'THE SCONE IN\nTHE COPPER\nKETTLE', 'It has been there since Easter.', 'HORROR', '18', 79, face='bodoni', ink=(250, 240, 230), at=(.06, .10, .94, .36))
def _(a):
    a.sky((30, 10, 12), (80, 20, 24), (20, 6, 8))
    a.glow(.5, .90, .4, (220, 150, 90), .5)
    a.disc(.5, 1.16, .40, (220, 220, 224), .07)
    a.poly([(.26, 1.10), (.28, .84), (.40, .78), (.62, .77), (.73, .84), (.75, 1.10)], (206, 156, 90))
    a.disc(.5, .82, .22, (176, 120, 64), .06)
    for x, y in ((.38, .94), (.52, .98), (.63, .92), (.45, 1.04), (.60, 1.05)):
        a.disc(x, y, .02, (50, 24, 30))
    a.poly([(.36, .98), (.66, .96), (.64, 1.04), (.38, 1.05)], (30, 6, 10))
    for i in range(6):
        a.poly([(.37+i*.048, .975), (.41+i*.048, .972), (.39+i*.048, 1.01)], (240, 232, 210))


@film('caravan', "MOTHER'S CARAVAN,\nSEAVIEW ROAD", 'Sleeps six. Woke one.', 'HORROR', '18', 90, face='script', ink=(244, 236, 220), at=(.05, .08, .95, .46))
def _(a):
    a.sky((10, 14, 40), (40, 40, 90), (90, 60, 90))
    a.disc(.76, .66, .10, (236, 236, 214))
    a.box(.16, .92, .82, 1.22, (214, 210, 190), .06)
    a.box(.16, 1.08, .82, 1.12, (90, 140, 120))
    a.box(.24, .97, .42, 1.06, (255, 206, 80), .01)
    a.man(.33, 1.10, .14, (30, 16, 10))
    a.box(.60, .97, .72, 1.22, (170, 166, 150))
    a.disc(.44, 1.25, .06, BLACK)
    a.poly([(0, 1.28), (1, 1.26), (1, 1.8), (0, 1.8)], (16, 20, 26))
    a.line([(.82, 1.20), (.96, 1.22)], BLACK, .015)


@film('queue', 'THE QUEUE IN\nCHEAP STREET', 'Nobody knows what it is for.', 'HORROR', '15', 112, ink=(230, 230, 230), at=(.06, .08, .94, .40))
def _(a):
    a.sky((6, 8, 14), (30, 36, 50), (90, 90, 90))
    a.box(.62, .56, .96, 1.0, (40, 40, 50))
    a.box(.70, .74, .82, 1.0, (255, 226, 150))
    a.glow(.76, .90, .24, (255, 226, 150), .5)
    for i in range(12):
        s = .20+.030*i
        a.man(.74-.02*i-.012*i*i*.45+(.02 if i % 2 else 0), .98+.030*i, s, (14, 14, 20), i % 3 == 1)


# ---- comedy
@film('vicars', 'TWO VICARS\nDOWN TANNERS\nHILL', 'One bicycle. One brake.', 'COMEDY', 'PG', 87, face='fat', ink=(255, 255, 255), edge=(200, 60, 40), at=(.05, .07, .95, .42), tagc=(40, 60, 30))
def _(a):
    a.sky((90, 180, 230), (180, 224, 240), (240, 240, 210))
    a.poly([(0, .95), (1, 1.35), (1, 1.8), (0, 1.8)], (130, 180, 80))
    c = (24, 22, 26)
    for x, y in ((.36, 1.02), (.66, 1.14)):
        a.arc(x, y, .10, 0, 360, c, .014)
    a.line([(.36, 1.02), (.48, .92), (.62, .98), (.66, 1.14)], c, .014)
    for x, y in ((.40, .98), (.56, .96)):
        a.poly([(x-.08, y), (x-.05, y-.24), (x+.05, y-.24), (x+.07, y)], c)
        a.disc(x, y-.30, .055, (246, 200, 160))
        a.box(x-.035, y-.245, x+.035, y-.225, WHITE)
        a.arc(x, y-.30, .03, 20, 160, c, .008)
        a.line([(x+.04, y-.18), (x+.16, y-.24)], c, .035)


@film('ferret', 'A FERRET IN\nPRIMROSE ROAD', 'He said it would be a small wedding.', 'COMEDY', 'PG', 93, face='fat', ink=(250, 220, 40), edge=(60, 20, 70), at=(.05, .07, .95, .44), tagc=(60, 20, 70))
def _(a):
    a.sky((250, 170, 200), (255, 214, 224))
    a.poly([(.28, 1.32), (.40, .72), (.60, .72), (.72, 1.32)], (40, 40, 60))
    a.poly([(.44, .72), (.56, .72), (.5, .98)], WHITE)
    a.disc(.5, .60, .10, (246, 200, 160), .12)
    a.poly([(.47, .74), (.53, .74), (.55, .79), (.45, .79)], (200, 30, 60))
    a.line([(.54, 1.18), (.62, 1.02), (.55, .92), (.62, .84)], (170, 130, 90), .06)
    a.disc(.64, .82, .045, (236, 220, 200))
    a.disc(.655, .815, .010, BLACK)
    a.disc(.68, .83, .010, (230, 120, 130))


@film('drill', 'THE MAN\nWHO RETURNED\nA DRILL', 'Based on a true neighbour.', 'COMEDY', 'U', 95, face='gill', ink=(30, 40, 90), at=(.08, .07, .92, .52), tagc=(30, 40, 90))
def _(a):
    a.sky((250, 240, 200), (250, 214, 120))
    a.house(.52, 1.30, .36, .42, (200, 90, 70), (250, 250, 230))
    a.box(.70, 1.10, .80, 1.30, (30, 70, 60))
    a.man(.30, 1.32, .50, (40, 50, 80), 0, .55)
    a.poly([(.44, .98), (.60, .96), (.60, 1.02), (.50, 1.03), (.50, 1.12), (.45, 1.12)], (230, 120, 20))
    a.line([(.60, .99), (.68, .985)], (90, 90, 96), .014)
    a.box(0, 1.32, 1, 1.8, (120, 170, 90))


@film('there', 'WHO PUT THAT\nON THE\nOLD BRIDGE?', 'Nobody will say.', 'COMEDY', 'PG', 84, face='fat', ink=(230, 40, 40), edge=WHITE, at=(.08, .06, .92, .58), tagc=(30, 30, 40))
def _(a):
    a.sky((140, 210, 220), (210, 236, 226))
    a.box(0, 1.24, 1, 1.8, (90, 110, 120))
    a.poly([(.26, 1.24), (.30, .80), (.58, .74), (.72, .82), (.70, 1.24)], (150, 110, 160))
    a.disc(.44, .92, .08, (120, 80, 130))
    a.man(.86, 1.30, .34, (40, 40, 50), 1, .7)
    a.man(.13, 1.30, .32, (40, 40, 50), 0, .7)


@film('sofa', 'A SOFA FOR\nALMA STREET', 'Three men. One sofa. A landing.', 'COMEDY', 'PG', 121, face='slab', ink=WHITE, edge=(30, 90, 120), at=(.05, .10, .95, .36), low=1.42, tagc=(60, 40, 30))
def _(a):
    a.sky((246, 226, 170), (240, 200, 130))
    for i in range(7):
        a.poly([(.10+i*.12, 1.34-i*.09), (1, 1.34-i*.09), (1, 1.43-i*.09), (.10+i*.12, 1.43-i*.09)], (150-i*8, 100-i*5, 70))
    a.poly([(.30, .98), (.74, .58), (.86, .72), (.42, 1.12)], (190, 50, 60))
    a.poly([(.24, .88), (.68, .48), (.76, .56), (.32, .97)], (220, 80, 80))
    a.man(.26, 1.32, .38, (40, 60, 90), 1, .9)
    a.man(.86, .82, .30, (60, 80, 50), 0, .9)
    a.man(.56, 1.06, .26, (90, 60, 40), 0, 1.)


@film('uncle', 'MY UNCLE\nIN MOLE END', 'The one we do not mention.', 'COMEDY', '12', 90, face='fat', ink=(255, 240, 90), edge=(30, 100, 60), at=(.05, .07, .95, .42), tagc=WHITE)
def _(a):
    a.sky((40, 150, 90), (20, 90, 60))
    a.disc(.5, .86, .22, (244, 196, 156), .27)
    a.poly([(.10, 1.36), (.28, 1.10), (.72, 1.10), (.90, 1.36), (.9, 1.8), (.1, 1.8)], (220, 90, 40))
    a.line([(.30, .72), (.42, .66), (.58, .66), (.70, .72)], (60, 40, 30), .07)
    for q in (.41, .59):
        a.arc(q, .84, .075, 0, 360, BLACK, .016)
        a.disc(q, .85, .02, BLACK)
    a.line([(.40, .97), (.5, .94), (.60, .97)], (60, 40, 30), .045)
    a.poly([(.42, 1.10), (.58, 1.10), (.55, 1.36), (.45, 1.36)], (250, 220, 60))


# ---- hearts
@film('tide', 'THE TIDE TABLE\nOF PILOT STREET', 'She came in at 6.14.', 'DRAMA', 'PG', 116, face='book', ink=(250, 246, 236), at=(.10, .10, .90, .44))
def _(a):
    a.sky((60, 80, 120), (190, 150, 150), (250, 200, 150), (120, 130, 140))
    a.disc(.62, .86, .08, (255, 240, 210))
    a.box(0, .98, 1, 1.8, (90, 104, 126))
    for i in range(14):
        a.line([(a.r.uniform(0, .6), 1.0+i*.04), (a.r.uniform(.6, 1), 1.0+i*.04)], (190, 170, 170), .006)
    a.poly([(0, 1.22), (.6, 1.30), (1, 1.42), (1, 1.8), (0, 1.8)], (60, 50, 50))
    a.man(.36, 1.34, .44, (26, 22, 30))
    a.poly([(.28, 1.22), (.31, 1.0), (.41, 1.0), (.46, 1.22)], (26, 22, 30))


@film('plumber', 'LETTERS TO\nA PLUMBER IN\nPUMP STREET', 'He never came.', 'DRAMA', '12', 128, face='script', ink=(110, 30, 50), at=(.05, .08, .95, .44), tagc=(110, 30, 50))
def _(a):
    a.sky((244, 226, 214), (236, 200, 190))
    for i in range(6):
        with_ = .18+.10*i
        a.poly([(with_, .74+.07*i), (with_+.40, .70+.07*i), (with_+.43, .94+.07*i), (with_+.03, .98+.07*i)], (250, 246, 238) if i % 2 else (240, 232, 222))
        a.line([(with_, .74+.07*i), (with_+.22, .86+.07*i), (with_+.40, .70+.07*i)], (190, 160, 150), .006)
    a.disc(.80, 1.20, .018, (80, 130, 190), .03)
    a.disc(.80, 1.29, .022, (80, 130, 190), .036)


@film('umbrella', 'ONE UMBRELLA,\nWILLOW ROAD', 'It rained on both of them.', 'DRAMA', 'PG', 107, face='garamond', ink=(250, 250, 250), at=(.10, .09, .90, .42))
def _(a):
    a.sky((40, 50, 66), (90, 106, 126), (130, 140, 150))
    for i in range(90):
        x, y = a.r.random(), a.r.random()*1.5
        a.line([(x, y), (x-.02, y+.07)], (170, 184, 200), .004)
    a.box(0, 1.34, 1, 1.8, (50, 54, 62))
    a.man(.42, 1.36, .48, (20, 20, 26))
    a.man(.62, 1.36, .44, (20, 20, 26))
    a.poly([(.22, .86), (.30, .74), (.42, .68), (.54, .74), (.62, .86), (.52, .83), (.42, .87), (.32, .83)], (200, 30, 40))
    a.line([(.42, .84), (.42, 1.06)], BLACK, .010)


@film('goole', 'TUESDAY IN\nSTATION PARADE', 'It could have been Wednesday.', 'DRAMA', 'PG', 98, face='bodoni', ink=(40, 40, 50), at=(.10, .08, .90, .42), tagc=(250, 250, 246))
def _(a):
    a.sky((206, 206, 200), (226, 222, 210))
    for i in range(6):
        a.house(.02+i*.17, 1.20, .15, .26+.05*(i % 2), (150-10*(i % 3), 90, 74), (230, 230, 210))
    a.box(0, 1.20, 1, 1.8, (130, 132, 134))
    a.man(.5, 1.38, .26, (30, 30, 36), 1)
    a.poly([(.56, 1.37), (.60, 1.30), (.66, 1.30), (.68, 1.37)], (120, 80, 50))


@film('shelter', 'THE BUS SHELTER\nIN HERON ROAD', 'They both missed it.', 'DRAMA', '12', 102, face='gill', ink=(250, 230, 180), at=(.10, .09, .90, .42))
def _(a):
    a.sky((16, 20, 50), (50, 40, 80), (120, 70, 80))
    a.box(.16, .78, .84, .82, (30, 30, 40))
    a.box(.18, .82, .82, 1.32, (120, 130, 130))
    a.glow(.5, .95, .34, (255, 220, 150), .7)
    a.box(.17, .80, .19, 1.34, (30, 30, 40))
    a.box(.81, .80, .83, 1.34, (30, 30, 40))
    a.man(.34, 1.33, .42, (24, 20, 30))
    a.man(.66, 1.33, .38, (24, 20, 30), 1)
    a.box(0, 1.33, 1, 1.8, (22, 22, 34))


# ---- the future
@film('moonbase', 'KINGSMERE\nMOON CANTEEN', 'One small step. One long queue.', 'FUTURE', 'PG', 89, ink=(180, 230, 255), edge=(20, 40, 90), at=(.05, .08, .95, .42))
def _(a):
    a.sky((4, 4, 14), (20, 16, 50), (60, 40, 90))
    for i in range(60):
        a.disc(a.r.random(), a.r.random()*.95, a.r.uniform(.002, .006), WHITE)
    a.disc(.78, .62, .11, (70, 120, 200))
    a.poly([(0, 1.1), (.4, 1.02), (1, 1.1), (1, 1.8), (0, 1.8)], (170, 168, 176))
    a.disc(.42, 1.10, .28, (120, 124, 140), .22)
    a.box(.10, 1.10, .74, 1.22, (150, 154, 168))
    for i in range(4):
        a.box(.18+i*.13, 1.0, .27+i*.13, 1.08, (255, 214, 110), .01)
    a.man(.86, 1.34, .30, (236, 236, 240), 0, .3, 1.5)
    a.disc(.86, 1.07, .045, (240, 160, 40))


@film('y1998', 'KINGSMERE\n1998', 'It is closer than you think.', 'FUTURE', '12', 100, face='slab', ink=(90, 250, 220), shade=(10, 60, 60), at=(.05, .07, .95, .46))
def _(a):
    a.sky((8, 10, 30), (30, 20, 80), (160, 40, 120))
    for i in range(12):
        a.line([(.5+(i-5.5)*.04, 1.06), (.5+(i-5.5)*.42, 1.8)], (250, 80, 200), .006)
        y = 1.06+.74*(i/12)**2
        a.line([(0, y), (1, y)], (250, 80, 200), .006)
    for i in range(9):
        h = a.r.uniform(.12, .36)
        a.box(.04+i*.105, 1.06-h, .13+i*.105, 1.06, (16, 12, 44))
        for j in range(int(h/.05)):
            a.box(.055+i*.105, 1.03-j*.05, .075+i*.105, 1.045-j*.05, (90, 250, 220))
    a.poly([(.30, .70), (.52, .66), (.72, .70), (.60, .74), (.42, .74)], (200, 200, 220))


@film('lodger', 'A MARTIAN IN\nHOPE STREET', 'He still owes March.', 'FUTURE', 'PG', 85, face='fat', ink=(255, 120, 60), edge=(30, 10, 40), at=(.05, .07, .95, .44))
def _(a):
    a.sky((20, 10, 40), (80, 30, 70), (200, 90, 60))
    a.house(.16, 1.36, .68, .56, (60, 40, 60), (255, 200, 110), 2, 3, .3)
    a.box(.42, .90, .58, 1.08, (150, 255, 130))
    a.disc(.5, 1.0, .055, (30, 90, 40), .07)
    a.line([(.47, .94), (.44, .87)], (30, 90, 40), .010)
    a.line([(.53, .94), (.56, .87)], (30, 90, 40), .010)
    for q in (.48, .52):
        a.disc(q, .99, .012, WHITE)
    a.box(0, 1.36, 1, 1.8, (20, 14, 30))


@film('robot', 'ROBOT SEEKS\nROOM, NORTH\nROAD', 'Must like humming.', 'FUTURE', 'PG', 94, face='gill', ink=(30, 40, 60), at=(.08, .08, .92, .40), tagc=(30, 40, 60))
def _(a):
    a.sky((190, 220, 210), (230, 236, 210))
    a.box(.32, .84, .68, 1.24, (140, 150, 160), .03)
    a.box(.38, .56, .62, .80, (160, 170, 180), .03)
    for q in (.45, .55):
        a.disc(q, .67, .028, (255, 90, 40))
    a.line([(.5, .56), (.5, .48)], (90, 96, 106), .012)
    a.disc(.5, .47, .02, (230, 40, 40))
    for q in (-1, 1):
        a.line([(.5+q*.18, .92), (.5+q*.30, 1.02), (.5+q*.24, 1.14)], (110, 120, 130), .035)
    a.disc(.76, 1.16, .05, (220, 90, 40), .06)
    a.box(.40, .92, .60, 1.04, (60, 70, 80))
    a.box(0, 1.24, 1, 1.8, (180, 120, 90))


@film('carpark', 'LEVEL FOUR,\nRINGWAY\nCAR PARK', 'It was not on the plan.', 'FUTURE', '15', 110, ink=(255, 190, 60), at=(.08, .08, .92, .42))
def _(a):
    a.sky((8, 10, 14), (26, 30, 34))
    for i in range(6):
        k = 1-i*.15
        a.poly([(.5-.5*k, .92-.36*k), (.5+.5*k, .92-.36*k), (.5+.5*k, .92-.33*k), (.5-.5*k, .92-.33*k)], (70+10*i, 72+10*i, 74))
        a.poly([(.5-.5*k, .92+.42*k), (.5+.5*k, .92+.42*k), (.5+.5*k, .92+.45*k), (.5-.5*k, .92+.45*k)], (60+10*i, 62+10*i, 62))
    a.glow(.5, .92, .20, (255, 220, 130), .95)
    a.man(.5, 1.03, .20, (10, 10, 12))
    a.words('4', .10, .66, .26, .92, 'slab', (200, 160, 60))


# ---- for whoever has to be in bed at eight
@film('beryl', 'Beryl the Barge\nof Weir Lane', 'Slow is a speed too.', 'CHILDREN', 'U', 50, face='fat', ink=(255, 250, 240), edge=(30, 90, 150), at=(.06, .07, .94, .44), tagc=(20, 60, 110), tagf='print')
def _(a):
    a.sky((150, 214, 250), (220, 240, 250))
    a.disc(.80, .62, .09, (255, 220, 70))
    a.box(0, 1.14, 1, 1.8, (70, 160, 200))
    a.poly([(.08, 1.02), (.92, 1.02), (.84, 1.22), (.16, 1.22)], (200, 50, 50))
    a.box(.52, .82, .80, 1.02, (40, 120, 90))
    a.box(.62, .72, .67, .82, (40, 40, 50))
    for q in (.24, .36):
        a.disc(q, 1.07, .045, WHITE)
        a.disc(q+.01, 1.08, .022, BLACK)
    a.arc(.30, 1.11, .07, 20, 160, BLACK, .014)
    a.box(.56, .87, .64, .95, (255, 240, 180), .01)
    a.box(.68, .87, .76, .95, (255, 240, 180), .01)


@film('beryl2', 'Beryl\nGoes Astern', 'Nobody was watching. She was.', 'CHILDREN', 'U', 50, face='fat', ink=(255, 250, 240), edge=(160, 50, 90), at=(.06, .07, .94, .44), tagc=(120, 30, 70), tagf='print')
def _(a):
    a.sky((250, 210, 170), (250, 230, 200))
    a.box(0, 1.14, 1, 1.8, (90, 150, 170))
    a.poly([(.92, 1.02), (.08, 1.02), (.16, 1.22), (.84, 1.22)], (200, 50, 50))
    a.box(.20, .82, .48, 1.02, (40, 120, 90))
    a.box(.33, .72, .38, .82, (40, 40, 50))
    for q in (.76, .64):
        a.disc(q, 1.07, .045, WHITE)
        a.disc(q-.02, 1.06, .022, BLACK)
    a.disc(.70, 1.17, .03, BLACK)


@film('hedgehog', 'THE HEDGEHOG\nOF COPSE ROAD', 'Not today, thank you.', 'CHILDREN', 'U', 45, face='print', ink=(70, 40, 20), at=(.06, .08, .94, .42), tagc=(70, 40, 20), tagf='print')
def _(a):
    a.sky((250, 236, 190), (214, 230, 170))
    a.box(0, 1.20, 1, 1.8, (110, 160, 80))
    for i in range(44):
        t = math.pi+math.pi*i/43
        a.line([(.52, 1.12), (.52+.34*math.cos(t), 1.14+.40*math.sin(t))], (100+20*(i % 3), 74, 46), .022)
    a.poly([(.26, 1.18), (.12, 1.12), (.24, .98), (.40, 1.0), (.42, 1.20)], (226, 184, 140))
    a.disc(.12, 1.12, .022, BLACK)
    a.disc(.25, 1.06, .016, BLACK)
    a.line([(.18, 1.17), (.26, 1.15)], BLACK, .010)
    a.line([(.34, 1.20), (.46, 1.10)], (226, 184, 140), .03)


@film('trousers', 'The Trousers\nof Temperance\nStreet', 'There was room for everybody.', 'CHILDREN', 'U', 42, face='fat', ink=(255, 230, 60), edge=(130, 40, 40), at=(.06, .06, .94, .50), tagc=(130, 40, 40), tagf='print')
def _(a):
    a.sky((170, 220, 190), (230, 240, 210))
    a.poly([(.26, .70), (.74, .70), (.90, 1.34), (.56, 1.34), (.5, .98), (.44, 1.34), (.10, 1.34)], (60, 90, 170))
    a.box(.26, .70, .74, .76, (120, 70, 40))
    a.box(.47, .695, .53, .765, (240, 200, 60))
    for x, c in ((.34, (250, 200, 160)), (.50, (180, 120, 80)), (.66, (250, 210, 180))):
        a.disc(x, .655, .055, c)
        a.disc(x-.018, .65, .008, BLACK)
        a.disc(x+.018, .65, .008, BLACK)


@film('snowman', 'SNOWMAN ON\nTHE No. 14', 'Two stops. No heating.', 'CHILDREN', 'U', 26, face='fat', ink=WHITE, edge=(40, 80, 160), at=(.06, .07, .94, .42), tagc=(30, 60, 130), tagf='print')
def _(a):
    a.sky((160, 190, 220), (226, 234, 244))
    a.box(0, 1.28, 1, 1.8, (244, 246, 250))
    a.box(.08, .66, .92, 1.22, (190, 30, 34), .03)
    a.box(.08, .92, .92, .95, (240, 230, 210))
    for j, y in enumerate((.72, 1.0)):
        for i in range(4):
            a.box(.13+i*.19, y, .28+i*.19, y+.15, (190, 220, 236), .01)
    a.disc(.585, 1.12, .06, WHITE)
    a.disc(.585, 1.05, .04, WHITE)
    a.poly([(.585, 1.05), (.64, 1.06), (.585, 1.065)], (240, 130, 30))
    for x in (.24, .76):
        a.disc(x, 1.24, .065, BLACK)
        a.disc(x, 1.24, .025, (190, 190, 196))


# ---- the world
@film('knodel', 'DER KNÖDEL\nVON KINGSMERE', 'The Dumpling of Kingsmere', 'WORLD', '15', 220, face='gill', ink=(240, 236, 226), at=(.08, .10, .92, .38), tagf='italic')
def _(a):
    a.sky((40, 40, 42), (90, 90, 90), (50, 50, 52))
    a.glow(.5, 1.0, .36, (210, 210, 206), .6)
    a.disc(.5, 1.12, .36, (226, 226, 222), .09)
    a.disc(.5, 1.03, .13, (246, 244, 236), .12)
    a.line([(.88, .80), (.62, 1.04)], (180, 180, 180), .016)


@film('soupe', 'La soupe\nde Kingsmere', 'A man looks at soup.', 'WORLD', '12', 170, face='bodoni', ink=(170, 30, 40), at=(.10, .10, .90, .36), tagc=(60, 40, 40), tagf='italic')
def _(a):
    a.sky((236, 226, 204), (214, 200, 170))
    a.box(0, 1.10, 1, 1.8, (150, 104, 76))
    a.disc(.5, .76, .13, (226, 186, 150), .16)
    a.poly([(.24, 1.12), (.34, .92), (.66, .92), (.76, 1.12)], (40, 44, 60))
    a.line([(.40, .70), (.47, .72)], BLACK, .012)
    a.line([(.53, .72), (.60, .70)], BLACK, .012)
    a.line([(.45, .85), (.55, .85)], (120, 60, 50), .010)
    a.disc(.5, 1.20, .20, (246, 244, 240), .06)
    a.disc(.5, 1.19, .15, (210, 110, 40), .035)


@film('umbrella3', '킹스미어의\n세 번째 우산', 'The Third Umbrella of Kingsmere', 'WORLD', '12', 109, face='ko', ink=(250, 250, 246), at=(.08, .10, .92, .32), tagf='italic')
def _(a):
    a.sky((16, 34, 40), (40, 90, 96), (170, 180, 160))
    for i in range(70):
        x, y = a.r.random(), a.r.random()*1.4
        a.line([(x, y), (x-.015, y+.06)], (130, 170, 170), .004)
    a.box(0, 1.30, 1, 1.8, (24, 40, 44))
    for x, y, c in ((.24, 1.0, (210, 60, 50)), (.52, .84, (240, 200, 70)), (.78, 1.08, (70, 120, 190))):
        a.poly([(x-.17, y), (x-.11, y-.10), (x, y-.14), (x+.11, y-.10), (x+.17, y), (x+.08, y-.02), (x, y+.01), (x-.08, y-.02)], c)
        a.line([(x, y), (x, y+.24)], BLACK, .010)
        if x != .52:
            a.man(x, y+.36, .32, (12, 20, 24))


@film('zia', 'LA ZIA DI\nKINGSMERE', "Kingsmere's Aunt", 'WORLD', 'PG', 132, face='slab', ink=(255, 250, 230), edge=(150, 30, 30), at=(.08, .08, .92, .40), tagc=(255, 250, 230), tagf='italic')
def _(a):
    a.sky((250, 180, 60), (240, 120, 50), (190, 60, 50))
    a.disc(.5, .92, .19, (244, 196, 150), .22)
    a.disc(.5, .75, .20, (60, 40, 40), .12)
    a.disc(.5, .62, .08, (60, 40, 40))
    a.poly([(.10, 1.8), (.24, 1.14), (.76, 1.14), (.90, 1.8)], (40, 110, 90))
    for i in range(7):
        a.disc(.34+i*.053, 1.13+.035*math.sin(math.pi*i/6), .022, WHITE)
    for q in (.43, .57):
        a.disc(q, .90, .018, BLACK)
    a.arc(.5, .98, .07, 10, 170, (170, 30, 40), .022)


@film('smasko', 'SMÅ SKO I\nKINGSMERE', 'Small Shoes in Kingsmere', 'WORLD', '15', 91, face='gillr', ink=(30, 40, 50), at=(.12, .12, .88, .34), tagc=(30, 40, 50), tagf='italic')
def _(a):
    a.sky((226, 232, 236), (200, 212, 220))
    a.box(0, 1.10, 1, 1.8, (240, 242, 244))
    for q in (.40, .56):
        a.poly([(q-.05, 1.14), (q-.05, 1.02), (q+.02, 1.02), (q+.03, 1.08), (q+.10, 1.10), (q+.10, 1.14)], (190, 40, 40))
    for i in range(9):
        a.disc(.18+i*.02, 1.20+i*.03, .012, (206, 214, 222))


# ---- things that happened
@film('rounda', 'ROUNDABOUTS\nOF THE\nRINGWAY', 'Volume 3: Clockwise', 'FACTS', 'E', 58, face='gill', ink=WHITE, at=(.08, .06, .92, .50))
def _(a):
    a.sky((20, 90, 60), (20, 110, 70))
    a.disc(.5, .94, .34, (90, 94, 98))
    a.disc(.5, .94, .17, (110, 170, 80))
    a.disc(.5, .94, .05, (200, 60, 50))
    for t in (0, 120, 240):
        a.arc(.5, .94, .255, t, t+80, WHITE, .035)
        u = math.radians(t+86)
        x, y = .5+.24*math.cos(u), .94+.24*math.sin(u)
        a.poly([(x+.06*math.cos(u+1.57+d)*e, y+.06*math.sin(u+1.57+d)*e) for d, e in ((0, 1.), (2.2, 1.), (-2.2, 1.))], WHITE)


@film('rovers', 'CITY ROVERS:\nTHE GOALS', '1979 to 1997, complete', 'FACTS', 'E', 11, face='slab', ink=WHITE, shade=(60, 6, 10), at=(.08, .08, .92, .44))
def _(a):
    a.sky((190, 20, 30), (150, 10, 20))
    for i in range(5):
        a.box(i*.24, 0, .12+i*.24, a.t, (176, 16, 26))
    a.disc(.5, .92, .22, WHITE)
    for i in range(6):
        t = i*math.tau/5
        x, y = (.5, .92) if i == 5 else (.5+.17*math.cos(t), .92+.17*math.sin(t))
        a.poly([(x+.055*math.cos(t+u*math.tau/5), y+.055*math.sin(t+u*math.tau/5)) for u in range(5)], BLACK)


@film('maureen', 'MAUREEN\nKEEPS FIT IN\nMARINE STREET', 'And breathe. And biscuit.', 'FACTS', 'E', 45, face='fat', ink=(255, 240, 80), edge=(220, 30, 120), at=(.05, .06, .95, .40), tagc=(120, 20, 90))
def _(a):
    a.sky((110, 230, 230), (250, 190, 230))
    c = (240, 60, 150)
    a.disc(.5, .66, .07, (246, 200, 160))
    a.disc(.5, .60, .10, (230, 190, 90), .07)
    a.poly([(.40, .76), (.60, .76), (.62, 1.04), (.38, 1.04)], c)
    a.line([(.42, .78), (.26, .66), (.20, .50)], (246, 200, 160), .05)
    a.line([(.58, .78), (.76, .88), (.88, .80)], (246, 200, 160), .05)
    a.line([(.44, 1.04), (.30, 1.18), (.18, 1.32)], (60, 60, 160), .075)
    a.line([(.56, 1.04), (.62, 1.18), (.60, 1.34)], (60, 60, 160), .075)
    a.disc(.89, .77, .045, (206, 150, 80))


@film('reverse', 'REVERSING\nA CARAVAN\nUP MILL LANE', 'And stay married.', 'FACTS', 'E', 74, face='plain', ink=(250, 250, 250), edge=(20, 60, 120), at=(.06, .06, .94, .52))
def _(a):
    a.sky((110, 170, 210), (190, 210, 210))
    a.box(0, 1.06, 1, 1.8, (120, 160, 90))
    a.poly([(.10, .92), (.44, .84), (.48, 1.04), (.14, 1.12)], (240, 238, 226))
    a.poly([(.54, .98), (.80, 1.04), (.76, 1.22), (.50, 1.14)], (60, 90, 150))
    a.line([(.46, 1.02), (.54, 1.06)], BLACK, .014)
    a.line([(.05, 1.26), (.05, .96)], (120, 80, 50), .03)
    a.man(.90, 1.02, .22, (30, 30, 36), 0, 1.)


@film('clouds', 'CLOUDS OVER\nKINGSMERE', 'Look up. Now look it up.', 'FACTS', 'E', 60, face='gillr', ink=(20, 60, 120), at=(.10, .08, .90, .40), tagc=(20, 60, 120))
def _(a):
    a.sky((70, 140, 210), (170, 210, 236), (230, 240, 244))
    for x, y, s in ((.32, .70, .13), (.70, .86, .17), (.28, 1.12, .15)):
        for q, e in ((-1.0, .62), (-.4, .95), (.35, .85), (1., .6)):
            a.disc(x+q*s*.8, y-e*s*.35, s*e*.72, WHITE)
        a.box(x-s*1.3, y-s*.05, x+s*1.3, y+s*.22, WHITE, s*.12)


@film('snooker', 'SNOOKER IN\nPATERNOSTER\nLANE', 'You can hear a man think.', 'FACTS', 'E', 240, face='gill', ink=(236, 214, 150), at=(.08, .08, .92, .40))
def _(a):
    a.sky((8, 14, 10), (10, 60, 36))
    a.poly([(.22, .72), (.78, .72), (1.1, 1.34), (-.1, 1.34)], (20, 120, 66))
    a.glow(.5, .90, .4, (60, 190, 110), .5)
    for x, y, s, c in ((.40, .84, .022, (200, 20, 24)), (.45, .84, .022, (200, 20, 24)), (.425, .87, .023, (200, 20, 24)), (.62, .98, .030, (20, 20, 20)), (.34, 1.14, .038, WHITE), (.72, .82, .02, (240, 200, 40))):
        a.disc(x, y, s, c)
        a.disc(x-s*.3, y-s*.35, s*.25, mixc(c, WHITE, .8))
    a.line([(.0, 1.44), (.31, 1.17)], (190, 140, 90), .018)


STOCK = list(FILMS)
GENRES = ('NEW', 'ACTION', 'HORROR', 'COMEDY', 'DRAMA', 'FUTURE', 'CHILDREN', 'WORLD', 'FACTS')

LENT = ('red', 'nuns', 'pudding', 'limpets', 'cardigan', 'vicars', 'drill', 'tide', 'moonbase', 'y1998', 'beryl', 'umbrella3')      # in the order of films_words.txt
for _k in LENT:                                              # what the sheet in her hands shows: flat colours, so that they pack
    picture('vvr_'+_k, 316, 568)(lambda p, k=_k: p.take(sleeve(k, 316, 568, False, True)))
for _k in ('red', 'nuns', 'limpets', 'pudding'):
    picture(f'vv_big_{_k}', 196, 334)(lambda p, k=_k: p.take(sleeve(k, 196, 334, True)))


# ==================================================================================================== the shop itself
PURPLE, YELLOW, TEAL, PINK = (62, 24, 112), (255, 212, 30), (20, 190, 190), (240, 50, 140)


@picture('vv_fascia', 1024, 112)
def _(p):
    a = Art(1024//2, 112//2)
    a.k = a.im.width/1.
    a.sky((76, 28, 140), (50, 18, 98))
    for i in range(40):
        x = i/39
        a.line([(x-.02, .11), (x+.02, 0)], (88, 36, 156), .003)
    a.words('VICTORY', .145, .012, .485, .098, 'poster', YELLOW, (24, 6, 50))
    a.words('VIDEO', .505, .012, .735, .098, 'poster', WHITE, (24, 6, 50))
    for s in (0, 1):                                          # a reel with a wing on either side
        x = .072 if s == 0 else .928
        a.disc(x, .055, .040, YELLOW)
        a.disc(x, .055, .035, (50, 18, 98))
        for j in range(5):
            t = j*math.tau/5-.3
            a.disc(x+.021*math.cos(t), .055+.021*math.sin(t), .009, YELLOW)
        a.disc(x, .055, .006, YELLOW)
    a.words('KELVIN ORR\nTILL TEN', .765, .018, .875, .092, 'gill', (250, 160, 220))
    p.take(a.im.resize((1024, 112), Image.LANCZOS))


@tile('carpet_vv')
def _(n):
    """Violet, with everything on it that was fun in 1991; a good deal of it has been walked into the ground since."""
    g = np.random.default_rng(41)
    a = Image.new('RGB', (n*2, n*2), (44, 24, 74))
    d = ImageDraw.Draw(a)
    r = Random(17)
    inks = [(250, 210, 50), (30, 190, 190), (236, 70, 140), (120, 210, 90), (250, 130, 50), (90, 120, 240)]
    for i in range(70):
        x, y, c, t, s = r.random()*2*n, r.random()*2*n, r.choice(inks), r.random()*6.28, r.uniform(26, 52)
        kind = i % 5
        for ox in (-2*n, 0, 2*n):
            for oy in (-2*n, 0, 2*n):
                u, v = x+ox, y+oy
                if kind == 0:
                    d.polygon([(u+s*math.cos(t+q*2.094), v+s*math.sin(t+q*2.094)) for q in range(3)], outline=c, width=7)
                elif kind == 1:
                    d.line([(u+(q-3)*s*.32*math.cos(t)-(12 if q % 2 else -12)*math.sin(t), v+(q-3)*s*.32*math.sin(t)+(12 if q % 2 else -12)*math.cos(t)) for q in range(7)], fill=c, width=8, joint='curve')
                elif kind == 2:
                    d.arc([u-s, v-s, u+s, v+s], math.degrees(t), math.degrees(t)+210, fill=c, width=8)
                elif kind == 3:
                    d.ellipse([u-9, v-9, u+9, v+9], fill=c)
                    d.ellipse([u+18, v+4, u+28, v+14], fill=c)
                else:
                    d.rectangle([u-s*.6, v-5, u+s*.6, v+5], fill=c)
    im = np.asarray(a.resize((n, n), Image.LANCZOS), np.float32)
    noise = np.asarray(Image.fromarray((g.random((n, n))*255).astype(np.uint8)), np.float32)/255
    return arr(im*(.62+.42*noise[..., None])*(.72+.36*periodic(n, g, 4)[..., None]))


def sign(name, text, back, ink, w=256, h=44):
    @picture(name, w, h)
    def _(p):
        p.d.rectangle([0, 0, w, h], fill=back)
        for i in range(-2, 14):
            p.d.polygon([(i*24, h), (i*24+10, h), (i*24+10+h, 0), (i*24+h, 0)], fill=mixc(back, (255, 255, 255), .07))
        p.words(text, (w*.05, h*.10, w*.95, h*.90), 'poster', ink, shade=mixc(back, (0, 0, 0), .6))


for _n, _t, _b, _i in (('NEW', 'JUST IN', (230, 40, 60), WHITE), ('ACTION', 'ACTION', (220, 90, 20), WHITE), ('HORROR', 'HORROR', (20, 60, 30), (150, 250, 100)), ('COMEDY', 'COMEDY', (250, 200, 30), (90, 20, 60)),
                       ('DRAMA', 'TEARS', (60, 90, 160), WHITE), ('FUTURE', 'THE FUTURE', (20, 20, 60), (90, 240, 230)), ('CHILDREN', 'IN BED BY EIGHT', (60, 170, 110), WHITE),
                       ('WORLD', 'WORLD CINEMA (SHELF 2 OF 2)', (150, 30, 40), (250, 230, 190)), ('FACTS', 'THINGS THAT HAPPENED', (90, 96, 106), WHITE), ('ASK', 'ASK KELVIN', (20, 18, 24), YELLOW),
                       ('PICKS', 'STAFF PICKS (ONE STAFF)', (40, 90, 90), WHITE)):
    sign(f'vv_s_{_n}', _t, _b, _i)


def card(name, w, h, back, lines, ink=(30, 26, 40), head=None, face='print', seed=1, border=None):
    """What Kelvin writes with a thick pen. lines: (text, how high) ..."""
    @picture(name, w, h)
    def _(p):
        p.cloudy(back, .06, seed)
        if border:
            p.border(4, border, 4)
        y = h*.05
        total = sum(q for _, q in lines)
        for t, q in lines:
            hh = h*.90*q/total
            f, c, s = (face, ink, t)
            if t.startswith('#'):
                f, c, s = 'poster', head or ink, t[1:]
            p.words(s, (w*.07, y, w*.93, y+hh*.94), f, c)
            y += hh


card('vv_rules', 180, 250, (255, 236, 120), (('#PLEASE\nREWIND', 3.2), ('We can tell.', 1.1), ('It is not about\nthe tape.\nIt is about\nthe next person.', 3.6)), head=(190, 30, 40), border=(190, 30, 40))
card('vv_prices', 200, 250, (250, 250, 246), (('#THREE NIGHTS', 1.3), ('New  2.50\nOld  1.50\nWorld  1.00\n(please)', 3.4), ('#LATE', 1.), ('50p a night. I do not\nwant your 50p.\nI want the tape.', 2.6)), head=PURPLE, border=PURPLE)
card('vv_member', 180, 120, (170, 230, 240), (('#MEMBERS', 1.2), ('Bring a gas bill. Any gas\nbill. I am not the police.', 2.)), head=(20, 60, 120))
card('vv_late', 180, 240, (246, 246, 240), (('#STILL OUT', 1.4), ('Mr Dobbs, "Clouds over\nKingsmere", since 1994', 1.8), ('Hatch & Son, Beryl (1)\nand Beryl (2)', 1.8), ('The Vicarage,\n"The Damp"', 1.8), ('One of you has my pen.', 1.2)), head=(190, 30, 40), ink=(30, 40, 110))
card('vv_quiz', 200, 140, (250, 190, 220), (('#QUIZ', 1.), ('Which film has a man,\na boat and a mistake?\nAnswers to Kelvin.\nThere are nineteen.', 3.)), head=(130, 20, 90))
card('vv_row', 256, 96, (24, 18, 34), (('#THE FRONT ROW', 1.2), ('First minute free. The chair is\nworth more than the shop.', 1.4)), ink=(236, 226, 210), head=YELLOW)
card('vv_return', 200, 72, (250, 250, 246), (('#RETURNS', 1.2), ('Tapes only. Not letters. Not chips.', .8)), head=PURPLE)
card('vv_shut', 150, 100, (62, 24, 112), (('#OPEN', 1.6), ('or I would be at home.  K. Orr', .8)), ink=(240, 230, 250), head=YELLOW)
card('vv_closed', 150, 100, (62, 24, 112), (('#SHUT', 1.6), ('I am at home, watching one.  K. Orr', .8)), ink=(240, 230, 250), head=(240, 120, 190))
card('vv_note0', 120, 60, (255, 240, 130), (('I cried. In March.\nK.', 1.),), ink=(30, 40, 110))
card('vv_note1', 120, 60, (170, 240, 170), (('Better than it looks.\nIt would have to be. K.', 1.),), ink=(30, 40, 110))
card('vv_note2', 120, 60, (255, 180, 200), (('Do not ring me about\nthe ending. K.', 1.),), ink=(30, 40, 110))
card('vv_staff', 160, 64, (30, 26, 40), (('#STAFF ONLY', 1.2), ('This means me.', .9)), ink=(240, 230, 210), head=(240, 230, 210))
card('vv_corn', 128, 128, (220, 30, 40), (('#POP\nCORN', 2.4), ('60p. Sweet or\nyesterday\'s', 1.4)), ink=WHITE, head=YELLOW)


@picture('vv_label', 128, 72)
def _(p):
    """On the back of a tape: numbered by hand."""
    p.d.rectangle([0, 0, 128, 72], fill=(240, 238, 230))
    p.d.rectangle([0, 0, 128, 16], fill=PURPLE)
    p.words('VICTORY VIDEO', (6, 1, 122, 15), 'gill', YELLOW)
    p.words('No. 214', (6, 20, 80, 52), 'print', (30, 40, 110))
    p.lines((8, 56, 120, 68), 2, (150, 148, 150), 1)


@picture('vv_spines', 512, 104)
def _(p):
    """Thirty-two library cases side by side, as they stand behind the counter: numbers up their backs."""
    r = Random(5)
    for i in range(32):
        x = i*16
        c = r.choice(((30, 30, 34), (30, 30, 34), (36, 34, 40), (24, 24, 30), (50, 40, 90)))
        p.d.rectangle([x, 0, x+15, 104], fill=c)
        p.d.rectangle([x+15, 0, x+15, 104], fill=(8, 8, 10))
        t = Image.new('RGB', (60, 11), (238, 236, 226))
        q = Pen(60, 11)
        q.take(t)
        q.words(str(r.randrange(100, 499)), (3, 0, 30, 11), 'plain', (40, 40, 90))
        q.d.rectangle([34, 0, 60, 11], fill=r.choice(((230, 60, 50), (250, 200, 40), (60, 150, 80), (70, 110, 200), (230, 100, 160))))
        p.im.paste(t.rotate(90, expand=True), (x+2, 30))


@picture('vv_keys', 160, 64)
def _(p):
    """The front of the recorder under the set: a slot, a window that says 12:00."""
    p.d.rectangle([0, 0, 160, 64], fill=(26, 26, 30))
    p.d.rectangle([12, 8, 92, 28], fill=(8, 8, 10), outline=(70, 70, 76))
    p.d.rectangle([12, 18, 92, 19], fill=(60, 60, 66))
    p.d.rectangle([102, 8, 150, 26], fill=(4, 12, 10))
    p.words('12:00', (104, 9, 148, 25), 'slab', (70, 250, 200))
    for i in range(6):
        p.d.rounded_rectangle([14+i*23, 40, 32+i*23, 50], 3, fill=(80, 80, 88))
    p.lines((14, 55, 146, 60), 1, (120, 120, 126), 1)


@picture('vv_till', 128, 80)
def _(p):
    """A computer that knows who has what: green letters."""
    p.d.rectangle([0, 0, 128, 80], fill=(4, 16, 8))
    for i, t in enumerate(('VICTORY VIDEO', 'MEMBER  0214', 'OUT  1  OWES 0.50', 'NOTE  nice about it', 'REWOUND?  _')):
        p.words(t, (6, 4+i*15, 122, 17+i*15), 'type', (90, 250, 130), 13, 'left')


@picture('vv_stand', 256, 560)
def _(p):
    """Sergeant Pudding as large as life, in cardboard: what is black round him is cut away (places_trade gives him his outline)."""
    a = Art(256//2, 560//2, 4)
    a.sky((250, 220, 130), (240, 180, 70))
    c = (74, 88, 54)
    a.poly([(.20, 2.19), (.24, 1.40), (.76, 1.40), (.80, 2.19), (.54, 2.19), (.50, 1.62), (.46, 2.19)], c)
    for i in range(26):
        a.disc(a.r.uniform(.22, .78), a.r.uniform(1.42, 2.1), a.r.uniform(.03, .07), a.r.choice(((50, 64, 40), (110, 104, 70), (60, 50, 36))))
    a.poly([(.16, 1.42), (.12, .86), (.34, .74), (.66, .74), (.88, .86), (.84, 1.42)], c)
    for i in range(30):
        a.disc(a.r.uniform(.16, .84), a.r.uniform(.84, 1.40), a.r.uniform(.03, .07), a.r.choice(((50, 64, 40), (110, 104, 70), (60, 50, 36))))
    a.line([(.18, .90), (.80, 1.38)], (246, 242, 228), .085)              # an apron string over his shoulder, and eight teaspoons in it
    a.line([(.18, .90), (.80, 1.38)], (206, 214, 226), .012)
    for i in range(8):
        x, y = .225+i*.076, .935+i*.059
        a.line([(x+.030, y-.045), (x-.012, y+.018)], (150, 154, 164), .014)
        a.disc(x-.026, y+.036, .023, (206, 210, 218), .030)
        a.disc(x-.029, y+.033, .010, (244, 246, 250), .015)
    a.line([(.12, .92), (.05, 1.22), (.30, 1.34)], c, .13)
    a.line([(.88, .92), (.96, 1.20), (.66, 1.30)], c, .13)
    a.line([(.18, 1.46), (.90, 1.12)], (60, 60, 66), .05)                 # his ladle
    a.disc(.92, 1.10, .085, (170, 172, 180))
    a.disc(.30, 1.35, .06, (240, 196, 150))
    a.disc(.66, 1.30, .06, (240, 196, 150))
    sponge(a, .47, .46, .36)
    p.take(a.im.resize((256, 560), Image.LANCZOS))


@tile('rug_vv')
def _(n):
    """What lies before the front row: red, with a border that has been to Dundee."""
    g = np.random.default_rng(9)
    im = Image.new('RGB', (n, n), (120, 22, 34))
    d = ImageDraw.Draw(im)
    for i in range(0, n, 32):
        for j in range(0, n, 32):
            c = (150, 40, 46) if (i//32+j//32) % 2 else (96, 14, 28)
            d.polygon([(i+16, j+3), (i+29, j+16), (i+16, j+29), (i+3, j+16)], fill=c)
            d.ellipse([i+12, j+12, i+20, j+20], fill=(214, 170, 90))
    a = np.asarray(im, np.float32)
    return arr(a*(.72+.30*g.random((n, n)).astype(np.float32)[..., None])*(.8+.3*periodic(n, g, 4)[..., None]))
