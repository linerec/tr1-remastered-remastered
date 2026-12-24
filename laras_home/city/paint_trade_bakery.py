"""Printed matter of Pennington's (places_trade.py): a board with a son on it, a list of prices, a list of who gets what at five."""
import math
from random import Random

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from room_paint import arr, mixc, periodic, picture, tile

CREAM, GOLD, OXIDE, INK = (244, 236, 216), (206, 158, 66), (120, 44, 36), (40, 36, 34)


@picture('pn_fascia', 1024, 104)
def _(p):
    p.cloudy((36, 66, 74), .16, 4)
    p.d.rectangle([8, 8, 1015, 95], outline=GOLD, width=2)
    p.d.rectangle([14, 14, 1009, 89], outline=mixc(GOLD, (36, 66, 74), .5), width=1)
    p.words('PENNINGTON', (190, 18, 640, 86), 'bodoni', GOLD, shade=(14, 28, 32))
    p.words('& SON', (656, 22, 836, 82), 'bodoni', mixc(GOLD, CREAM, .25), shade=(14, 28, 32))      # another hand, another gold: 1941
    p.words('BAKERS', (36, 34, 170, 70), 'caps', CREAM)
    p.words('SINCE 1911', (852, 38, 990, 68), 'caps', CREAM)


@picture('pn_prices', 230, 300)
def _(p):
    """White letters pushed into black felt; there were never enough of the letter E."""
    p.cloudy((26, 25, 28), .2, 2)
    for y in range(0, 300, 6):
        p.d.line([(0, y), (230, y)], fill=(16, 15, 18), width=2)
    p.border(3, (150, 110, 60), 6)
    p.words('BREAD', (20, 16, 210, 50), 'gill', (240, 236, 224))
    for i, (a, b) in enumerate((('LARGE TIN', '72p'), ('SMALL TIN', '48p'), ('BLOOMER', '82p'), ('COTTAGE', '88p'), ('COB', '70p'), ('ROLL', '22p'), ('ICED FINGER', '38p'), ('CHELSEA BUN', '45p'), ('PASTY', '95p'))):
        y = 58+i*22
        p.words(a, (20, y, 150, y+17), 'gillr', (240, 236, 224), 17, 'left')
        p.words(b, (160, y, 210, y+17), 'gillr', (240, 236, 224), 17, 'right')
    p.words("Y ST RDAY'S, HALF, AND HON ST", (18, 262, 212, 284), 'gillr', (240, 236, 224), 15)


@picture('pn_orders', 256, 200)
def _(p):
    p.cloudy((44, 52, 48), .5, 8)
    p.border(2, (140, 104, 62), 9)
    p.words('FIVE O\'CLOCK', (20, 14, 236, 42), 'print', (232, 232, 222))
    for i, t in enumerate(('Grand      60 rolls', "Nell       8 large, thick", 'Yard       40 baps', 'Kettle     June does her own', 'Infirmary  30 soft', 'Vicarage   1 small. Cut it.')):
        p.words(t, (22, 48+i*23, 240, 68+i*23), 'print', (222, 224, 214) if i != 3 else (240, 200, 170), 16, 'left')


@picture('pn_sold', 220, 150)
def _(p):
    p.cloudy((250, 246, 232), .05, 3)
    p.border(5, OXIDE, 4)
    p.words('SOLD OUT', (18, 18, 202, 76), 'bodoni', OXIDE)
    p.words('Six o\'clock tomorrow.\nSo will we be.', (18, 84, 202, 134), 'print', INK)


@picture('pn_open', 140, 100)
def _(p):
    p.cloudy((250, 246, 232), .05, 3)
    p.border(3, (36, 66, 74), 3)
    p.words('OPEN', (12, 10, 128, 58), 'bodoni', (36, 66, 74))
    p.words('until it has gone', (12, 62, 128, 88), 'print', INK)


@picture('pn_closed', 140, 100)
def _(p):
    p.cloudy((250, 246, 232), .05, 3)
    p.border(3, OXIDE, 3)
    p.words('SHUT', (12, 10, 128, 58), 'bodoni', OXIDE)
    p.words('it has gone', (12, 62, 128, 88), 'print', INK)


@picture('pn_sack', 150, 200)
def _(p):
    p.cloudy((226, 214, 186), .16, 6)
    p.d.ellipse([28, 26, 122, 120], outline=(40, 70, 120), width=5)
    for i in range(12):                                       # a millstone, dressed
        a = math.tau*i/12
        p.d.line([(75+12*math.cos(a), 73+12*math.sin(a)), (75+44*math.cos(a+.3), 73+44*math.sin(a+.3))], fill=(40, 70, 120), width=3)
    p.d.ellipse([65, 63, 85, 83], fill=(40, 70, 120))
    p.words('KINGSMERE\nROLLER MILLS', (8, 126, 142, 162), 'gill', (40, 70, 120))
    p.words('STRONG WHITE  32 kg', (10, 168, 140, 186), 'gill', (170, 40, 40))


@picture('pn_queue', 300, 190)
def _(p):
    """The bread strike, 1974: the queue went to the bridge. So did the policeman, in the end."""
    r = Random(4)
    im = Image.new('L', (600, 380), 196)
    d = ImageDraw.Draw(im)
    d.rectangle([0, 0, 600, 90], fill=226)
    d.polygon([(0, 20), (330, 96), (330, 230), (0, 300)], fill=128)
    for i in range(6):
        x = 14+i*54
        d.rectangle([x, 70+i*8, x+26, 130+i*5], fill=84)
    d.polygon([(0, 150), (120, 160), (120, 290), (0, 306)], fill=66)
    d.rectangle([14, 176, 90, 268], fill=214)
    d.polygon([(330, 96), (600, 130), (600, 190), (330, 214)], fill=158)
    d.polygon([(0, 300), (330, 224), (600, 200), (600, 380), (0, 380)], fill=168)
    for i in range(26):
        t = i/25
        x, y, s = 70+520*t**.8, 356-156*t**.72, 150*(1-t)**1.25+16
        g = r.choice((30, 52, 74, 96, 120))
        d.polygon([(x-s*.16, y), (x-s*.20, y-s*.72), (x+s*.20, y-s*.72), (x+s*.16, y)], fill=g)
        d.ellipse([x-s*.11, y-s*.98, x+s*.11, y-s*.70], fill=206)
        if i % 3:
            d.pieslice([x-s*.13, y-s*1.02, x+s*.13, y-s*.72], 180, 360, fill=g)
    d.rectangle([28, 210, 60, 352], fill=26)                  # him
    d.ellipse([30, 176, 58, 214], fill=206)
    d.polygon([(26, 188), (32, 158), (56, 158), (62, 188)], fill=20)
    im = im.filter(ImageFilter.GaussianBlur(1.6)).resize((300, 190), Image.LANCZOS)
    g = np.random.default_rng(3)
    a = np.asarray(im, np.float32)/255+.09*(g.random((190, 300))-.5)
    p.take(arr(np.clip(a, 0, 1)[..., None]*np.array([236, 220, 190])+18))


@picture('pn_award', 170, 220)
def _(p):
    p.cloudy((240, 230, 204), .12, 5)
    p.border(7, GOLD, 3)
    p.border(12, mixc(GOLD, CREAM, .4), 1)
    p.words('County Show\n1936', (20, 20, 150, 66), 'old', INK)
    p.words('Second Prize', (20, 72, 150, 100), 'garamond', OXIDE)
    p.words('for a\nTIN LOAF', (30, 104, 140, 146), 'garamond', INK)
    p.words('No first prize\nwas awarded.', (24, 152, 146, 184), 'italic', INK)
    p.d.ellipse([70, 188, 100, 212], fill=(150, 30, 30))


@picture('pn_gate', 220, 64)
def _(p):
    p.cloudy((240, 232, 212), .08, 5)
    p.border(3, (60, 60, 60), 2)
    p.words('MIND THE FLOUR', (10, 8, 210, 36), 'gill', INK)
    p.words('it gets everywhere, like family', (10, 38, 210, 56), 'print', INK)


@picture('pn_change', 168, 108)
def _(p):
    p.cloudy((250, 246, 232), .06, 3)
    p.border(4, OXIDE, 2)
    p.words('RIGHT MONEY\nPLEASE', (12, 10, 156, 58), 'gill', OXIDE)
    p.words('We have never had\nany other kind.', (12, 60, 156, 100), 'print', INK)


@picture('pn_tillback', 264, 232)
def _(p):
    """Brass, pressed in 1938 in a pattern of lilies nobody can now remember ordering."""
    p.cloudy((206, 164, 82), .30, 6)
    d, hi, lo = p.d, (248, 218, 140), (118, 80, 30)

    def leaf(x, y, a, l, w):
        q = [(x+l*t*math.cos(a)-w*math.sin(math.pi*t)*s*math.sin(a), y+l*t*math.sin(a)+w*math.sin(math.pi*t)*s*math.cos(a)) for s, ts in ((1, np.linspace(0, 1, 9)), (-1, np.linspace(1, 0, 9))) for t in ts]
        d.polygon([(u+1.5, v+1.5) for u, v in q], fill=lo)
        d.polygon(q, fill=(226, 186, 100))
        d.line([(x, y), (x+l*.9*math.cos(a), y+l*.9*math.sin(a))], fill=hi, width=1)
    for sx in (-1, 1):
        for i in range(5):
            leaf(132+sx*18, 214-i*9, -math.pi/2+sx*(.22+.30*i), 66+8*i, 7)
        for j in range(3):                                    # a scroll
            x, y, r0 = 132+sx*(44+32*j), 46+j*7, 17-3*j
            d.arc([x-r0+1, y-r0+1, x+r0+1, y+r0+1], 0, 330, fill=lo, width=4)
            d.arc([x-r0, y-r0, x+r0, y+r0], 0, 330, fill=hi, width=3)
    d.ellipse([84, 70, 180, 140], fill=lo)
    d.ellipse([82, 67, 178, 137], fill=(222, 182, 96), outline=hi, width=3)
    p.words('TROTT & TIBBS', (90, 80, 170, 100), 'caps', (92, 58, 20))
    p.words('No. 1938', (102, 104, 158, 120), 'garamond', (92, 58, 20))
    p.border(4, lo, 2)
    p.border(7, hi, 1)


def _tabs():
    for i, t in enumerate(('20', '2p')):
        def make(p, t=t):
            p.d.rectangle([0, 0, 64, 54], fill=(250, 246, 232))
            p.border(2, (40, 36, 34), 2)
            p.words(t, (6, 5, 58, 49), 'gill', (30, 28, 28))
        picture(f'pn_tab{i}', 64, 54)(make)


_tabs()


@picture('pn_heat', 96, 96)
def _(p):
    """The oven's one instrument."""
    p.d.rectangle([0, 0, 96, 96], fill=(248, 244, 232))
    for a, b, c in ((135, 225, (150, 176, 190)), (225, 315, (226, 170, 60)), (315, 405, (190, 40, 30))):
        p.d.arc([9, 9, 87, 87], a, b, fill=c, width=8)
    for i in range(13):
        a = math.radians(135+270*i/12)
        p.d.line([(48+27*math.cos(a), 48+27*math.sin(a)), (48+31*math.cos(a), 48+31*math.sin(a))], fill=INK, width=2 if i % 3 == 0 else 1)
    p.words('BREAD', (28, 60, 68, 72), 'gill', INK)


@picture('pn_kept', 90, 50)
def _(p):
    p.cloudy((250, 240, 210), .06, 5)
    p.words('KEPT', (6, 6, 84, 44), 'print', (150, 40, 40))


@picture('pn_bag', 120, 120)
def _(p):
    p.cloudy((246, 244, 236), .05, 5)
    for i in range(7):
        p.d.line([(i*18+6, 0), (i*18+6, 120)], fill=(206, 222, 226), width=4)
    p.d.ellipse([22, 30, 98, 92], fill=(246, 244, 236), outline=(36, 66, 74), width=3)
    p.words('PENNINGTON\n& SON', (28, 42, 92, 80), 'bodoni', (36, 66, 74))


@picture('pn_clock', 160, 160)
def _(p):
    """A works clock; dusted with flour since it was hung up."""
    p.d.rectangle([0, 0, 160, 160], fill=(236, 230, 214))
    p.d.ellipse([3, 3, 157, 157], fill=(248, 244, 232), outline=(50, 46, 44), width=5)
    for i in range(60):
        a = math.tau*i/60
        r0 = 62 if i % 5 else 56
        p.d.line([(80+r0*math.sin(a), 80-r0*math.cos(a)), (80+67*math.sin(a), 80-67*math.cos(a))], fill=INK, width=1 if i % 5 else 3)
    for i in range(1, 13):
        a = math.tau*i/12
        x, y = 80+45*math.sin(a), 80-45*math.cos(a)
        p.words(str(i), (x-11, y-9, x+11, y+9), 'roman', INK)


def _tickets():
    for i, n in enumerate(('Large tin 72', 'Bloomer 82', 'Cottage 88', 'Cob 70', 'Plait 95')):
        def make(p, n=n):
            p.cloudy((252, 248, 236), .04, 2)
            p.words(n, (4, 3, 92, 25), 'print', (120, 30, 30))
        picture(f'pn_t{i}', 96, 28)(make)


_tickets()


# ---------------------------------------------------------------------------------------------------- what repeats
@tile('crust_pn')
def _(n):
    """Crust: blisters, a bloom of flour, darker where the oven had more to say. Pale: every loaf brings its own brown."""
    g = np.random.default_rng(31)
    a, b, c = periodic(n, g, 5, 5), periodic(n, g, 18, 4), periodic(n, g, 60, 3)
    spots = np.clip((c-.60)*6, 0, 1)
    v = (.72+.40*a)*(1-.24*spots)+.12*(b-.5)
    dust = np.clip((periodic(n, g, 9, 5)-.56)*3.2, 0, 1)*.42
    base = np.array([238, 206, 160], np.float32)*v[..., None]
    return arr(base*(1-dust[..., None])+np.array([250, 244, 230], np.float32)*dust[..., None])


@tile('pn_floor')
def _(n):
    """Little tiles of 1911, cream, with a blue key: walked hollow in front of the counter."""
    g = np.random.default_rng(12)
    k = 16
    s = n//k
    a = np.zeros((n, n, 3), np.float32)
    for i in range(k):
        for j in range(k):
            u, v = i % 8, j % 8
            blue = (u in (0, 7) and v % 2 == 0) or (v in (0, 7) and u % 2 == 0) or (u, v) in ((3, 3), (4, 4), (3, 4), (4, 3))
            red = (u, v) in ((2, 2), (5, 5), (2, 5), (5, 2))
            c = (70, 104, 118) if blue else (150, 72, 56) if red else (226, 216, 192)
            a[i*s:(i+1)*s, j*s:(j+1)*s] = np.array(c, np.float32)*g.uniform(.88, 1.06)
    y, x = np.mgrid[0:n, 0:n]
    e = np.minimum(np.minimum(x % s, s-1-x % s), np.minimum(y % s, s-1-y % s))
    a = np.where(e[..., None] < 1, np.array([120, 112, 98], np.float32), a)
    return arr(a*(.80+.34*periodic(n, g, 4)[..., None]))


@tile('pn_quarry')
def _(n):
    """The bakehouse floor: red clay under a hundred years of flour, swept every day and never clean."""
    g = np.random.default_rng(14)
    k = 4
    s = n//k
    a = np.zeros((n, n, 3), np.float32)
    for i in range(k):
        for j in range(k):
            a[i*s:(i+1)*s, j*s:(j+1)*s] = np.array((128, 66, 48), np.float32)*g.uniform(.82, 1.12)
    y, x = np.mgrid[0:n, 0:n]
    e = np.minimum(np.minimum(x % s, s-1-x % s), np.minimum(y % s, s-1-y % s))
    a = np.where(e[..., None] < 3, np.array([196, 184, 164], np.float32), a)
    f = np.clip((periodic(n, g, 3, 6)-.40)*2.4, 0, 1)*.72
    return arr(a*(1-f[..., None])+np.array([232, 224, 206], np.float32)*f[..., None])
