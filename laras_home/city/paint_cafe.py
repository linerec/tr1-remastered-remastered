"""What is painted, printed and written in the Copper Kettle. Own inventions, all of it. See room_paint.py."""
import math
from random import Random

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from paint_a import mono
from room_paint import arr, cloud, mixc, periodic, picture, relief, tile

LEAF, BOTTLE, CARD = (224, 178, 92), (16, 48, 38), (240, 234, 216)
INK, CHALK = (30, 26, 24), (232, 230, 220)


# ==================================================================================================== the front
def _gold(p, words, box, face, size=400, align='centre'):
    """Letters laid in leaf: a dark edge below, a light one above."""
    for dx, dy, c in ((3, 4, (4, 16, 12)), (-1, -1, (255, 232, 168)), (0, 0, LEAF)):
        p.words(words, tuple(v+(dx if i % 2 == 0 else dy) for i, v in enumerate(box)), face, c, size, align)


def _kettle(d, x, y, s, ink, thick=3):
    """The sign, as a line would have it."""
    d.pieslice([x-s, y-s*.75, x+s, y+s*.95], 180, 360, fill=ink)
    d.polygon([(x-s, y+s*.08), (x+s, y+s*.08), (x+s*.78, y+s*.75), (x-s*.78, y+s*.75)], fill=ink)
    d.polygon([(x+s*.8, y+s*.35), (x+s*1.55, y-s*.45), (x+s*1.72, y-s*.42), (x+s*.92, y+s*.02)], fill=ink)
    d.arc([x-s*.62, y-s*1.55, x+s*.62, y+s*.1], 180, 360, fill=ink, width=thick)
    d.ellipse([x-s*.12, y-s*.98, x+s*.12, y-s*.74], fill=ink)


@picture('ck_fascia', 1024, 116)
def _(p):
    p.cloudy(BOTTLE, .16, 11)
    p.d.rectangle([7, 7, 1016, 108], outline=LEAF, width=2)
    p.d.rectangle([12, 12, 1011, 103], outline=(150, 112, 56), width=1)
    _gold(p, 'The Copper Kettle', (196, 14, 828, 104), 'bodoni')
    _gold(p, 'TEAS', (40, 40, 150, 78), 'caps')
    _gold(p, 'COFFEE', (868, 40, 992, 78), 'caps')
    for x in (172, 846):
        _kettle(p.d, x, 60, 13, LEAF, 2)


@picture('ck_fascia2', 1024, 156)
def _(p):
    p.cloudy(BOTTLE, .16, 12)
    p.d.rectangle([8, 8, 1015, 147], outline=LEAF, width=3)
    _gold(p, 'The Copper Kettle', (60, 10, 964, 108), 'bodoni', 78)
    _gold(p, 'HOBDAY', (250, 114, 470, 140), 'caps')
    _gold(p, 'SINCE 1926', (520, 114, 790, 140), 'caps')
    p.d.ellipse([491, 123, 499, 131], fill=LEAF)


@picture('ck_corner', 256, 116)
def _(p):
    p.cloudy(BOTTLE, .16, 13)
    p.d.rectangle([7, 7, 248, 108], outline=LEAF, width=2)
    _gold(p, 'CAFÉ', (30, 18, 226, 98), 'bodoni')


@picture('ck_aboard', 212, 324)
def _(p):
    p.cloudy((34, 36, 36), .3, 5)
    p.words('SOUP\nyes', (20, 14, 192, 96), 'print', CHALK)
    p.words('CAKE\nobviously', (20, 98, 192, 178), 'print', (244, 206, 150))
    p.words('WEATHER\nindoors: fine', (20, 180, 192, 262), 'print', (180, 214, 226))
    p.words('mind the step.\nthere is no step.', (20, 270, 192, 314), 'hand', CHALK)
    _dust(p, 4)


@picture('ck_hours', 200, 240)
def _(p):
    p.cloudy(CARD, .08, 2)
    p.border(6, BOTTLE, 2)
    p.words('OPEN', (20, 14, 180, 60), 'bodoni', BOTTLE)
    p.words('weekdays  7 till 8\nSaturday  8 till 8\nSunday  9 till 6', (20, 66, 180, 146), 'garamond', INK)
    p.words('Christmas Day: we are\nupstairs. Do not ring.', (20, 156, 180, 224), 'hand', (30, 50, 110))


def _dust(p, seed):
    """Chalk, wiped with a sleeve."""
    g = np.random.default_rng(seed)
    a = np.asarray(p.im, np.float32)
    a = a*(.86+.2*cloud(p.w, p.h, g)[..., None])+(18*np.clip(cloud(p.w, p.h, g, 3, 4)-.45, 0, 1)*3)[..., None]
    p.take(arr(a+g.normal(0, 3, a.shape)))


@picture('ck_menu', 640, 420)
def _(p):
    """Len writes it on Mondays, and on Mondays he is at his best."""
    p.cloudy((32, 36, 35), .35, 6)
    p.words('The Copper Kettle', (120, 10, 520, 58), 'script', (244, 206, 150))
    p.d.line([(60, 66), (580, 66)], fill=CHALK, width=2)
    left = [('pot of tea, one', '80p'), ('pot of tea, two', '1.40'), ('coffee, from Gina', '95p'), ('  with milk, told off', '1.10'), ('hot chocolate', '1.05'), ('ginger beer', '75p')]
    right = [('Victoria sponge', '1.20'), ('chocolate, if left', '1.35'), ('lemon loaf', '90p'), ('scone, jam, an opinion', '1.10'), ('toasted teacake', '85p'), ('soup & bread', '1.95')]
    for x, rows in ((30, left), (336, right)):
        for i, (a, b) in enumerate(rows):
            y = 82+i*44
            p.words(a, (x, y, x+214, y+34), 'print', CHALK, 24, 'left')
            p.words(b, (x+216, y, x+276, y+34), 'print', (244, 206, 150), 24, 'right')
    p.d.line([(320, 84), (320, 340)], fill=(120, 124, 120), width=1)
    p.words('no credit, no cappuccino after eleven, no singing before', (40, 362, 600, 404), 'hand', (180, 214, 226), 26)
    _dust(p, 9)


# ==================================================================================================== small print
@picture('ck_card', 100, 150)
def _(p):
    p.cloudy(CARD, .08, 4)
    p.border(4, BOTTLE, 2)
    _kettle(p.d, 48, 38, 15, (176, 96, 52), 3)
    p.words('This table is\nyours until you\nhave finished\nyour cup.', (10, 60, 90, 116), 'garamond', INK)
    p.words('Nobody has ever\nmeasured a cup.', (10, 118, 90, 142), 'hand', (70, 60, 50))


@picture('ck_gina', 320, 86)
def _(p):
    p.cloudy((20, 58, 46), .12, 3)
    p.words('Gina', (90, 2, 230, 74), 'script', (250, 224, 160), shade=(4, 20, 14))
    p.words('NOBODY BUT LEN', (96, 70, 224, 84), 'gill', (214, 178, 110), 12)
    for x in (46, 274):
        p.d.line([(x-34, 44), (x+34, 44)], fill=(214, 178, 110), width=2)


@picture('ck_gauge', 72, 72)
def _(p):
    p.d.rectangle([0, 0, 72, 72], fill=(196, 160, 90))
    p.d.ellipse([3, 3, 69, 69], fill=(244, 240, 226), outline=(60, 50, 40), width=2)
    for i in range(11):
        a = math.radians(225-27*i)
        p.d.line([(36+24*math.cos(a), 36-24*math.sin(a)), (36+30*math.cos(a), 36-30*math.sin(a))], fill=(160, 30, 24) if i > 7 else INK, width=2)
    p.d.line([(36, 36), (36+22*math.cos(1.2), 36-22*math.sin(1.2))], fill=INK, width=2)
    p.d.ellipse([33, 33, 39, 39], fill=INK)


@picture('ck_marble', 256, 256)
def _(p):
    """Grey rivers in milk, and rings where cups have been."""
    g = np.random.default_rng(17)
    n = 256
    y, x = np.mgrid[0:n, 0:n]/n
    w = periodic(n, g, 3, 5)
    v = np.abs(np.sin((x*1.3+y*2.1+w*2.4)*math.pi*1.6))
    t = np.abs(np.sin((x*2.6-y*1.1+w*3.1)*math.pi*2.3))
    a = 226-60*np.exp(-v*16)-26*np.exp(-t*24)-18*w
    a = np.stack([a, a*1.0, a*.985], 2)
    p.take(arr(a))
    r = Random(3)
    q = Image.new('L', (n, n), 0)
    d = ImageDraw.Draw(q)
    for _ in range(4):
        cx, cy, e = r.uniform(50, 206), r.uniform(50, 206), 19
        d.arc([cx-e, cy-e, cx+e, cy+e], r.uniform(0, 200), r.uniform(230, 420), fill=70, width=2)
    p.im.paste((150, 112, 74), (0, 0), q.filter(ImageFilter.GaussianBlur(.8)))
    p.take(p.im)


@picture('ck_cane', 128, 128)
def _(p):
    p.d.rectangle([0, 0, 128, 128], fill=(72, 48, 30))
    for i in range(-16, 33):
        for c, w in (((214, 178, 116), 3),):
            p.d.line([(i*8, 0), (i*8, 128)], fill=c, width=w-1)
            p.d.line([(0, i*8), (128, i*8)], fill=mixc(c, (0, 0, 0), .12), width=w-1)
            p.d.line([(i*8, 0), (i*8+128, 128)], fill=mixc(c, (0, 0, 0), .06), width=1)
            p.d.line([(i*8, 128), (i*8+128, 0)], fill=mixc(c, (0, 0, 0), .18), width=1)


@picture('ck_paper', 96, 420)
def _(p):
    p.cloudy((222, 214, 194), .1, 5)
    p.words('THE\nKINGSMERE\nCOURIER', (6, 6, 90, 64), 'old', INK)
    p.d.line([(6, 68), (90, 68)], fill=INK, width=2)
    p.words('BUS LATE;\nMAN WAITS', (6, 74, 90, 124), 'slab', INK)
    p.d.rectangle([8, 132, 88, 192], fill=(150, 144, 132))
    for i in range(3):
        p.lines((8, 202+i*70, 88, 262+i*70), 9, (90, 84, 74), 1)


@picture('ck_dial', 192, 192)
def _(p):
    p.cloudy((244, 238, 220), .08, 6)
    c = 96
    p.d.ellipse([3, 3, 189, 189], outline=INK, width=2)
    for i in range(60):
        a = math.tau*i/60
        r = 82 if i % 5 else 76
        p.d.line([(c+r*math.sin(a), c-r*math.cos(a)), (c+88*math.sin(a), c-88*math.cos(a))], fill=INK, width=1 if i % 5 else 3)
    for i, t in enumerate(('XII', 'I', 'II', 'III', 'IV', 'V', 'VI', 'VII', 'VIII', 'IX', 'X', 'XI')):
        a = math.tau*i/12
        x, y = c+61*math.sin(a), c-61*math.cos(a)
        p.words(t, (x-16, y-11, x+16, y+11), 'roman', INK, 19)
    p.words('HOBDAY', (66, 118, 126, 132), 'caps', (90, 70, 50))
    p.d.ellipse([c-4, c-4, c+4, c+4], fill=INK)


@picture('ck_baro', 176, 176)
def _(p):
    p.cloudy((240, 234, 214), .08, 7)
    c = 88
    p.d.ellipse([4, 4, 172, 172], outline=INK, width=2)
    for i, t in enumerate(('STORMY', 'RAIN', 'CHANGE', 'FAIR', 'VERY DRY')):
        a = -2.0+i*1.0
        x, y = c+52*math.sin(a), c-52*math.cos(a)
        p.words(t, (x-24, y-9, x+24, y+9), 'garamond', INK, 13)
    for i in range(41):
        a = -2.2+i*.11
        p.d.line([(c+72*math.sin(a), c-72*math.cos(a)), (c+80*math.sin(a), c-80*math.cos(a))], fill=INK, width=1)
    a = 1.0
    p.d.line([(c-20*math.sin(a), c+20*math.cos(a)), (c+66*math.sin(a), c-66*math.cos(a))], fill=(20, 26, 60), width=3)
    p.d.ellipse([c-5, c-5, c+5, c+5], fill=(196, 150, 70))


@picture('ck_thermo', 40, 184)
def _(p):
    p.cloudy((240, 234, 214), .06, 8)
    p.d.rectangle([17, 14, 22, 160], fill=(210, 206, 196), outline=INK)
    p.d.rectangle([18, 74, 21, 166], fill=(170, 24, 24))
    p.d.ellipse([13, 158, 27, 172], fill=(170, 24, 24))
    for i in range(13):
        p.d.line([(26, 20+i*11), (34 if i % 3 == 0 else 30, 20+i*11)], fill=INK)


@picture('ck_sum', 160, 80)
def _(p):
    p.d.rectangle([0, 0, 160, 80], fill=(24, 24, 26))
    for i, t in enumerate('0095'):
        p.d.rectangle([10+i*36, 10, 40+i*36, 70], fill=(244, 240, 228))
        p.words(t, (12+i*36, 12, 38+i*36, 68), 'plain', INK)


def _tag(name, text):
    @picture(name, 128, 56)
    def _(p):
        p.cloudy(CARD, .06, len(text))
        p.d.rectangle([2, 2, 125, 53], outline=BOTTLE, width=1)
        p.words(text, (6, 5, 122, 51), 'print', INK, 22)


for _i, _t in enumerate(('Victoria\n1.20', 'chocolate\n(some)', 'lemon\n90p', 'scones\nthis morning', 'tarts\n25p', 'eclairs\n60p', "teacakes\nMrs Ormerod's")):
    _tag(f'ck_tag{_i}', _t)


@picture('ck_mind', 240, 128)
def _(p):
    p.cloudy((236, 230, 208), .1, 9)
    p.border(6, (22, 44, 92), 3, 8)
    p.words('MIND THE BUCKET', (18, 14, 222, 62), 'gill', (22, 44, 92))
    p.words('It has been reported.', (30, 64, 210, 92), 'garamond', (22, 44, 92))
    p.words('it has been reported since 1983', (18, 94, 222, 118), 'hand', (130, 40, 34))


@picture('ck_steamer', 256, 384)
def _(p):
    """Day trips, which ended in 1938 with a misunderstanding about the tide."""
    h = p.h
    for y in range(h):
        p.d.line([(0, y), (256, y)], fill=mixc((244, 196, 120), (240, 226, 190), min(1, y/190)) if y < 210 else mixc((44, 110, 124), (18, 58, 74), (y-210)/174))
    d = p.d
    d.ellipse([150, 52, 214, 116], fill=(250, 238, 200))
    d.polygon([(0, 232), (64, 236), (226, 204), (256, 208), (214, 262), (20, 262)], fill=(24, 30, 40))
    d.polygon([(40, 236), (46, 214), (190, 188), (206, 206)], fill=(238, 232, 214))
    d.polygon([(96, 214), (92, 150), (122, 146), (128, 206)], fill=(196, 88, 42))
    d.polygon([(92, 156), (92, 150), (122, 146), (123, 156)], fill=(24, 30, 40))
    for i in range(5):
        r = 16+i*9
        d.ellipse([70-i*22-r, 124-i*13-r*.7, 70-i*22+r, 124-i*13+r*.7], fill=mixc((250, 244, 228), (244, 206, 140), i/6))
    for i in range(9):
        y = 262+i*13
        d.line([(0+i*9 % 40, y), (256, y-4)], fill=mixc((120, 176, 180), (18, 58, 74), i/9), width=2)
    d.rectangle([0, 0, 256, 48], fill=(18, 44, 58))
    p.words('KINGSMERE BY SEA', (12, 6, 244, 42), 'gill', (250, 238, 200))
    d.rectangle([0, 322, 256, 384], fill=(18, 44, 58))
    p.words('THERE AND BACK, 2/6', (14, 328, 242, 354), 'gill', (250, 238, 200))
    p.words('back not guaranteed', (30, 354, 226, 378), 'italic', (244, 196, 120))
    p.fade(.10, .12, 6)


@picture('ck_shop1926', 288, 200)
def _(p):
    """The first morning: Edith Hobday, a kettle, a boy who moved."""
    w, h, d = p.w, p.h, p.d
    g = lambda v: (int(v),)*3
    d.rectangle([0, 0, w, h], fill=g(196))
    d.rectangle([14, 20, w-14, h-26], fill=g(78))
    d.rectangle([20, 26, w-20, 50], fill=g(40))
    p.words('THE COPPER KETTLE', (34, 28, w-34, 48), 'bodoni', g(226))
    for x in (28, 196):
        d.rectangle([x, 58, x+64, 142], fill=g(46), outline=g(150), width=2)
        for i in range(3):
            d.line([(x+16*(i+1), 58), (x+16*(i+1), 142)], fill=g(120))
        for i in range(4):
            _kettle(d, x+12+i*14, 134, 5, g(170), 1)
    d.rectangle([116, 58, 172, h-26], fill=g(28))
    d.rectangle([0, h-28, w, h], fill=g(150))
    d.polygon([(130, 104), (158, 104), (166, h-28), (122, h-28)], fill=g(196))        # an apron
    d.rectangle([128, 96, 160, 126], fill=g(60))
    d.polygon([(131, 118), (157, 118), (164, h-30), (124, h-30)], fill=g(214))
    d.ellipse([137, 76, 151, 96], fill=g(178))
    d.pieslice([134, 72, 154, 92], 170, 370, fill=g(52))
    _kettle(d, 176, 150, 11, g(206), 2)
    for i in range(5):                                      # the boy
        d.ellipse([92+i*3, 116-i, 104+i*3, 130-i], fill=g(120+i*8))
        d.rectangle([90+i*3, 130-i, 106+i*3, h-28], fill=g(70+i*9))
    mono(p, 26, 1., .8)
    p.words('6 April 1926', (18, h-24, 130, h-9), 'hand', (246, 244, 236), shade=(20, 20, 20), align='left')


@picture('ck_len1961', 224, 160)
def _(p):
    """The day Gina came ashore. Four men, a crate, a small boy sitting on it."""
    w, h, d, r = p.w, p.h, p.d, Random(4)
    g = lambda v: (int(v),)*3
    d.rectangle([0, 0, w, 92], fill=g(200))
    d.rectangle([0, 60, 120, 92], fill=g(120))
    d.polygon([(110, 92), (120, 30), (224, 14), (224, 92)], fill=g(66))
    d.rectangle([0, 90, w, h], fill=g(138))
    d.rectangle([80, 80, 150, 136], fill=g(170), outline=g(60), width=2)
    for i in range(5):
        d.line([(80, 90+i*10), (150, 90+i*10)], fill=g(120))
    p.words('GINA?', (90, 98, 140, 122), 'type', g(30))
    for x, s in ((40, 1.), (64, .95), (166, 1.05), (192, .98)):
        c = r.randrange(36, 84)
        d.rounded_rectangle([x-11*s, 74, x+11*s, 142], 6, fill=g(c))
        d.ellipse([x-6*s, 58, x+6*s, 75], fill=g(170))
        d.pieslice([x-8*s, 55, x+8*s, 71], 180, 360, fill=g(c*.6))
    d.rounded_rectangle([108, 52, 124, 82], 4, fill=g(222))
    d.ellipse([110, 40, 122, 54], fill=g(184))
    mono(p, 61, .6, .7)


@picture('ck_letter', 160, 208)
def _(p):
    """From the council, about the ceiling."""
    p.cloudy((236, 232, 220), .06, 12)
    p.words('CITY OF KINGSMERE\nDepartment of Works', (12, 10, 148, 38), 'caps', INK)
    p.words('14 March 1983', (80, 42, 150, 54), 'type', INK, 10, 'right')
    p.lines((14, 62, 146, 120), 7, (80, 76, 70), 1)
    p.words('...will be attended to\nin due course.', (14, 122, 146, 148), 'type', INK, 11, 'left')
    p.lines((14, 152, 120, 166), 2, (80, 76, 70), 1)
    p.words('still due. L.H.', (30, 172, 150, 200), 'hand', (30, 50, 110))


@picture('ck_label_tea', 96, 72)
def _(p):
    p.cloudy((176, 96, 52), .12, 3)
    p.d.rectangle([4, 4, 91, 67], outline=(250, 224, 160), width=1)
    p.words('ASSAM', (10, 8, 86, 38), 'bodoni', (250, 232, 184))
    p.words('No. 2', (20, 42, 76, 62), 'garamond', (250, 232, 184))


# ==================================================================================================== what repeats
@tile('ck_floor')
def _(n):
    """Fired clay, 1926: brown-black, cream, ochre and green in stars, walked soft."""
    q = n*2
    im = Image.new('RGB', (q, q), (44, 40, 38))
    d = ImageDraw.Draw(im)
    r = Random(26)
    m = 4                                                    # four stars across
    s = q/m
    cream, black, ochre, green = (206, 194, 168), (70, 62, 58), (178, 142, 98), (106, 122, 102)

    def tone(c):
        k = r.uniform(.88, 1.10)
        return tuple(int(min(255, v*k)) for v in c)

    def shape(pts, c, grow=-.012):
        cx, cy = sum(x for x, _ in pts)/len(pts), sum(y for _, y in pts)/len(pts)
        for ox in (-q, 0, q):
            for oy in (-q, 0, q):
                d.polygon([((cx+(x-cx)*(1+grow*3))+ox, (cy+(y-cy)*(1+grow*3))+oy) for x, y in pts], fill=c)
    for i in range(m):
        for j in range(m):
            x, y = i*s, j*s
            e = s*.2929                                      # an octagon and the square between four of them
            shape([(x+e, y), (x+s-e, y), (x+s, y+e), (x+s, y+s-e), (x+s-e, y+s), (x+e, y+s), (x, y+s-e), (x, y+e)], tone(cream))
            shape([(x-e, y), (x, y-e), (x+e, y), (x, y+e)], tone(black))
            c, k = (x+s/2, y+s/2), s*(.27 if (i+j) % 2 else .13)
            for a in range(8):
                t = math.tau*a/8+math.pi/8
                p0 = (c[0]+k*math.cos(t), c[1]+k*math.sin(t))
                l, h = t-math.pi/8, t+math.pi/8
                k2 = k*.52
                shape([c, (c[0]+k2*math.cos(l), c[1]+k2*math.sin(l)), p0, (c[0]+k2*math.cos(h), c[1]+k2*math.sin(h))], tone(ochre if a % 2 else green), -.03)
    a = np.asarray(im.resize((n, n), Image.LANCZOS), np.float32)
    g = np.random.default_rng(5)
    return arr(a*(.80+.34*periodic(n, g, 6)[..., None])*(.96+.08*g.random((n, n, 1))))


@tile('ck_border')
def _(n):
    """The same clay as a plain field: black and cream in a check."""
    g = np.random.default_rng(6)
    y, x = np.mgrid[0:n, 0:n]
    k = n//8
    a = np.where((((x//k)+(y//k)) % 2)[..., None] > 0, np.array([210, 198, 170.]), np.array([54, 50, 48.]))
    e = np.minimum(np.minimum(x % k, k-1-x % k), np.minimum(y % k, k-1-y % k))[..., None]
    a = np.where(e < 1.2, np.array([44, 40, 38.]), a)
    return arr(a*(.82+.32*periodic(n, g, 6)[..., None]))


@tile('ck_glaze')
def _(n):
    """Bottle green, poured on by hand: no two alike, darker where it ran together."""
    g = np.random.default_rng(14)
    a = np.zeros((n, n, 3), np.float32)
    w, h = n//4, n//8
    y, x = np.mgrid[0:n, 0:n]
    for j in range(8):
        for i in range(-1, 5):
            o = (w//2 if j % 2 else 0)
            m = (y//h == j) & ((x+o)//w == i+(1 if o else 0))
            a[m] = np.array([24, 74, 54], np.float32)*g.uniform(.74, 1.24)+g.uniform(-5, 5, 3)
    xx = (x+np.where((y//h) % 2 == 1, w//2, 0)) % w
    e = np.minimum(np.minimum(xx, w-1-xx), np.minimum(y % h, h-1-y % h))
    a *= (1-.45*np.exp(-e/5.))[..., None]
    a = np.where(e[..., None] < 1.6, np.array([20, 32, 28.]), a)
    return arr(a*(.86+.26*periodic(n, g, 7)[..., None]))


@tile('ck_wall')
def _(n):
    """Distemper over paper over distemper, the colour of tea with plenty of milk."""
    g = np.random.default_rng(15)
    a = np.array([234, 220, 188], np.float32)*(.92+.13*periodic(n, g, 4, 6)[..., None])
    fine = periodic(n, g, 48, 3)
    return arr(a*(1+(fine[..., None]-.5)*.10))


@tile('ck_tin')
def _(n):
    """Pressed tin, two foot to the panel, painted cream every coronation."""
    y, x = np.mgrid[0:n, 0:n]/n
    u, v = (x*2) % 1-.5, (y*2) % 1-.5
    r, a = np.hypot(u, v), np.arctan2(v, u)
    side = np.maximum(abs(u), abs(v))
    h = np.where(side > .475, .5, 0.)
    h += np.exp(-((side-.43)/.016)**2)*.7+np.exp(-((side-.39)/.010)**2)*.4
    h += np.exp(-((r-.27)/.012)**2)*.7+np.clip(1-abs(r-.215-.022*np.cos(a*16))/.020, 0, 1)*.7
    h += np.clip(1-r/(.085+.050*np.cos(a*8)), 0, 1)*1.3
    h += np.exp(-(np.hypot(abs(u)-.335, abs(v)-.335)/.034)**2)*1.1
    g = np.random.default_rng(16)
    return arr(np.array([236, 226, 202], np.float32)*(1+.62*relief(h, .7)[..., None]-.10*np.clip(h, 0, 1)[..., None])*(.95+.07*periodic(n, g, 3, 5)[..., None]))


@picture('ck_rose', 512, 512)
def _(p):
    """In the middle of the floor, laid in 1926 by a cousin who was paid in dinners: a kettle, a rope, the four winds."""
    n, d = 512, p.d
    cream, black, ochre, green, copper = (206, 194, 168), (62, 55, 52), (178, 142, 98), (92, 114, 94), (170, 98, 62)
    d.rectangle([0, 0, n, n], fill=cream)
    for k, c in ((0, black), (14, cream), (26, green), (40, cream)):
        d.rectangle([k, k, n-1-k, n-1-k], fill=c)
    for i in range(4):                                       # a fan in every corner
        x, y = (62, n-62)[i % 2], (62, n-62)[i//2]
        for r, c in ((44, green), (30, cream), (18, ochre)):
            d.ellipse([x-r, y-r, x+r, y+r], fill=c)
    m = n/2
    for r, c in ((206, black), (197, cream), (186, ochre), (170, cream), (163, black), (158, cream)):
        d.ellipse([m-r, m-r, m+r, m+r], fill=c)
    for i in range(60):                                      # the rope
        t = math.tau*i/60
        a, b = (m+171*math.cos(t), m+171*math.sin(t)), (m+185*math.cos(t+.07), m+185*math.sin(t+.07))
        d.line([a, b], fill=black, width=3)
    for i in range(16):
        t = math.tau*i/16-math.pi/2
        k = (150, 78, 112, 78)[i % 4]
        for s, c in ((-1, black if i % 4 == 0 else green), (1, ochre)):
            d.polygon([(m, m), (m+30*math.cos(t+s*.42), m+30*math.sin(t+s*.42)), (m+k*math.cos(t), m+k*math.sin(t))], fill=c)
    d.ellipse([m-72, m-72, m+72, m+72], fill=black)
    d.ellipse([m-67, m-67, m+67, m+67], fill=cream)
    _kettle(d, m-6, m+8, 36, copper, 6)
    p.words('1926', (m-30, m+38, m+30, m+58), 'serif', black)
    g = np.random.default_rng(27)                            # small stones, no two of one colour
    a = np.asarray(p.im, np.float32)
    y, x = np.mgrid[0:n, 0:n]
    q = 7
    tone = g.uniform(.86, 1.10, (n//q+2, n//q+2))
    a = a*tone[y//q, x//q][..., None]
    e = np.minimum(x % q, y % q) < 1
    a = np.where(e[..., None], a*.62+np.array([20, 18, 16.]), a)
    return p.take(arr(a*(.86+.22*cloud(n, n, g, 4)[..., None])))


@picture('ck_mat', 320, 176)
def _(p):
    """Coir, renewed every other year; the joke is as old as the first one."""
    g = np.random.default_rng(29)
    p.take(arr(np.array([126, 92, 56], np.float32)*(.70+.55*g.random((176, 320, 1)))*(.8+.4*cloud(320, 176, g)[..., None])))
    p.d.rectangle([10, 10, 309, 165], outline=(48, 34, 24), width=6)
    p.words('WIPE YOUR FEET', (30, 34, 290, 86), 'gill', (44, 32, 24))
    p.words("the tea's hot", (60, 92, 260, 140), 'gill', (44, 32, 24))
    a = np.asarray(p.im, np.float32)
    return p.take(arr(a*(.80+.36*g.random((176, 320, 1)))))


@picture('ck_regatta', 256, 360)
def _(p):
    """Every August, wind allowing. In 1994 it did not."""
    d, w, h = p.d, 256, 360
    for y in range(h):
        d.line([(0, y), (w, y)], fill=mixc((226, 236, 226), (150, 196, 198), y/200) if y < 200 else mixc((30, 104, 112), (12, 52, 68), (y-200)/160))
    for x, y, s, c in ((168, 196, 1.0, (236, 228, 206)), (84, 214, 1.45, (204, 74, 44)), (208, 224, .7, (232, 180, 84))):
        d.polygon([(x, y-112*s), (x, y-6*s), (x+48*s, y-6*s)], fill=c)
        d.polygon([(x-4*s, y-100*s), (x-4*s, y-6*s), (x-34*s, y-6*s)], fill=mixc(c, (255, 255, 255), .35))
        d.polygon([(x-40*s, y), (x+52*s, y), (x+38*s, y+14*s), (x-28*s, y+14*s)], fill=(28, 34, 40))
        for i in range(4):
            d.line([(x-44*s+i*9, y+(20+i*7)*s), (x+40*s-i*7, y+(20+i*7)*s)], fill=(150, 200, 198), width=2)
    d.rectangle([0, 0, w, 44], fill=(204, 74, 44))
    p.words('KINGSMERE REGATTA', (10, 6, 246, 38), 'gill', (250, 240, 214))
    d.rectangle([0, 312, w, h], fill=(16, 44, 52))
    p.words('AUGUST 23rd 1997', (12, 316, 244, 338), 'gill', (250, 240, 214))
    p.words('teas on the slipway by Hobday', (12, 338, 244, 356), 'italic', (232, 180, 84))
    p.fade(.06, .08, 6)


@picture('ck_tides', 176, 240)
def _(p):
    """High water, for people who came by boat and people who only say so."""
    p.d.rectangle([0, 0, 176, 240], fill=(242, 238, 222))
    p.d.rectangle([0, 0, 176, 30], fill=(24, 62, 84))
    p.words('HIGH WATER  KINGSMERE', (6, 5, 170, 26), 'gill', (242, 238, 222))
    p.words('DECEMBER 1997', (30, 34, 146, 50), 'gill', (24, 62, 84))
    m = 7*60+12
    for i in range(16):
        y = 54+i*11
        a, b = m % 1440, (m+745) % 1440
        a, b = min(a, b), max(a, b)
        p.words(f'{16+i}', (12, y, 34, y+10), 'print', (170, 50, 40) if (16+i) % 7 == 0 else INK)
        p.words(f'{a//60:02d}.{a%60:02d}', (50, y, 96, y+10), 'print', INK)
        p.words(f'{b//60:02d}.{b%60:02d}', (112, y, 158, y+10), 'print', INK)
        m += 50
    p.d.rectangle([0, 0, 175, 239], outline=(24, 62, 84), width=2)


@picture('ck_team', 288, 200)
def _(p):
    """The darts team outside the shop, 1964, with the cup. The cup is the biggest teapot in the photograph."""
    d = p.d
    d.rectangle([0, 0, 288, 200], fill=(196, 188, 170))
    d.rectangle([0, 0, 288, 120], fill=(92, 88, 80))
    for i in range(3):
        d.rectangle([14+i*92, 22, 88+i*92, 104], fill=(150, 146, 134), outline=(56, 52, 48), width=4)
    d.rectangle([0, 0, 288, 24], fill=(58, 54, 50))
    p.words('THE COPPER KETTLE', (70, 9, 218, 23), 'serif', (214, 206, 184))
    r = Random(64)
    for row, n, y in ((0, 6, 66), (1, 5, 96)):
        for i in range(n):
            x = 40+i*42+(20 if row else 0)
            c = r.choice(((52, 48, 44), (74, 70, 64), (38, 36, 34)))
            d.rectangle([x-15, y+22, x+15, y+90], fill=c)
            d.ellipse([x-15, y+12, x+15, y+42], fill=c)
            d.polygon([(x-5, y+17), (x+5, y+17), (x, y+36)], fill=(226, 220, 204))
            d.ellipse([x-8, y-4, x+8, y+17], fill=(206, 194, 172))
            d.pieslice([x-9, y-6, x+9, y+12], 180, 360, fill=r.choice(((44, 40, 38), (110, 102, 90), (70, 62, 54))))
    _kettle(d, 144, 156, 15, (238, 234, 220), 3)
    d.rectangle([0, 172, 288, 200], fill=(224, 216, 196))
    p.words('Kettle v. Rovers, 1964: seven one', (14, 173, 274, 191), 'hand', INK)
    mono(p, 64)


@picture('ck_stain', 256, 256)
def _(p):
    """What comes through a ceiling draws its own map: rings of brown, each a winter."""
    g = np.random.default_rng(19)
    n = 256
    y, x = (np.mgrid[0:n, 0:n]/n-.5)*2
    c = cloud(n, n, g, 3, 5)
    r = np.hypot(x*1.02, y*1.10)+(c-.5)*.62
    a = np.ones((n, n, 3), np.float32)*np.array([226, 214, 186.])
    for q, w, k in ((.74, .020, .50), (.60, .016, .42), (.47, .016, .46), (.30, .03, .3)):
        a *= (1-k*np.exp(-((r-q)/w)**2))[..., None]**np.array([.55, .85, 1.3])
    a *= (1-.24*np.clip((.74-r)*4, 0, 1))[..., None]**np.array([.5, .8, 1.25])
    return p.take(arr(a*(.95+.1*c[..., None])))
