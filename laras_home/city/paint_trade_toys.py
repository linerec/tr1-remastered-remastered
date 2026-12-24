"""Printed matter of Tolliver's Toys (places_trade.py): games nobody else ever sold, kits for things that stand in this very town, and
what Mrs Finnis has written on cards. The rules of Last Boat Home are Harold's (src/city_rooms_trade_toys.inl plays it)."""
import math

import numpy as np
from PIL import Image, ImageDraw

from paint_trade_video import Art
from room_paint import arr, mixc, periodic, picture, tile

RED, GOLD, CREAM, GREEN, NAVY, INK = (166, 26, 30), (226, 176, 74), (248, 240, 220), (30, 92, 62), (28, 46, 96), (36, 30, 34)


@picture('tt_fascia', 1024, 108)
def _(p):
    p.cloudy(RED, .14, 4)
    p.d.rectangle([7, 7, 1016, 100], outline=GOLD, width=3)
    for x in (24, 1000):
        for y in (22, 86):
            p.d.ellipse([x-6, y-6, x+6, y+6], fill=GOLD)
    p.words("TOLLIVER'S", (150, 16, 574, 92), 'fat', GOLD, shade=(70, 8, 10))
    p.words('TOYS', (600, 16, 800, 92), 'fat', CREAM, shade=(70, 8, 10))
    p.words('NOELLE FINNIS\nMODELS & GAMES', (822, 28, 992, 82), 'caps', GOLD)
    p.d.ellipse([62, 24, 122, 84], fill=GOLD)                 # a top, spinning
    p.d.polygon([(92, 92), (70, 50), (114, 50)], fill=CREAM)
    p.d.rectangle([89, 16, 95, 46], fill=CREAM)
    p.d.ellipse([68, 42, 116, 58], fill=NAVY)


def flat(name, w, h, title, sub, back, ink, art=None, face='fat', at=(.06, .06, .94, .42), edge=None):
    """The lid of a box: a picture as wide as it likes, a name, a promise."""
    def make(p):
        a = Art(w, h, sum(map(ord, name)))
        a.sky(*back) if isinstance(back[0], tuple) else a.sky(back)
        if art:
            art(a)
        t = a.t
        a.words(title, at[0], at[1]*t, at[2], at[3]*t, face, ink, edge=edge)
        if sub:
            a.box(0, t*.85, 1, t, (250, 246, 232))
            a.words(sub, .05, t*.87, .95, t*.97, 'gillr', INK)
        a.d.rectangle([0, 0, a.im.width-1, a.im.height-1], outline=(255, 255, 255), width=5)
        p.take(a.im.resize((w, h), Image.LANCZOS))
    picture(name, w, h)(make)


def _boat(a):
    a.poly([(0, .52), (1, .52), (1, 1), (0, 1)], (30, 90, 130))
    for x, s in ((.22, .5), (.50, .7), (.78, .4)):
        a.poly([(x-.12*s, .56), (x+.14*s, .56), (x+.09*s, .56+.09*s), (x-.08*s, .56+.09*s)], (200, 40, 40))
        a.box(x-.03*s, .56-.09*s, x+.06*s, .56, CREAM)
        a.box(x, .56-.16*s, x+.025*s, .56-.09*s, INK)


def _pie(a):
    a.disc(.5, .56, .24, (214, 150, 80), .10)
    a.disc(.5, .53, .20, (236, 180, 100), .08)
    a.poly([(.5, .53), (.72, .50), (.66, .60)], (120, 30, 40))
    for x in (.16, .86):
        a.man(x, .70, .34, INK, 1, .3)


def _round(a):
    a.disc(.5, .55, .26, (90, 94, 98), .13)
    a.disc(.5, .55, .12, (110, 170, 80), .06)
    for i in range(5):
        t = i*1.256
        a.box(.5+.19*math.cos(t)-.03, .55+.095*math.sin(t)-.02, .5+.19*math.cos(t)+.03, .55+.095*math.sin(t)+.02, ((220, 50, 40), (250, 210, 60), (60, 110, 200), (240, 240, 240), (60, 160, 80))[i])


def _queue(a):
    for i in range(8):
        a.man(.08+i*.11, .68-.01*i, .30-.012*i, ((60, 60, 90), (120, 40, 50), (40, 90, 70), (90, 70, 50))[i % 4], i % 3 == 1)
    a.box(.90, .36, .98, .62, (240, 200, 90))


def _tide(a):
    for i in range(4):
        a.poly([(0, .50+.07*i), (.25, .47+.07*i), (.5, .50+.07*i), (.75, .47+.07*i), (1, .50+.07*i), (1, 1), (0, 1)], ((70, 150, 190), (50, 120, 170), (40, 96, 150), (30, 70, 120))[i])
    a.man(.62, .58, .26, INK, 0, 1.)
    a.poly([(.20, .50), (.38, .50), (.34, .62), (.24, .62)], (230, 190, 90))


def _herring(a):
    for i, (x, y) in enumerate(((.30, .50), (.55, .58), (.72, .46))):
        a.disc(x, y, .12, ((120, 150, 170), (150, 170, 180), (90, 120, 150))[i], .045)
        a.poly([(x-.10, y), (x-.18, y-.05), (x-.18, y+.05)], (90, 110, 130))
        a.disc(x+.07, y-.01, .010, INK)


def _fog(a):
    for i in range(9):
        a.disc(.1+.1*i, .5+.04*math.sin(i*2), .16, (226-3*i, 228-3*i, 230-3*i), .09)


def _steps(a):
    """The Minster's west tower, cut open, so that one sees all of them."""
    a.poly([(.30, .98), (.30, .40), (.70, .40), (.70, .98)], (214, 190, 146))
    a.poly([(.30, .40), (.36, .28), (.42, .40), (.58, .40), (.64, .28), (.70, .40)], (176, 148, 104))
    a.box(.345, .46, .655, .98, (70, 50, 44))
    for i in range(4):
        y = .94-.12*i
        q = [(.36, y), (.64, y-.10)] if i % 2 == 0 else [(.64, y), (.36, y-.10)]
        a.line(q, (240, 214, 150), .014)
        for j in range(9):
            t = j/8
            x, z = q[0][0]+(q[1][0]-q[0][0])*t, q[0][1]+(q[1][1]-q[0][1])*t
            a.line([(x, z-.012), (x, z+.014)], (250, 230, 180), .006)
    a.man(.52, .75, .13, (200, 50, 40), 0, .4)
    a.man(.42, .93, .13, (60, 90, 150), 1, .1)


GAMES = [('tt_g0', 'LAST BOAT HOME', 'The tide takes one from each', ((150, 200, 220), (230, 220, 180)), NAVY, _boat), ('tt_g1', "WHO ATE THE\nPIE AT NELL'S?", 'For three to six suspects', ((250, 220, 160), (240, 180, 120)), (120, 30, 40), _pie),
         ('tt_g2', 'ROUND THE RINGWAY', 'Now with a second exit', ((170, 220, 170), (120, 190, 140)), (20, 70, 40), _round), ('tt_g3', 'THE CHEAP STREET\nQUEUE', 'You were here first', ((240, 230, 210), (220, 200, 180)), (60, 40, 90), _queue),
         ('tt_g4', 'BEAT THE TIDE\nTO MOLE END', 'It has not lost yet', ((250, 210, 170), (250, 180, 150)), (30, 60, 110), _tide), ('tt_g5', 'THIRTEEN HERRINGS', 'Cards, and one card too many', ((230, 236, 236), (190, 210, 216)), (30, 50, 70), _herring),
         ('tt_g6', 'KINGSMERE FOG', '1000 pieces, all of them grey', ((206, 210, 212), (180, 186, 190)), (90, 96, 104), _fog), ('tt_g7', 'UP THE MINSTER', '211 steps. Then 211 steps.', ((250, 200, 60), (250, 150, 50)), (120, 40, 30), _steps)]
for _n, _t, _s, _b, _i, _a in GAMES:
    flat(_n, 176, 132, _t, _s, _b, _i, _a)


def _tug(a):
    a.poly([(.10, .62), (.92, .58), (.86, .76), (.18, .76)], (40, 60, 80))
    a.box(.36, .46, .62, .61, CREAM)
    a.box(.44, .30, .52, .46, (200, 50, 40))
    a.poly([(0, .74), (1, .74), (1, 1), (0, 1)], (60, 130, 160))


def _pavilion(a):
    a.box(.10, .56, .90, .72, CREAM)
    for x in (.22, .5, .78):
        a.disc(x, .54, .10, (90, 160, 160), .12)
    for i in range(12):
        a.box(.12+.065*i, .72, .135+.065*i, .86, INK)
    a.poly([(0, .84), (1, .84), (1, 1), (0, 1)], (60, 130, 160))


def _omnibus(a):
    a.box(.16, .36, .84, .76, (190, 30, 34), .02)
    for j in (0, 1):
        for i in range(5):
            a.box(.20+.125*i, .41+.17*j, .30+.125*i, .51+.17*j, (200, 226, 236))
    for x in (.30, .70):
        a.disc(x, .77, .055, INK)


def _light(a):
    a.poly([(.42, .82), (.46, .38), (.54, .38), (.58, .82)], CREAM)
    for i in range(3):
        a.poly([(.425+.012*i, .74-.14*i), (.575-.012*i, .74-.14*i), (.57-.012*i, .67-.14*i), (.43+.012*i, .67-.14*i)], (200, 40, 40))
    a.box(.45, .30, .55, .38, (250, 220, 100))
    a.poly([(.55, .33), (1, .22), (1, .44)], (255, 244, 180))


for _n, _t, _s, _b, _a in (('tt_k0', "STEAM TUG\n'PATIENCE'", '1:72   61 parts and glue', ((170, 206, 220), (230, 226, 200)), _tug), ('tt_k1', 'KINGSMERE\nPIER', '4,000 parts. Take leave.', ((250, 200, 160), (230, 226, 200)), _pavilion),
                           ('tt_k2', 'OMNIBUS\nNo. 14', '1:43   Two will come at once', ((206, 220, 226), (170, 176, 180)), _omnibus), ('tt_k3', 'KINGSMERE\nLIGHT', 'With working dark', ((40, 50, 90), (90, 100, 140)), _light)):
    flat(_n, 160, 104, _t, _s, _b, (250, 246, 236) if _n == 'tt_k3' else NAVY, _a, 'slab', (.04, .05, .66, .40))


def card(name, w, h, lines, back=(250, 246, 230), ink=INK, border=RED):
    @picture(name, w, h)
    def _(p):
        p.cloudy(back, .05, len(name))
        p.border(4, border, 3)
        y, total = h*.07, sum(q for _, q in lines)
        for t, q in lines:
            hh = h*.86*q/total
            big = t.startswith('#')
            p.words(t[1:] if big else t, (w*.07, y, w*.93, y+hh*.94), 'fat' if big else 'print', border if big else ink)
            y += hh


card('tt_noegg', 190, 130, (('#NO EGGS', 1.3), ('We have asked. They are\non a ship. The ship is\nbeing fed twice a day.', 2.)))
card('tt_free', 210, 120, (('#THINGS THAT\nDO NOT NEED YOU', 2.), ('Tops, tins, a duck. They can wait.', .9)), border=GREEN)
card('tt_hospital', 230, 150, (("#DOLLS' HOSPITAL", 1.2), ('Eyes, arms, voices.\nBears seen on Thursdays.\nVisiting at any time.', 2.4)), border=NAVY)
card('tt_harold', 220, 110, (('#HAROLD\'S LINE', 1.2), ('It goes all the way round,\nand then it goes round again.', 1.8)), border=GREEN)
card('tt_open', 150, 100, (('#OPEN', 1.6), ('Come in. Touch things.', .8)))
card('tt_closed', 150, 100, (('#SHUT', 1.6), ('They are asleep.', .8)), border=NAVY)
card('tt_horse', 170, 90, (('#NOT FOR SALE', 1.), ('He has been told.', .8)))
card('tt_wobble', 150, 80, (('#MARBLES', 1.), ('2p each, or win one', .8)), border=GREEN)


@picture('tt_board', 512, 384)
def _(p):
    """Last Boat Home, the board: three quays, a harbour, a way out. Harold drew it on the back of a wallpaper roll in 1968."""
    a = Art(512, 384, 5)
    a.sky((104, 170, 190), (74, 140, 172), (50, 108, 146))
    for i in range(26):
        x, y = a.r.random(), a.r.uniform(.04, .72)
        a.line([(x, y), (x+.03, y-.006), (x+.06, y)], (150, 200, 212), .004)
    land, stone = (226, 206, 150), (190, 180, 162)
    a.poly([(0, 0), (.12, 0), (.10, .75), (0, .75)], land)
    a.poly([(.12, 0), (.145, 0), (.125, .75), (.10, .75)], stone)
    for i, (name, n) in enumerate((('FISH', 3), ('COAL', 4), ('FERRY', 5))):
        y = .10+.195*i
        a.box(.10, y-.050, .80, y-.012, stone)
        a.box(.10, y-.050, .80, y-.043, (228, 220, 204))
        a.words(name, .014, y-.035, .096, y+.020, 'gill', (120, 60, 40))
        for j in range(n):
            a.disc(.215+.125*j, y+.055, .040, (66, 126, 158))
            a.arc(.215+.125*j, y+.055, .040, 0, 360, (236, 240, 232), .004)
    a.poly([(1, 0), (.93, 0), (.95, .26), (1, .28)], land)
    a.poly([(1, .75), (.92, .75), (.945, .50), (1, .48)], land)
    a.line([(.86, .60), (.88, .38), (.985, .38)], (246, 240, 214), .006)
    a.poly([(1., .38), (.965, .362), (.965, .398)], (246, 240, 214))
    a.words('OUT', .885, .30, .955, .35, 'gill', (246, 240, 214))
    a.words('LAST BOAT HOME', .15, .665, .62, .735, 'fat', (250, 240, 200), edge=(30, 70, 100))
    a.words('TAKE WHAT YOU LIKE FROM ONE QUAY.  OR THE TIDE HAS ONE FROM EACH.  WHO TAKES THE LAST BOAT IS HOME.', .15, .634, .80, .660, 'gillr', (240, 240, 226))
    a.disc(.775, .69, .040, (246, 240, 214))
    for i in range(8):
        t = i*math.pi/4
        a.poly([(.775+.036*math.cos(t), .69+.036*math.sin(t)), (.775+.010*math.cos(t+.8), .69+.010*math.sin(t+.8)), (.775+.010*math.cos(t-.8), .69+.010*math.sin(t-.8))], (170, 50, 40) if i == 6 else (60, 80, 100))
    p.take(a.im.resize((512, 384), Image.LANCZOS))


@picture('tt_drawers', 256, 160)
def _(p):
    """Behind the counter: forty drawers, each with its word."""
    words = ('EYES blue', 'EYES brown', 'EYES odd', 'NOSES', 'WHEELS 1"', 'WHEELS 2"', 'WHEELS lost', 'SPRINGS', 'KEYS', 'KEYS of what', 'STRING', 'MORE string', 'EARS L', 'EARS R', 'VOICES', 'VOICES sad', 'STUFFING', 'BUTTONS', 'SCREWS',
             'WHICH screw?', 'FUSES', 'COUPLINGS', 'SMOKE oil', 'TAILS', 'HOOVES', 'WINGS', 'SAILS', 'FLAGS', 'BELLS', 'DICE', 'DICE loaded', 'PATIENCE')
    p.d.rectangle([0, 0, 256, 160], fill=(96, 64, 42))
    for j in range(8):
        for i in range(4):
            x, y = i*64, j*20
            p.d.rectangle([x+1, y+1, x+62, y+18], fill=(152, 108, 72), outline=(112, 76, 48))
            p.d.rectangle([x+6, y+4, x+48, y+15], fill=(244, 236, 214))
            p.words(words[(j*4+i) % len(words)], (x+7, y+4, x+47, y+15), 'print', INK, 12)
            p.d.ellipse([x+52, y+7, x+58, y+13], fill=GOLD)


@picture('tt_face', 64, 64)
def _(p):
    """A painted face for wood: two dots and no opinion."""
    p.d.rectangle([0, 0, 64, 64], fill=(240, 206, 170))
    for x in (22, 42):
        p.d.ellipse([x-4, 24, x+4, 33], fill=INK)
    p.d.arc([22, 30, 42, 46], 20, 160, fill=(170, 60, 60), width=3)
    for x in (13, 51):
        p.d.ellipse([x-5, 35, x+5, 43], fill=(236, 168, 150))


@picture('tt_abc', 128, 32)
def _(p):
    for i, (c, b) in enumerate((('A', (200, 50, 50)), ('B', (50, 100, 170)), ('C', (230, 170, 40)), ('?', (60, 140, 80)))):
        p.d.rectangle([i*32, 0, i*32+31, 31], fill=(240, 224, 186))
        p.d.rectangle([i*32+2, 2, i*32+29, 29], outline=b, width=3)
        p.words(c, (i*32+6, 5, i*32+26, 27), 'fat', b)


@picture('tt_robot', 64, 64)
def _(p):
    p.d.rectangle([0, 0, 64, 64], fill=(120, 150, 170))
    p.d.rectangle([8, 8, 56, 40], fill=(40, 60, 80))
    for i in range(3):
        p.d.ellipse([12+i*15, 14, 22+i*15, 24], fill=((240, 80, 50), (250, 210, 60), (90, 200, 120))[i])
    p.lines((12, 28, 52, 38), 2, (150, 230, 180), 2)
    p.d.rectangle([20, 46, 44, 58], fill=(220, 60, 50))


@picture('tt_signal', 200, 64)
def _(p):
    p.d.rectangle([0, 0, 200, 64], fill=(244, 236, 210))
    p.border(3, GREEN, 3)
    p.words("HAROLD'S HALT", (10, 8, 190, 40), 'gill', GREEN)
    p.words('alight here for biscuits', (10, 40, 190, 58), 'gillr', INK)


@tile('tt_floor')
def _(n):
    """Pine, waxed, with fifty years of small feet in it."""
    g = np.random.default_rng(44)
    a = np.zeros((n, n, 3), np.float32)
    k = 5
    s = n/k
    x = np.arange(n)
    for i in range(k):
        lo, hi = int(i*s), int((i+1)*s)
        c = np.array((196, 142, 88), np.float32)*g.uniform(.86, 1.12)
        grain = periodic(n, g, 3, 6)
        long = np.asarray(Image.fromarray((grain*255).astype(np.uint8)).resize((n, n*5)).crop((0, 0, n, n)), np.float32)/255
        a[:, lo:hi] = c*(.78+.42*long[:, lo:hi])[..., None]
        q = x[lo:hi]-lo
        a[:, lo:hi] *= (1-.62*np.exp(-np.minimum(q, hi-lo-1-q)/1.6))[None, :, None]
        cut = int(g.integers(30, n-30))
        a[cut:cut+3, lo:hi] *= .45
    return arr(a*(.86+.24*periodic(n, g, 4)[..., None]))


@tile('tt_paper')
def _(n):
    """Wallpaper of 1967: balloons in stripes, a little faded behind where the sun comes."""
    im = Image.new('RGB', (n, n), (238, 226, 190))
    d = ImageDraw.Draw(im)
    for i in range(4):
        d.rectangle([i*n//4, 0, i*n//4+n//8, n], fill=(232, 216, 172))
    for i in range(4):
        for j in range(4):
            x, y = i*n//4+n//16+(n//8 if j % 2 else 0), j*n//4+40
            c = ((206, 92, 74), (96, 140, 150), (222, 176, 82), (130, 156, 108))[(i+j*3) % 4]
            for ox in (-n, 0):
                d.ellipse([x+ox-17, y-20, x+ox+17, y+20], fill=c)
                d.polygon([(x+ox-4, y+24), (x+ox+4, y+24), (x+ox, y+18)], fill=c)
                d.line([(x+ox, y+24), (x+ox+3, y+38), (x+ox-3, y+52), (x+ox, y+64)], fill=mixc(c, (120, 100, 80), .4), width=2)
    g = np.random.default_rng(6)
    a = np.asarray(im, np.float32)
    return arr(a*(.90+.16*periodic(n, g, 3)[..., None]))
