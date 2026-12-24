"""What is printed, painted and scratched in the police station and in casualty (places_care.py). Own inventions, all of it: no
force, no hospital, no maker, no face. See room_paint.py."""
import json
import math
from pathlib import Path
from random import Random

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from paint_a import mono
from room_paint import arr, cloud, flags, mixc, periodic, picture, relief, tile

INK, CARD, POLICE, HEALTH = (28, 28, 30), (240, 236, 222), (26, 44, 92), (24, 84, 140)
RED, GREEN, YELLOW = (178, 34, 34), (44, 104, 76), (240, 204, 64)


def sheet_(p, colour=CARD, much=.07, seed=3):
    p.cloudy(colour, much, seed)


def g(v):
    return (int(v),)*3


def typed(p, box, text, size=22, ink=INK, face='type', align='left'):
    """A typewriter that has been dropped once: every line sits where it likes."""
    rows = text.split('\n')
    x0, y0, x1, y1 = box
    h = (y1-y0)/len(rows)
    size = min([size]+[fits(p, r, x1-x0, h, face, size) for r in rows if r])
    for i, r in enumerate(rows):
        if r:
            p.words(r, (x0, y0+i*h+p.r.uniform(-.6, .6), x1, y0+(i+1)*h), face, ink, size, align)


def fits(p, text, w, h, face, size):
    from room_paint import font
    while size > 6:
        b = p.d.textbbox((0, 0), text, font=font(face, size))
        if b[2]-b[0] <= w and b[3]-b[1] <= h*.98:
            return size
        size -= 1
    return size


# ==================================================================================================== the station: walls and floors
@tile('pd_tile')
def _(n):
    """Pale green glaze of 1936, six by three inches, a chipped one here and there."""
    r = np.random.default_rng(36)
    a = np.zeros((n, n, 3), np.float32)
    cw, ch = n//4, n//8
    for j in range(8):
        for i in range(-1, 4):
            x = i*cw+(cw//2 if j % 2 else 0)
            c = np.array((186, 206, 184), np.float32)*r.uniform(.94, 1.05)+r.uniform(-3, 3, 3)
            y, xx = np.mgrid[0:ch, 0:cw]
            e = np.minimum(np.minimum(xx, cw-1-xx), np.minimum(y, ch-1-y))
            t = c*(1+.09*np.exp(-((y-ch*.25)/(ch*.22))**2))[..., None]*(1-.30*np.exp(-e/2.2))[..., None]
            t = np.where((e < 2)[..., None], np.array((126, 132, 120), np.float32), t)
            if r.random() < .10:
                q = (xx-r.integers(0, cw))**2+(y-(0 if r.random() < .5 else ch))**2 < r.integers(16, 60)
                t = np.where(q[..., None], np.array((196, 176, 146), np.float32), t)
            for k in range(cw):
                a[j*ch:(j+1)*ch, (x+k) % n] = t[:, k]
    return arr(a*(.95+.10*periodic(n, r, 3)[..., None]))


@tile('pd_cell')
def _(n):
    """White glazed brick, washed every morning since the Coronation; the one before last."""
    r = np.random.default_rng(37)
    a = np.zeros((n, n, 3), np.float32)
    cw, ch = n//4, n//12
    for j in range(12):
        for i in range(-1, 4):
            x = i*cw+(cw//2 if j % 2 else 0)
            c = np.array((222, 220, 204), np.float32)*r.uniform(.93, 1.04)
            y, xx = np.mgrid[0:ch if j < 11 else n-11*ch, 0:cw]
            h = y.shape[0]
            e = np.minimum(np.minimum(xx, cw-1-xx), np.minimum(y, h-1-y))
            t = c*(1-.26*np.exp(-e/2.))[..., None]
            t = np.where((e < 1.6)[..., None], np.array((138, 134, 122), np.float32), t)
            for k in range(cw):
                a[j*ch:j*ch+h, (x+k) % n] = t[:, k]
    return arr(a*(.90+.16*periodic(n, r, 3)[..., None]))


@tile('pd_terrazzo')
def _(n):
    """Terrazzo: chips of three quarries in grey cement, brass between the fields."""
    r = np.random.default_rng(38)
    a = np.asarray(Image.new('RGB', (n, n), (150, 146, 136)), np.float32)*(.92+.14*periodic(n, r, 5)[..., None])
    im = arr(a)
    d = ImageDraw.Draw(im)
    for i in range(3300):
        x, y, s = r.uniform(0, n), r.uniform(0, n), r.uniform(1.2, 5.2)
        c = [(178, 172, 158), (130, 124, 114), (164, 142, 124), (112, 114, 110), (188, 183, 171)][int(r.integers(0, 5))]
        q = [(x+s*r.uniform(.6, 1.2)*math.cos(t), y+s*r.uniform(.6, 1.2)*math.sin(t)) for t in np.linspace(0, math.tau, 6)[:-1]]
        for ox in (-n, 0, n) if x < 8 or x > n-8 else (0,):
            for oy in (-n, 0, n) if y < 8 or y > n-8 else (0,):
                d.polygon([(u+ox, v+oy) for u, v in q], fill=c)
    for k in (0, n//2):
        d.rectangle([k, 0, k+2, n], fill=(176, 140, 76))
        d.rectangle([0, k, n, k+2], fill=(176, 140, 76))
    return im


@tile('pd_lino')
def _(n):
    """Brown linoleum with a path worn to the kettle."""
    r = np.random.default_rng(39)
    a = np.array((108, 78, 58), np.float32)*(.93+.12*periodic(n, r, 6)[..., None])
    v = periodic(n, r, 24, 4)
    a += (14*(v-.5))[..., None]
    return arr(a+r.normal(0, 2.4, a.shape))


@tile('pd_paint')
def _(n):
    """Cream distemper, brushed on by whoever was up on a charge."""
    r = np.random.default_rng(40)
    s = relief(periodic(n, r, 7, 6), .5)
    return arr(np.array((232, 224, 200), np.float32)*(1+s[..., None])*(.90+.16*periodic(n, r, 3)[..., None]))


# ==================================================================================================== the station: signs
@picture('pd_lamp', 128, 224)
def _(p):
    p.cloudy((18, 62, 178), .16, 6)
    p.d.rectangle([0, 0, 127, 223], outline=(12, 26, 80), width=3)
    p.words('POLICE', (12, 84, 116, 140), 'gill', (244, 248, 255))


@picture('pd_enq', 512, 72)
def _(p):
    p.cloudy((20, 28, 46), .12, 4)
    p.words('ENQUIRIES', (30, 8, 482, 64), 'gill', (232, 224, 196))


@picture('pd_lostsign', 420, 60)
def _(p):
    p.cloudy((20, 28, 46), .12, 5)
    p.words('LOST  PROPERTY', (18, 8, 402, 52), 'gill', (232, 224, 196))


@picture('pd_custody', 256, 60)
def _(p):
    p.cloudy((20, 28, 46), .12, 6)
    p.words('CELLS  1 TO 3', (14, 8, 242, 52), 'gill', (232, 224, 196))


for _i, _t in enumerate(('DETECTIVE\nCONSTABLES', 'CANTEEN', 'STORE')):
    @picture(f'pd_door{_i}', 200, 72)
    def _(p, t=_t):
        p.cloudy((236, 230, 208), .08, 7)
        p.d.rectangle([3, 3, 196, 68], outline=INK, width=2)
        p.words(t, (12, 8, 188, 64), 'gill', INK, 30)


@picture('pd_ring', 180, 90)
def _(p):
    p.cloudy((240, 236, 220), .06, 8)
    p.border(4, POLICE, 2)
    p.words('PLEASE RING ONCE', (12, 8, 168, 34), 'gill', POLICE)
    p.words('the sergeant is deaf in neither ear', (12, 38, 168, 58), 'garamond', INK, 14)
    p.words('(he is stood behind it)', (20, 62, 160, 82), 'hand', (120, 40, 34), 15)


TAGS = (1102, 1147, 1129, 871, 604, 990, 1066, 1014, 733, 1138)      # of the ten things on the good shelf; whatever comes today is 1148
for _i, _t in enumerate((1148,)+TAGS):
    @picture('pd_tag' if _i == 0 else f'pd_tag{_i-1}', 104, 128)
    def _(p, t=_t, i=_i):
        p.cloudy((216, 192, 142), .12, 9+i)
        p.d.ellipse([44, 6, 60, 22], fill=(150, 50, 40))
        p.d.ellipse([48, 10, 56, 18], fill=(60, 40, 30))
        p.words(f'No. {t}', (10, 28, 94, 48), 'type', INK, 17)
        p.lines((12, 56, 92, 112), 5, (60, 50, 90), 1+i)


@picture('pd_pike', 256, 52)
def _(p):
    p.cloudy((206, 170, 92), .16, 10)
    p.words('PIKE, 22 lb. 6 oz.', (8, 4, 248, 28), 'roman', INK, 22)
    p.words('Mere Lock, 3 October 1934. He nearly had me.', (8, 28, 248, 48), 'italic', INK, 13)


@picture('pd_libbook', 132, 192)
def _(p):
    p.cloudy((44, 74, 60), .2, 11)
    p.words('KNOTS\nand how to\nundo them', (14, 26, 118, 104), 'garamond', (226, 200, 130))
    p.d.rectangle([28, 128, 104, 172], fill=(238, 230, 206))
    p.words('CITY\nLIBRARY', (32, 132, 100, 168), 'gill', (120, 30, 30), 15)


# ---- the wanted board: six sheets, for the game to look at one by one
def poster(name, head, text, foot, draw=None, colour=(236, 228, 202), ink=INK, seed=1, w=248, h=344):
    @picture(name, w, h)
    def _(p):
        p.cloudy(colour, .10, seed)
        p.d.rectangle([6, 6, w-7, h-7], outline=ink, width=2)
        p.words(head, (14, 12, w-14, 60), 'slab', ink)
        p.d.line([(16, 64), (w-16, 64)], fill=ink, width=2)
        if draw:
            draw(p, (22, 72, w-22, 206))
        p.words(text, (16, 212 if draw else 74, w-16, h-58), 'garamond', ink, 21)
        p.words(foot, (16, h-54, w-16, h-14), 'gill', ink, 17)
        p.fade(.10, .12, seed)


def _clock(p, b):
    d, (x0, y0, x1, y1) = p.d, b
    d.rectangle(b, fill=(206, 198, 176))
    c, s = (x0+x1)/2, 48
    y = (y0+y1)/2
    d.ellipse([c-s, y-s, c+s, y+s], fill=(244, 240, 228), outline=INK, width=4)
    for i in range(12):
        a = i*math.tau/12
        d.line([(c+40*math.sin(a), y-40*math.cos(a)), (c+45*math.sin(a), y-45*math.cos(a))], fill=INK, width=2)
    d.line([(c, y), (c+20, y-14)], fill=INK, width=4)
    d.line([(c, y), (c-10, y-36)], fill=INK, width=3)
    p.words('RIGHT AGAIN', (x0+4, y1-20, x0+80, y1-4), 'type', RED, 13)


def _swan(p, b):
    d, (x0, y0, x1, y1) = p.d, b
    d.rectangle(b, fill=(178, 190, 192))
    for i in range(6):
        d.line([(x0, y1-10-i*9), (x1, y1-14-i*9)], fill=(150, 166, 172), width=2)
    cx, y = (x0+x1)/2-6, y1-52
    d.ellipse([cx-52, y-24, cx+52, y+24], fill=(246, 246, 240))
    d.polygon([(cx-46, y-4), (cx-72, y-26), (cx-26, y-18)], fill=(246, 246, 240))
    for i in range(14):
        t = i/13
        x, yy, r = cx+40+22*math.sin(t*3.0), y-10-72*t, 11-4*t
        d.ellipse([x-r, yy-r, x+r, yy+r], fill=(246, 246, 240))
    d.polygon([(cx+42, y-86), (cx+70, y-76), (cx+44, y-74)], fill=(216, 110, 40))
    d.rectangle([cx+36, y-86, cx+46, y-82], fill=INK)
    d.line([(cx+34, y-92), (cx+48, y-85)], fill=INK, width=3)


def _box(p, b):
    d, (x0, y0, x1, y1) = p.d, b
    d.rectangle(b, fill=(196, 202, 196))
    d.rectangle([x0, y1-26, x1, y1], fill=(140, 140, 136))
    c = (x0+x1)/2-34
    d.rectangle([c-24, y0+18, c+24, y1-14], fill=(176, 36, 32), outline=(100, 16, 16), width=2)
    for i in range(3):
        for j in range(5):
            d.rectangle([c-17+i*12, y0+34+j*14, c-8+i*12, y0+44+j*14], fill=(214, 226, 226))
    q = c+74
    d.rectangle([q-24, y0+18, q+24, y1-14], outline=(120, 120, 116), width=2)
    p.words('Tuesday', (c-26, y0+2, c+26, y0+16), 'type', INK, 11)
    p.words('Wednesday', (q-34, y0+2, q+34, y0+16), 'type', INK, 11)


def _plait(p, b):
    """What a witness remembers."""
    d, (x0, y0, x1, y1) = p.d, b
    d.rectangle(b, fill=(214, 206, 184))
    c = (x0+x1)/2
    ink = (52, 46, 42)
    d.pieslice([c-52, y1-52, c+52, y1+60], 180, 360, fill=(96, 118, 108), outline=ink, width=2)
    d.rectangle([c-11, y1-70, c+11, y1-44], fill=(222, 196, 168), outline=ink)
    d.ellipse([c-27, y0+14, c+27, y0+80], fill=(228, 204, 176), outline=ink, width=2)
    d.pieslice([c-32, y0+6, c+32, y0+72], 180, 360, fill=(84, 52, 34))
    for i in range(7):
        d.ellipse([c+24-(i % 2)*4, y0+44+i*11, c+38-(i % 2)*4, y0+58+i*11], fill=(84, 52, 34), outline=ink)
    for s in (-1, 1):
        d.ellipse([c+s*12-9, y0+40, c+s*12+9, y0+58], fill=(70, 44, 30), outline=ink, width=2)
    d.line([(c-4, y0+48), (c+4, y0+48)], fill=ink, width=2)
    d.arc([c-9, y0+58, c+9, y0+72], 20, 160, fill=ink, width=2)
    p.words('artist: Const. Pask', (x0+4, y1-16, x0+92, y1-3), 'hand', ink, 12)


def _cat(p, b):
    d, (x0, y0, x1, y1) = p.d, b
    d.rectangle(b, fill=(190, 182, 160))
    c = (x0+x1)/2
    d.pieslice([c-44, y0+52, c+44, y1+76], 180, 360, fill=(60, 58, 60))
    d.ellipse([c-28, y0+16, c+28, y0+66], fill=(60, 58, 60))
    for s in (-1, 1):
        d.polygon([(c+s*26, y0+36), (c+s*24, y0+4), (c+s*6, y0+20)], fill=(60, 58, 60))
        d.ellipse([c+s*12-6, y0+34, c+s*12+6, y0+46], fill=(210, 190, 70))
        d.ellipse([c+s*12-2, y0+34, c+s*12+2, y0+46], fill=INK)
        for j in range(3):
            d.line([(c+s*8, y0+52+j*2), (c+s*38, y0+46+j*6)], fill=(220, 216, 206))
    d.polygon([(c-4, y0+48), (c+4, y0+48), (c, y0+53)], fill=(206, 130, 130))


poster('pd_want0', 'WANTED', 'for entering eleven houses on\nBelvedere Road by night and\nMENDING CLOCKS.\nNothing taken. Householders\nare very upset.', 'DO NOT THANK HIM.\nRING 20222', _clock, seed=2)
poster('pd_want1', 'ASSAULT', 'on a rowing eight, two anglers\nand the Lord Mayor. White, long\nin the neck, answers to nothing.\nHas a wife and seven children.', 'DO NOT APPROACH.\nHE WILL.', _swan, colour=(226, 230, 222), seed=3)
poster('pd_want2', 'STOLEN', 'one telephone box, red, from\nthe corner of Weir Lane, between\nTuesday and Wednesday. There\nwas nobody in it, we think.', 'IF IT RINGS, ANSWER.\nTHEN RING US.', _box, seed=4)
poster('pd_want3', 'A WORD WITH', 'a lady with a plait, two holsters\nand no umbrella. She is not in\nany trouble. The museum would\nlike to know how she got out.', 'SHE IS ASKED TO USE\nTHE DOOR.', _plait, colour=(238, 230, 206), seed=5)
poster('pd_want4', 'MISSING', '"Admiral", nine, black, one\near shorter. Last seen on the\nSjømannskirke wall, first on\nour stove. We are not worried.\nHe is a policeman\'s cat.', 'REWARD: A HERRING,\nTO BE SHARED', _cat, colour=(230, 226, 212), seed=6)
poster('pd_want5', 'FOUND', 'in High Street, on a Sunday:\nONE LEFT-HAND GLOVE.\n\nThe finder has now lost\nthe right-hand one\nlooking for us.', 'ENQUIRE AT THE HATCH,\nBRING A HAND', None, colour=(240, 222, 150), seed=7)


@picture('pd_wanthead', 512, 56)
def _(p):
    p.cloudy((26, 40, 80), .12, 8)
    p.words('CAN YOU HELP THE POLICE?', (18, 8, 494, 48), 'gill', (244, 240, 224))


# ---- the board of ordinary life
@picture('pd_notice0', 200, 280)
def _(p):
    p.cloudy((244, 210, 70), .08, 2)
    p.words('SOMEBODY\nIS LOOKING', (14, 14, 186, 92), 'gill', INK)
    for x in (62, 138):
        p.d.ellipse([x-28, 106, x+28, 154], fill=(250, 250, 244), outline=INK, width=4)
        p.d.ellipse([x-12, 118, x+12, 142], fill=(60, 110, 150), outline=INK, width=3)
        p.d.ellipse([x-4, 126, x+4, 134], fill=INK)
    p.words('NEIGHBOURHOOD\nWATCH', (14, 166, 186, 212), 'gill', INK)
    p.words('In Tern Street it is\nusually Mrs Clegg.', (16, 222, 184, 266), 'garamond', INK)


@picture('pd_notice1', 200, 280)
def _(p):
    sheet_(p, (236, 238, 240), seed=4)
    p.d.rectangle([0, 0, 200, 60], fill=POLICE)
    p.words('LOCK IT', (14, 8, 186, 52), 'gill', (246, 246, 240))
    for x in (56, 144):
        p.d.ellipse([x-32, 104, x+32, 168], outline=INK, width=5)
    p.d.line([(56, 136), (92, 100), (134, 100), (144, 136)], fill=INK, width=4)
    p.d.line([(92, 100), (100, 136), (56, 136)], fill=INK, width=4)
    p.words('or lose it, or lend it\nin writing.', (14, 178, 186, 220), 'garamond', INK)
    p.words('Bicycles stamped free, Saturdays.\nBring the bicycle.', (12, 230, 188, 268), 'gillr', INK, 14)


@picture('pd_notice2', 200, 280)
def _(p):
    sheet_(p, (228, 236, 226), seed=5)
    p.border(6, GREEN, 3)
    p.words('ANNUAL MATCH', (16, 16, 184, 46), 'gill', GREEN)
    p.words('POLICE\nv.\nFIRE BRIGADE', (16, 54, 184, 146), 'slab', INK)
    p.words('Sunday 14 September, 2.30\nRovers ground', (16, 154, 184, 196), 'garamond', INK)
    p.words('Last year: abandoned.\nThere was a fire.', (16, 206, 184, 260), 'garamond', (120, 40, 34))


@picture('pd_notice3', 200, 280)
def _(p):
    sheet_(p, (240, 238, 228), seed=6)
    p.words('KNIVES, GUNS,\nAND SO ON', (12, 14, 188, 66), 'slab', RED)
    p.d.rectangle([34, 80, 166, 160], fill=(60, 66, 72))
    p.d.rectangle([68, 92, 132, 102], fill=(20, 20, 22))
    p.words('IN HERE', (44, 110, 156, 146), 'gill', (240, 220, 90))
    p.words('No names, no questions.', (12, 170, 188, 194), 'garamond', INK)
    p.words('All right: one question.\nWhere did you get\na harpoon?', (12, 200, 188, 266), 'garamond', INK)


@picture('pd_notice4', 200, 140)
def _(p):
    sheet_(p, (246, 246, 240), seed=7)
    p.words('ENGLISH, TUESDAYS AT 7', (10, 10, 190, 34), 'gill', POLICE)
    p.words('upstairs. The class is taught\nby a gentleman we once arrested.\nEverybody passes.', (10, 40, 190, 104), 'garamond', INK)
    p.words('bring a pencil', (40, 108, 160, 130), 'hand', RED, 18)


@picture('pd_notice5', 200, 140)
def _(p):
    sheet_(p, (236, 224, 196), seed=8)
    p.words('FOR SALE', (10, 8, 190, 36), 'slab', INK)
    p.words('police boots, size 12, one owner,\n40,000 miles, mostly round the\nMarket. £4 or a marrow.', (10, 42, 190, 104), 'garamond', INK)
    p.words('ask for D. Fallow, retired', (10, 108, 190, 130), 'hand', (30, 50, 110), 17)


@picture('pd_recruit', 256, 400)
def _(p):
    """The glass case by the door."""
    h = 400
    for y in range(h):
        p.d.line([(0, y), (256, y)], fill=mixc((44, 74, 132), (22, 34, 74), y/h))
    d = p.d
    for i in range(9):                                      # a street with one lamp in it
        d.polygon([(0, 260-i*3), (118, 226), (118, 232), (0, 300)], fill=(18, 28, 60))
    d.polygon([(256, 200), (150, 224), (150, 300), (256, 330)], fill=(16, 24, 54))
    d.polygon([(118, 232), (150, 232), (256, 400), (0, 400)], fill=(38, 52, 96))
    d.ellipse([104, 120, 164, 180], fill=(250, 232, 170))
    d.polygon([(110, 160), (158, 160), (232, 400), (36, 400)], fill=(96, 104, 126))
    d.rectangle([128, 268, 140, 330], fill=(12, 16, 30))
    d.ellipse([125, 250, 143, 270], fill=(12, 16, 30))
    d.pieslice([122, 238, 146, 268], 180, 360, fill=(12, 16, 30))
    d.polygon([(128, 330), (132, 366), (136, 330)], fill=(12, 16, 30))
    d.polygon([(126, 330), (140, 330), (196, 400), (80, 400)], fill=(20, 26, 50))
    p.words('NIGHTS.\nWEEKENDS.\nRAIN.', (18, 14, 238, 108), 'gill', (246, 244, 232))
    p.words('somebody has to like it', (30, 344, 226, 370), 'garamond', (250, 232, 170))
    p.words('JOIN THE KINGSMERE CITY POLICE', (16, 374, 240, 394), 'gill', (246, 244, 232))


@picture('pd_oncard', 360, 268)
def _(p):
    """Tonight, in three colours of felt pen."""
    p.cloudy((240, 242, 240), .05, 3)
    b, r_, gr = (34, 54, 130), (180, 40, 40), (30, 110, 70)
    p.words('ON TONIGHT', (12, 6, 200, 36), 'print', r_)
    rows = [('Sgt F. Kell', 'cells, desk, kettle'), ('Loomis', 'High St, Market, scarecrow'), ('Pask', 'car 2 (car 1: see garage)'), ('Garrick', 'thinking'), ('Admiral', 'mice')]
    for i, (a, c) in enumerate(rows):
        y = 44+i*31
        p.words(a, (14, y, 130, y+27), 'print', b, 20, 'left')
        p.words(c, (140, y, 352, y+27), 'print', gr, 18, 'left')
    p.d.line([(10, 202), (350, 202)], fill=(120, 124, 130), width=2)
    p.words('WHO HAS THE GOOD TORCH.', (14, 208, 346, 236), 'print', r_, 22, 'left')
    p.words('not me  G.L.      nor me  G.P.      it is on the hook  F.K.', (14, 238, 348, 262), 'hand', b, 15, 'left')


@picture('pd_book', 384, 256)
def _(p):
    """The occurrence book, open at a quiet week."""
    p.cloudy((240, 232, 208), .10, 5)
    p.d.rectangle([188, 0, 196, 256], fill=(206, 196, 170))
    for y in range(34, 250, 18):
        p.d.line([(8, y), (184, y)], fill=(170, 186, 200))
        p.d.line([(200, y), (376, y)], fill=(170, 186, 200))
    for x in (46, 238):
        p.d.line([(x, 8), (x, 250)], fill=(206, 120, 120))
    ink = (28, 40, 96)
    left = [('07.10', 'Milk float in canal. Driver dry.'), ('08.55', 'Swan. Again.'), ('11.20', 'Mrs Clegg reports silence.'), ('14.05', 'Tuba, on no. 14 bus. Entered.'), ('16.30', 'Man asks if it is Tuesday.'), ('16.31', 'It is.')]
    right = [('19.40', 'Noise, Old Dock. Was singing.'), ('22.15', 'Singing, Old Dock. Was noise.'), ('00.30', 'Boy, cold. Tea, blanket, cell 2.'), ('02.00', 'All quiet.'), ('02.10', 'Suspiciously.'), ('04.45', 'Clock mended, Belvedere Rd.')]
    for x, rows in ((8, left), (200, right)):
        for i, (a, b) in enumerate(rows):
            y = 16+i*36
            p.words(a, (x, y, x+36, y+18), 'hand', ink, 13, 'left')
            p.words(b, (x+42, y, x+176, y+18), 'hand', ink, 14, 'left')


@picture('pd_map', 640, 512)
def _(p):
    """Kingsmere for the office wall: every street there is (folk/plan.json), north up, and a pin where something is expected."""
    w, h = p.w, p.h
    x0, k = 6, .96*512/514
    at = lambda u, v: (x0+u*k*1.0, h-10-v*k)
    p.cloudy((226, 218, 190), .08, 6)
    d = p.d
    sea = (164, 192, 196)
    d.polygon([at(*q) for q in ((345, 0), (344, 60), (333, 75), (338, 140), (352, 165), (352, 236), (365, 255), (440, 295), (466, 312), (470, 328), (372, 312), (375, 330), (430, 340), (480, 345), (486, 514), (660, 520), (660, -10), (345, -10))], fill=sea)
    river = [(0, 247), (50, 236), (75, 224), (110, 220), (150, 228), (198, 234), (245, 224), (290, 203), (354, 196), (354, 236), (330, 238), (290, 243), (245, 252), (200, 262), (150, 249), (120, 240), (90, 243), (60, 250), (0, 272)]
    d.polygon([at(*q) for q in river], fill=sea)
    big = {'Ringway': 5, 'Kingsway': 5, 'High Street': 4, 'North Road': 4, 'South Road': 4}
    try:
        streets = json.loads(Path(__file__).with_name('folk').joinpath('plan.json').read_text(encoding='utf-8'))['streets']
    except OSError:
        streets = []
    for c, more in (((150, 138, 112), 2), ((250, 246, 232), 0)):
        for name, _, pts in streets:
            d.line([at(*q) for q in pts], fill=c if more or name not in big else (240, 196, 110), width=big.get(name, 2)+more, joint='curve')
    seen = 0
    for name, l, pts in sorted(streets, key=lambda s: -s[1]):
        if l > 95 and seen < 16:
            u, v = pts[len(pts)//2]
            x, y = at(u, v)
            p.words(name, (x-44, y-13, x+44, y-3), 'gillr', (70, 60, 50), 10)
            seen += 1
    p.words('THE MERE MOUTH', at(376, 226)+tuple(a+b for a, b in zip(at(376, 226), (110, 20))), 'italic', (70, 110, 124), 15)
    p.words('CITY OF KINGSMERE', (500, 14, 632, 40), 'gill', INK)
    p.words('beats 1 to 9', (500, 42, 632, 60), 'garamond', INK, 16)
    beats = [(110, 100), (250, 110), (60, 190), (170, 180), (290, 160), (230, 300), (120, 350), (330, 330), (420, 400)]
    for i, (u, v) in enumerate(beats):
        x, y = at(u, v)
        d.ellipse([x-11, y-11, x+11, y+11], outline=RED, width=2)
        p.words(str(i+1), (x-8, y-8, x+8, y+8), 'gill', RED, 15)
    r = Random(8)
    for i in range(17):
        x, y = at(r.uniform(30, 330), r.uniform(20, 490))
        c = (RED, (40, 90, 170), GREEN)[i % 3]
        d.ellipse([x-3, y-3, x+3, y+3], fill=c, outline=(20, 20, 20))
    x, y = at(259, 315)
    d.ellipse([x-6, y-6, x+6, y+6], fill=(30, 70, 190), outline=(255, 255, 255), width=2)
    for i, (c, t) in enumerate(((RED, 'break-ins'), ((40, 90, 170), 'swan'), (GREEN, 'nothing was found'), ((30, 70, 190), 'kettle'))):
        y = 78+i*18
        d.ellipse([506, y, 516, y+10], fill=c)
        p.words(t, (522, y-3, 632, y+13), 'garamond', INK, 14, 'left')
    p.d.line([(570, 470), (570, 420)], fill=INK, width=3)
    d.polygon([(562, 432), (578, 432), (570, 408)], fill=INK)
    p.words('N', (560, 474, 580, 496), 'serif', INK)
    d.rectangle([0, 0, w-1, h-1], outline=(90, 76, 58), width=3)
    p.fade(.10, .10, 9)


@picture('pd_radio', 384, 160)
def _(p):
    """The control desk: keys, lamps, a dial, nine beats."""
    p.cloudy((92, 100, 98), .10, 4)
    d = p.d
    d.rectangle([10, 10, 150, 100], fill=(30, 36, 34), outline=(160, 160, 150))
    d.arc([24, 26, 136, 138], 200, 340, fill=(240, 236, 200), width=3)
    d.line([(80, 92), (110, 40)], fill=(230, 90, 60), width=3)
    p.words('CH. 4   MERE CONTROL', (14, 106, 150, 122), 'gill', (230, 226, 206), 13)
    for i in range(9):
        x, y = 172+(i % 3)*68, 14+(i//3)*46
        d.rectangle([x, y, x+58, y+34], fill=(210, 204, 184), outline=(40, 40, 40))
        d.ellipse([x+4, y+4, x+14, y+14], fill=(70, 200, 90) if i in (0, 3, 4) else (90, 40, 36))
        p.words(f'BEAT {i+1}', (x+4, y+16, x+54, y+32), 'gill', INK, 13)
    p.words('SPEAK. THEN STOP SPEAKING.', (14, 134, 368, 154), 'gill', (240, 220, 120), 15)


@picture('pd_keyboard', 176, 224)
def _(p):
    """Inside the key cupboard: hooks and what they say."""
    p.cloudy((66, 88, 84), .12, 5)
    r = Random(3)
    names = ['CELL 1', 'CELL 2', 'CELL 3', 'GATE', 'YARD', 'CAR 1', 'CAR 2', 'STORE', 'MINSTER', 'PIER', 'BATHS', '?']
    for i, n in enumerate(names):
        x, y = 12+(i % 4)*42, 10+(i//4)*70
        p.words(n, (x-6, y, x+36, y+12), 'gill', (240, 232, 206), 10)
        p.d.ellipse([x+12, y+16, x+18, y+22], fill=(200, 196, 186))
        if n not in ('CAR 1', '?'):
            for j in range(r.randrange(1, 4)):
                a = r.uniform(-.25, .25)
                p.d.line([(x+15, y+22), (x+15+30*math.sin(a), y+22+30*math.cos(a))], fill=(196, 176, 110) if j % 2 else (186, 190, 192), width=3)
                p.d.ellipse([x+10, y+20, x+20, y+30], outline=(186, 190, 192), width=2)


@picture('pd_files', 256, 200)
def _(p):
    """Box files, spines to the room, and what a year came to."""
    p.d.rectangle([0, 0, 256, 200], fill=(60, 46, 36))
    r = Random(6)
    x = 4
    names = ['SWANS', '1991', 'NOISE', 'LAMPS', '1992', 'GALA', 'DOGS A-M', 'DOGS N-Z', '1993', 'BICYCLES', 'NOT BICYCLES', '1994', 'TROUBLE', 'LESS TROUBLE']
    i = 0
    for row in range(2):
        x = 4
        while x < 240:
            w = r.randrange(22, 34)
            c = r.choice([(92, 100, 96), (130, 116, 86), (70, 84, 108), (112, 60, 52), (54, 58, 60)])
            y = 6+row*98
            p.d.rectangle([x, y+r.randrange(0, 5), x+w-2, y+88], fill=c)
            q = Image.new('RGB', (70, w-8), (238, 230, 206))
            from room_paint import Pen
            t = Pen(70, w-8, (238, 230, 206))
            t.words(names[i % len(names)], (3, 1, 67, w-10), 'gill', INK, 13)
            p.im.paste(t.im.rotate(90, expand=True), (x+3, y+12))
            i += 1
            x += w


for _i, _t in enumerate(('Neville.\nSinging.', 'vacant,\nswept,\naired', 'Mr Purkiss,\ntill Monday.\nhis idea')):
    @picture(f'pd_slate{_i}', 88, 124)
    def _(p, t=_t):
        p.cloudy((52, 58, 60), .25, len(t))
        p.words(t, (8, 20, 80, 104), 'hand', (226, 228, 222), 24)


@picture('pd_ceiling', 360, 96)
def _(p):
    """Stencilled over the bunk of cell 2 by a decorator serving fourteen days."""
    p.cloudy((226, 220, 200), .08, 7)
    p.words('IF YOU CAN READ THIS', (14, 8, 346, 44), 'slab', (96, 92, 84))
    p.words('YOU ARE LYING DOWN. GOOD.', (14, 50, 346, 86), 'slab', (96, 92, 84))


@picture('pd_scratches', 320, 224)
def _(p):
    """Sixty years of nails on plaster."""
    p.cloudy((214, 208, 186), .16, 8)
    r = Random(11)
    d = p.d

    def nick(a, b, w=2):
        d.line([(a[0]+1, a[1]+1), (b[0]+1, b[1]+1)], fill=(240, 236, 222), width=w)
        d.line([a, b], fill=(110, 100, 84), width=w)
    for q in range(5):                                      # somebody counted, and lost count
        x = 14+q*46
        for i in range(4):
            nick((x+i*8, 18+r.uniform(-2, 2)), (x+i*8+r.uniform(-2, 2), 46+r.uniform(-3, 3)))
        if q != 3:
            nick((x-4, 42), (x+30, 22))
    for t, box, f, s in (('J.T. WAS HERE', (12, 58, 150, 84), 'print', 20), ('so was the tea', (156, 62, 306, 86), 'hand', 18), ('1953', (250, 14, 310, 40), 'type', 20), ('ROVERS', (18, 94, 116, 122), 'gill', 24),
                         ('PORT ATHLETIC', (120, 98, 300, 122), 'gill', 20), ('mind the third\nfloorboard in life', (16, 130, 170, 174), 'hand', 17), ('NOT GUILTY', (190, 132, 308, 156), 'slab', 19), ('fairly guilty', (196, 160, 300, 182), 'hand', 17),
                         ("this wall is\nbetter company than Neville", (14, 178, 230, 220), 'print', 15)):
        for o, c in (((1, 1), (244, 240, 226)), ((0, 0), (112, 102, 86))):
            p.words(t, (box[0]+o[0], box[1]+o[1], box[2]+o[0], box[3]+o[1]), f, c, s, 'left')
    nick((24, 108), (112, 104), 3)


@picture('pd_glassbrick', 256, 128)
def _(p):
    r = np.random.default_rng(4)
    a = np.zeros((128, 256, 3), np.float32)
    y, x = np.mgrid[0:128, 0:256]
    u, v = (x % 64)/64-.5, (y % 64)/64-.5
    e = np.minimum(.5-np.abs(u), .5-np.abs(v))
    wave = .72+.20*np.sin(u*26)*np.cos(v*5)+.10*np.sin(v*31)
    a[:] = np.array((206, 226, 222), np.float32)*wave[..., None]
    a *= (1-.5*np.exp(-e/.05))[..., None]
    a = np.where((e < .035)[..., None], np.array((112, 110, 102), np.float32), a)
    p.take(arr(a*(.92+.1*r.random((128, 256, 1)))))


@picture('pd_height', 72, 320)
def _(p):
    """Feet and inches up the wall by the gate; the mark of whoever was measured last."""
    p.cloudy((238, 232, 214), .06, 9)
    for i in range(25):
        y = 312-i*12.4
        big = i % 4 == 0
        p.d.line([(0, y), (40 if big else 20, y)], fill=INK, width=3 if big else 1)
        if big:
            p.words(f"{5+i//12}' {i % 12}\"" if i % 12 else f"{5+i//12}'", (40, y-10, 72, y+10), 'gill', INK, 15)
    p.words('Neville', (2, 94, 40, 110), 'hand', RED, 13)
    p.d.line([(0, 111), (34, 111)], fill=RED, width=2)


@picture('pd_phone', 128, 224)
def _(p):
    p.cloudy((40, 62, 104), .10, 10)
    p.words('ONE CALL', (10, 8, 118, 34), 'gill', (246, 244, 232))
    p.d.rectangle([18, 44, 110, 72], fill=(150, 170, 140))
    p.words('INSERT 10p', (22, 48, 106, 68), 'type', INK, 15)
    for i in range(12):
        x, y = 22+(i % 3)*30, 84+(i//3)*26
        p.d.rectangle([x, y, x+24, y+20], fill=(226, 224, 214), outline=INK)
        p.words('123456789*0#'[i], (x+4, y+2, x+20, y+18), 'plain', INK, 15)
    p.words('make it your mother', (8, 194, 120, 216), 'garamond', (246, 244, 232), 14)


@picture('pd_jigsaw', 336, 256)
def _(p):
    """A swan on the Mere, as far as the night shift has got. The gap over his head has been looked into."""
    w, h, d, r = p.w, p.h, p.d, Random(7)
    for y in range(h):
        d.line([(0, y), (w, y)], fill=mixc((150, 190, 214), (196, 214, 210), y/110) if y < 110 else mixc((86, 130, 140), (46, 86, 100), (y-110)/146))
    for i in range(9):
        x, s = r.uniform(0, w), r.uniform(18, 44)
        d.ellipse([x-s, 104-s*.8, x+s, 104+s*.5], fill=(70, 104, 62) if i % 2 else (96, 124, 70))
    _swan_on(d, 176, 176)
    n, m = 14, 11
    cw, ch = w/n, h/m
    for i in range(n):
        for j in range(m):
            x, y = i*cw, j*ch
            gone = (j < 4 and i > 3 and r.random() < .55+.1*(4-j)) or (i, j) in ((8, 4), (12, 9))
            if gone:
                d.rectangle([x, y, x+cw, y+ch], fill=(74, 46, 32))
    for i in range(1, n):
        for j in range(m):
            x, y, e = i*cw, (j+.5)*ch, r.choice((-1, 1))
            d.line([(x, j*ch), (x, (j+1)*ch)], fill=(40, 60, 66))
            d.arc([x-4+e*3, y-4, x+4+e*3, y+4], 0, 360, fill=(40, 60, 66))
    for j in range(1, m):
        d.line([(0, j*ch), (w, j*ch)], fill=(40, 60, 66))


def _swan_on(d, x, y):
    white = (246, 246, 240)
    d.ellipse([x-66, y-26, x+58, y+26], fill=white)
    d.polygon([(x-56, y-6), (x-92, y-34), (x-20, y-22)], fill=white)
    for i in range(16):
        t = i/15
        a, b, q = x+46+24*math.sin(t*3.0), y-8-80*t, 12-4*t
        d.ellipse([a-q, b-q, a+q, b+q], fill=white)
    d.polygon([(x+50, y-94), (x+82, y-84), (x+52, y-80)], fill=(216, 110, 40))


@picture('pd_cupplate', 160, 72)
def _(p):
    p.cloudy((206, 206, 200), .10, 12)
    p.words('CITY SERVICES TUG OF WAR', (6, 4, 154, 22), 'gill', INK, 14)
    p.words('SECOND PLACE', (10, 22, 150, 44), 'slab', INK)
    p.words('1937, 1938, 1946 to 1996', (6, 46, 154, 66), 'garamond', INK, 15)


@picture('pd_date', 160, 200)
def _(p):
    p.cloudy((150, 160, 150), .08, 11)
    p.words('KINGSMERE\nCITY POLICE', (16, 12, 144, 60), 'gill', (246, 244, 232))
    p.words('1936', (16, 70, 144, 130), 'slab', (246, 244, 232))
    p.words('laid by the Mayor,\nlevelled by a mason', (12, 142, 148, 186), 'garamond', (246, 244, 232))


# ==================================================================================================== casualty: walls and floors
@tile('cs_glaze')
def _(n):
    """Tiles of 1897: bottle green below, and every fourth with a daisy."""
    r = np.random.default_rng(97)
    a = np.zeros((n, n, 3), np.float32)
    s = n//4
    y, x = np.mgrid[0:s, 0:s]
    e = np.minimum(np.minimum(x, s-1-x), np.minimum(y, s-1-y))
    for i in range(4):
        for j in range(4):
            c = np.array((58, 106, 86), np.float32)*r.uniform(.86, 1.08)+r.uniform(-4, 4, 3)
            t = c*(1+.26*np.exp(-(((x-s*.3)**2+(y-s*.26)**2)/(s*.22)**2)))[..., None]
            if (i+j) % 4 == 0:
                u, v = x-s/2, y-s/2
                q, w = np.hypot(u, v), np.arctan2(v, u)
                petal = (q < s*(.17+.10*np.abs(np.cos(w*4)))) & (q > s*.06)
                t = np.where(petal[..., None], np.array((222, 214, 180), np.float32)*(.9+.1*np.cos(w*8))[..., None], t)
                t = np.where((q < s*.06)[..., None], np.array((206, 160, 60), np.float32), t)
            t = t*(1-.4*np.exp(-e/2.4))[..., None]
            a[i*s:(i+1)*s, j*s:(j+1)*s] = np.where((e < 2)[..., None], np.array((40, 52, 46), np.float32), t)
    return arr(a*(.92+.14*periodic(n, r, 4)[..., None]))


@tile('cs_white')
def _(n):
    r = np.random.default_rng(98)
    im = flags(n, 98, 4, (232, 232, 220), .05, (170, 170, 160), 2, .08)
    return arr(np.asarray(im, np.float32)*(.96+.08*periodic(n, r, 3)[..., None]))


@tile('cs_vinyl')
def _(n):
    """Speckled hospital vinyl, polished at five every morning."""
    r = np.random.default_rng(99)
    a = np.array((172, 176, 160), np.float32)*(.95+.09*periodic(n, r, 4)[..., None])
    im = arr(a)
    d = ImageDraw.Draw(im)
    for i in range(2600):
        x, y = r.uniform(0, n), r.uniform(0, n)
        c = [(140, 146, 132), (206, 206, 190), (120, 136, 140), (190, 170, 140)][int(r.integers(0, 4))]
        s = r.uniform(.8, 2.2)
        d.ellipse([x-s, y-s, x+s, y+s], fill=c)
    return im


@tile('cs_curtain')
def _(n):
    """Cubicle curtain, 1985: somebody chose this, after a meeting."""
    r = np.random.default_rng(85)
    a = np.zeros((n, n, 3), np.float32)
    x = np.arange(n)
    for lo, hi, c in ((0, 70, (196, 214, 206)), (70, 86, (236, 178, 150)), (86, 150, (226, 226, 210)), (150, 160, (120, 166, 172)), (160, 232, (196, 214, 206)), (232, 256, (226, 226, 210))):
        a[:, (x % 256 >= lo) & (x % 256 < hi)] = c
    weave = 1+.05*((np.add.outer(np.arange(n), np.arange(n)) % 4 < 2)*2.-1)
    return arr(a*weave[..., None]*(.95+.08*periodic(n, r, 5)[..., None]))


@tile('cs_ceiling')
def _(n):
    """Mineral fibre, two feet square, with holes for the bored to count."""
    r = np.random.default_rng(60)
    a = np.array((226, 226, 218), np.float32)*(.97+.05*periodic(n, r, 6)[..., None])
    im = arr(a)
    d = ImageDraw.Draw(im)
    for i in range(1500):
        x, y, s = r.uniform(0, n), r.uniform(0, n), r.uniform(.6, 1.9)
        d.ellipse([x-s, y-s*1.6, x+s, y+s*1.6], fill=(176, 174, 166))
    for k in (0,):
        d.rectangle([0, 0, 7, n], fill=(238, 238, 234))
        d.rectangle([0, 0, n, 7], fill=(238, 238, 234))
        d.rectangle([7, 7, 9, n], fill=(150, 150, 144))
        d.rectangle([7, 7, n, 9], fill=(150, 150, 144))
    return im


@tile('cs_plaster')
def _(n):
    r = np.random.default_rng(61)
    s = relief(periodic(n, r, 6, 6), 1.2)
    return arr(np.array((236, 226, 196), np.float32)*(1+s[..., None])*(.93+.11*periodic(n, r, 3)[..., None]))


@tile('cs_peach')
def _(n):
    """The treatment side was painted a calming colour in 1989. It has been a long job."""
    r = np.random.default_rng(62)
    s = relief(periodic(n, r, 9, 5), .8)
    return arr(np.array((232, 214, 190), np.float32)*(1+s[..., None])*(.95+.08*periodic(n, r, 3)[..., None]))


# ==================================================================================================== casualty: signs
@picture('cs_casualty', 768, 112)
def _(p):
    p.cloudy((190, 24, 30), .05, 2)
    p.words('CASUALTY', (180, 10, 588, 102), 'gill', (255, 255, 252))
    for x in (96, 672):
        p.d.rectangle([x-12, 20, x+12, 92], fill=(255, 255, 252))
        p.d.rectangle([x-36, 44, x+36, 68], fill=(255, 255, 252))


@picture('cs_stone', 640, 80)
def _(p):
    p.cloudy((196, 180, 148), .18, 3)
    for o, c in (((2, 2), (236, 224, 196)), ((0, 0), (84, 70, 52))):
        p.words('KINGSMERE COTTAGE HOSPITAL  1897', (20+o[0], 14+o[1], 620+o[0], 66+o[1]), 'roman', c)


@picture('cs_ambulance', 512, 88)
def _(p):
    p.cloudy((240, 200, 50), .06, 4)
    p.words('AMBULANCES ONLY', (20, 6, 492, 54), 'gill', INK)
    p.words('taxis have been taken away, one with a driver in it', (30, 56, 482, 82), 'gillr', INK)


@picture('cs_board', 256, 384)
def _(p):
    """The board by the door."""
    p.cloudy((24, 74, 128), .06, 5)
    p.words('KINGSMERE\nINFIRMARY', (18, 14, 238, 88), 'gill', (250, 250, 246))
    p.d.line([(18, 98), (238, 98)], fill=(250, 250, 246), width=2)
    rows = ['Casualty        here', 'X-ray           follow the blue line', 'Fractures       slowly', 'Wards 1 to 7    lift (when up)', 'Ward 6          ask Sister', 'Mortuary        no hurry', 'Tea             follow the yellow line']
    for i, t in enumerate(rows):
        a, b = t[:16].strip(), t[16:]
        y = 110+i*32
        p.words(a, (18, y, 110, y+26), 'gill', (250, 250, 246), 19, 'left')
        p.words(b, (112, y, 244, y+26), 'gillr', (214, 230, 244), 15, 'left')
    p.words('Please do not feed the consultant', (18, 344, 238, 370), 'gillr', (250, 220, 110), 15)


@picture('cs_reception', 512, 64)
def _(p):
    p.cloudy((24, 74, 128), .06, 6)
    p.words('RECEPTION', (20, 6, 330, 58), 'gill', (250, 250, 246))
    p.words('one at a time,\nworst first', (346, 8, 500, 56), 'gillr', (214, 230, 244))


@picture('cs_treat', 512, 60)
def _(p):
    p.cloudy((24, 74, 128), .06, 7)
    p.words('TREATMENT', (20, 6, 300, 54), 'gill', (250, 250, 246))
    p.words('wait to be called.\nThen come anyway.', (320, 6, 500, 54), 'gillr', (214, 230, 244))


@picture('cs_take', 96, 96)
def _(p):
    p.d.rectangle([0, 0, 96, 96], fill=(186, 36, 36))
    p.words('TAKE\nA\nNUMBER', (12, 10, 84, 86), 'gill', (255, 255, 250))


@picture('cs_takeup', 256, 176)
def _(p):
    p.cloudy((34, 62, 108), .06, 8)
    p.words('PLEASE TAKE A TICKET', (14, 12, 242, 44), 'gill', (250, 250, 246))
    p.words('If you feel faint,\ntake two.', (14, 52, 242, 112), 'garamond', (250, 250, 246))
    p.words('one to fan yourself with', (30, 122, 226, 156), 'hand', (250, 220, 110))


@picture('cs_wait', 320, 200)
def _(p):
    """The waiting time, with a hand that somebody moves."""
    p.cloudy((238, 240, 236), .05, 9)
    p.border(5, HEALTH, 3, 8)
    p.words('THE WAIT IS NOW', (14, 10, 306, 40), 'gill', HEALTH)
    for i, t in enumerate(('a moment', 'a while', 'a fair while', 'Friday')):
        y = 48+i*36
        p.words(t, (74, y, 300, y+32), 'gill', INK, 26, 'left')
    p.d.polygon([(20, 92), (52, 92), (52, 84), (68, 100), (52, 116), (52, 108), (20, 108)], fill=RED)


@picture('cs_property', 200, 72)
def _(p):
    p.cloudy((34, 52, 84), .1, 9)
    p.words('KINGSMERE INFIRMARY', (8, 6, 192, 36), 'gill', (240, 240, 232))
    p.words('please bring me back', (12, 38, 188, 64), 'hand', (240, 240, 232), 17)


@picture('cs_blood', 256, 368)
def _(p):
    p.cloudy((196, 30, 38), .06, 10)
    d = p.d
    d.polygon([(128, 60), (176, 146), (80, 146)], fill=(252, 250, 244))
    d.ellipse([76, 104, 180, 208], fill=(252, 250, 244))
    d.ellipse([100, 138, 116, 154], fill=(196, 30, 38))
    d.ellipse([140, 138, 156, 154], fill=(196, 30, 38))
    d.arc([104, 142, 152, 186], 20, 160, fill=(196, 30, 38), width=5)
    p.words('GIVE BLOOD.', (16, 218, 240, 260), 'gill', (252, 250, 244))
    p.words('TAKE A BISCUIT.', (16, 262, 240, 298), 'gill', (252, 250, 244))
    p.words('It is the only fair trade\nleft in Kingsmere.', (18, 308, 238, 354), 'garamond', (252, 240, 220))


@picture('cs_post0', 208, 296)
def _(p):
    p.cloudy((236, 240, 244), .05, 11)
    p.words('WASH YOUR\nHANDS', (14, 12, 194, 84), 'gill', HEALTH)
    for i in range(3):
        x, y = 40+i*62, 132
        p.d.ellipse([x-26, y-26, x+26, y+26], fill=(206, 226, 238), outline=HEALTH, width=3)
        for j in range(4):
            p.d.rounded_rectangle([x-14+j*7, y-18, x-9+j*7, y+4], 2, fill=(236, 196, 166))
        p.d.rounded_rectangle([x-14, y-2, x+12, y+16], 4, fill=(236, 196, 166))
        p.words(str(i+1), (x-8, y+28, x+8, y+46), 'gill', HEALTH, 17)
    p.words('1 one   2 the other\n3 look surprised how\nclean they are', (14, 188, 194, 252), 'garamond', INK)
    p.words('THE INFIRMARY, WITH LOVE', (14, 264, 194, 284), 'gill', HEALTH, 14)


@picture('cs_post1', 208, 296)
def _(p):
    p.cloudy((250, 232, 170), .06, 12)
    p.words('COUGHS AND\nSNEEZES', (12, 12, 196, 74), 'slab', (120, 40, 60))
    p.d.ellipse([52, 88, 156, 196], fill=(240, 204, 172), outline=INK, width=3)
    p.d.ellipse([88, 134, 120, 166], fill=(214, 80, 60))
    for x in (80, 126):
        p.d.arc([x-10, 118, x+10, 134], 180, 360, fill=INK, width=3)
    p.d.ellipse([92, 170, 116, 188], fill=INK)
    r = Random(2)
    for i in range(40):
        x, y = 128+r.random()*68, 140+r.random()*62
        p.d.ellipse([x, y, x+3, y+3], fill=(120, 170, 190))
    p.words('spread as far as Port Row.\nWe have measured it.', (12, 208, 196, 256), 'garamond', INK)
    p.words('USE A HANKY', (12, 262, 196, 286), 'gill', (120, 40, 60))


@picture('cs_post2', 208, 296)
def _(p):
    p.cloudy((226, 238, 226), .05, 13)
    p.words('IS IT\nAN EMERGENCY?', (12, 12, 196, 80), 'gill', GREEN)
    rows = [('Your leg', 'yes'), ("A friend's leg", 'yes'), ('A splinter', 'not very'), ('It has fallen off', 'bring it'), ('It is Monday', 'no'), ('Your mother says so', 'yes')]
    for i, (a, b) in enumerate(rows):
        y = 92+i*31
        p.words(a, (14, y, 134, y+26), 'garamond', INK, 18, 'left')
        p.words(b, (134, y, 196, y+26), 'gill', RED if b in ('yes', 'bring it') else INK, 16, 'right')
    p.words('If in doubt, come in. It is warm.', (12, 276, 196, 292), 'garamond', INK, 14)


@picture('cs_eyes', 144, 256)
def _(p):
    """The sight chart, for those who will not wait to be asked."""
    p.d.rectangle([0, 0, 144, 256], fill=(246, 246, 240))
    y = 10
    for t, s in (('Y', 56), ('OU', 42), ('CAN', 32), ('SEE FI', 23), ('NE. ITIS', 18), ('YOURANKLE', 14), ('NOWSITDOWN', 11), ('MIND THE CHAIR', 8)):
        p.words(t, (6, y, 138, y+s), 'roman', INK, s)
        y += s+6


@picture('cs_mural', 1000, 340)
def _(p):
    """The Mere, by Class 3 of Northfield School, 1996. The octopus is the headmistress."""
    w, h, d, r = p.w, p.h, p.d, Random(5)
    for y in range(h):
        d.line([(0, y), (w, y)], fill=mixc((132, 196, 214), (38, 104, 150), y/h))
    for i in range(26):
        x = r.uniform(0, w)
        d.line([(x+math.sin(j*.5+i)*6, 60+j*24) for j in range(14)], fill=mixc((132, 196, 214), (170, 216, 226), .6), width=2)
    d.polygon([(0, h), (0, 296), (160, 282), (340, 306), (560, 286), (800, 304), (w, 284), (w, h)], fill=(226, 200, 130))
    for i in range(15):                                     # weed
        x = r.uniform(10, w-10)
        t = r.uniform(50, 150)
        d.line([(x+math.sin(j*.9+i)*9, h-28-j*t/8) for j in range(9)], fill=r.choice([(40, 120, 70), (70, 150, 80), (30, 100, 90)]), width=9, joint='curve')

    def fish(x, y, s, c, e=1):
        d.ellipse([x-s, y-s*.55, x+s, y+s*.55], fill=c)
        d.polygon([(x-e*s*.8, y), (x-e*s*1.6, y-s*.55), (x-e*s*1.6, y+s*.55)], fill=c)
        d.ellipse([x+e*s*.6-s*.15, y-s*.30, x+e*s*.6+s*.15, y-s*.02], fill=(255, 255, 255))
        d.ellipse([x+e*s*.63-s*.07, y-s*.24, x+e*s*.63+s*.07, y-s*.10], fill=INK)
        d.arc([x+e*s*.3-s*.3, y-s*.1, x+e*s*.3+s*.4, y+s*.35], 20, 150, fill=INK, width=3)
    for x, y, s, c, e in ((90, 90, 38, (240, 130, 50), 1), (250, 170, 26, (236, 210, 60), -1), (330, 70, 30, (220, 70, 90), 1), (470, 200, 44, (120, 190, 90), -1), (700, 60, 22, (240, 240, 230), 1), (880, 210, 34, (236, 120, 160), -1),
                          (790, 120, 18, (240, 170, 60), 1), (560, 90, 20, (90, 70, 160), 1)):
        fish(x, y, s, c, e)
        for j in range(3):
            d.line([(x-s*.3+j*s*.25, y-s*.35), (x-s*.3+j*s*.25, y+s*.35)], fill=mixc(c, (255, 255, 255), .5), width=4)
    cx, cy = 640, 196                                       # the headmistress
    for i in range(8):
        a = math.pi*(.08+.84*i/7)
        d.line([(cx+math.cos(a)*t*1.25+math.sin(t*.09+i)*8, cy+math.sin(a)*t*.9) for t in range(20, 112, 10)], fill=(170, 90, 170), width=13, joint='curve')
    d.ellipse([cx-46, cy-74, cx+46, cy+26], fill=(170, 90, 170))
    for s in (-1, 1):
        d.ellipse([cx+s*18-15, cy-36, cx+s*18+15, cy-6], fill=(255, 255, 255), outline=INK, width=4)
        d.ellipse([cx+s*18-5, cy-26, cx+s*18+5, cy-16], fill=INK)
    d.arc([cx-20, cy-12, cx+20, cy+14], 200, 340, fill=INK, width=4)
    d.polygon([(130, 250), (150, 210), (172, 250)], fill=(230, 90, 60))         # a crab, or a hat
    d.ellipse([110, 236, 192, 276], fill=(230, 90, 60))
    for s in (-1, 1):
        d.ellipse([151+s*52-14, 218, 151+s*52+14, 244], fill=(230, 90, 60))
    p.words('THE  SEA  BY  CLASS 3', (380, 10, 640, 44), 'print', (255, 255, 255))
    for i, t in enumerate(('Kylie', 'Imran', 'Wayne P.', 'Siobhan', 'Ngozi', 'Tom', 'Tom', 'Li')):
        p.words(t, (30+i*118, 308, 120+i*118, 334), 'print', (120, 90, 50), 18)


@picture('cs_rug', 512, 400)
def _(p):
    """A carpet with a town on it: the only roundabout in Kingsmere everybody understands."""
    p.cloudy((92, 156, 96), .10, 14)
    d = p.d
    road, line = (112, 112, 116), (240, 240, 230)
    for a, b in (((40, 60), (470, 60)), ((40, 60), (40, 340)), ((40, 340), (470, 340)), ((470, 60), (470, 340)), ((256, 60), (256, 340)), ((40, 200), (470, 200))):
        d.line([a, b], fill=road, width=38)
    d.ellipse([206, 150, 306, 250], fill=road)
    d.ellipse([234, 178, 278, 222], fill=(92, 156, 96))
    d.ellipse([248, 192, 264, 208], fill=(230, 80, 70))
    for a, b in (((60, 60), (450, 60)), ((60, 340), (450, 340)), ((60, 200), (196, 200)), ((316, 200), (450, 200)), ((40, 80), (40, 320)), ((470, 80), (470, 320)), ((256, 80), (256, 140)), ((256, 260), (256, 320))):
        n = int(math.dist(a, b)/22)
        for i in range(n):
            t, u = i/n, (i+.5)/n
            d.line([(a[0]+(b[0]-a[0])*t, a[1]+(b[1]-a[1])*t), (a[0]+(b[0]-a[0])*u, a[1]+(b[1]-a[1])*u)], fill=line, width=3)
    for x, y, c, t in ((90, 100, (220, 90, 70), 'SHOP'), (160, 104, (236, 206, 90), 'HOME'), (320, 100, (240, 240, 236), 'US'), (390, 100, (120, 140, 200), 'POLICE'), (92, 246, (200, 150, 100), 'SCHOOL'), (170, 250, (150, 110, 170), 'GRAN'), (330, 246, (240, 160, 60), 'FIRE'), (400, 250, (110, 180, 210), 'BATHS')):
        d.rectangle([x, y, x+52, y+46], fill=c, outline=(60, 60, 60), width=2)
        d.polygon([(x-5, y), (x+57, y), (x+26, y-20)], fill=mixc(c, (60, 30, 30), .5))
        p.words(t, (x+3, y+12, x+49, y+34), 'gill', INK, 14)
    for i in range(12):
        x, y = 84+i*32, 300+(i % 2)*6
        d.ellipse([x-8, y-8, x+8, y+8], fill=(50, 116, 60))


for _i, (_a, _c) in enumerate((('A', (240, 240, 230)), ('B', (240, 226, 150)), ('C', (180, 210, 230)), ('?', (240, 190, 170)))):
    @picture(f'cs_abc{_i}', 48, 48)
    def _(p, a=_a, c=_c):
        p.d.rectangle([0, 0, 48, 48], fill=c, outline=INK, width=2)
        p.words(a, (6, 4, 42, 44), 'gill', INK)


for _i, (_t, _c) in enumerate((('Your Back\nand You', (120, 150, 196)), ('Tetanus:\nWhen Was\nYours?', (206, 120, 90)), ('So You\nHave Been\nBitten', (160, 176, 90)), ('Tea and\nShock', (190, 150, 100)), ('Bereaved?', (130, 130, 150)), ('Ladders:\nWhy?', (226, 180, 70)),
                              ('Feet', (150, 190, 180)), ('Visiting\nHours', (180, 130, 170)))):
    @picture(f'cs_leaf{_i}', 56, 108)
    def _(p, t=_t, c=_c):
        p.cloudy(c, .06, len(t))
        p.d.rectangle([0, 0, 56, 12], fill=(250, 250, 246))
        p.words(t, (4, 18, 52, 66), 'gill', INK)
        p.lines((6, 74, 50, 100), 4, mixc(c, (0, 0, 0), .5), 1)


@picture('cs_mag', 150, 212)
def _(p):
    p.cloudy((206, 120, 130), .08, 15)
    p.words('Homely', (8, 4, 142, 50), 'fat', (252, 246, 236))
    p.d.ellipse([30, 66, 120, 156], fill=(238, 210, 180))
    p.d.pieslice([26, 56, 124, 130], 180, 360, fill=(120, 80, 50))
    p.words('CURTAINS\nWHAT NEXT?', (8, 158, 142, 194), 'gill', (252, 246, 236))
    p.words('June 1994', (8, 194, 142, 208), 'gillr', (252, 246, 236), 12)


@picture('cs_plasterroom', 200, 72)
def _(p):
    p.cloudy((24, 74, 128), .05, 2)
    p.words('PLASTER ROOM', (10, 6, 190, 40), 'gill', (250, 250, 246))
    p.words('mind your sleeves', (10, 42, 190, 66), 'gillr', (214, 230, 244), 17)


@picture('cs_sharps', 72, 72)
def _(p):
    p.d.rectangle([0, 0, 72, 72], fill=(236, 190, 40))
    p.words('SHARPS', (4, 6, 68, 28), 'gill', INK)
    p.words('not for\nfingers', (4, 32, 68, 66), 'gillr', INK)


@picture('cs_plaster', 160, 32)
def _(p):
    p.d.rectangle([0, 0, 160, 32], fill=(236, 226, 206))
    p.words('PLASTERS (brave)', (6, 4, 154, 28), 'gill', RED)


@picture('cs_bag', 80, 144)
def _(p):
    p.d.rectangle([0, 0, 80, 144], fill=(222, 232, 234))
    p.words('SALINE\n500 ml', (6, 8, 74, 44), 'gill', HEALTH)
    for i in range(8):
        p.d.line([(60, 54+i*10), (74, 54+i*10)], fill=HEALTH, width=1)
    p.words('sea, but\ntidier', (6, 96, 58, 132), 'hand', INK, 14)


@picture('cs_trace', 192, 128)
def _(p):
    p.d.rectangle([0, 0, 192, 128], fill=(8, 22, 16))
    for i in range(0, 192, 16):
        p.d.line([(i, 0), (i, 128)], fill=(12, 40, 28))
    for i in range(0, 128, 16):
        p.d.line([(0, i), (192, i)], fill=(12, 40, 28))
    q = []
    for x in range(0, 186, 2):
        t = (x % 62)/62
        y = 62+(-6*math.exp(-((t-.18)/.04)**2)+8*math.exp(-((t-.34)/.012)**2)-44*math.exp(-((t-.38)/.014)**2)+16*math.exp(-((t-.43)/.014)**2)-10*math.exp(-((t-.68)/.06)**2))
        q.append((x, y))
    p.d.line(q, fill=(90, 250, 140), width=2)
    p.words('72', (140, 88, 188, 124), 'plain', (90, 250, 140))
    p.d.line([(6, 108), (120, 108)], fill=(60, 150, 200), width=2)


for _i in range(4):
    @picture(f'cs_no{_i}', 72, 72)
    def _(p, i=_i):
        p.cloudy((24, 74, 128), .05, i)
        p.words(str(i+1), (10, 4, 62, 68), 'gill', (250, 250, 246))


@picture('cs_white0', 384, 256)
def _(p):
    """The nurses' board: who lies where, and why."""
    p.cloudy((242, 244, 242), .04, 16)
    b, r_, gr = (34, 54, 130), (190, 40, 40), (30, 110, 70)
    p.words('CUBICLES', (10, 4, 190, 32), 'print', b)
    rows = [('1', 'Mr Plumb', 'ladder v. gutter (gutter won)', r_), ('2', 'free', 'and clean. leave it so.', gr), ('3', 'see chart', 'visitors welcome, grapes not', b), ('4', 'Mr O.', 'asleep. tie his laces? NO.', b)]
    for i, (n, a, c, k) in enumerate(rows):
        y = 38+i*36
        p.d.line([(8, y+34), (376, y+34)], fill=(200, 204, 204))
        p.words(n, (10, y, 34, y+32), 'print', r_, 24)
        p.words(a, (42, y, 156, y+32), 'print', b, 21, 'left')
        p.words(c, (160, y, 376, y+32), 'print', k, 17, 'left')
    p.words('Dr FERRIER: SLEEP. (Thursday counts as one night. Sister)', (10, 188, 376, 214), 'print', r_, 18, 'left')
    p.words("days since somebody said 'quiet':  0", (10, 218, 376, 248), 'print', b, 20, 'left')


@picture('cs_chart', 128, 176)
def _(p):
    p.cloudy((240, 240, 232), .05, 17)
    p.d.rectangle([44, 0, 84, 12], fill=(150, 154, 158))
    p.words('KINGSMERE INFIRMARY', (6, 14, 122, 28), 'gill', HEALTH, 12)
    for i in range(9):
        p.d.line([(10+i*13, 36), (10+i*13, 110)], fill=(200, 210, 214))
        p.d.line([(10, 36+i*9), (118, 36+i*9)], fill=(200, 210, 214))
    q = [(10+i*13, 72+v) for i, v in enumerate((18, 6, -14, -20, -8, 2, 6, 8, 8))]
    p.d.line(q, fill=RED, width=2)
    for x, y in q:
        p.d.ellipse([x-2, y-2, x+2, y+2], fill=RED)
    p.words('bowels: mind your\nown business', (8, 120, 120, 156), 'hand', (30, 50, 110), 14)


# ---- films for the light box: the game slides them in
def _bone(d, a, b, w, c=(214, 226, 236)):
    d.line([a, b], fill=c, width=int(w))
    for q in (a, b):
        d.ellipse([q[0]-w*.72, q[1]-w*.72, q[0]+w*.72, q[1]+w*.72], fill=c)


def _film(p, soft=2.2, seed=1):
    r = np.random.default_rng(seed)
    a = np.asarray(p.im.filter(ImageFilter.GaussianBlur(soft)), np.float32)
    a = a*(.82+.3*cloud(p.w, p.h, r)[..., None])+r.normal(0, 3, a.shape)
    p.take(arr(a))


@picture('cs_film0', 192, 240)
def _(p):
    """A hand with a ring on it."""
    d = p.d
    d.rectangle([0, 0, 192, 240], fill=(10, 14, 22))
    for x, y in ((44, 60), (76, 34), (106, 32), (136, 50), (168, 116)):
        d.line([(96, 190), (x, y+10)], fill=(36, 48, 66), width=26)
    d.ellipse([56, 130, 140, 224], fill=(40, 52, 70))
    p.take(p.im.filter(ImageFilter.GaussianBlur(5)))
    d = p.d
    for i, q in enumerate((((78, 172), (62, 122), (52, 90), (45, 66)), ((88, 170), (82, 106), (78, 70), (75, 42)), ((100, 170), (104, 104), (106, 66), (107, 38)), ((110, 174), (124, 116), (132, 82), (137, 56)), ((120, 190), (144, 156), (160, 130), (170, 114)))):
        for j in range(3):
            _bone(d, q[j], q[j+1], 8-j*1.6)
    r = Random(4)
    for i in range(8):
        x, y = 80+(i % 4)*13+r.uniform(-2, 2), 186+(i//4)*13+r.uniform(-2, 2)
        d.ellipse([x-7, y-6, x+7, y+6], fill=(196, 210, 224))
    _bone(d, (86, 214), (80, 238), 12)
    _bone(d, (112, 214), (116, 238), 10)
    d.rounded_rectangle([117, 102, 137, 109], 3, fill=(255, 255, 255))
    _film(p, 1.0, 1)
    p.words('L', (8, 8, 26, 30), 'gill', (240, 244, 248))


@picture('cs_film1', 192, 240)
def _(p):
    """An ankle, and the reason one looks before one jumps."""
    d = p.d
    d.rectangle([0, 0, 192, 240], fill=(10, 14, 22))
    d.polygon([(52, 0), (128, 0), (122, 130), (176, 196), (176, 224), (40, 224), (36, 180), (56, 130)], fill=(38, 50, 68))
    p.take(p.im.filter(ImageFilter.GaussianBlur(5)))
    d = p.d
    _bone(d, (98, 0), (92, 132), 26)
    _bone(d, (66, 0), (66, 136), 11)
    d.ellipse([62, 142, 122, 178], fill=(206, 218, 230))
    d.ellipse([34, 168, 98, 212], fill=(200, 214, 226))
    for i in range(4):
        _bone(d, (108, 176+i*5), (170, 196+i*7), 9)
    d.line([(58, 108), (74, 118)], fill=(12, 16, 24), width=3)
    _film(p, 1.1, 2)
    p.words('R', (8, 8, 26, 30), 'gill', (240, 244, 248))


@picture('cs_film2', 192, 240)
def _(p):
    """Teddy, from the front. Swallowed: one button, a ten pence piece, a key."""
    d = p.d
    d.rectangle([0, 0, 192, 240], fill=(10, 14, 22))
    d.ellipse([46, 96, 146, 214], fill=(64, 78, 98))
    d.ellipse([56, 26, 136, 104], fill=(66, 80, 100))
    for x in (58, 134):
        d.ellipse([x-17, 18, x+17, 52], fill=(60, 74, 94))
        d.ellipse([x-22-(8 if x < 90 else -8), 118, x+22-(8 if x < 90 else -8), 156], fill=(60, 74, 94))
        d.ellipse([x-20, 186, x+20, 232], fill=(62, 76, 96))
    p.take(p.im.filter(ImageFilter.GaussianBlur(3)))
    d = p.d
    r = Random(6)
    for i in range(700):                                    # sawdust
        a, q = r.uniform(0, math.tau), math.sqrt(r.random())
        x, y = 96+46*q*math.cos(a), 154+54*q*math.sin(a)
        d.point((x, y), fill=(120, 134, 152))
    d.ellipse([78, 58, 86, 66], fill=(250, 252, 255))
    d.ellipse([106, 58, 114, 66], fill=(250, 252, 255))
    d.ellipse([74, 134, 94, 154], outline=(250, 252, 255), width=3)
    for x, y in ((81, 141), (87, 141), (81, 147), (87, 147)):
        d.ellipse([x-1, y-1, x+1, y+1], fill=(250, 252, 255))
    d.ellipse([102, 160, 128, 186], fill=(236, 242, 248))
    p.words('10', (106, 164, 124, 182), 'gill', (60, 70, 90))
    d.ellipse([84, 178, 96, 190], outline=(250, 252, 255), width=3)
    d.line([(94, 188), (110, 204)], fill=(250, 252, 255), width=3)
    d.line([(106, 200), (102, 205)], fill=(250, 252, 255), width=3)
    d.line([(52, 112), (72, 128)], fill=(200, 212, 226), width=2)      # a safety pin in the arm
    _film(p, .9, 3)
    p.words('T. BEAR', (8, 6, 80, 24), 'gill', (240, 244, 248))


@picture('cs_film3', 192, 240)
def _(p):
    """A plaster cast from an umbrella. Nobody has asked for it back."""
    d = p.d
    d.rectangle([0, 0, 192, 240], fill=(10, 14, 22))
    d.rounded_rectangle([68, 70, 122, 236], 20, fill=(52, 64, 82))
    p.take(p.im.filter(ImageFilter.GaussianBlur(4)))
    d = p.d
    d.line([(95, 30), (95, 236)], fill=(244, 248, 252), width=5)
    d.arc([63, 8, 95, 48], 180, 360, fill=(244, 248, 252), width=6)
    for i in range(6):
        x = 74+i*8.5
        d.line([(95, 78), (x, 230)], fill=(176, 192, 208), width=2)
    d.line([(88, 150), (102, 142)], fill=(12, 16, 24), width=4)
    _film(p, .8, 4)
    p.words('?', (8, 8, 26, 30), 'gill', (240, 244, 248))


@picture('cs_vend', 256, 512)
def _(p):
    """HOT DRINKS. Six buttons, one taste."""
    p.cloudy((108, 62, 36), .08, 18)
    d = p.d
    d.rectangle([10, 10, 246, 196], fill=(240, 226, 190))
    p.words('HOT DRINKS', (20, 16, 236, 58), 'fat', (150, 60, 30))
    d.polygon([(88, 100), (168, 100), (156, 176), (100, 176)], fill=(150, 98, 56))
    d.ellipse([88, 92, 168, 110], fill=(96, 50, 26))
    for i in range(3):
        d.line([(108+i*20+6*math.sin(j*.9+i), 92-j*6) for j in range(6)], fill=(206, 190, 160), width=4)
    rows = [('1', 'tea'), ('2', 'tea, white'), ('3', 'coffee'), ('4', 'oxtail soup'), ('5', 'chocolate'), ('6', 'water, warm')]
    for i, (n, t) in enumerate(rows):
        y = 210+i*34
        d.rectangle([20, y, 176, y+28], fill=(246, 240, 222))
        p.words(t, (28, y+2, 170, y+26), 'gill', INK, 20, 'left')
        d.rounded_rectangle([188, y+2, 232, y+26], 5, fill=(226, 90, 50), outline=(90, 30, 16), width=2)
        p.words(n, (194, y+3, 226, y+25), 'gill', (255, 250, 240), 19)
    p.words('20p. No change. No refunds. No comment.', (14, 420, 242, 440), 'gillr', (250, 236, 206), 14)
    d.rectangle([30, 446, 226, 508], fill=(34, 24, 20))


def _coir(p, big, small, seed):
    """A door mat of coconut fibre with a border and a word; black rubber looked like a hole in the floor."""
    w, h, r = p.w, p.h, Random(seed)
    p.cloudy((132, 96, 60), .16, seed)
    d, edge = p.d, (62, 44, 32)
    d.rectangle([9, 9, w-10, h-10], outline=edge, width=9)
    d.rectangle([24, 24, w-25, h-25], outline=edge, width=2)
    p.words(big, (34, 34, w-34, int(h*.60)), 'gill', edge, 60)
    p.words(small, (34, int(h*.62), w-34, h-34), 'gill', edge, 30)
    for _ in range(w*h//9):                                 # it bristles
        x, y, e = r.randrange(w), r.randrange(h), r.choice((-26, -14, 12, 22))
        c = p.im.getpixel((x, y))
        d.line([(x, y), (x+r.randint(-2, 2), y+r.randint(1, 4))], fill=tuple(max(0, min(255, v+e)) for v in c[:3]))


@picture('pd_mat', 320, 256)
def _(p):
    _coir(p, 'WIPE\nYOUR FEET', 'WE DUST FOR PRINTS', 36)


@picture('cs_mat', 448, 288)
def _(p):
    _coir(p, 'PLEASE\nWIPE YOUR FEET', 'the floor has been through enough', 97)


@picture('cs_vendnote', 144, 96)
def _(p):
    p.cloudy((252, 240, 150), .05, 19)
    p.words('ALL SIX ARE\nTHE SOUP.\nit helps to thump it.', (8, 6, 136, 70), 'print', INK)
    p.words('D. Ellery, porter', (30, 72, 136, 92), 'hand', (30, 50, 110), 14)


@picture('cs_tank', 512, 200)
def _(p):
    """What is behind the fish: more sea than there is room for."""
    for y in range(200):
        p.d.line([(0, y), (512, y)], fill=mixc((90, 190, 206), (16, 70, 104), y/200))
    r = Random(3)
    for i in range(30):
        x, t = r.uniform(0, 512), r.uniform(40, 130)
        p.d.line([(x+math.sin(j*.8+i)*7, 200-j*t/9) for j in range(10)], fill=r.choice([(26, 110, 84), (40, 130, 80), (20, 88, 90)]), width=6, joint='curve')
    p.take(p.im.filter(ImageFilter.GaussianBlur(1.6)))


@picture('cs_fishes', 200, 100)
def _(p):
    p.cloudy((240, 240, 230), .05, 20)
    p.words('NAMES', (8, 4, 192, 26), 'gill', HEALTH)
    p.words('Matron (orange).  Sir Brian (stripes).\nWard 6 (yellow, was two).\nThe red one is new and shy.', (8, 30, 192, 76), 'garamond', INK, 15)
    p.words('do not tap: they tap back', (8, 78, 192, 96), 'hand', RED, 14)


@picture('cs_donor', 176, 128)
def _(p):
    p.cloudy((246, 240, 220), .06, 21)
    p.border(5, RED, 2)
    p.words('BLOOD DONORS', (10, 8, 166, 32), 'gill', RED)
    p.words('Lie down. Look at the ceiling.\nThink of a biscuit.', (10, 36, 166, 74), 'garamond', INK, 16)
    p.words('one arm, one cup, two biscuits', (10, 78, 166, 98), 'garamond', INK, 14)
    p.words('three if you faint', (30, 102, 146, 122), 'hand', (30, 50, 110), 15)


@picture('cs_tinlid', 144, 144)
def _(p):
    p.cloudy((150, 30, 40), .1, 22)
    p.d.ellipse([8, 8, 136, 136], outline=(236, 206, 120), width=3)
    p.words("Tolliver's", (18, 34, 126, 72), 'script', (250, 230, 170))
    p.words('RICH TEA', (30, 80, 114, 104), 'gill', (250, 230, 170))


@picture('cs_ceilinga', 300, 100)
def _(p):
    """On the ceiling over the donors' chair, where it is read most."""
    p.cloudy((240, 240, 234), .04, 23)
    p.words('YOU ARE DOING THIS', (12, 6, 288, 40), 'gill', RED)
    p.words('VERY WELL.', (60, 40, 240, 70), 'gill', RED)
    p.words('so is the ceiling', (70, 72, 230, 94), 'hand', INK, 18)


@picture('cs_lines', 256, 160)
def _(p):
    """The key to the lines on the floor."""
    p.cloudy((240, 240, 232), .05, 24)
    p.border(4, HEALTH, 2)
    for i, (c, t) in enumerate((((196, 44, 40), 'casualty'), ((40, 96, 170), 'X-ray (stops at the wall: knock)'), ((226, 184, 40), 'tea'))):
        y = 26+i*44
        p.d.rectangle([14, y, 58, y+14], fill=c)
        p.words(t, (68, y-10, 246, y+24), 'gill', INK, 18, 'left')


@picture('cs_courier', 200, 260)
def _(p):
    p.cloudy((226, 218, 196), .08, 25)
    p.words('The Kingsmere Courier', (6, 4, 194, 28), 'old', INK)
    p.d.line([(6, 32), (194, 32)], fill=INK, width=2)
    p.words('WARD SIX\nSTAYS', (8, 36, 192, 98), 'slab', INK)
    p.d.rectangle([20, 104, 180, 176], fill=(150, 144, 134))
    for i in range(4):
        x = 44+i*36
        p.d.rounded_rectangle([x-12, 130, x+12, 176], 5, fill=(214, 210, 200) if i % 2 else (70, 72, 80))
        p.d.ellipse([x-8, 112, x+8, 132], fill=(190, 178, 164))
    p.lines((8, 184, 96, 252), 9, (90, 84, 74), 1)
    p.lines((104, 184, 192, 252), 9, (90, 84, 74), 1)
