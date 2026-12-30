"""Ceramic glazes, carriage fabrics and printed matter. Lantern line, 1997."""
import math
import numpy as np
from PIL import Image
from room_paint import tile, picture, Pen, flags, mixc, INK, PAPER, GOLD, CREAM

NAMES = ('HIGH STREET', 'STATION SQUARE', 'BEACON HALT')
GREEN, CLARET, NIGHT = (15, 75, 72), (124, 34, 32), (14, 29, 40)


def glaze(key, c):
    @tile('ku_'+key)
    def _(n):
        p = Pen(n, n, (124, 119, 103))
        for y in range(8):
            for i in range(-1, 4):
                x, t = i*128+y%2*64, y*64
                base = mixc(c, INK, p.r.uniform(.01, .14))
                p.d.rounded_rectangle([x+1, t+1, x+127, t+63], 6, fill=mixc(base, INK, .33))
                p.d.rounded_rectangle([x+2, t+2, x+125, t+60], 5, fill=mixc(base, CREAM, .28))
                p.d.rounded_rectangle([x+5, t+5, x+124, t+59], 3, fill=base)
                p.d.line([x+7, t+4, x+121, t+4], mixc(base, CREAM, .44), 2)
        return p.im


for key, c in zip(('ivory', 'jade', 'wine', 'soot'), ((235, 230, 201), (34, 124, 110), (156, 46, 36), (61, 66, 64))):
    glaze(key, c)


@tile('ku_flags')
def _(n):
    return flags(n, 9, 4, (152, 141, 123), .18, gap=(68, 54, 43), joint=3)


@tile('ku_plush')
def _(n):
    p = Pen(n, n, (23, 48, 77))
    for y in range(-1, 9):
        for x in range(-1, 9):
            a, b = x*64+y%2*32, y*64
            for d, c in ((30, (53, 125, 131)), (22, NIGHT), (13, (228, 129, 56) if x%2 else (182, 48, 43))):
                p.d.polygon([(a-d, b), (a, b-d), (a+d, b), (a, b+d)], c)
            p.d.line((a-16, b+32, a+16, b+32), CREAM, 3)
    ar = np.asarray(p.im, float)
    ar *= np.random.default_rng(9).uniform(.68, 1.18, (n, n, 1))
    ar[::3] *= .75
    return Image.fromarray(ar.clip(0, 255).astype('uint8'))


def sign(key, title, bg=NIGHT, fg=CREAM, face='gill', w=448, h=88):
    @picture('ku_'+key, w, h)
    def _(p):
        p.d.rectangle([0, 0, w, h], bg)
        p.border(4, fg, 2)
        p.words(title, (12, 10, w-12, h-10), face, fg)


for i, c in enumerate((CLARET, GREEN, NIGHT)):
    sign(str(i), NAMES[i], c, CREAM, 'serif', 720, 116)
    sign('head'+str(i), NAMES[i], CREAM, c, 'caps', 640, 98)
for key, title in [('lift', 'L I F T    ·    18 PERSONS'), ('steps', 'STAIRS    48 STEPS'), ('way', 'WAY OUT   ›   LIFTS  &  STAIRS'),
                   ('gap', 'M I N D   T H E   G A P'), ('shut', 'PRIVATE   ·   K U R'), ('ban', 'NO  SMOKING'), ('ticket', 'T I C K E T S'),
                   ('phone', 'TELEPHONE'), ('fire', 'F I R E'), ('choc', 'Cocoa Caramels'), ('fare', 'SINGLE   45p'), ('rail', 'KINGSMERE   UNDERGROUND')]:
    sign(key, title, CLARET if key in ('ban', 'fire', 'choc') else NIGHT, CREAM, 'serif' if key in ('choc', 'rail') else 'gill', 944 if key == 'rail' else 420)
sign('k', 'K', (241, 195, 110), NIGHT, 'serif', 144, 180)


@picture('ku_map', 704, 256)
def _(p):
    p.border(6, GREEN, 5)
    p.words('KINGSMERE    ·    LANTERN LINE', (30, 18, 674, 58), 'caps', GREEN)
    p.d.line([(98, 143), (252, 143), (294, 101), (606, 101)], CLARET, 15)
    for x, y, i in [(98, 143, 0), (606, 101, 1)]:
        p.d.polygon([(x-16, y+19), (x-16, y-10), (x, y-25), (x+16, y-10), (x+16, y+19)], NIGHT)
        p.words('K', (x-11, y-12, x+11, y+13), 'serif', GOLD)
        p.words(NAMES[i], (x-76, y+24, x+76, y+53), 'gill', INK)
    p.words('FIRST   05.00      •      LAST   00.30      •      SINGLE   45p', (95, 209, 609, 234), 'gill', CLARET)


def panel(i, m):
    @picture(f'ku_dot{i}{m}', 520, 80)
    def _(p):
        a = Pen(130, 20, (0, 0, 0))
        a.words((' '+NAMES[1-i]+'   '+('DUE' if not m else str(m)+' MIN')) if m<16 else 'SERVICE ENDED',
                (1, 1, 129, 19), 'plain', (255, 255, 255))
        p.d.rectangle((0, 0, 520, 80), (4, 3, 2))
        for y, x in zip(*np.where(np.asarray(a.im)[:, :, 0]>70)):
            p.d.ellipse((x*4, y*4, x*4+2, y*4+2), (195, 99, 19))


for i in range(2):
    for m in range(17):
        panel(i, m)


def poster(i):
    @picture('ku_art'+str(i), 288, 432)
    def _(p):
        sea, land, sun = ((GREEN, NIGHT, (248, 145, 64)), (CLARET, (61, 54, 78), GOLD))[i]
        p.d.rectangle((0, 0, 288, 432), sea)
        p.d.ellipse((90, 68, 266, 244), sun)
        for j in range(17):
            x = j*18
            y = 236-34*math.sin(j*.43)-p.r.randrange(40)
            p.d.rectangle((x, y, x+20, 314), land)
            p.d.polygon([(x, y), (x+10, y-16), (x+20, y)], land)
            for v in range(int(y)+10, 290, 15):
                if p.r.random()<.54:
                    p.d.rectangle((x+4, v, x+10, v+8), CREAM)
        for j in range(16):
            y = 314+j*4
            x = 175+p.r.randrange(-25, 25)
            p.d.line((x-j*2-5, y, x+j*2+5, y), sun, 2)
        p.words(('LOW TIDE', 'CITY LIGHTS')[i], (16, 16, 272, 60), 'poster', CREAM)
        p.words(('WALK THE ESTUARY', 'LATE TRAINS ON FRIDAYS')[i], (12, 389, 276, 413), 'gill', CREAM)
        p.border(4, CREAM, 4)
        p.fade(.08, .09)


poster(0)
poster(1)

@picture('ku_clock', 256, 256)
def _(p):
    p.d.rectangle((0, 0, 256, 256), NIGHT)
    p.d.ellipse((5, 5, 251, 251), CREAM, GOLD, 6)
    for j in range(60):
        a = j*math.pi/30
        p.d.line([(128+r*math.sin(a), 128-r*math.cos(a)) for r in (110, 94 if j%5==0 else 104)], NIGHT, 5 if j%5==0 else 2)
    p.words('K . U . R .', (76, 68, 180, 96), 'caps', NIGHT)


@picture('ku_chalk', 352, 372)
def _(p):
    p.cloudy((38, 51, 48), .33, 11)
    p.words('TRAIN SERVICE', (20, 26, 332, 77), 'print', CREAM)
    p.d.line((25, 85, 326, 90), CREAM, 2)
    p.words('First   05.00\nLast   00.30\n\n45p   single', (24, 112, 328, 271), 'hand', CREAM)
    p.words('Mind the draught!', (18, 303, 334, 352), 'print', GOLD)
    p.fade(.16, .13)


sign('closed', 'STATION CLOSED\nUNTIL FURTHER NOTICE', (46, 55, 48), CREAM, 'print', 448, 210)
sign('dance', 'PIER PAVILION\nDANCES\nEVERY SATURDAY NIGHT  1957', (192, 159, 91), CLARET, 'poster', 296, 356)
sign('tag', 'E. PYM    ·    1934', GOLD, INK, 'type', 214, 54)
sign('slip', 'BEACON HALT   2D\nOLD QUAY    RETURN', (210, 160, 110), INK, 'type', 180, 86)
sign('paper', 'THE COURIER   ·   19 JAN 1962\nGALE TAKES PIER ROOF', PAPER, INK, 'roman', 322, 176)
sign('seal', 'Sealed Feb 1962   E.P.', (101, 78, 64), PAPER, 'hand', 360, 74)
