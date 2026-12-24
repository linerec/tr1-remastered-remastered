"""What is painted, printed and written in the Toll House Museum (places_toll.py). Whose labels they are stands in src/year_tags.inl."""
import math
import re
from pathlib import Path
from random import Random

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from room_paint import CREAM, GOLD, Pen, arr, cloud, etching, mixc, periodic, picture, tile

YEAR = (Path(__file__).parents[2]/'src/year_tags.inl').read_text(encoding='utf8')
OWNER = [tuple(q.replace('_', '').strip() for q in s.split('|', 1)) for s in re.findall(r'L"((?:[^"\\]|\\.)*)"', re.search(r'kOwner\[kTags\] = \{(.*?)\};', YEAR, re.S).group(1))]
assert len(OWNER) == 15, OWNER

# ==================================================================================================== Lady Constance
FX, FY0, FY1 = .086, -.104, .108                              # what of her face the picture covers: metres from the middle of her head


@picture('toll_face', 344, 424)
def _(p):
    """Done again in every port, by whoever had red lead and a steady hand. Then salt."""
    q = 4                                                    # drawn larger, for the lids
    W, H = p.w*q, p.h*q
    k = W/(2*FX)

    def at(x, y):
        return W/2+x*k, (FY1-y)*k*H/((FY1-FY0)*k)
    skin = (226, 184, 152)
    g = np.random.default_rng(12)
    a = np.zeros((H, W, 3), np.float32)
    a[:] = skin
    yy, xx = np.mgrid[0:H, 0:W]
    X, Y = (xx-W/2)/k, FY1-yy/H*(FY1-FY0)
    ax = np.abs(X)

    def spot(cx, cy, sx, sy):
        return np.exp(-((ax-cx)/sx)**2-((Y-cy)/sy)**2)[..., None]

    def tint(m, c, much):
        nonlocal a
        a = a*(1-m*much)+np.array(c, np.float32)*m*much
    tint(spot(.046, -.012, .017, .015), (206, 104, 88), .62)          # red lead on her cheeks
    tint(spot(.0, -.074, .014, .009), (212, 130, 108), .35)
    tint(spot(.031, .034, .020, .0065), (176, 122, 100), .50)         # a shade under the brows
    tint(spot(.0165, .020, .0050, .010), (172, 118, 96), .42)
    tint(spot(.010, -.0185, .010, .0045), (166, 104, 84), .55)
    tint(spot(.0, -.0505, .015, .0035), (178, 122, 100), .50)
    im = arr(a)
    d = ImageDraw.Draw(im)
    dark, brown = (38, 26, 22), (66, 40, 28)
    for s in (-1, 1):
        cx, cy = .0312, .0222
        # an eye, a little larger than life
        up = [(-.0165, -.0012), (-.0125, .0038), (-.0060, .0068), (.0010, .0074), (.0080, .0056), (.0134, .0024), (.0172, .0012)]
        lo = [(.0172, .0012), (.0120, -.0034), (.0050, -.0058), (-.0030, -.0058), (-.0110, -.0040), (-.0165, -.0012)]

        def P(pts, dy=0.):
            return [at(s*(cx+x), cy+y+dy) for x, y in smooth(pts)]
        d.polygon(P(up)+P(lo), fill=(238, 232, 216))
        ix, iy = at(s*cx, cy+.0008)
        r = .0064*k
        d.ellipse([ix-r, iy-r, ix+r, iy+r], fill=(44, 74, 98))
        d.ellipse([ix-r*.80, iy-r*.80, ix+r*.80, iy+r*.80], fill=(78, 124, 152))
        d.ellipse([ix-r*.44, iy-r*.44, ix+r*.44, iy+r*.44], fill=(14, 14, 18))
        d.ellipse([ix-r*.52, iy-r*.62, ix-r*.10, iy-r*.20], fill=(250, 250, 246))
        # the lid lies over the iris; its line grows towards the temple
        d.polygon(P(up)+P([(x, y+.0100) for x, y in up][::-1]), fill=(208, 158, 130))
        d.polygon(P(up, -.0009)+P([(x, y+.0011+.0010*(i/6)) for i, (x, y) in enumerate(up)][::-1]), fill=dark)
        d.polygon([at(s*(cx+.0160), cy+.0016), at(s*(cx+.0215), cy+.0046), at(s*(cx+.0170), cy-.0002)], fill=dark)
        d.line(P(lo), fill=(132, 84, 66), width=int(.0008*k), joint='curve')
        d.line(P([(x*1.04, y*1.0+.0052) for x, y in up]), fill=(142, 92, 72), width=int(.0010*k), joint='curve')
        d.ellipse([*[v-.0016*k for v in at(s*(cx-.0150), cy-.0006)], *[v+.0016*k for v in at(s*(cx-.0150), cy-.0006)]], fill=(204, 128, 112))
        b0 = smooth([(.0128, .0372), (.0200, .0428), (.0300, .0464), (.0400, .0454), (.0520, .0386)])
        b1 = smooth([(.0520, .0386), (.0400, .0428), (.0300, .0430), (.0200, .0386), (.0140, .0330)])
        d.polygon([at(s*x, y) for x, y in b0+b1], fill=brown)
        nx, ny = at(s*.0072, -.0180)
        d.ellipse([nx-.0034*k, ny-.0017*k, nx+.0034*k, ny+.0017*k], fill=(92, 48, 40))
    top = [(-.0245, -.0352), (-.0150, -.0312), (-.0062, -.0288), (0, -.0304), (.0062, -.0288), (.0150, -.0312), (.0245, -.0352)]
    mid = [(.0245, -.0352), (.0130, -.0368), (.0050, -.0362), (0, -.0370), (-.0050, -.0362), (-.0130, -.0368), (-.0245, -.0352)]
    low = [(.0245, -.0352), (.0150, -.0436), (.0060, -.0468), (0, -.0472), (-.0060, -.0468), (-.0150, -.0436), (-.0245, -.0352)]
    d.polygon([at(*v) for v in smooth(top)+smooth(mid)], fill=(154, 42, 40))
    d.polygon([at(*v) for v in smooth(mid[::-1])+smooth(low)], fill=(182, 58, 52))
    d.line([at(*v) for v in smooth(mid)], fill=(70, 18, 20), width=int(.0011*k), joint='curve')
    d.ellipse([*at(-.0075, -.0408), *at(.0065, -.0436)], fill=(206, 92, 82))
    im = im.resize((W//2, H//2), Image.LANCZOS).filter(ImageFilter.GaussianBlur(1.0))
    im = weather(im, 5, 2, long=((.62, .02, .56, .98), (.30, .30, .27, .72), (.80, .10, .84, .55)), flakes=20, wood=(206, 176, 138))
    p.take(im.resize((p.w, p.h), Image.LANCZOS))


def smooth(pts, n=7):
    """A curve through points."""
    p = np.array([pts[0], *pts, pts[-1]], float)
    out = []
    for i in range(1, len(p)-2):
        for t in np.linspace(0, 1, n, endpoint=i == len(p)-3):
            a, b, c, d = p[i-1], p[i], p[i+1], p[i+2]
            out.append(tuple(.5*(2*b+(c-a)*t+(2*a-5*b+4*c-d)*t*t+(3*b-a-3*c+d)*t**3)))
    return out


def weather(im, seed, k=1, long=(), flakes=40, wood=(146, 122, 96), fine=900):
    """Salt and a hundred winters on painted wood: cracks along the grain, a net of finer ones, paint gone in places."""
    r, g = Random(seed), np.random.default_rng(seed)
    w, h = im.size
    a = np.asarray(im, np.float32)
    n = cloud(w, h, g, 6, 5)[..., None]
    grain = np.asarray(Image.fromarray((g.random((max(2, h//(40*k)), w//k))*255).astype(np.uint8)).resize((w, h), Image.BICUBIC), np.float32)[..., None]/255
    a = a*(.90+.16*n)*(.95+.09*grain)
    im = arr(a)
    gone = Image.new('L', (w, h), 0)                         # paint that has gone
    d = ImageDraw.Draw(gone)
    for _ in range(flakes):
        x, y, s = r.uniform(0, w), r.uniform(0, h), r.uniform(1., 3.4)*k*(2. if r.random() < .14 else 1)
        d.polygon([(x+s*r.uniform(.5, 1.1)*math.cos(t), y+s*r.uniform(1., 3.6)*math.sin(t)) for t in np.linspace(0, math.tau, 9)[:-1]], fill=255)
    bare = arr(np.array(wood, np.float32)*(.70+.5*grain)*(.8+.3*n))
    im.paste(bare, (0, 0), gone.filter(ImageFilter.GaussianBlur(.5*k)))
    lines = Image.new('L', (w, h), 0)
    d = ImageDraw.Draw(lines)
    for _ in range(fine*w*h//(k*k*340*420)):
        x, y, t = r.uniform(0, w), r.uniform(0, h), r.choice((r.gauss(1.57, .3), r.gauss(0, .35)))
        l = r.uniform(3, 11)*k
        d.line([(x, y), (x+l*math.cos(t), y+l*math.sin(t))], fill=r.randint(30, 80), width=1)
    for x0, y0, x1, y1 in list(long)+[(q := r.random(), r.uniform(0, .6), q+r.uniform(-.03, .03), r.uniform(.4, 1.)) for _ in range(5)]:
        p, m = [], 14
        for i in range(m+1):
            t = i/m
            p.append(((x0+(x1-x0)*t)*w+r.uniform(-1.4, 1.4)*k, (y0+(y1-y0)*t)*h))
        big = (x0, y0, x1, y1) in long
        for i in range(m):
            d.line([p[i], p[i+1]], fill=235 if big else 130, width=max(1, int(k*(1.7 if big else .8)*(1-abs(i/m-.5)))))
    im.paste((48, 34, 26), (0, 0), lines.filter(ImageFilter.GaussianBlur(.35*k)))
    return im


@picture('toll_gown', 256, 256)
def _(p):
    """Sea blue, and gold stars where hands could reach to touch them up."""
    a = np.zeros((512, 512, 3), np.float32)
    y = np.linspace(0, 1, 512)[:, None, None]
    a[:] = np.array([40, 92, 132], np.float32)*(1-.25*y)+np.array([96, 130, 140], np.float32)*.35*np.clip((y-.6)*2.5, 0, 1)
    im = arr(a)
    d = ImageDraw.Draw(im)
    r = Random(3)
    for i in range(6):
        for j in range(7):
            x, yy = 512*(i+.5*(j % 2)+.25)/6, 512*(j+.6)/7
            if r.random() < .22:
                continue
            s = 9
            d.polygon([(x+(s if q % 2 == 0 else s*.40)*math.sin(math.pi*q/5), yy-(s if q % 2 == 0 else s*.40)*math.cos(math.pi*q/5)) for q in range(10)], fill=mixc((214, 170, 84), (60, 100, 128), r.uniform(0, .5)))
    p.take(weather(im, 8, 2, long=((.2, .0, .23, .9), (.71, .2, .68, 1.)), flakes=70, fine=500).resize((256, 256), Image.LANCZOS))


# ==================================================================================================== what hangs on strings
def luggage(name, big, small, seed, w=76, h=150):
    @picture(name, w, h)
    def _(p):
        k = 3
        q = Pen(w*k, h*k, (200, 160, 104), seed)
        W, H = w*k, h*k
        q.d.polygon([(0, 0), (W*.24, 0), (0, H*.11)], fill=(60, 44, 30))
        q.d.polygon([(W, 0), (W*.76, 0), (W, H*.11)], fill=(60, 44, 30))
        q.d.ellipse([W*.37, H*.025, W*.63, H*.025+W*.26], fill=(172, 60, 46))
        q.d.ellipse([W*.44, H*.025+W*.07, W*.56, H*.025+W*.19], fill=(40, 30, 22))
        for i in range(5):
            y = H*(.40+.115*i)
            q.d.line([(W*.08, y), (W*.92, y)], fill=(168, 130, 82), width=2)
        ink = (34, 40, 92) if seed % 3 else (40, 34, 34)
        # words wrap by hand
        y = H*.255
        for text, size, col in ((big, H*.118, ink), (small, H*.092, mixc(ink, (200, 160, 104), .18))):
            words, line = text.split(), ''
            from room_paint import font
            f = font('hand', size)
            rows = []
            for t in words:
                if line and q.d.textlength(line+' '+t, font=f) > W*.86:
                    rows.append(line)
                    line = t
                else:
                    line = (line+' '+t).strip()
            rows += [line] if line else []
            for t in rows:
                s = size
                while q.d.textlength(t, font=font('hand', s)) > W*.90 and s > 8:
                    s *= .94
                q.d.text((W*.07, y), t, font=font('hand', s), fill=col)
                y += H*.115
            y += H*.01
        q.fade(.05, .10, seed)
        p.take(q.im.resize((w, h), Image.LANCZOS))


for _i, (_a, _b) in enumerate(OWNER):
    luggage(f'toll_tag{_i}', _a, _b, _i+1)
luggage('toll_tagmoon', 'the moon', '16 Sept. as told to K. Osei', 22)
luggage('toll_tagblank', '', '', 30, 38, 75)


@picture('toll_space', 144, 88)
def _(p):
    p.d.rectangle([0, 0, 144, 88], fill=(242, 236, 218))
    p.words('(this space is\nfor a Tuesday)', (10, 12, 134, 76), 'hand', (40, 44, 80))
    p.fade(.04, .08, 4)


@picture('toll_numbers', 160, 96)
def _(p):
    """Fifteen brass discs, five to a row: whoever brings a thing back is told where it goes."""
    p.d.rectangle([0, 0, 160, 96], fill=(196, 150, 70))
    for i in range(15):
        x, y = i % 5*32, i//5*32
        p.d.ellipse([x+1, y+1, x+30, y+30], fill=(206, 162, 82), outline=(120, 84, 36), width=1)
        p.words(str(i+1), (x+6, y+7, x+26, y+25), 'roman', (44, 30, 16))


# ==================================================================================================== boards and papers
@picture('toll_sign', 448, 72)
def _(p):
    p.cloudy((30, 58, 50), .20, 6)
    p.border(4, GOLD, 2)
    p.words('TOLL HOUSE MUSEUM', (18, 12, 430, 58), 'bodoni', GOLD, shade=(10, 24, 20))
    p.fade(.03, .12, 2)


@picture('toll_open', 160, 208)
def _(p):
    p.d.rectangle([0, 0, 160, 208], fill=(238, 232, 214))
    p.border(4, (30, 58, 50), 3)
    p.words('OPEN', (18, 14, 142, 58), 'bodoni', (30, 58, 50))
    p.words('when the door is', (22, 60, 138, 76), 'italic', (60, 56, 52))
    p.words('Thursday to Sunday\nten till four', (18, 84, 142, 116), 'gill', (40, 38, 38))
    p.d.line([(40, 124), (120, 124)], fill=(150, 50, 44), width=2)
    p.words('SHUT', (40, 130, 120, 158), 'bodoni', (150, 50, 44))
    p.words('the rest of the time\nMind the step.', (18, 162, 142, 194), 'italic', (60, 56, 52))


@picture('toll_rates', 192, 256)
def _(p):
    """The board of 1840, which nobody has had the heart to take down."""
    p.cloudy((26, 26, 28), .24, 3)
    c = (222, 214, 190)
    p.border(6, c, 1)
    p.words('TOLLS', (40, 12, 152, 38), 'bodoni', c)
    p.words('payable at this BRIDGE', (30, 38, 162, 50), 'roman', c)
    for i, (a, b) in enumerate((('For every Horse', '1d'), ('Cart, drawn by same', '3d'), ('Coach or Chaise', '6d'), ('Score of Oxen', '10d'), ('Score of Sheep', '5d'), ('A Sheep by itself', '1/4d'), ('Person on foot', '1/2d'), ('Bishop', 'free'),
                                ('Person carrying Bishop', '1/2d'))):
        y = 58+i*18
        p.words(a, (18, y, 142, y+14), 'roman', c, 13, 'left')
        p.words(b, (146, y, 176, y+14), 'roman', c, 13, 'right')
    p.words('Mail & Funerals pass free. 1840', (18, 226, 176, 242), 'italic', c)
    p.fade(.08, .20, 8)


@picture('toll_box', 128, 72)
def _(p):
    p.d.rectangle([0, 0, 128, 72], fill=(240, 234, 214))
    p.words('50p', (12, 4, 116, 38), 'print', (150, 40, 36))
    p.words('or a button', (12, 40, 116, 64), 'print', (40, 44, 80))


@picture('toll_mugs', 256, 72)
def _(p):
    """The band round a mug, four kinds: crowns, initials, a year. The third never happened."""
    kinds = [((168, 42, 42), 'G V R', '1911'), ((42, 74, 138), 'G VI R', '1937'), ((120, 60, 120), 'E VIII R', '1937'), ((168, 42, 42), 'E II R', '1953')]
    p.d.rectangle([0, 0, 256, 72], fill=(240, 236, 224))
    for i, (c, a, b) in enumerate(kinds):
        x = i*64
        p.d.rectangle([x, 4, x+63, 9], fill=c)
        p.d.rectangle([x, 63, x+63, 68], fill=c)
        for q in range(5):
            p.d.ellipse([x+18+q*6, 13+abs(q-2)*2, x+23+q*6, 18+abs(q-2)*2], fill=GOLD)
        p.d.rectangle([x+18, 20, x+46, 25], fill=GOLD)
        p.words(a, (x+8, 28, x+56, 44), 'roman', c)
        p.words(b, (x+16, 46, x+48, 60), 'roman', (60, 50, 46))


@picture('toll_daybook', 200, 134)
def _(p):
    """The day-book when nobody looks: ruled, and mostly weather."""
    p.d.rectangle([0, 0, 200, 134], fill=(246, 240, 222))
    p.d.rectangle([98, 0, 102, 134], fill=(200, 188, 160))
    for i in range(9):
        p.d.line([(8, 24+i*12), (192, 24+i*12)], fill=(176, 188, 206), width=1)
    r = p.r
    for x in (12, 110):
        for i in range(6):
            p.words(r.choice(('dry', 'rain', 'visitors 3', 'swept', 'mugs admired 0', 'a dog', 'fog')), (x, 14+i*18, x+78, 30+i*18), 'hand', (40, 46, 92), 12, 'left')


@picture('toll_river', 160, 112)
def _(p):
    """The bridge as it was drawn when tolls were taken on it."""
    p.take(etching(320, 224, 57, 'town').resize((160, 112), Image.LANCZOS))
    d = p.d
    for i in range(4):
        x = 14+i*36
        d.arc([x, 62, x+32, 96], 180, 360, fill=(60, 46, 34), width=3)
    d.line([(6, 62), (156, 62)], fill=(60, 46, 34), width=3)
    p.fade(.16, .2, 6)


# ---- on the things themselves
@picture('toll_station', 384, 116)
def _(p):
    """Maroon enamel, chipped where the lad's screwdriver slipped."""
    p.d.rectangle([0, 0, 384, 116], fill=(112, 26, 34))
    p.border(5, (240, 236, 224), 3, 10)
    p.words('KINGSMERE CENTRAL', (20, 18, 364, 74), 'gill', (244, 240, 228))
    p.words('NATIONAL RAILWAY', (90, 80, 294, 100), 'gillr', (244, 240, 228))
    r = Random(4)
    for x, y in ((8, 8), (376, 10), (10, 106), (374, 104)):
        for _ in range(4):
            s = r.uniform(3, 7)
            p.d.ellipse([x-s+r.uniform(-4, 4), y-s, x+s, y+s*.8], fill=r.choice([(60, 40, 36), (110, 66, 44), (40, 34, 34)]))
    p.fade(.02, .12, 5)


@picture('toll_boat', 384, 52)
def _(p):
    p.cloudy((34, 46, 58), .24, 4)
    p.border(3, GOLD, 1)
    p.words('LADY CONSTANCE', (16, 8, 368, 44), 'bodoni', GOLD, shade=(10, 14, 20))
    p.fade(.06, .24, 7)


@picture('toll_card', 86, 54)
def _(p):
    p.d.rectangle([0, 0, 86, 54], fill=(58, 138, 122))
    p.d.polygon([(0, 54), (0, 34), (30, 24), (58, 36), (86, 28), (86, 54)], fill=(34, 90, 120))
    p.words('KINGSMERE TELEPHONES', (4, 3, 82, 12), 'gill', CREAM)
    p.words('20 units', (46, 40, 82, 51), 'gill', CREAM)
    p.d.rectangle([0, 14, 86, 17], fill=(232, 224, 200))


@picture('toll_days', 72, 88)
def _(p):
    """A leaf of a Chinese calendar that is torn off daily; what is good to do on it, in very small print."""
    p.d.rectangle([0, 0, 72, 88], fill=(244, 236, 214))
    p.d.rectangle([0, 0, 72, 14], fill=(190, 40, 36))
    p.words('MARCH', (12, 2, 60, 12), 'gill', CREAM)
    p.words('18', (14, 18, 58, 62), 'roman', (190, 40, 36))
    p.lines((8, 66, 64, 84), 3, (110, 60, 50), 1)


@picture('toll_dialw', 96, 72)
def _(p):
    p.d.rectangle([0, 0, 96, 72], fill=(238, 214, 160))
    for i in range(4):
        p.d.line([(8, 14+i*14), (88, 14+i*14)], fill=(120, 80, 50), width=1)
        for j in range(9):
            p.d.line([(10+j*9.5, 10+i*14), (10+j*9.5, 18+i*14)], fill=(120, 80, 50), width=1)
    p.d.line([(38, 4), (38, 68)], fill=(190, 40, 30), width=2)


@picture('toll_note', 64, 80)
def _(p):
    p.d.rectangle([0, 0, 64, 80], fill=(246, 240, 214))
    p.words('2 pints\nplease\n& a small\nmiracle', (6, 8, 58, 72), 'hand', (40, 50, 110))


@picture('toll_dress', 64, 64)
def _(p):
    """What the deckchair is mended with: a summer, roses on pink."""
    p.d.rectangle([0, 0, 64, 64], fill=(240, 200, 208))
    r = Random(6)
    for i in range(3):
        for j in range(3):
            x, y = 10+i*21+(j % 2)*8, 10+j*21
            for q in range(5):
                a = q*1.256
                p.d.ellipse([x+4*math.cos(a)-3, y+4*math.sin(a)-3, x+4*math.cos(a)+3, y+4*math.sin(a)+3], fill=(216, 64, 96))
            p.d.ellipse([x+5, y+4, x+10, y+7], fill=(90, 140, 90))
    assert r


@picture('toll_list', 48, 72)
def _(p):
    p.d.rectangle([0, 0, 48, 72], fill=(244, 240, 226))
    p.words('eggs\nbulbs\nsomething\nfor the\ncough', (4, 6, 46, 66), 'hand', (58, 74, 122), 12, 'left')


@picture('toll_206', 56, 40)
def _(p):
    p.d.rectangle([0, 0, 56, 40], fill=(58, 122, 88))
    p.words('CLOAKROOM', (4, 3, 52, 12), 'gill', CREAM)
    p.words('206', (8, 13, 48, 36), 'roman', CREAM)


@picture('toll_match', 72, 48)
def _(p):
    p.d.rectangle([0, 0, 72, 48], fill=(226, 196, 92))
    p.border(2, (150, 40, 34), 2)
    p.words('LAST ONE', (6, 5, 66, 20), 'fat', (150, 40, 34))
    p.d.polygon([(30, 42), (36, 22), (42, 42)], fill=(206, 70, 40))
    p.words('MATCHES', (8, 36, 64, 45), 'gill', (40, 30, 30))


# ==================================================================================================== tiles
@tile('toll_boards')
def _(n):
    """Boards of 1840, scrubbed until the knots stand up."""
    from room_paint import planking
    im = np.asarray(planking(n, 91, (158, 124, 88), 84, 112, .7, True), np.float32)
    g = np.random.default_rng(92)
    return arr(im*(.9+.2*periodic(n, g, 4)[..., None]))


@tile('toll_lime')
def _(n):
    """Limewash over limewash; where a chair has rubbed, the one from before."""
    g = np.random.default_rng(93)
    h = periodic(n, g, 7, 6)
    s = (np.roll(h, -1, 0)-np.roll(h, 1, 0)+np.roll(h, -1, 1)-np.roll(h, 1, 1))*1.0
    m = np.clip((periodic(n, g, 5, 5)-.60)*7, 0, 1)[..., None]
    a = np.array([232, 224, 204], np.float32)*(1-m*.35)+np.array([196, 192, 168], np.float32)*m*.35
    return arr(a*(1+s[..., None])*(.88+.2*periodic(n, g, 3)[..., None]))
