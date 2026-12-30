"""What is printed, painted and woven in the Crossed Keys, in Nell's Cafe and at the Golden Fry. Own inventions, all of it."""
import math
from random import Random

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from room_paint import CREAM, GOLD, TILES, arr, cloud, fascia, mixc, periodic, picture, relief, tile

INKY = (28, 22, 20)


# ==================================================================================================== the Crossed Keys: woven and pressed
def _carpet(n):
    """Red, orange, gold and brown: feathers and scrolls, bought by the mile in 1974. One tile, without an edge."""
    im = Image.new('RGB', (n, n), (108, 18, 20))
    d = ImageDraw.Draw(im)
    q = n/2

    def feather(cx, cy, turn):
        def p(x, y):
            t = math.radians(turn)
            return cx+q*(x*math.cos(t)-y*math.sin(t)), cy+q*(x*math.sin(t)+y*math.cos(t))
        for r, c in ((1., (34, 14, 14)), (.88, (178, 72, 26)), (.66, (108, 18, 20)), (.50, (190, 138, 54)), (.30, (70, 16, 18))):
            left, right = [], []
            for i in range(19):                             # a pear with a nicked edge
                t = i/18
                w = .165*r*math.sin(math.pi*t**.72)*(1+.10*math.cos(i*math.pi))
                left.append(p(-w, (.36-.72*t)*r+.03))
                right.append(p(w, (.36-.72*t)*r+.03))
            d.polygon(left+right[::-1], fill=c)
        for i in range(5):                                  # its veins
            y = -.10+.055*i
            for m in (-1, 1):
                d.line([p(0, y), p(m*.035, y-.03)], fill=(214, 158, 70), width=3)
        d.line([p(0, .16), p(0, -.16)], fill=(214, 158, 70), width=3)
    for i in range(-1, 4):
        for j in range(-1, 5):
            cx, cy = i*q+(q/2 if j % 2 else 0), j*q/2
            feather(cx, cy, 0 if j % 2 else 180)
            for m in (-1, 1):                               # scrolls that tie them together
                x, y = cx+m*q*.25, cy+q*.25*(1 if j % 2 else -1)*.0
                r = q*.075
                d.arc([x-r, y-r, x+r, y+r], 0 if m > 0 else 90, 270 if m > 0 else 360, fill=(190, 138, 54), width=4)
                d.ellipse([x-r*.4, y-r*.4, x+r*.4, y+r*.4], fill=(36, 60, 44))
    return np.asarray(im, np.float32)


@tile('carpet_keys')
def _(n):
    g = np.random.default_rng(31)
    a = _carpet(n)*(.74+.5*g.random((n, n, 1)))
    return arr(a*(.80+.34*periodic(n, g)[..., None]))


@tile('carpet_half')
def _(n):
    g = np.random.default_rng(31)
    a = _carpet(n)*.62+np.array([94, 52, 40], np.float32)*.30
    a *= .77+.42*g.random((n, n, 1))
    return arr(a*(.76+.40*periodic(n, g)[..., None]))


@tile('carpet_trod')
def _(n):
    """The same where people walk: flat, and grey from boots."""
    g = np.random.default_rng(31)
    a = _carpet(n)*.30+np.array([96, 66, 50], np.float32)*.56
    a *= .80+.36*g.random((n, n, 1))
    return arr(a*(.74+.42*periodic(n, g)[..., None]))


@tile('carpet_bare')
def _(n):
    """And at the bar: down to the jute."""
    g = np.random.default_rng(32)
    y, x = np.mgrid[0:n, 0:n]
    w = (.80+.24*np.sin(x*math.tau*128/n)*np.sign(np.sin(y*math.tau*64/n)))[..., None]
    left = (np.clip((periodic(n, g, 6, 5)-.56)*7, 0, 1)*.62)[..., None]
    a = np.array([104, 78, 54], np.float32)*w*(1-left)+(_carpet(n)*.42+np.array([64, 40, 32]))*left
    return arr(a*(.62+.60*periodic(n, g, 3)[..., None])*(.9+.2*g.random((n, n, 1))))


@tile('flock_keys')
def _(n):
    """Raised crimson on tarnished gold, big as cabbages."""
    q = n*2
    s = Image.new('L', (q, q), 0)
    d = ImageDraw.Draw(s)

    def leaf(cx, cy, m, x, y, long, turn, wide=.34, bend=.5, fill=255):
        """A curled leaf from (x, y), turn degrees from upright, all in halves of the picture."""
        left, right = [], []
        for i in range(13):
            t = i/12
            a = math.radians(turn+bend*60*t)
            px = x+long*sum(math.sin(math.radians(turn+bend*60*u/12))/12 for u in range(i))
            py = y-long*sum(math.cos(math.radians(turn+bend*60*u/12))/12 for u in range(i))
            w = wide*long*math.sin(math.pi*min(1, t*1.02))**.8*(1-.35*t)*.5
            left.append((cx+m*(px-w*math.cos(a))*q*.5, cy+(py-w*math.sin(a))*q*.5))
            right.append((cx+m*(px+w*math.cos(a))*q*.5, cy+(py+w*math.sin(a))*q*.5))
        d.polygon(left+right[::-1], fill=fill)
    for cx, cy in ((0, 0), (q, 0), (0, q), (q, q), (q/2, q/2)):
        for m in (-1, 1):
            for x, y, l, t, w, b in ((.02, .30, .34, 18, .40, .9), (.03, .16, .40, 34, .42, .8), (.03, .02, .36, 22, .46, .7), (.02, -.12, .28, 10, .5, .6), (.04, .34, .30, 96, .40, -1.1),
                                     (.10, .44, .26, 128, .42, -1.2), (.30, .06, .20, 60, .5, 1.1), (.27, -.20, .17, 30, .5, 1.3)):
                leaf(cx, cy, m, x, y, l, t, w, b)
            for i in range(7):                              # beads along the ogee between them
                t = i/6
                x, y = cx+m*q*.5*(.50-.13*math.sin(t*math.pi)), cy+q*.5*(-.42+.84*t)
                r = q*.007*(1+math.sin(t*math.pi))
                d.ellipse([x-r, y-r*1.5, x+r, y+r*1.5], fill=255)
        for y, r, c in ((-.02, .115, 255), (-.02, .075, 0), (-.02, .045, 255), (.36, .06, 255), (-.40, .035, 255)):
            d.ellipse([cx-r*q*.5, cy+(y-r*1.4)*q*.5, cx+r*q*.5, cy+(y+r*1.4)*q*.5], fill=c)
    m = np.asarray(s.resize((n, n), Image.LANCZOS).filter(ImageFilter.GaussianBlur(.8)), np.float32)/255
    g = np.random.default_rng(12)
    a = np.array([152, 110, 60], np.float32)*(1-m[..., None])+np.array([104, 20, 26], np.float32)*m[..., None]
    a *= 1+relief(m, .22)[..., None]+.10*(g.random((n, n, 1))-.5)*m[..., None]
    return arr(a*(.80+.36*periodic(n, g, 3)[..., None]))


@tile('tin_ceiling')
def _(n):
    """Pressed tin, painted cream in 1951 and by cigarettes ever since."""
    y, x = np.mgrid[0:n, 0:n]/n
    u, v = (x*2) % 1-.5, (y*2) % 1-.5
    r, a = np.hypot(u, v), np.arctan2(v, u)
    side = np.maximum(abs(u), abs(v))
    h = np.where(side > .455, 1., 0.)                       # the seam
    h += np.exp(-((side-.385)/.018)**2)*.8
    h += np.clip(1-abs(r-.255-.028*np.cos(a*8))/.030, 0, 1)*1.1
    h += np.clip(1-r/(.12+.05*np.cos(a*8)), 0, 1)*1.6
    h += np.exp(-(np.hypot(abs(u)-.33, abs(v)-.33)/.045)**2)*1.3
    g = np.random.default_rng(17)
    c = np.array([206, 172, 118], np.float32)*(1+.55*relief(h, .55)[..., None])*(.76+.42*periodic(n, g, 3, 5)[..., None])
    rust = np.clip((periodic(n, g, 7, 4)-.66)*9, 0, 1)[..., None]*.4
    return arr(c*(1-rust)+np.array([120, 70, 34], np.float32)*rust)


@tile('lincrusta')
def _(n):
    """Pressed paper up to the hip, thirty coats of brown gloss."""
    y, x = np.mgrid[0:n, 0:n]/n
    u, v = (x*4) % 1-.5, (y*4) % 1-.5
    h = np.clip(1-abs(abs(u)+abs(v)-.40)/.05, 0, 1)
    r, a = np.hypot(u, v), np.arctan2(v, u)
    h += np.clip(1-r/(.20+.07*np.cos(a*4)), 0, 1)*1.5
    h += np.clip(1-np.hypot(abs(u)-.5, abs(v)-.5)/.14, 0, 1)*1.2
    g = np.random.default_rng(18)
    h = np.asarray(Image.fromarray((np.clip(h, 0, 2)*127).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.6)), np.float32)/127
    e = np.roll(h, -2, 0)-np.roll(h, 2, 0)+.35*(np.roll(h, -2, 1)-np.roll(h, 2, 1))
    return arr(np.array([92, 44, 26], np.float32)*(1+.8*e[..., None])*(.80+.34*periodic(n, g, 3)[..., None]))


def bricks(n, seed, colour, across, up, spread=.16, joint=2, gap=(40, 26, 22), shift=.5):
    """Glazed tiles laid in a bond."""
    g = np.random.default_rng(seed)
    w, h = n//across, n//up
    y, x = np.mgrid[0:n, 0:n]
    row = y//h
    xx = (x+(row % 2)*int(w*shift)) % n
    c = g.uniform(1-spread, 1+spread*.6, (up+1, across+1))[row, xx//w][..., None]
    a = (np.array([colour(i, j) for i in range(up) for j in range(across)], np.float32).reshape(up, across, 3)[row, xx//w] if callable(colour) else np.array(colour, np.float32))*c
    e = np.minimum(np.minimum(xx % w, w-1-xx % w), np.minimum(y % h, h-1-y % h))
    a = a*(1+.30*np.exp(-((e-4)/2.2)**2)[..., None]*((xx % w < w/2) | (y % h < h/2))[..., None])
    a = a*(.88+.24*periodic(n, g, 5)[..., None])
    return arr(np.where(e[..., None] < joint, np.array(gap, np.float32), a))


@tile('oxblood')
def _(n):
    return bricks(n, 41, (150, 34, 28), 4, 8, .22)


@tile('bottle_tile')
def _(n):
    return bricks(n, 42, (54, 92, 62), 4, 8, .24)


# ---------------------------------------------------------------------------------------------------- painted and etched
def keys(d, cx, cy, s, ink, wide=.09):
    """Two keys, crossed, their bows above."""
    for m in (-1, 1):
        def p(t, off=0., m=m):                              # along the key from its bow to its bit
            dx, dy = m*math.sin(math.radians(38)), math.cos(math.radians(38))
            return cx-dx*s*(.5-t)+dy*off*s*m, cy-dy*s*(.5-t)-dx*off*s*m
        w = max(2, int(s*wide))
        d.line([p(.18), p(1.)], fill=ink, width=w)
        x, y = p(.05)
        r = s*.15
        d.ellipse([x-r, y-r, x+r, y+r], outline=ink, width=w)
        for t in (.26, .32):
            x, y = p(t)
            r = s*.045
            d.ellipse([x-r, y-r, x+r, y+r], fill=ink)
        for t, l in ((.82, .15), (.90, .11), (.97, .16)):
            d.line([p(t), p(t, l)], fill=ink, width=max(2, int(w*.8)))


fascia('fascia_keys', 'THE CROSSED KEYS', (74, 18, 20), (232, 188, 96), 'bodoni', 1024, 104)
fascia('fascia_tarn', 'TARN & SONS  ALES', (74, 18, 20), (232, 188, 96), 'caps', 320, 48)


@picture('hang_keys', 256, 340)
def _(p):
    p.cloudy((26, 40, 66), .4, 51)
    d = p.d
    for i in range(24):
        a = math.tau*i/24
        d.polygon([(128, 150), (128+150*math.cos(a), 150+150*math.sin(a)), (128+150*math.cos(a+.13), 150+150*math.sin(a+.13))], fill=(34, 52, 84))
    keys(d, 131, 169, 150, (12, 14, 22))
    keys(d, 128, 165, 150, (222, 176, 78))
    d.rectangle([0, 0, 256, 44], fill=(52, 14, 16))
    d.rectangle([0, 294, 256, 340], fill=(52, 14, 16))
    p.words('CROSSED KEYS', (14, 8, 242, 38), 'bodoni', GOLD)
    p.words("TARN'S ALES", (40, 302, 216, 332), 'caps', GOLD)
    p.border(3, GOLD, 4)
    p.fade(.08, .22, 4)


def frost(p, seed):
    g = np.random.default_rng(seed)
    a = np.array([198, 206, 204], np.float32)*(.90+.16*cloud(p.w, p.h, g)[..., None])+g.normal(0, 4, (p.h, p.w, 1))
    p.take(arr(a))


@picture('etched_big', 448, 416)
def _(p):
    """A pane of the front, ground to a frost with the house's sign cut bright into it."""
    frost(p, 61)
    w, h, c = p.w, p.h, (112, 128, 128)
    d = p.d
    for q, t in ((14, 5), (26, 2), (54, 3)):
        d.rounded_rectangle([q, q, w-q, h-q], 16, outline=c, width=t)
    for x, y in ((40, 40), (w-40, 40), (40, h-40), (w-40, h-40)):
        for k in range(8):
            a = math.tau*k/8
            d.line([(x, y), (x+15*math.cos(a), y+15*math.sin(a))], fill=c, width=3)
    for x in range(70, w-60, 26):
        for y in (40, h-40):
            d.polygon([(x-9, y), (x, y-6), (x+9, y), (x, y+6)], fill=c)
    for y in range(70, h-60, 26):
        for x in (40, w-40):
            d.polygon([(x-6, y), (x, y-9), (x+6, y), (x, y+9)], fill=c)
    keys(d, w/2, 206, 150, c, .085)
    p.words("TARN'S", (84, 74, w-84, 112), 'caps', c)
    p.words('SALOON BAR', (76, 300, w-76, 350), 'bodoni', c)
    for m in (-1, 1):
        for i in range(8):
            t = i/7
            x, y = w/2+m*(112+34*math.sin(t*3)), 280-150*t
            d.ellipse([x-5, y-10, x+5, y+6], outline=c, width=2)
            d.line([(x, y+6), (x-m*14, y+18)], fill=c, width=2)


@picture('etched_small', 128, 176)
def _(p):
    frost(p, 62)
    c = (110, 126, 126)
    d = p.d
    d.rounded_rectangle([8, 8, 120, 168], 10, outline=c, width=4)
    d.ellipse([28, 46, 100, 130], outline=c, width=3)
    for k in range(12):
        a = math.tau*k/12
        d.line([(64+12*math.cos(a), 88+14*math.sin(a)), (64+30*math.cos(a), 88+35*math.sin(a))], fill=c, width=3)
    for x, y in ((24, 26), (104, 26), (24, 150), (104, 150)):
        d.ellipse([x-7, y-7, x+7, y+7], fill=c)


@picture('mirror_keys', 256, 384)
def _(p):
    """An arch of the bar's back: old silver, gilding, brown spots."""
    w, h = p.w, p.h
    y = np.linspace(0, 1, h)[:, None, None]
    g = np.random.default_rng(63)
    a = np.array([116, 104, 84])*(1.10-.50*y)*(.80+.36*cloud(w, h, g)[..., None])
    p.take(arr(np.broadcast_to(a, (h, w, 3))))
    keys(p.d, w/2+1, 92, 92, (40, 26, 14), .09)
    keys(p.d, w/2, 90, 92, GOLD, .09)
    p.words("TARN & SONS", (28, 150, w-28, 184), 'bodoni', GOLD, shade=(40, 26, 14))
    p.words('STOUT PORTER & MILD', (34, 190, w-34, 208), 'caps', (206, 176, 120))
    d, r = p.d, p.r
    for m in (-1, 1):
        for i in range(9):
            t = i/8
            x, yy = w/2+m*(96+10*math.sin(t*7)), 360-230*t
            d.ellipse([x-4, yy-8, x+4, yy+4], outline=(196, 156, 84), width=1)
    for i in range(34):
        x, yy, s = r.choice((r.uniform(0, 14), r.uniform(w-14, w), r.uniform(0, w))), r.uniform(0, h), r.uniform(.6, 2.4)
        d.ellipse([x-s, yy-s, x+s, yy+s], fill=(48, 38, 28))


@picture('union_banner', 512, 384)
def _(p):
    """The branch's banner: painted silk, carried on every first of May and all through 1989."""
    w, h = p.w, p.h
    p.cloudy((112, 24, 28), .30, 71)
    d = p.d
    d.rectangle([10, 10, w-10, h-10], outline=(206, 164, 84), width=6)
    d.rectangle([22, 22, w-22, h-22], outline=(206, 164, 84), width=2)
    d.ellipse([136, 92, 376, 286], fill=(206, 164, 84))
    im = Image.new('RGB', (w, h), (168, 186, 190))
    q = ImageDraw.Draw(im)
    for i in range(60):
        yy = 214+i*1.6
        q.line([(100, yy), (420, yy)], fill=(58+i, 84+i, 98), width=2)
    q.polygon([(206, 216), (366, 210), (352, 238), (220, 240)], fill=(40, 34, 40))          # a steamer
    q.rectangle([256, 184, 312, 212], fill=(226, 214, 188))
    q.rectangle([274, 156, 290, 186], fill=(150, 40, 32))
    q.line([(230, 214), (230, 160)], fill=(50, 40, 36), width=3)
    q.line([(336, 210), (336, 164)], fill=(50, 40, 36), width=3)
    q.polygon([(130, 150), (150, 150), (186, 250), (130, 250)], fill=(84, 72, 64))         # a crane on the quay
    q.line([(150, 160), (232, 128)], fill=(60, 50, 46), width=6)
    q.line([(232, 128), (232, 190)], fill=(60, 50, 46), width=2)
    m = Image.new('L', (w, h), 0)
    ImageDraw.Draw(m).ellipse([146, 102, 366, 276], fill=255)
    p.im.paste(im, (0, 0), m)
    d.polygon([(224, 262), (288, 262), (300, 292), (212, 292)], fill=(232, 210, 170))      # two hands
    d.line([(226, 276), (286, 276)], fill=(120, 80, 60), width=3)
    ink, dark = (244, 226, 176), (50, 8, 10)
    p.words('KINGSMERE DOCK WORKERS', (40, 32, w-40, 64), 'roman', ink, shade=dark)
    p.words('No. 7 BRANCH', (180, 66, w-180, 88), 'roman', ink)
    d.polygon([(48, 300), (464, 300), (448, 322), (464, 346), (48, 346), (64, 322)], fill=(28, 44, 70))
    p.words('WHAT ONE CANNOT LIFT', (76, 303, w-76, 342), 'roman', ink)
    p.words('UNITED', (34, 170, 130, 200), 'roman', ink)
    p.words('1911', (382, 170, 478, 200), 'roman', ink)
    x = np.arange(w)/w                                      # it hangs in folds
    p.take(arr(np.asarray(p.im, np.float32)*(1+.10*np.sin(x*41)+.06*np.sin(x*97+1))[None, :, None]))
    p.fade(.12, .22, 9)


def mono(p, seed, warm=.0, blur=.7):
    """From paint to a press photograph: grey, grain, a white edge."""
    g = np.random.default_rng(seed)
    a = np.asarray(p.im.filter(ImageFilter.GaussianBlur(blur)), np.float32).mean(2)
    a = np.clip((a-20)*1.12, 0, 255)*(.92+.14*cloud(p.w, p.h, g))+g.normal(0, 7, a.shape)
    a = np.stack([a*(1+.05*warm), a, a*(1-.14*warm)], 2)
    e = 7
    a[:e] = a[-e:] = 224
    a[:, :e] = a[:, -e:] = 224
    p.take(arr(a))


def grey(v):
    return (int(v),)*3


def _ship(name, seed, kind, words):
    @picture(name, 240, 168)
    def _(p):
        w, h, d, r = p.w, p.h, p.d, Random(seed)
        for i in range(h):
            d.line([(0, i), (w, i)], fill=grey(206-40*i/h) if i < 104 else grey(96-20*r.random()))
        d.polygon([(0, 104), (0, 84), (50, 82), (52, 90), (90, 90), (90, 78), (120, 78), (120, 96), (w, 98), (w, 106), (0, 108)], fill=grey(140))
        if kind == 'cargo':
            d.polygon([(14, 92), (222, 84), (206, 124), (30, 126)], fill=grey(38))
            d.polygon([(26, 118), (208, 115), (206, 125), (30, 127)], fill=grey(92))
            d.rectangle([96, 58, 146, 90], fill=grey(214))
            d.rectangle([102, 48, 138, 60], fill=grey(226))
            for i in range(6):
                d.rectangle([99+i*8, 66, 103+i*8, 71], fill=grey(60))
            d.polygon([(114, 20), (130, 20), (132, 48), (112, 48)], fill=grey(70))
            d.rectangle([113, 27, 131, 33], fill=grey(220))
            for x in (50, 74, 172, 196):
                d.line([(x, 90), (x, 28)], fill=grey(50), width=3)
                d.line([(x, 78), (x+22, 40)], fill=grey(60), width=2)
        elif kind == 'launch':
            d.polygon([(38, 58), (238, 20), (238, 112), (66, 116)], fill=grey(50))
            for i in range(14):
                d.line([(60+i*13, 118), (48+i*14, 60)], fill=grey(84), width=2)
            for i in range(60):                             # hats below
                x, y = r.uniform(0, w), r.uniform(126, 160)
                d.ellipse([x-5, y-4, x+5, y+5], fill=grey(r.randrange(30, 110)))
        else:
            for i in range(5):
                x = 20+i*44
                d.line([(x, 104), (x+12, 40)], fill=grey(60), width=4)
                d.line([(x+24, 104), (x+12, 40)], fill=grey(60), width=4)
                d.line([(x+12, 44), (x+44, 16)], fill=grey(70), width=3)
            for i in range(26):
                x, y = r.uniform(4, w), 112+r.uniform(0, 34)
                d.rectangle([x-3, y-4, x+4, y+15], fill=grey(r.randrange(24, 80)))
                d.ellipse([x-3, y-12, x+4, y-3], fill=grey(r.randrange(130, 190)))
            for i in range(8):
                x = r.uniform(0, w-30)
                d.rectangle([x, 132, x+26, 150], fill=grey(r.randrange(110, 170)), outline=grey(50))
        mono(p, seed, .9, .8)
        p.words(words, (12, h-26, w-12, h-9), 'type', (246, 246, 240), shade=grey(20), align='left')


_ship('photo_ship0', 81, 'cargo', 'S.S. ALDHELM  1938')
_ship('photo_ship1', 82, 'launch', "STRAKER'S YARD  1952")
_ship('photo_ship2', 83, 'quay', 'CALL-ON, WEST QUAY  1949')


def _strike(name, seed, kind, words):
    """1989: placards, donkey jackets, a brazier. Nobody's face came out."""
    @picture(name, 240, 168)
    def _(p):
        w, h, d, r = p.w, p.h, p.d, Random(seed)
        d.rectangle([0, 0, w, 100], fill=grey(178))
        d.rectangle([0, 96, w, h], fill=grey(92))
        for i in range(9):
            d.line([(i*30, 40), (i*30, 104)], fill=grey(80), width=3)
        d.line([(0, 46), (w, 46)], fill=grey(84), width=3)
        for row, (y, s) in enumerate(((86, .8), (112, 1.1))):
            many = 8 if row == 0 else 6
            for i in range(many+1):
                x, c = r.uniform(-4, 8)+i*(w/many), r.randrange(26, 78)
                d.rounded_rectangle([x-13*s, y, x+13*s, y+60*s], 6, fill=grey(c))
                if r.random() < .5:
                    d.rectangle([x-13*s, y+6*s, x+13*s, y+13*s], fill=grey(150))
                d.ellipse([x-7*s, y-15*s, x+7*s, y+2*s], fill=grey(r.randrange(136, 176)))
                d.pieslice([x-8*s, y-17*s, x+8*s, y-1*s], 180, 360, fill=grey(r.randrange(30, 96)))
        for i, t in enumerate({'line': ('SAVE THE\nWHARF', 'JOBS', 'WE LIFT\nTOGETHER'), 'fire': ('19 WEEKS',), 'march': ('NOT ONE\nHOOK DOWN', 'WHARF\nSTAYS')}[kind]):
            x, y = 24+i*78+r.uniform(-6, 6), 22+r.uniform(-8, 8)
            d.line([(x+26, y+20), (x+28, y+78)], fill=grey(120), width=3)
            d.rectangle([x, y, x+56, y+34], fill=grey(232), outline=grey(110))
            p.words(t, (x+4, y+3, x+52, y+31), 'poster', grey(24))
        if kind == 'fire':
            d.rectangle([150, 104, 196, 156], fill=grey(36))
            for i in range(20):
                x, y = 150+r.uniform(0, 46), 104-r.uniform(0, 26)
                d.ellipse([x-6, y-8, x+6, y+8], fill=grey(244))
            for i in range(12):
                d.ellipse([153+i % 4*11, 112+i//4*14, 160+i % 4*11, 120+i//4*14], fill=grey(240))
        mono(p, seed, 0, .7)
        p.words(words, (12, h-26, w-12, h-9), 'type', (246, 246, 240), shade=grey(20), align='left')


_strike('photo_strike0', 91, 'line', 'GATE 4, 3 APRIL 1989')
_strike('photo_strike1', 92, 'fire', 'NIGHT SHIFT, WEEK 19')
_strike('photo_strike2', 93, 'march', 'DOCK ROAD, 1 MAY 1989')


@picture('poster_friday', 224, 320)
def _(p):
    pink, ink = (196, 28, 84), (30, 20, 60)
    p.d.rectangle([0, 0, 224, 320], fill=(248, 214, 60))
    p.d.rectangle([0, 0, 224, 58], fill=pink)
    p.words('EVERY FRIDAY', (12, 8, 212, 50), 'poster', (255, 246, 210))
    p.words('RONNIE\nDELANEY', (14, 68, 210, 160), 'fat', ink, shade=(255, 246, 210))
    p.words('the Voice of the Ring Road', (14, 166, 210, 190), 'script', pink)
    p.words('with DOREEN at the organ\n8.30 till they stop', (18, 198, 206, 244), 'gill', ink)
    p.words('No requests.\nHe means it.', (30, 256, 194, 304), 'print', (150, 20, 60))
    p.fade(.06, .10, 7)


@picture('juke_titles', 384, 224)
def _(p):
    """Strips typed on the landlord's own typewriter."""
    d = p.d
    d.rectangle([0, 0, 384, 224], fill=(250, 226, 170))
    rows = [('LAST BUS TO THE HARBOUR', 'The Ring Road Four'), ('YOU LEFT YOUR SCARF', 'Pearl Popple'), ('NINETEEN WEEKS', 'Gate Four'), ('TWIST AT THE LIDO', 'Vic Pargeter & the Longboats'),
            ('KISS ME ON THE FERRY', 'Ronnie Slipway'), ('SUNDAY SHUT', 'The Half Closures'), ('LOW TIDE BLUES', 'Big Arnold Tarn'), ("SHE WORKS AT BOOTHBY'S", 'The Counter Clerks'),
            ('RAIN (PART TWO)', 'The Umbrella Stand'), ('DISCO ROUNDABOUT', 'Third Exit'), ('MIND THE STEP', 'The Landladies'), ('HAPPY BIRTHDAY KEV', 'The Whole Bar')]
    for i, (a, b) in enumerate(rows):
        x, y = 6+(i % 3)*126, 6+(i//3)*54
        d.rectangle([x, y, x+120, y+48], fill=(252, 248, 232), outline=(160, 40, 40))
        d.rectangle([x, y+19, x+120, y+30], fill=(222, 70, 60))
        p.words(a, (x+3, y+3, x+117, y+17), 'narrow', (30, 26, 30), 13)
        p.words(b, (x+3, y+20, x+117, y+29), 'gill', (255, 246, 220), 9)
        p.words(f'{"ABCDEFGHJKLM"[i]}{i % 9+1}', (x+3, y+32, x+30, y+46), 'plain', (180, 40, 40), 11)


@picture('juke_name', 320, 96)
def _(p):
    y, x = np.mgrid[0:96, 0:320]
    t = (x/320)[..., None]
    a = np.array([210, 30, 90])*(1-t)+np.array([240, 130, 20])*t
    p.take(arr(a*(.7+.3*np.cos((y-48)/48*1.5))[..., None]))
    p.words('Cadenza', (20, 8, 300, 74), 'script', (255, 248, 214), shade=(110, 10, 40))
    p.words('120 SELECTIONS   STEREO', (50, 74, 270, 90), 'gill', (255, 240, 200))


@picture('cig_front', 224, 336)
def _(p):
    """The machine on the wall: pull, and hope."""
    d = p.d
    d.rectangle([0, 0, 224, 336], fill=(56, 58, 62))
    d.rectangle([8, 8, 216, 62], fill=(236, 230, 214))
    p.words('CIGARETTES', (16, 12, 208, 44), 'plain', (170, 24, 28))
    p.words('EXACT MONEY  3.00  (17 inside)', (16, 45, 208, 60), 'gill', (40, 36, 36))
    kinds = [((190, 30, 34), (244, 240, 230), 'OXLEY'), ((236, 232, 222), (150, 120, 50), 'Regatta'), ((24, 60, 120), (240, 240, 240), 'PORT\nROYAL'), ((206, 170, 70), (60, 20, 20), 'Bosun'),
             ((30, 90, 70), (236, 226, 190), 'MENTHA')]
    for r in range(2):
        for c in range(5):
            x, y = 12+c*41, 74+r*108
            b, ink, word = kinds[(c+r*2) % 5]
            d.rectangle([x, y, x+36, y+56], fill=b, outline=(20, 20, 22))
            d.rectangle([x, y+44, x+36, y+56], fill=(240, 240, 236))
            p.words(word, (x+2, y+10, x+34, y+36), 'gill', ink)
            d.rounded_rectangle([x+2, y+64, x+34, y+92], 4, fill=(170, 172, 176), outline=(30, 30, 32), width=2)
            d.rectangle([x+8, y+72, x+28, y+84], fill=(66, 68, 72))
            if (r, c) == (1, 3):
                d.rectangle([x, y+20, x+36, y+38], fill=(250, 246, 230))
                p.words('EMPTY\nsince Aug', (x+1, y+21, x+35, y+37), 'print', (30, 40, 120))
    d.rectangle([12, 294, 212, 326], fill=(236, 230, 214))
    p.words('SMOKING CAUSES FATAL DISEASES', (18, 297, 206, 323), 'plain', (20, 20, 20))


@picture('cig_top', 256, 64)
def _(p):
    p.d.rectangle([0, 0, 256, 64], fill=(190, 30, 34))
    p.words('OXLEY', (14, 6, 150, 58), 'bodoni', (250, 242, 220))
    p.words('worth the walk', (150, 20, 246, 50), 'script', (250, 226, 150))


def _word(name, text):
    @picture(name, 128, 40)
    def _(p):
        p.d.rectangle([0, 0, 128, 40], fill=(24, 22, 22))
        p.border(2, GOLD, 2)
        p.words(text, (10, 7, 118, 33), 'caps', GOLD)


for _a, _b in (('word_gents', 'GENTLEMEN'), ('word_ladies', 'LADIES'), ('word_private', 'PRIVATE')):
    _word(_a, _b)


@picture('phone_cards', 208, 176)
def _(p):
    """Round the telephone: minicabs, a lost cat, sums."""
    board = (150, 112, 72)
    p.d.rectangle([0, 0, 208, 176], fill=board)
    r = p.r
    for x, y, w, h, c, t, f in ((6, 6, 84, 46, (250, 226, 60), 'ACE CARS\nring 62 0155', 'plain'), (98, 8, 104, 40, (240, 240, 236), 'KINGFISHER CABS\nany distance', 'gill'),
                                (10, 60, 70, 56, (246, 150, 170), 'SHEILA\nnot in\nTues.', 'print'), (88, 56, 60, 62, (244, 240, 220), 'LOST\nginger tom\nanswers to\nGerald', 'print'),
                                (154, 56, 48, 48, (160, 214, 170), 'MOT\n24', 'plain'), (12, 124, 96, 44, (236, 236, 250), 'Dave owes 5.40\nDave PAID', 'print'),
                                (116, 126, 84, 42, (250, 250, 246), 'A1 VAN & MAN\n(man optional)', 'gill')):
        q = type(p)(w, h, c)
        q.words(t, (4, 3, w-4, h-3), f, (24, 26, 60))
        p.im.paste(q.im.rotate(r.uniform(-5, 5), expand=True, fillcolor=board), (x, y))
        p.d.ellipse([x+w//2-2, y+3, x+w//2+2, y+7], fill=(190, 30, 30))


@picture('phone_face', 112, 160)
def _(p):
    d = p.d
    d.rectangle([0, 0, 112, 160], fill=(60, 64, 72))
    d.rectangle([12, 10, 100, 34], fill=(120, 140, 110))
    p.words('MIN 10p', (16, 12, 96, 32), 'type', (30, 40, 30))
    for i in range(12):
        x, y = 40+(i % 3)*21, 46+(i//3)*20
        d.rounded_rectangle([x, y, x+16, y+15], 2, fill=(206, 208, 212), outline=(20, 20, 24))
        p.words('123456789*0#'[i], (x+3, y+1, x+13, y+14), 'plain', (20, 20, 24), 11)
    d.rectangle([14, 52, 22, 78], fill=(16, 16, 18))
    d.rounded_rectangle([30, 134, 82, 152], 4, fill=(16, 16, 18))


@picture('lamp_tarn', 384, 72)
def _(p):
    """The long side of the canopy over the pool table."""
    p.d.rectangle([0, 0, 384, 72], fill=(26, 74, 48))
    p.d.rectangle([0, 0, 384, 8], fill=(214, 170, 84))
    p.d.rectangle([0, 64, 384, 72], fill=(214, 170, 84))
    p.words("TARN'S  LOW TIDE", (30, 14, 354, 58), 'slab', (250, 224, 150), shade=(10, 30, 20))


@picture('gantry_keys', 768, 60)
def _(p):
    p.cloudy((60, 24, 16), .3, 14)
    p.d.rectangle([4, 4, 763, 55], outline=GOLD, width=2)
    p.words('MILD  &  BITTER  *  PORTER  &  STOUT  *  WINES  &  SPIRITS', (24, 10, 744, 50), 'bodoni', GOLD)


@picture('pool_rules', 160, 208)
def _(p):
    ink = (30, 28, 40)
    p.d.rectangle([0, 0, 160, 208], fill=(238, 232, 212))
    p.border(5, (30, 30, 34), 2)
    p.words('POOL 50p', (14, 12, 146, 40), 'poster', (170, 24, 28))
    p.words('Winner stays on.\nLoser puts chalk on.\nNo drinks on cloth.\nNo Kevin on cloth.\nBall on floor: 2 shots.\nBall in dock: 5.00', (14, 48, 146, 168), 'print', ink)
    p.words('House rules are\nwhatever Bri says', (14, 174, 146, 200), 'gill', ink)
    p.fade(.12, .16, 8)


@picture('hooks', 256, 112)
def _(p):
    p.d.rectangle([0, 0, 256, 112], fill=(22, 24, 26))
    p.border(5, GOLD, 3)
    p.words('DOCKERS ARE KINDLY ASKED\nTO LEAVE THEIR HOOKS\nWITH THE LANDLORD', (18, 14, 238, 98), 'roman', GOLD)


@picture('board_keys', 224, 288)
def _(p):
    white, gold = (232, 230, 218), (250, 226, 110)
    p.cloudy((26, 30, 34), .5, 19)
    p.words('HOT FOOD', (14, 10, 210, 48), 'print', gold)
    for i, (a, b) in enumerate((('Pie & peas', '1.90'), ('Pie, no peas', '1.90'), ('Peas', '60p'), ('Sausage in a roll', '1.20'), ('Toastie (cheese)', '1.10'), ('Toastie (mystery)', '90p'))):
        y = 56+i*28
        p.words(a, (16, y, 158, y+24), 'print', white, 19, 'left')
        p.words(b, (162, y, 208, y+24), 'print', gold, 19, 'right')
    p.words('Kitchen closes when\nthe pies run out', (18, 232, 206, 276), 'print', (240, 150, 140))


@picture('tv_page', 256, 192)
def _(p):
    """The television over the door: always the same page."""
    d, white, yellow = p.d, (240, 240, 240), (250, 240, 60)
    d.rectangle([0, 0, 256, 192], fill=(8, 8, 20))
    p.words('P301  VIEWTEXT 301', (6, 4, 250, 18), 'type', white)
    d.rectangle([6, 22, 250, 44], fill=(20, 40, 190))
    p.words('FOOTBALL', (12, 23, 140, 43), 'type', yellow)
    for i, (a, b, c) in enumerate((('PORT ATHLETIC', '2-2', 'ROVERS'), ('HULME VALE', '0-1', 'TARNSIDE'), ('ST ALDHELM', 'P-P', 'CASTLE'), ('FERRYMEN', '3-0', 'WORKS UTD'))):
        y, col = 54+i*26, [(90, 240, 240), white][i % 2]
        p.words(a, (8, y, 108, y+14), 'type', col, 14, 'left')
        p.words(b, (112, y, 146, y+14), 'type', yellow, 14)
        p.words(c, (152, y, 248, y+14), 'type', col, 14, 'left')
    p.words('Pitch at Castle under water', (8, 164, 248, 184), 'type', (240, 90, 90))


@picture('clock_keys', 128, 128)
def _(p):
    d = p.d
    d.rectangle([0, 0, 128, 128], fill=(60, 26, 18))
    d.ellipse([3, 3, 125, 125], fill=(236, 226, 196), outline=(150, 110, 50), width=4)
    for i in range(12):
        a = math.tau*i/12
        x, y = 64+48*math.sin(a), 64-48*math.cos(a)
        p.words(('XII', 'I', 'II', 'III', 'IV', 'V', 'VI', 'VII', 'VIII', 'IX', 'X', 'XI')[i], (x-10, y-8, x+10, y+8), 'roman', INKY, 13)
    p.words('TARN & SONS', (40, 40, 88, 50), 'roman', INKY)
    for a, l, w in ((-58, 28, 4), (52, 42, 3)):
        t = math.radians(a)
        d.line([(64, 64), (64+l*math.sin(t), 64-l*math.cos(t))], fill=INKY, width=w)


# ==================================================================================================== Nell's Cafe
@tile('cafe_tile')
def _(n):
    """Cream glaze, fifteen centimetres each, and three that came from another box."""
    def colour(i, j):
        return (188, 200, 178) if (i, j) in ((1, 2), (5, 0)) else (222, 206, 160) if (i, j) == (6, 5) else (226, 220, 198)
    return bricks(n, 43, colour, 8, 8, .06, 2, (150, 138, 116), 0.)


@tile('cafe_floor')
def _(n):
    """Red and cream, laid in 1962, mopped at half past three ever since."""
    g = np.random.default_rng(44)
    k, s = 4, n//4
    y, x = np.mgrid[0:n, 0:n]
    c = ((x//s+y//s) % 2)[..., None]
    a = np.where(c == 1, np.array([138, 40, 34], np.float32), np.array([206, 192, 156], np.float32))
    a = a*g.uniform(.90, 1.08, (k, k))[y//s, x//s][..., None]
    a *= 1+.16*(periodic(n, g, 12, 4)-.5)[..., None]                      # marble in the lino
    scuff = np.clip((periodic(n, g, 5, 6)-.5)*3.2, 0, 1)[..., None]*.34
    a = a*(1-scuff)+np.array([120, 104, 86], np.float32)*scuff
    e = np.minimum(np.minimum(x % s, s-1-x % s), np.minimum(y % s, s-1-y % s))
    return arr(a*np.where(e < 1, .55, 1.)[..., None])


def _worn(n, much, brown, seed):
    a = np.asarray(TILES['cafe_floor'][0](n), np.float32)
    g = np.random.default_rng(seed)
    m = (much*(.72+.56*periodic(n, g, 6, 5)))[..., None]
    return arr(a*(1-m)+np.array(brown, np.float32)*m*(.8+.4*periodic(n, g, 24, 3)[..., None]))


@tile('cafe_worn')
def _(n):
    return _worn(n, .38, (138, 118, 94), 61)


@tile('cafe_bare')
def _(n):
    return _worn(n, .70, (112, 92, 72), 62)


@tile('formica_blue')
def _(n):
    """Little boomerangs, each going its own way."""
    im = Image.new('RGB', (n, n), (178, 204, 204))
    d = ImageDraw.Draw(im)
    r = Random(45)
    for i in range(46):
        x, y, a = r.uniform(0, n), r.uniform(0, n), r.uniform(0, 360)
        c = r.choice(((236, 240, 232), (120, 164, 172), (226, 190, 96), (236, 240, 232)))
        for ox in (-n, 0, n):
            for oy in (-n, 0, n):
                p = [(-22, 10), (0, -10), (22, 10), (14, 12), (0, 0), (-14, 12)]
                t = math.radians(a)
                d.polygon([(x+ox+u*math.cos(t)-v*math.sin(t), y+oy+u*math.sin(t)+v*math.cos(t)) for u, v in p], fill=c)
    g = np.random.default_rng(46)
    return arr(np.asarray(im, np.float32)*(.92+.12*periodic(n, g, 4)[..., None]))


@tile('gloss_primrose')
def _(n):
    """Gloss paint that has cried: steam runs down it every morning."""
    g = np.random.default_rng(47)
    a = np.array([222, 204, 150], np.float32)*(.84+.24*periodic(n, g, 3)[..., None])
    run = np.zeros((n, n), np.float32)
    for i in range(26):
        x, y0, l = int(g.integers(0, n)), int(g.integers(0, n)), int(g.integers(60, 260))
        for q in range(l):
            run[(y0+q) % n, (x+int(1.5*math.sin(q*.03+i))) % n] += .5*(1-q/l)
    run = np.asarray(Image.fromarray((np.clip(run, 0, 1)*255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.1)), np.float32)/255
    return arr(a*(1-.42*run[..., None])*(1+relief(periodic(n, g, 20, 3), .5)[..., None]))


@tile('matchboard')
def _(n):
    """A ceiling of narrow boards under cream gloss."""
    g = np.random.default_rng(48)
    x = np.arange(n) % (n//8)
    v = np.where(x < 3, .55, np.where(x < 6, 1.06, 1.))*(1-.04*np.cos(x/(n//8)*math.tau))
    return arr(np.array([224, 208, 168], np.float32)*v[None, :, None]*(.80+.32*periodic(n, g, 3)[..., None]))


@picture('fascia_nells', 1024, 128)
def _(p):
    p.cloudy((150, 30, 28), .10, 21)
    p.d.rectangle([8, 8, 1015, 119], outline=(244, 228, 178), width=4)
    p.words("Nell's Cafe", (250, 14, 774, 114), 'script', (248, 236, 200), shade=(70, 8, 10))
    p.words('BREAKFASTS', (40, 44, 232, 84), 'gill', (244, 228, 178))
    p.words('HOT DINNERS', (792, 44, 984, 84), 'gill', (244, 228, 178))


NEON = ((255, 236, 40), (255, 120, 190), (120, 255, 110), (255, 150, 40))


@picture('menu_nell', 768, 288)
def _(p):
    """Dayglo card and one black pen, over thirty years of handwriting."""
    p.d.rectangle([0, 0, 768, 288], fill=(214, 196, 142))
    r = p.r
    rows = [('SET 1', 'egg bacon sausage\nbeans 2 toast  2.20'), ('SET 2', 'set 1 and be sensible\n2.60'), ('SET 3', 'everything\n3.10'), ('BUBBLE', '60p'), ('LIVER\n& ONIONS', '2.40'),
            ('PIE OF\nTHE DAY', 'ask what day\n2.30'), ('ROLLS', 'bacon 95p  egg 80p\nboth 1.40'), ('BEANS', 'on toast 1.10\nnot on toast 1.10'), ('TEA', 'mug 35p\nMUG 50p'), ('COFFEE', 'instant.\nso is Nell.  45p'),
            ('SPOTTED\nDICK', 'no jokes\n90p'), ('CUSTARD', 'on anything\n25p')]
    for i, (a, b) in enumerate(rows):
        w, h = 122, 134
        q = type(p)(w, h, NEON[(i*3+i//6) % 4])
        q.words(a, (6, 6, w-6, 62), 'print', (20, 18, 30), 34)
        q.words(b, (6, 66, w-6, h-8), 'print', (20, 18, 30), 17)
        o = q.im.rotate(r.uniform(-3, 3), expand=True, fillcolor=(214, 196, 142))
        p.im.paste(o, (4+(i % 6)*127, 5+(i//6)*141))


def _star(name, words, c):
    @picture(name, 144, 144)
    def _(p):
        p.d.rectangle([0, 0, 144, 144], fill=c)
        p.words(words, (28, 34, 116, 110), 'print', (20, 18, 30))


_star('star0', 'ALL DAY\nBREAKFAST\n2.20', NEON[0])
_star('star1', 'PROPER\nTEA\n35p', NEON[1])
_star('star2', "NELL'S\nPIES\nstill 2.30", NEON[2])


@picture('transom_nell', 768, 80)
def _(p):
    p.d.rectangle([0, 0, 768, 80], fill=(238, 230, 204))
    p.words('TEAS  *  SNACKS  *  ROLLS  *  OPEN 6.30', (20, 12, 748, 68), 'gill', (150, 30, 28))
    p.fade(.10, .14, 3)


@picture('orbit', 160, 160)
def _(p):
    """Orbit cola: a ringed planet that tastes of cherry."""
    d = p.d
    d.rectangle([0, 0, 160, 160], fill=(18, 34, 96))
    for i in range(26):
        x, y = p.r.uniform(0, 160), p.r.uniform(0, 160)
        d.point([(x, y), (x+1, y)], fill=(230, 236, 255))
    d.ellipse([44, 30, 116, 102], fill=(214, 44, 40))
    d.arc([18, 46, 142, 88], 0, 180, fill=(250, 244, 226), width=7)
    d.arc([18, 46, 142, 88], 150, 390, fill=(250, 244, 226), width=3)
    p.words('ORBIT', (14, 104, 146, 146), 'fat', (250, 244, 226))


@picture('fridge_orbit', 176, 336)
def _(p):
    """Behind the glass door: cans in rows, milk, one sandwich."""
    d = p.d
    d.rectangle([0, 0, 176, 336], fill=(206, 222, 226))
    kinds = [((206, 40, 36), (250, 244, 226)), ((240, 130, 30), (60, 20, 10)), ((60, 150, 70), (246, 246, 220)), ((250, 220, 70), (120, 40, 20)), ((30, 60, 140), (240, 240, 240))]
    for s in range(5):
        y = 14+s*64
        d.rectangle([0, y+50, 176, y+54], fill=(120, 130, 134))
        x = 8
        while x < 160:
            if s == 3:
                d.rectangle([x, y+6, x+22, y+50], fill=(244, 246, 246), outline=(180, 190, 194))
                d.rectangle([x, y+22, x+22, y+34], fill=(60, 110, 190))
                x += 27
                continue
            if s == 4 and x > 60:
                d.polygon([(70, y+50), (112, y+50), (112, y+20)], fill=(236, 220, 176), outline=(120, 100, 70))
                p.words('egg?', (116, y+24, 164, y+44), 'print', (40, 40, 60))
                break
            c, i = kinds[(s*2+x//54) % 5]
            d.rounded_rectangle([x, y+8, x+17, y+50], 3, fill=c, outline=(70, 70, 76))
            d.ellipse([x+4, y+20, x+13, y+29], fill=i)
            x += 20


@picture('fight', 208, 304)
def _(p):
    p.d.rectangle([0, 0, 208, 304], fill=(240, 228, 190))
    p.d.rectangle([0, 0, 208, 50], fill=(178, 28, 30))
    p.words('BATHS HALL', (10, 8, 198, 44), 'poster', (250, 240, 210))
    p.words('BOXING', (10, 58, 198, 110), 'poster', (26, 24, 30))
    p.words('SAT 12 APRIL 7.30', (14, 114, 194, 132), 'gill', (178, 28, 30))
    p.words("'Gentle' Ray\nBOLLARD", (10, 134, 198, 180), 'slab', (26, 24, 30))
    p.words('v', (92, 186, 116, 203), 'italic', (178, 28, 30))
    p.words('Terry the\nTIDE', (10, 208, 198, 256), 'slab', (26, 24, 30))
    p.words('Ringside 6.00   Deep end 3.50', (12, 264, 196, 282), 'gill', (26, 24, 30))
    p.words('the pool will be covered', (30, 284, 178, 298), 'italic', (26, 24, 30))
    p.fade(.12, .16, 12)


@picture('calendar_a', 144, 208)
def _(p):
    p.d.rectangle([0, 0, 144, 208], fill=(244, 240, 228))
    from room_paint import etching
    p.im.paste(etching(128, 82, 12, 'ship', (40, 60, 90), (210, 222, 226)), (8, 8))
    p.words('QUAYSIDE CHANDLERY', (8, 94, 136, 106), 'gill', (30, 50, 90))
    p.words('MARCH 1997', (8, 108, 136, 124), 'plain', (170, 30, 30))
    for i in range(31):
        x, y = 8+((i+5) % 7)*18.4, 128+((i+5)//7)*14
        p.words(str(i+1), (x, y, x+16, y+11), 'light', (170, 30, 30) if (i+5) % 7 == 6 else INKY, 10)
        if i < 16:
            p.d.line([(x+1, y+1), (x+15, y+11)], fill=(60, 80, 150), width=1)


@picture('team_1974', 240, 160)
def _(p):
    """Port Athletic, who lost the semi-final by a goalpost."""
    w, h, d, r = p.w, p.h, p.d, p.r
    d.rectangle([0, 0, w, 74], fill=(150, 170, 176))
    d.rectangle([0, 60, w, h], fill=(70, 120, 60))
    for y, n, s in ((62, 7, .9), (92, 6, 1.05)):
        for i in range(n):
            x = 26+(w-52)/(n-1)*i
            d.rounded_rectangle([x-12*s, y, x+12*s, y+34*s], 4, fill=(206, 170, 40))
            d.line([(x, y+2), (x, y+32*s)], fill=(40, 40, 90), width=4)
            d.rectangle([x-10*s, y+34*s, x+10*s, y+46*s], fill=(40, 40, 90))
            d.ellipse([x-6*s, y-14*s, x+6*s, y+1], fill=(208, 170, 140))
            d.pieslice([x-8*s, y-16*s, x+8*s, y+4], 180, 360, fill=r.choice(((60, 40, 26), (30, 24, 20), (150, 110, 50), (110, 60, 30))))
    d.ellipse([w/2-7, 134, w/2+7, 148], fill=(230, 230, 224))
    p.take(p.im.filter(ImageFilter.GaussianBlur(.8)))
    p.words('PORT ATHLETIC 1974  (beaten semi-finalists)', (10, h-15, w-10, h-3), 'gill', (250, 246, 230), shade=(20, 30, 20))
    p.fade(.26, .16, 6)


@picture('credit', 192, 112)
def _(p):
    p.d.rectangle([0, 0, 192, 112], fill=(250, 248, 236))
    p.border(4, (170, 30, 30), 3)
    p.words('PLEASE DO NOT ASK\nFOR CREDIT.\nNell has a list.\nYou are on it.', (12, 10, 180, 102), 'print', (30, 28, 40))


@picture('radio_face', 176, 96)
def _(p):
    d = p.d
    d.rectangle([0, 0, 176, 96], fill=(44, 40, 38))
    for y in range(10, 84, 5):
        for x in range(8, 92, 5):
            d.point([(x, y), (x+1, y)], fill=(150, 144, 130))
    d.rectangle([100, 12, 168, 40], fill=(232, 214, 150))
    for i in range(9):
        d.line([(105+i*7, 16), (105+i*7, 26 if i % 2 else 32)], fill=(60, 40, 30))
    d.line([(141, 12), (141, 40)], fill=(210, 30, 30), width=2)
    for x in (116, 152):
        d.ellipse([x-12, 52, x+12, 76], fill=(190, 184, 170), outline=(20, 20, 20))
        d.line([(x, 64), (x+6, 56)], fill=(30, 30, 30), width=2)


@picture('open_card', 144, 72)
def _(p):
    p.d.rectangle([0, 0, 144, 72], fill=(250, 246, 230))
    p.border(4, (30, 100, 60), 3)
    p.words('OPEN', (12, 6, 132, 46), 'poster', (30, 100, 60))
    p.words('wipe your feet', (12, 46, 132, 64), 'print', (30, 30, 40))



# ==================================================================================================== one sheet a place
def smaller(name, k):
    """Drawn as large as above, kept k times as large."""
    from room_paint import PICTURES, Pen
    f, w, h, more = PICTURES[name]
    w1, h1 = max(8, round(w*k/4)*4), max(8, round(h*k/4)*4)

    def draw(p):
        q = Pen(w, h, seed=sum(map(ord, name)))
        f(q)
        p.take(q.im.convert('RGB').resize((w1, h1), Image.LANCZOS))
    PICTURES[name] = (draw, w1, h1, more)


for _k, _names in ((.70, 'etched_big mirror_keys poster_friday cig_front board_keys phone_cards pool_rules'),
                   (.75, 'union_banner hang_keys'), (.80, 'photo_ship0 photo_ship1 photo_ship2 photo_strike0 photo_strike1 photo_strike2 fight team_1974'),
                   (.84, 'juke_titles tv_page'), (.75, 'menu_nell fridge_orbit star0 star1 star2 credit'), (.66, 'gantry_keys transom_nell')):
    for _n in _names.split():
        smaller(_n, _k)


# ==================================================================================================== the Golden Fry
SEA = (86, 150, 136)


@tile('fry_tile')
def _(n):
    """White glaze, a hand wide, and here and there one of the old ones with a fish on it."""
    im = bricks(n, 71, (232, 236, 230), 8, 8, .045, 2, (170, 176, 170), 0.)
    d = ImageDraw.Draw(im)
    s = n//8
    for i, j, m in ((1, 2, 1), (5, 4, -1), (3, 7, 1), (6, 1, -1)):
        cx, cy = i*s+s/2, j*s+s/2
        d.ellipse([cx-17, cy-8, cx+15, cy+8], outline=SEA, width=3)
        d.polygon([(cx+m*13, cy), (cx+m*25, cy-9), (cx+m*25, cy+9)], outline=SEA, width=2)
        d.ellipse([cx-m*9-2, cy-4, cx-m*9+2, cy], fill=SEA)
        for q in range(3):
            d.arc([cx-6+q*7-4, cy-5, cx-6+q*7+4, cy+5], 300, 60, fill=SEA, width=1)
    return im


@tile('cream_fat')
def _(n):
    """Smooth plaster under gloss, yellower wherever the steam gets to."""
    g = np.random.default_rng(77)
    a = np.array([232, 226, 206], np.float32)*(.93+.12*periodic(n, g, 3, 4)[..., None])
    old = np.clip((periodic(n, g, 4, 5)-.52)*3, 0, 1)[..., None]*.22
    a = a*(1-old)+np.array([196, 160, 96], np.float32)*old
    return arr(a*(1+relief(periodic(n, g, 30, 2), .14)[..., None]))


@tile('vitrolite')
def _(n):
    """Sea-green glass in slabs, as every fried fish shop had it in 1936."""
    g = np.random.default_rng(72)
    y, x = np.mgrid[0:n, 0:n]
    a = np.array([78, 144, 130], np.float32)*(.95+.10*periodic(n, g, 3, 3)[..., None])
    a = a*np.where((y//(n//2)) % 2 == 0, 1., .955)[..., None]
    e = np.minimum(np.minimum(x % n, n-1-x % n), np.minimum(y % (n//2), n//2-1-y % (n//2)))
    a = np.where(e[..., None] < 2, np.array([40, 66, 60], np.float32), a)
    return arr(a)


@picture('fascia_fry', 1024, 128)
def _(p):
    p.cloudy((26, 78, 70), .08, 73)
    d = p.d
    gold, dark = (250, 200, 70), (8, 34, 32)
    d.rectangle([6, 6, 1017, 121], outline=gold, width=5)
    p.words('GOLDEN FRY', (214, 10, 810, 118), 'fat', gold, shade=dark)
    for m, cx in ((1, 116), (-1, 908)):                     # two fish that look at each other
        d.ellipse([cx-64, 34, cx+52, 94], fill=gold)
        d.polygon([(cx-m*56, 64), (cx-m*96, 34), (cx-m*86, 64), (cx-m*96, 94)], fill=gold)
        d.ellipse([cx+m*30-6, 50, cx+m*30+6, 62], fill=dark)
        d.arc([cx+m*22-14, 40, cx+m*22+14, 90], 90 if m > 0 else 270, 270 if m > 0 else 90, fill=dark, width=4)
        for q in range(4):
            for r in range(3):
                x, y = cx-m*(4+q*13), 50+r*14+(q % 2)*6
                d.arc([x-7, y-7, x+7, y+7], 90 if m > 0 else 270, 270 if m > 0 else 90, fill=dark, width=2)


@picture('prices', 448, 320)
def _(p):
    """White plastic letters pushed into black felt; the shop has run out of the letter E."""
    d = p.d
    p.cloudy((24, 34, 34), .3, 74)
    d.rectangle([5, 5, 442, 314], outline=(200, 204, 200), width=5)
    p.words('FISH FROM THE QUAY, NOT THE FREEZER', (20, 14, 428, 34), 'gill', (250, 210, 90))
    rows = [('COD', '1.95', 'CHIPS', '85p'), ('HADDOCK', '2.10', 'LARG3 CHIPS', '1.10'), ('PLAICE', '2.30', 'MUSHY P3AS', '45p'), ('ROCK', '1.80', 'CURRY SAUC3', '45p'),
            ('FISHCAK3', '60p', 'PICKL3D 3GG', '30p'), ('SAUSAG3', '65p', 'WALLY', '25p'), ('PI3', '1.05', 'SCRAPS', 'ask')]
    for i, (a, b, c, e) in enumerate(rows):
        y = 44+i*33
        for t, x0, x1, al, col in ((a, 22, 150, 'left', (240, 240, 232)), (b, 152, 210, 'right', (250, 210, 90)), (c, 234, 368, 'left', (240, 240, 232)), (e, 370, 426, 'right', (250, 210, 90))):
            p.words(t, (x0, y, x1, y+25), 'gill', col, 24, al)
    d.line([(222, 44), (222, 270)], fill=(120, 126, 122), width=2)
    p.words('O.A.P. SPECIAL MON-THUR BEFORE 5   1.60', (20, 284, 428, 304), 'gill', (140, 220, 200))


@picture('trawler', 512, 320)
def _(p):
    """Sixty tiles, painted in 1936 by the owner's sister: the Provider coming home, gulls in arrears."""
    w, h, d, r = p.w, p.h, p.d, Random(75)
    for y in range(h):
        t = y/h
        d.line([(0, y), (w, y)], fill=mixc((206, 222, 214), (246, 226, 176), min(1, t*1.9)) if y < 178 else mixc((96, 158, 150), (34, 92, 96), (y-178)/142))
    d.ellipse([376, 96, 452, 172], fill=(250, 214, 120))
    d.polygon([(0, 178), (0, 150), (60, 140), (120, 152), (170, 146), (214, 160), (250, 178)], fill=(120, 156, 146))
    d.rectangle([84, 100, 94, 148], fill=(226, 226, 210))                  # the lighthouse
    d.rectangle([84, 116, 94, 128], fill=(170, 60, 46))
    d.polygon([(82, 100), (96, 100), (89, 90)], fill=(60, 70, 70))
    for i in range(80):
        x, y, l = r.uniform(0, w), r.uniform(184, h), r.uniform(14, 60)
        d.arc([x, y, x+l, y+l*.26], 190, 350, fill=(206, 232, 222) if i % 3 else (24, 74, 80), width=2)
    d.polygon([(150, 196), (150, 166), (182, 176), (330, 178), (392, 146), (366, 222), (178, 226)], fill=(30, 78, 78))
    d.polygon([(154, 204), (380, 198), (368, 224), (176, 228)], fill=(150, 48, 38))
    d.line([(150, 170), (182, 180), (330, 182), (388, 150)], fill=(246, 240, 214), width=4)
    d.rectangle([206, 124, 270, 180], fill=(240, 232, 204))
    d.rectangle([202, 118, 274, 126], fill=(150, 48, 38))
    for i in range(4):
        d.rectangle([211+i*14, 134, 220+i*14, 148], fill=(60, 96, 100))
    d.polygon([(230, 118), (252, 118), (250, 82), (232, 82)], fill=(214, 160, 60))
    d.rectangle([231, 90, 251, 98], fill=(30, 30, 30))
    for i in range(7):
        d.ellipse([240-i*22-10-i*2, 66-i*7-8, 240-i*22+14+i*4, 66-i*7+12], fill=mixc((200, 196, 184), (226, 224, 206), i/7))
    for x, y0, y1 in ((302, 80, 180), (176, 98, 178)):
        d.line([(x, y1), (x, y0)], fill=(90, 56, 34), width=5)
    d.line([(302, 84), (386, 150)], fill=(60, 50, 40), width=2)
    d.line([(302, 84), (176, 102), (152, 168)], fill=(60, 50, 40), width=2)
    d.line([(302, 120), (344, 92)], fill=(90, 56, 34), width=3)
    p.words('PROVIDER  KM 41', (300, 180, 372, 194), 'gill', (246, 240, 214))
    d.polygon([(130, 214), (160, 204), (384, 208), (420, 216), (386, 236), (170, 238)], fill=(220, 238, 228))
    for i in range(14):
        x, y, s = r.uniform(110, 400), r.uniform(28, 120), r.uniform(5, 12)
        d.arc([x-s*2, y-s*.6, x, y+s], 200, 340, fill=(80, 90, 90), width=2)
        d.arc([x, y-s*.6, x+s*2, y+s], 200, 340, fill=(80, 90, 90), width=2)
    d.rectangle([0, 0, w-1, h-1], outline=SEA, width=9)
    d.rectangle([12, 12, w-13, h-13], outline=SEA, width=2)
    k = 512//10
    g = np.random.default_rng(76)
    a = np.asarray(p.im, np.float32)
    y, x = np.mgrid[0:h, 0:w]
    a = a*g.uniform(.94, 1.05, (h//k+2, w//k+2))[y//k, x//k][..., None]
    e = np.minimum(np.minimum(x % k, k-1-x % k), np.minimum(y % k, k-1-y % k))
    a = np.where(e[..., None] < 1, 196., a*(1+.10*(e < 4))[..., None])
    p.take(arr(a))


@picture('frying', 448, 72)
def _(p):
    """Neon behind glass over the range."""
    p.d.rectangle([0, 0, 448, 72], fill=(14, 40, 38))
    p.words('FRYING TONIGHT', (18, 12, 430, 60), 'gill', (255, 122, 60))
    p.d.line([(18, 66), (430, 66)], fill=(120, 240, 220), width=3)
    p.d.line([(18, 6), (430, 6)], fill=(120, 240, 220), width=3)


@picture('peas', 192, 128)
def _(p):
    p.d.rectangle([0, 0, 192, 128], fill=(180, 226, 120))
    p.words('MUSHY PEAS\nARE OFF', (12, 8, 180, 68), 'print', (20, 40, 20))
    p.words('No they are not. Brian', (12, 72, 180, 94), 'print', (170, 30, 40))
    p.words('They are now.', (40, 98, 180, 120), 'print', (20, 40, 20))


@picture('fryer', 176, 224)
def _(p):
    p.d.rectangle([0, 0, 176, 224], fill=(246, 238, 212))
    p.border(6, (190, 150, 60), 3)
    p.border(12, (190, 150, 60), 1)
    p.words('CERTIFICATE', (22, 18, 154, 40), 'roman', (70, 40, 24))
    p.words('KINGSMERE GUILD\nOF FISH FRIERS', (24, 46, 152, 84), 'roman', (40, 36, 34))
    p.words('RUNNER-UP\n1983', (24, 92, 152, 142), 'roman', (150, 30, 30))
    p.words('(there were two)', (24, 146, 152, 162), 'italic', (70, 40, 24))
    p.d.ellipse([70, 170, 106, 206], fill=(170, 34, 34))
    p.words('KGF', (76, 180, 100, 196), 'gill', (246, 226, 180))


@picture('fry_hours', 128, 160)
def _(p):
    p.d.rectangle([0, 0, 128, 160], fill=(26, 78, 70))
    p.border(4, (250, 200, 70), 3)
    p.words('MON - SAT', (12, 12, 116, 34), 'gill', (246, 238, 212))
    p.words('11.30 - 2\n4.30 - 11', (12, 40, 116, 88), 'gill', (250, 200, 70))
    p.words('SUNDAY', (12, 96, 116, 114), 'gill', (246, 238, 212))
    p.words('fish go to church', (10, 120, 118, 144), 'italic', (250, 200, 70))


for _n in ('trawler', 'prices'):
    smaller(_n, .8)


assert CREAM and mixc
