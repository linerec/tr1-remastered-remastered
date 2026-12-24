"""What is printed, scratched and woven in the council tower: the lift, the notices, Stan's things."""
import math

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from room_paint import arr, cloud, etching, periodic, picture, tile


@tile('carpet_seventies')
def _(n):
    """Orange and brown circles, bought in 1974 to last."""
    im = Image.new('RGB', (n, n), (92, 52, 28))
    d = ImageDraw.Draw(im)
    q = n//2
    for cx in (0, q, n):
        for cy in (0, q, n):
            for r, c in ((.46, (168, 92, 34)), (.36, (64, 36, 22)), (.26, (206, 138, 54)), (.13, (92, 52, 28))):
                d.ellipse([cx-q*r, cy-q*r, cx+q*r, cy+q*r], fill=c)
    g = np.random.default_rng(14)
    a = np.asarray(im.filter(ImageFilter.GaussianBlur(1.4)), np.float32)*(.74+.5*g.random((n, n, 1)))
    return arr(a*(.78+.4*periodic(n, g, 3)[..., None]))


@tile('lino_kitchen')
def _(n):
    g = np.random.default_rng(15)
    y, x = np.mgrid[0:n, 0:n]
    k = n//4
    c = ((x//k+y//k) % 2)[..., None]
    a = np.array([176, 160, 128], np.float32)*c+np.array([120, 96, 70], np.float32)*(1-c)
    return arr(a*(.84+.3*periodic(n, g, 6)[..., None]))


@tile('paper_stan')
def _(n):
    """Woodchip under cream, gone the colour of tea."""
    g = np.random.default_rng(16)
    h = np.zeros((n, n), np.float32)
    for _i in range(1500):
        x, y, l, a = g.integers(0, n), g.integers(0, n), g.integers(3, 9), g.random()*3.1
        for t in range(l):
            h[int(y+t*math.sin(a)) % n, int(x+t*math.cos(a)) % n] = 1
    s = np.roll(h, -1, 0)-np.roll(h, 1, 0)+np.roll(h, -1, 1)-np.roll(h, 1, 1)
    return arr(np.array([212, 198, 164], np.float32)*(1+.10*s[..., None])*(.88+.22*periodic(n, g, 3)[..., None]))


@tile('curtain')
def _(n):
    im = Image.new('RGB', (n, n), (54, 86, 120))
    d = ImageDraw.Draw(im)
    for i in range(3):
        for j in range(3):
            x, y = (i+.5*(j % 2))*n/3+n/8, j*n/3+n/7
            for ox in (0, -n):
                X = x+ox
                d.polygon([(X-36, y+10), (X+38, y+10), (X+26, y+26), (X-26, y+26)], fill=(226, 214, 184))
                d.polygon([(X, y-40), (X, y+6), (X+28, y+6)], fill=(200, 90, 60))
                d.polygon([(X-4, y-30), (X-4, y+6), (X-24, y+6)], fill=(226, 214, 184))
    g = np.random.default_rng(17)
    return arr(np.asarray(im, np.float32)*(.8+.4*g.random((n, n, 1))))


@picture('tower_name', 512, 74)
def _(p):
    p.d.rectangle([0, 0, 512, 74], fill=(40, 74, 110))
    p.words('KESTREL HOUSE', (14, 8, 498, 48), 'gill', (240, 240, 232))
    p.words('CITY OF KINGSMERE HOUSING  1966   Flats 1 - 104', (14, 50, 498, 68), 'gillr', (220, 226, 232))


@picture('entry_phone', 96, 288)
def _(p):
    p.cloudy((150, 152, 150), .2, 3)
    for i in range(3):
        for j in range(8):
            p.d.rounded_rectangle([10+i*28, 60+j*25, 32+i*28, 78+j*25], 4, fill=(210, 206, 190), outline=(60, 60, 60))
    for y in range(12, 46, 6):
        p.d.line([(18, y), (78, y)], fill=(40, 40, 42), width=2)
    p.words('OUT OF ORDER', (6, 262, 90, 280), 'plain', (150, 24, 20))


@picture('no_ball', 256, 172)
def _(p):
    p.d.rectangle([0, 0, 256, 172], fill=(228, 224, 210))
    p.border(6, (30, 50, 90), 4)
    p.words('NO BALL GAMES', (18, 20, 238, 74), 'gill', (30, 50, 90))
    p.words('By order, Director of Housing', (18, 80, 238, 104), 'gillr', (30, 50, 90))
    p.words('OK then', (90, 108, 230, 158), 'print', (30, 30, 34))
    p.fade(.1, .3, 4)


@picture('stairs_word', 128, 40)
def _(p):
    p.d.rectangle([0, 0, 128, 40], fill=(232, 230, 220))
    p.words('STAIRS', (8, 4, 120, 36), 'gill', (30, 30, 34))


def _floor(name, text):
    @picture(name, 128, 48)
    def _(p):
        p.d.rectangle([0, 0, 128, 48], fill=(20, 8, 6))
        p.words(text, (8, 4, 120, 44), 'type', (255, 90, 30))


_floor('floor_g', 'G')
_floor('floor_14', '14')


@picture('lift_door', 192, 512)
def _(p):
    g = np.random.default_rng(6)
    grain = np.repeat(g.random((1, 192, 1)), 512, 0)*.12
    p.take(arr(np.array([146, 150, 150], np.float32)*(.84+grain+.2*cloud(192, 512, g)[..., None])))
    r = p.r
    for _i in range(70):
        x, y = r.uniform(0, 192), r.uniform(120, 512)
        p.d.line([(x, y), (x+r.uniform(-24, 24), y+r.uniform(-40, 40))], fill=(176, 180, 180) if r.random() < .5 else (104, 108, 108), width=1)
    p.words('DAZ', (30, 250, 110, 290), 'print', (112, 116, 116))
    p.words('ROVERS', (60, 320, 176, 350), 'hand', (108, 112, 112))


@picture('lift_buttons', 96, 420)
def _(p):
    p.cloudy((168, 170, 168), .16, 8)
    n = 17
    for i in range(n+1):
        c, r = i % 2, i//2
        x, y = 28+c*40, 396-r*40
        burnt = i in (3, 8, 9)
        p.d.ellipse([x-14, y-14, x+14, y+14], fill=(60, 44, 34) if burnt else (226, 222, 208), outline=(60, 60, 60), width=2)
        if not burnt:
            p.words('G' if i == 0 else str(i), (x-11, y-9, x+11, y+9), 'gill', (30, 30, 34))


@picture('lift_plate', 256, 138)
def _(p):
    p.cloudy((176, 178, 176), .14, 9)
    p.words('8 PERSONS  630 kg', (14, 14, 242, 50), 'gill', (30, 30, 34))
    p.words('In case of breakdown press the bell\nand wait. Somebody will come.', (14, 56, 242, 100), 'gillr', (30, 30, 34))
    p.words('they did. eventually', (40, 102, 236, 132), 'print', (30, 40, 110))


@picture('lift_tag', 384, 160)
def _(p):
    p.cloudy((166, 168, 166), .14, 10)
    p.words('KESTREL MOB', (12, 20, 372, 96), 'script', (120, 30, 90))
    p.words('(both of us)', (120, 104, 300, 146), 'print', (30, 40, 110))


@picture('tag_a', 512, 176)
def _(p):
    p.cloudy((206, 196, 158), .1, 11)
    p.words('SHAZ 4 KEV', (14, 10, 380, 90), 'print', (40, 60, 130))
    p.words('NOT ANY MORE', (120, 96, 498, 166), 'print', (150, 30, 40))


def note(name, head, body, back=(236, 232, 216), ink=(26, 26, 30), face='gill'):
    @picture(name, 192, 240)
    def _(p):
        p.d.rectangle([0, 0, 192, 240], fill=back)
        p.words(head, (10, 12, 182, 84), face, ink)
        p.words(body, (12, 92, 180, 220), 'gillr' if face == 'gill' else 'print', ink)
        p.d.ellipse([90, 3, 100, 13], fill=(180, 30, 30))
        p.fade(.08, .16, len(head))


note('note_lift', 'LIFTS', 'One lift will be out of\nuse Tuesday while the\nother one is mended.\nResidents above the 6th\nare asked to be patient\nor fit.')
note('note_rent', 'RENT OFFICE\nOPEN FRIDAYS', 'Ground floor, Alder Rd.\nBring your book and,\nif possible, the rent.', (214, 226, 236))
note('note_bingo', 'BINGO', 'Thursday 7.30\nCommunity Room\nFlask welcome\nCaller: Maureen\n(she has new batteries)', (250, 214, 90), (120, 20, 30))
note('note_cat', 'FOUND', 'One cat.\nSays it is yours.\nIt is on the 9th.\nIt pressed the button.', (244, 240, 230), (30, 40, 120), 'print')


@picture('flat_number', 96, 64)
def _(p):
    p.d.rectangle([0, 0, 96, 64], fill=(196, 160, 80))
    p.words('83', (12, 6, 84, 58), 'serif', (40, 26, 14))


@picture('logbook', 448, 320)
def _(p):
    """Both pages of an open ledger: what came in, what went out, and when he had his tea."""
    p.d.rectangle([0, 0, 448, 320], fill=(236, 230, 210))
    for y in range(28, 316, 14):
        p.d.line([(6, y), (442, y)], fill=(176, 194, 210), width=1)
    p.d.rectangle([220, 0, 228, 320], fill=(196, 188, 166))
    left = ['Sat 29 March', '0610 PILOT CUTTER out', '0655 in: M.V. TERN, coal', ' 11 min late', '0740 fog, nothing', '0815 fog, still', '0905 lifted. Tug AVOCET', '1012 the ferry. on time.',
            ' (wrote to them)', '1130 dredger. hoppers full', '1300 egg', '1345 crane 4 idle AGAIN', '1410 red funnel, unknown']
    right = ['1500 unknown is the LODE', ' Riga. timber. well well', '1620 rain', '1655 wind sw 6', '1730 lights. all of them', '1815 the ferry out', '1900 Doreen rang', '2010 comet, over the', ' gasworks. two tails',
             '2145 tide 5.9 as forecast', '2200 nothing owed']
    for i, t in enumerate(left):
        p.words(t, (12, 14+i*22, 214, 34+i*22), 'print', (30, 40, 110), 17, 'left')
    for i, t in enumerate(right):
        p.words(t, (236, 14+i*22, 438, 34+i*22), 'print', (30, 40, 110), 17, 'left')


@picture('receiver', 256, 96)
def _(p):
    p.d.rectangle([0, 0, 256, 96], fill=(36, 38, 40))
    p.d.rectangle([14, 14, 150, 46], fill=(14, 40, 20))
    p.words('156.800', (20, 16, 144, 44), 'type', (120, 255, 140))
    p.words('CH 16  PORT', (14, 54, 150, 72), 'gillr', (200, 200, 190))
    for x in (182, 226):
        p.d.ellipse([x-18, 30, x+18, 66], fill=(70, 72, 74), outline=(150, 150, 150))
        p.d.line([(x, 48), (x+8, 34)], fill=(230, 230, 230), width=3)


@picture('chart', 640, 448)
def _(p):
    """The harbour as the sailors have it: soundings, leading lines, and pencil."""
    p.d.rectangle([0, 0, 640, 448], fill=(226, 232, 226))
    g = np.random.default_rng(20)
    h = cloud(640, 448, g, 2, 4)
    y, x = np.mgrid[0:448, 0:640]
    land = (h+.0009*(300-x)+.0006*(y-220)) > .62
    deep = (h+.0009*(300-x)+.0006*(y-220)) < .42
    a = np.asarray(p.im, np.float32).copy()
    a[land] = (226, 204, 146)
    a[deep] = (178, 208, 220)
    edge = land ^ np.roll(land, 1, 0) | land ^ np.roll(land, 1, 1)
    a[edge] = (60, 50, 40)
    p.take(arr(a))
    r = p.r
    for _i in range(210):
        u, v = r.uniform(10, 630), r.uniform(10, 438)
        if not land[int(v), int(u)]:
            p.words(str(r.randint(2, 19)), (u-7, v-5, u+7, v+5), 'gillr', (70, 80, 96), 10)
    p.d.line([(60, 60), (420, 330)], fill=(150, 40, 120), width=1)
    p.d.ellipse([500, 40, 610, 150], outline=(150, 40, 120), width=1)
    for i in range(36):
        t = math.radians(i*10)
        p.d.line([(555+48*math.cos(t), 95+48*math.sin(t)), (555+55*math.cos(t), 95+55*math.sin(t))], fill=(150, 40, 120), width=1)
    p.words('KINGSMERE HARBOUR\nAND APPROACHES', (28, 372, 260, 424), 'roman', (30, 30, 34))
    p.words('my crane', (300, 210, 380, 232), 'print', (40, 60, 150))
    p.d.line([(338, 232), (330, 260)], fill=(40, 60, 150), width=2)
    p.fade(.08, .1, 21)


@picture('stan_crane', 256, 192)
def _(p):
    """1971: a cabin forty metres up, somebody waving."""
    t = np.linspace(0, 1, 192)[:, None, None]
    p.take(arr((np.array([150, 170, 176])*(1-t)+np.array([206, 196, 168])*t)*np.ones((192, 256, 1))))
    d = p.d
    for x in (86, 150):
        d.line([(x, 192), (x+8, 60)], fill=(70, 60, 52), width=5)
    d.line([(20, 62), (236, 44)], fill=(70, 60, 52), width=8)
    d.rectangle([100, 62, 140, 96], fill=(150, 60, 40), outline=(50, 40, 36))
    d.rectangle([106, 68, 134, 84], fill=(200, 210, 210))
    d.ellipse([114, 70, 124, 80], fill=(200, 150, 120))
    d.line([(124, 80), (138, 66)], fill=(60, 70, 110), width=4)
    p.fade(.2, .2, 5)


@picture('stan_gang', 320, 236)
def _(p):
    """Berth 4, the last day of the hand-worked quay: backs, caps, a hook; the faces have faded."""
    p.take(etching(320, 236, 91, 'ship', (70, 60, 50), (196, 180, 150)))
    r = p.r
    for i in range(11):
        x, y = 18+i*28+r.uniform(-4, 4), 128+10*(i % 2)
        c = r.choice([(66, 56, 46), (88, 76, 60), (50, 46, 42)])
        p.d.ellipse([x-15, y, x+15, y+90], fill=c)
        p.d.ellipse([x-8, y-17, x+8, y+2], fill=(176, 146, 112))
        p.d.pieslice([x-11, y-20, x+11, y+0], 180, 360, fill=c)
    p.take(p.im.filter(ImageFilter.GaussianBlur(1.3)))
    p.words('No. 4 GANG   31 October 1974', (16, 212, 304, 230), 'gill', (240, 232, 210))
    p.fade(.24, .24, 7)


@picture('stan_wife', 144, 192)
def _(p):
    """A woman on a beach with her back to us and her hat on."""
    t = np.linspace(0, 1, 192)[:, None, None]
    p.take(arr((np.array([130, 176, 200])*(1-t)+np.array([220, 206, 160])*t)*np.ones((192, 144, 1))))
    d = p.d
    d.rectangle([0, 84, 144, 112], fill=(90, 140, 160))
    d.polygon([(56, 188), (88, 188), (84, 100), (60, 100)], fill=(214, 90, 90))
    d.ellipse([56, 70, 88, 104], fill=(120, 74, 44))
    d.ellipse([44, 66, 100, 84], fill=(236, 220, 170), outline=(170, 150, 100))
    d.ellipse([58, 56, 86, 76], fill=(236, 220, 170))
    p.fade(.2, .12, 8)


@picture('fridge_door', 256, 432)
def _(p):
    p.cloudy((228, 226, 214), .05, 12)
    p.d.rectangle([24, 40, 130, 190], fill=(250, 248, 240), outline=(180, 176, 160))
    p.words('MARCH 1997', (30, 46, 124, 66), 'gill', (150, 30, 30))
    for i in range(31):
        c, r = (i+5) % 7, (i+5)//7
        p.words(str(i+1), (30+c*13, 72+r*18, 42+c*13, 86+r*18), 'gillr', (30, 30, 34), 11)
    p.d.ellipse([92, 144, 110, 162], outline=(40, 60, 150), width=2)
    p.words('Doreen\n4pm', (138, 60, 240, 116), 'print', (40, 60, 150))
    p.d.rectangle([142, 150, 236, 230], fill=(250, 236, 120))
    p.words('gas man\nTHURS', (148, 156, 230, 224), 'print', (30, 30, 34))
    p.d.rectangle([40, 230, 150, 330], fill=(120, 170, 210))
    p.d.polygon([(50, 330), (90, 260), (140, 330)], fill=(90, 120, 90))
    p.words('Wish you were\nhere instead', (44, 336, 210, 380), 'hand', (30, 40, 110))
    for x, y, c in ((76, 36, (200, 40, 40)), (188, 146, (40, 120, 200)), (94, 226, (240, 180, 40))):
        p.d.ellipse([x-7, y-7, x+7, y+7], fill=c)


@picture('stan_calendar', 160, 230)
def _(p):
    p.d.rectangle([0, 0, 160, 230], fill=(244, 240, 228))
    p.d.rectangle([0, 0, 160, 110], fill=(60, 100, 140))
    p.d.polygon([(20, 92), (140, 92), (128, 108), (34, 108)], fill=(170, 50, 40))
    p.d.rectangle([96, 66, 122, 92], fill=(236, 232, 220))
    p.words('SHIP CHANDLERS SINCE 1884', (6, 4, 154, 20), 'gill', (240, 240, 232))
    for i in range(31):
        c, r = (i+5) % 7, (i+5)//7
        p.words(str(i+1), (10+c*20, 122+r*17, 28+c*20, 136+r*17), 'gillr', (30, 30, 34), 11)


@picture('stan_tide', 256, 190)
def _(p):
    """The tide table he keeps by hand."""
    p.d.rectangle([0, 0, 256, 190], fill=(226, 232, 236))
    p.words('HIGH WATER, KINGSMERE BAR', (12, 6, 244, 26), 'gill', (30, 50, 90))
    x = np.arange(12, 246)
    y = 96-30*np.sin(x*.105)*(1+.35*np.sin(x*.011))
    p.d.line(list(zip(x.tolist(), y.tolist())), fill=(40, 90, 150), width=2)
    for i in range(7):
        p.words(('S', 'M', 'T', 'W', 'T', 'F', 'S')[i], (14+i*33, 146, 40+i*33, 164), 'print', (30, 40, 110))
        p.words(f'{4.9+.3*((i*3) % 5):.1f}', (14+i*33, 164, 42+i*33, 182), 'print', (30, 40, 110))


@picture('mat_14', 192, 108)
def _(p):
    p.cloudy((120, 92, 60), .3, 13)
    p.border(6, (60, 44, 30), 4)
    p.words('OH, IT IS YOU', (20, 34, 172, 76), 'gill', (44, 32, 24))
