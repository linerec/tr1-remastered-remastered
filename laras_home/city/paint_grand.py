"""What is painted, printed and woven in the Grand Hotel. Own inventions, all of it. See room_paint.py."""
import math
from random import Random

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from room_paint import arr, cloud, mixc, periodic, picture, relief, tile

LEAF, NAVY, CARD, INK = (222, 180, 98), (24, 30, 52), (242, 236, 220), (34, 28, 26)
WINE = (104, 24, 34)


# ==================================================================================================== floors, walls
@tile('gr_marble')
def _(n):
    """White and black marble laid cornerwise, 1868, walked to a shine."""
    g = np.random.default_rng(68)
    y, x = np.mgrid[0:n, 0:n].astype(np.float32)/n
    a, b = (x+y)*2, (x-y)*2                                  # two by two lozenges a tile
    dark = (np.floor(a)+np.floor(b)).astype(int) % 2 == 1
    wave = periodic(n, g, 3, 6)
    vein = np.exp(-np.abs(np.sin((x*2+y*2+wave*2.2)*math.pi*2))*13)
    white = np.array([226, 220, 208], np.float32)*(.90+.18*wave)[..., None]*(1-.20*vein)[..., None]
    black = np.array([40, 38, 40], np.float32)*(.8+.5*wave)[..., None]+(vein*46)[..., None]
    c = np.where(dark[..., None], black, white)
    e = np.minimum(np.minimum(a % 1, 1-a % 1), np.minimum(b % 1, 1-b % 1))
    return arr(np.where(e[..., None] < .010, np.array([120, 112, 100], np.float32), c))


@tile('gr_border')
def _(n):
    """The plain field round it: grey marble with a line of brass."""
    g = np.random.default_rng(69)
    w = periodic(n, g, 4, 6)
    return arr(np.array([142, 134, 126], np.float32)*(.78+.42*w)[..., None])


@tile('gr_carpet')
def _(n):
    """Axminster: wine red, a trellis of gold, a small crown wherever two lines meet."""
    q = n*2
    im = Image.new('RGB', (q, q), WINE)
    d = ImageDraw.Draw(im)
    m, s = 4, q/4
    for i in range(-m, m*2):
        for o, c in ((0, (164, 116, 54)), (5, (70, 14, 24))):
            d.line([(i*s+o, 0), (i*s+q+o, q)], fill=c, width=5)
            d.line([(i*s+o, q), (i*s+q+o, 0)], fill=c, width=5)
    for i in range(m*2+1):
        for j in range(m*2+1):
            x, y = i*s/2, j*s/2
            if (i+j) % 2:
                continue
            for a in range(8):                               # a rosette on every crossing
                t = math.tau*a/8
                d.ellipse([x+22*math.cos(t)-9, y+22*math.sin(t)-9, x+22*math.cos(t)+9, y+22*math.sin(t)+9], fill=(190, 142, 70))
            d.ellipse([x-13, y-13, x+13, y+13], fill=(30, 40, 72))
    a = np.asarray(im.resize((n, n), Image.LANCZOS), np.float32)
    g = np.random.default_rng(3)
    return arr(a*(.84+.24*periodic(n, g, 5)[..., None])*(.90+.20*g.random((n, n, 1))))


@tile('gr_silk')
def _(n):
    """Silk on the walls of the lounge: a leaf that repeats, sea green on sea green."""
    q = n*2
    im = Image.new('L', (q, q), 92)
    d = ImageDraw.Draw(im)
    for ox, oy in ((0, 0), (q/2, q/2)):
        for sx in (-q, 0, q):
            for sy in (-q, 0, q):
                x, y = ox+sx+q/4, oy+sy+q/4
                for s, w, c in ((1., 9, 118), (.93, 0, 92)):    # an ogee round each
                    p = [(x+q*.25*s*math.sin(math.pi*i/24)**.8*(1 if k else -1), y+q*.5*s*(i/24*2-1)*.5) for k in (0, 1) for i in (range(25) if k else range(24, -1, -1))]
                    d.polygon(p, fill=c)
                for a, l, w in ((0, .175, .021), (.30, .165, .020), (-.30, .165, .020), (.60, .145, .019), (-.60, .145, .019), (.92, .12, .018), (-.92, .12, .018)):
                    p = []                                   # a palmette: seven petals, broadest near the tip
                    for i in range(17):
                        t = i/16
                        p.append((t*l, w*math.sin(math.pi*t**2.4)**.7))
                    p += [(u, -v) for u, v in p[::-1]]
                    c, e = math.cos(a), math.sin(a)
                    d.polygon([(x+q*(v*c+u*e), y+q*.03-q*(u*c-v*e)) for u, v in p], fill=156)
                d.ellipse([x-q*.016, y+q*.014, x+q*.016, y+q*.046], fill=176)
                d.line([(x, y+q*.05), (x, y+q*.15)], fill=146, width=8)
    k = np.asarray(im.resize((n, n), Image.LANCZOS), np.float32)/255
    g = np.random.default_rng(9)
    y, x = np.mgrid[0:n, 0:n]
    thread = .95+.10*((y % 3) == 0)
    return arr(np.array([150, 186, 172], np.float32)*(.74+.46*k)[..., None]*thread[..., None]*(.90+.18*periodic(n, g, 4)[..., None]))


@tile('gr_plaster')
def _(n):
    """The ceiling: stucco lozenges with a rose in each."""
    y, x = np.mgrid[0:n, 0:n]/n
    u, v = (x+y) % 1, (x-y) % 1
    e = np.minimum(np.minimum(u, 1-u), np.minimum(v, 1-v))
    h = np.exp(-(e/.030)**2)
    p, q = (u-.5), (v-.5)
    r, t = np.hypot(p, q), np.arctan2(q, p)
    h = h+np.where(r < .20, .8*np.cos(r/.20*math.pi/2)*(.7+.3*np.cos(8*t)), 0)
    g = np.random.default_rng(2)
    h = h.astype(np.float32)
    s = (np.roll(h, -1, 0)-np.roll(h, 1, 0))*.9+(np.roll(h, -1, 1)-np.roll(h, 1, 1))*.18          # lit from the windows: along one axis, or half the lozenge is lost
    return arr(np.array([236, 228, 208], np.float32)*(1+s[..., None])*(.92+.12*periodic(n, g, 3)[..., None]))


# ==================================================================================================== the front
@picture('gr_sign', 768, 96)
def _(p):
    p.cloudy(NAVY, .14, 4)
    p.d.rectangle([5, 5, 762, 90], outline=LEAF, width=2)
    for dx, dy, c in ((3, 3, (8, 10, 20)), (0, 0, LEAF)):
        p.words('THE GRAND HOTEL', (40+dx, 14+dy, 728+dx, 82+dy), 'bodoni', c)


@picture('gr_plate', 220, 150)
def _(p):
    """Brass by the door: what it is and who has polished it away."""
    p.cloudy((196, 158, 84), .22, 6)
    p.border(6, (120, 88, 40), 2)
    p.words('THE GRAND', (20, 16, 200, 62), 'bodoni', (70, 46, 20))
    p.words('ESTABLISHED 1868', (30, 64, 190, 84), 'caps', (88, 60, 28))
    p.words('RECEPTION   LOUNGE\nBALLROOM', (30, 92, 190, 134), 'caps', (104, 74, 36))


# ==================================================================================================== the lobby
@picture('gr_clock', 192, 192)
def _(p):
    p.d.rectangle([0, 0, 192, 192], fill=(58, 34, 24))
    p.d.ellipse([4, 4, 188, 188], fill=(238, 230, 208), outline=(170, 128, 60), width=5)
    for i, n in enumerate('XII I II III IV V VI VII VIII IX X XI'.split()):
        t = math.tau*i/12
        x, y = 96+68*math.sin(t), 96-68*math.cos(t)
        p.words(n, (x-14, y-11, x+14, y+11), 'roman', INK)
    for i in range(60):
        t = math.tau*i/60
        a = 84 if i % 5 else 81
        p.d.line([(96+a*math.sin(t), 96-a*math.cos(t)), (96+87*math.sin(t), 96-87*math.cos(t))], fill=INK, width=1 if i % 5 else 2)
    p.words('KINGSMERE', (70, 118, 122, 130), 'caps', (110, 90, 60))


@picture('gr_dial', 320, 176)
def _(p):
    """Over the lift: the half round with the floors, G to 6."""
    p.cloudy((56, 34, 24), .2, 3)
    p.d.pieslice([20, 16, 300, 296], 180, 360, fill=(196, 158, 88), outline=(110, 78, 34), width=4)
    p.d.pieslice([48, 44, 272, 268], 180, 360, fill=(28, 26, 30))
    for i, n in enumerate(('G', '1', '2', '3', '4', '5', '6')):
        t = math.pi*(1-(i+.5)/7)
        x, y = 160+100*math.cos(t), 156-100*math.sin(t)
        p.words(n, (x-13, y-15, x+13, y+15), 'bodoni', (244, 226, 176))
    p.d.rectangle([0, 158, 320, 176], fill=(56, 34, 24))


@picture('gr_founder', 256, 352)
def _(p):
    """The founder in oils. He had asked for less nose; the painter was honest, and was not paid."""
    p.cloudy((52, 42, 34), .7, 9)
    d = p.d
    d.polygon([(28, 352), (56, 236), (104, 208), (154, 208), (202, 236), (230, 352)], fill=(26, 24, 30))        # the coat
    d.polygon([(106, 210), (128, 300), (152, 210)], fill=(232, 226, 212))
    d.polygon([(114, 214), (128, 226), (142, 214), (142, 232), (128, 224), (114, 232)], fill=(20, 18, 24))
    for i in range(4):
        d.ellipse([125, 242+i*18, 131, 248+i*18], fill=(206, 170, 90))
    d.arc([112, 262, 176, 312], 20, 150, fill=(214, 176, 92), width=2)                                         # a watch chain
    d.ellipse([84, 92, 172, 214], fill=(206, 158, 128))
    d.ellipse([90, 84, 166, 134], fill=(206, 160, 130))
    for s in (-1, 1):                                        # whiskers, as wide as they would let him
        for i in range(26):
            t = i/25
            y0 = 134+t*66
            d.line([(128+s*(40-t*14), y0), (128+s*(50+13*math.sin(t*3.1)), y0+18+6*math.sin(i*2.4))], fill=mixc((176, 168, 154), (222, 216, 204), (i*7 % 10)/10), width=6)
        d.ellipse([128+s*18-8, 141, 128+s*18+8, 150], fill=(214, 202, 188))
        d.ellipse([128+s*18-4, 141, 128+s*18+4, 149], fill=(58, 62, 70))
        d.polygon([(128+s*18-10, 138), (128+s*18+10, 138), (128+s*18+10, 144), (128+s*18-10, 144)], fill=(196, 148, 120))       # lids: he has heard about the bill
        d.line([(128+s*30, 132), (128+s*8, 130)], fill=(168, 160, 148), width=5)
    d.polygon([(124, 142), (134, 142), (146, 176), (128, 184), (116, 174)], fill=(188, 132, 108))
    d.ellipse([118, 164, 146, 186], fill=(196, 134, 112))
    d.line([(112, 196), (146, 194)], fill=(140, 80, 74), width=4)
    d.arc([86, 78, 170, 150], 190, 350, fill=(196, 190, 178), width=9)
    p.take(p.im.filter(ImageFilter.GaussianBlur(1.3)))
    p.fade(.20, .30, 5)


@picture('gr_founder_plate', 192, 40)
def _(p):
    p.cloudy((190, 152, 80), .2, 5)
    p.words('JOSIAH PELL  1819-1891', (8, 5, 184, 22), 'caps', (62, 42, 20))
    p.words('He slept here once and did not care for it.', (8, 23, 184, 36), 'italic', (72, 50, 24))


@picture('gr_tariff', 160, 224)
def _(p):
    """What a night costs, framed, so that nobody need ask aloud."""
    p.d.rectangle([0, 0, 160, 224], fill=CARD)
    p.border(6, (150, 120, 70), 1)
    p.words('TARIFF', (30, 14, 130, 36), 'bodoni', INK)
    for i, (a, b) in enumerate((('Single', '£74'), ('Double', '£98'), ('Sea view', '£126'), ('Sea, no view', '£98'), ('Tower suite', '£240'), ('Dog', '£6'), ('Small dog', '£6'))):
        y = 50+i*19
        p.words(a, (18, y, 108, y+15), 'garamond', INK, 14, 'left')
        p.words(b, (104, y, 142, y+15), 'garamond', INK, 14, 'right')
    p.words('Breakfast from seven.\nThe sea is at no charge.', (18, 186, 142, 214), 'italic', (90, 70, 50))


@picture('gr_events', 176, 248)
def _(p):
    """Felt, brass rail, white letters one pushes in by hand."""
    p.cloudy((22, 26, 34), .2, 7)
    p.border(4, (190, 150, 80), 4)
    p.words('TODAY', (30, 14, 146, 40), 'caps', LEAF)
    w = (236, 234, 226)
    for i, (a, b) in enumerate((('PALM COURT', 'TEA 3 TO 6'), ('BALLROOM', 'TANGO, BEGINNERS'), ('LIBRARY', 'TANGO, REGRETS'), ('ROOM 4', 'MODEL SOCIETY\n(RAILWAYS)'), ('ROOM 5', 'MODEL SOCIETY\n(THE OTHER ONE)'))):
        y = 46+i*35+(10 if i == 4 else 0)
        p.words(a, (14, y, 162, y+13), 'gill', LEAF, 13)
        p.words(b, (14, y+13, 162, y+(36 if '\n' in b else 27)), 'gill', w, 12)


@picture('gr_menu', 148, 208)
def _(p):
    p.d.rectangle([0, 0, 148, 208], fill=CARD)
    p.border(5, (150, 120, 70), 1)
    p.words('Afternoon Tea', (14, 14, 134, 40), 'palace', INK)
    p.words('sandwiches, crusts off\nscones, cream on\nfour small cakes\nnobody has ever managed', (14, 48, 134, 118), 'garamond', INK, 14)
    p.words('£6.50', (44, 124, 104, 146), 'bodoni', INK)
    p.words('with sherry £8\nwith a second sherry\nwe do not enquire', (14, 154, 134, 198), 'italic', (90, 70, 50))


@picture('gr_glass', 320, 384)
def _(p):
    """The window on the stairs: a ship coming home under a sun with too many rays, in lead."""
    q = Image.new('RGB', (640, 768), (70, 120, 160))
    d = ImageDraw.Draw(q)
    r = Random(1868)
    c = (320, 300)
    for i in range(28):                                      # the sky in rays
        t0, t1 = math.pi*(1+i/28), math.pi*(1+(i+1)/28)
        col = ((250, 214, 120), (246, 178, 92), (240, 232, 190))[i % 3]
        d.polygon([c, (c[0]+900*math.cos(t0), c[1]+900*math.sin(t0)), (c[0]+900*math.cos(t1), c[1]+900*math.sin(t1))], fill=mixc(col, (90, 150, 190), .15+.35*r.random()), outline=(20, 18, 18))
    d.pieslice([210, 190, 430, 410], 180, 360, fill=(255, 226, 120), outline=(20, 18, 18), width=5)
    for j in range(9):                                       # the sea in scales
        for i in range(-1, 9):
            x, y = i*84+(j % 2)*42, 300+j*48
            d.pieslice([x, y, x+84, y+110], 180, 360, fill=mixc((26, 92, 128), (96, 186, 186), r.random()), outline=(20, 18, 18), width=4)
    d.polygon([(170, 420), (474, 420), (436, 500), (212, 500)], fill=(150, 46, 40), outline=(20, 18, 18))
    for x, top, w in ((244, 170, 74), (330, 120, 92), (412, 190, 66)):
        d.line([(x, 420), (x, top)], fill=(20, 18, 18), width=7)
        for k in range(3):
            y = top+14+k*(420-top)/3.4
            d.polygon([(x-w*.42, y), (x+w*.5, y), (x+w*.62, y+(420-top)/3.9), (x-w*.5, y+(420-top)/3.9)], fill=(250, 244, 222) if (k+x) % 2 else (240, 214, 160), outline=(20, 18, 18))
    for i in range(0, 640, 107):                             # the leads that hold it
        d.line([(i, 0), (i, 768)], fill=(20, 18, 18), width=4)
    for i in range(0, 768, 128):
        d.line([(0, i), (640, i)], fill=(20, 18, 18), width=4)
    d.rectangle([0, 0, 639, 767], outline=(130, 30, 40), width=34)
    d.rectangle([32, 32, 607, 735], outline=(20, 18, 18), width=6)
    p.take(q.resize((320, 384), Image.LANCZOS))


@picture('gr_register', 288, 200)
def _(p):
    """The book on the desk, open at today."""
    p.d.rectangle([0, 0, 288, 200], fill=(238, 230, 208))
    for x0 in (10, 150):
        for i in range(9):
            y = 34+i*17
            p.d.line([(x0, y+14), (x0+126, y+14)], fill=(170, 186, 200), width=1)
        for x in (x0+58, x0+96):
            p.d.line([(x, 24), (x, 190)], fill=(206, 130, 120), width=1)
        p.words('NAME      FROM      ROOM', (x0, 8, x0+126, 22), 'garamond', (90, 70, 50))
    r = Random(4)
    for x0 in (10, 150):
        for i in range(9 if x0 == 10 else 5):
            y = 38+i*17
            for a, b in ((x0+3, x0+52), (x0+62, x0+92), (x0+102, x0+120)):
                x, pts = a, []
                while x < b-r.uniform(0, 14):
                    pts.append((x, y+5+r.uniform(-4, 4)))
                    x += r.uniform(2, 4)
                if len(pts) > 1:
                    p.d.line(pts, fill=(36, 40, 84) if i % 4 else (40, 34, 32), width=1)
    for i in range(18):                                      # the fold
        p.d.line([(135+i, 0), (135+i, 200)], fill=tuple(int(v*(1-.30*math.exp(-((i-9)/4)**2))) for v in (238, 230, 208)), width=1)


@picture('gr_rope_sign', 176, 88)
def _(p):
    p.cloudy((192, 154, 82), .2, 8)
    p.border(4, (110, 80, 36), 2)
    p.words('RESIDENTS ONLY', (14, 12, 162, 42), 'caps', (62, 42, 20))
    p.words('and Mrs Loveday', (30, 48, 146, 74), 'italic', (62, 42, 20))


@picture('gr_marble_top', 256, 256)
def _(p):
    """The top of the desk: green marble with white lightning in it."""
    g = np.random.default_rng(12)
    w = cloud(256, 256, g, 3, 6)
    y, x = np.mgrid[0:256, 0:256]/256
    v = np.exp(-np.abs(np.sin((x*1.6+y*.7+w*2.6)*math.pi*2))*16)
    p.take(arr(np.array([44, 78, 66], np.float32)*(.6+.8*w)[..., None]+(v*110)[..., None]))
