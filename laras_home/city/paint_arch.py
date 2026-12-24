"""What is painted, printed and strung at Eastwick, Pianos."""
import math

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from room_paint import arr, cloud, periodic, picture, tile


@tile('arch_wash')
def _(n):
    """Whitewash over railway brick: courses show through, it flakes, the wet has drawn lines of salt."""
    g = np.random.default_rng(31)
    im = Image.new('L', (n, n), 0)
    d = ImageDraw.Draw(im)
    rows = 24
    h = n/rows
    for j in range(rows):
        d.line([(0, j*h), (n, j*h)], fill=255, width=2)
        for i in range(9):
            x = (i+.5*(j % 2))*n/8
            d.line([(x, j*h), (x, j*h+h)], fill=255, width=2)
    joint = np.asarray(im.filter(ImageFilter.GaussianBlur(.8)), np.float32)[..., None]/255
    tone = np.repeat(np.repeat(g.random((rows, 16)), int(math.ceil(h)), 0)[:n], n//16, 1)[:, :n]
    tone = np.pad(tone, ((0, n-tone.shape[0]), (0, n-tone.shape[1])), 'edge')[..., None]
    brick = np.array([96, 66, 52], np.float32)*(.6+.6*tone)
    wash = np.array([232, 226, 210], np.float32)*(.90+.12*tone)*(.88+.18*periodic(n, g, 3)[..., None])
    p = periodic(n, g, 4)*.8+periodic(n, g, 9)*.2
    gone = np.clip((p-.74)*6, 0, 1)[..., None]*.8
    a = wash*(1-gone)+brick*gone
    a *= 1-.30*joint*(1-.4*gone)
    soot = np.clip((periodic(n, g, 2)-.5)*1.4, 0, .5)[..., None]
    a = a*(1-soot*.40)
    salt = np.clip((periodic(n, g, 7)-.80)*7, 0, 1)[..., None]*.35
    return arr(a*(1-salt)+np.array([232, 232, 224])*salt)


@picture('eastwick_sign', 1024, 94)
def _(p):
    p.d.rectangle([0, 0, 1024, 94], fill=(26, 40, 58))
    p.border(5, (206, 170, 84), 3)
    p.words('EASTWICK', (30, 12, 440, 82), 'fat', (226, 192, 104))
    p.words('PIANOS', (456, 12, 706, 82), 'fat', (236, 230, 212))
    p.words('mended, tuned and forgiven\nArch 14', (724, 14, 1000, 82), 'serif', (206, 170, 84))
    p.fade(.10, .20, 31)


@picture('eastwick_card', 144, 224)
def _(p):
    p.d.rectangle([0, 0, 144, 224], fill=(236, 228, 206))
    p.border(4, (60, 40, 30), 2)
    p.words('OPEN', (16, 14, 128, 52), 'fat', (110, 30, 26))
    p.words('Mon - Fri  8 to 6.30\nSaturday to 1\n\nKnock loudly.\nIf a train is going\nover, knock again.', (12, 60, 132, 200), 'serif', (40, 30, 26))
    p.fade(.12, .2, 32)


def _keys(p, bare=False, gap=False):
    w, h = p.im.size
    p.d.rectangle([0, 0, w, h], fill=(216, 188, 140) if bare else (236, 228, 204))
    r = p.r
    for i in range(52):
        x = i*w/52
        if not bare:
            c = r.uniform(.90, 1.02)
            p.d.rectangle([x+1, 0, x+w/52-1, h], fill=tuple(int(min(255, q*c)) for q in (238, 230, 206)))
            p.d.line([(x+1, h*.40), (x+w/52-1, h*.40)], fill=(206, 196, 168), width=1)
        else:
            p.d.rectangle([x+1, 0, x+w/52-1, h], fill=tuple(int(q*r.uniform(.86, 1.)) for q in (222, 192, 140)))
            if i % 5 == 0:
                p.words(str(i+1), (x+2, h*.72, x+w/52-2, h*.9), 'gillr', (70, 50, 90), 12)
        if gap and i in (23, 24, 37):
            p.d.rectangle([x+1, h*.40, x+w/52-1, h], fill=(176, 142, 96))
        p.d.line([(x, 0), (x, h)], fill=(40, 32, 26), width=2)
    p.fade(.10, .10, 33)


picture('keys_whole', 1024, 200)(lambda p: _keys(p))
picture('keys_gap', 1024, 200)(lambda p: _keys(p, gap=True))
picture('keys_bare', 1024, 240)(lambda p: _keys(p, bare=True))


@picture('harp', 1024, 800)
def _(p):
    """The inside of an upright: soundboard, bridges, copper basses crossing the steel."""
    g = np.random.default_rng(34)
    grain = np.repeat(g.random((1, 1024, 1)), 800, 0)*.10+cloud(1024, 800, g)[..., None]*.14
    p.take(arr(np.array([196, 150, 92], np.float32)*(.72+grain*1.3)))
    d = p.d
    d.line([(60, 660), (1000, 520)], fill=(120, 70, 40), width=26)                             # treble bridge
    d.line([(40, 720), (330, 700)], fill=(110, 62, 36), width=26)
    for i in range(150):                                    # steel, three to a note, leaning one way
        x = 300+i*4.7
        d.line([(x, 0), (x-60+i*.32, 655-i*.83)], fill=(206, 208, 206) if i % 3 else (126, 128, 126), width=1)
    for i in range(44):                                     # copper, over them the other way
        x = 26+i*7
        d.line([(x, 0), (x+150-i*1.1, 712)], fill=(186, 108, 56) if i % 2 else (142, 78, 40), width=3)
        d.line([(x-1, 0), (x+149-i*1.1, 712)], fill=(232, 164, 104), width=1)
    d.rectangle([0, 0, 1024, 60], fill=(176, 136, 52))
    d.rectangle([0, 740, 1024, 800], fill=(168, 128, 48))
    p.words('No. 21148   OVERSTRUNG   1911', (300, 10, 760, 48), 'roman', (70, 44, 14))
    p.fade(.12, .24, 35)


def _iron(p, back):
    d = p.d
    p.d.rectangle([0, 0, 512, 480], fill=(0, 0, 0, 0) if p.im.mode == 'RGBA' else (24, 20, 16))
    gold, dark = ((150, 118, 56) if back else (206, 166, 74)), (110, 84, 34)
    d.polygon([(8, 470), (504, 470), (504, 220), (430, 130), (300, 76), (170, 34), (60, 10), (8, 40)], fill=(66, 44, 26))
    for x0, y0, x1, y1 in ((14, 470, 14, 40), (150, 470, 120, 24), (290, 470, 250, 58), (400, 470, 390, 112), (500, 470, 500, 214)):
        d.line([(x0, y0), (x1, y1)], fill=gold, width=20)
        d.line([(x0-6, y0), (x1-6, y1)], fill=dark, width=3)
    d.line([(8, 40), (60, 12), (170, 36), (300, 78), (430, 132), (504, 222)], fill=gold, width=28, joint='curve')
    d.rectangle([4, 420, 508, 474], fill=gold)
    if not back:
        for i in range(96):
            x = 26+i*4.9
            d.line([(x, 424), (x*.94, 60+max(0, x-60)*.36)], fill=(196, 198, 196) if i > 24 else (190, 112, 60), width=1)
        for i in range(60):
            for q in (0, 1):
                x, y = 20+i*8.1, 436+q*14
                d.ellipse([x-2, y-2, x+2, y+2], fill=(60, 60, 64))
        for x, y in ((80, 120), (210, 130), (330, 170), (440, 230)):
            d.ellipse([x-12, y-12, x+12, y+12], outline=gold, width=5)
    p.words('BOUDOIR GRAND' if not back else 'chalk: 14', (170, 446, 350, 470), 'roman' if not back else 'print', dark if not back else (230, 230, 226))
    p.fade(.10, .2, 36+back)


picture('grand_iron', 512, 480)(lambda p: _iron(p, False))
picture('grand_iron_back', 512, 480)(lambda p: _iron(p, True))


def tag(name, a, b):
    @picture(name, 96, 128)
    def _(p):
        p.d.rectangle([0, 0, 96, 128], fill=(226, 206, 160))
        p.d.ellipse([42, 6, 54, 18], fill=(60, 40, 30))
        p.words(a, (6, 24, 90, 58), 'print', (30, 34, 90))
        p.words(b, (6, 62, 90, 122), 'print', (90, 30, 30))


tag('tag_chapel', 'Zion\nChapel', 'never\nplayed\nloud')
tag('tag_pub', 'Seven\nStars', 'beer\nin\nbass')
tag('tag_gran', 'Mrs\nOwusu', 'for\nXmas!!')


@picture('lid_rings', 512, 120)
def _(p):
    p.d.rectangle([0, 0, 512, 120], fill=(24, 21, 20))
    r = p.r
    for _i in range(26):
        x, y, q = r.uniform(20, 490), r.uniform(10, 110), r.uniform(12, 15)
        p.d.ellipse([x-q, y-q, x+q, y+q], outline=(86, 78, 70), width=r.choice([1, 2]))
    for _i in range(9):
        x, y = r.uniform(20, 490), r.uniform(80, 116)
        p.d.ellipse([x-3, y-9, x+3, y+9], fill=(8, 7, 7))


@tile('arch_floor')
def _(n):
    """Flags as they were laid for the horses, sawdust in every joint."""
    g = np.random.default_rng(37)
    im = Image.new('L', (n, n), 0)
    d = ImageDraw.Draw(im)
    tone = np.zeros((n, n), np.float32)
    y, j = 0, 0
    for h in (.22, .28, .24, .26):
        x, a = -.2*(j % 2), y*n
        while x < 1:
            w = float(g.uniform(.24, .46))
            if x+w > .92:
                w = 1-x+(.2 if (j % 2) else 0)*0
            tone[int(a):int(a+h*n), max(0, int(x*n)):int((x+w)*n)] = g.random()
            d.line([(x*n, a), (x*n, a+h*n)], fill=255, width=5)
            x += w
        d.line([(0, a), (n, a)], fill=255, width=5)
        y += h
        j += 1
    joint = np.asarray(im.filter(ImageFilter.GaussianBlur(1.2)), np.float32)/255
    stone = np.array([142, 134, 118], np.float32)*(.80+.24*tone[..., None])*(.82+.32*periodic(n, g, 5)[..., None])*(.95+.1*g.random((n, n, 1)))
    dust = np.clip(joint*.55+np.clip((periodic(n, g, 2)-.5)*1.8, 0, .5)+(g.random((n, n)) < .05)*.5, 0, .85)[..., None]
    return arr(stone*(1-dust)+np.array([176, 152, 114], np.float32)*(.8+.3*g.random((n, n, 1)))*dust)


@picture('bench_plan', 256, 200)
def _(p):
    p.d.rectangle([0, 0, 256, 200], fill=(224, 218, 198))
    for i in range(9):
        p.d.line([(20+i*24, 30), (20+i*24, 150)], fill=(70, 80, 140), width=1)
    p.d.arc([20, 40, 236, 220], 190, 350, fill=(70, 80, 140), width=2)
    p.words('hammers 32, 33, 58:\nmoth. again.', (24, 154, 236, 194), 'print', (150, 40, 34))
    p.fade(.14, .2, 38)


@picture('tool_wall', 1024, 256)
def _(p):
    """Every tool has its outline. Two outlines have no tool."""
    p.cloudy((196, 178, 142), .14, 39)
    d = p.d
    for i in range(14):
        x = 76+i*74
        d.rounded_rectangle([x-14, 40, x+14, 130], 6, fill=(116, 98, 74))
        d.rectangle([x-5, 126, x+5, 200], fill=(116, 98, 74))
    for x, t in ((900, 'LENT TO\nARCH 9\n1988'), (980, 'AND\nTHIS')):
        p.words(t, (x-36, 206, x+36, 252), 'print', (130, 30, 24))
    p.words('PUT IT BACK', (60, 6, 420, 36), 'gill', (120, 40, 30))


@picture('eastwick_father', 208, 256)
def _(p):
    """A man and a tuning fork, 1938; the sun has had the face."""
    g = np.random.default_rng(40)
    p.take(arr(np.array([150, 130, 104], np.float32)*(.6+.6*cloud(208, 256, g)[..., None])))
    d = p.d
    d.polygon([(30, 256), (56, 140), (152, 140), (180, 256)], fill=(58, 48, 40))
    d.polygon([(92, 140), (104, 190), (116, 140)], fill=(210, 196, 170))
    d.ellipse([72, 50, 136, 136], fill=(188, 158, 124))
    d.pieslice([68, 42, 140, 110], 180, 360, fill=(70, 56, 46))
    d.line([(160, 236), (160, 180)], fill=(206, 200, 186), width=4)
    d.line([(154, 180), (154, 140)], fill=(206, 200, 186), width=3)
    d.line([(166, 180), (166, 140)], fill=(206, 200, 186), width=3)
    p.take(p.im.filter(ImageFilter.GaussianBlur(1.6)))
    p.words('EASTWICK & DAUGHTER 1938', (16, 234, 192, 252), 'gill', (232, 222, 198))
    p.fade(.2, .3, 41)


@picture('eastwick_calendar', 192, 256)
def _(p):
    p.d.rectangle([0, 0, 192, 256], fill=(240, 236, 224))
    p.d.rectangle([0, 0, 192, 120], fill=(110, 150, 176))
    p.d.polygon([(0, 120), (70, 60), (120, 100), (192, 50), (192, 120)], fill=(80, 110, 84))
    p.words('FELT & FELT, Sheffield', (10, 8, 182, 28), 'gill', (250, 250, 246))
    p.words('1997', (60, 126, 132, 150), 'serif', (150, 30, 30))
    for i in range(31):
        c, r = (i+5) % 7, (i+5)//7
        p.words(str(i+1), (14+c*24, 154+r*16, 36+c*24, 168+r*16), 'gillr', (150, 30, 30) if c == 0 else (30, 30, 34), 12)
    p.d.ellipse([84, 198, 108, 216], outline=(40, 60, 150), width=2)
