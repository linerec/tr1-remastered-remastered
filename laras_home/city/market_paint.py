"""What lies on the market's stalls, as two pictures of 4 x 4 cells: 'goods' to eat, 'wares' for everything else.

Things are set down as rounded bodies on a field of heights, so their light, their roundness and what they shade come out
of one drawing. Colour carries the cut-out in alpha, the second half of a picture normal, roughness and occlusion, as
textures.py wants them. python -B -I run.py market_paint OUT.png shows both. Names, titles and prices are nobody's.
"""
import math
from functools import lru_cache
from random import Random

import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy.ndimage import gaussian_filter

N, CELL, FINE = 1024, 256, 2
GOODS = ['apple', 'russet', 'orange', 'lemon', 'tomato', 'potato', 'carrot', 'sprout', 'onion', 'plum', 'strawberry', 'skins', 'ice', 'fish', 'bread', 'cheese']
WARES = ['spines', 'hardbacks', 'sleeves', 'floral', 'check', 'stripe', 'paisley', 'towel', 'cards', 'covers', 'records', 'plate', 'tools', 'buttons', 'slate', 'knit']
SKINS = ['apple', 'russet', 'orange', 'lemon', 'tomato', 'potato', 'onion', 'plum', 'strawberry', 'mushroom', 'egg', 'sprout', 'cabbage', 'cauliflower', 'melon', 'lettuce']
EDGE = 3.                                                   # pixels that belong to a cell and are not shown


def uv(name, i=0, n=1, m=None):
    """(left, bottom, right, top) of a cell, or of its i-th part of n x m (from the upper left)."""
    m = m or n
    k = GOODS.index(name) if name in GOODS else WARES.index(name)
    x, y, w, h = k % 4*CELL+i % n*CELL/n, k//4*CELL+i//n*CELL/m, CELL/n, CELL/m
    e = EDGE if n == 1 else 1.
    return (x+e)/N, 1-(y+h-e)/N, (x+w-e)/N, 1-(y+e)/N


class Field:
    """A cell while it is drawn: heights in cells, colours 0..1 as the eye has them."""

    def __init__(self, ground=(.2, .16, .12), rough=.8, seed=1, clear=False):
        n = self.n = CELL*FINE
        self.z = np.zeros((n, n), np.float32)
        self.rgb = np.tile(np.array(ground, np.float32), (n, n, 1))
        self.rough = np.full((n, n), rough, np.float32)
        self.a = np.full((n, n), 0. if clear else 1., np.float32)
        self.g = np.random.default_rng(seed)
        q = self.g.random((64, 64)).astype(np.float32)
        self.noise = np.asarray(Image.fromarray(q).resize((n, n), Image.BICUBIC))

    def blob(self, x, y, a, b=None, h=None, turn=0., z=0., colour=(.7, .2, .1), rough=.4, power=2.):
        """A round body with its middle at x, y, half sizes a, b, height h; colour: a value or f(u, v, w, noise) -> rgb, u v w in the body, -1..1."""
        b, h, n = b or a, h or a, self.n
        r = max(a, b)*1.05
        x0, x1, y0, y1 = (int(np.clip(v*n, 0, n)) for v in (x-r, x+r, y-r, y+r))
        if x1 <= x0 or y1 <= y0:
            return
        X, Y = np.meshgrid((np.arange(x0, x1)+.5)/n-x, (np.arange(y0, y1)+.5)/n-y)
        c, s = math.cos(turn), math.sin(turn)
        u, v = (X*c+Y*s)/a, (-X*s+Y*c)/b
        d = np.abs(u)**power+np.abs(v)**power
        w = np.sqrt(np.clip(1-d, 0, 1))
        top = z+h*w
        s_ = np.s_[y0:y1, x0:x1]
        on = (d < 1) & (top > self.z[s_])
        col = colour(u, v, w, np.roll(self.noise, int(x*999), 1)[s_]) if callable(colour) else np.broadcast_to(np.array(colour, np.float32), u.shape+(3,))
        self.z[s_] = np.where(on, top, self.z[s_])
        self.rgb[s_] = np.where(on[..., None], col, self.rgb[s_])
        self.rough[s_] = np.where(on, rough, self.rough[s_])
        self.a[s_] = np.where(on, 1., self.a[s_])

    def done(self, deep=1., shade=.75):
        """-> colour (4), shape (4), at the cell's size"""
        n, z = self.n, self.z
        dx, dy = np.gradient(z*n, axis=1)*deep, np.gradient(z*n, axis=0)*deep
        if self.a.min() < .5:                               # no cliffs at a cut-out's edge
            dx, dy = np.clip(dx, -1.5, 1.5), np.clip(dy, -1.5, 1.5)
        dx, dy = np.clip(dx, -2.5, 2.5), np.clip(dy, -2.5, 2.5)
        l = np.sqrt(dx*dx+dy*dy+1)
        ao = np.clip(1-shade*np.clip((gaussian_filter(z, n*.03)-z)*26, 0, 1), .12, 1)
        half = lambda f: f.reshape(CELL, FINE, CELL, FINE, *f.shape[2:]).mean((1, 3))
        c = np.dstack([half(self.rgb*(.35+.65*ao)[..., None]), half(self.a)])
        return c, np.dstack([half(.5-dx/l*.5), half(.5+dy/l*.5), half(self.rough), half(ao)])


def mix(a, b, t):
    t = np.asarray(t)[..., None]
    return np.asarray(a, np.float32)*(1-t)+np.asarray(b, np.float32)*t


def step(x, a, b):
    t = np.clip((x-a)/(b-a), 0, 1)
    return t*t*(3-2*t)


# ------------------------------------------------------------------------------------------------- what grows
def skin(kind, r):
    """-> colour function, roughness; one fruit is not quite like the next."""
    k, a = r.uniform(.88, 1.08), r.random()*6.28

    def pit(u, v, w, dark, wide=.16):                       # the hollow with its stalk
        return step(np.hypot(u-.12*math.cos(a), v-.12*math.sin(a)), 0., wide)*(1-dark)+dark
    if kind == 'apple':
        blush = r.uniform(-.5, .4)
        return lambda u, v, w, q: mix((.74, .66, .22), (.66, .09, .08), step(u*math.cos(a)+v*math.sin(a)+.5*np.sin(np.arctan2(v, u)*23+q*4)*.35+q*.5, blush-.6, blush+.5))*(k*pit(u, v, w, .3))[..., None], .28
    if kind == 'russet':
        return lambda u, v, w, q: mix((.52, .66, .20), (.62, .70, .26), q)*(k*pit(u, v, w, .3))[..., None], .28
    if kind in ('orange', 'lemon'):
        c = (.90, .45, .06) if kind == 'orange' else (.90, .78, .14)
        return lambda u, v, w, q: np.array(c, np.float32)*(k*(.93+.14*np.sin(u*61+q*9)*np.sin(v*57+q*7))*(1-.7*(np.hypot(u-.2*math.cos(a), v-.2*math.sin(a)) < .06)))[..., None], .42
    if kind == 'tomato':
        def f(u, v, w, q):
            t, d = np.arctan2(v, u)+a, np.hypot(u, v)
            return mix(np.array((.76, .12, .06), np.float32)*k, (.20, .36, .10), (d < .13+.20*np.clip(np.cos(t*5), 0, 1)**3)*1.)
        return f, .22
    if kind == 'potato':
        return lambda u, v, w, q: mix((.60, .47, .29), (.44, .32, .19), step(q+.3*np.sin(u*9+a)*np.sin(v*11), .5, .9))*k, .85
    if kind == 'onion':
        return lambda u, v, w, q: mix((.66, .38, .13), (.50, .24, .08), .5+.5*np.sin(np.arctan2(v, u+.2)*19+q*5))*k*(.6+.4*step(np.hypot(u, v), 0, .2))[..., None], .35
    if kind == 'plum':
        return lambda u, v, w, q: mix((.22, .07, .20), (.45, .38, .52), step(q+w*.4, .6, 1.2)*.6)*k*(1-.35*(np.abs(v+.1*np.sin(u*3)) < .07))[..., None], .45
    if kind == 'strawberry':
        def f(u, v, w, q):
            c = np.array((.72, .06, .06), np.float32)*k
            s = (np.sin(u*21+3*np.sin(v*7))*np.sin(v*23)) > .82
            return mix(mix(c, (.80, .62, .24), s*.7), (.24, .42, .10), ((u < -.62) & (np.sin(np.arctan2(v, u+1)*9) > -.3))*1.)
        return f, .3
    if kind == 'mushroom':
        return lambda u, v, w, q: mix((.86, .81, .72), (.66, .56, .44), step(q, .5, 1.))*k, .7
    if kind == 'egg':
        c = r.choice(((.72, .47, .31), (.80, .58, .42), (.66, .41, .26)))
        return lambda u, v, w, q: np.broadcast_to(np.array(c, np.float32)*k, u.shape+(3,)), .55
    if kind == 'melon':
        return lambda u, v, w, q: mix((.62, .62, .26), (.80, .78, .56), (np.abs(np.sin(u*13+q*6)*np.sin(v*13+q*5)) < .22)*1.)*k, .6
    # Heads: leaves round a middle.
    c0, c1, turns = dict(sprout=((.46, .60, .20), (.24, .38, .10), 5), cabbage=((.56, .70, .36), (.22, .40, .18), 7), cauliflower=((.90, .88, .76), (.40, .56, .22), 7),
                         lettuce=((.62, .76, .26), (.30, .50, .10), 9))[kind]

    def head(u, v, w, q):
        d, t = np.hypot(u, v), np.arctan2(v, u)
        vein = np.abs(np.sin(t*turns*.5+d*3+a)) < .06
        fold = .5+.5*np.sin(d*13+np.sin(t*turns+a)*2.2+q*3)
        c = mix(c0, c1, np.clip(step(d, .35, 1.)*.8+fold*.35, 0, 1))
        if kind == 'cauliflower':
            c = np.where((d < .62+.08*np.sin(t*7+a))[..., None], np.array(c0, np.float32)*(.82+.18*np.sin(u*37+q*6)*np.sin(v*41+q*5))[..., None], c)
        return mix(c, np.minimum(1, np.array(c0, np.float32)*1.25), vein*.6*(d > .3))*k
    return head, .55


def heap(kind, seed, size, tall=1., ground=(.10, .09, .06), long=1.):
    """A tray full of one thing. size: its half size in cells."""
    f, r = Field(ground, seed=seed), Random(seed)
    for layer in range(3):
        d = size*1.72
        n = int(1/d)+2
        for i in range(n+1):
            for j in range(int(n*1.16)+1):
                x, y = (i+(j % 2)*.5-.5)*d+r.gauss(0, size*.22)+layer*size*.7, j*d*.866-size*.5+r.gauss(0, size*.22)
                c, rough = skin(kind, r)
                f.blob(x, y, size*r.uniform(.88, 1.1)*long, size*r.uniform(.88, 1.06), size*tall, r.random()*6.28, layer*size*.55+r.uniform(-.2, .2)*size, c, rough)
    return f.done()


def carrots():
    f, r = Field((.12, .10, .06), seed=7), Random(7)
    for k in range(90):
        x, y, t = r.random(), .06+.98*(k/90), r.gauss(0, .16)
        c = np.array((.86, .36, .06), np.float32)*r.uniform(.85, 1.08)
        for i in range(24):                                 # a root, thinner towards its end
            q = i/23
            f.blob(x+math.cos(t)*.25*(q-.5), y+math.sin(t)*.25*(q-.5), .030, .021*(1-.62*q), .021*(1-.6*q), t, k*.0012, lambda u, v, w, n, c=c: c*(.9+.14*np.sin(u*9+n*9))[..., None], .5)
    return f.done()


# ------------------------------------------------------------------------------------------------- what is made, or caught
def ice():
    f, r = Field((.62, .70, .74), .15, 3), Random(3)
    for k in range(900):
        s = r.uniform(.012, .028)
        f.blob(r.random(), r.random(), s, s*r.uniform(.6, 1), s*.9, r.random()*6, r.random()*.02, tuple(np.array((.80, .87, .90))*r.uniform(.86, 1.12)), r.uniform(.05, .2), 5.)
    return f.done(.8, .5)


def fish():
    """Five, one below the other, heads to the left: two of one kind, a flat one, two of a third."""
    f, r = Field((.6, .6, .6), .25, 5, clear=True), Random(5)
    for k in range(5):
        y = .1+.2*k
        kind = (0, 1, 2, 0, 1)[k]
        fat = (.062, .050, .088)[kind]
        lo, hi = (((.16, .24, .30), (.78, .80, .80)), ((.44, .42, .38), (.86, .84, .80)), ((.34, .27, .18), (.44, .36, .25)))[kind]

        def side(u, v, w, q, lo=lo, hi=hi, kind=kind):
            c = mix(lo, hi, step(v+.1*np.sin(u*3), -.25, .35) if kind < 2 else q)
            if kind == 0:                                   # its back is barred
                c = np.where(((np.sin(u*34+3*np.sin(v*5)) > .1) & (v < .02))[..., None], np.array((.05, .09, .12), np.float32), c)
            if kind == 2:
                c = np.where((np.sin(u*17+2)*np.sin(v*11+u*5) > .8)[..., None], np.array((.74, .36, .12), np.float32), c)
            scale = .94+.08*np.sin(u*150+np.sin(v*70))
            c = c*scale[..., None]
            c = np.where((np.abs(u+.62-.06*v*v) < .012)[..., None], c*.5, c)                     # the gill
            e = np.hypot((u+.80)*(.40/fat)*.55, v+.12)
            return np.where((e < .30)[..., None], np.where((e < .17)[..., None], 0., .75)*np.ones(3, np.float32), c)
        f.blob(.40, y, .385, fat, fat*.55, 0, 0, side, .16)
        for s in (-1, 1):                                   # the tail
            f.blob(.86, y+s*fat*.52, .115, .024, .012, s*.45, 0, tuple(np.array(lo)*.9), .3)
        f.blob(.80, y, .06, fat*.35, .014, 0, 0, tuple(np.array(lo)), .3)
        f.blob(.42, y-fat*.92, .10, .016, .008, -.1, 0, tuple(np.array(lo)*.8), .4)
    return f.done(1., .3)


def bread():
    """2 x 2: a cob, a tin loaf's top, a floured bap, a long loaf with cuts."""
    f = Field((.5, .3, .14), .75, 9)
    crust = lambda u, v, w, q: mix((.42, .21, .08), (.76, .50, .24), step(q*.7+w*.45, .3, 1.))
    f.blob(.25, .25, .30, .30, .10, 0, 0, crust, .7, 6)
    f.blob(.25, .25, .23, .23, .16, 0, 0, crust, .7)
    for t in (-.09, 0, .09):
        f.blob(.25, .25+t, .15, .013, .012, .1, .14, (.88, .72, .46), .8)
    f.blob(.75, .25, .30, .30, .10, 0, 0, lambda u, v, w, q: mix((.55, .30, .12), (.70, .42, .18), q), .55, 6)
    f.blob(.75, .25, .235, .17, .12, 0, 0, lambda u, v, w, q: mix((.40, .19, .07), (.72, .43, .18), step(q*.5+w*.6, .3, 1.)), .5, 3.4)
    f.blob(.25, .75, .30, .30, .08, 0, 0, (.82, .72, .54), .9, 6)
    f.blob(.25, .75, .235, .235, .13, 0, 0, lambda u, v, w, q: mix((.74, .53, .30), (.93, .89, .80), step(q+.4*w, .45, 1.)), .95)
    f.blob(.75, .75, .30, .30, .08, 0, 0, crust, .7, 6)
    f.blob(.75, .75, .25, .10, .10, 0, 0, crust, .55, 2.6)
    for i in range(5):
        f.blob(.57+.09*i, .75, .055, .016, .014, .75, .085, (.90, .76, .50), .8)
    # Each part to its own quarter.
    return f.done(1., .5)


def cheese():
    """2 x 2: a cloth-bound rind, a pale cut face, one with blue veins, a bloomy white one."""
    f = Field((.6, .5, .3), .7, 11)
    n, q = f.n, f.noise
    q2 = np.roll(q, 77, 0)
    h = n//2
    parts = [mix((.52, .40, .24), (.70, .60, .42), q), mix((.90, .74, .36), (.94, .80, .46), q), mix((.90, .87, .74), (.95, .92, .82), q), mix((.92, .90, .84), (.84, .80, .68), step(q, .55, .95))]
    X, Y = np.meshgrid(np.arange(n), np.arange(n))
    vein = np.abs(np.sin(X*.045+q*9)*np.sin(Y*.05+q2*8)) < .10
    parts[2] = np.where(vein[..., None], np.array((.26, .36, .42), np.float32), parts[2])
    parts[0] = parts[0]*(1-.18*((X//3+Y//3) % 2))[..., None]
    for i, p in enumerate(parts):
        s = np.s_[i//2*h:(i//2+1)*h, i % 2*h:(i % 2+1)*h]
        f.rgb[s] = p[s]
    f.z = q*.006
    return f.done(1., 0.)


def skins():
    f, r = Field((.1, .1, .1), seed=13), Random(13)
    for i, k in enumerate(SKINS):
        c, rough = skin(k, r)
        x, y = (i % 4+.5)/4, (i//4+.5)/4
        f.blob(x, y, .1249, .1249, .001, 0, .001, c, rough, 30)                                  # colour to the very edge
        f.blob(x, y, .122, .122, .012 if k not in ('cabbage', 'lettuce', 'cauliflower') else .02, 0, .001, c, rough)
    return f.done(.35, 0.)


# ------------------------------------------------------------------------------------------------- what is printed, woven, turned
HUES = [(.62, .14, .12), (.14, .26, .44), (.80, .62, .18), (.16, .36, .24), (.78, .74, .64), (.30, .18, .34), (.12, .12, .13), (.84, .42, .16), (.40, .58, .62), (.66, .30, .38), (.88, .86, .80)]


@lru_cache(maxsize=None)
def font(size, name='arialbd'):
    try:
        return ImageFont.truetype(f'C:/Windows/Fonts/{name}.ttf', size)
    except OSError:
        return ImageFont.load_default()


class Paper(Field):
    """A flat cell, drawn with a pen."""

    def __init__(self, ground=(1, 1, 1), rough=.7, seed=1, clear=False):
        super().__init__(ground, rough, seed, clear)
        self.im = Image.new('RGB', (self.n, self.n), tuple(int(v*255) for v in ground))
        self.d = ImageDraw.Draw(self.im)

    def rect(self, x0, y0, x1, y1, c, z=None):
        n = self.n
        self.d.rectangle([x0*n, y0*n, x1*n-1, y1*n-1], fill=tuple(int(min(1, max(0, v))*255) for v in c))
        if z is not None:
            self.z[int(y0*n):int(y1*n), int(x0*n):int(x1*n)] = z

    def text(self, x, y, s, size, c=(0, 0, 0), name='arialbd', turn=0):
        """Centred on x, y."""
        f = font(max(5, int(size*self.n)), name)
        b = f.getbbox(s)
        q = Image.new('L', (b[2]-b[0]+4, b[3]-b[1]+4), 0)
        ImageDraw.Draw(q).text((2-b[0], 2-b[1]), s, font=f, fill=255)
        q = q.rotate(turn, expand=True, resample=Image.BICUBIC)
        self.im.paste(tuple(int(v*255) for v in c), (int(x*self.n-q.width/2), int(y*self.n-q.height/2)), q)

    def done(self, deep=1., shade=.75):
        self.rgb = np.asarray(self.im, np.float32)/255
        return super().done(deep, shade)


WORDS = ('THE SLOW TIDE', 'A HARBOUR YEAR', 'GARDEN BIRDS', 'FERRIES', 'PLAIN COOKING', 'THE LAST LIFT', 'KNOTS', 'WINTER GREENS', 'TALES', 'MAPS', 'THE GREEN GATE', 'ENGINES', 'PASTRY',
         'OLD KINGSMERE', 'STARS', 'JAM AND CO', 'THE COLD LAMP', 'SEAWEED', 'A SMALL MURDER', 'CHESS', 'CORAL', 'MR FINCH', 'FIVE AUNTS', 'HEDGEROWS')


def spines(seed, wide, name):
    """Backs of books, two shelves of them, standing."""
    p, r = Paper((.05, .04, .03), .6, seed), Random(seed)
    for row in range(2):
        x = 0.
        while x < 1:
            w, h = r.uniform(*wide), r.uniform(.80, .97)
            c = np.array(r.choice(HUES))*r.uniform(.75, 1.08)
            y0, y1 = row*.5+.5*(1-h), row*.5+.5
            p.rect(x, y0, min(1, x+w-.003), y1, c, r.uniform(.006, .02))
            ink = (.95, .92, .84) if c.mean() < .5 else (.12, .1, .1)
            if name == 'hardbacks':
                for t in (.12, .16, .84):
                    p.rect(x, y0+(y1-y0)*t, min(1, x+w-.003), y0+(y1-y0)*t+.006, (.80, .64, .30))
            elif r.random() < .5:
                p.rect(x, y1-.09, min(1, x+w-.003), y1-.05, np.array(r.choice(HUES)))
            s = r.choice(WORDS)
            p.text(x+w/2, (y0+y1)/2-.02, s, min(w*.62, .62/len(s)), ink, 'georgiab' if name == 'hardbacks' else r.choice(('arialbd', 'georgia', 'impact')), 90)
            x += w
    return p.done(2.)


def sleeves():
    """Records in a crate as one sees them from above, their upper edges."""
    p, r = Paper((.08, .07, .06), .5, 21), Random(21)
    y = 0.
    while y < 1:
        h = r.uniform(.008, .016)
        p.rect(0, y, 1, y+h-.003, np.array(r.choice(HUES))*r.uniform(.8, 1.1), r.uniform(.0, .02))
        if r.random() < .07:                                # a divider with a word on it
            p.rect(0, y, 1, y+.035, (.90, .87, .76), .03)
            p.text(r.uniform(.15, .8), y+.017, r.choice(('SOUL', 'JAZZ', 'FOLK', '7 INCH', 'BRASS', 'LPs £3', 'SKA', 'CHOIRS')), .035)
            h = .038
        y += h
    return p.done(2.)


def covers(seed, n, sleeve):
    """n x n fronts of books or of records."""
    p, r = Paper((.1, .1, .1), .45, seed), Random(seed)
    d = 1/n
    for i in range(n*n):
        x, y = i % n*d, i//n*d
        a, b, c = (np.array(v) for v in r.sample(HUES, 3))
        p.rect(x, y, x+d, y+d, a)
        k = r.randrange(4)
        px = p.n
        if k == 0:
            for t in range(5):
                q = d*(.44-.08*t)
                p.d.ellipse([(x+d/2-q)*px, (y+d*.55-q)*px, (x+d/2+q)*px, (y+d*.55+q)*px], fill=tuple(int(v*255) for v in (b if t % 2 else c)))
        elif k == 1:
            for t in range(7):
                p.d.polygon([((x+d*t/7)*px, (y+d)*px), ((x+d*(t+.5)/7)*px, (y+d*r.uniform(.3, .7))*px), ((x+d*(t+1)/7)*px, (y+d)*px)], fill=tuple(int(v*255) for v in (b if t % 2 else c)))
        elif k == 2:
            p.rect(x, y+d*.52, x+d, y+d, b)
            p.d.ellipse([(x+d*.6)*px, (y+d*.32)*px, (x+d*.85)*px, (y+d*.57)*px], fill=tuple(int(v*255) for v in c))
        else:
            for t in range(4):
                p.rect(x+d*(.12+.2*t), y+d*r.uniform(.35, .6), x+d*(.26+.2*t), y+d*.92, b if t % 2 else c)
        s = r.choice(WORDS)
        p.text(x+d/2, y+d*.15, s, d*min(.17, 1.45/len(s)), (.96, .94, .88) if a.mean() < .5 else (.1, .1, .1), 'impact' if sleeve else 'georgiab')
        p.rect(x, y, x+d, y+.004, a*.5)
        p.rect(x, y, x+.004, y+d, a*.5)
    return p.done()


def cloth(kind):
    n = CELL*FINE
    f = Field((.8, .8, .8), .95, 31)
    X, Y = np.meshgrid(np.arange(n)/n, np.arange(n)/n)
    r = Random(kind)
    if kind == 'floral':
        p = Paper((.13, .20, .34), .95, 32)
        for k in range(70):
            x, y, s = r.random(), r.random(), r.uniform(.018, .034)
            c = r.choice(((.86, .52, .56), (.90, .84, .70), (.80, .30, .28)))
            for t in range(4):
                a = r.random()*6
                p.d.ellipse([(x+1.6*s*math.cos(a)-s*.5)*n, (y+1.6*s*math.sin(a)-s*.5)*n, (x+1.6*s*math.cos(a)+s*.5)*n, (y+1.6*s*math.sin(a)+s*.5)*n], fill=(70, 110, 80))
            for t in range(5):
                a = t*math.tau/5
                p.d.ellipse([(x+s*.6*math.cos(a)-s*.5)*n, (y+s*.6*math.sin(a)-s*.5)*n, (x+s*.6*math.cos(a)+s*.5)*n, (y+s*.6*math.sin(a)+s*.5)*n], fill=tuple(int(v*255) for v in c))
            p.d.ellipse([(x-s*.28)*n, (y-s*.28)*n, (x+s*.28)*n, (y+s*.28)*n], fill=(226, 190, 80))
        f.rgb = np.asarray(p.im, np.float32)/255
    elif kind == 'check':
        a, b = (np.floor(X*16) % 2), (np.floor(Y*16) % 2)
        f.rgb = mix((.93, .91, .86), (.66, .10, .12), (a+b)/2)
    elif kind == 'stripe':
        k = np.floor(X*24).astype(int) % 6
        f.rgb = np.array([(.90, .87, .78), (.20, .34, .46), (.90, .87, .78), (.90, .87, .78), (.72, .30, .20), (.90, .87, .78)], np.float32)[k]
    elif kind == 'paisley':
        t = np.sin(X*44+3*np.sin(Y*25))*np.sin(Y*38+3*np.sin(X*19))
        f.rgb = mix(mix((.36, .09, .14), (.74, .52, .24), (t > .35)*1.), (.12, .22, .26), (t < -.45)*1.)
    elif kind == 'towel':
        f.rgb = mix((.94, .93, .90), (.22, .36, .58), ((np.abs(X % .25-.03) < .008) | (np.abs(X % .25-.06) < .004) | (np.abs(Y % .5-.05) < .008))*1.)
    elif kind == 'knit':
        k = np.floor(X*4).astype(int) % 4
        c = np.array([(.46, .13, .15), (.70, .64, .50), (.20, .28, .36), (.24, .34, .24)], np.float32)[k]
        w = np.abs(((X*48) % 1)-.5)*2
        f.rgb = c*(.72+.28*np.abs(np.sin((Y*40+w*.6)*math.pi)))[..., None]
    f.rgb = f.rgb*(.93+.07*((np.arange(n) % 4 < 2)[:, None] ^ (np.arange(n) % 4 < 2)[None]))[..., None]
    return f.done(1., 0.)


CARDS = [('FRESH', '45p lb'), ('BIG BAG', '79p'), ('LOCAL', '39p lb'), ('FRESH', '2 for £1'), ('SWEET', '6 for 80p'), ('NEW IN', '29p lb'), ('ALL', '50p'), ('BEST', '£1.20')]


def cards():
    """2 x 4 price cards: ink on something loud."""
    p, r = Paper((1, 1, 1), .8, 41), Random(41)
    for i, (a, b) in enumerate(CARDS):
        x, y = i % 2*.5, i//2*.25
        c = ((.96, .93, .24), (.98, .97, .92), (.98, .55, .18), (.66, .92, .30))[i % 4 if i % 3 else 1]
        p.rect(x, y, x+.5, y+.25, c)
        ink = (.75, .06, .08) if i % 2 else (.08, .08, .10)
        p.text(x+.25, y+.07, a, .068, ink, 'comicbd')
        p.text(x+.25, y+.165, b, min(.105, .66/len(b)), (.08, .08, .10), 'comicbd')
    return p.done(1., 0.)


def plate():
    """2 x 2: a plate with a blue band, one with a wreath, a brown slipware dish, a saucer."""
    p = Paper((.93, .93, .90), .12, 43)
    n = p.n

    def ring(i, r0, c, w=1):
        x, y = (i % 2*.5+.25)*n, (i//2*.5+.25)*n
        p.d.ellipse([x-r0*n, y-r0*n, x+r0*n, y+r0*n], outline=tuple(int(v*255) for v in c), width=int(w*n/512))
    p.rect(0, .5, .5, 1, (.46, .20, .08))
    for q in (.23, .22, .165):
        ring(0, q, (.12, .24, .55), 5)
    for t in range(18):
        a = t*math.tau/18
        x, y = (.75+.19*math.cos(a))*n, (.25+.19*math.sin(a))*n
        p.d.ellipse([x-9, y-9, x+9, y+9], fill=(60, 110, 70) if t % 3 else (190, 60, 70))
    ring(1, .235, (.70, .55, .20), 3)
    for t in range(5):
        ring(2, .04+.045*t, (.88, .74, .44), 7)
    for q in (.23, .10):
        ring(3, q, (.12, .24, .55), 4)
    return p.done(1., 0.)


def tools():
    """Spanners, chisels, a plane iron, rolls of tape: the shilling tray."""
    f, r = Field((.22, .15, .09), .8, 47), Random(47)
    for k in range(46):
        x, y, t, l = r.random(), r.random(), r.random()*3.14, r.uniform(.08, .2)
        c = tuple(np.array(r.choice(((.42, .43, .45), (.30, .30, .31), (.36, .24, .16), (.52, .50, .46))))*r.uniform(.7, 1.1))
        f.blob(x, y, l, .013, .010, t, k*.0006, c, .35, 6)
        for s in ((-1, 1) if k % 3 else (1,)):
            q = (x+s*l*math.cos(t), y+s*l*math.sin(t))
            if k % 3:
                f.blob(*q, .030, .026, .012, t, k*.0006, c, .35)
                f.blob(q[0]+s*.014*math.cos(t), q[1]+s*.014*math.sin(t), .012, .012, .014, t, k*.0006, (.08, .06, .05), .8, 4)
            else:
                f.blob(*q, .07, .018, .020, t, k*.0006, r.choice(((.62, .30, .10), (.70, .12, .10), (.80, .60, .16))), .4, 4)
    return f.done()


def buttons():
    f, r = Field((.84, .80, .70), .8, 53), Random(53)
    for i in range(6):
        for j in range(6):
            f.blob((i+.5)/6, (j+.5)/6, .078, .078, .010, 0, 0, (.74, .68, .55), .9, 9)
            c = np.array(r.choice(HUES))
            for k in range(16):
                x, y = (i+.5)/6+r.uniform(-.055, .055), (j+.5)/6+r.uniform(-.055, .055)
                f.blob(x, y, .014, .014, .008, 0, .008+k*.0004, tuple(c*r.uniform(.8, 1.15)), .3, 3)
                f.blob(x, y, .004, .004, .004, 0, .017+k*.0004, tuple(c*.3), .5)
    return f.done()


def slate():
    p = Paper((.09, .10, .10), .85, 59)
    for i, s in enumerate(('FRESH TODAY', 'HADDOCK  £2.20', 'PLAICE  £2.60', 'MACKEREL 90p', 'KIPPERS £1.10', 'ask for the rest')):
        p.text(.5, .12+.155*i, s, .105 if i else .125, (.88, .88, .82) if i else (.95, .80, .40), 'segoeprb')
    return p.done(1., 0.)


@lru_cache(maxsize=None)
def pictures():
    """-> {'goods': (colour, shape), 'wares': ...}"""
    goods = [heap('apple', 1, .088), heap('russet', 2, .085), heap('orange', 3, .092), heap('lemon', 4, .074, long=1.25), heap('tomato', 5, .074), heap('potato', 6, .078, .8, long=1.25), carrots(),
             heap('sprout', 8, .046), heap('onion', 9, .080), heap('plum', 10, .052, long=1.2), heap('strawberry', 11, .040, long=1.25), skins(), ice(), fish(), bread(), cheese()]
    wares = [spines(61, (.035, .065), 'spines'), spines(62, (.055, .11), 'hardbacks'), sleeves(), cloth('floral'), cloth('check'), cloth('stripe'), cloth('paisley'), cloth('towel'), cards(), covers(63, 3, False),
             covers(64, 2, True), plate(), tools(), buttons(), slate(), cloth('knit')]
    out = {}
    for name, cells in (('goods', goods), ('wares', wares)):
        out[name] = tuple(np.concatenate([np.concatenate([cells[4*j+i][k] for i in range(4)], 1) for j in range(4)], 0).astype(np.float32) for k in (0, 1))
    return out


if __name__ == '__main__':
    import sys
    q = pictures()
    show = [q[n][k][..., :3]*(q[n][0][..., 3:]*.8+.2 if k == 0 else 1) for n in q for k in (0, 1)]
    a = np.concatenate([np.concatenate(show[:2], 1), np.concatenate(show[2:], 1)], 0)
    Image.fromarray((np.clip(a, 0, 1)*255).astype(np.uint8)).save(sys.argv[1])
