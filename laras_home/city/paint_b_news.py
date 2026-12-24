"""Oxley the tobacconist: thirty magazines nobody has heard of, other people's newspapers, enamel, cards, sweets, a noticeboard."""
import math

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

from paint_b import BLACK, WHITE, grad, halftone, slip, star
from room_paint import Pen, arr, flags, mixc, periodic, picture, tile

GOLD, WINE, RED = (222, 180, 92), (84, 20, 26), (204, 32, 36)
MAGS = []
MW, MH = 192, 256                                             # while it is drawn


@tile('lino_oxley')
def _(n):
    """Checks of ox-blood and cream, thirty centimetres, walked grey. 1.8 m: six by six."""
    im = flags(n, 9, 6, lambda i, j: (112, 46, 40) if (i+j) % 2 else (190, 178, 150), .12, (56, 44, 38), 1, .42)
    g = np.random.default_rng(3)
    a = np.asarray(im, np.float32)
    k = np.clip(periodic(n, g, 3, 5)*1.7-.45, 0, .62)[..., None]                             # where the feet go
    a = a*(1-k)+np.array([116, 102, 90], np.float32)*k
    im = arr(a)
    d = ImageDraw.Draw(im)
    for i in range(60):                                       # heels, a pram, a dropped marble
        x, y = g.integers(0, n, 2)
        l, t = g.uniform(5, 26), g.uniform(0, 6.28)
        d.line([(x, y), (x+l*math.cos(t), y+l*math.sin(t))], fill=(70, 58, 50), width=1)
    return im


def mag(title, back, ink, *lines, face='FRAHV.TTF', price='1.95'):
    """A cover 96 x 128: a title, up to three lines that want to be bought, and whatever f draws between them."""
    def keep(f):
        n = f'oxmag{len(MAGS)}'
        MAGS.append(n)

        @picture(n, 96, 128)
        def _(p):
            q = Pen(MW, MH, back, sum(map(ord, title)))
            f(q)
            q.words(title, (6, 4, MW-6, 52), face, ink, shade=mixc(back, (0, 0, 0), .5))
            for i, t in enumerate(lines):
                q.words(t, (6, MH-20*(len(lines)-i)-4, MW-40, MH-20*(len(lines)-i)+15), 'gill' if i else 'FRAHV.TTF', ink, 17, 'left')
            q.d.rectangle([MW-34, MH-22, MW-4, MH-4], fill=(250, 250, 246))
            for k in range(9):
                q.d.line([(MW-31+k*3, MH-19), (MW-31+k*3, MH-10)], fill=BLACK, width=1+k % 2)
            q.words(price, (MW-33, MH-11, MW-5, MH-4), 'arial.ttf', BLACK)
            p.take(q.im.resize((96, 128), Image.LANCZOS))
        return f
    return keep


@mag('ANGLING HOPEFULLY', (70, 140, 150), WHITE, 'NOT TODAY: 12 PAGES', 'Rivers that nearly', price='1.90')
def _(p):
    p.d.rectangle([0, 150, MW, MH], fill=(40, 90, 110))
    p.d.polygon([(60, 90), (90, 88), (98, 150), (54, 150)], fill=(60, 76, 50))
    p.d.ellipse([62, 66, 86, 92], fill=(214, 170, 140))
    p.d.rectangle([54, 64, 94, 72], fill=(60, 76, 50))
    p.d.line([(90, 110), (176, 60), (180, 168)], fill=(240, 230, 200), width=2)


@mag('Which Shed?', (240, 236, 224), (30, 90, 60), 'WE TEST NINE', 'Creosote: the truth', face='ROCKB.TTF')
def _(p):
    p.d.rectangle([40, 110, 152, 196], fill=(150, 96, 56))
    p.d.polygon([(30, 114), (96, 66), (162, 114)], fill=(90, 60, 44))
    for x in range(44, 150, 12):
        p.d.line([(x, 112), (x, 196)], fill=(120, 74, 42), width=2)
    p.d.rectangle([80, 132, 112, 196], fill=(70, 44, 30))


@mag('PRAM & MOTOR', (250, 200, 40), RED, 'FAMILY CARS THAT CRY', '0-60 in nine months')
def _(p):
    for x in (62, 128):
        p.d.ellipse([x-22, 168, x+22, 212], fill=BLACK)
        p.d.ellipse([x-10, 180, x+10, 200], fill=(180, 180, 184))
    p.d.pieslice([40, 66, 150, 210], 0, 180, fill=(30, 60, 130))
    p.d.pieslice([70, 60, 160, 210], 270, 360, fill=(50, 90, 170))
    p.d.line([(40, 138), (16, 100)], fill=BLACK, width=6)


@mag('CARAVAN REGRETS', (130, 190, 220), WHITE, 'STUCK IN WALES', '101 uses for an awning', face='gill')
def _(p):
    p.d.rectangle([0, 170, MW, MH], fill=(70, 120, 60))
    p.d.rounded_rectangle([30, 90, 160, 176], 22, fill=(240, 236, 224), outline=(150, 140, 120), width=3)
    p.d.rectangle([50, 106, 90, 134], fill=(90, 130, 150))
    p.d.rectangle([110, 106, 134, 170], fill=(190, 180, 160))
    p.d.rectangle([30, 146, 160, 152], fill=(200, 120, 40))
    p.d.ellipse([78, 164, 106, 192], fill=BLACK)
    for i in range(16):
        x = 12+i*12
        p.d.line([(x, 60+i % 3*8), (x-6, 78+i % 3*8)], fill=(230, 240, 250), width=2)


@mag('SMASHER!', (250, 50, 140), (255, 240, 60), 'WIN! WIN! A STEREO', 'FREE: four posters', 'All the words', face='BAUHS93.TTF', price='1.35')
def _(p):
    star(p.d, 96, 124, 78, 12, (60, 220, 240), .62)
    star(p.d, 96, 124, 50, 9, (255, 240, 60), .6)
    p.words('THE\nHALYARDS\nSPEAK', (58, 92, 134, 156), 'FRAHV.TTF', (250, 50, 140))


@mag('YACHT & DEBT', (18, 40, 90), WHITE, 'THIRTY FEET, NO SAVINGS', 'Moorings to weep at', face='BOD_B.TTF', price='3.20')
def _(p):
    p.d.rectangle([0, 176, MW, MH], fill=(30, 80, 140))
    p.d.polygon([(100, 62), (164, 170), (100, 170)], fill=WHITE)
    p.d.polygon([(94, 74), (94, 170), (44, 170)], fill=(230, 60, 50))
    p.d.polygon([(34, 176), (170, 176), (146, 196), (52, 196)], fill=(240, 236, 224))


@mag('GARDEN WARFARE', (60, 110, 50), (255, 250, 220), 'SLUGS: NO QUARTER', 'Next door\'s hedge and the law', face='STENCIL.TTF')
def _(p):
    p.d.ellipse([50, 130, 150, 190], fill=(206, 120, 40))
    for k in range(5):
        p.d.arc([54+k*9, 132, 146-k*9, 188], 0, 360, fill=(160, 84, 24), width=2)
    p.d.pieslice([66, 82, 134, 160], 180, 360, fill=(80, 96, 66))
    p.d.rectangle([62, 118, 138, 126], fill=(60, 74, 50))


@mag('TV TONIGHT', (236, 60, 30), WHITE, 'FIVE CHANNELS, TWO FILMS', 'Tide Turns: who drowns?', price='58p')
def _(p):
    p.d.rounded_rectangle([34, 70, 158, 178], 12, fill=(30, 28, 30))
    p.im.paste(arr(grad(100, 78, (60, 130, 210), (240, 200, 120))), (46, 82))
    p.d.polygon([(46, 160), (80, 120), (110, 150), (130, 130), (146, 160)], fill=(40, 90, 60))


@mag('COMPUTER PANIC', (16, 18, 24), (80, 240, 120), 'THE YEAR 2000: 3 YEARS LEFT', '56K? In this weather?', 'FREE DISC (blank)', face='consolab.ttf', price='4.99')
def _(p):
    p.d.rounded_rectangle([46, 74, 146, 156], 8, fill=(214, 206, 184))
    p.d.rectangle([58, 84, 134, 142], fill=(20, 60, 160))
    p.words(':(', (76, 88, 116, 136), 'consolab.ttf', WHITE)
    p.d.rectangle([36, 160, 156, 174], fill=(200, 192, 170))


@mag("Woman's Weekday", (246, 200, 210), (150, 20, 60), 'TUESDAY: CAN IT BE SAVED?', 'A cake you can sit on', face='COOPBL.TTF', price='60p')
def _(p):
    p.d.ellipse([36, 160, 156, 188], fill=WHITE)
    p.d.rectangle([54, 116, 138, 172], fill=(240, 226, 190))
    p.d.rectangle([54, 138, 138, 146], fill=(200, 40, 70))
    p.d.ellipse([54, 104, 138, 128], fill=(252, 240, 230))
    p.d.ellipse([88, 92, 104, 108], fill=(210, 30, 40))


@mag('DAMP HOUSES', (206, 190, 160), (60, 40, 30), 'INSIDE A GENUINE RUIN', 'Buckets: a buyer\'s guide', face='CASTELAR.TTF', price='3.40')
def _(p):
    p.d.rectangle([44, 110, 148, 190], fill=(150, 130, 104))
    for i in range(3):
        for j in range(2):
            p.d.rectangle([56+i*32, 122+j*32, 74+i*32, 144+j*32], fill=(70, 80, 90))
    p.d.polygon([(38, 112), (96, 72), (154, 112)], fill=(96, 80, 70))
    p.d.polygon([(110, 82), (132, 98), (118, 102)], fill=(206, 190, 160))


@mag('SEVEN DOWN', (250, 250, 246), BLACK, '100 CROSSWORDS, ONE WRONG', price='1.10')
def _(p):
    r = p.r
    for i in range(9):
        for j in range(9):
            x, y = 33+i*14, 62+j*14
            p.d.rectangle([x, y, x+14, y+14], fill=BLACK if (i*j+i) % 4 == 3 or r.random() < .12 else WHITE, outline=BLACK)


@mag('TOFFS & TWEED', (90, 110, 70), (246, 236, 200), 'WHICH WAY UP IS A GROUSE?', face='GOUDYSTO.TTF', price='2.80')
def _(p):
    for i in range(12):
        p.d.line([(i*16, 56), (i*16, 212)], fill=(110, 90, 60), width=5)
        p.d.line([(0, 62+i*13), (MW, 62+i*13)], fill=(130, 60, 50), width=2)
    p.d.ellipse([58, 100, 134, 160], fill=(130, 84, 50))
    p.d.polygon([(64, 118), (30, 104), (62, 134)], fill=(130, 84, 50))
    p.d.ellipse([120, 84, 146, 110], fill=(150, 100, 60))
    p.d.polygon([(144, 96), (158, 100), (144, 104)], fill=(230, 180, 60))


@mag('WINGS QUARTERLY', (226, 232, 214), (30, 70, 50), 'BROWN ONES EXPLAINED', face='gill')
def _(p):
    p.d.ellipse([60, 110, 130, 156], fill=(110, 86, 60))
    p.d.polygon([(80, 116), (30, 74), (110, 112)], fill=(86, 66, 46))
    p.d.ellipse([116, 98, 144, 126], fill=(96, 74, 52))
    p.d.polygon([(142, 108), (164, 112), (142, 116)], fill=(220, 150, 50))
    p.d.line([(20, 170), (172, 160)], fill=(90, 70, 50), width=6)


@mag('CLASSIC VAN', (30, 120, 110), (255, 230, 90), 'RUST, AND WHERE TO BUY IT', 'Doors that slide, still')
def _(p):
    p.d.rounded_rectangle([26, 96, 166, 168], 16, fill=(244, 238, 220))
    p.d.rectangle([26, 132, 166, 168], fill=(206, 80, 40))
    for x in (38, 72, 106):
        p.d.rectangle([x, 106, x+26, 126], fill=(70, 100, 120))
    for x in (58, 134):
        p.d.ellipse([x-16, 154, x+16, 186], fill=BLACK, outline=(200, 200, 196), width=3)


@mag('TRUE GHASTLY', (24, 10, 14), (240, 40, 40), 'THE GRAVY WAS TOO SMOOTH', 'Pull-out garden shovel', face='CHILLER.TTF', price='1.50')
def _(p):
    p.d.ellipse([56, 70, 136, 150], fill=(236, 224, 170))
    p.d.polygon([(20, 212), (20, 160), (60, 130), (100, 160), (100, 212)], fill=(50, 30, 40))
    p.d.rectangle([52, 176, 68, 212], fill=(240, 200, 90))


@mag('WHOOSH', (40, 160, 230), (255, 240, 40), 'COMIC! 45p', 'Sidney Haddock, Biscuit Boy', face='SHOWG.TTF', price='45p')
def _(p):
    star(p.d, 96, 130, 84, 11, (255, 120, 40), .7)
    p.d.ellipse([56, 96, 136, 176], fill=(250, 214, 170), outline=BLACK, width=4)
    for x in (80, 112):
        p.d.ellipse([x-8, 116, x+8, 136], fill=WHITE, outline=BLACK, width=3)
        p.d.ellipse([x-2, 124, x+4, 130], fill=BLACK)
    p.d.arc([76, 128, 116, 164], 10, 170, fill=BLACK, width=4)


@mag('FOOTBALL 97', (20, 110, 50), WHITE, 'ROVERS: WHOSE KNEE WAS IT?', 'Port Athletic: why', face='impact.ttf')
def _(p):
    p.d.ellipse([52, 80, 140, 168], fill=WHITE)
    for i in range(5):
        a = i*1.257-1.57
        p.d.polygon([(96+34*math.cos(a)+11*math.cos(a+t), 124+34*math.sin(a)+11*math.sin(a+t)) for t in np.linspace(0, 6.28, 6)[:-1]], fill=BLACK)
    p.d.polygon([(96+12*math.cos(t), 124+12*math.sin(t)) for t in np.linspace(-1.57, 4.71, 6)[:-1]], fill=BLACK)


@mag('SLIM & CROSS', (250, 240, 120), (210, 40, 90), 'LOSE A STONE. FIND IT AGAIN', 'Celery: enough', price='1.45')
def _(p):
    p.d.ellipse([40, 90, 152, 190], fill=WHITE, outline=(180, 180, 180), width=4)
    p.d.ellipse([84, 128, 106, 146], fill=(70, 160, 60))


@mag('ROOK & PAWN', (240, 236, 226), (40, 30, 30), 'MATE IN THREE. DIVORCE IN SIX', face='BASKVILL.TTF', price='2.50')
def _(p):
    for i in range(6):
        for j in range(4):
            if (i+j) % 2:
                p.d.rectangle([24+i*24, 156+j*14, 48+i*24, 170+j*14], fill=(90, 60, 44))
    p.d.polygon([(66, 170), (74, 104), (62, 96), (62, 76), (76, 76), (76, 86), (88, 86), (88, 76), (104, 76), (104, 86), (116, 86), (116, 76), (130, 76), (130, 96), (118, 104), (126, 170)], fill=(40, 30, 30))


@mag('Costa Plenty', (250, 150, 60), WHITE, 'TOWELS: WHO WAS FIRST?', 'Sun 1, Skin 0', face='BRUSHSCI.TTF', price='2.20')
def _(p):
    p.d.ellipse([110, 64, 170, 124], fill=(255, 236, 120))
    p.d.rectangle([0, 150, MW, 176], fill=(40, 150, 200))
    p.d.rectangle([0, 176, MW, MH], fill=(240, 214, 150))
    p.d.line([(60, 196), (78, 96)], fill=(110, 74, 44), width=8)
    for a in (-160, -120, -60, -20, 20):
        x, y = 78+52*math.cos(math.radians(a)), 96+34*math.sin(math.radians(a))
        p.d.line([(78, 96), (x, y), (x+6, y+16)], fill=(40, 120, 60), width=8, joint='curve')


@mag('TRACTOR NOW', (160, 200, 230), (180, 30, 20), 'NEW MUD FOR 1997', 'The red or the green?')
def _(p):
    p.d.rectangle([0, 180, MW, MH], fill=(110, 84, 50))
    p.d.rectangle([50, 116, 120, 150], fill=(200, 40, 30))
    p.d.rectangle([96, 80, 144, 150], fill=(200, 40, 30))
    p.d.rectangle([104, 88, 136, 114], fill=(200, 220, 230))
    p.d.ellipse([92, 118, 164, 190], fill=BLACK)
    p.d.ellipse([112, 138, 144, 170], fill=(240, 210, 60))
    p.d.ellipse([40, 144, 82, 186], fill=BLACK)


@mag('THE WEEK AFTER', (250, 250, 248), RED, 'NEWS, ONCE IT HAS CALMED DOWN', face='timesbd.ttf', price='2.00')
def _(p):
    im = Image.new('L', (150, 120), 210)
    d = ImageDraw.Draw(im)
    d.rectangle([20, 50, 130, 120], fill=90)
    d.polygon([(12, 52), (75, 14), (138, 52)], fill=60)
    for x in range(28, 130, 18):
        d.rectangle([x, 60, x+8, 112], fill=190)
    p.im.paste(halftone(im, 4, BLACK, (250, 250, 248)), (21, 66))


@mag('SCIENCE, PERHAPS', (20, 14, 60), (180, 230, 255), 'ANOTHER SHEEP', 'Comet: ours or theirs?', face='bahnschrift.ttf', price='1.80')
def _(p):
    for x in (62, 130):
        for q in ((-14, 0), (0, -8), (14, 0), (0, 8), (-8, -6), (8, 6)):
            p.d.ellipse([x+q[0]-14, 124+q[1]-12, x+q[0]+14, 124+q[1]+12], fill=(236, 236, 230))
        p.d.ellipse([x-30, 112, x-12, 132], fill=(50, 46, 50))
        for k in (-10, 8):
            p.d.rectangle([x+k, 138, x+k+5, 160], fill=(50, 46, 50))


@mag('Blush', (180, 110, 230), WHITE, 'IS HE LOOKING? (no)', 'Quiz: which biscuit are you?', face='BAUHS93.TTF', price='1.20')
def _(p):
    for x, y, s, c in ((96, 124, 52, (250, 60, 140)), (150, 86, 22, (255, 220, 90)), (44, 170, 18, (90, 230, 220))):
        p.d.pieslice([x-s, y-s*.9, x, y+s*.3], 150, 380, fill=c)
        p.d.pieslice([x, y-s*.9, x+s, y+s*.3], 160, 390, fill=c)
        p.d.polygon([(x-s*.93, y-s*.12), (x+s*.93, y-s*.12), (x, y+s)], fill=c)


@mag('THE PURLER', (236, 220, 200), (120, 60, 110), 'KNIT YOUR OWN HARBOUR', face='gill', price='1.25')
def _(p):
    for j in range(7):
        for i in range(10):
            x, y = 28+i*14, 76+j*16
            c = (190, 60, 70) if j in (2, 3) else (120, 60, 110)
            p.d.line([(x, y), (x+7, y+12), (x+14, y)], fill=c, width=5)
    p.d.line([(20, 60), (150, 96)], fill=(180, 180, 186), width=4)


@mag('STEAM & SULK', (40, 50, 44), (236, 200, 110), 'THE 7.52 REMEMBERED', 'Gauge wars', face='ROCKB.TTF', price='2.35')
def _(p):
    p.d.rectangle([40, 120, 130, 152], fill=(30, 90, 60))
    p.d.rectangle([120, 92, 160, 156], fill=(30, 90, 60))
    p.d.rectangle([52, 96, 64, 120], fill=BLACK)
    for x in (56, 88, 120, 148):
        p.d.ellipse([x-13, 146, x+13, 172], fill=RED, outline=BLACK, width=3)
    for i in range(5):
        p.d.ellipse([50-i*4+i*18, 74-i*5, 78-i*4+i*22, 98-i*5], fill=(220, 220, 214))


@mag('KETTLE COOK', (250, 246, 236), (30, 80, 140), 'ONE RING, NO SINK', 'Student suppers for one and a half', price='1.99')
def _(p):
    p.d.pieslice([40, 90, 152, 202], 0, 180, fill=(30, 80, 140))
    p.d.ellipse([40, 132, 152, 160], fill=(236, 190, 90))
    for i in range(8):
        p.d.arc([50+i*11, 134, 76+i*11, 156], 0, 360, fill=(250, 220, 140), width=3)
    p.d.line([(110, 140), (150, 66)], fill=(150, 90, 50), width=5)
    p.d.line([(120, 142), (164, 72)], fill=(150, 90, 50), width=5)


@mag('BRASS WEEKLY', (150, 24, 30), (246, 210, 110), "STRAKER'S BAND: WE ASK THE GULL", face='BOD_B.TTF')
def _(p):
    p.d.ellipse([56, 74, 140, 158], fill=(230, 180, 70))
    p.d.ellipse([72, 90, 124, 142], fill=(120, 76, 24))
    p.d.polygon([(80, 150), (116, 150), (108, 192), (88, 192)], fill=(230, 180, 70))


@mag('HOME DENTIST', (190, 230, 224), (20, 60, 80), 'STRING: A HISTORY', 'Do not try this', price='1.60')
def _(p):
    p.d.pieslice([56, 70, 100, 130], 180, 360, fill=WHITE)
    p.d.pieslice([92, 70, 136, 130], 180, 360, fill=WHITE)
    p.d.polygon([(56, 100), (136, 100), (128, 150), (116, 190), (100, 146), (92, 146), (76, 190), (64, 150)], fill=WHITE)
    p.d.line([(96, 72), (170, 60)], fill=(90, 90, 96), width=2)


assert len(MAGS) == 30


# ---------------------------------------------------------------------------------------------------- newspapers from elsewhere
def rag(name, title, head, face, bar, colour):
    @picture(name, 128, 172)
    def _(p):
        q = Pen(256, 344, (228, 222, 206), 4)
        q.d.rectangle([0, 0, 256, 60], fill=bar or (228, 222, 206))
        q.words(title, (6, 6, 250, 54), face, colour)
        q.words(head, (6, 66, 250, 178), 'FRAHV.TTF' if bar else 'timesbd.ttf', (20, 18, 18))
        q.im.paste(halftone(arr(grad(150, 100, (230, 230, 230), (120, 120, 120), (60, 60, 60))), 4, (30, 28, 28), (228, 222, 206)), (6, 186))
        q.lines((164, 186, 250, 286), 12, (90, 84, 78), 2)
        q.lines((6, 294, 250, 338), 5, (90, 84, 78), 2)
        p.take(q.im.resize((128, 172), Image.LANCZOS))


rag('rag0', 'The Daily Gaze', 'WHO ATE\nALL THE\nEELS?', 'FRAHV.TTF', RED, WHITE)
rag('rag1', 'THE MORNING TRUMPET', 'NATION WAITS;\nTEA GOES COLD', 'gill', (20, 50, 120), WHITE)
rag('rag2', 'The Sentinel-Post', 'Ministers to consider\nwhether to consider', 'OLDENGL.TTF', None, (20, 18, 18))
rag('rag3', 'RACING WHISPER', 'DEFINITE\n(maybe)\n3.30', 'BRITANIC.TTF', (30, 120, 60), (255, 236, 90))


# ---------------------------------------------------------------------------------------------------- the shop's own
@picture('fascia_oxley', 1024, 104)
def _(p):
    p.cloudy((16, 14, 16), .3, 6)
    p.words('OXLEY', (350, 6, 674, 98), 'BOD_B.TTF', GOLD, shade=(90, 50, 10))
    p.words('TOBACCONIST', (28, 26, 320, 78), 'COPRGTB.TTF', GOLD)
    p.words('NEWS & SWEETS', (704, 26, 996, 78), 'COPRGTB.TTF', GOLD)
    for y in (5, 98):
        p.d.line([(8, y), (1016, y)], fill=GOLD, width=2)


def enamel(name, w, h, back, ink, f, chips=3):
    """An advertisement in fired enamel, with rust where boys have thrown stones."""
    @picture(name, w, h)
    def _(p):
        q = Pen(w*2, h*2, back, len(name))
        f(q, w*2, h*2)
        q.d.rounded_rectangle([3, 3, w*2-4, h*2-4], 10, outline=ink, width=5)
        r = q.r
        for i in range(chips):
            x, y, s = r.uniform(0, w*2), r.choice((r.uniform(0, 30), r.uniform(h*2-30, h*2))), r.uniform(6, 18)
            q.d.ellipse([x-s, y-s*.7, x+s, y+s*.7], fill=(96, 50, 26))
            q.d.ellipse([x-s*.6, y-s*.4, x+s*.6, y+s*.4], fill=(44, 34, 32))
        p.take(q.im.resize((w, h), Image.LANCZOS))


def _pipe(q, w, h):
    q.words("OXLEY'S", (20, 14, w-20, 90), 'BOD_B.TTF', GOLD, shade=(30, 8, 8))
    q.d.pieslice([50, 120, 150, 260], 0, 180, fill=(120, 60, 30))
    q.d.rectangle([50, 130, 150, 192], fill=(120, 60, 30))
    q.d.line([(140, 222), (206, 180), (w-24, 178)], fill=(120, 60, 30), width=22, joint='curve')
    q.d.line([(w-70, 178), (w-20, 178)], fill=(24, 20, 20), width=18)
    for i in range(4):
        q.d.arc([70+i*14, 96-i*8, 120+i*14, 126-i*8], 180, 360, fill=(236, 226, 200), width=4)
    q.words('NAVY FLAKE', (20, 270, w-20, 326), 'BOD_B.TTF', (246, 236, 210))
    q.words('A Man Can Think', (20, 330, w-20, h-14), 'BRUSHSCI.TTF', GOLD)


enamel('enamel0', 136, 190, WINE, GOLD, _pipe)
enamel('enamel1', 180, 90, (20, 60, 130), WHITE, lambda q, w, h: (q.words('THE COURIER', (16, 12, w-16, 100), 'timesbd.ttf', WHITE), q.words('Read it here. Buy it first.', (20, 104, w-20, h-16), 'italic', (240, 226, 160))))
enamel('enamel2', 136, 136, (240, 120, 30), WHITE, lambda q, w, h: (q.d.ellipse([46, 36, w-46, h-56], fill=(30, 40, 110)), q.d.arc([10, 66, w-10, h-86], 10, 200, fill=WHITE, width=10),
                                                                     q.words('ORBIT', (56, 84, w-56, 170), 'BAUHS93.TTF', WHITE), q.words('cola. goes round.', (24, h-54, w-24, h-12), 'gill', WHITE)))


@picture('bill_courier', 120, 160)
def _(p):
    """What stands behind wire at the door; it is never out of date."""
    p.d.rectangle([0, 0, 120, 160], fill=(240, 234, 214))
    p.words('COURIER', (6, 6, 114, 30), 'timesbd.ttf', (20, 30, 110))
    p.d.line([(6, 32), (114, 32)], fill=BLACK, width=2)
    p.words('BRIDGE:\nMAN HAS\nVIEW', (6, 38, 114, 154), 'impact.ttf', BLACK)


SWEETS = [('HUMBUGS', (40, 24, 20), (240, 236, 224)), ('PEAR DROPS', (250, 210, 60), (240, 90, 110)), ('GOBSTOPPERS', (60, 150, 200), (240, 110, 60)), ('LIQUORICE', (24, 20, 26), (230, 120, 170)), ('LEMON SHERBET', (252, 236, 110), (255, 252, 230)),
          ('ANISEED BALLS', (150, 26, 30), (110, 14, 20)), ('MINT IMPERIALS', (244, 246, 240), (214, 226, 220)), ('COLA CUBES', (130, 40, 24), (190, 80, 50))]
for _i, (_n, _a, _b) in enumerate(SWEETS):
    def _sweet(p, a=_a, b=_b, i=_i):
        r = p.r
        p.d.rectangle([0, 0, 96, 60], fill=mixc(a, (0, 0, 0), .6))
        for q in range(150):
            x, y, s = r.uniform(-4, 100), r.uniform(-4, 64), r.uniform(4.5, 6.5)
            c = mixc(r.choice((a, b)) if i in (1, 2, 3) else a, (0, 0, 0), r.uniform(0, .3))
            p.d.ellipse([x-s, y-s*.8, x+s, y+s*.8], fill=c, outline=mixc(c, (0, 0, 0), .4))
            if i in (0, 7):
                p.d.line([(x-s*.5, y-s*.6), (x+s*.4, y+s*.6)], fill=b, width=2)
            p.d.ellipse([x-s*.4, y-s*.55, x, y-s*.2], fill=mixc(c, (255, 255, 255), .7))
    picture(f'sweet{_i}', 96, 60)(_sweet)

    def _tag(p, n=_n):
        p.d.rectangle([0, 0, 60, 18], fill=(250, 244, 222))
        p.words(n, (3, 2, 57, 11), 'gill', (120, 20, 24))
        p.words('52p a quarter', (3, 11, 57, 17), 'gillr', BLACK)
    picture(f'sweet_tag{_i}', 60, 18)(_tag)


@picture('bars', 250, 90)
def _(p):
    """Three steps of chocolate: nobody's names."""
    kinds = [('CRUMPET', (90, 30, 110), WHITE), ('Dredger', (190, 30, 34), (255, 230, 120)), ('MOONRAKE', (20, 40, 100), (240, 220, 90)), ('TOLLIVER', (240, 190, 40), (110, 30, 20)), ('Fudge It', (230, 120, 170), WHITE), ('PLANK', (110, 60, 30), (250, 230, 190)),
             ('MINTY', (30, 130, 90), WHITE), ('NUTTER', (220, 100, 30), WHITE), ('OYEZ', (240, 236, 220), (30, 80, 150)), ('Lump', (60, 40, 30), (230, 180, 90))]
    p.d.rectangle([0, 0, 250, 90], fill=(60, 40, 34))
    for j in range(3):
        for i in range(5):
            n, b, k = kinds[(j*5+i) % 10]
            for q in range(3):
                y = 2+j*30+q*3
                p.d.rectangle([2+i*50, y, 48+i*50, y+20], fill=mixc(b, (0, 0, 0), .3-.15*q), outline=mixc(b, (0, 0, 0), .55))
            p.words(n, (5+i*50, 10+j*30, 45+i*50, 26+j*30), ('FRAHV.TTF', 'COOPBL.TTF', 'BRITANIC.TTF')[i % 3], k)


@picture('ices', 200, 120)
def _(p):
    """The lid of the freezer: what there is, and what there was."""
    p.d.rectangle([0, 0, 200, 120], fill=(236, 246, 250))
    p.d.rectangle([0, 0, 200, 26], fill=(20, 110, 180))
    p.words("ROSETTI'S ICES", (8, 3, 192, 23), 'BRUSHSCI.TTF', WHITE)
    rows = [('Whippet', '65p', (240, 220, 180)), ('Corkscrew', '70p', (240, 120, 160)), ('Rocket (3 stages)', '45p', (220, 50, 40)), ('Choc Slab', '80p', (100, 56, 34)), ('Orange Plank', '30p', (250, 140, 30)), ('Oyster', 'NO', (230, 214, 170))]
    for i, (a, b, c) in enumerate(rows):
        x, y = 6+(i % 3)*65, 32+(i//3)*44
        p.d.rounded_rectangle([x+20, y, x+38, y+24], 7, fill=c, outline=mixc(c, (0, 0, 0), .4))
        p.d.rectangle([x+27, y+24, x+31, y+31], fill=(220, 190, 140))
        p.words(a, (x, y+31, x+44, y+41), 'gill', (20, 40, 80))
        p.words(b, (x+44, y+6, x+62, y+20), 'FRAHV.TTF', RED)


@picture('flutter', 132, 176)
def _(p):
    """The draw, twice a week: our own, and just as unlikely."""
    whole, p = p, Pen(150, 200, WHITE)
    p.take(arr(grad(150, 200, (40, 20, 110), (20, 110, 190))))
    d = p.d
    p.words('THE BIG\nDIPPER', (10, 8, 140, 78), 'BAUHS93.TTF', (255, 230, 60), shade=(20, 10, 60))
    for i, c in enumerate(((240, 60, 50), (250, 200, 40), (60, 180, 90), (240, 120, 170), (80, 150, 240), (250, 250, 250))):
        x, y = 30+(i % 3)*45, 104+(i//3)*36
        d.ellipse([x-16, y-16, x+16, y+16], fill=c, outline=WHITE, width=2)
        p.words(str((i*17+4) % 49+1), (x-10, y-9, x+10, y+9), 'FRAHV.TTF', BLACK)
    p.words('WED & SAT.  It will be somebody.\nIt was a man in Leeds.', (8, 164, 142, 194), 'gill', WHITE)
    whole.take(p.im.resize((132, 176), Image.LANCZOS))


@picture('board_oxley', 300, 220)
def _(p):
    """Cards at forty pence a week."""
    p.cloudy((150, 104, 62), .3, 5)
    r = p.r
    cards = ['ROOM TO LET\nQuiet house, Oystergate.\nNo trombones. 35 pw', 'PRAM, as new.\nOne owner, now walking.\n25 or near', 'LOST: CAT\nGrey. Answers to nothing.\nReward. 62 0190', 'FOUND: CAT\nGrey. Eats well.\nHas he a home? 62 0190?', 'PIANO LESSONS\nPatience a speciality.\nMiss Birch', 'DRUMMER seeks\nunderstanding landlady',
             'WANTED\nLeft wellington, size 9', 'MAN WITH VAN\nVan with man\nSame price', 'BALLROOM, Tues.\nLeaders needed.\nAlso followers', 'FISH TANK\n(fish optional)', 'CHILD-MINDER\nregistered, unflappable\nInkerman St', 'BED, double.\nReason for sale: single']
    for i, t in enumerate(cards):
        w, h = r.randrange(62, 76), r.randrange(44, 54)
        slip(p, t, 4+(i % 4)*74+r.uniform(-4, 4), 4+(i//4)*72+r.uniform(-2, 8), w, h, ('segoeprb.ttf', 'type', 'gill', 'LHANDW.TTF')[i % 4], (24, 30, 80) if i % 2 else BLACK, r.choice(((250, 246, 230), (250, 240, 160), (200, 226, 240), (246, 206, 210))),
             r.uniform(-4, 4))
        x, y = 40+(i % 4)*74, 8+(i//4)*72
        p.d.ellipse([x-3, y-3, x+3, y+3], fill=r.choice((RED, (30, 90, 170), (240, 200, 40))))


GREET = [('Happy\nBirthday', (250, 220, 120), (200, 40, 80)), ('80\nand still\nparking', (200, 226, 246), (30, 60, 130)), ('Get Well\nor At Least\nUp', (220, 240, 200), (40, 100, 50)), ('Sorry\nI Forgot\nAgain', (250, 210, 220), (150, 30, 90)),
         ('To a Dear\nNeighbour\n(No. 12)', (240, 230, 200), (110, 60, 40)), ('It\'s a\nBoat!', (120, 190, 220), WHITE), ('With\nSympathy', (236, 234, 240), (90, 80, 120)), ('You Passed!\n(eventually)', (250, 170, 60), WHITE)]
for _i, (_t, _b, _k) in enumerate(GREET):
    def _greet(p, t=_t, b=_b, k=_k, i=_i):
        q = Pen(128, 176, b, i)
        r = q.r
        if i % 4 == 0:
            for j in range(5):
                x, y = 20+j*22, 130+j % 2*14
                q.d.ellipse([x-12, y-12, x+12, y+12], fill=r.choice(((230, 80, 90), (90, 160, 90), (240, 160, 60), (150, 110, 190))))
        elif i % 4 == 1:
            q.d.polygon([(24, 134), (104, 134), (88, 154), (40, 154)], fill=k)
            q.d.polygon([(62, 96), (62, 130), (92, 130)], fill=k)
        elif i % 4 == 2:
            for j in range(6):
                a = j*1.05
                q.d.ellipse([64+18*math.cos(a)-10, 136+16*math.sin(a)-10, 64+18*math.cos(a)+10, 136+16*math.sin(a)+10], fill=mixc(k, WHITE, .4))
            q.d.ellipse([56, 128, 72, 144], fill=(250, 220, 90))
        else:
            star(q.d, 64, 138, 26, 8, k, .5)
        q.words(t, (10, 10, 118, 100), ('BRUSHSCI.TTF', 'COOPBL.TTF', 'FREESCPT.TTF', 'gill')[i % 4], k)
        q.d.rectangle([3, 3, 124, 172], outline=mixc(b, k, .4), width=2)
        p.take(q.im.resize((64, 88), Image.LANCZOS))
    picture(f'greet{_i}', 64, 88)(_greet)


for _i, _t in enumerate(('SHEDS & WATER', 'LADIES', 'YOUNG PERSONS', 'NEWS, OF A SORT')):
    def _shelf(p, t=_t):
        p.d.rectangle([0, 0, 160, 22], fill=(20, 16, 18))
        p.words(t, (6, 2, 154, 20), 'COPRGTB.TTF', GOLD)
    picture(f'shelf_oxley{_i}', 160, 22)(_shelf)


@picture('two_children', 120, 60)
def _(p):
    p.d.rectangle([0, 0, 120, 60], fill=(250, 246, 226))
    p.border(3, RED, 2)
    p.words('No more than TWO\nschoolchildren at once,\nor one Darren', (6, 5, 114, 55), 'gill', BLACK)


@picture('hours_oxley', 110, 140)
def _(p):
    p.d.rectangle([0, 0, 110, 140], fill=WINE)
    p.border(4, GOLD, 2)
    p.words('OPEN', (10, 8, 100, 38), 'BOD_B.TTF', GOLD)
    p.words('Mon - Fri  5.30 - 6\nSat  6 - 5\nSun  6 - 1\n\nPapers are not\na library', (10, 42, 100, 132), 'gill', (246, 236, 210))


@picture('drawers', 200, 100)
def _(p):
    """Little drawers of a tobacconist, their labels out of date by four reigns."""
    p.d.rectangle([0, 0, 200, 100], fill=(66, 34, 20))
    names = ['SHAG', 'FLAKE', 'LATAKIA', 'SNUFF No.4', 'TWIST', 'PLUG', 'TURKISH', 'VIRGINIA', 'CUT', 'ROPE', 'MIXTURE', 'KEYS']
    for i, n in enumerate(names):
        x, y = (i % 4)*50+2, (i//4)*33+2
        p.d.rectangle([x, y, x+46, y+29], fill=(104, 56, 32), outline=(46, 22, 14))
        p.d.rectangle([x+7, y+4, x+39, y+14], fill=(236, 224, 190))
        p.words(n, (x+8, y+5, x+38, y+13), 'COPRGTB.TTF', BLACK)
        p.d.ellipse([x+20, y+18, x+27, y+25], fill=GOLD)


assert ImageChops and ImageFilter
