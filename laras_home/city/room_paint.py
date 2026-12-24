"""Everything printed, painted or woven in the rooms (rooms.py). Own inventions, all of it: no brand, no cover, no face.

@picture(name, w, h) registers a drawing for faces of its own; @tile(name) one that repeats. sheet() packs the pictures
used into layers of 1024 x 1024, tiles into layers of 512 x 512. The rooms' own pictures are in the paint_*.py beside
their places; this file holds the tools and what several of them share.
"""
import math
from pathlib import Path
from random import Random

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

FONTS = Path('C:/Windows/Fonts')
FACE = dict(serif='georgiab.ttf', roman='timesbd.ttf', plain='arialbd.ttf', light='arial.ttf', slab='ROCKB.TTF', fat='COOPBL.TTF', script='BRUSHSCI.TTF', caps='COPRGTB.TTF', old='OLDENGL.TTF',
            book='BASKVILL.TTF', gill='GILB____.TTF', gillr='GIL_____.TTF', bodoni='BOD_B.TTF', poster='impact.ttf', type='courbd.ttf', garamond='GARABD.TTF', palace='palab.ttf', hand='segoesc.ttf',
            narrow='ARIALNB.TTF', italic='georgiai.ttf', print='segoepr.ttf', ko='malgunbd.ttf')
PICTURES, TILES = {}, {}
INK, PAPER, GOLD, CREAM = (24, 20, 18), (232, 224, 204), (214, 170, 84), (240, 230, 204)


def picture(name, w, h, **k):
    def keep(f):
        PICTURES[name] = (f, w, h, k)
        return f
    return keep


def tile(name, size=512):
    def keep(f):
        TILES[name] = (f, size)
        return f
    return keep


def font(face, size):
    for n in (FACE.get(face, face), 'georgiab.ttf'):
        if (FONTS/n).exists():
            return ImageFont.truetype(str(FONTS/n), max(4, int(size)))
    return ImageFont.load_default()


class Pen:
    """A canvas in its own pixels; words fit themselves into boxes."""

    def __init__(self, w, h, back=PAPER, seed=1):
        self.im = Image.new('RGB', (w, h), back)
        self.d = ImageDraw.Draw(self.im)
        self.w, self.h = w, h
        self.r = Random(seed)

    def take(self, im):
        self.im = im
        self.d = ImageDraw.Draw(im)
        return self

    def words(self, text, box, face='serif', ink=INK, size=400, align='centre', shade=None):
        x0, y0, x1, y1 = box
        f = None
        while size > 5:
            f = font(face, size)
            b = self.d.multiline_textbbox((0, 0), text, font=f, spacing=size*.12, align='center')
            if b[2]-b[0] <= x1-x0 and b[3]-b[1] <= y1-y0:
                break
            size = min(size-1, int(size*.95))
        b = self.d.multiline_textbbox((0, 0), text, font=f, spacing=size*.12, align='center')
        x = {'left': x0, 'right': x1-(b[2]-b[0])}.get(align, (x0+x1-(b[2]-b[0]))/2)-b[0]
        y = (y0+y1-(b[3]-b[1]))/2-b[1]
        kind = 'left' if align == 'left' else 'center'
        if shade:
            e = max(1, size*.05)
            self.d.multiline_text((x+e, y+e), text, font=f, fill=shade, spacing=size*.12, align=kind)
        self.d.multiline_text((x, y), text, font=f, fill=ink, spacing=size*.12, align=kind)
        return size

    def lines(self, box, n, ink, wide=2, ragged=.3, gap=.5):
        """Print too small to read."""
        x0, y0, x1, y1 = box
        for i in range(n):
            y = y0+(y1-y0)*(i+.5)/n
            x = x0
            end = x1 if i % 7 != 6 else x0+(x1-x0)*(1-ragged*self.r.random()-.2)
            while x < end:
                w = self.r.uniform(2, 7)*wide*1.6
                self.d.line([(x, y), (min(x+w, end), y)], fill=ink, width=wide)
                x += w+wide*(1+gap)

    def border(self, d, ink, width=2, round_=0):
        self.d.rounded_rectangle([d, d, self.w-1-d, self.h-1-d], round_, outline=ink, width=width)

    def fade(self, much=.12, dirt=.1, seed=3):
        """Years of light and smoke."""
        g = np.random.default_rng(seed)
        a = np.asarray(self.im, np.float32)
        a = a*(1-dirt*cloud(self.w, self.h, g)[..., None])
        a = a*(1-much)+np.array([206, 186, 148], np.float32)*much*(a.mean(2, keepdims=True)/255*.6+.4)
        return self.take(arr(a))

    def cloudy(self, colour, much=.3, seed=5):
        g = np.random.default_rng(seed)
        return self.take(arr(np.array(colour, np.float32)*(1-much/2+much*cloud(self.w, self.h, g)[..., None])))


def arr(a):
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))


def cloud(w, h, g, first=4, octaves=5):
    out, k, s = np.zeros((h, w), np.float32), 1., 0.
    for o in range(octaves):
        n = first*2**o
        q = Image.fromarray((g.random((max(2, n*h//max(w, h)+1), max(2, n*w//max(w, h)+1)))*255).astype(np.uint8)).resize((w, h), Image.BICUBIC)
        out += np.asarray(q, np.float32)/255*k
        s += k
        k *= .55
    return out/s


def periodic(n, g, first=4, octaves=5):
    """The same without an edge."""
    out, k, s = np.zeros((n, n), np.float32), 1., 0.
    for o in range(octaves):
        m = min(first*2**o, n)
        a = np.pad(g.random((m, m)).astype(np.float32), 4, mode='wrap')
        q = Image.fromarray((a*255).astype(np.uint8)).resize(((m+8)*n//m, (m+8)*n//m), Image.BICUBIC)
        e = 4*n//m
        out += np.asarray(q, np.float32)[e:e+n, e:e+n]/255*k
        s += k
        k *= .55
    return out/s


def relief(h, k=1.):
    """Light from the upper left on heights that repeat."""
    return (np.roll(h, -1, 0)-np.roll(h, 1, 0)+np.roll(h, -1, 1)-np.roll(h, 1, 1))*k


def mixc(a, b, t):
    return tuple(int(x+(y-x)*t) for x, y in zip(a, b))


def etching(w, h, seed, kind='ship', ink=(52, 40, 30), paper=(222, 208, 176)):
    """A harbour or a town, hatched as on a copper plate."""
    r = Random(seed)
    p = Pen(w, h, paper, seed)
    d = p.d
    horizon = h*r.uniform(.56, .66)
    for i in range(int(h/5)):                               # sky and water, line on line
        y = i*5+r.random()*2
        t = y/horizon
        x = 0
        while x < w:
            if y < horizon:
                l = r.uniform(10, 60)*(1.2-t*.6)
                if r.random() < .34*(1.15-t):
                    d.line([(x, y), (x+l, y+r.uniform(-1, 1))], fill=mixc(paper, ink, .35), width=1)
                x += l+r.uniform(3, 30)
            else:
                l = r.uniform(8, 46)
                if r.random() < .6:
                    d.line([(x, y), (x+l, y+r.uniform(-1.5, 1.5))], fill=mixc(paper, ink, .45+.4*r.random()), width=1)
                x += l+r.uniform(2, 14)
    dark = mixc(paper, ink, .9)
    if kind == 'ship':
        for k in range(r.choice((1, 2))):
            c, s = w*(.38+.34*k*r.uniform(.8, 1.2)), h*(.32 if k == 0 else .18)
            y = horizon+h*(.10 if k == 0 else .02)
            d.polygon([(c-s*.95, y-s*.16), (c+s*.9, y-s*.12), (c+s*.72, y+s*.10), (c-s*.75, y+s*.10)], fill=dark)
            d.line([(c+s*.9, y-s*.12), (c+s*1.35, y-s*.34)], fill=dark, width=2)
            for m, tall in ((-.5, 1.15), (0, 1.35), (.45, 1.2)):
                x = c+s*m
                d.line([(x, y-s*.1), (x, y-s*tall)], fill=dark, width=2)
                for q in range(3):
                    yy, half = y-s*tall*(.42+.24*q), s*(.24-.05*q)
                    d.polygon([(x-half, yy), (x+half, yy), (x+half*.8, yy-s*.24), (x-half*.8, yy-s*.24)], fill=mixc(paper, ink, .10), outline=dark)
                    for z in range(4):
                        d.line([(x-half+z*half*.5, yy), (x-half*.8+z*half*.42, yy-s*.24)], fill=mixc(paper, ink, .4), width=1)
                d.line([(x, y-s*tall), (x+s*.4, y-s*.12)], fill=mixc(paper, ink, .6), width=1)
    else:
        x = 0
        while x < w:
            t, l = r.uniform(.10, .24)*h, r.uniform(14, 42)
            y = horizon+h*.03
            d.polygon([(x, y), (x, y-t), (x+l/2, y-t-l*.5), (x+l, y-t), (x+l, y)], fill=mixc(paper, ink, r.uniform(.35, .75)), outline=dark)
            for q in range(int(t/12)):
                d.point([(x+l*.3, y-6-q*12), (x+l*.7, y-6-q*12)], fill=paper)
            x += l
        c = w*r.uniform(.3, .7)
        d.rectangle([c-w*.035, horizon-h*.42, c+w*.035, horizon], fill=mixc(paper, ink, .6), outline=dark)
        d.polygon([(c-w*.04, horizon-h*.42), (c, horizon-h*.60), (c+w*.04, horizon-h*.42)], fill=dark)
    p.border(3, mixc(paper, ink, .8), 2)
    return p.im


def label(name, w, h, back, ink, big, small='', face='serif', band=None, seed=1):
    """A bottle, a tin, a packet."""
    @picture(name, w, h)
    def _(p):
        p.d.rectangle([0, 0, w, h], fill=back)
        if band:
            p.d.rectangle([0, h*.62, w, h*.80], fill=band)
        p.border(max(2, w//60), ink, max(1, w//90))
        p.words(big, (w*.08, h*.10, w*.92, h*.58), face, ink)
        if small:
            p.words(small, (w*.1, h*.63, w*.9, h*.79), 'gillr' if band is None else 'gill', ink if band is None else back)
        p.lines((w*.2, h*.84, w*.8, h*.94), 2, ink, 1)
        p.fade(.06, .06, seed)


def fascia(name, text, back, ink, face='bodoni', w=1024, h=112, extra=''):
    """A name board as broad as the shop."""
    @picture(name, w, h)
    def _(p):
        p.cloudy(back, .24, len(text))
        side = 0
        if extra:
            side = w*.22
            for a, b in ((w*.02, w*.20), (w*.80, w*.98)):
                p.words(extra, (a, h*.3, b, h*.7), 'caps', ink)
        p.words(text, (side+w*.03, h*.12, w-side-w*.03, h*.88), face, ink, shade=mixc(back, (0, 0, 0), .7))


# ==================================================================================================== tiles several rooms use
def flags(n, seed, k, colour, spread=.2, gap=(46, 40, 34), joint=3, cloudy=.36):
    """Square tiles of one clay."""
    g = np.random.default_rng(seed)
    a = np.zeros((n, n, 3), np.float32)
    s = n//k
    for i in range(k):
        for j in range(k):
            c = colour(i, j) if callable(colour) else colour
            a[i*s:(i+1)*s, j*s:(j+1)*s] = np.array(c, np.float32)*g.uniform(1-spread, 1+spread*.6)+g.uniform(-5, 5, 3)
    a *= 1-cloudy/2+cloudy*periodic(n, g, 8)[..., None]
    y, x = np.mgrid[0:n, 0:n]
    e = np.minimum(np.minimum(x % s, s-1-x % s), np.minimum(y % s, s-1-y % s))
    return arr(np.where(e[..., None] < joint, np.array(gap, np.float32), a*(1-.22*np.exp(-e/6.))[..., None]))


def planking(n, seed, colour, narrow=62, broad=96, dark=.75, nails=True):
    """Boards along v."""
    g = np.random.default_rng(seed)
    a = np.zeros((n, n, 3), np.float32)
    x = 0
    while x < n:
        w = min(n-x, int(g.integers(narrow, broad)))
        if n-x-w < 40:
            w = n-x
        c = np.array(colour, np.float32)*g.uniform(.78, 1.16)
        grain = np.asarray(arr(periodic(n, g, 3, 6)*255).resize((n, n*6)).crop((0, 0, n, n)), np.float32)/255
        b = c*(.72+.55*grain[:, x:x+w])[..., None]
        k = np.arange(w)
        b *= (1-dark*np.exp(-np.minimum(k, w-1-k)/1.8))[None, :, None]
        a[:, x:x+w] = b
        cut = int(g.integers(20, n-20))
        a[cut:cut+3, x:x+w] *= .3
        for q in (14, w-16) if nails else ():
            for s in (-9, 11):
                a[(cut+s) % n:(cut+s) % n+4, x+q:x+q+4] *= .4
        x += w
    return arr(a*(.85+.3*periodic(n, g, 5)[..., None]))


@tile('quarry')
def _(n):
    return flags(n, 8, 4, (112, 50, 34), .24)


@tile('oldboards')
def _(n):
    return planking(n, 12, (66, 44, 28))


@tile('plaster')
def _(n):
    g = np.random.default_rng(21)
    s = relief(periodic(n, g, 6, 6), 2.6)
    return arr(np.array([220, 210, 190], np.float32)*(1+s[..., None])*(.82+.30*periodic(n, g, 3)[..., None]))


@tile('whitewash')
def _(n):
    g = np.random.default_rng(23)
    s = relief(periodic(n, g, 8, 6), 3.2)
    return arr(np.array([226, 222, 210], np.float32)*(1+s[..., None])*(.86+.24*periodic(n, g, 3)[..., None]))


@tile('leather')
def _(n):
    g = np.random.default_rng(22)
    s = relief(periodic(n, g, 24, 4), 1.8)
    return arr(np.array([200, 200, 200], np.float32)*(1+s[..., None])*(.8+.36*periodic(n, g, 3)[..., None]))


@tile('anaglypta')
def _(n):
    """Embossed paper under brown years of smoke."""
    g = np.random.default_rng(7)
    y, x = np.mgrid[0:n, 0:n]/n*math.tau
    h = np.sin(x*8)*np.sin(y*8)+.5*np.cos(x*4+np.sin(y*4)*1.5)*np.cos(y*4)
    s = np.roll(h, -2, 0)-np.roll(h, 2, 0)+np.roll(h, -2, 1)-np.roll(h, 2, 1)
    return arr(np.array([206, 184, 142], np.float32)*(1+.28*s[..., None])*(.80+.36*periodic(n, g, 3)[..., None]))


# ==================================================================================================== sheets
def draw(name):
    f, w, h, _ = PICTURES[name]
    p = Pen(w, h, seed=sum(map(ord, name)))
    f(p)
    return p.im.convert('RGB')


def sheet(used, side=1024):
    """(layers, {name: (layer, u0, v0, u1, v1)}) of the pictures used."""
    layers, at, shelves = [], {}, []
    for n in sorted(used, key=lambda n: (-PICTURES[n][2], -PICTURES[n][1], n)):
        im = draw(n)
        w, h = im.size
        place = next((s for s in shelves if s[3] >= h+4 and s[1]+w+4 <= side), None)
        if place is None:
            low = [max((s[2]+s[3] for s in shelves if s[0] == i), default=0) for i in range(len(layers))]
            i = next((i for i, y in enumerate(low) if y+h+4 <= side), None)
            if i is None:
                i = len(layers)
                layers.append(Image.new('RGB', (side, side)))
                low.append(0)
            place = [i, 0, low[i], h+4]
            shelves.append(place)
        l, x, y = place[:3]
        layers[l].paste(im.resize((w+4, h+4)), (x, y))
        layers[l].paste(im, (x+2, y+2))
        place[1] += w+4
        at[n] = (l, (x+2.5)/side, (y+2.5)/side, (x+w+1.5)/side, (y+h+1.5)/side)
    return layers, at


def tiles(used):
    names = sorted(used)
    return [TILES[n][0](512).convert('RGB') for n in names], {n: i for i, n in enumerate(names)}


_mean = {}


def average(what):
    """Mean colour (linear) of ('pic', name) or ('tile', name)."""
    if what not in _mean:
        im = TILES[what[1]][0](512) if what[0] == 'tile' else draw(what[1])
        a = np.asarray(im, np.float32).reshape(-1, 3)/255
        _mean[what] = tuple(float(v) for v in (a**2.2).mean(0))
    return _mean[what]
