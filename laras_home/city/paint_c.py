"""What is printed, painted and shown in the Lucky Tide, the launderette and the barber's. All of it our own: no brand, no face, no song.

The machines' small pictures and letters are taken from the games themselves (src/city_rooms_c_*.h), so that a cabinet seen from
the street shows what it plays."""
import math
import re
from pathlib import Path
from random import Random

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from room_paint import CREAM, GOLD, INK, arr, cloud, fascia, label, mixc, periodic, picture, tile

SRC = Path(__file__).resolve().parents[2]/'src'
INKS = dict(k=(12, 12, 18), w=(252, 252, 248), l=(204, 210, 216), g=(140, 148, 160), d=(78, 84, 98), r=(232, 40, 44), R=(136, 18, 34), o=(248, 140, 40), y=(252, 214, 60), Y=(190, 130, 24),
            b=(60, 120, 232), B=(26, 46, 128), c=(84, 220, 240), C=(24, 122, 150), v=(168, 84, 214), V=(88, 34, 128), p=(250, 120, 170), n=(150, 92, 48), N=(84, 48, 28), G=(96, 214, 96), H=(24, 104, 58),
            s=(240, 186, 140), t=(216, 184, 130))
YELLOW, RED, CYAN, WHITE = INKS['y'], INKS['r'], INKS['c'], INKS['w']


def _arts():
    out = {}
    for f in ('patrol', 'kelp', 'road'):
        for m in re.finditer(r'ART\((\w+), (\d+), (\d+),(.*?)\);', (SRC/f'city_rooms_c_{f}.h').read_text(), re.S):
            out[m[1]] = int(m[2]), int(m[3]), ''.join(re.findall(r'"([^"]*)"', m[4]))
    return out


def _glyphs():
    body = re.search(r'static const uint8_t f\[\]\[7\] = \{(.*?)\};', (SRC/'city_rooms_c_kit.h').read_text(), re.S)[1]
    rows = [[int(v) for v in g.split(',')] for g in re.findall(r'\{([\d, ]+)\}', body)]
    return {c: rows[i] for i, c in enumerate(" ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.!?-:'/$+*,") if i < len(rows)}


ARTS, GLYPHS = _arts(), _glyphs()


class Dots:
    """A picture of a machine: big dots, few colours."""

    def __init__(self, w, h, back=(0, 0, 0)):
        self.im = Image.new('RGB', (w, h), back)
        self.d = ImageDraw.Draw(self.im)
        self.w, self.h = w, h

    def put(self, name, x, y, flip=False, colour=None):
        w, h, s = ARTS[name]
        for j in range(h):
            for i in range(w):
                c = s[j*w+(w-1-i if flip else i)]
                if c != '.':
                    u, v = int(x-w/2+i), int(y-h/2+j)
                    if 0 <= u < self.w and 0 <= v < self.h:
                        self.im.putpixel((u, v), colour or INKS[c])

    def text(self, x, y, s, c, k=1, shade=None):
        for ch in s.upper():
            for j, row in enumerate(GLYPHS.get(ch, GLYPHS[' '])):
                for i in range(5):
                    if row >> (4-i) & 1:
                        if shade:
                            self.d.rectangle([x+i*k+k, y+j*k+k, x+i*k+2*k-1, y+j*k+2*k-1], fill=shade)
                        self.d.rectangle([x+i*k, y+j*k, x+i*k+k-1, y+j*k+k-1], fill=c)
            x += 6*k

    def mid(self, y, s, c, k=1, shade=None):
        self.text((self.w-(len(s)*6*k-k))//2, y, s, c, k, shade)

    def title(self, y, s, k, top, foot, rim):
        x = (self.w-(len(s)*6*k-k))//2
        for dx in range(-1, 2):
            for dy in range(-1, 3):
                self.text(x+dx, y+dy, s, rim, k)
        for ch in s.upper():
            for j, row in enumerate(GLYPHS.get(ch, GLYPHS[' '])):
                for i in range(5):
                    if row >> (4-i) & 1:
                        self.d.rectangle([x+i*k, y+j*k, x+i*k+k-1, y+j*k+k-1], fill=mixc(top, foot, j/6))
            x += 6*k

    def big(self, k):
        return self.im.resize((self.w*k, self.h*k), 0)


def screen(name, w=112, h=144):
    def keep(f):
        @picture('scr_'+name, w, h)
        def _(p):
            q = Dots(w, h)
            f(q, 0)
            p.take(q.im)
        FRAMES[name] = f
        return f
    return keep


FRAMES = {}


@screen('patrol')
def _(q, t):
    for y in range(144):
        for x in range(112):
            q.im.putpixel((x, y), (16, 74, 108) if ((x+int(4*math.sin(y*.1))) >> 3 ^ y >> 3) & 1 else (22, 82, 116))
    r = Random(4)
    for _ in range(60):
        x, y = r.randrange(112), r.randrange(144)
        q.d.line([(x, y), (x+r.randrange(2, 6), y)], fill=(60, 140, 170))
    for s in (0, 1):
        for k in range(10):
            w = 6+r.randrange(12)
            q.d.rectangle([0 if s == 0 else 112-w, k*16, w if s == 0 else 112, k*16+15], fill=(112, 106, 98), outline=(150, 140, 122))
    q.put('launch', 58, 118)
    q.put('plane', 40, 52)
    q.put('plane', 66, 40)
    q.put('runner', 84, 70)
    q.put('barge', 30, 84)
    for y in (96, 78, 60):
        q.d.rectangle([54, y, 55, y+5], fill=YELLOW)
        q.d.rectangle([61, y, 62, y+5], fill=YELLOW)
    q.title(8, 'HARBOUR', 2, (120, 210, 255), (20, 70, 190), (10, 12, 40))
    q.title(26, 'PATROL', 2, YELLOW, RED, (60, 8, 20))


@screen('kelp')
def _(q, t):
    q.d.rectangle([0, 0, 112, 144], fill=(8, 18, 56))
    r = Random(9)
    for i in range(6):
        for j in range(8):
            x, y = 8+i*18, 44+j*13
            if r.random() < .55:
                q.d.rectangle([x, y, x+(16 if r.random() < .5 else 5), y+5], fill=(26, 112, 62), outline=(92, 176, 84))
            q.d.rectangle([x+8, y+8, x+9, y+9], fill=WHITE)
    q.put('diver0', 56, 96)
    q.put('eel0', 30, 70)
    q.put('crab0', 84, 122)
    q.put('jelly0', 84, 66)
    q.title(8, 'KELP', 3, (190, 255, 130), (20, 120, 60), (4, 30, 26))
    q.title(31, 'MAZE', 1, YELLOW, INKS['o'], (80, 30, 8))


@screen('road', 128, 112)
def _(q, t):
    for y in range(56):
        q.d.line([(0, y), (128, y)], fill=mixc((70, 50, 110), (250, 130, 80), y/56))
    q.d.ellipse([54, 36, 78, 60], fill=(255, 220, 120))
    for y in range(56, 112):
        k = (y-55)/57
        odd = int(5/(k+.05)) & 1
        q.d.line([(0, y), (128, y)], fill=(130, 92, 80) if odd else (120, 82, 74))
        w = 3+60*k
        q.d.line([(64-w*1.1, y), (64+w*1.1, y)], fill=WHITE if odd else RED)
        q.d.line([(64-w, y), (64+w, y)], fill=(76, 66, 82))
        if odd:
            q.d.line([(64-w*.03, y), (64+w*.03, y)], fill=WHITE)
    q.put('car', 64, 94)
    q.title(6, 'COAST ROAD', 2, (255, 240, 140), (240, 90, 40), (60, 14, 50))


# Four more titles nobody can play today: frames that the game turns over (city_rooms_c.cpp).
@screen('clipper')
def _(q, t):
    """Tea, wind, and who is first round the Horn."""
    for y in range(144):
        q.d.line([(0, y), (112, y)], fill=mixc((40, 90, 180), (190, 220, 240), min(1, y/80)) if y < 82 else mixc((24, 90, 140), (8, 30, 70), (y-82)/62))
    q.d.ellipse([80, 20, 98, 38], fill=(255, 240, 180))
    for k, (x, y, s) in enumerate(((78, 80, .55), (40, 98, 1.))):
        x += [0, 2, 4, 2][t]*(1 if k else -1)
        y += [0, 1, 0, -1][t]
        q.d.polygon([(x-30*s, y-6*s), (x+34*s, y-8*s), (x+26*s, y+7*s), (x-26*s, y+7*s)], fill=(90, 40, 30) if k else (40, 40, 60), outline=(20, 10, 10))
        for m in (-16, 2, 18):
            q.d.line([(x+m*s, y-6*s), (x+m*s, y-52*s)], fill=(70, 46, 30), width=2)
            for j in range(3):
                h, w = (16-j*2)*s, (11-j*2)*s
                yy = y-(12+j*14)*s
                q.d.polygon([(x+m*s-w, yy), (x+m*s+w+2, yy), (x+m*s+w*.9, yy-h*.8), (x+m*s-w*.9, yy-h*.8)], fill=WHITE if k else (220, 200, 180), outline=(150, 150, 150))
    r = Random(3)
    for _ in range(50):
        x, y = (r.randrange(120)+t*4) % 112, 84+r.randrange(60)
        q.d.line([(x, y), (x+4, y)], fill=(120, 190, 220))
    q.title(8, 'TEA', 3, WHITE, (240, 190, 90), (60, 20, 10))
    q.title(114, 'CLIPPER', 2, WHITE, (240, 190, 90), (60, 20, 10))
    if t % 2:
        q.mid(134, 'INSERT 20P', WHITE)


@screen('gull')
def _(q, t):
    """One is a gull. Below are people with chips."""
    for y in range(144):
        q.d.line([(0, y), (112, y)], fill=mixc((90, 180, 240), (230, 240, 250), y/110) if y < 110 else (210, 190, 140))
    q.d.rectangle([0, 98, 112, 110], fill=(70, 140, 180))
    for i in range(4):
        x = (i*30+t*3) % 124-6
        c = [RED, (60, 150, 90), YELLOW, (150, 80, 200)][i]
        q.d.rectangle([x, 116, x+8, 128], fill=c)
        q.d.ellipse([x+1, 108, x+7, 115], fill=INKS['s'])
        q.d.line([(x+2, 128), (x+2-(t % 2)*2, 136)], fill=INKS['B'], width=2)
        q.d.line([(x+6, 128), (x+6+(t % 2)*2, 136)], fill=INKS['B'], width=2)
        q.d.rectangle([x+9, 117, x+13, 121], fill=WHITE)
        q.d.rectangle([x+10, 114, x+12, 117], fill=YELLOW)
    y, f = [52, 58, 66, 58][t], [8, 2, -8, 0][t]
    q.d.polygon([(56, y), (30, y-f), (44, y+6)], fill=WHITE, outline=(150, 160, 170))
    q.d.polygon([(56, y), (82, y-f), (68, y+6)], fill=WHITE, outline=(150, 160, 170))
    q.d.ellipse([49, y-4, 63, y+12], fill=WHITE, outline=(150, 160, 170))
    q.d.polygon([(63, y+4), (71, y+7), (63, y+9)], fill=INKS['o'])
    q.d.rectangle([59, y+1, 60, y+2], fill=INKS['k'])
    q.title(6, 'GULL', 3, (255, 255, 255), (110, 180, 240), (10, 40, 90))
    q.title(30, 'STRIKE', 2, YELLOW, RED, (90, 10, 10))


@screen('dan')
def _(q, t):
    """Ladders, crates, a foreman who throws them."""
    q.d.rectangle([0, 0, 112, 144], fill=(16, 10, 34))
    for i, y in enumerate((52, 76, 100, 124)):
        a, b = (0, 100) if i % 2 == 0 else (12, 112)
        q.d.rectangle([a, y, b, y+5], fill=(210, 80, 40), outline=(120, 30, 20))
        for x in range(a, b, 8):
            q.d.line([(x, y+5), (x+4, y)], fill=(255, 170, 80))
        x = 88 if i % 2 == 0 else 20
        if i < 3:
            for z in range(y+6, y+24, 4):
                q.d.line([(x, z), (x+8, z)], fill=CYAN)
            q.d.line([(x, y+6), (x, y+23)], fill=CYAN)
            q.d.line([(x+8, y+6), (x+8, y+23)], fill=CYAN)
    for i, y in enumerate((44, 68, 92, 116)):
        x = (20+i*31+t*7*(1 if i % 2 == 0 else -1)) % 104
        q.d.rectangle([x, y, x+7, y+7], fill=INKS['t'], outline=INKS['N'])
    x, y = 60+[0, 2, 4, 2][t], 116
    q.d.rectangle([x, y, x+5, y+7], fill=(60, 120, 232))
    q.d.rectangle([x, y-5, x+5, y-1], fill=INKS['s'])
    q.d.rectangle([x-1, y-7, x+6, y-5], fill=YELLOW)
    q.d.rectangle([84, 34, 96, 51], fill=(90, 60, 40))
    q.d.rectangle([86, 28, 94, 34], fill=INKS['s'])
    q.d.rectangle([85, 25, 95, 28], fill=(60, 60, 70))
    q.title(4, 'DOCKYARD', 2, (255, 240, 120), (250, 110, 50), (90, 10, 40))
    q.title(20, 'DAN', 1, WHITE, CYAN, (10, 20, 60))


@screen('alley')
def _(q, t):
    """Two hats settle a matter."""
    for y in range(144):
        q.d.line([(0, y), (112, y)], fill=mixc((30, 14, 50), (170, 60, 60), y/90) if y < 90 else mixc((90, 60, 50), (40, 26, 30), (y-90)/54))
    r = Random(5)
    for i in range(7):
        h = r.randrange(24, 60)
        q.d.rectangle([i*17, 90-h, i*17+15, 90], fill=(34, 20, 46))
        for k in range(6):
            x, y = i*17+3+r.randrange(9), 90-h+4+r.randrange(h-6)
            q.d.rectangle([x, y, x+1, y+2], fill=YELLOW)
    for s, c in ((-1, (60, 110, 220)), (1, (210, 50, 50))):
        x, y = 56+s*17, 98+[0, 1, 0, -1][(t+(s > 0)) % 4]
        q.d.rectangle([x-6, y-6, x+6, y+14], fill=c)
        q.d.rectangle([x-4, y-16, x+4, y-7], fill=INKS['s'])
        q.d.rectangle([x-7, y-18, x+7, y-16], fill=INKS['k'])
        q.d.rectangle([x-4, y-23, x+4, y-18], fill=INKS['k'])
        q.d.rectangle([x-6, y+14, x-2, y+30], fill=(40, 40, 60))
        q.d.rectangle([x+2, y+14, x+6, y+30], fill=(40, 40, 60))
        reach = 14 if (t == 1 and s < 0) or (t == 3 and s > 0) else 7
        u, v = sorted((x-s*6, x-s*(6+reach)))
        q.d.rectangle([u, y-3, v, y+1], fill=INKS['s'])
    if t in (1, 3):
        q.text(44, 70, 'BIFF', YELLOW, 1, RED)
    for a, c, k in ((4, RED, .7), (60, CYAN, .45)):
        q.d.rectangle([a, 40, a+48, 45], fill=(40, 10, 10), outline=WHITE)
        q.d.rectangle([a+1, 41, a+1+46*k, 44], fill=c)
    q.title(5, 'KNUCKLE', 2, YELLOW, RED, (40, 0, 20))
    q.title(23, 'ALLEY', 2, WHITE, (120, 120, 240), (20, 0, 50))


OTHERS = ('clipper', 'gull', 'dan', 'alley')


@picture('cab_frames', 448, 288)
def _(p):
    """Four titles, two frames each: city_rooms_c.cpp turns them over."""
    for i, n in enumerate(OTHERS):
        for t in range(2):
            q = Dots(112, 144)
            FRAMES[n](q, t*2+1)
            p.im.paste(q.im, (i*112, t*144))


def marquee(name, words, a, b, back, small='', face='poster', w=320, h=88):
    @picture('mq_'+name, w, h)
    def _(p):
        for y in range(h):
            p.d.line([(0, y), (w, y)], fill=mixc(back[0], back[1], y/h))
        r = Random(len(words))
        for i in range(26):
            x, y, s = r.randrange(w), r.randrange(h), r.uniform(1, 3)
            p.d.ellipse([x-s, y-s, x+s, y+s], fill=mixc(back[1], (255, 255, 255), .5))
        p.words(words, (16, 8, w-16, h-(24 if small else 10)), face, a, shade=b)
        if small:
            p.words(small, (30, h-22, w-30, h-7), 'gill', (255, 255, 255))


marquee('patrol', 'HARBOUR PATROL', (255, 226, 110), (120, 16, 20), ((10, 40, 120), (30, 130, 190)), 'STOP  IN THE NAME OF THE TIDE')
marquee('kelp', 'KELP MAZE', (220, 255, 140), (10, 60, 40), ((6, 60, 70), (16, 120, 90)), '160 PEARLS  4 APPETITES', 'fat')
marquee('road', 'COAST ROAD', (255, 240, 160), (150, 20, 60), ((70, 30, 110), (250, 120, 60)), 'FIVE STAGES  ONE LIGHTHOUSE')
marquee('clipper', 'TEA CLIPPER', (255, 244, 214), (70, 30, 20), ((20, 60, 130), (120, 170, 210)), '', 'slab')
marquee('gull', 'GULL STRIKE', (255, 255, 255), (30, 70, 150), ((80, 170, 235), (200, 230, 250)), 'YOUR CHIPS ARE OURS')
marquee('dan', 'DOCKYARD DAN', (255, 230, 90), (120, 20, 30), ((40, 16, 70), (190, 60, 50)), '', 'fat')
marquee('alley', 'KNUCKLE ALLEY', (255, 214, 60), (90, 0, 20), ((20, 8, 40), (150, 30, 40)), 'HATS ON')


# ---------------------------------------------------------------------------------------------------- coppers, claws, reels
def coppers(name, words, a, b, ink, second):
    @picture(name, 336, 200)
    def _(p):
        for y in range(200):
            p.d.line([(0, y), (336, y)], fill=mixc(a, b, y/200))
        for i in range(24):                                 # rays
            u, v = math.tau*i/24, math.tau*(i+.5)/24
            p.d.polygon([(168, 110), (168+400*math.cos(u), 110+400*math.sin(u)), (168+400*math.cos(v), 110+400*math.sin(v))], fill=mixc(mixc(a, (255, 255, 255), .3), b, i % 3/3))
        p.words(words[0], (22, 10, 314, 96), 'fat', ink, shade=(255, 246, 200))
        p.words(words[1], (22, 92, 314, 176), 'fat', second, shade=(255, 246, 200))
        p.words('TWO PENCE ONLY', (70, 176, 266, 194), 'gill', mixc(ink, (0, 0, 0), .3))


coppers('penny_top', ('PENNY', 'FALLS'), (250, 190, 40), (230, 70, 40), (150, 20, 40), (30, 60, 150))
coppers('penny_top1', ('COPPER', 'CREEK'), (90, 210, 200), (20, 110, 170), (130, 40, 20), (30, 30, 110))
coppers('penny_top2', ('JUST ONE', 'MORE'), (250, 150, 190), (190, 50, 140), (90, 10, 90), (30, 40, 140))


@picture('penny_back', 256, 256)
def _(p):
    """The board behind the pegs: a pier by night."""
    for y in range(256):
        p.d.line([(0, y), (256, y)], fill=mixc((40, 30, 120), (240, 120, 130), y/190) if y < 190 else (30, 70, 140))
    for i in range(12):
        x = i*23
        p.d.rectangle([x, 176, x+3, 212], fill=(60, 30, 60))
    p.d.rectangle([0, 170, 256, 178], fill=(90, 50, 80))
    p.d.pieslice([90, 120, 166, 196], 180, 360, fill=(250, 210, 120))
    p.d.polygon([(122, 122), (134, 122), (128, 92)], fill=(250, 210, 120))
    for k in range(9):
        a = math.pi*k/8
        p.d.ellipse([124-34*math.cos(a), 156-34*math.sin(a), 130-34*math.cos(a), 162-34*math.sin(a)], fill=(255, 255, 255))
    r = Random(2)
    for _ in range(46):
        x, y = r.randrange(256), r.randrange(130)
        p.d.rectangle([x, y, x+1, y+1], fill=(255, 240, 200))
    p.words('ON THE EDGE', (40, 214, 216, 248), 'poster', (255, 220, 90))


@picture('penny_panel', 256, 220)
def _(p):
    p.d.rectangle([0, 0, 256, 220], fill=(236, 224, 190))
    p.border(8, (170, 40, 40), 5, 16)
    p.words('EVERY TIME\nTHE LAST TIME', (26, 24, 230, 122), 'slab', (170, 40, 40))
    p.words('Coins that stand on the edge\nstay on the edge', (30, 128, 226, 172), 'italic', (60, 50, 60))
    p.words('DO NOT LEAN ON THE GLASS', (30, 180, 226, 200), 'gill', (30, 60, 120))
    p.fade(.1, .2, 3)


@picture('cove_top', 768, 160)
def _(p):
    for y in range(160):
        p.d.line([(0, y), (768, y)], fill=mixc((10, 26, 60), (30, 110, 120), y/160))
    p.d.polygon([(0, 160), (0, 90), (70, 60), (150, 110), (240, 160)], fill=(20, 16, 26))
    p.d.polygon([(768, 160), (768, 70), (690, 50), (600, 120), (540, 160)], fill=(20, 16, 26))
    p.d.ellipse([350, -20, 420, 50], fill=(250, 240, 200))
    p.words("SMUGGLERS' COVE", (90, 22, 678, 116), 'poster', (255, 204, 70), shade=(120, 20, 20))
    p.words('PUSH FOR TWO PENCE   WE KEEP WHAT THE TIDE KEEPS', (140, 120, 628, 146), 'gill', (240, 240, 220))


@picture('crane_top', 336, 100)
def _(p):
    for y in range(100):
        p.d.line([(0, y), (336, y)], fill=mixc((250, 90, 150), (120, 40, 190), y/100))
    for i in range(12):
        p.d.ellipse([i*30-6, 84, i*30+18, 108], fill=(255, 200, 90))
    p.words('GRAB A GULL', (18, 6, 318, 76), 'fat', (255, 255, 255), shade=(90, 10, 80))


def fruit_face(name, words, small, back, ink, seed, empty=False):
    @picture(name, 208, 328)
    def _(p):
        """Glass of a fruit machine: ladders, promises, three windows (y .245 .. .455 from the foot)."""
        w, h = 208, 328
        for y in range(h):
            p.d.line([(0, y), (w, y)], fill=mixc(back[0], back[1], y/h))
        r = Random(seed)
        p.d.rounded_rectangle([8, 8, w-8, 70], 14, fill=mixc(back[0], (0, 0, 0), .5), outline=ink, width=3)
        p.words(words, (18, 12, w-18, 48), 'fat', ink, shade=(20, 0, 0))
        p.words(small, (22, 50, w-22, 64), 'gill', (255, 255, 255))
        cols = [(250, 70, 50), (250, 200, 50), (70, 200, 110), (70, 150, 250), (240, 110, 200)]
        for i in range(8):                                  # the ladder
            y = 78+i*13
            for s in (0, 1):
                x = 14+s*(w-28-54)
                c = cols[(i+s*2) % 5]
                p.d.rounded_rectangle([x, y, x+54, y+11], 4, fill=mixc(c, (255, 255, 255), .25) if r.random() < .6 else mixc(c, (0, 0, 0), .55))
                p.words(['20p', '40p', '80p', '1.20', '2.00', '3.00', '5.00', 'TEN'][7-i], (x+4, y+1, x+50, y+10), 'plain', (20, 10, 10))
        p.d.ellipse([w/2-26, 84, w/2+26, 136], fill=(255, 230, 120), outline=(180, 40, 30), width=4)
        p.words(['LUCKY', 'HI LO', 'NUDGE'][seed % 3], (w/2-22, 96, w/2+22, 124), 'poster', (180, 40, 30))
        for i in range(3):
            x = 22+i*57
            p.d.rectangle([x, 178, x+50, 246], fill=(26, 22, 20) if empty else (244, 240, 226), outline=(30, 20, 20), width=3)
            if empty:                                       # the game puts its reels there
                continue
            p.d.line([(x+4, 212), (x+46, 212)], fill=(200, 190, 170), width=1)
            q = r.randrange(3)
            c = (x+25, 212)
            if q == 0:
                p.d.ellipse([c[0]-15, c[1]-6, c[0]-1, c[1]+10], fill=(210, 20, 40))
                p.d.ellipse([c[0]+2, c[1]-3, c[0]+16, c[1]+13], fill=(210, 20, 40))
                p.d.line([(c[0]-8, c[1]-6), (c[0]+6, c[1]-20), (c[0]+9, c[1]-3)], fill=(40, 120, 50), width=3)
            elif q == 1:
                p.d.ellipse([c[0]-18, c[1]-11, c[0]+18, c[1]+11], fill=(250, 210, 40), outline=(190, 140, 20), width=2)
            else:
                p.words('7', (x+8, 184, x+44, 240), 'fat', (210, 30, 30))
        for i in range(5):
            p.d.rounded_rectangle([14+i*37, 258, 14+i*37+32, 276], 5, fill=cols[i] if r.random() < .7 else mixc(cols[i], (0, 0, 0), .5))
        p.words('Pays 74p in the pound.\nThe other 26p thanks you.', (24, 284, w-24, 318), 'gill', (255, 250, 230))


fruit_face('fruit_f0', 'HIGH WATER', 'TEN POUND JACKPOT', ((120, 10, 40), (40, 4, 50)), (255, 214, 80), 4)
fruit_face('fruit_f1', 'NUDGE COVE', 'OVER 18s ONLY', ((16, 40, 120), (8, 10, 50)), (120, 230, 255), 8)
fruit_face('fruit_f3', 'LAST ORDERS', 'TEN POUND JACKPOT', ((150, 60, 10), (60, 10, 20)), (255, 230, 120), 19, True)


@picture('change_sign', 512, 96)
def _(p):
    p.d.rectangle([0, 0, 512, 96], fill=(250, 214, 60))
    p.words('CHANGE', (90, 8, 422, 88), 'poster', (180, 20, 30))
    for x in (46, 466):
        p.d.ellipse([x-30, 18, x+30, 78], fill=(176, 100, 46), outline=(110, 56, 24), width=4)
        p.words('2', (x-18, 26, x+18, 70), 'slab', (110, 56, 24))


@picture('booth_rules', 160, 208)
def _(p):
    p.d.rectangle([0, 0, 160, 208], fill=(244, 240, 226))
    p.words('NO CHANGE\nFOR THE BUS', (12, 10, 148, 74), 'plain', (180, 20, 30))
    p.words('No notes over £20.\nNo foreign coins.\nNo washers, Kevin.', (12, 84, 148, 150), 'print', (30, 30, 60))
    p.words('THE MANAGEMENT', (24, 170, 136, 192), 'gill', INK)
    p.fade(.12, .2, 4)


@picture('over18', 224, 96)
def _(p):
    p.d.rectangle([0, 0, 224, 96], fill=(20, 18, 24))
    p.d.ellipse([10, 12, 82, 84], fill=(200, 26, 34))
    p.words('18', (22, 24, 70, 72), 'plain', (255, 255, 255))
    p.words('NO ONE UNDER\nEIGHTEEN BEYOND\nTHE FIRST STOOL', (92, 14, 214, 82), 'gill', (255, 232, 160))


@picture('hours_tide', 192, 224)
def _(p):
    p.d.rectangle([0, 0, 192, 224], fill=(24, 22, 60))
    p.border(6, (255, 90, 160), 3, 10)
    p.words('LUCKY TIDE', (18, 14, 174, 50), 'fat', (255, 214, 80))
    p.words('EVERY DAY\n10 TILL 10', (24, 58, 168, 118), 'plain', (255, 255, 255))
    p.words('Dogs may watch', (30, 126, 162, 150), 'print', (150, 230, 250))
    p.words('NO ROLLER SKATES\nNO CHIPS ON THE MACHINES', (22, 160, 170, 200), 'gill', (250, 190, 200))


@picture('photo_side', 384, 384)
def _(p):
    """The booth's outside: a sunburst, the price, four gulls for whoever has none of himself."""
    p.d.rectangle([0, 0, 384, 384], fill=(230, 60, 70))
    for i in range(16):
        a, b = math.tau*i/16, math.tau*(i+.5)/16
        p.d.polygon([(130, 210), (130+600*math.cos(a), 210+600*math.sin(a)), (130+600*math.cos(b), 210+600*math.sin(b))], fill=(240, 90, 80))
    p.words('PHOTOS', (20, 14, 364, 96), 'fat', (255, 250, 230), shade=(120, 10, 20))
    p.words('WHILE\nYOU\nBLINK', (20, 116, 220, 288), 'fat', (255, 224, 90), shade=(120, 10, 20))
    p.words('4 POSES  £2', (24, 312, 220, 356), 'plain', (255, 255, 255))
    x = 250
    p.d.rectangle([x, 110, x+100, 366], fill=(250, 250, 246))
    for i in range(4):
        y = 116+i*62
        p.d.rectangle([x+8, y, x+92, y+56], fill=[(120, 170, 200), (200, 170, 120), (140, 180, 140), (190, 140, 170)][i])
        p.d.ellipse([x+26, y+26, x+76, y+76], fill=(250, 250, 250))
        q = [(50, 24), (44, 20), (54, 26), (50, 12)][i]
        p.d.ellipse([x+q[0]-15, y+q[1]-13, x+q[0]+15, y+q[1]+15], fill=(255, 255, 255))
        s = -1 if i == 1 else 1
        p.d.polygon([(x+q[0]+13*s, y+q[1]-2), (x+q[0]+30*s, y+q[1]+4), (x+q[0]+12*s, y+q[1]+8)], fill=(240, 170, 40))
        p.d.ellipse([x+q[0]+5*s-3, y+q[1]-6, x+q[0]+5*s+3, y+q[1]], fill=(20, 20, 24))
    p.d.rectangle([x, 354, x+100, 384], fill=(230, 60, 70))


@picture('orbit_vend', 208, 416)
def _(p):
    """Orbit cola: the town's own."""
    for y in range(416):
        p.d.line([(0, y), (208, y)], fill=mixc((190, 20, 40), (90, 6, 40), y/416))
    p.d.ellipse([34, 90, 174, 230], fill=(250, 240, 230))
    p.d.ellipse([46, 102, 162, 218], fill=(200, 24, 44))
    p.d.arc([10, 120, 198, 200], 0, 360, fill=(250, 200, 60), width=9)
    p.d.chord([46, 102, 162, 218], 190, 350, fill=(200, 24, 44))
    p.words('Orbit', (40, 128, 168, 188), 'script', (255, 255, 255))
    p.words('ICE COLD', (30, 24, 178, 62), 'fat', (255, 255, 255))
    p.words('ONCE ROUND\nAND BACK AGAIN', (36, 252, 172, 306), 'gill', (255, 224, 170))
    p.words('45p', (60, 330, 148, 384), 'fat', (255, 224, 90))


@picture('puck_top', 192, 384)
def _(p):
    p.d.rectangle([0, 0, 192, 384], fill=(226, 238, 246))
    for y in range(8, 384, 12):
        for x in range(8, 192, 12):
            p.d.point([(x, y)], fill=(130, 150, 170))
    p.d.line([(0, 192), (192, 192)], fill=(220, 40, 50), width=5)
    p.d.ellipse([56, 152, 136, 232], outline=(40, 90, 200), width=4)
    for y in (0, 384):
        p.d.ellipse([46, y-50, 146, y+50], outline=(220, 40, 50), width=4)
    p.words('SLAP', (70, 172, 122, 212), 'poster', (40, 90, 200))
    for i in range(30):
        x, y = p.r.randrange(192), p.r.randrange(384)
        p.d.line([(x, y), (x+p.r.randrange(-40, 40), y+p.r.randrange(-60, 60))], fill=(206, 218, 228), width=1)


@tile('carpet_space')
def _(n):
    """Planets, comets, crumbs. Every arcade in the land had one like it, none this one."""
    im = Image.new('RGB', (n, n), (26, 16, 52))
    r = Random(12)
    cols = [(236, 60, 130), (40, 200, 210), (250, 190, 50), (120, 80, 230), (250, 110, 50), (90, 210, 110)]

    def around(f, x, y, s):                                 # it repeats: draw over every edge
        d = ImageDraw.Draw(im)
        for a in (-n, 0, n):
            for b in (-n, 0, n):
                f(d, x+a, y+b, s)
    spots = []
    for i in range(9):
        for _ in range(400):
            x, y, s = r.randrange(n), r.randrange(n), (52 if i < 2 else 34 if i < 5 else 24)
            if all(min(abs(x-u), n-abs(x-u))**2+min(abs(y-v), n-abs(y-v))**2 > ((s+t)*1.25)**2 for u, v, t in spots):
                break
        spots.append((x, y, s))
        c, e = cols[i % 6], cols[(i+2) % 6]
        tilt = r.uniform(-.7, .7)

        def planet(d, x, y, s, c=c, e=e, tilt=tilt, i=i):
            if i % 3 != 2:
                ring = [(x+1.75*s*math.cos(t)*math.cos(tilt)-.38*s*math.sin(t)*math.sin(tilt), y+1.75*s*math.cos(t)*math.sin(tilt)+.38*s*math.sin(t)*math.cos(tilt)) for t in np.linspace(0, math.tau, 40)]
                d.line(ring[:21], fill=e, width=6)
                d.ellipse([x-s, y-s, x+s, y+s], fill=c)
                d.chord([x-s, y-s, x+s, y+s], 20+i*9, 160+i*9, fill=mixc(c, (20, 10, 40), .45))
                d.ellipse([x-s*.5, y-s*.6, x-s*.1, y-s*.25], fill=mixc(c, (255, 255, 255), .5))
                d.line(ring[20:], fill=e, width=6)
            else:
                pts = [(x+(s if k % 2 == 0 else s*.42)*math.cos(math.pi*k/5+tilt), y+(s if k % 2 == 0 else s*.42)*math.sin(math.pi*k/5+tilt)) for k in range(10)]
                d.polygon(pts, fill=c)
                for q in range(4):
                    a = tilt+2.6+q*.18
                    d.line([(x+s*math.cos(a), y+s*math.sin(a)), (x+(s*2.1-q*8)*math.cos(a), y+(s*2.1-q*8)*math.sin(a))], fill=e, width=4)
        around(planet, x, y, s)
    for i in range(170):
        x, y, s, c = r.randrange(n), r.randrange(n), r.choice((2, 3, 5)), r.choice(cols)
        if i % 5 == 0:
            around(lambda d, x, y, s, c=c, a=r.random()*3: d.line([(x, y), (x+16*math.cos(a), y+16*math.sin(a)), (x+22*math.cos(a+.9), y+22*math.sin(a+.9))], fill=c, width=3), x, y, s)
        else:
            around(lambda d, x, y, s, c=c: d.ellipse([x-s, y-s, x+s, y+s], fill=c), x, y, s)
    g = np.random.default_rng(4)
    a = np.asarray(im, np.float32)*(.80+.40*g.random((n, n, 1)))
    return arr(a*(.72+.46*periodic(n, g, 3)[..., None]))


@tile('ceiling_star')
def _(n):
    g = np.random.default_rng(14)
    a = np.array([30, 26, 66], np.float32)*(.8+.4*periodic(n, g, 4)[..., None])
    im = arr(a)
    d = ImageDraw.Draw(im)
    r = Random(6)
    for i in range(70):
        x, y, s = r.randrange(6, n-6), r.randrange(6, n-6), r.choice((1, 1, 2, 3))
        d.ellipse([x-s, y-s, x+s, y+s], fill=r.choice(((250, 230, 170), (200, 210, 250), (250, 200, 220))))
    return im


assert INK and CREAM and GOLD and cloud and fascia and label and ImageFilter and np


@picture('canopy', 1024, 32)
def _(p):
    p.d.rectangle([0, 0, 1024, 32], fill=(120, 14, 44))
    x = 16
    for i, w in enumerate(('PENNY FALLS', 'CRANES', 'VIDEO', 'FRUIT', 'PRIZES', 'PHOTOS', 'CHANGE')):
        a = 150 if i == 0 else 118
        p.words(w, (x, 3, x+a-10, 29), 'plain', [(255, 224, 90), (255, 255, 255), (120, 230, 255)][i % 3], align='left')
        x += a+18
        p.d.polygon([(x-22, 8), (x-14, 16), (x-22, 24), (x-30, 16)], fill=(255, 90, 160))


@picture('keenest', 208, 272)
def _(p):
    """The board of the summer, in chalk."""
    p.d.rectangle([0, 0, 208, 272], fill=(30, 40, 38))
    p.words('THIS SUMMER', (14, 10, 194, 40), 'hand', (250, 230, 150))
    for i, (n, s) in enumerate((('WIN', 'PATROL 41 200'), ('TED', 'KELP 28 650'), ('KAZ', 'ROAD 33 900'), ('MUM', 'KELP 19 400'), ('JOE', 'gull 4'), ('ANN', 'cove 1 whelk'), ('DOG', 'asleep'))):
        p.words(n, (16, 48+i*28, 66, 72+i*28), 'hand', (240, 240, 235), align='left')
        p.words(s, (74, 50+i*28, 194, 72+i*28), 'print', (200, 220, 230), align='left')
    p.words('beat them and tell us', (20, 246, 188, 266), 'hand', (240, 150, 160))
    p.fade(.02, .3, 5)


@picture('staff_c', 128, 40)
def _(p):
    p.d.rectangle([0, 0, 128, 40], fill=(236, 230, 210))
    p.words('STAFF', (10, 5, 118, 35), 'gill', (120, 20, 30))


@picture('lost_c', 160, 208)
def _(p):
    p.d.rectangle([0, 0, 160, 208], fill=(238, 232, 214))
    p.words('LOST', (16, 8, 144, 48), 'poster', (180, 30, 40))
    p.words('One left roller skate.\nOne husband, brown coat,\nlast seen at the Cove.\n\nFOUND\nThe husband.', (12, 54, 148, 178), 'print', (30, 30, 60))
    p.words('ask at CHANGE', (24, 184, 136, 202), 'gill', (30, 60, 130))
    p.fade(.1, .2, 8)


def shrink(**sizes):
    """Drawn large, kept small: a place has one sheet."""
    from room_paint import PICTURES, Pen
    for n, (w, h) in sizes.items():
        f, W, H, k = PICTURES[n]

        def g(p, f=f, W=W, H=H, w=w, h=h, n=n):
            big = Pen(W, H, seed=sum(map(ord, n)))
            f(big)
            p.take(big.im.resize((w, h), 1))
        PICTURES[n] = g, w, h, k


shrink(**{'mq_'+n: (208, 57) for n in ('patrol', 'kelp', 'road', 'clipper', 'gull', 'dan', 'alley')}, **{n: (200, 119) for n in ('penny_top', 'penny_top1', 'penny_top2')},
       **{f'fruit_f{i}': (152, 240) for i in (0, 1, 3)}, penny_back=(176, 176), penny_panel=(176, 151), cove_top=(448, 93), crane_top=(248, 74), change_sign=(320, 60), booth_rules=(120, 156), over18=(180, 77),
       hours_tide=(136, 159), photo_side=(204, 204), orbit_vend=(132, 264), puck_top=(128, 256), keenest=(128, 167), lost_c=(128, 166))


# ==================================================================================================== the launderette
ORANGE, BROWN, BUTTER = (232, 106, 30), (84, 46, 26), (240, 220, 170)


@picture('amber_fascia', 1024, 92)
def _(p):
    p.d.rectangle([0, 0, 1024, 92], fill=(246, 236, 210))
    for i, c in enumerate((ORANGE, (240, 160, 50), BROWN)):          # three stripes that go round a corner, as all did in 1974
        y = 14+i*12
        p.d.rectangle([0, y, 250, y+8], fill=c)
        p.d.rectangle([774, y, 1024, y+8], fill=c)
    p.words('Amber', (262, 2, 520, 86), 'fat', ORANGE, shade=(255, 250, 230))
    p.words('LAUNDERETTE', (536, 24, 768, 66), 'gill', BROWN)
    p.words('SERVICE WASHES', (24, 58, 236, 84), 'gill', BROWN)
    p.words('DRY CLEANERS', (790, 58, 1000, 84), 'gill', BROWN)
    p.fade(.05, .12, 3)


@picture('washer_top', 320, 48)
def _(p):
    p.d.rectangle([0, 0, 320, 48], fill=(38, 40, 46))
    p.words('MERCATOR 11', (8, 6, 120, 24), 'gill', (230, 230, 226), align='left')
    p.words('HOT  WARM  COOL  WOOL', (8, 28, 130, 42), 'gill', (190, 190, 186), align='left')
    p.d.ellipse([146, 6, 182, 42], fill=(220, 220, 216), outline=(90, 90, 90), width=2)
    p.d.line([(164, 24), (174, 12)], fill=(30, 30, 30), width=3)
    for i, c in enumerate(((230, 60, 40), (70, 200, 90), (240, 190, 60))):
        p.d.ellipse([196+i*18, 18, 208+i*18, 30], fill=c)
    p.d.rectangle([256, 8, 312, 40], fill=(180, 182, 186), outline=(110, 110, 114), width=2)
    p.words('£1.40', (260, 12, 308, 36), 'plain', (160, 20, 24))


@picture('dryer_top', 320, 36)
def _(p):
    p.d.rectangle([0, 0, 320, 36], fill=ORANGE)
    p.words('SIROCCO', (8, 5, 120, 31), 'fat', (255, 246, 220))
    p.words('20p = 6 MINUTES', (134, 9, 270, 27), 'gill', (60, 20, 10))
    p.d.rectangle([282, 6, 312, 30], fill=(190, 190, 194), outline=(90, 90, 90), width=2)


@picture('powder_box', 96, 136)
def _(p):
    p.d.rectangle([0, 0, 96, 136], fill=(240, 120, 30))
    p.d.polygon([(48, 8), (60, 40), (92, 40), (66, 60), (76, 94), (48, 74), (20, 94), (30, 60), (4, 40), (36, 40)], fill=(255, 226, 80))
    p.words('BLISK', (8, 38, 88, 72), 'poster', (30, 60, 160), shade=(255, 255, 255))
    p.words('washes whiter\nthan it was', (10, 100, 86, 128), 'gill', (255, 255, 255))


@picture('radio_c_face', 160, 80)
def _(p):
    p.d.rectangle([0, 0, 160, 80], fill=(40, 40, 44))
    for x in range(8, 90, 5):
        p.d.line([(x, 10), (x, 70)], fill=(16, 16, 18), width=2)
    p.d.rectangle([98, 10, 152, 30], fill=(210, 196, 140))
    p.d.line([(128, 10), (128, 30)], fill=(200, 30, 30), width=2)
    p.words('97.1', (100, 34, 150, 48), 'plain', (230, 120, 40))
    for x in (112, 138):
        p.d.ellipse([x-9, 52, x+9, 70], fill=(180, 180, 184))


@picture('wash_steps', 256, 208)
def _(p):
    """How it is done, for sons."""
    p.d.rectangle([0, 0, 256, 208], fill=(250, 244, 226))
    p.border(4, ORANGE, 4, 8)
    p.words('HOW TO WASH', (18, 10, 238, 38), 'fat', ORANGE)
    for i, t in enumerate(('Look in the drum. Somebody did not.', 'Whites. Then colours. Never "and".', 'One cup of powder. One. Cup.', 'Shut the door until it hurts.', 'Go and sit down.')):
        y = 46+i*30
        p.d.ellipse([18, y, 42, y+24], fill=BROWN)
        p.words(str(i+1), (22, y+3, 38, y+21), 'plain', (255, 250, 236))
        p.words(t, (52, y+2, 240, y+22), 'gill', (50, 36, 30), align='left')
    p.fade(.1, .18, 6)


@picture('wash_rules', 176, 208)
def _(p):
    p.d.rectangle([0, 0, 176, 208], fill=(244, 236, 214))
    p.words('PLEASE DO NOT', (10, 8, 166, 34), 'plain', (180, 30, 30))
    p.words('dye\ndry the dog\nwash horse blankets\nsit on the folding table\nask when it will be mended', (12, 40, 164, 152), 'type', (40, 36, 40))
    p.words('LAST WASH 7.30\nThank you.  Mrs Amber', (16, 162, 160, 198), 'gill', BROWN)
    p.fade(.12, .2, 9)


@picture('out_of_order', 160, 112)
def _(p):
    p.d.rectangle([0, 0, 160, 112], fill=(248, 246, 238))
    p.words('OUT OF\nORDER', (10, 8, 150, 74), 'hand', (200, 20, 30))
    p.words('since Tuesday (which?)', (10, 80, 150, 102), 'hand', (30, 40, 110))


@picture('notices', 384, 256)
def _(p):
    """A cork board: rooms, kittens, a drummer."""
    p.cloudy((176, 128, 78), .3, 4)
    r = Random(8)
    cards = [('ROOM TO LET\nno drummers', (250, 246, 230)), ('KITTENS\nfree. please.', (250, 214, 220)), ('DRUMMER\nseeks room', (214, 230, 250)), ('PIANO\nyou collect\n3rd floor', (250, 240, 170)),
             ('LOST\nblack umbrella\nin rain', (238, 238, 234)), ('IRONING\n£4 a bag\nask Jean', (216, 244, 214)), ('BINGO\nWed 7.30\nSt Aldhelm', (250, 190, 110)), ('GUITAR LESSONS\nuntil you stop', (250, 246, 230)),
             ('FOUND\none sock\n(see box)', (250, 220, 180))]
    for i, (t, c) in enumerate(cards):
        x, y = 12+(i % 3)*124+r.randrange(8), 10+(i//3)*82+r.randrange(6)
        im = Image.new('RGB', (108, 68), c)
        d = ImageDraw.Draw(im)
        from room_paint import Pen
        q = Pen(108, 68, c)
        q.words(t, (6, 6, 102, 62), r.choice(('print', 'hand', 'type', 'plain')), (30, 30, 70) if i % 2 else (90, 20, 20))
        rot = q.im.convert('RGBA').rotate(r.uniform(-6, 6), expand=True, resample=Image.BICUBIC)
        p.im.paste(rot, (x, y), rot)
        p.d.ellipse([x+52, y+2, x+60, y+10], fill=r.choice(((220, 40, 40), (40, 90, 200), (240, 200, 40))))
        assert d


@picture('service_c', 320, 160)
def _(p):
    p.d.rectangle([0, 0, 320, 160], fill=BROWN)
    p.border(5, (240, 170, 60), 3, 6)
    p.words('SERVICE WASH', (16, 8, 304, 42), 'fat', (250, 180, 60))
    for i, (a, b) in enumerate((('One bag, washed, dried, folded', '£4.50'), ('The same with ironing', '£8.00'), ('Football team', '£16.00'), ('Curtains', 'ask'))):
        y = 50+i*26
        p.words(a, (18, y, 232, y+20), 'gill', (250, 240, 216), align='left')
        p.words(b, (240, y, 302, y+20), 'plain', (250, 200, 90), align='right')


@picture('powder_vend', 192, 320)
def _(p):
    p.d.rectangle([0, 0, 192, 320], fill=(236, 228, 206))
    p.d.rectangle([10, 10, 182, 60], fill=ORANGE)
    p.words('POWDER', (18, 14, 174, 56), 'fat', (255, 250, 230))
    for i, (n, c) in enumerate((('BLISK\n40p', (240, 120, 30)), ('PLOOM\nsoftener 30p', (140, 180, 230)), ('STARCH\n30p', (250, 250, 250)), ('BLISK\n40p', (240, 120, 30)))):
        x, y = 16+(i % 2)*84, 72+(i//2)*84
        p.d.rectangle([x, y, x+74, y+74], fill=c, outline=(110, 90, 70), width=2)
        p.words(n, (x+6, y+10, x+68, y+64), 'plain', (30, 40, 90))
    p.d.rectangle([20, 250, 172, 300], fill=(60, 58, 60))
    p.words('EXACT COINS', (30, 262, 162, 288), 'gill', (250, 220, 120))


@picture('change_c', 176, 224)
def _(p):
    p.d.rectangle([0, 0, 176, 224], fill=(50, 80, 120))
    p.words('CHANGE', (12, 10, 164, 52), 'plain', (255, 255, 255))
    p.words('£1  =  5 x 20p', (16, 60, 160, 84), 'gill', (250, 220, 120))
    p.d.rectangle([60, 100, 116, 128], fill=(190, 190, 194))
    p.d.rectangle([84, 104, 92, 124], fill=(10, 10, 12))
    p.words('It gives four.\nWe know.', (20, 146, 156, 200), 'hand', (255, 240, 200))


@picture('yours', 160, 56)
def _(p):
    p.d.rectangle([0, 0, 160, 56], fill=(250, 246, 232))
    p.words('YOURS?', (10, 2, 150, 38), 'hand', (190, 30, 40))
    p.words('one each. we counted.', (16, 38, 144, 54), 'print', (50, 50, 80))


@picture('poster_wash', 176, 240)
def _(p):
    p.d.rectangle([0, 0, 176, 240], fill=(250, 180, 50))
    for i in range(9):
        a = i*1.3
        x, y, s = 88+58*math.cos(a), 150+50*math.sin(a), 10+(i*7) % 18
        p.d.ellipse([x-s, y-s, x+s, y+s], fill=(255, 255, 255), outline=(150, 200, 240), width=3)
    p.words('OPEN 7 TILL 9', (12, 10, 164, 44), 'plain', BROWN)
    p.words('ALL WEEK', (24, 44, 152, 72), 'fat', (200, 40, 20))
    p.words('Bring a book.\nBring yours back.', (18, 116, 158, 176), 'italic', BROWN)


@tile('lino_amber')
def _(n):
    """Cream and brown squares, walked on since 1974, mopped as long."""
    g = np.random.default_rng(17)
    s = n//4
    y, x = np.mgrid[0:n, 0:n]
    dark = ((x//s+y//s) % 2)[..., None]
    a = np.where(dark, np.array([122, 78, 46], np.float32), np.array([206, 190, 154], np.float32))
    a = a*(.88+.24*periodic(n, g, 24, 3)[..., None])+(g.random((n, n, 1))-.5)*16
    e = np.minimum(np.minimum(x % s, s-1-x % s), np.minimum(y % s, s-1-y % s))[..., None]
    a = np.where(e < 2, a*.5, a)
    w = periodic(n, g, 3, 5)[..., None]
    return arr(a*(.62+.62*w))


# ==================================================================================================== the barber's
@picture('ball_fascia', 1024, 92)
def _(p):
    p.d.rectangle([0, 0, 1024, 92], fill=(50, 19, 22))
    p.words('BALLANTYNE', (250, 6, 774, 66), 'bodoni', GOLD, shade=(10, 4, 4))
    p.words('GENTLEMEN\'S  HAIRDRESSER', (290, 66, 734, 86), 'gill', (226, 206, 160))
    p.words('EST. 1931', (40, 26, 200, 66), 'bodoni', GOLD)
    p.words('HOT TOWELS', (824, 26, 984, 66), 'bodoni', GOLD)
    for x in (222, 802):
        p.d.line([(x, 14), (x, 78)], fill=GOLD, width=2)


def _head(d, x, y, s, kind, c):
    """A head from behind: hair and ears, nobody's face."""
    skin = (214, 170, 136)
    d.rectangle([x-s*.20, y+s*.38, x+s*.20, y+s*.72], fill=skin)
    d.polygon([(x-s*.62, y+s*.92), (x-s*.30, y+s*.62), (x+s*.30, y+s*.62), (x+s*.62, y+s*.92)], fill=(236, 236, 230))
    d.ellipse([x-s*.50, y-s*.06, x-s*.36, y+s*.20], fill=skin)
    d.ellipse([x+s*.36, y-s*.06, x+s*.50, y+s*.20], fill=skin)
    d.ellipse([x-s*.42, y-s*.55, x+s*.42, y+s*.50], fill=skin)
    top = {0: .10, 1: .22, 2: .40, 3: .62, 4: .30, 5: .05, 6: .46, 7: .74, 8: .16, 9: .34, 10: .56, 11: .24}[kind]
    d.pieslice([x-s*.45, y-s*.60, x+s*.45, y+s*.40], 180, 360, fill=c)
    d.rectangle([x-s*.42, y-s*.12, x+s*.42, y-s*.10+s*top*.7], fill=c)
    d.ellipse([x-s*.42, y-s*.30+s*top*.4, x+s*.42, y+s*top*.95], fill=c)
    if kind in (3, 7, 10):
        d.ellipse([x-s*.54, y-s*.40, x+s*.54, y+s*top*.9], fill=c)
    if kind == 5:
        d.rectangle([x-s*.10, y-s*.78, x+s*.10, y-s*.3], fill=c)
    d.line([(x, y-s*.55), (x+s*.05, y+s*top*.6)], fill=mixc(c, (255, 255, 255), .25), width=1)


@picture('styles', 288, 368)
def _(p):
    """Twelve ways to have it, faded to brown and blue."""
    p.d.rectangle([0, 0, 288, 368], fill=(232, 214, 176))
    p.words('HAIR STYLES FOR MEN', (14, 8, 274, 36), 'gill', (110, 40, 30))
    names = ['The Regular', 'The Squadron', 'The Continental', 'The Executive', 'Short, Polite', 'The Mistake', 'The Rover', 'The Lion', 'Father', 'The Bank', 'The Bass Player', 'Wedding']
    order = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11]
    cols = [(60, 40, 30), (30, 26, 24), (110, 70, 36), (80, 50, 34), (150, 110, 60), (40, 30, 28)]
    for i, n in enumerate(names):
        x, y = 50+(i % 4)*63, 82+(i//4)*106
        p.d.rectangle([x-28, y-38, x+28, y+34], fill=(200, 206, 196) if (i+i//4) % 2 else (214, 190, 160))
        _head(p.d, x, y, 36, order[i], cols[i % 6])
        p.words(f'{i+1} {n}', (x-31, y+37, x+31, y+50), 'gill', (70, 40, 30))
    x, y = 50, 82+2*106
    p.d.line([(x-30, y-36), (x+30, y+34)], fill=(170, 30, 30), width=3)
    p.d.line([(x+30, y-36), (x-30, y+34)], fill=(170, 30, 30), width=3)
    p.words('13 as you were', (190, 340, 280, 360), 'hand', (60, 60, 80))
    a = np.asarray(p.im, np.float32)
    p.take(arr(a*.62+np.array([224, 204, 160], np.float32)*.38))
    p.fade(.12, .2, 7)


def pennant(name, club, back, ink, year):
    @picture(name, 208, 128)
    def _(p):
        p.d.rectangle([0, 0, 208, 128], fill=back)
        p.d.rectangle([0, 0, 14, 128], fill=ink)
        p.words(club, (22, 40, 140, 78), 'slab', ink)
        p.words(year, (24, 80, 84, 98), 'gill', ink)
        g = np.random.default_rng(4)
        p.take(arr(np.asarray(p.im, np.float32)*(.8+.3*g.random((128, 208, 1)))))


pennant('pennant_r', 'ROVERS', (150, 24, 30), (246, 240, 220), '1963')
pennant('pennant_p', 'ATHLETIC', (24, 44, 100), (250, 210, 80), '1971')
pennant('pennant_k', 'KINGSMERE', (240, 236, 220), (150, 24, 30), 'CUP')


@picture('team63', 288, 192)
def _(p):
    """Eleven men and a ball, too long ago for anybody to have a face."""
    p.cloudy((150, 146, 136), .3, 2)
    p.d.rectangle([0, 120, 288, 192], fill=(96, 98, 88))
    for row, n, y in ((0, 6, 66), (1, 5, 104)):
        for i in range(n):
            x = 144+(i-(n-1)/2)*44
            p.d.rectangle([x-14, y, x+14, y+34], fill=(66, 62, 62))
            for s in range(-12, 13, 8):
                p.d.rectangle([x+s, y, x+s+3, y+34], fill=(206, 202, 194))
            p.d.ellipse([x-9, y-22, x+9, y+2], fill=(190, 184, 174))
            p.d.pieslice([x-10, y-24, x+10, y-2], 180, 360, fill=(50, 46, 46))
            if row:
                p.d.rectangle([x-13, y+34, x+13, y+48], fill=(214, 210, 202))
    p.d.ellipse([132, 146, 156, 170], fill=(120, 96, 76), outline=(60, 50, 44), width=2)
    p.words('KINGSMERE ROVERS 1963.  Lost the Final.', (18, 172, 270, 188), 'gill', (226, 222, 210))
    p.take(p.im.filter(ImageFilter.GaussianBlur(.6)))
    p.fade(.2, .2, 3)


@picture('prices_b', 176, 224)
def _(p):
    p.d.rectangle([0, 0, 176, 224], fill=(30, 26, 28))
    p.border(5, GOLD, 2, 6)
    p.words('PRICES', (20, 12, 156, 40), 'bodoni', GOLD)
    for i, (a, b) in enumerate((('Haircut', '3.50'), ('Pensioners', '2.50'), ('Boys', '2.50'), ('Shave', '3.00'), ('Beard', '2.00'), ('Advice', 'free'))):
        y = 50+i*25
        p.words(a, (18, y, 112, y+20), 'gill', (240, 232, 214), align='left')
        p.words(b, (118, y, 158, y+20), 'plain', GOLD, align='right')
    p.words('no credit since 1958', (24, 200, 152, 214), 'italic', (200, 190, 170))


def mag(name, title, line, back, ink, draw):
    @picture(name, 144, 200)
    def _(p):
        p.d.rectangle([0, 0, 144, 200], fill=back)
        draw(p)
        p.words(title, (6, 4, 138, 44), 'poster', ink, shade=mixc(back, (0, 0, 0), .6))
        p.words(line, (10, 160, 134, 192), 'gill', ink)
        p.fade(.12, .25, len(title))


mag('mag0', 'ANGLER', 'THE TENCH\nWHAT DOES IT WANT?', (70, 120, 110), (255, 246, 210),
    lambda p: (p.d.ellipse([28, 84, 108, 124], fill=(60, 80, 40)), p.d.polygon([(104, 104), (130, 84), (130, 124)], fill=(60, 80, 40)), p.d.ellipse([40, 94, 48, 102], fill=(240, 230, 120))))
mag('mag1', 'TORQUE', 'WE DRIVE A VAN\nACROSS NORFOLK', (190, 60, 40), (255, 236, 90),
    lambda p: (p.d.rectangle([24, 86, 120, 128], fill=(236, 236, 230)), p.d.rectangle([96, 92, 116, 108], fill=(60, 90, 120)), p.d.ellipse([34, 118, 58, 142], fill=(24, 24, 26)), p.d.ellipse([90, 118, 114, 142], fill=(24, 24, 26))))
mag('mag2', 'SHED', 'FORTY PAGES\nOF CREOSOTE', (110, 80, 50), (250, 240, 214),
    lambda p: (p.d.polygon([(26, 92), (72, 56), (118, 92)], fill=(60, 40, 30)), p.d.rectangle([34, 92, 110, 146], fill=(150, 104, 60)), p.d.rectangle([60, 104, 84, 146], fill=(70, 46, 30))))

for _i, (_b, _k, _t, _u) in enumerate((((226, 224, 190), (30, 80, 50), 'BAY\nRUM', 'No. 4'), ((40, 34, 30), (226, 190, 110), 'Lotion', 'for the scalp'), ((180, 30, 40), (250, 244, 230), 'STYPTIC', 'it will sting'),
                                       ((236, 214, 160), (120, 40, 30), 'Brilliant', 'shine & hold'))):
    label(f'tonic{_i}', 96, 88, _b, _k, _t, _u, 'bodoni', None, _i)


@picture('calendar97', 144, 200)
def _(p):
    p.d.rectangle([0, 0, 144, 200], fill=(240, 236, 224))
    p.d.rectangle([0, 0, 144, 96], fill=(120, 170, 200))
    p.d.polygon([(0, 96), (0, 70), (60, 50), (144, 78), (144, 96)], fill=(80, 130, 80))
    p.d.polygon([(60, 78), (96, 78), (90, 88), (66, 88)], fill=(150, 40, 40))
    p.d.polygon([(76, 40), (76, 76), (98, 76)], fill=(250, 250, 244))
    p.words("STRAKER'S YARD 1997", (8, 98, 136, 116), 'gill', (120, 30, 30))
    for i in range(31):
        x, y = 10+(i % 7)*18, 120+(i//7)*15
        p.words(str(i+1), (x, y, x+15, y+12), 'light', (40, 40, 50))
    p.d.ellipse([82, 133, 100, 148], outline=(200, 30, 30), width=2)


@picture('hours_b', 128, 168)
def _(p):
    p.d.rectangle([0, 0, 128, 168], fill=(236, 226, 200))
    p.words('OPEN\nTuesday to Saturday\n9 to half past 5', (8, 10, 120, 84), 'bodoni', (70, 20, 24))
    p.words('Mondays:\nfishing', (14, 92, 114, 150), 'italic', (40, 40, 60))
    p.fade(.12, .2, 6)


@picture('clip63', 128, 168)
def _(p):
    """A cutting from the Courier: still a sore point."""
    p.d.rectangle([0, 0, 128, 168], fill=(222, 210, 176))
    p.words('KINGSMERE COURIER', (6, 4, 122, 18), 'old', (40, 34, 30))
    p.words('OFFSIDE!', (6, 20, 122, 48), 'roman', (30, 26, 24))
    p.words('Eleven thousand saw it. One man did not.', (8, 48, 120, 60), 'italic', (40, 34, 30))
    p.d.rectangle([10, 64, 66, 110], fill=(150, 142, 124))
    p.d.ellipse([32, 74, 44, 86], fill=(70, 64, 58))
    p.lines((72, 64, 120, 110), 9, (90, 80, 70), 1)
    p.lines((10, 116, 120, 160), 9, (90, 80, 70), 1)
    p.fade(.2, .3, 8)


@picture('bout', 152, 224)
def _(p):
    """A boxing bill nobody took down."""
    p.d.rectangle([0, 0, 152, 224], fill=(236, 200, 90))
    p.words('BOXING', (8, 4, 144, 44), 'poster', (170, 24, 30))
    p.words('PIER PAVILION  FRI 9 MAY', (10, 46, 142, 60), 'gill', (30, 26, 30))
    p.words('"DUSTY" HARGREAVE', (8, 66, 144, 92), 'slab', (30, 26, 30))
    p.words('v', (60, 92, 92, 110), 'italic', (170, 24, 30))
    p.words('THE GREAT ENRICO', (8, 110, 144, 136), 'slab', (30, 26, 30))
    p.words('(of Cleethorpes)', (20, 136, 132, 150), 'italic', (30, 26, 30))
    p.words('TEN ROUNDS\nor until tea', (16, 156, 136, 196), 'plain', (170, 24, 30))
    p.lines((20, 202, 132, 218), 3, (60, 50, 40), 1)
    p.fade(.2, .3, 9)


@tile('lino_check')
def _(n):
    """Black and white, and what falls on it."""
    g = np.random.default_rng(27)
    s = n//4
    y, x = np.mgrid[0:n, 0:n]
    dark = ((x//s+y//s) % 2)[..., None]
    a = np.where(dark, np.array([34, 32, 34], np.float32), np.array([214, 208, 192], np.float32))
    m = periodic(n, g, 6, 6)
    vein = np.exp(-(np.abs(m-.5)/.012)**2)[..., None]
    a = a*(1-vein*.4)+np.array([128, 124, 118], np.float32)*vein*.4
    e = np.minimum(np.minimum(x % s, s-1-x % s), np.minimum(y % s, s-1-y % s))[..., None]
    a = np.where(e < 1.5, a*.55+20, a)
    im = arr(a*(.72+.44*periodic(n, g, 3, 5)[..., None]))
    d = ImageDraw.Draw(im)
    r = Random(3)
    for _ in range(26):                                     # scuffs
        u, v, t = r.randrange(n), r.randrange(n), r.random()*3
        d.arc([u, v, u+r.randrange(20, 70), v+r.randrange(20, 70)], int(t*60), int(t*60)+r.randrange(20, 60), fill=(90, 86, 82), width=2)
    return im


shrink(amber_fascia=(1024, 92), washer_top=(256, 38), dryer_top=(256, 29), notices=(320, 213), powder_vend=(144, 240), poster_wash=(132, 180))
