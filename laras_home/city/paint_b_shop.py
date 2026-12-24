"""What else is printed in Mere Records: the board, bills of concerts, names of the racks, notes by the staff, and its floor and walls."""
import math

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from paint_b import BLACK, WHITE, grad, grain, halftone, slip, star
from room_paint import Pen, arr, cloud, mixc, periodic, picture, relief, tile

YELLOW = (246, 196, 30)


@tile('carpet_mere')
def _(n):
    """Charcoal with flecks, seventeen years of feet, and what falls out of hands. Two metres."""
    g = np.random.default_rng(31)
    a = np.zeros((n, n, 3), np.float32)+np.array([82, 76, 88], np.float32)
    f = g.random((n, n))
    for lo, c in ((.965, (170, 96, 190)), (.945, (60, 160, 164)), (.93, (214, 172, 84))):
        a[(f > lo) & (f < lo+.018)] = c
    a *= (.72+.5*g.random((n, n, 1)))*(.72+.5*periodic(n, g, 3)[..., None])
    im = arr(a)
    d = ImageDraw.Draw(im)
    for i in range(34):                                       # cigarettes, trodden out
        x, y = g.integers(6, n-6, 2)
        r = g.uniform(1.2, 2.6)
        d.ellipse([x-r-1, y-r-1, x+r+1, y+r+1], fill=(30, 22, 18))
        d.ellipse([x-r*.4, y-r*.4, x+r*.4, y+r*.4], fill=(10, 8, 8))
    for i in range(26):                                       # chewing gum
        x, y = g.integers(6, n-6, 2)
        r = g.uniform(1.6, 3.2)
        d.ellipse([x-r, y-r*.8, x+r, y+r*.8], fill=(84, 80, 84))
    return im


@tile('birch')
def _(n):
    """Plywood, varnished once: long flames, a patch or two where a knot was."""
    g = np.random.default_rng(14)
    y, x = np.mgrid[0:n, 0:n]/n*math.tau
    f = np.asarray(Image.fromarray((np.tile(periodic(n, g, 4, 4), (1, 1))*255).astype(np.uint8)).resize((n, n*5), Image.BICUBIC).crop((0, 0, n, n)), np.float32)/255
    f = f*(1-np.abs(y/math.pi-1)**8)+f[::-1]*np.abs(y/math.pi-1)**8*1.
    v = .5+.5*np.sin(math.tau*f*17+3*x)
    fine = np.asarray(Image.fromarray((periodic(n, g, 32, 3)*255).astype(np.uint8)).resize((n, n*8)).crop((0, 0, n, n)), np.float32)/255
    a = np.array([226, 188, 134], np.float32)*(1-.085*v[..., None])*(.88+.24*fine[..., None])
    im = arr(a)
    d = ImageDraw.Draw(im)
    for k in range(3):
        cx, cy = g.integers(40, n-40, 2)
        d.ellipse([cx-9, cy-20, cx+9, cy+20], fill=(214, 172, 116), outline=(170, 124, 76))
    return im


@tile('brick_painted')
def _(n):
    """Bricks under six coats. 1.35 m: eighteen courses, six bricks."""
    g = np.random.default_rng(6)
    y, x = np.mgrid[0:n, 0:n]
    row = (y*18//n).astype(int)
    u = (x/n*6+(row % 2)*.5) % 1
    v = (y/n*18) % 1
    e = np.minimum(np.minimum(u, 1-u)*n/6, np.minimum(v, 1-v)*n/18)
    h = 1-np.exp(-(e/3.4)**2)+.24*periodic(n, g, 24, 4)
    lump = g.uniform(-.1, .1, (18, 7))[row, ((x/n*6+(row % 2)*.5) % 6).astype(int)]
    s = relief(h, .30)
    return arr(np.array([222, 220, 216], np.float32)*(1+s[..., None]+lump[..., None]*.35)*(.86+.2*periodic(n, g, 3)[..., None])*(.62+.38*np.clip(h, 0, 1))[..., None])


@picture('fascia_mere', 1024, 112)
def _(p):
    p.cloudy((24, 22, 24), .3, 3)
    d = p.d
    p.words('MERE', (150, 6, 424, 106), 'BAUHS93.TTF', YELLOW)
    p.words('RECORDS', (450, 6, 884, 106), 'BAUHS93.TTF', YELLOW)
    for x in (72, 952):
        for r, c in ((50, (8, 8, 9)), (40, (40, 40, 42)), (39, (8, 8, 9)), (30, (40, 40, 42)), (29, (8, 8, 9)), (18, YELLOW), (4, (8, 8, 9))):
            d.ellipse([x-r, 56-r, x+r, 56+r], fill=c)
    for y in (4, 107):
        d.line([(0, y), (1024, y)], fill=YELLOW, width=2)


@picture('label_mere', 128, 128)
def _(p):
    """The label of the disc that hangs over the street, and of whatever turns."""
    d = p.d
    d.rectangle([0, 0, 128, 128], fill=BLACK)
    d.ellipse([0, 0, 127, 127], fill=YELLOW)
    p.words('MERE', (18, 24, 110, 56), 'BAUHS93.TTF', BLACK)
    p.words('45\nRPM', (12, 58, 42, 86), 'gill', BLACK)
    p.words('SIDE A', (84, 60, 118, 74), 'gill', BLACK)
    p.words('buy, sell, argue', (24, 90, 104, 106), 'gill', BLACK)
    d.ellipse([58, 58, 70, 70], fill=(30, 30, 32))


# ---------------------------------------------------------------------------------------------------- bills
def bill(name):
    """Drawn on 196 x 280, kept at 150 x 214."""
    def keep(f):
        @picture(name, 150, 214)
        def _(p):
            q = Pen(196, 280, (128, 128, 128), sum(map(ord, name)))
            f(q)
            p.take(q.im.resize((150, 214), Image.LANCZOS))
        return f
    return keep


@bill('gig0')
def _(p):
    p.d.rectangle([0, 0, 196, 280], fill=(252, 92, 40))
    im = Image.new('L', (196, 150), 230)
    d = ImageDraw.Draw(im)
    for i, x in enumerate((36, 84, 126, 168)):                # four coats
        d.ellipse([x-12, 26, x+12, 56], fill=60)
        d.polygon([(x-26, 70), (x+26, 70), (x+20, 160), (x-20, 160)], fill=(30, 90, 50, 110)[i])
        d.pieslice([x-15, 18, x+15, 50], 170, 370, fill=20)
    p.im.paste(halftone(im.filter(ImageFilter.GaussianBlur(1.6)), 4, (24, 30, 80), (252, 226, 190)), (0, 72))
    p.words('THE HALYARDS', (8, 8, 188, 48), 'GILSANUB.TTF', WHITE)
    p.words('plus Winter Timetable (if found)', (8, 48, 188, 68), 'gill', (24, 30, 80))
    p.words('ASSEMBLY ROOMS\nFRI 11 APRIL', (8, 226, 188, 260), 'gill', WHITE)
    p.words('4.50 / 3.50 with a UB40. Doors 8. Bar till the bar says.', (8, 262, 188, 276), 'gillr', WHITE)


@bill('gig1')
def _(p):
    y, x = np.mgrid[0:280, 0:196].astype(np.float32)
    r = np.hypot(x-98, y-150)
    a = np.arctan2(y-150, x-98)
    k = ((np.floor(r/11+a/math.tau*2) % 2) > 0)[..., None]
    p.take(arr(np.where(k, np.array([10, 10, 14]), np.array([180, 250, 40]))))
    p.d.rectangle([0, 0, 196, 58], fill=(10, 10, 14))
    p.d.rectangle([0, 214, 196, 280], fill=(10, 10, 14))
    p.words('HIGH WATER', (8, 6, 188, 42), 'HATTEN.TTF', (180, 250, 40))
    p.words('all night, or until the tide', (8, 42, 188, 56), 'OCRAEXT.TTF', WHITE)
    p.words('SLUICE  MODEM  KEV\nDJ Harbourmaster', (8, 218, 188, 250), 'bahnschrift.ttf', WHITE)
    p.words('SHED 9, NORTH QUAY  SAT 21 JUNE\nBring a jumper. It is a shed.', (8, 252, 188, 276), 'consolab.ttf', (180, 250, 40))


@bill('gig2')
def _(p):
    maroon, cream = (110, 20, 28), (244, 232, 204)
    p.d.rectangle([0, 0, 196, 280], fill=cream)
    p.border(5, maroon, 3)
    p.border(11, maroon, 1)
    p.words('BANDSTAND, PROMENADE', (18, 16, 178, 32), 'caps', maroon)
    p.words("STRAKER'S YARD\nSILVER BAND", (18, 36, 178, 92), 'ROCKB.TTF', maroon)
    d = p.d
    for i in range(5):
        x = 34+i*32
        d.pieslice([x-13, 104, x+13, 130], 90, 270, fill=(214, 160, 50))
        d.polygon([(x, 104), (x+14, 98), (x+14, 136), (x, 130)], fill=(214, 160, 50))
    p.words('SUNDAYS at 3', (18, 142, 178, 176), 'ROCKB.TTF', BLACK)
    p.words('Marches, hymns, and one\nmodern number for the young', (18, 180, 178, 210), 'georgiai.ttf', BLACK)
    p.words('Deck chairs 40p', (40, 216, 156, 234), 'ROCKB.TTF', maroon)
    p.words('In the event of rain the band will play faster.', (16, 240, 180, 264), 'georgiai.ttf', BLACK)


@bill('gig3')
def _(p):
    p.take(arr(grad(196, 280, (10, 10, 40), (90, 20, 110), (240, 70, 110))))
    d = p.d
    for i in range(14):
        a = math.radians(180+i*180/13)
        d.line([(98, 214), (98+230*math.cos(a), 214+230*math.sin(a))], fill=(130, 40, 120), width=3)
    d.ellipse([58, 96, 138, 176], fill=(250, 220, 240))
    for j in range(-3, 4):
        q = math.sqrt(40**2-(j*11)**2)
        d.line([(98-q, 136+j*11), (98+q, 136+j*11)], fill=(150, 60, 140), width=1)
        d.line([(98+j*11, 136-q), (98+j*11, 136+q)], fill=(150, 60, 140), width=1)
    d.line([(98, 60), (98, 96)], fill=(20, 10, 30), width=3)
    p.words('SCHOOL DISCO\nFOR ADULTS', (8, 8, 188, 62), 'BAUHS93.TTF', (255, 230, 90))
    p.words("PALAIS, EVERY THURSDAY", (8, 190, 188, 214), 'gill', WHITE)
    p.words('Disco Dockers, records, chips.\nNo trainers. Nobody over\nhis own limit.', (14, 218, 182, 270), 'gill', (255, 230, 90))


@bill('gig4')
def _(p):
    p.cloudy((226, 222, 206), .2, 7)
    slip(p, 'WANTED', 8, 8, 170, 50, 'STENCIL.TTF', WHITE, (190, 24, 24), 2)
    p.words('DRUMMER\nfor serious band', (12, 66, 184, 112), 'LTYPEB.TTF', BLACK)
    p.words('Influences: The Anchorage, weather.\nMust have own van.\nVan more important\nthan drumming.', (12, 116, 184, 184), 'type', BLACK)
    for i in range(8):                                        # numbers to tear off, three gone
        if i in (1, 4, 5):
            p.d.rectangle([4+i*24, 214, 26+i*24, 280], fill=(40, 36, 38))
            continue
        t = Pen(60, 20, (226, 222, 206))
        t.words('Gaz 61 4417', (2, 2, 58, 18), 'type', BLACK)
        p.im.paste(t.im.rotate(90, expand=True), (6+i*24, 216))
        p.d.line([(27+i*24, 212), (27+i*24, 280)], fill=(120, 116, 104))


# ---------------------------------------------------------------------------------------------------- names of the racks
RACKS = ['A  B  C', 'INDIE & SULKING', 'JUNGLE, HEAVY WEATHER', 'SOUL  FUNK  TEA', 'REGGAE & DUB', 'JAZZ (ASK)', 'FOLK & SHANTIES', 'METAL', 'FILM, TV, DOORS', 'BRASS BANDS', '7 INCH', 'NEW THIS WEEK']
for _i, _t in enumerate(RACKS):
    def _rack(p, t=_t, i=_i):
        back, ink = ((22, 20, 22), YELLOW) if i % 3 else (YELLOW, (22, 20, 22))
        p.d.rectangle([0, 0, 160, 32], fill=back)
        p.words(t, (6, 4, 154, 28), 'FRAHV.TTF', ink)
    picture(f'rack{_i}', 160, 32)(_rack)


@picture('top_ten', 200, 200)
def _(p):
    """Chalk on black: the week's ten, by the only votes that count."""
    p.cloudy((30, 30, 32), .5, 8)
    p.words('TOP TEN', (10, 6, 130, 36), 'segoeprb.ttf', YELLOW, align='left')
    p.words('(ours)', (134, 14, 190, 34), 'print', (230, 226, 214))
    rows = ['Sluice - Undertow', 'The Halyards - Sunday League', 'Kev - Kev 001', 'Transport for Nobody', 'Lagoon - 0/1', 'Modem - Handshake', 'Sound Effects 14: Doors', 'Margaret & the Tide Tables',
            'Horse - Horse', "Straker's Yard (Mum's order)"]
    for i, t in enumerate(rows):
        p.words(f'{i+1}', (8, 40+i*15, 24, 55+i*15), 'print', YELLOW, 13, 'right')
        p.words(t, (32, 40+i*15, 196, 55+i*15), 'print', (230, 226, 214), 13, 'left')


@picture('rules', 160, 200)
def _(p):
    p.d.rectangle([0, 0, 160, 200], fill=(250, 246, 232))
    p.border(4, BLACK, 3)
    p.words('WE BUY\nRECORDS', (12, 10, 148, 70), 'FRAHV.TTF', (200, 30, 30))
    p.words('No Chart Party.\nNo Hits for Hostesses.\nNot your brother\'s, we know\nyour brother.\nCDs wiped by you,\nnot by us.', (12, 76, 148, 188), 'print', BLACK)


@picture('listen_card', 200, 100)
def _(p):
    p.d.rectangle([0, 0, 200, 100], fill=(22, 20, 22))
    p.words('LISTENING POST', (10, 6, 190, 34), 'BAUHS93.TTF', YELLOW)
    p.words('Headphones on, then choose.\nSinging along is a purchase.', (10, 38, 190, 92), 'print', WHITE)


@picture('shut_card', 160, 120)
def _(p):
    p.d.rectangle([0, 0, 160, 120], fill=(200, 30, 30))
    p.words('OPEN', (12, 8, 148, 62), 'FRAHV.TTF', WHITE)
    p.words('10 - 6   Thurs till 8\nSunday 11 - 4, quietly', (12, 66, 148, 112), 'gill', WHITE)


@picture('stickers', 256, 128)
def _(p):
    """What people have stuck on the front of the counter since 1980."""
    p.d.rectangle([0, 0, 256, 128], fill=(28, 26, 28))
    r = p.r
    for i, (t, back, ink, f) in enumerate((('KEV', (236, 60, 40), WHITE, 'ariblk.ttf'), ('sluice', BLACK, (30, 230, 150), 'BAUHS93.TTF'), ('RADIO KINGSMERE 97.1', (30, 80, 170), WHITE, 'gill'),
                                           ('I LISTENED TO DOORS', YELLOW, BLACK, 'FRAHV.TTF'), ('ROVERS', (180, 24, 30), WHITE, 'ROCKB.TTF'), ('SAVE THE YARD', WHITE, (20, 40, 100), 'STENCIL.TTF'),
                                           ('HOME TAPING IS FINE', (30, 110, 60), WHITE, 'gill'), ('horse', (120, 90, 60), WHITE, 'LTYPEB.TTF'), ('THE DIVOTS', (250, 60, 150), BLACK, 'impact.ttf'),
                                           ('THIS WAY UP', (240, 240, 230), (200, 40, 30), 'gill'), ('PORT ATHLETIC', (240, 200, 40), (20, 60, 40), 'ROCKB.TTF'), ('0/1', (190, 210, 222), (60, 90, 120), 'light'))):
        w, h = r.randrange(50, 96), r.randrange(20, 38)
        slip(p, t, (i % 4)*64+r.randrange(-8, 10), (i//4)*42+r.randrange(-4, 8), w, h, f, ink, back, r.uniform(-14, 14))
    grain(p, 6)


@picture('flyers', 248, 160)
def _(p):
    """Flyers in their heaps on a ledge."""
    p.d.rectangle([0, 0, 256, 160], fill=(36, 32, 34))
    r = p.r
    cs = [(250, 90, 40), (180, 250, 40), (250, 230, 90), (90, 200, 230), (240, 100, 170), (240, 236, 224), (130, 90, 200), (60, 180, 120)]
    ts = ['HIGH WATER', 'QUIZ', 'FAT SAM', 'SLOW BOAT\nTHURS', 'OPEN MIC\n(sorry)', 'KEV\nLIVE', 'JUMBLE', '2 for 1\nTATTOO']
    for i in range(8):
        x, y = (i % 4)*64+4, (i//4)*80+5
        for k in range(3):
            slip(p, ts[i] if k == 2 else ' ', x+k*1.5, y+k, 54, 68, ('impact.ttf', 'FRAHV.TTF', 'BAUHS93.TTF', 'type')[i % 4], BLACK if i % 3 else (120, 20, 30), cs[i] if k == 2 else mixc(cs[i], (0, 0, 0), .4),
                 r.uniform(-4, 4))


@picture('spines', 256, 128)
def _(p):
    """Records seen from their backs, as they stand behind the counter."""
    x = 0
    r = p.r
    while x < 256:
        w = r.choice((1, 2, 2, 3))
        c = r.choice(((230, 226, 214), (20, 20, 22), (180, 40, 36), (40, 70, 130), (230, 190, 60), (60, 110, 80), (200, 196, 186), (110, 60, 130), (220, 120, 50), (240, 238, 230)))
        p.d.rectangle([x, 0, x+w-1, 128], fill=c)
        if w > 1:
            for y in range(12+r.randrange(20), 110, 3):
                if r.random() < .55:
                    p.d.point([(x, y)], fill=mixc(c, (0, 0, 0) if sum(c) > 380 else (255, 255, 255), .7))
        p.d.line([(x+w, 0), (x+w, 128)], fill=(16, 14, 14))
        x += w+1


@picture('tee', 128, 128)
def _(p):
    p.d.rectangle([0, 0, 128, 128], fill=(24, 22, 24))
    p.d.ellipse([24, 14, 104, 94], fill=YELLOW)
    p.d.ellipse([54, 44, 74, 64], fill=(24, 22, 24))
    for r in (34, 28, 22):
        p.d.ellipse([64-r, 54-r, 64+r, 54+r], outline=(24, 22, 24))
    p.words('MERE RECORDS\nstill here', (8, 96, 120, 126), 'gill', YELLOW)


assert periodic and star and cloud
