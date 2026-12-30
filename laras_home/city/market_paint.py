"""What lies on the market's stalls, as two pictures of 4 x 4 cells: 'goods' to eat, 'wares' for everything else.

Things are set down as rounded bodies on a field of heights, so their light, their roundness and what they shade come out
of one drawing. Colour carries the cut-out in alpha, the second half of a picture normal, roughness and occlusion, as
textures.py wants them. python -B -I run.py market_paint OUT.png shows both. Names, titles and prices are nobody's.
"""
import math
from functools import lru_cache
from pathlib import Path
from random import Random

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
try:
    from scipy.ndimage import gaussian_filter
except ImportError:
    def gaussian_filter(arr, sigma):
        if sigma <= 0:
            return arr.copy()
        r = max(1, int(math.ceil(3.0 * sigma)))
        x = np.arange(-r, r + 1, dtype=np.float32)
        k = np.exp(-0.5 * (x / sigma) ** 2)
        k /= k.sum()
        a = np.asarray(arr, np.float32)
        p = np.pad(a, ((0, 0), (r, r)), mode='reflect')
        t = np.apply_along_axis(lambda v: np.convolve(v, k, mode='valid'), 1, p)
        p2 = np.pad(t, ((r, r), (0, 0)), mode='reflect')
        return np.apply_along_axis(lambda v: np.convolve(v, k, mode='valid'), 0, p2)

N, CELL, FINE = 1024, 256, 2
ART_DIRS = (Path('build/street/job_s_cx_goods/art'), Path(__file__).resolve().parents[3] / 'job_s_cx_goods' / 'art')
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


CARDS = [('FRESH', '45p lb'), ('BIG BAG', '79p'), ('LOCAL', '39p lb'), ('ANY', '2 for £1'), ('SWEET', '6 for 80p'), ('NEW IN', '29p lb'), ('ALL', '50p'), ('BEST', '£1.20')]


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
    p = Paper((.08, .09, .09), .86, 59)
    p.rect(.03, .03, .97, .97, (.10, .11, .11))
    for i, s in enumerate(('FRESH TODAY', 'HADDOCK  £2.20 lb', 'PLAICE  £2.60 lb', 'MACKEREL  90p lb', 'PRAWNS  £1.80', 'filleted to order')):
        p.text(.5, .12+.155*i, s, .092 if i else .118, (.90, .90, .84) if i else (.96, .82, .42), 'segoeprb')
    return p.done(1., 0.)


def _art_path(filename):
    for d in ART_DIRS:
        p = d / filename
        if p.exists():
            return p
    return None


def _photo_patch(filename, size=(CELL, CELL), crop=None, rough=.45, gain=.92, sat=1.0, bump=1.6):
    """Load a photographic top-down market goods sheet, grade gently, and derive normals + AO."""
    p = _art_path(filename)
    if p is None:
        return None
    im = Image.open(p).convert('RGB')
    if crop is not None:
        w, h = im.size
        im = im.crop((int(crop[0]*w), int(crop[1]*h), int(crop[2]*w), int(crop[3]*h)))
    w, h = size
    im = im.resize((w, h), Image.LANCZOS)
    rgb = np.asarray(im, np.float32) / 255.0
    grey = rgb.mean(-1, keepdims=True)
    rgb = np.clip((grey + (rgb - grey) * sat) * gain, 0.0, 1.0)
    lum = rgb[..., 0]*0.299 + rgb[..., 1]*0.587 + rgb[..., 2]*0.114
    smooth = gaussian_filter(lum, max(1.0, min(w, h) * 0.015))
    dx = np.gradient(smooth, axis=1) * bump * 12.0
    dy = np.gradient(smooth, axis=0) * bump * 12.0
    dx, dy = np.clip(dx, -2.0, 2.0), np.clip(dy, -2.0, 2.0)
    ln = np.sqrt(dx*dx + dy*dy + 1.0)
    ao = np.clip(0.68 + 0.36 * np.clip(lum * 1.15, 0.0, 1.0) - 0.25 * np.clip(gaussian_filter(lum, max(1.5, min(w, h) * 0.035)) - lum, 0.0, 1.0) * 3.0, 0.35, 1.0)
    return np.dstack([rgb, np.ones((h, w), np.float32)]).astype(np.float32), np.dstack([0.5 - dx/ln*0.5, 0.5 + dy/ln*0.5, np.full((h, w), rough, np.float32), ao]).astype(np.float32)


def _bleed_alpha(rgb, alpha):
    """Fill RGB under transparent pixels from nearest opaque neighbours to prevent dark BC7/mip halos."""
    a = np.asarray(alpha, np.float32)
    c = np.asarray(rgb, np.float32).copy()
    bad = a <= 0.5
    if bad.all() or not bad.any():
        return c
    try:
        from scipy.ndimage import distance_transform_edt
        ij = distance_transform_edt(bad, return_distances=False, return_indices=True)
        c[bad] = c[ij[0][bad], ij[1][bad]]
        return c
    except ImportError:
        # Iterative 4-neighbour dilation fallback when scipy is absent.
        known = ~bad
        for _ in range(18):
            if known.all():
                break
            acc = np.zeros_like(c)
            cnt = np.zeros(a.shape, np.float32)
            for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                k = np.roll(known, (dy, dx), axis=(0, 1))
                v = np.roll(c, (dy, dx), axis=(0, 1))
                if dy == -1:
                    k[-1, :] = False
                elif dy == 1:
                    k[0, :] = False
                if dx == -1:
                    k[:, -1] = False
                elif dx == 1:
                    k[:, 0] = False
                acc += v * k[..., None]
                cnt += k
            fill = (~known) & (cnt > 0)
            if not fill.any():
                break
            c[fill] = acc[fill] / cnt[fill, None]
            known[fill] = True
        return c


def _photo_patch_rgba(filename, size=(CELL, CELL), crop=None, rough=.45, gain=.93, sat=1.0, bump=1.6, pad_px=4):
    """Load a photographic sheet (opaque or alpha cutout), apply edge bleed/gutter pad, and derive normals + AO."""
    p = _art_path(filename)
    if p is None:
        return None
    im = Image.open(p).convert('RGBA')
    if crop is not None:
        w0, h0 = im.size
        im = im.crop((int(round(crop[0]*w0)), int(round(crop[1]*h0)), int(round(crop[2]*w0)), int(round(crop[3]*h0))))
    w, h = size
    iw, ih = max(4, w - 2 * pad_px), max(4, h - 2 * pad_px)
    im = im.resize((iw, ih), Image.LANCZOS)
    arr = np.asarray(im, np.float32) / 255.0
    rgb, alpha = arr[..., :3], arr[..., 3]
    cutout = float(alpha.min()) < 0.96
    if cutout:
        rgb = _bleed_alpha(rgb, alpha)
    grey = rgb.mean(-1, keepdims=True)
    rgb = np.clip((grey + (rgb - grey) * sat) * gain, 0.0, 1.0)
    lum = rgb[..., 0]*0.299 + rgb[..., 1]*0.587 + rgb[..., 2]*0.114
    smooth = gaussian_filter(lum, max(1.0, min(iw, ih) * 0.014))
    dx = np.gradient(smooth, axis=1) * bump * 11.5
    dy = np.gradient(smooth, axis=0) * bump * 11.5
    dx, dy = np.clip(dx, -2.0, 2.0), np.clip(dy, -2.0, 2.0)
    ln = np.sqrt(dx*dx + dy*dy + 1.0)
    ao = np.clip(0.70 + 0.34 * np.clip(lum * 1.12, 0.0, 1.0) - 0.24 * np.clip(gaussian_filter(lum, max(1.5, min(iw, ih) * 0.032)) - lum, 0.0, 1.0) * 3.0, 0.36, 1.0)
    col = np.dstack([rgb, alpha if cutout else np.ones((ih, iw), np.float32)]).astype(np.float32)
    shp = np.dstack([0.5 - dx/ln*0.5, 0.5 + dy/ln*0.5, np.full((ih, iw), rough, np.float32), ao]).astype(np.float32)
    if pad_px > 0:
        col = np.pad(col, ((pad_px, pad_px), (pad_px, pad_px), (0, 0)), mode='edge')
        shp = np.pad(shp, ((pad_px, pad_px), (pad_px, pad_px), (0, 0)), mode='edge')
        if cutout:
            col[:pad_px, :, 3] = col[-pad_px:, :, 3] = col[:, :pad_px, 3] = col[:, -pad_px:, 3] = 0.0
    return col[:h, :w].astype(np.float32), shp[:h, :w].astype(np.float32)


def _resize_pair(pair, size):
    w, h = size
    out = []
    for arr in pair:
        im = Image.fromarray((np.clip(arr, 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8), 'RGBA').resize((w, h), Image.LANCZOS)
        out.append(np.asarray(im, np.float32) / 255.0)
    return tuple(out)


def _photo_or(fallback, filename, crop=None, rough=.45, gain=.93, sat=1.0, bump=1.6, size=(CELL, CELL), pad_px=4):
    got = _photo_patch_rgba(filename, size=size, crop=crop, rough=rough, gain=gain, sat=sat, bump=bump, pad_px=pad_px)
    if got is not None:
        return got
    fb = fallback()
    return fb if fb[0].shape[:2] == (size[1], size[0]) else _resize_pair(fb, size)


def _grid(parts, cols, rows):
    """Assemble cols x rows sub-cells (row-major) into one CELL x CELL (colour, shape) pair."""
    out = []
    for k in (0, 1):
        row_imgs = [np.concatenate([parts[r*cols + c][k] for c in range(cols)], 1) for r in range(rows)]
        out.append(np.concatenate(row_imgs, 0).astype(np.float32))
    return tuple(out)


def _crop_cell(pair, idx, cols, rows):
    h, w = pair[0].shape[:2]
    cw, ch = w // cols, h // rows
    r, c = idx // cols, idx % cols
    return tuple(a[r*ch:(r+1)*ch, c*cw:(c+1)*cw].copy() for a in pair)


# ------------------------------------------------------------------------------------------------- 6 extra city.tex sheets + full 74-picture atlas registry
EXTRA_SHEETS = ('goods_food', 'goods_misc', 'goods_back_a', 'goods_back_b', 'goods_back_c', 'goods_back_d')
EXTRA_MAT = {}                                              # populated by fit_s_market.py from city.trc MATS


def set_extra_mats(mapping):
    EXTRA_MAT.clear()
    EXTRA_MAT.update({k: int(v) for k, v in mapping.items()})


def sheet_mat(sheet):
    if sheet in ('goods', 'wares'):
        return sheet
    if sheet in EXTRA_MAT:
        return EXTRA_MAT[sheet]
    return 'goods' if sheet == 'goods_food' else 'wares'


# Registry of every placed photograph across 'goods', 'wares', and the 6 new sheets:
#   key -> (sheet, x_px, y_px, w_px, h_px, real_w_m, real_h_m, filename, rough, gain, bump, sub_uv_box)
# sub_uv_box = (sx0, sy0, sx1, sy1) within the placed image (0..1 top-down) where valid pixels for that logical item lie.
PHOTO_ATLAS = {
    # --- 'goods' (existing pic 47, 4x4 of 256x256, 1:1 aspect ratio) ---
    'apples_red':           ('goods', 0,   0,   256, 256, 1.0, 1.0,  'apples_red.png',          .30, .93, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'apples_green':         ('goods', 256, 0,   256, 256, 1.0, 1.0,  'apples_green.png',        .32, .93, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'oranges':              ('goods', 512, 0,   256, 256, 1.0, 1.0,  'oranges.png',             .42, .94, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'tomatoes':             ('goods', 0,   256, 256, 256, 1.0, 0.46, 'tomatoes_cucumbers.png',  .26, .93, 1.6, (0.0, 0.0, 1.0, 0.46)),
    'cucumbers':            ('goods', 0,   256, 256, 256, 1.0, 0.46, 'tomatoes_cucumbers.png',  .30, .92, 1.6, (0.0, 0.53, 1.0, 0.99)),
    'potatoes':             ('goods', 256, 256, 256, 256, 1.0, 0.46, 'potatoes_carrots.png',    .82, .93, 1.6, (0.0, 0.0, 1.0, 0.46)),
    'carrots':              ('goods', 256, 256, 256, 256, 1.0, 0.46, 'potatoes_carrots.png',    .55, .93, 1.6, (0.0, 0.53, 1.0, 0.99)),
    'mushrooms':            ('goods', 512, 256, 256, 256, 1.0, 0.46, 'mushrooms_peppers.png',   .70, .93, 1.6, (0.0, 0.0, 1.0, 0.46)),
    'peppers':              ('goods', 512, 256, 256, 256, 1.0, 0.46, 'mushrooms_peppers.png',   .30, .93, 1.6, (0.0, 0.53, 1.0, 0.99)),
    'cabbage_cauliflower':  ('goods', 768, 256, 256, 256, 1.0, 1.0,  'cabbage_cauliflower.png', .55, .93, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'onions':               ('goods', 0,   512, 256, 256, 1.0, 0.46, 'onions_leeks.png',        .38, .93, 1.6, (0.0, 0.0, 1.0, 0.46)),
    'leeks':                ('goods', 0,   512, 256, 256, 1.0, 0.47, 'onions_leeks.png',        .48, .93, 1.6, (0.0, 0.52, 1.0, 0.99)),
    'pears':                ('goods', 256, 512, 256, 256, 1.0, 0.46, 'pears_plums.png',         .42, .93, 1.6, (0.0, 0.0, 1.0, 0.46)),
    'plums':                ('goods', 256, 512, 256, 256, 1.0, 0.46, 'pears_plums.png',         .42, .93, 1.6, (0.0, 0.53, 1.0, 0.99)),
    'strawberries':         ('goods', 512, 512, 256, 256, 1.0, 1.0,  'strawberries_punnets.png',.32, .93, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'fish_whole':           ('goods', 0,   768, 256, 256, 1.0, 1.0,  'fish_whole_on_ice.png',   .20, .94, 1.8, (0.0, 0.0, 1.0, 1.0)),
    'shellfish':            ('goods', 256, 768, 256, 256, 1.0, 1.0,  'shellfish_on_ice.png',    .24, .96, 1.8, (0.0, 0.0, 1.0, 1.0)),
    'shellfish_top':        ('goods', 256, 768, 256, 256, 1.0, 0.49, 'shellfish_on_ice.png',    .24, .96, 1.8, (0.0, 0.0, 1.0, 0.49)),
    'shellfish_bot':        ('goods', 256, 768, 256, 256, 1.0, 0.49, 'shellfish_on_ice.png',    .24, .96, 1.8, (0.0, 0.50, 1.0, 1.0)),
    'mussels':              ('goods', 256, 768, 256, 256, 1.0, 0.24, 'shellfish_on_ice.png',    .24, .96, 1.8, (0.0, 0.0, 1.0, 0.24)),
    'prawns':               ('goods', 256, 768, 256, 256, 1.0, 0.24, 'shellfish_on_ice.png',    .24, .94, 1.8, (0.0, 0.25, 1.0, 0.49)),
    'cockles':              ('goods', 256, 768, 256, 256, 1.0, 0.25, 'shellfish_on_ice.png',    .24, .94, 1.8, (0.0, 0.50, 1.0, 0.75)),
    'crabs':                ('goods', 256, 768, 256, 256, 1.0, 0.24, 'shellfish_on_ice.png',    .24, .94, 1.8, (0.0, 0.76, 1.0, 1.0)),

    # --- 'wares' (existing pic 48, 4x4 of 256x256) ---
    'books_spines':         ('wares', 0,   0,   256, 256, 1.0, 1.0,  'books_spines_up.png',     .62, .94, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'videos_boxes':         ('wares', 256, 0,   256, 256, 1.0, 1.0,  'videos_boxes.png',        .42, .94, 1.5, (0.0, 0.0, 1.0, 1.0)),
    'records_sleeves':      ('wares', 512, 512, 256, 256, 1.0, 1.0,  'records_sleeves.png',     .46, .93, 1.5, (0.0, 0.0, 1.0, 1.0)),
    'tools_second_hand':    ('wares', 0,   768, 256, 256, 1.0, 1.0,  'tools_second_hand.png',   .50, .94, 1.8, (0.0, 0.0, 1.0, 1.0)),
    'buttons_ribbon':       ('wares', 256, 768, 256, 256, 1.0, 1.0,  'buttons_ribbon.png',      .46, .94, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'jumpers_folded':       ('wares', 768, 768, 256, 256, 1.0, 1.0,  'jumpers_folded.png',      .90, .94, 1.5, (0.0, 0.0, 1.0, 1.0)),

    # --- New #1: 'goods_food' (4x4 of 256x256 = 16 full 1.0x1.0m photos) ---
    'bananas':              ('goods_food', 0,   0,   256, 256, 1.0, 1.0, 'bananas.png',                .45, .93, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'eggs_trays':           ('goods_food', 256, 0,   256, 256, 1.0, 1.0, 'eggs_trays.png',             .58, .93, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'bread_loaves':         ('goods_food', 512, 0,   256, 256, 1.0, 1.0, 'bread_loaves.png',           .74, .98, 1.7, (0.0, 0.0, 1.0, 1.0)),
    'buns_cakes':           ('goods_food', 768, 0,   256, 256, 1.0, 1.0, 'buns_cakes.png',             .52, .98, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'cheese_wedges':        ('goods_food', 0,   256, 256, 256, 1.0, 1.0, 'cheese_wedges.png',          .62, .94, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'sausages_bacon':       ('goods_food', 256, 256, 256, 256, 1.0, 1.0, 'sausages_bacon.png',         .36, .93, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'chops_joints':         ('goods_food', 512, 256, 256, 256, 1.0, 1.0, 'chops_joints.png',           .38, .93, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'sweets_loose':         ('goods_food', 768, 256, 256, 256, 1.0, 1.0, 'sweets_loose.png',           .28, .94, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'nuts_dried_fruit':     ('goods_food', 0,   512, 256, 256, 1.0, 1.0, 'nuts_dried_fruit.png',       .64, .93, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'flowers_tulips':       ('goods_food', 256, 512, 256, 256, 1.0, 1.0, 'flowers_buckets_tulips.png', .52, .94, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'flowers_mixed':        ('goods_food', 512, 512, 256, 256, 1.0, 1.0, 'flowers_buckets_mixed.png',  .52, .94, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'seeds_packets':        ('goods_food', 768, 512, 256, 256, 1.0, 1.0, 'seeds_packets_plants.png',   .66, .94, 1.5, (0.0, 0.0, 1.0, 1.0)),
    'birthday_cards':       ('goods_food', 0,   768, 256, 256, 1.0, 1.0, 'birthday_cards.png',         .48, .95, 1.3, (0.0, 0.0, 1.0, 1.0)),
    'crockery_plates':      ('goods_food', 256, 768, 256, 256, 1.0, 1.0, 'crockery_plates.png',        .18, .95, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'saucepans':            ('goods_food', 512, 768, 256, 256, 1.0, 1.0, 'saucepans.png',              .26, .94, 1.7, (0.0, 0.0, 1.0, 1.0)),
    'toys_plastic':         ('goods_food', 768, 768, 256, 256, 1.0, 1.0, 'toys_plastic.png',           .34, .94, 1.6, (0.0, 0.0, 1.0, 1.0)),

    # --- New #2: 'goods_misc' (11 top-down + 1 single apron at 256x256, + 1 back at 512x410) ---
    'socks_pairs':          ('goods_misc', 0,   0,   256, 256, 1.0, 1.0, 'socks_pairs.png',            .88, .94, 1.5, (0.0, 0.0, 1.0, 1.0)),
    'towels_folded':        ('goods_misc', 256, 0,   256, 256, 1.0, 1.0, 'towels_folded.png',          .90, .94, 1.5, (0.0, 0.0, 1.0, 1.0)),
    'fabric_rolls':         ('goods_misc', 512, 0,   256, 256, 1.0, 1.0, 'fabric_rolls.png',           .86, .94, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'shoes_pairs':          ('goods_misc', 768, 0,   256, 256, 1.0, 1.0, 'shoes_pairs.png',            .42, .94, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'slippers':             ('goods_misc', 0,   256, 256, 256, 1.0, 1.0, 'slippers.png',               .86, .94, 1.5, (0.0, 0.0, 1.0, 1.0)),
    'radios_clocks':        ('goods_misc', 256, 256, 256, 256, 1.0, 1.0, 'radios_clocks_old.png',      .44, .94, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'jewellery_trays':      ('goods_misc', 512, 256, 256, 256, 1.0, 1.0, 'jewellery_trays.png',        .26, .94, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'handbags':             ('goods_misc', 768, 256, 256, 256, 1.0, 1.0, 'handbags.png',               .46, .94, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'belts_wallets':        ('goods_misc', 0,   512, 256, 256, 1.0, 1.0, 'belts_wallets.png',          .46, .94, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'sunglasses':           ('goods_misc', 256, 512, 256, 256, 1.0, 1.0, 'sunglasses.png',             .22, .94, 1.5, (0.0, 0.0, 1.0, 1.0)),
    'batteries_torches':    ('goods_misc', 0,   768, 256, 256, 1.0, 1.0, 'batteries_torches.png',      .38, .94, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'apron_on_hook':        ('goods_misc', 256, 768, 256, 256, 1.0, 1.0, 'apron_on_hook.png',          .88, .94, 1.3, (0.0, 0.0, 1.0, 1.0)),
    'back_bags_hanging':    ('goods_misc', 512, 512, 512, 410, 2.0, 1.6, 'back_bags_hanging.png',      .52, .94, 1.6, (0.0, 0.0, 1.0, 1.0)),

    # --- New #3..#6: 'goods_back_a'..'goods_back_d' (each: 4 backs at 512x410 = 256 px/m + bottom 204px strip for singles) ---
    'back_sweet_jars':      ('goods_back_a', 0,   0,   512, 410, 2.0, 1.6, 'back_sweet_jars.png',      .24, .94, 1.5, (0.0, 0.0, 1.0, 1.0)),
    'back_tea_caddies':     ('goods_back_a', 512, 0,   512, 410, 2.0, 1.6, 'back_tea_caddies.png',     .38, .94, 1.5, (0.0, 0.0, 1.0, 1.0)),
    'back_bread':           ('goods_back_a', 0,   410, 512, 410, 2.0, 1.6, 'back_bread.png',           .74, .94, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'back_cheeses':         ('goods_back_a', 512, 410, 512, 410, 2.0, 1.6, 'back_cheeses.png',         .64, .94, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'scales_old':           ('goods_back_a', 0,   820, 204, 204, .52, .52, 'scales_old.png',           .36, .94, 1.4, (0.0, 0.0, 1.0, 1.0)),
    'scales_electronic':    ('goods_back_a', 204, 820, 204, 204, .56, .56, 'scales_electronic.png',    .34, .94, 1.4, (0.0, 0.0, 1.0, 1.0)),
    'till_1990s':           ('goods_back_a', 408, 820, 204, 204, .48, .48, 'till_1990s.png',           .46, .94, 1.4, (0.0, 0.0, 1.0, 1.0)),
    'thermos_mug':          ('goods_back_a', 612, 820, 204, 204, .40, .40, 'thermos_mug.png',          .38, .94, 1.4, (0.0, 0.0, 1.0, 1.0)),
    'roll_paper_bags':      ('goods_back_a', 816, 820, 204, 204, .40, .40, 'roll_paper_bags.png',      .84, .94, 1.4, (0.0, 0.0, 1.0, 1.0)),

    'back_meat_hanging':    ('goods_back_b', 0,   0,   512, 410, 2.0, 1.6, 'back_meat_hanging.png',    .38, .93, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'back_books':           ('goods_back_b', 512, 0,   512, 410, 2.0, 1.6, 'back_books.png',           .64, .94, 1.5, (0.0, 0.0, 1.0, 1.0)),
    'back_clothes_rail':    ('goods_back_b', 0,   410, 512, 410, 2.0, 1.6, 'back_clothes_rail.png',    .86, .94, 1.5, (0.0, 0.0, 1.0, 1.0)),
    'back_hats':            ('goods_back_b', 512, 410, 512, 410, 2.0, 1.6, 'back_hats.png',            .84, .94, 1.5, (0.0, 0.0, 1.0, 1.0)),
    'crate_empty':          ('goods_back_b', 0,   820, 204, 204, .60, .60, 'crate_empty.png',          .82, .94, 1.5, (0.0, 0.0, 1.0, 1.0)),
    'bucket_flowers':       ('goods_back_b', 204, 820, 204, 204, .70, .70, 'bucket_flowers.png',       .52, .94, 1.4, (0.0, 0.0, 1.0, 1.0)),
    'basket_wicker':        ('goods_back_b', 408, 820, 204, 204, .52, .52, 'basket_wicker.png',        .82, .94, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'price_board_blank':    ('goods_back_b', 612, 820, 204, 204, .55, .55, 'price_board_blank.png',    .86, .94, 1.3, (0.0, 0.0, 1.0, 1.0)),
    'folding_stool':        ('goods_back_b', 816, 820, 204, 204, .50, .50, 'folding_stool.png',        .62, .94, 1.4, (0.0, 0.0, 1.0, 1.0)),

    'back_crockery':        ('goods_back_c', 0,   0,   512, 410, 2.0, 1.6, 'back_crockery.png',        .22, .95, 1.5, (0.0, 0.0, 1.0, 1.0)),
    'back_haberdashery':    ('goods_back_c', 512, 0,   512, 410, 2.0, 1.6, 'back_haberdashery.png',    .68, .94, 1.5, (0.0, 0.0, 1.0, 1.0)),
    'back_toys':            ('goods_back_c', 0,   410, 512, 410, 2.0, 1.6, 'back_toys.png',            .42, .94, 1.5, (0.0, 0.0, 1.0, 1.0)),
    'back_tins_plain':      ('goods_back_c', 512, 410, 512, 410, 2.0, 1.6, 'back_tins_plain.png',      .34, .94, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'radio_small':          ('goods_back_c', 0,   820, 204, 204, .40, .40, 'radio_small.png',          .44, .94, 1.4, (0.0, 0.0, 1.0, 1.0)),

    'back_flowers':         ('goods_back_d', 0,   0,   512, 410, 2.0, 1.6, 'back_flowers.png',         .52, .94, 1.5, (0.0, 0.0, 1.0, 1.0)),
    'back_fishing_tackle':  ('goods_back_d', 512, 0,   512, 410, 2.0, 1.6, 'back_fishing_tackle.png',  .46, .94, 1.6, (0.0, 0.0, 1.0, 1.0)),
    'back_wool_balls':      ('goods_back_d', 0,   410, 512, 410, 2.0, 1.6, 'back_wool_balls.png',      .90, .94, 1.5, (0.0, 0.0, 1.0, 1.0)),
    'back_tools':           ('goods_back_d', 512, 410, 512, 410, 2.0, 1.6, 'back_tools.png',           .50, .94, 1.7, (0.0, 0.0, 1.0, 1.0)),
}

# Shelf board vertical fractions (0=bottom, 1=top) matching each back_*.png's actual shelves in backs.jpg.
BACK_SHELVES = {
    'back_sweet_jars':     (0.0, 0.25, 0.50, 0.75, 1.0),
    'back_tea_caddies':    (0.0, 0.25, 0.50, 0.75, 1.0),
    'back_bread':          (0.0, 0.25, 0.50, 0.75, 1.0),
    'back_cheeses':        (0.0, 0.25, 0.50, 0.75, 1.0),
    'back_meat_hanging':   (0.0, 0.22, 0.44, 1.0),
    'back_books':          (0.0, 0.17, 0.34, 0.50, 0.67, 0.84, 1.0),
    'back_clothes_rail':   (0.0, 0.70, 0.85, 1.0),
    'back_hats':           (0.0, 0.20, 0.40, 0.60, 0.80, 1.0),
    'back_crockery':       (0.0, 0.20, 0.40, 0.60, 0.80, 1.0),
    'back_haberdashery':   (0.0, 0.20, 0.40, 0.60, 0.80, 1.0),
    'back_toys':           (0.0, 0.25, 0.50, 0.75, 1.0),
    'back_tins_plain':     (0.0, 0.25, 0.50, 0.75, 1.0),
    'back_flowers':        (0.0, 0.33, 0.66, 1.0),
    'back_fishing_tackle': (0.0, 0.25, 0.52, 0.78, 1.0),
    'back_wool_balls':     (0.0, 0.25, 0.50, 0.75, 1.0),
    'back_bags_hanging':   (0.0, 0.33, 0.66, 1.0),
    'back_tools':          (0.0, 0.24, 0.50, 0.76, 1.0),
}


@lru_cache(maxsize=None)
def _lum_map(filename):
    """Cached smoothed luminance map (128x128) of a workshop photograph for true brightness-driven surface relief."""
    p = _art_path(filename)
    if p is None:
        return np.full((64, 64), 0.5, np.float32)
    im = Image.open(p).convert('L').resize((128, 128), Image.BILINEAR)
    arr = np.asarray(im, np.float32) / 255.0
    return gaussian_filter(arr, 1.8)


def crop_uv(name, w_m, d_m, ox=0.0, oy=0.0, pad_px=4.5):
    """True-size, zero-stretch UV sub-rect for a top-down or back photo covering (w_m x d_m) metres.

    Returns (mat_id_or_name, (u0, v0, u1, v1), (sx0, sy0, sx1, sy1)) where:
      - (u0, v0, u1, v1) are city.tex UVs (u0<u1 left->right, v0<v1 bottom->top)
      - (sx0, sy0, sx1, sy1) are normalized coords in the source PNG (0..1 left->right, 0..1 top->bottom).
    """
    sheet, px, py, pw, ph, real_w, real_h, fn, _, _, _, (bx0, by0, bx1, by1) = PHOTO_ATLAS[name]
    bw, bh = bx1 - bx0, by1 - by0
    # True physical size of the usable sub-box inside the source photo:
    # For split sheets (e.g. tomatoes_cucumbers), real_w=1.0, real_h=0.46 already describes the sub-box!
    frac_w = min(1.0, max(0.05, float(w_m) / real_w))
    frac_h = min(1.0, max(0.05, float(d_m) / real_h))
    # Preserve exact 1:1 physical aspect ratio if either dimension exceeds the photo's real span.
    if w_m > real_w or d_m > real_h:
        scale = max(w_m / real_w, d_m / real_h)
        frac_w = min(1.0, (w_m / scale) / real_w)
        frac_h = min(1.0, (d_m / scale) / real_h)
    max_ox = max(0.0, 1.0 - frac_w)
    max_oy = max(0.0, 1.0 - frac_h)
    ux = (ox % 1.0) * max_ox if max_ox > 1e-6 else 0.0
    uy = (oy % 1.0) * max_oy if max_oy > 1e-6 else 0.0
    sx0, sx1 = bx0 + ux * bw, bx0 + (ux + frac_w) * bw
    sy0, sy1 = by0 + uy * bh, by0 + (uy + frac_h) * bh
    # Map (sx, sy) into the inner padded pixel rectangle [px+pad, px+pw-pad] x [py+pad, py+ph-pad].
    ix0, iy0 = px + pad_px, py + pad_px
    iw, ih = pw - 2.0 * pad_px, ph - 2.0 * pad_px
    u0 = (ix0 + sx0 * iw) / N
    u1 = (ix0 + sx1 * iw) / N
    # Remember GLSL samples (v_uv.x, 1 - v_uv.y), so top of image (sy0) -> larger v (v1), bottom (sy1) -> smaller v (v0).
    v1 = 1.0 - (iy0 + sy0 * ih) / N
    v0 = 1.0 - (iy0 + sy1 * ih) / N
    return sheet_mat(sheet), (u0, v0, u1, v1), (sx0, sy0, sx1, sy1)


def single_uv(name, pad_px=4.0):
    """Full cell UV for a transparent single cutout or prop front face."""
    sheet, px, py, pw, ph, _, _, _, _, _, _, _ = PHOTO_ATLAS[name]
    u0 = (px + pad_px) / N
    u1 = (px + pw - pad_px) / N
    v0 = 1.0 - (py + ph - pad_px) / N
    v1 = 1.0 - (py + pad_px) / N
    return sheet_mat(sheet), (u0, v0, u1, v1)


def relief_bed(k, x0, z0, x1, z1, y, name, ox=0.0, oy=0.0, bulge=0.024, relief=0.020, nx=6, nz=4, ao=0.92, rot=0):
    """Heaped uneven photographic surface (6x4 grid in near form with 1..3 cm relief from the picture's luminance; 1x1 quad in far form)."""
    w_m, d_m = abs(x1 - x0), abs(z1 - z0)
    # If rotated 90 or 270 deg, swap crop dimensions so pixels stay 1:1 true scale!
    cw, cd = (d_m, w_m) if (rot % 2) else (w_m, d_m)
    m, cell, (sx0, sy0, sx1, sy1) = crop_uv(name, cw, cd, ox=ox, oy=oy)
    if not k.fine:
        gx, gz = np.meshgrid(np.linspace(x0, x1, 2), np.linspace(z0, z1, 2), indexing='ij')
        s, t = (gx - x0) / max(w_m, 1e-6), (gz - z0) / max(d_m, 1e-6)
        g = np.stack([gx, np.full_like(gx, y + bulge * 0.35), gz], -1)
        uv = _rot_uv(cell, s, t, rot)
        k.sheet(g, m, flip=True, smooth=False, uv=uv, ao=ao)
        return
    gx, gz = np.meshgrid(np.linspace(x0, x1, nx + 1), np.linspace(z0, z1, nz + 1), indexing='ij')
    s, t = (gx - x0) / max(w_m, 1e-6), (gz - z0) / max(d_m, 1e-6)
    # Sample photograph's brightness at matching (sx, sy) points.
    u_rel, v_rel = _rot_unit(s, t, rot)
    lm = _lum_map(PHOTO_ATLAS[name][7])
    lh, lw = lm.shape
    px_i = np.clip(np.rint((sx0 + u_rel * (sx1 - sx0)) * (lw - 1)).astype(int), 0, lw - 1)
    py_i = np.clip(np.rint((sy0 + v_rel * (sy1 - sy0)) * (lh - 1)).astype(int), 0, lh - 1)
    lum = lm[py_i, px_i]
    lum_n = np.clip((lum - float(lum.mean())) / max(float(lum.std()), 0.08), -1.4, 1.4) / 1.4
    env = (1.0 - (2.0 * s - 1.0) ** 2) * (1.0 - (2.0 * t - 1.0) ** 2)
    taper = 0.25 + 0.75 * np.sqrt(np.clip(env, 0.0, 1.0))
    hy = y + bulge * env + relief * lum_n * taper
    g = np.stack([gx, hy, gz], -1)
    uv = _rot_uv(cell, s, t, rot)
    # Gentle crease shading in vertex AO aligned with height relief.
    vao = np.clip(ao * (0.94 + 0.09 * lum_n * taper), 0.55, 1.0)
    k.sheet(g, m, flip=True, smooth=True, uv=uv, ao=vao)


def _rot_unit(s, t, rot):
    r = rot % 4
    if r == 0:
        return s, t
    if r == 1:
        return t, 1.0 - s
    if r == 2:
        return 1.0 - s, 1.0 - t
    return 1.0 - t, s


def _rot_uv(cell, s, t, rot):
    u_r, v_r = _rot_unit(s, t, rot)
    return np.stack([cell[0] + (cell[2] - cell[0]) * u_r, cell[3] - (cell[3] - cell[1]) * v_r], -1)


def back_shelf(k, x0, y0, x1, y1, z_back, back_name, depth=0.25, frame_mat=('oak', 0xff6688a8), ox=0.0, oy=0.0, back_name2=None, ao=0.90):
    """A 25 cm deep timber shelving unit facing +z: 3D uprights & horizontal shelf boards, recessed true-scale back_*.png between them."""
    if not k.fine:
        return
    w = x1 - x0
    h = y1 - y0
    if w <= 0.1 or h <= 0.1:
        return
    t_side = 0.032
    t_board = 0.024
    zf = z_back + depth
    zp = z_back + 0.045                                     # picture recessed ~20 cm behind front board edges
    # Side uprights, top cap & bottom plinth.
    k.boxes([
        (x0, y0, z_back, x0 + t_side, y1, zf),
        (x1 - t_side, y0, z_back, x1, y1, zf),
        (x0, y1 - t_board, z_back, x1, y1, zf + 0.014),
        (x0, y0, z_back, x1, y0 + t_board, zf),
    ], frame_mat, 'b')
    # Split wide bays (> 1.95 m) with a centre timber stile so no 2.0 m photo is ever stretched.
    if w > 1.95:
        xm = 0.5 * (x0 + x1)
        k.box(xm - 0.018, y0 + t_board, z_back, xm + 0.018, y1 - t_board, zf, frame_mat, 'b')
        spans = [(x0 + t_side, xm - 0.018, back_name, ox), (xm + 0.018, x1 - t_side, back_name2 or back_name, (ox + 0.52) % 1.0)]
    else:
        spans = [(x0 + t_side, x1 - t_side, back_name, ox)]

    # Draw horizontal shelf boards aligned to the photograph's shelf lines, and recessed photo strips between them.
    for sx0, sx1, bname, box_ox in spans:
        bw = sx1 - sx0
        m, (u0, v0, u1, v1), (_, sy0, _, sy1) = crop_uv(bname, bw, h, ox=box_ox, oy=oy)
        rows = BACK_SHELVES.get(bname, (0.0, 0.25, 0.50, 0.75, 1.0))
        # Map shelf lines from full photo height (0=bottom..1=top) into the cropped vertical span [1-sy1, 1-sy0].
        v_bot, v_top = 1.0 - sy1, 1.0 - sy0
        v_span = max(v_top - v_bot, 1e-5)
        inner_y = [y0 + t_board]
        for rf in rows[1:-1]:
            f = (rf - v_bot) / v_span
            if 0.08 < f < 0.92:
                yy = y0 + f * h
                k.box(sx0, yy - t_board * 0.5, z_back, sx1, yy + t_board * 0.5, zf, frame_mat, 'b')
                inner_y.append(yy)
        inner_y.append(y1 - t_board)
        # Recessed photographic back panel (split across shelf bays for crisp under-shelf AO shadowing!).
        for ya, yb in zip(inner_y[:-1], inner_y[1:]):
            fa = (ya - y0) / h
            fb = (yb - y0) / h
            va = v0 + (v1 - v0) * fa
            vb = v0 + (v1 - v0) * fb
            k.quads([[(sx0, ya, zp), (sx1, ya, zp), (sx1, yb, zp), (sx0, yb, zp)]], m,
                    uv=[[(u0, va), (u1, va), (u1, vb), (u0, vb)]], ao=[ao * 0.92, ao * 0.92, ao * 0.78, ao * 0.78])


def sweet_jar(k, x, y, z, fill_rgb, lid_mat=('gloss', 0xff3a5a8a), scale=1.0):
    """Realistic vintage glass apothecary sweet jar (~11 cm wide, cream paper label band, tapered neck, brass/bakelite lid)."""
    s = scale
    # Muted glass body filled with sweets
    k.lathe([(.050*s, 0.), (.054*s, .018*s), (.054*s, .135*s), (.038*s, .162*s), (.042*s, .178*s)], 9, ('gloss', fill_rgb), (x, y, z))
    # Crisp cream paper sweet-shop label band around the waist
    k.lathe([(.0555*s, .048*s), (.0555*s, .102*s)], 9, ('cloth', 0xffdce8f2), (x, y, z), cap=False)
    # Dark rimmed cap / lid with finial knob
    k.lathe([(.044*s, .176*s), (.044*s, .198*s), (.014*s, .206*s), (.018*s, .218*s), (0., .222*s)], 9, lid_mat, (x, y, z))


def _goods_cells():
    apple_c  = _photo_or(lambda: heap('apple', 1, .088), 'apples_red.png', rough=.30, gain=.93)
    russet_c = _photo_or(lambda: heap('russet', 2, .085), 'apples_green.png', rough=.32, gain=.93)
    orange_c = _photo_or(lambda: heap('orange', 3, .092), 'oranges.png', rough=.42, gain=.94)
    lemon_c  = heap('lemon', 4, .074, long=1.25)
    tomato_c = _photo_or(lambda: heap('tomato', 5, .074), 'tomatoes_cucumbers.png', rough=.28, gain=.93)
    potato_c = _photo_or(lambda: heap('potato', 6, .078, .8, long=1.25), 'potatoes_carrots.png', rough=.72, gain=.93)
    mush_c   = _photo_or(carrots, 'mushrooms_peppers.png', rough=.50, gain=.93)
    cabb_c   = _photo_or(lambda: heap('sprout', 8, .046), 'cabbage_cauliflower.png', rough=.55, gain=.93)
    onion_c  = _photo_or(lambda: heap('onion', 9, .080), 'onions_leeks.png', rough=.42, gain=.93)
    plum_c   = _photo_or(lambda: heap('plum', 10, .052, long=1.2), 'pears_plums.png', rough=.42, gain=.93)
    strawb_c = _photo_or(lambda: heap('strawberry', 11, .040, long=1.25), 'strawberries_punnets.png', rough=.32, gain=.93)
    fish_c   = _photo_or(ice, 'fish_whole_on_ice.png', rough=.20, gain=.94, bump=1.8)
    shell_c  = _photo_or(fish, 'shellfish_on_ice.png', rough=.24, gain=.94, bump=1.8)
    return [apple_c, russet_c, orange_c, lemon_c, tomato_c, potato_c, mush_c, cabb_c,
            onion_c, plum_c, strawb_c, skins(), fish_c, shell_c, bread(), cheese()]


def _wares_cells():
    h = CELL // 2
    p_proc = plate()
    r_proc = covers(64, 2, True)
    plate_c = _grid([
        _photo_or(lambda: _crop_cell(p_proc, 0, 2, 2), 'crockery_plates.png', crop=(.0, .0, .25, .25), size=(h, h), rough=.18, gain=.95, pad_px=2),
        _photo_or(lambda: _crop_cell(p_proc, 1, 2, 2), 'crockery_plates.png', crop=(.75, .0, 1.0, .25), size=(h, h), rough=.18, gain=.95, pad_px=2),
        _photo_or(lambda: _crop_cell(p_proc, 2, 2, 2), 'crockery_plates.png', crop=(.25, .25, .50, .50), size=(h, h), rough=.18, gain=.95, pad_px=2),
        _photo_or(lambda: _crop_cell(p_proc, 3, 2, 2), 'crockery_plates.png', crop=(.0, .75, .25, 1.0), size=(h, h), rough=.18, gain=.95, pad_px=2),
    ], 2, 2)
    spines_c = _photo_or(lambda: spines(61, (.035, .065), 'spines'), 'books_spines_up.png', rough=.62, gain=.94)
    videos_c = _photo_or(lambda: spines(62, (.055, .11), 'hardbacks'), 'videos_boxes.png', rough=.42, gain=.94)
    rec_c    = _photo_or(lambda: r_proc, 'records_sleeves.png', rough=.46, gain=.93)
    tools_c  = _photo_or(tools, 'tools_second_hand.png', rough=.50, gain=.94, bump=1.8)
    buttons_c = _photo_or(buttons, 'buttons_ribbon.png', rough=.46, gain=.94, bump=1.6)
    knit_c   = _photo_or(lambda: cloth('knit'), 'jumpers_folded.png', rough=.90, gain=.94)
    return [spines_c, videos_c, sleeves(), cloth('floral'), cloth('check'), cloth('stripe'), cloth('paisley'), cloth('towel'),
            cards(), covers(63, 3, False), rec_c, plate_c, tools_c, buttons_c, slate(), knit_c]


def _compose_extra(sheet_name):
    col = np.zeros((N, N, 4), np.float32)
    col[..., 3] = 1.0
    shp = np.empty((N, N, 4), np.float32)
    shp[..., 0], shp[..., 1], shp[..., 2], shp[..., 3] = 0.5, 0.5, 0.70, 1.0
    done_rect = set()
    for key, (sh, px, py, pw, ph, _, _, fn, rough, gain, bump, _) in PHOTO_ATLAS.items():
        if sh != sheet_name or (px, py, pw, ph) in done_rect:
            continue
        done_rect.add((px, py, pw, ph))
        patch = _photo_patch_rgba(fn, size=(pw, ph), rough=rough, gain=gain, bump=bump, pad_px=4)
        if patch is None:
            continue
        col[py:py + ph, px:px + pw] = patch[0]
        shp[py:py + ph, px:px + pw] = patch[1]
    return col, shp


@lru_cache(maxsize=None)
def pictures():
    """-> {'goods': (colour, shape), 'wares': ..., 'goods_food': ..., 'goods_misc': ..., 'goods_back_a'..'d': ...}"""
    out = {}
    for name, cells in (('goods', _goods_cells()), ('wares', _wares_cells())):
        out[name] = tuple(np.concatenate([np.concatenate([cells[4*j+i][k] for i in range(4)], 1) for j in range(4)], 0).astype(np.float32) for k in (0, 1))
    for name in EXTRA_SHEETS:
        out[name] = _compose_extra(name)
    return out


if __name__ == '__main__':
    import sys
    q = pictures()
    show = [q[n][k][..., :3]*(q[n][0][..., 3:]*.8+.2 if k == 0 else 1) for n in ('goods', 'wares') for k in (0, 1)]
    a = np.concatenate([np.concatenate(show[:2], 1), np.concatenate(show[2:], 1)], 0)
    Image.fromarray((np.clip(a, 0, 1)*255).astype(np.uint8)).save(sys.argv[1])
