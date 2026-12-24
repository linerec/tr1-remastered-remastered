"""Printed matter of Mere Records: thirty-one sleeves of bands that never were, each in the manner of its year (paint_b_shop.py: the rest).

A sleeve is drawn at twice its size and brought down; wear gives the second-hand ones the ring of their record."""
import math
from random import Random

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

from room_paint import Pen, arr, cloud, font, mixc, picture

SLEEVES = []
B = 400                                                       # a sleeve while it is drawn
WHITE, BLACK = (244, 242, 236), (16, 15, 17)


def sleeve(band, title, year, wear=.0):
    """Picture 'lp0', 'lp1' .. in the order written here; the five of the listening post are looked at from near."""
    def keep(f):
        n, side = f'lp{len(SLEEVES)}', 240 if len(SLEEVES) < 5 else 152
        SLEEVES.append((n, band, title, year, f, wear))

        @picture(n, side, side)
        def _(p):
            p.take(big(n).resize((side, side), Image.LANCZOS))
        return f
    return keep


def big(n):
    """The sleeve at 400 x 400."""
    _, band, title, year, f, wear = next(q for q in SLEEVES if q[0] == n)
    p = Pen(B, B, (128, 128, 128), sum(map(ord, band)))
    f(p)
    im = p.im.convert('RGB')
    if wear:
        g = np.random.default_rng(len(band)*7+year)
        y, x = np.mgrid[0:B, 0:B]
        d = np.hypot(x-B/2, y-B/2)
        ring = np.exp(-((d-B*.455)/3.2)**2)*wear*(.35+.9*cloud(B, B, g))
        e = np.minimum(np.minimum(x, B-1-x), np.minimum(y, B-1-y))
        ring = np.clip(ring+np.exp(-e/2.4)*wear*1.1*cloud(B, B, g, 9)+np.exp(-e/14.)*wear*.18, 0, .8)[..., None]
        a = np.asarray(im, np.float32)
        a = a*(1-ring)+np.array([214, 204, 184], np.float32)*ring
        im = arr(a*(1-.10*wear)+np.array([190, 168, 120], np.float32)*.10*wear)
    return im


def grad(w, h, *stops):
    """From top to bottom through colours."""
    t = np.linspace(0, len(stops)-1, h)
    i = np.minimum(t.astype(int), len(stops)-2)
    c = np.array(stops, np.float32)
    f = (t-i)[:, None]
    return np.repeat((c[i]*(1-f)+c[i+1]*f)[:, None], w, 1)


def halftone(im, cell, ink, paper, turn=.5):
    """A grey picture as dots of one ink."""
    a = np.asarray(im.convert('L'), np.float32)/255
    h, w = a.shape
    y, x = np.mgrid[0:h, 0:w]
    u, v = (x*math.cos(turn)+y*math.sin(turn))/cell, (y*math.cos(turn)-x*math.sin(turn))/cell
    s = (np.cos(math.tau*u)+np.cos(math.tau*v))/4+.5
    k = np.clip((s-a)*5+.5, 0, 1)[..., None]
    return arr(np.array(paper, np.float32)*(1-k)+np.array(ink, np.float32)*k)


def grain(p, much=14, seed=1):
    g = np.random.default_rng(seed)
    a = np.asarray(p.im, np.float32)
    p.take(arr(a+g.normal(0, much, (*a.shape[:2], 1))))
    return p


def glow(p, shapes, colour, soft):
    im = Image.new('RGB', p.im.size)
    d = ImageDraw.Draw(im)
    for kind, xy, *w in shapes:
        if kind == 'line':
            d.line(xy, fill=colour, width=w[0], joint='curve')
        else:
            getattr(d, kind)(xy, fill=colour)
    p.take(ImageChops.screen(p.im, im.filter(ImageFilter.GaussianBlur(soft))))
    return p


def star(d, x, y, r, n, fill, inner=.45, turn=-90):
    d.polygon([(x+(r if i % 2 == 0 else r*inner)*math.cos(math.radians(turn+i*180/n)), y+(r if i % 2 == 0 else r*inner)*math.sin(math.radians(turn+i*180/n))) for i in range(2*n)], fill=fill)


def slip(p, text, x, y, w, h, face, ink, back, turn):
    """A strip of paper stuck on askew."""
    t = Pen(w, h, back)
    t.words(text, (6, 3, w-6, h-3), face, ink)
    q = t.im.convert('RGBA').rotate(turn, expand=True, resample=Image.BICUBIC)
    p.im.paste(q, (int(x), int(y)), q)


# ---------------------------------------------------------------------------------------------------- the five one can listen to
@sleeve('SLUICE', 'Undertow', 1997)
def _(p):
    """Jungle: water as lines, green as a tide gauge at night."""
    y, x = np.mgrid[0:B, 0:B].astype(np.float32)
    u, v = (x-B*.5)/B, (y-B*.44)/B
    r = np.hypot(u, v*1.2)
    f = v*34+3.4*np.exp(-(r/.24)**2)*np.sin(r*26)+1.1*np.sin(u*7+v*5)
    line = np.exp(-((f-np.round(f))/.13)**2)
    c = np.array([18, 240, 150], np.float32)*(1-.55*np.clip(r*1.5, 0, 1))[..., None]+np.array([0, 60, 90], np.float32)*np.clip(r*1.6, 0, 1)[..., None]
    p.take(arr(np.array([8, 9, 12], np.float32)*(1-line[..., None])+c*line[..., None]))
    p.d.rectangle([0, 330, B, B], fill=(8, 9, 12))
    p.words('sluice', (22, 338, 176, 388), 'BAUHS93.TTF', (230, 250, 240), align='left')
    p.words('undertow\nhigh water mix / low water mix', (190, 346, 384, 384), 'OCRAEXT.TTF', (18, 220, 140), align='right')


@sleeve('THE HALYARDS', 'Sunday League', 1996)
def _(p):
    """A guitar band: terraces, a goal of coats, an orange sky; the ball is the sun."""
    p.take(arr(grad(B, B, (250, 132, 40), (255, 190, 80), (255, 226, 150))))
    d, blue = p.d, (22, 44, 92)
    cx, cy = 288, 140
    d.ellipse([cx-42, cy-42, cx+42, cy+42], fill=(255, 246, 214))
    for i in range(5):
        a = math.tau*i/5-1.57
        d.polygon([(cx+30*math.cos(a)+9*math.cos(a+t), cy+30*math.sin(a)+9*math.sin(a+t)) for t in np.linspace(0, math.tau, 6)[:-1]], fill=blue)
    d.polygon([(cx+11*math.cos(t), cy+11*math.sin(t)) for t in np.linspace(-1.57, 4.71, 6)[:-1]], fill=blue)
    for i in range(9):
        x = i*48-10
        d.rectangle([x, 226, x+47, 310], fill=blue)
        d.polygon([(x-2, 228), (x+24, 206), (x+49, 228)], fill=blue)
        d.rectangle([x+32, 192, x+42, 226], fill=blue)
        for a, b in ((8, 240), (28, 240), (8, 270)):
            d.rectangle([x+a, b, x+a+11, b+16], fill=(255, 200, 90) if (i*3+a+b) % 4 else (60, 84, 130))
        d.rectangle([x+28, 268, x+38, 296], fill=(200, 60, 40) if i % 3 else (90, 150, 120))
    d.rectangle([0, 296, B, B], fill=(46, 104, 62))
    d.polygon([(0, 360), (B, 330), (B, 336), (0, 367)], fill=(240, 240, 226))
    for x in (92, 286):
        d.ellipse([x-22, 318, x+22, 338], fill=blue)
    p.words('THE HALYARDS', (16, 14, 384, 74), 'GILSANUB.TTF', WHITE)
    p.words('SUNDAY LEAGUE', (18, 74, 214, 98), 'gill', blue, align='left')


@sleeve("STRAKER'S YARD SILVER BAND", 'Launch Day', 1971, wear=.55)
def _(p):
    maroon, gold = (92, 18, 26), (222, 178, 86)
    p.d.rectangle([0, 0, B, B], fill=maroon)
    d = p.d
    for i in range(48):
        a = math.tau*i/48
        d.polygon([(200, 206), (200+420*math.cos(a), 206+420*math.sin(a)), (200+420*math.cos(a+.065), 206+420*math.sin(a+.065))], fill=(112, 28, 34))
    d.ellipse([112, 96, 288, 272], fill=gold)                 # a ship on the slip that is a tuba
    d.ellipse([132, 114, 268, 250], fill=(150, 100, 40))
    d.ellipse([160, 142, 240, 222], fill=(60, 20, 16))
    d.polygon([(168, 250), (232, 250), (218, 300), (182, 300)], fill=gold)
    for x in (174, 194, 214):
        d.rectangle([x, 286, x+13, 322], fill=gold)
        d.ellipse([x-2, 280, x+15, 290], fill=(250, 226, 160))
    d.polygon([(70, 306), (330, 306), (296, 344), (104, 344)], fill=(24, 20, 24))
    d.line([(70, 306), (330, 306)], fill=gold, width=4)
    d.arc([112, 96, 288, 272], 200, 290, fill=(255, 240, 190), width=5)
    p.words("STRAKER'S YARD SILVER BAND", (18, 16, 382, 48), 'bodoni', gold)
    p.words('LAUNCH DAY', (70, 50, 330, 84), 'caps', (246, 234, 206))
    p.words('conducted by Harold Crimp   recorded on the slip, wind permitting', (24, 356, 376, 382), 'garamond', gold)


@sleeve('RONNIE VALE', 'Moon over the Mere', 1958, wear=.7)
def _(p):
    p.take(arr(grad(B, B, (10, 18, 54), (20, 42, 96), (46, 84, 140))*(.9+.2*cloud(B, B, np.random.default_rng(4))[..., None])))
    d = p.d
    d.ellipse([170, 66, 344, 240], fill=(250, 232, 178))
    for x, y, r in ((214, 130, 20), (274, 104, 12), (290, 176, 24), (230, 190, 10)):
        d.ellipse([x-r, y-r, x+r, y+r], fill=(238, 214, 152))
    d.rectangle([0, 300, B, B], fill=(8, 14, 40))
    for i in range(16):
        w = 74-i*3+p.r.uniform(-8, 8)
        d.line([(257-w, 306+i*6), (257+w, 306+i*6)], fill=(214, 190, 130) if i % 2 else (120, 124, 130), width=2)
    k = (6, 8, 20)                                            # the man: a hat, a lapel, a lamp post
    d.rectangle([72, 70, 79, 340], fill=k)
    d.polygon([(62, 70), (89, 70), (83, 40), (68, 40)], fill=(255, 226, 140))
    d.ellipse([120, 148, 166, 206], fill=k)
    d.polygon([(100, 160), (184, 152), (180, 144), (166, 142), (160, 114), (124, 118), (120, 148), (102, 152)], fill=k)
    d.polygon([(128, 200), (162, 200), (196, 232), (202, 340), (92, 340), (98, 230)], fill=k)
    d.line([(164, 190), (182, 186)], fill=WHITE, width=3)
    p.words('Ronnie Vale', (18, 246, 316, 322), 'BRUSHSCI.TTF', (255, 120, 110), shade=(8, 14, 40))
    p.words('MOON OVER THE MERE', (130, 14, 388, 42), 'BROADW.TTF', WHITE)
    p.words('with the Palais Strings', (196, 42, 388, 62), 'italic', (200, 206, 226), align='right')
    p.words('MONO', (346, 372, 388, 390), 'gill', (200, 206, 226))


@sleeve('SELECTOR BARNABY', 'Estate Dub', 1976, wear=.5)
def _(p):
    d = p.d
    for i, c in enumerate(((30, 104, 58), (236, 180, 40), (186, 38, 32))):
        d.rectangle([0, i*92, B, i*92+92], fill=c)
    d.rectangle([0, 268, B, B], fill=(26, 22, 20))
    for x, h in ((14, 150), (74, 196), (286, 176), (346, 128)):       # blocks of flats that are loudspeakers
        d.rectangle([x, 276-h, x+46, 276], fill=(26, 22, 20))
        for j in range(int(h/16)-1):
            for i in range(3):
                d.rectangle([x+5+i*14, 284-h+j*16, x+13+i*14, 291-h+j*16], fill=(250, 214, 110) if p.r.random() < .5 else (74, 62, 50))
    for cy in (118, 214):
        d.rectangle([146, cy-50, 254, cy+46], fill=(58, 36, 24), outline=(16, 12, 10), width=4)
        d.ellipse([160, cy-42, 240, cy+38], fill=(20, 18, 18), outline=(150, 140, 120), width=4)
        d.ellipse([182, cy-20, 218, cy+16], fill=(60, 54, 50))
        d.ellipse([190, cy-16, 206, cy-6], fill=(150, 140, 130))
    p.words('ESTATE DUB', (16, 284, 384, 346), 'STENCIL.TTF', (236, 180, 40))
    p.words('SELECTOR BARNABY  meets the caretaker', (18, 350, 382, 376), 'gill', WHITE)
    p.words('PLAY IT LOUD, FLAT 14 IS OUT', (18, 376, 382, 392), 'gillr', (160, 150, 130))


# ---------------------------------------------------------------------------------------------------- everybody else
@sleeve('TELEPHONE EXCHANGE', 'Engaged', 1981)
def _(p):
    p.d.rectangle([0, 0, B, B], fill=(232, 228, 218))
    for i in range(9):
        for j in range(9):
            x, y = 40+i*40, 110+j*32
            if (i, j) == (6, 4):
                p.d.ellipse([x-13, y-13, x+13, y+13], outline=(214, 40, 30), width=4)
            else:
                p.d.ellipse([x-11, y-11, x+11, y+11], fill=(22, 22, 24))
    p.words('Telephone\nExchange', (20, 16, 220, 84), 'ariblk.ttf', (22, 22, 24), align='left')
    p.words('Engaged', (250, 56, 384, 84), 'plain', (214, 40, 30), align='right')


@sleeve('THE DIVOTS', 'Keep Off The Grass', 1977, wear=.5)
def _(p):
    p.d.rectangle([0, 0, B, B], fill=(252, 236, 30))
    p.d.polygon([(0, 250), (400, 170), (400, 400), (0, 400)], fill=(238, 40, 130))
    r, y = p.r, 14
    for word, size in (('KEEP', 74), ('OFF', 74), ('THE', 60), ('GRASS', 78)):
        x = 16+r.uniform(0, 40)
        for c in word:                                        # out of four newspapers
            f = r.choice(('ariblk.ttf', 'timesbd.ttf', 'ROCKEB.TTF', 'impact.ttf', 'COOPBL.TTF', 'courbd.ttf', 'BOD_B.TTF'))
            back, ink = r.choice(((WHITE, BLACK), (BLACK, WHITE), ((230, 226, 206), (160, 20, 20)), (WHITE, (20, 40, 110))))
            slip(p, c, x, y+r.uniform(-5, 5), int(size*.8), size, f, ink, back, r.uniform(-12, 12))
            x += size*.82
        y += size*.98
    slip(p, 'THE DIVOTS', 146, 334, 236, 44, 'type', WHITE, BLACK, 4)


@sleeve('COLONEL PUMICE', 'The Tortoise Variations', 1973, wear=.6)
def _(p):
    p.take(arr(grad(B, B, (40, 20, 70), (190, 80, 90), (250, 190, 120), (120, 160, 150))*(.88+.24*cloud(B, B, np.random.default_rng(9))[..., None])))
    d = p.d
    d.ellipse([256, 60, 372, 176], fill=(255, 220, 160))
    d.ellipse([272, 54, 384, 166], fill=(206, 120, 110))
    for x, y, s in ((120, 236, 1.), (290, 306, .62), (270, 200, .34)):        # tortoises that carry hills, in no hurry
        d.polygon([(x-90*s, y), (x+90*s, y), (x+40*s, y+58*s), (x+10*s, y+84*s), (x-46*s, y+50*s)], fill=(88, 66, 60))
        d.rectangle([x-10*s, y-122*s, x+10*s, y-70*s], fill=(230, 214, 190))
        d.polygon([(x-15*s, y-120*s), (x, y-150*s), (x+15*s, y-120*s)], fill=(150, 40, 40))
        d.pieslice([x-86*s, y-78*s, x+86*s, y+78*s], 180, 360, fill=(70, 110, 74))
        for i in range(5):
            a = math.pi+math.pi*(i+.5)/5
            d.ellipse([x+56*s*math.cos(a)-15*s, y+50*s*math.sin(a)-13*s, x+56*s*math.cos(a)+15*s, y+50*s*math.sin(a)+13*s], fill=(120, 150, 84), outline=(40, 62, 44))
        d.ellipse([x+76*s, y-34*s, x+122*s, y+4*s], fill=(130, 140, 90))
        d.ellipse([x+104*s, y-25*s, x+110*s, y-19*s], fill=BLACK)
    p.words('Colonel Pumice', (12, 10, 330, 66), 'RAVIE.TTF', (255, 232, 170), shade=(60, 20, 50))
    p.words('THE TORTOISE VARIATIONS', (20, 364, 380, 392), 'HARNGTON.TTF', (255, 240, 210))


@sleeve('MARGARET & THE TIDE TABLES', 'High Water 11.42', 1986)
def _(p):
    im = Image.new('L', (B, B), 235)
    d = ImageDraw.Draw(im)
    r = p.r
    for i in range(46):                                       # flowers, badly copied
        x, y, s = r.uniform(-10, 410), r.uniform(120, 410), r.uniform(22, 46)
        for k in range(6):
            a = math.tau*k/6+i
            d.ellipse([x+s*.6*math.cos(a)-s*.45, y+s*.6*math.sin(a)-s*.45, x+s*.6*math.cos(a)+s*.45, y+s*.6*math.sin(a)+s*.45], fill=r.randrange(110, 240), outline=60, width=2)
        d.ellipse([x-s*.3, y-s*.3, x+s*.3, y+s*.3], fill=40)
    p.take(halftone(im.filter(ImageFilter.GaussianBlur(1.4)), 5, (214, 70, 120), (246, 232, 214)))
    p.d.rectangle([0, 0, B, 104], fill=(96, 176, 170))
    p.words('MARGARET & THE TIDE TABLES', (16, 14, 384, 52), 'gill', (246, 232, 214), align='left')
    p.words('high water 11.42', (16, 56, 250, 92), 'LTYPEB.TTF', (246, 232, 214), align='left')


@sleeve('KEV', 'KEV 001', 1992)
def _(p):
    """A plain brown bag with a stamp on it. The shop has sold two hundred."""
    p.cloudy((176, 136, 90), .16, 3)
    grain(p, 8)
    d = p.d
    d.ellipse([128, 128, 272, 272], fill=(20, 20, 22))
    for r in range(52, 72, 4):
        d.ellipse([200-r, 200-r, 200+r, 200+r], outline=(40, 40, 44))
    d.ellipse([150, 150, 250, 250], fill=(240, 238, 230))
    d.ellipse([195, 195, 205, 205], fill=(30, 30, 32))
    t = Image.new('RGBA', (220, 90))
    q = ImageDraw.Draw(t)
    q.rounded_rectangle([4, 4, 215, 85], 10, outline=(170, 30, 40, 220), width=6)
    q.text((18, 6), 'KEV', font=font('ariblk.ttf', 50), fill=(170, 30, 40, 220))
    q.text((146, 28), '001', font=font('type', 32), fill=(170, 30, 40, 220))
    t = t.rotate(9, expand=True, resample=Image.BICUBIC)
    p.im.paste(t, (170, 8), t)
    p.words('does what it says', (24, 352, 220, 384), 'hand', (40, 40, 90), align='left')


@sleeve('BIG DENISE & THE MANAGEMENT', "You'll Have Had Your Tea", 1974, wear=.5)
def _(p):
    p.d.rectangle([0, 0, B, B], fill=(244, 222, 180))
    cs = [(92, 36, 26), (200, 84, 30), (238, 150, 40), (250, 204, 110), (120, 60, 40)]
    for i, r in enumerate(range(330, 60, -27)):
        p.d.ellipse([290-r, 300-r, 290+r, 300+r], fill=cs[i % 5])
    d = p.d
    d.ellipse([214, 224, 366, 376], fill=(244, 222, 180))
    d.arc([322, 278, 364, 330], 250, 110, fill=cs[0], width=9)
    d.ellipse([236, 262, 340, 346], fill=cs[0])               # the cup from above
    d.ellipse([246, 270, 330, 338], fill=(190, 110, 56))
    p.words('BIG\nDENISE', (14, 10, 236, 142), 'COOPBL.TTF', WHITE, shade=(92, 36, 26), align='left')
    p.words('& THE MANAGEMENT', (16, 142, 230, 168), 'BRITANIC.TTF', WHITE, align='left')
    p.words("you'll have had your tea", (14, 368, 214, 392), 'COOPBL.TTF', WHITE, align='left')


@sleeve('REV. BLOW', 'Music for Brass and Fog Horn', 1964, wear=.6)
def _(p):
    im = Image.new('L', (B, B), 250)
    d = ImageDraw.Draw(im)
    for i in range(8):
        d.line([(0, 290+i*14), (400, 270+i*14)], fill=170, width=3)
    d.polygon([(150, 400), (180, 200), (262, 200), (300, 400)], fill=40)
    d.polygon([(170, 200), (330, 70), (400, 200), (262, 276)], fill=90)
    d.ellipse([316, 56, 412, 216], fill=20)
    d.ellipse([336, 84, 398, 188], fill=150)
    p.take(halftone(im.filter(ImageFilter.GaussianBlur(3)), 7, (18, 62, 150), (240, 236, 222), .78))
    p.d.rectangle([0, 0, 106, B], fill=(226, 92, 34))
    t = Pen(380, 90, (226, 92, 34))
    t.words('REV. BLOW', (6, 6, 374, 84), 'FRAHV.TTF', (240, 236, 222), align='left')
    p.im.paste(t.im.rotate(90, expand=True), (8, 10))
    p.words('music for\nbrass and\nfog horn', (118, 10, 292, 104), 'FRADM.TTF', BLACK, align='left')
    p.words('1583', (344, 368, 390, 390), 'FRADM.TTF', BLACK)


@sleeve('DISCO DOCKERS', 'Load It Up', 1978, wear=.3)
def _(p):
    p.take(arr(grad(B, B, (30, 6, 60), (120, 16, 130), (240, 60, 140))))
    d = p.d
    for i in range(26):
        a = math.tau*i/26
        d.polygon([(200, 210), (200+400*math.cos(a), 210+400*math.sin(a)), (200+400*math.cos(a+.07), 210+400*math.sin(a+.07))], fill=(150, 40, 150))
    d.line([(200, 0), (200, 96)], fill=(20, 10, 30), width=7)
    d.arc([184, 78, 216, 116], 300, 200, fill=(20, 10, 30), width=7)
    for j in range(-10, 10):                                  # the ball, tile by tile
        y0 = 210+j*10.6
        w = math.sqrt(max(0, 106**2-(j*10.6+5)**2))
        for i in range(17):
            a, b = math.sin(math.pi*(i/17-.5)), math.sin(math.pi*((i+.86)/17-.5))
            v = p.r.random()
            c = (255, 250, 255) if v > .86 else mixc((70, 30, 110), (240, 150, 230), .5*(a+1)*v+.3*v)
            d.rectangle([200+a*w, y0, 200+b*w, y0+9], fill=c)
    for x, y, r in ((156, 160, 26), (250, 236, 18), (214, 128, 14)):
        star(p.d, x, y, r, 4, (255, 255, 255), .12)
    p.words('DISCO DOCKERS', (14, 326, 386, 368), 'BAUHS93.TTF', (255, 230, 90), shade=(60, 0, 60))
    p.words('LOAD IT UP', (110, 370, 290, 394), 'BAUHS93.TTF', WHITE)


@sleeve('NATIONAL INTEREST', 'Rates', 1983)
def _(p):
    p.take(arr(grad(B, B, (14, 14, 40), (60, 24, 110), (240, 90, 130), (255, 190, 130))))
    d = p.d
    for i in range(18):
        y = 268+(i/17)**2*132
        d.line([(0, y), (B, y)], fill=(90, 240, 240), width=2)
    for i in range(-12, 13):
        d.line([(200+i*14, 268), (200+i*70, 400)], fill=(90, 240, 240), width=2)
    for i in range(49):                                       # chrome
        t = i/48
        w = t*122
        c = mixc((250, 252, 255), (70, 90, 150), t*2) if t < .5 else mixc((40, 30, 40), (240, 190, 150), (t-.5)*2)
        d.rectangle([200-w, 96+t*168, 200+w, 100+t*168], fill=c)
    d.polygon([(200, 146), (282, 256), (118, 256)], fill=(24, 18, 58))
    p.words('%', (160, 184, 240, 252), 'ariblk.ttf', (90, 240, 240))
    p.words('NATIONAL INTEREST', (14, 14, 386, 52), 'AGENCYB.TTF', WHITE)
    p.words('R A T E S', (130, 50, 270, 70), 'AGENCYR.TTF', (90, 240, 240))


@sleeve('WINTER TIMETABLE', 'Platform', 1991)
def _(p):
    g = np.random.default_rng(12)
    a = np.stack([cloud(B, B, g, 3, 3) for _ in range(3)], 2)
    y, x = np.mgrid[0:B, 0:B]/B
    s = np.sin(a[..., 0]*14+x*4)[..., None]*.5+.5
    c = np.array([232, 40, 90], np.float32)*s+np.array([250, 170, 150], np.float32)*(1-s)
    c = c*(1-a[..., 1:2]*.5)+np.array([120, 20, 90], np.float32)*a[..., 1:2]*.5
    p.take(arr(c).filter(ImageFilter.GaussianBlur(9)))
    t = p.im.copy()
    d = ImageDraw.Draw(t)
    for i in range(5):
        d.line([(60+i*70, 60), (120+i*52, 400)], fill=(255, 230, 220), width=8)
    p.take(Image.blend(p.im, t.filter(ImageFilter.GaussianBlur(14)), .7))
    p.words('winter timetable', (90, 180, 310, 214), 'GOTHIC.TTF', (255, 232, 232))


@sleeve('THE MERE LIGHT ORCHESTRA', 'Hits for Hostesses Vol. 9', 1966, wear=.6)
def _(p):
    d = p.d
    d.rectangle([0, 0, B, B], fill=(16, 146, 150))
    for i in range(10):
        for j in range(10):
            if (i+j) % 2:
                d.polygon([(i*40+20, j*40), (i*40+40, j*40+20), (i*40+20, j*40+40), (i*40, j*40+20)], fill=(30, 162, 164))
    d.polygon([(56, 170), (190, 170), (123, 262)], fill=(250, 246, 230))
    d.polygon([(74, 184), (172, 184), (123, 252)], fill=(240, 90, 100))
    d.rectangle([119, 260, 127, 336], fill=(250, 246, 230))
    d.ellipse([82, 328, 164, 346], fill=(250, 246, 230))
    d.line([(130, 196), (188, 128)], fill=(70, 40, 20), width=4)
    d.ellipse([146, 162, 172, 188], fill=(90, 130, 40))
    for i in range(7):
        a = -90+(i-3)*22
        d.polygon([(281, 204), (301, 204), (291+92*math.cos(math.radians(a)), 214+92*math.sin(math.radians(a)))], fill=(40, 110, 60) if i % 2 else (60, 140, 70))
    d.ellipse([236, 196, 346, 344], fill=(236, 170, 40))      # a pineapple that hides nothing
    m = Image.new('L', (B, B), 0)
    ImageDraw.Draw(m).ellipse([238, 198, 344, 342], fill=255)
    q = Image.new('RGB', (B, B), (236, 170, 40))
    e = ImageDraw.Draw(q)
    for i in range(-8, 14):
        e.line([(236+i*18, 196), (330+i*18, 344)], fill=(170, 100, 20), width=3)
        e.line([(346-i*18, 196), (252-i*18, 344)], fill=(170, 100, 20), width=3)
    p.im.paste(q, (0, 0), m)
    d.rectangle([0, 0, B, 96], fill=(250, 246, 230))
    p.words('HITS FOR HOSTESSES', (12, 8, 388, 58), 'FTLTLT.TTF', (226, 60, 80))
    p.words('THE MERE LIGHT ORCHESTRA   VOL. 9', (12, 60, 388, 90), 'gill', (16, 146, 150))
    p.words('STEREO  can also be played while hoovering', (40, 366, 360, 390), 'GILBI___.TTF', (250, 246, 230))


@sleeve('TRANSPORT FOR NOBODY', 'Night Bus', 1995)
def _(p):
    g = np.random.default_rng(3)
    p.take(arr(np.array([30, 22, 26], np.float32)*(.6+.8*cloud(B, B, g)[..., None])))
    glow(p, [('ellipse', [x-r, y-r, x+r, y+r]) for x, y, r in ((60, 120, 26), (150, 104, 18), (226, 128, 32), (330, 96, 22), (372, 150, 14))], (250, 130, 20), 9)
    glow(p, [('line', [(0, 250), (400, 214)], 12), ('line', [(0, 268), (400, 240)], 5)], (220, 40, 20), 6)
    d = p.d
    r = p.r
    for i in range(120):
        x, y = r.uniform(18, 382), r.uniform(56, 296)
        d.line([(x, y), (x-2, y+r.uniform(3, 12))], fill=(150, 100, 60))
    d.ellipse([256, 170, 320, 250], fill=(12, 10, 12))        # someone asleep against the glass
    d.polygon([(230, 300), (242, 254), (300, 238), (356, 260), (380, 300)], fill=(12, 10, 12))
    d.rectangle([0, 0, B, 54], fill=(10, 9, 10))
    d.rectangle([0, 300, B, B], fill=(10, 9, 10))
    for x in (0, 186, 382):
        d.rectangle([x, 50, x+18, 304], fill=(10, 9, 10))
    p.words('transport for nobody', (22, 318, 330, 350), 'GOTHICB.TTF', (240, 150, 60), align='left')
    p.words('night bus', (22, 352, 200, 380), 'GOTHIC.TTF', (190, 180, 170), align='left')


@sleeve('BARRY OXIDE', 'Rust', 1980, wear=.4)
def _(p):
    p.take(arr(np.array([44, 10, 8], np.float32)*(.3+1.5*cloud(B, B, np.random.default_rng(8))[..., None])))
    flames = []
    r = p.r
    for i in range(26):
        x = r.uniform(70, 330)
        h = r.uniform(80, 200)*(1-abs(x-200)/220)
        flames.append(('polygon', [(x-20, 330), (x+20, 330), (x+r.uniform(-14, 14), 330-h)]))
    glow(p, flames, (255, 90, 10), 8)
    glow(p, [(k, [(x, y+36) for x, y in xy]) for k, xy in flames[::2]], (255, 220, 90), 5)
    d = p.d
    for c, o in (((20, 10, 10), 4), ((196, 204, 214), 0)):    # an anchor, for lack of a dragon
        d.line([(200+o, 150+o), (200+o, 330+o)], fill=c, width=18)
        d.line([(144+o, 190+o), (256+o, 190+o)], fill=c, width=14)
        d.arc([112+o, 200+o, 288+o, 346+o], 10, 170, fill=c, width=18)
        d.polygon([(98+o, 296+o), (128+o, 246+o), (146+o, 300+o)], fill=c)
        d.polygon([(302+o, 296+o), (272+o, 246+o), (254+o, 300+o)], fill=c)
        d.ellipse([178+o, 112+o, 222+o, 156+o], outline=c, width=10)
    t = Pen(376, 100, (0, 0, 0))
    t.words('BARRY OXIDE', (6, 6, 370, 94), 'MAGNETOB.TTF', (255, 255, 255))
    m = np.asarray(t.im.convert('L'), np.float32)[..., None]/255
    fat = np.asarray(t.im.convert('L').filter(ImageFilter.MaxFilter(11)), np.float32)[..., None]/255
    ch = grad(376, 100, (255, 255, 255), (250, 252, 255), (206, 216, 232), (120, 126, 146), (250, 206, 150), (255, 244, 220))
    a = np.asarray(p.im, np.float32).copy()
    a[6:106, 12:388] = a[6:106, 12:388]*(1-fat)
    a[6:106, 12:388] = a[6:106, 12:388]*(1-m)+ch*m
    p.take(arr(a))
    p.words('R U S T', (130, 354, 270, 392), 'CASTELAR.TTF', (240, 120, 40))


@sleeve('VARIOUS TRAWLERMEN', 'Songs of the Herring Fleet', 1959, wear=.6)
def _(p):
    paper, ink = (236, 226, 202), (26, 30, 38)
    d = p.d
    d.rectangle([0, 0, B, B], fill=paper)
    d.rectangle([18, 74, 382, 330], fill=ink)
    r = p.r
    for i in range(60):                                       # a linocut: the cuts show
        x, y = r.uniform(18, 368), r.uniform(78, 326)
        d.line([(x, y), (x+r.uniform(5, 14), y+r.uniform(-2, 2))], fill=mixc(ink, paper, .5), width=1)
    for j in range(5):
        for i in range(5):
            x, y = 56+i*72+(j % 2)*24-10, 104+j*49
            c = (206, 54, 34) if (i, j) == (3, 2) else paper
            d.ellipse([x-26, y-11, x+22, y+11], fill=c)
            d.polygon([(x+16, y), (x+36, y-12), (x+36, y+12)], fill=c)
            d.ellipse([x-19, y-5, x-13, y+1], fill=ink)
            for k in range(4):
                d.arc([x-12+k*8, y-8, x-2+k*8, y+8], 290, 70, fill=ink, width=2)
    p.words('SONGS OF THE HERRING FLEET', (18, 14, 382, 66), 'PERTIBD.TTF', ink)
    p.words('sung by men who would rather not have been asked', (18, 338, 382, 362), 'PERI____.TTF', (190, 50, 34))
    p.words('RECORDED ON DECK BY THE COUNTY LIBRARY', (18, 366, 382, 386), 'gillr', ink)


@sleeve('SOUND EFFECTS No. 14', 'Doors', 1970, wear=.4)
def _(p):
    d = p.d
    d.rectangle([0, 0, B, B], fill=(238, 234, 222))
    cs = [(200, 50, 40), (30, 90, 130), (236, 170, 40), (60, 120, 80), (110, 70, 50), (24, 24, 28), (180, 180, 170), (150, 90, 130)]
    for j in range(3):
        for i in range(7):
            x, y = 20+i*52, 84+j*94
            c = cs[(i*3+j*5) % 8]
            d.rectangle([x, y, x+42, y+84], fill=c)
            q = mixc(c, (0, 0, 0), .25)
            if (i, j) == (4, 1):                              # one of them is not shut
                d.rectangle([x, y, x+42, y+84], fill=(18, 16, 18))
                d.polygon([(x, y), (x+16, y+8), (x+16, y+80), (x, y+84)], fill=c)
                continue
            for a, b in ((8, 8), (24, 8), (8, 46), (24, 46)):
                d.rectangle([x+a, y+b, x+a+11, y+b+29], outline=q, width=2)
            d.ellipse([x+34, y+40, x+39, y+45], fill=(236, 220, 170))
    p.words('SOUND EFFECTS No. 14', (20, 14, 320, 44), 'plain', (24, 24, 28), align='left')
    p.words('Doors', (20, 42, 160, 80), 'plain', (200, 50, 40), align='left')
    p.words('incl. "Vestry", "Taxi", "Refrigerator (sad)"', (20, 368, 380, 392), 'light', (24, 24, 28), align='left')


@sleeve('TEST CARD ENSEMBLE', 'Music to Adjust Your Set By', 1972, wear=.3)
def _(p):
    d = p.d
    d.rectangle([0, 0, B, B], fill=(120, 124, 128))
    for i in range(0, B, 40):
        d.line([(i, 0), (i, B)], fill=(228, 228, 224), width=2)
        d.line([(0, i), (B, i)], fill=(228, 228, 224), width=2)
    d.ellipse([46, 46, 354, 354], fill=(228, 228, 224))
    for i, c in enumerate(((230, 220, 40), (40, 200, 210), (50, 180, 60), (200, 50, 170), (210, 40, 40), (40, 60, 190))):
        d.rectangle([74+i*42, 96, 116+i*42, 168], fill=c)
    for i in range(6):
        d.rectangle([74+i*42, 240, 116+i*42, 282], fill=(i*50, i*50, i*50))
    d.rectangle([74, 168, 326, 240], fill=(22, 22, 26))
    p.words('TEST CARD ENSEMBLE', (82, 172, 318, 206), 'gill', (240, 240, 230))
    p.words('Music to Adjust Your Set By', (82, 206, 318, 234), 'gillr', (230, 220, 40))
    x = 120
    for w in (12, 10, 8, 7, 6, 5, 4, 3):
        for k in range(2):
            d.rectangle([x, 292, x+w-1, 326], fill=(22, 22, 26))
            x += 2*w


@sleeve('HORSE', 'Horse', 1994)
def _(p):
    p.take(arr(grad(B, B, (150, 170, 160), (190, 186, 150), (110, 120, 70))*(.86+.3*cloud(B, B, np.random.default_rng(6))[..., None])))
    d = p.d                                                   # it is a cow
    brown, white = (70, 46, 34), (226, 220, 206)
    d.polygon([(96, 150), (290, 142), (312, 170), (308, 236), (286, 250), (288, 320), (268, 320), (262, 254), (156, 254), (150, 320), (130, 320), (124, 246), (98, 226)], fill=white)
    for x, y, a, b in ((130, 176, 34, 24), (206, 172, 40, 26), (274, 200, 26, 30), (170, 232, 26, 14)):
        d.ellipse([x-a, y-b, x+a, y+b], fill=brown)
    d.polygon([(104, 150), (84, 128), (50, 138), (34, 176), (44, 192), (74, 188), (98, 190)], fill=brown)
    d.polygon([(50, 138), (42, 122), (54, 128)], fill=white)
    d.polygon([(84, 128), (92, 112), (92, 130)], fill=white)
    d.ellipse([228, 246, 256, 268], fill=(226, 170, 160))
    d.line([(311, 170), (330, 240)], fill=brown, width=5)
    p.take(p.im.filter(ImageFilter.GaussianBlur(2.6)))
    grain(p, 22, 5)
    t = Pen(120, 60, (0, 0, 0))
    t.words('horse', (2, 2, 118, 58), 'LTYPEB.TTF', WHITE)
    m = t.im.convert('L').resize((380, 70))
    p.im.paste(Image.new('RGB', (380, 70), (240, 236, 226)), (10, 326), m)


@sleeve('THE UMBRELLAS', 'In Colour', 1967, wear=.5)
def _(p):
    y, x = np.mgrid[0:B, 0:B].astype(np.float32)
    u, v = x-200, y-176
    a, r = np.arctan2(v, u), np.hypot(u, v)
    k = (np.floor((a/math.tau*12+r/64+.35*np.sin(r/22))) % 6).astype(int)
    cs = np.array([(250, 60, 130), (255, 170, 30), (80, 40, 160), (30, 190, 170), (250, 230, 60), (220, 40, 40)], np.float32)
    p.take(arr(cs[k]))
    d = p.d
    d.pieslice([100, 96, 300, 296], 180, 360, fill=(30, 20, 60))
    for i in range(5):
        d.pieslice([100+i*40, 180, 140+i*40, 212], 180, 360, fill=tuple(int(q) for q in cs[(i*2) % 6]))
    d.rectangle([197, 190, 203, 300], fill=(30, 20, 60))
    d.arc([197, 284, 229, 316], 0, 180, fill=(30, 20, 60), width=6)
    p.words('The Umbrellas', (14, 14, 386, 90), 'SNAP____.TTF', (255, 250, 230), shade=(80, 40, 160))
    p.words('in COLOUR', (90, 330, 310, 388), 'SHOWG.TTF', (255, 250, 230), shade=(220, 40, 40))


@sleeve('PATIENCE WRENFIELD', 'Kitchen Songs', 1971, wear=.4)
def _(p):
    p.cloudy((236, 224, 196), .12, 2)
    g = np.random.default_rng(3)

    def wash(shape, xy, c, seed):                             # watercolour
        m = Image.new('L', (B, B), 0)
        getattr(ImageDraw.Draw(m), shape)(xy, fill=255)
        k = np.clip(np.asarray(m.filter(ImageFilter.GaussianBlur(1.2)), np.float32)/255*(.55+.6*cloud(B, B, g, 5+seed % 3)), 0, 1)
        a = np.asarray(p.im, np.float32)
        p.take(arr(a*(1-k[..., None])+np.array(c, np.float32)*k[..., None]))
    wash('polygon', [(30, 300), (370, 292), (392, 400), (10, 400)], (150, 176, 190), 1)
    wash('rectangle', [226, 84, 346, 230], (190, 214, 206), 2)
    for i in range(7):
        a = -90+(i-3)*17
        x, y = 140+90*math.cos(math.radians(a)), 188+90*math.sin(math.radians(a))
        p.d.line([(140, 190), (x, y+10)], fill=(90, 110, 70), width=2)
        wash('ellipse', [x-16, y-16, x+16, y+16], (206, 90, 80) if i % 2 else (230, 180, 90), i)
    wash('polygon', [(104, 178), (176, 178), (194, 250), (182, 318), (98, 318), (86, 250)], (70, 100, 150), 3)
    wash('ellipse', [214, 268, 272, 322], (206, 120, 60), 4)
    wash('ellipse', [262, 276, 312, 324], (214, 160, 60), 5)
    p.d.rectangle([226, 84, 346, 230], outline=(110, 90, 70), width=2)
    p.d.line([(286, 84), (286, 230)], fill=(110, 90, 70), width=2)
    p.words('Patience Wrenfield', (20, 8, 380, 66), 'FREESCPT.TTF', (90, 60, 50))
    p.words('Kitchen Songs', (206, 346, 388, 394), 'FREESCPT.TTF', (90, 60, 50))


@sleeve('BOROUGH COUNCIL', 'Planning Permission', 1988)
def _(p):
    d = p.d
    d.rectangle([0, 0, B, B], fill=(250, 206, 20))
    for i in range(-10, 12):
        d.polygon([(i*50, 0), (i*50+25, 0), (i*50-15, 40), (i*50-40, 40)], fill=BLACK)
        d.polygon([(i*50, 360), (i*50+25, 360), (i*50-15, 400), (i*50-40, 400)], fill=BLACK)
    for i in range(23):                                       # the chain of office, in the manner of the year
        t = i/22
        x, y = 60+280*t, 206+122*math.sin(math.pi*t)
        d.ellipse([x-12, y-9, x+12, y+9], outline=(150, 100, 10), width=6)
    star(d, 200, 332, 26, 8, (150, 100, 10), .6)
    p.words('BOROUGH\nCOUNCIL', (40, 46, 360, 196), 'HATTEN.TTF', BLACK)
    p.words('PLANNING\nPERMISSION', (122, 210, 278, 272), 'STENCIL.TTF', (190, 30, 24))


@sleeve('NOT BY THE ORIGINAL ARTISTS', 'Chart Party 14', 1975, wear=.6)
def _(p):
    d = p.d
    d.rectangle([0, 0, B, B], fill=(250, 130, 170))
    r = p.r
    for i in range(20):
        x, y, s = r.uniform(0, 400), r.uniform(110, 400), r.uniform(26, 54)
        c = r.choice([(255, 220, 60), (70, 170, 220), (240, 80, 50), (120, 200, 90), (250, 250, 250), (160, 80, 180)])
        d.line([(x, y+s), (200, 430)], fill=(250, 220, 230), width=2)
        d.ellipse([x-s*.85, y-s, x+s*.85, y+s], fill=c)
        d.ellipse([x-s*.5, y-s*.7, x-s*.2, y-s*.3], fill=mixc(c, (255, 255, 255), .7))
    d.rectangle([0, 0, B, 110], fill=(30, 60, 140))
    p.words('CHART PARTY', (12, 6, 316, 74), 'COOPBL.TTF', (255, 220, 60))
    p.words('14', (318, 6, 392, 74), 'COOPBL.TTF', WHITE)
    p.words('12 TOP TUNES * not by the original artists, nor by their friends', (12, 78, 388, 104), 'gill', WHITE)
    star(d, 330, 330, 62, 14, (255, 240, 60), .78)
    p.words('ONLY\n89p', (292, 302, 368, 358), 'FRAHV.TTF', (210, 30, 40))


@sleeve('LAGOON', '0 / 1', 1996)
def _(p):
    p.take(arr(grad(B, B, (206, 222, 228), (170, 198, 212), (222, 230, 226))))
    p.d.line([(0, 246), (B, 246)], fill=(110, 142, 164), width=2)
    p.d.rectangle([286, 234, 293, 246], fill=(60, 86, 112))
    p.words('lagoon   0/1', (24, 356, 190, 382), 'segoeuil.ttf', (80, 106, 128), align='left')


@sleeve('THE ANCHORAGE', 'Unhallowed', 1985)
def _(p):
    d = p.d
    d.rectangle([0, 0, B, B], fill=(12, 10, 14))
    c = (206, 200, 196)
    for r in (150, 144, 112):
        d.ellipse([200-r, 210-r, 200+r, 210+r], outline=c, width=2)
    for i in range(36):                                       # lace
        a = math.tau*i/36
        x, y = 200+128*math.cos(a), 210+128*math.sin(a)
        d.ellipse([x-10, y-10, x+10, y+10], outline=c)
        d.line([(200+112*math.cos(a), 210+112*math.sin(a)), (200+144*math.cos(a), 210+144*math.sin(a))], fill=c)
    red = (190, 20, 38)
    d.line([(200, 220), (196, 316)], fill=(50, 90, 56), width=6)
    d.polygon([(197, 288), (240, 266), (222, 296)], fill=(50, 90, 56))
    for k in range(5):                                        # a rose
        s = 58-k*11
        for i in range(5):
            a = math.tau*i/5+k*.6
            x, y = 200+s*.55*math.cos(a), 190+s*.55*math.sin(a)
            d.ellipse([x-s*.6, y-s*.6, x+s*.6, y+s*.6], fill=mixc(red, (0, 0, 0), .5-k*.1), outline=(60, 6, 14))
    p.words('The Anchorage', (22, 6, 378, 60), 'OLDENGL.TTF', c)
    p.words('U N H A L L O W E D', (90, 366, 310, 390), 'PERTILI.TTF', c)


@sleeve('RAY SPANNER', 'Pier Pressure', 1968, wear=.6)
def _(p):
    p.take(arr(grad(B, B, (30, 150, 220), (130, 210, 240), (250, 240, 200))))
    d = p.d
    d.rectangle([0, 296, B, B], fill=(16, 90, 130))
    for x in range(20, 400, 42):
        d.line([(x, 250), (x-8, 340)], fill=(90, 50, 40), width=5)
        d.line([(x, 250), (x+34, 330)], fill=(120, 70, 50), width=3)
    d.rectangle([0, 240, B, 254], fill=(200, 60, 50))         # the pier is a keyboard
    for i in range(25):
        d.rectangle([i*16, 206, i*16+15, 240], fill=(250, 248, 240), outline=(60, 60, 60))
    for i in range(25):
        if i % 7 not in (2, 6):
            d.rectangle([i*16+11, 206, i*16+20, 226], fill=(20, 20, 24))
    d.rectangle([140, 160, 260, 206], fill=(250, 240, 220))
    for i in range(4):
        d.rectangle([150+i*28, 172, 166+i*28, 206], fill=(60, 110, 150))
    d.pieslice([134, 100, 266, 222], 180, 360, fill=(240, 80, 90))
    d.line([(200, 102), (200, 74)], fill=(90, 50, 40), width=4)
    d.polygon([(200, 74), (232, 82), (200, 92)], fill=(250, 210, 40))
    p.words('PIER PRESSURE', (12, 6, 388, 68), 'JOKERMAN.TTF', (250, 230, 60), shade=(20, 60, 110))
    p.words('RAY SPANNER and his hammered organ', (20, 350, 380, 388), 'FORTE.TTF', WHITE)


@sleeve('MODEM', 'Handshake', 1997)
def _(p):
    d = p.d
    d.rectangle([0, 0, B, B], fill=(232, 232, 236))
    r = Random(5)
    for j in range(20):
        for i in range(25):
            v = r.random()
            if v < .42+.3*math.sin(i*.5+j*.7):
                c = (255, 80, 20) if r.random() < .22 else (30, 30, 200) if r.random() < .5 else (20, 20, 28)
                d.rectangle([i*16, 60+j*14, i*16+15, 60+j*14+(6 if v < .2 else 13)], fill=c)
    p.words('MODEM', (14, 10, 200, 54), 'bahnschrift.ttf', (20, 20, 28), align='left')
    p.words('handshake\n14 400', (270, 10, 388, 54), 'consolab.ttf', (30, 30, 200), align='right')
    p.words('+++ATH0', (14, 350, 170, 390), 'consolab.ttf', (20, 20, 28), align='left')


@sleeve("MRS OYELARAN'S SUNDAY BEST", 'Kiln Road Gospel', 1979, wear=.3)
def _(p):
    d = p.d
    d.rectangle([0, 0, B, B], fill=(250, 220, 150))
    for i in range(30):
        a = math.tau*i/30
        d.polygon([(200, 260), (200+480*math.cos(a), 260+480*math.sin(a)), (200+480*math.cos(a+.105), 260+480*math.sin(a+.105))], fill=(240, 170, 70))
    d.ellipse([40, 216, 360, 326], fill=(110, 30, 120))       # the hat
    d.pieslice([106, 116, 294, 400], 180, 360, fill=(130, 40, 140))
    d.rectangle([106, 224, 294, 262], fill=(250, 240, 220))
    d.pieslice([40, 216, 360, 326], 0, 180, fill=(110, 30, 120))
    for i in range(8):
        a = i*math.tau/8
        d.ellipse([272+22*math.cos(a)-15, 216+22*math.sin(a)-15, 272+22*math.cos(a)+15, 216+22*math.sin(a)+15], fill=(230, 60, 90))
    d.ellipse([260, 204, 284, 228], fill=(250, 210, 60))
    p.words("Mrs Oyelaran's\nSunday Best", (16, 10, 384, 108), 'GOUDYSTO.TTF', (110, 30, 120))
    p.words('KILN ROAD GOSPEL * the hat is on the left channel', (20, 352, 380, 384), 'gill', (110, 30, 120))


assert len(SLEEVES) == 31
