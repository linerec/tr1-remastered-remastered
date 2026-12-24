"""What is printed, painted and woven in the public houses. Tarn & Sons brew for all of them (folk/works.py knows the brewery)."""
import math

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

from room_paint import CREAM, GOLD, arr, cloud, etching, fascia, label, mixc, periodic, picture, tile


@tile('carpet_pub')
def _(n):
    """Red with golden leaves, worn: every pub had one like it."""
    im = Image.new('RGB', (n, n), (78, 16, 18))
    d = ImageDraw.Draw(im)
    q = n//2
    for cx in (0, q, n):
        for cy in (0, q, n):
            for off in (0, 1):
                x, y = cx+off*q/2, cy+off*q/2
                for k in range(8):
                    a = math.tau*k/8+off*.4
                    r, e = q*.23, q*.055
                    px, py = x+r*math.cos(a), y+r*math.sin(a)
                    d.polygon([(x+q*.05*math.cos(a), y+q*.05*math.sin(a)), (px+e*math.cos(a+1.5), py+e*math.sin(a+1.5)), (px+e*1.6*math.cos(a), py+e*1.6*math.sin(a)),
                               (px-e*math.cos(a+1.5), py-e*math.sin(a+1.5))], fill=(168, 120, 44) if k % 2 else (32, 58, 46))
                d.ellipse([x-q*.06, y-q*.06, x+q*.06, y+q*.06], fill=(196, 150, 66), outline=(40, 10, 10))
    g = np.random.default_rng(4)
    a = np.asarray(im, np.float32)*(.78+.44*g.random((n, n, 1)))
    return arr(a*(.8+.4*periodic(n, g)[..., None]))


@tile('paper_flock')
def _(n):
    """Raised red velvet on dull gold."""
    im = Image.new('L', (n, n), 0)
    d = ImageDraw.Draw(im)
    for cx, cy in ((0, 0), (n, 0), (0, n), (n, n), (n/2, n/2)):
        def p(x, y):
            return cx+x*n*.5, cy+y*n*.5
        for s in (-1, 1):
            d.polygon([p(0, -.46), p(s*.10, -.30), p(s*.26, -.24), p(s*.16, -.10), p(s*.34, .02), p(s*.16, .10), p(s*.22, .26), p(s*.08, .30), p(0, .46)], fill=255)
            d.ellipse([*p(s*.30-.05, -.40), *p(s*.30+.05, -.30)], fill=255)
        d.ellipse([*p(-.05, -.12), *p(.05, .02)], fill=0)
        d.polygon([p(0, .06), p(.05, .16), p(0, .26), p(-.05, .16)], fill=0)
    m = np.asarray(im.filter(ImageFilter.GaussianBlur(1.2)), np.float32)[..., None]/255
    g = np.random.default_rng(2)
    a = np.array([128, 92, 50], np.float32)*(1-m)+np.array([92, 20, 22], np.float32)*m
    return arr(a*(.86+.28*periodic(n, g)[..., None]))


# Spirits behind the bar: own houses, own names.
SPIRITS = [('spirit0', (236, 226, 196), (92, 22, 18), 'Glen\nMarrow', 'Highland Malt', 'garamond', None), ('spirit1', (28, 44, 34), (212, 176, 96), 'Old\nLighterman', 'London Dry', 'caps', None),
           ('spirit2', (240, 236, 224), (20, 34, 74), 'KARAMOV', 'Vodka', 'poster', (150, 20, 24)), ('spirit3', (18, 16, 18), (206, 172, 92), 'Captain\nVane', 'Navy Rum', 'slab', None),
           ('spirit4', (226, 200, 142), (66, 28, 16), 'St Aldhelm', 'Fine Brandy', 'old', (112, 34, 22)), ('spirit5', (232, 224, 208), (36, 74, 50), 'Tarn Side', 'Blended Whisky', 'bodoni', None),
           ('spirit6', (118, 20, 26), (238, 222, 186), 'Ruby\nPort', 'Quinta da Serra', 'palace', None), ('spirit7', (214, 222, 214), (30, 60, 40), 'Fennick', 'Dry Vermouth', 'script', (40, 90, 56))]
for _q, _s in enumerate(SPIRITS):
    label(_s[0], 128, 168, _s[1], _s[2], _s[3], _s[4], _s[5], _s[6], _q)


def clip(name, back, ink, top, big, foot):
    """The badge on a hand pump."""
    @picture(name, 176, 224)
    def _(p):
        w, h = p.w, p.h
        p.d.rectangle([0, 0, w, h], fill=back)
        p.border(6, ink, 4, 14)
        p.border(13, mixc(back, ink, .5), 1, 10)
        p.words(top, (22, 18, w-22, 52), 'caps', ink)
        p.words(big, (16, 58, w-16, 150), 'slab', ink, shade=mixc(back, (0, 0, 0), .6))
        p.d.line([(30, 158), (w-30, 158)], fill=ink, width=2)
        p.words(foot, (22, 166, w-22, 204), 'gill', ink)


clip('clip_bitter', (28, 52, 40), (226, 190, 104), "TARN'S", 'LOW\nTIDE', 'BITTER  3.8%')
clip('clip_best', (110, 22, 22), (240, 222, 170), "TARN'S", 'HARBOUR\nBEST', 'BEST BITTER  4.4%')
clip('clip_porter', (26, 20, 20), (210, 164, 80), "TARN'S", 'STOKER', 'PORTER  5.0%')


@picture('fount', 200, 260)
def _(p):
    """A lager fount: lit by a tube from inside."""
    p.d.rectangle([0, 0, 200, 260], fill=(16, 60, 110))
    p.d.polygon([(0, 150), (200, 96), (200, 150), (0, 204)], fill=(230, 232, 236))
    p.words('BRANDER', (14, 24, 186, 84), 'plain', (246, 246, 240))
    p.words('LAGER', (40, 124, 160, 172), 'gill', (16, 60, 110))
    p.words('served cold', (40, 212, 160, 242), 'script', (240, 214, 120))


@picture('mat0', 128, 128)
def _(p):
    p.d.rectangle([0, 0, 128, 128], fill=(226, 212, 176))
    p.d.ellipse([10, 10, 118, 118], outline=(110, 22, 22), width=6)
    p.words("TARN'S\nALES", (26, 36, 102, 92), 'slab', (110, 22, 22))
    p.fade(.2, .3, 5)


@picture('mat1', 128, 128)
def _(p):
    p.d.rectangle([0, 0, 128, 128], fill=(28, 52, 40))
    p.words('LOW TIDE', (14, 30, 114, 66), 'slab', (226, 190, 104))
    p.words('leaves you standing', (14, 72, 114, 96), 'italic', (226, 200, 150))
    p.fade(.16, .3, 6)


@picture('towel', 384, 192)
def _(p):
    p.d.rectangle([0, 0, 384, 192], fill=(118, 24, 26))
    p.d.rectangle([14, 14, 370, 178], outline=(232, 214, 160), width=5)
    p.words("TARN & SONS", (40, 32, 344, 92), 'slab', (236, 218, 170))
    p.words('KINGSMERE  1861', (70, 106, 314, 150), 'caps', (236, 218, 170))
    g = np.random.default_rng(3)
    p.take(arr(np.asarray(p.im, np.float32)*(.72+.5*g.random((192, 384, 1)))))


@picture('mirror', 640, 448)
def _(p):
    """The brewer's mirror: gilding on dark silver."""
    a = np.zeros((448, 640, 3), np.float32)
    y = np.linspace(0, 1, 448)[:, None, None]
    a[:] = np.array([92, 92, 84])*(1.05-.35*y)
    a *= .84+.3*cloud(640, 448, np.random.default_rng(31))[..., None]
    p.take(arr(a))
    p.border(14, GOLD, 7, 40)
    p.border(28, (120, 84, 34), 2, 30)
    p.words('TARN & SONS', (70, 60, 570, 156), 'bodoni', GOLD, shade=(30, 20, 10))
    p.d.line([(150, 176), (490, 176)], fill=GOLD, width=3)
    p.words('FINE ALES', (170, 190, 470, 262), 'caps', (196, 60, 40), shade=(30, 20, 10))
    p.words('BREWED ON THE WHARF SINCE 1861', (90, 372, 550, 406), 'caps', GOLD)
    for s in (-1, 1):
        for k in range(7):
            x, yy = 320+s*(40+k*30), 320-10*math.sin(k)
            p.d.ellipse([x-12, yy-6, x+12, yy+6], outline=GOLD, width=2)
            p.d.line([(x, yy), (x+s*18, yy-14)], fill=GOLD, width=2)


@picture('blackboard', 320, 448)
def _(p):
    p.cloudy((34, 38, 36), .6, 9)
    c, y = (226, 224, 212), (236, 208, 116)
    p.words("Today's Pies", (24, 20, 296, 78), 'print', y)
    rows = [('Steak & Low Tide', '3.95'), ('Fish, the one on Friday', '4.25'), ('Leek & Cheese', '3.50'), ("Ploughman's", '3.20'), ('Soup & a roll', '1.80')]
    for i, (a, b) in enumerate(rows):
        yy = 96+i*44
        p.words(a, (26, yy, 224, yy+34), 'print', c, 24, 'left')
        p.words(b, (236, yy, 296, yy+34), 'print', c, 24, 'right')
    p.words('Quiz Thursday\nmeat raffle Sunday', (30, 324, 290, 390), 'print', (170, 206, 214))
    p.words('NO TABS. NOT EVEN YOURS.', (30, 404, 290, 432), 'print', (222, 150, 130))


@picture('dartboard', 320, 320)
def _(p):
    p.d.rectangle([0, 0, 320, 320], fill=(20, 18, 16))
    for i, v in enumerate([20, 1, 18, 4, 13, 6, 10, 15, 2, 17, 3, 19, 7, 16, 8, 11, 14, 9, 12, 5]):
        a = i*18-99
        for r, c in ((118, ((30, 100, 58), (158, 34, 30))), (111, ((214, 200, 162), (24, 22, 20))), (76, ((30, 100, 58), (158, 34, 30))), (69, ((214, 200, 162), (24, 22, 20)))):
            p.d.pieslice([160-r, 160-r, 160+r, 160+r], a, a+18, fill=c[1 if i % 2 == 0 else 0], outline=(120, 120, 116))
        t = math.radians(a+9)
        x, y = 160+136*math.cos(t), 160+136*math.sin(t)
        p.words(str(v), (x-14, y-11, x+14, y+11), 'gill', (220, 220, 214), 22)
    p.d.ellipse([149, 149, 171, 171], fill=(30, 100, 58), outline=(120, 120, 116))
    p.d.ellipse([155, 155, 165, 165], fill=(158, 34, 30), outline=(120, 120, 116))


def _etching(i, kind, seed):
    @picture(f'etching{i}', 320, 240)
    def _(p):
        p.take(etching(320, 240, seed, kind)).fade(.18, .25, seed)


for _i, (_k, _s) in enumerate((('ship', 3), ('town', 8), ('ship', 14), ('town', 21), ('ship', 33))):
    _etching(_i, _k, _s)


@picture('regulars', 288, 224)
def _(p):
    """A photograph of the darts team of 1974: coats and a cup, too faded for faces."""
    p.d.rectangle([0, 0, 288, 224], fill=(150, 122, 88))
    r = p.r
    for y, n in ((104, 7), (140, 6)):
        for i in range(n):
            x = 30+(228/(n-1))*i+r.uniform(-4, 4)
            p.d.ellipse([x-22, y, x+22, y+110], fill=r.choice([(66, 50, 38), (92, 74, 54), (48, 40, 34), (120, 96, 66)]))
            p.d.ellipse([x-11, y-24, x+11, y+4], fill=(196, 160, 122))
            p.d.pieslice([x-13, y-28, x+13, y+2], 180, 360, fill=r.choice([(40, 30, 24), (80, 58, 36), (120, 110, 100)]))
    p.take(p.im.filter(ImageFilter.GaussianBlur(1.6)))
    p.d.rectangle([128, 160, 160, 206], fill=(206, 190, 150))
    p.words('THE OLD DOCK  DARTS  1974', (20, 206, 268, 222), 'gill', (240, 226, 196))
    p.fade(.2, .3, 4)


@picture('hours', 256, 320)
def _(p):
    p.d.rectangle([0, 0, 256, 320], fill=(22, 34, 28))
    p.border(8, GOLD, 3)
    p.words('OPENING HOURS', (28, 22, 228, 56), 'caps', GOLD)
    for i, (a, b) in enumerate((('MON - THU', '11 - 3   5.30 - 11'), ('FRI & SAT', '11 - 11'), ('SUNDAY', '12 - 10.30'))):
        p.words(a, (28, 78+i*62, 228, 100+i*62), 'gill', CREAM)
        p.words(b, (28, 104+i*62, 228, 130+i*62), 'gillr', GOLD)
    p.words('The licensee sells\nintoxicating liquor', (28, 268, 228, 304), 'italic', CREAM)


@picture('hanging_dock', 384, 512)
def _(p):
    """The board over the street: a lantern on an empty quay."""
    w, h = p.w, p.h
    a = np.zeros((h, w, 3), np.float32)
    t = np.linspace(0, 1, h)[:, None]
    a[:] = (np.array([18, 34, 58])*(1-t)+np.array([188, 116, 62])*t)[:, None, :]
    a *= .86+.3*cloud(w, h, np.random.default_rng(41))[..., None]
    p.take(arr(a))
    d = p.d
    d.rectangle([0, 318, w, h], fill=(26, 40, 52))
    for i in range(26):
        y, x = 326+i*7, 192+p.r.uniform(-30, 30)
        d.line([(x-30-i, y), (x+30+i, y)], fill=(206, 150, 84) if i % 2 else (120, 92, 70), width=2)
    d.polygon([(0, 300), (128, 306), (150, 330), (150, h), (0, h)], fill=(52, 44, 40))
    for i in range(6):
        d.line([(0, 330+i*32), (150, 334+i*32)], fill=(32, 28, 26), width=3)
    for x in (40, 104):
        d.rectangle([x-9, 262, x+9, 306], fill=(28, 24, 22))
        d.ellipse([x-13, 252, x+13, 270], fill=(40, 34, 30))
    d.rectangle([128, 120, 136, 306], fill=(20, 18, 18))
    d.line([(132, 126), (172, 126)], fill=(20, 18, 18), width=6)
    glow = Image.new('RGB', (w, h))
    ImageDraw.Draw(glow).ellipse([112, 90, 232, 230], fill=(190, 132, 50))
    p.take(ImageChops.screen(p.im, glow.filter(ImageFilter.GaussianBlur(34))))
    d = p.d
    d.polygon([(158, 132), (186, 132), (194, 176), (150, 176)], fill=(255, 226, 150), outline=(20, 18, 18))
    d.polygon([(152, 132), (192, 132), (172, 116)], fill=(24, 20, 20))
    d.rectangle([0, 0, w, 74], fill=(20, 40, 32))
    d.rectangle([0, h-72, w, h], fill=(20, 40, 32))
    p.words('THE OLD DOCK', (20, 12, w-20, 62), 'bodoni', GOLD)
    p.words("TARN'S ALES", (70, h-58, w-70, h-16), 'caps', GOLD)
    p.border(4, GOLD, 5)


fascia('fascia_dock', 'THE OLD DOCK', (22, 42, 34), (222, 178, 88), extra="TARN'S ALES", w=1000, h=84)


@picture('courier', 512, 704)
def _(p):
    """The town's own paper, as it lies about."""
    p.d.rectangle([0, 0, 512, 704], fill=(214, 206, 186))
    p.words('The Kingsmere Courier', (18, 14, 494, 70), 'old', (26, 24, 22))
    p.d.line([(18, 80), (494, 80)], fill=(40, 36, 32), width=2)
    p.words('ESTABLISHED 1836                    28p', (24, 84, 488, 100), 'roman', (60, 54, 48))
    p.words("YARD'S ORDER BOOK\nEMPTY AFTER MAY", (20, 112, 492, 214), 'roman', (24, 22, 20))
    p.im.paste(etching(280, 194, 77, 'ship', (40, 38, 36), (176, 170, 154)), (20, 226))
    p.lines((312, 230, 490, 420), 19, (92, 86, 78), 2)
    for i in range(3):
        p.lines((20+i*160, 440, 166+i*160, 684), 24, (92, 86, 78), 2)
    p.fade(.1, .14, 2)


@picture('nuts', 256, 320)
def _(p):
    """A card of nuts: every bag sold shows more of the card."""
    p.d.rectangle([0, 0, 256, 320], fill=(196, 150, 40))
    p.words('BIG DEEP\nSALTED NUTS', (20, 10, 236, 70), 'fat', (110, 20, 18))
    for i in range(4):
        for j in range(5):
            if (i, j) in ((1, 4), (2, 4), (3, 3)):
                continue
            x, y = 16+i*58, 80+j*47
            p.d.rounded_rectangle([x, y, x+52, y+42], 5, fill=(158, 30, 26), outline=(90, 14, 12))
            p.words('NUTS', (x+6, y+8, x+46, y+26), 'fat', (244, 222, 150))


@picture('fruit_face', 384, 512)
def _(p):
    """The fruit machine: Lucky Tide. The reels turn behind its three windows."""
    w, h = p.w, p.h
    y, x = np.mgrid[0:h, 0:w]
    ray = (np.floor((np.arctan2(y-h*.62, x-w/2)+math.pi)/math.tau*36) % 2)[..., None]
    p.take(arr(np.array([20, 40, 120])+ray*np.array([40, 60, 110])))
    d = p.d
    p.words('LUCKY TIDE', (16, 10, w-16, 86), 'fat', (255, 222, 60), shade=(150, 20, 20))
    for i in range(9):
        yy = 98+i*21
        d.rounded_rectangle([24, yy, 118, yy+17], 5, fill=[(230, 60, 40), (240, 170, 30), (60, 170, 80)][i % 3], outline=(250, 240, 200))
        p.words(('JACKPOT', '8.00', '6.00', '4.00', '3.00', '2.00', '1.20', '60p', '40p')[i], (28, yy+1, 114, yy+16), 'gill', (255, 250, 230))
        d.rounded_rectangle([w-118, yy, w-24, yy+17], 5, fill=[(60, 120, 220), (200, 60, 150), (240, 170, 30)][i % 3], outline=(250, 240, 200))
        p.words(('TIDE TURNS', 'HOLD', 'NUDGE 4', 'NUDGE 3', 'NUDGE 2', 'NUDGE 1', 'SHUFFLE', 'LOW', 'HIGH')[i], (w-115, yy+1, w-27, yy+16), 'gill', (255, 250, 230))
    d.rounded_rectangle([126, 104, w-126, 284], 12, fill=(250, 220, 90))
    p.words('20p PLAY\n10.00\nJACKPOT\nALL CASH', (134, 116, w-134, 272), 'fat', (170, 20, 24))
    d.rounded_rectangle([20, 304, w-20, 424], 14, fill=(252, 226, 120), outline=(150, 20, 20), width=6)
    for i in range(3):
        d.rectangle([38+i*106, 318, 134+i*106, 410], fill=(240, 236, 226), outline=(40, 30, 30), width=3)
    p.words('YOU MUST BE 18', (100, 440, w-100, 462), 'gill', (250, 240, 200))
    p.words('This machine pays out 74p of every pound', (30, 474, w-30, 496), 'gill', (250, 240, 200))


@picture('reel', 96, 768)
def _(p):
    """One reel: eight signs of the sea."""
    d = p.d
    d.rectangle([0, 0, 96, 768], fill=(242, 238, 228))
    for k in range(8):
        y = k*96+48
        if k == 0:
            d.ellipse([22, y-26, 74, y+26], fill=(214, 40, 34))
            d.line([(48, y-24), (60, y-40)], fill=(40, 100, 40), width=4)
        elif k == 1:
            d.polygon([(48, y-32), (56, y-10), (80, y-10), (60, y+6), (68, y+30), (48, y+16), (28, y+30), (36, y+6), (16, y-10), (40, y-10)], fill=(240, 180, 30))
        elif k == 2:
            d.ellipse([16, y-16, 66, y+16], fill=(40, 110, 170))
            d.polygon([(62, y), (84, y-18), (84, y+18)], fill=(40, 110, 170))
            d.ellipse([26, y-8, 32, y-2], fill=(250, 250, 250))
        elif k == 3:
            p.words('BAR', (12, y-20, 84, y+20), 'poster', (24, 24, 28))
        elif k == 4:
            for a, b in (((48, y-30), (48, y+26)), ((32, y-16), (64, y-16))):
                d.line([a, b], fill=(60, 64, 74), width=8)
            d.arc([20, y-12, 76, y+32], 10, 170, fill=(60, 64, 74), width=8)
        elif k == 5:
            d.polygon([(48, y-30), (74, y+4), (48, y+30), (22, y+4)], fill=(150, 90, 190))
        elif k == 6:
            d.pieslice([18, y-30, 78, y+30], 180, 360, fill=(230, 150, 40))
            d.rectangle([18, y, 78, y+10], fill=(230, 150, 40))
            d.ellipse([42, y+10, 54, y+22], fill=(120, 60, 20))
        else:
            p.words('7', (26, y-34, 70, y+34), 'fat', (190, 20, 24))
        d.line([(0, k*96), (96, k*96)], fill=(214, 208, 196), width=1)


@picture('till', 256, 160)
def _(p):
    p.d.rectangle([0, 0, 256, 160], fill=(66, 62, 58))
    for i in range(10):
        for j in range(5):
            c = [(214, 208, 190), (180, 60, 50), (70, 120, 160), (200, 170, 70)][(i//3+j//4) % 4] if i > 3 else (222, 218, 206)
            p.d.rounded_rectangle([10+i*24, 12+j*28, 30+i*24, 34+j*28], 3, fill=c, outline=(40, 36, 34))


@picture('till_sum', 192, 64)
def _(p):
    p.d.rectangle([0, 0, 192, 64], fill=(6, 18, 14))
    p.words('0.00', (60, 8, 182, 56), 'type', (90, 250, 190))


@picture('eighteen', 192, 128)
def _(p):
    p.d.rectangle([0, 0, 192, 128], fill=(226, 220, 204))
    p.border(5, (150, 20, 20), 3)
    p.words('18 or over?\nThen prove it.\nWe know your mother.', (16, 12, 176, 116), 'gill', (30, 26, 24))


@picture('crisps', 192, 160)
def _(p):
    p.d.rectangle([0, 0, 192, 160], fill=(196, 40, 36))
    p.d.polygon([(0, 96), (192, 60), (192, 118), (0, 150)], fill=(244, 206, 60))
    p.words('GRAPPLES', (10, 10, 182, 56), 'fat', (250, 240, 214), shade=(90, 10, 10))
    p.words('READY SALTED  48 x 25g', (12, 128, 180, 152), 'gill', (250, 240, 214))


@picture('cigarettes', 320, 208)
def _(p):
    """The gantry: packets of houses that never were, prices of March 1997."""
    p.d.rectangle([0, 0, 320, 208], fill=(40, 34, 30))
    kinds = [((190, 30, 34), (244, 240, 230), 'OXLEY'), ((236, 232, 222), (150, 120, 50), 'Regatta'), ((24, 60, 120), (240, 240, 240), 'PORT ROYAL'), ((206, 170, 70), (60, 20, 20), 'Bosun'),
             ((30, 90, 70), (236, 226, 190), 'MENTHA'), ((238, 236, 230), (30, 60, 140), 'Halyard')]
    for r in range(3):
        for c in range(8):
            back, ink, word = kinds[(c+r*2)//2 % 6]
            x, y = 6+c*39, 6+r*66
            p.d.rectangle([x, y, x+35, y+50], fill=back, outline=(20, 18, 18))
            p.d.rectangle([x, y+36, x+35, y+50], fill=(240, 240, 236))
            p.words(word, (x+2, y+10, x+33, y+30), 'gill', ink)
            p.lines((x+3, y+39, x+32, y+48), 2, (60, 60, 60), 1)
        p.words('20  3.08', (8, 58+r*66, 60, 70+r*66), 'gill', (250, 230, 120))
        p.words('SMOKING CAUSES HEART DISEASE', (90, 58+r*66, 312, 70+r*66), 'gill', (220, 216, 206))


@picture('postcards', 320, 136)
def _(p):
    """From people who went away."""
    p.d.rectangle([0, 0, 320, 136], fill=(70, 50, 38))
    r = p.r
    for i in range(11):
        x, y = 4+(i % 6)*52+r.uniform(-3, 3), 6+(i//6)*64+r.uniform(-4, 4)
        im = Image.new('RGB', (48, 34), r.choice([(90, 160, 210), (70, 140, 200), (230, 170, 90), (120, 180, 220)]))
        d = ImageDraw.Draw(im)
        c = r.choice([(214, 190, 120), (60, 120, 70), (190, 180, 170)])
        d.rectangle([0, 20, 48, 34], fill=c)
        k = r.randrange(3)
        if k == 0:
            d.polygon([(10, 20), (22, 6), (34, 20)], fill=(150, 150, 160))
        elif k == 1:
            d.ellipse([30, 4, 40, 14], fill=(250, 220, 100))
            d.line([(12, 24), (14, 8)], fill=(90, 60, 30), width=2)
            d.ellipse([6, 3, 22, 11], fill=(50, 120, 50))
        else:
            for q in range(5):
                d.rectangle([4+q*9, 10+q % 2*3, 11+q*9, 22], fill=(230, 224, 214))
        q = Image.new('RGB', (52, 38), (240, 236, 224))
        q.paste(im, (2, 2))
        q = q.rotate(r.uniform(-7, 7), expand=True, fillcolor=(70, 50, 38))
        p.im.paste(q, (int(x), int(y)))
    p.take(p.im)
