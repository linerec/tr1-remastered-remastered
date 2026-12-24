"""What is printed, painted and woven in the public library, the seamen's church and Mrs Pellow's kitchen (places_d.py)."""
import math
from random import Random

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from room_paint import CREAM, GOLD, PICTURES, Pen, arr, cloud, etching, font, mixc, periodic, picture, planking, tile

# ==================================================================================================== the library
ROW, HIGH = .72, .27                                          # metres of a painted row of books, and how high its picture is
CLOTHS = [(92, 28, 24), (32, 46, 74), (36, 62, 48), (122, 92, 50), (58, 44, 38), (112, 60, 28), (74, 76, 84), (136, 40, 34), (44, 78, 88), (30, 30, 34), (88, 34, 60), (104, 104, 70)]
JACKETS = [(196, 60, 44), (236, 206, 90), (56, 112, 168), (240, 238, 230), (30, 34, 40), (90, 150, 110), (214, 120, 50), (150, 60, 120), (120, 170, 200), (222, 190, 170)]


def row_of(i):
    """The books of a row: (from, to, high, deep, colour, how new)."""
    r = Random(700+i)
    out, x = [], 0.
    new = (0, 0, .25, .5, .85, 1.)[i]
    while x < ROW-.012:
        if r.random() < .05 and x > .1:                     # one is out
            x += r.uniform(.012, .04)
        run = r.random() < .16                              # a set: the same again and again
        kind = r.random() < new
        w, h, c = r.uniform(.016, .046), r.uniform(.185, .262), r.choice(JACKETS if kind else CLOTHS)
        for _ in range(r.randint(3, 7) if run else 1):
            q = min(w, ROW-x)
            if q < .010:
                break
            out.append((x, x+q, h, r.uniform(.13, .165) if not run else .15, c, kind))
            x += q
        else:
            continue
        break
    return out


def _spines(i):
    @picture(f'd_spines{i}', 512, 104)
    def _(p):
        r = Random(30+i)
        k, v = 512/ROW, 104/HIGH
        p.d.rectangle([0, 0, 512, 104], fill=(20, 16, 14))
        for a, b, h, _d, c, new in row_of(i):
            x0, x1, y0 = a*k, b*k, 104-h*v
            c = mixc(c, (128, 116, 98), r.uniform(0, .2) if not new else r.uniform(0, .06))
            p.d.rectangle([x0, y0, x1, 104], fill=c)
            for q in range(int(x0), int(x1)+1):              # a back is round
                t = (q-x0)/max(x1-x0, 1)*2-1
                p.d.line([(q, y0), (q, 104)], fill=mixc(c, (0, 0, 0), .5*abs(t)**3+.03))
            m, wide = (x0+x1)/2, x1-x0
            ink = GOLD if not new else ((250, 248, 240) if sum(c) < 380 else (30, 30, 34))
            if not new:
                for y in (.10, .86) if r.random() < .6 else (.08, .30, .34, .88):
                    p.d.line([(x0+1, y0+(104-y0)*y), (x1-1, y0+(104-y0)*y)], fill=ink, width=1)
            top, end = y0+(104-y0)*.14, y0+(104-y0)*r.uniform(.45, .70)
            y = top
            while y < end:                                  # a title that runs down the back
                s = r.uniform(2, 6)
                p.d.line([(m, y), (m, min(end, y+s))], fill=ink, width=max(1, int(wide*.28)))
                y += s+1.6
            if wide > 9:                                    # the number, white, at the foot
                p.d.rectangle([x0+1, 104-17, x1-1, 104-7], fill=(232, 228, 214))
                p.d.line([(x0+3, 104-13), (x1-3, 104-13)], fill=(50, 46, 44), width=1)
                p.d.line([(x0+3, 104-10), (m+1, 104-10)], fill=(50, 46, 44), width=1)


for _i in range(6):
    _spines(_i)


@tile('d_parquet')
def _(n):
    """Oak blocks laid herringbone, two to one, ninety years of boots."""
    g = np.random.default_rng(61)
    w = n//8
    y, x = np.mgrid[0:n, 0:n]
    i, j = x//w, y//w
    k = (i+j) % 4
    flat = k < 2
    i0, j0 = np.where(flat, i-k, i), np.where(flat, j, j-(k-2))                                          # where its block begins
    u, v = np.where(flat, x-i0*w, y-j0*w), np.where(flat, y-j0*w, x-i0*w)                                 # along it, across it
    who = (i0 % 8)*8+(j0 % 8)
    tone, shift = g.uniform(.72, 1.16, 64).astype(np.float32)[who], g.integers(0, n, 64)[who]
    hue = g.uniform(-1, 1, 64).astype(np.float32)[who]
    grain = np.asarray(arr(periodic(n, g, 4, 6)*255).resize((n*5, n)), np.float32)/255
    a = np.array([150, 108, 68], np.float32)*tone[..., None]*(.70+.6*grain[(v*3+shift) % n, (u+shift) % (n*5)])[..., None]
    a *= 1+hue[..., None]*np.array([.05, 0, -.07], np.float32)
    e = np.minimum(np.minimum(u, 2*w-1-u), np.minimum(v, w-1-v))
    a *= (1-.60*np.exp(-e/1.3))[..., None]
    return arr(a*(.86+.28*periodic(n, g, 3)[..., None]))


@tile('d_cork')
def _(n):
    """Cork lino, brown, waxed on Mondays."""
    g = np.random.default_rng(62)
    a = np.array([124, 92, 60], np.float32)*(.80+.4*periodic(n, g, 60, 3)[..., None])
    return arr(a*(.84+.3*periodic(n, g, 4)[..., None]))


@tile('d_granite')
def _(n):
    """Blocks of dressed granite, five courses."""
    g = np.random.default_rng(63)
    a = np.array([150, 148, 152], np.float32)*(.72+.52*periodic(n, g, 60, 3)[..., None])*(.86+.28*periodic(n, g, 4)[..., None])
    y, x = np.mgrid[0:n, 0:n]
    h = n//4
    row = y//h
    e = np.minimum(np.minimum(y % h, h-1-y % h), np.minimum((x+row % 2*(n//4)) % (n//2), n//2-1-(x+row % 2*(n//4)) % (n//2)))
    return arr(a*(1-.45*np.exp(-e/2.6))[..., None])


def carved(p, text, stone=(206, 196, 172), face='caps', box=None):
    """Letters cut into stone: dark above, light below."""
    w, h = p.w, p.h
    p.cloudy(stone, .22, 8)
    box = box or (w*.03, h*.14, w*.97, h*.86)
    s = p.words(text, (box[0], box[1]+1.6, box[2], box[3]+1.6), face, mixc(stone, (255, 255, 255), .55))
    p.words(text, box, face, (88, 78, 62), size=s)


@picture('d_libname', 1024, 84)
def _(p):
    carved(p, 'KINGSMERE  FREE  PUBLIC  LIBRARY')


@picture('d_libdate', 160, 64)
def _(p):
    carved(p, 'MCMVI')


@picture('d_libread', 320, 48)
def _(p):
    carved(p, 'READING ROOM')


@picture('d_libhours', 208, 256)
def _(p):
    p.d.rectangle([0, 0, 208, 256], fill=(24, 44, 36))
    p.border(7, GOLD, 2)
    p.words('BOROUGH OF KINGSMERE', (18, 16, 190, 32), 'caps', GOLD)
    p.words('Public Library', (18, 36, 190, 66), 'bodoni', CREAM)
    for i, (a, b) in enumerate((('MONDAY - FRIDAY', '9.30 - 7'), ('SATURDAY', '9.30 - 5'), ('SUNDAY', 'Shut'))):
        p.words(a, (18, 80+i*42, 190, 95+i*42), 'gill', CREAM)
        p.words(b, (18, 97+i*42, 190, 116+i*42), 'gillr', GOLD)
    p.words('Dogs are asked to wait.\nThey may be read to later.', (18, 210, 190, 242), 'italic', CREAM)


@picture('d_laylight', 256, 384)
def _(p):
    """One field of the leaded ceiling light: pale quarries, a border, a wheel of sea green."""
    d = p.d
    w, h = 256, 384
    r = p.r
    lead = (30, 32, 32)
    d.rectangle([0, 0, w, h], fill=(236, 236, 214))
    for i in range(8):
        for j in range(12):
            t = r.uniform(.0, .12)
            d.rectangle([i*32, j*32, i*32+32, j*32+32], fill=mixc((240, 240, 222), r.choice(((214, 226, 196), (232, 220, 180), (206, 222, 222))), t*5), outline=lead)
    for a, c in ((0, (120, 164, 128)), (14, (226, 190, 96))):
        d.rectangle([a, a, w-1-a, h-1-a], outline=c, width=12)
        d.rectangle([a+13, a+13, w-14-a, h-14-a], outline=lead, width=2)
    for i in range(0, w, 32):
        d.line([(i, 0), (i, 26)], fill=lead, width=2)
        d.line([(i, h-26), (i, h)], fill=lead, width=2)
    for j in range(0, h, 32):
        d.line([(0, j), (26, j)], fill=lead, width=2)
        d.line([(w-26, j), (w, j)], fill=lead, width=2)
    cx, cy = w/2, h/2
    d.ellipse([cx-74, cy-74, cx+74, cy+74], fill=(216, 226, 196), outline=lead, width=3)
    for k in range(12):
        a, b = math.tau*k/12, math.tau*(k+1)/12
        d.polygon([(cx, cy), (cx+66*math.cos(a), cy+66*math.sin(a)), (cx+70*math.cos((a+b)/2), cy+70*math.sin((a+b)/2)), (cx+66*math.cos(b), cy+66*math.sin(b))],
                  fill=(112, 160, 140) if k % 2 else (232, 206, 120), outline=lead)
    d.ellipse([cx-22, cy-22, cx+22, cy+22], fill=(176, 78, 56), outline=lead, width=3)
    p.fade(.02, .16, 9)


CLASSES = [('000', 'GENERAL'), ('200', 'RELIGION'), ('300', 'SOCIETY'), ('500', 'SCIENCE'), ('600', 'USEFUL ARTS'), ('700', 'FINE ARTS'), ('800', 'LETTERS'), ('910', 'TRAVEL'), ('940', 'HISTORY'),
           ('F', 'FICTION')]


def _class(i, number, word):
    @picture(f'd_class{i}', 128, 96)
    def _(p):
        p.d.rectangle([0, 0, 128, 96], fill=(26, 22, 20))
        p.border(3, GOLD, 2)
        p.words(number, (12, 8, 116, 62), 'bodoni', GOLD)
        p.words(word, (10, 66, 118, 86), 'gill', CREAM)


for _i, _c in enumerate(CLASSES):
    _class(_i, *_c)


@picture('d_clock', 256, 256)
def _(p):
    p.d.rectangle([0, 0, 256, 256], fill=(236, 230, 210))
    p.fade(.08, .10, 5)
    c = 128
    p.d.ellipse([6, 6, 250, 250], outline=(30, 28, 26), width=3)
    p.d.ellipse([18, 18, 238, 238], outline=(30, 28, 26), width=1)
    for m in range(60):
        a = math.tau*m/60
        r0 = 108 if m % 5 else 100
        p.d.line([(c+r0*math.sin(a), c-r0*math.cos(a)), (c+116*math.sin(a), c-116*math.cos(a))], fill=(30, 28, 26), width=1 if m % 5 else 4)
    for i, n in enumerate(('XII', 'I', 'II', 'III', 'IIII', 'V', 'VI', 'VII', 'VIII', 'IX', 'X', 'XI')):
        a = math.tau*i/12
        im = Image.new('L', (56, 40))
        q = ImageDraw.Draw(im)
        f = font('roman', 22)
        b = q.textbbox((0, 0), n, font=f)
        q.text((28-(b[2]-b[0])/2-b[0], 20-(b[3]-b[1])/2-b[1]), n, font=f, fill=255)
        im = im.rotate(-i*30 if i not in (4, 5, 6, 7, 8) else 180-i*30, expand=True, resample=Image.BICUBIC)
        x, y = c+84*math.sin(a), c-84*math.cos(a)
        p.im.paste((28, 26, 24), (int(x-im.width/2), int(y-im.height/2)), im)
    p.words('GRIMWADE\nKINGSMERE', (92, 158, 164, 182), 'gillr', (60, 54, 48))


@picture('d_silence', 256, 96)
def _(p):
    p.d.rectangle([0, 0, 256, 96], fill=(238, 232, 214))
    p.border(4, (30, 28, 26), 3)
    p.words('SILENCE', (20, 10, 236, 60), 'bodoni', (30, 28, 26))
    p.words('The clock has permission.', (20, 64, 236, 84), 'italic', (110, 30, 26))


@picture('d_donors', 256, 352)
def _(p):
    """Gold on oak: who paid for it."""
    a = np.zeros((352, 256, 3), np.float32)
    a[:] = (58, 36, 22)
    g = np.random.default_rng(12)
    streak = np.asarray(Image.fromarray((g.random((8, 256))*255).astype(np.uint8)).resize((256, 352), Image.BICUBIC), np.float32)/255
    p.take(arr(a*(.74+.5*streak)[..., None]))
    p.border(6, GOLD, 2)
    p.words('BENEFACTORS', (24, 14, 232, 44), 'caps', GOLD)
    rows = (('1906', 'Josiah Straker, shipbuilder'), ('1907', 'Tarn & Sons, brewers'), ('1907', 'Seven Ladies of the Parade'), ('1911', 'Capt. Isaac Vane'), ('1919', 'The Dockers of No. 4 Gate'),
            ('1926', 'Anonymous, in farthings'), ('1938', 'Miss E. Fairweather'), ('1947', 'The Swedish Fleet, one atlas'), ('1953', 'Oxley Tobacco Co.'), ('1964', "Tolliver's Biscuits"),
            ('1985', 'A Borrower, conscience money'))
    for i, (y, t) in enumerate(rows):
        yy = 56+i*25
        p.words(y, (20, yy, 58, yy+18), 'roman', GOLD, 15, 'left')
        p.words(t, (64, yy, 238, yy+18), 'roman', (230, 196, 120), 15, 'left')


@picture('d_plan1836', 320, 240)
def _(p):
    """The town when the Courier began."""
    p.cloudy((216, 200, 164), .24, 5)
    r = Random(5)
    ink = (70, 52, 36)
    shore = [(0, 168)]+[(i*32, 168+18*math.sin(i*.9)+r.uniform(-7, 7)) for i in range(1, 11)]
    p.d.polygon(shore+[(320, 240), (0, 240)], fill=(168, 178, 160))
    for k in range(1, 5):
        p.d.line([(x, y+k*5) for x, y in shore], fill=mixc((168, 178, 160), ink, .3-.05*k), width=1)
    p.d.line(shore, fill=ink, width=2)
    for i in range(9):                                      # streets run down to the water
        x = 24+i*34+r.uniform(-6, 6)
        for j in range(6):
            y = 30+j*22+r.uniform(-3, 3)
            for s in (-1, 1):
                if r.random() < .82:
                    p.d.rectangle([x+s*8-5, y, x+s*8+5, y+r.uniform(8, 17)], fill=mixc((216, 200, 164), ink, r.uniform(.35, .6)))
    p.d.ellipse([146, 60, 176, 86], outline=ink, width=2)
    for x in (86, 150, 232):
        p.d.rectangle([x, 160, x+7, 206], fill=ink)
    p.d.rectangle([12, 10, 146, 32], fill=(224, 210, 176), outline=ink)
    p.words('KINGSMERE  1836', (18, 13, 140, 29), 'roman', ink)
    p.border(3, ink, 2)


def _opac(i, lines):
    @picture(f'd_opac{i}', 192, 144)
    def _(p):
        p.d.rectangle([0, 0, 192, 144], fill=(4, 14, 8))
        for j, t in enumerate(lines):
            p.words(t, (10, 8+j*15, 184, 21+j*15), 'type', (92, 240, 130) if j else (200, 255, 210), 12, 'left')


_opac(0, ('KINGSMERE LIBRARIES', '', '1  AUTHOR', '2  TITLE', '3  SUBJECT', '4  GIVE UP', '', 'CHOOSE 1-4 >_'))
_opac(1, ('SEARCH: TIDES', '', '0 TITLES FOUND', '', 'DID YOU MEAN:', '  TILES     (41)', '  TITHES     (3)', 'TRY THE CARDS >_'))


@picture('d_moving', 256, 160)
def _(p):
    p.d.rectangle([0, 0, 256, 160], fill=(244, 236, 150))
    p.words('THE CATALOGUE IS MOVING\nTO THESE MACHINES', (14, 12, 242, 66), 'plain', (26, 26, 30))
    p.words('It has been moving since October.\nUntil it arrives the cards are right.', (14, 74, 242, 112), 'light', (26, 26, 30))
    p.words('H. Quill, Librarian', (90, 122, 242, 150), 'hand', (30, 50, 130))


@picture('d_labels', 384, 256)
def _(p):
    """What stands on the drawers of the catalogue: twelve across, eight down."""
    p.d.rectangle([0, 0, 384, 256], fill=(222, 210, 176))
    r = Random(3)
    first = ['A', 'Ba', 'Be', 'Br', 'Ca', 'Ch', 'Co', 'Da', 'De', 'Do', 'Ea', 'El', 'Fa', 'Fi', 'Fo', 'Ga', 'Go', 'Gr', 'Ha', 'He', 'Ho', 'Hu', 'I', 'Ja', 'Jo', 'Ka', 'Ki', 'La', 'Le', 'Lo', 'Ma', 'Mc',
             'Me', 'Mi', 'Mo', 'Mu', 'Na', 'Ne', 'No', 'Oa', 'Os', 'Pa', 'Pe', 'Pi', 'Po', 'Pr', 'Q', 'Ra', 'Ri', 'Ro', 'Sa', 'Sc', 'Se', 'Sh', 'Si', 'Sm', 'So', 'St', 'Su', 'Ta', 'Te', 'Th', 'Ti', 'To', 'Tr',
             'Tu', 'U', 'Va', 'Ve', 'Vi', 'Wa', 'We', 'Wh', 'Wi', 'Wo', 'Wr', 'X', 'Ya', 'Yo', 'Z', '000', '100', '200', '300', '400', '500', '600', '700', '800', '900', 'Maps', 'Tides', 'Ships', 'Local', 'Lost', '?']
    for k in range(96):
        x, y = k//8*32, k % 8*32
        c = mixc((230, 220, 188), (190, 166, 116), r.random()*.7)
        p.d.rectangle([x+1, y+1, x+30, y+30], fill=c)
        p.words(first[k], (x+3, y+5, x+29, y+27), 'type', (40, 30, 26), 19)


@picture('d_board', 384, 256)
def _(p):
    """A notice board: green baize, too many pins."""
    p.cloudy((52, 74, 54), .24, 4)
    r = Random(8)
    notes = [((238, 234, 220), 'READING GROUP', 'Thursdays 7.30\nThis month: something\nshorter'), ((250, 232, 120), 'LOST', 'One umbrella, black.\nWe have forty. Describe it.'),
             ((214, 230, 240), 'FAMILY HISTORY', 'Bring a pencil and\nlow expectations'), ((240, 206, 210), 'STORY TIME', 'Sat 10.30\nunder sevens and\ntheir lions'),
             ((236, 236, 236), 'FINES', '8p a day.\nWe do remember you.'), ((220, 240, 210), 'MODEL SHIPS', 'Kingsmere Society\nmeets above the glue shop'), ((240, 236, 214), 'VOTE 1 MAY', 'Polling station:\nhere. Quietly.'),
             ((244, 220, 180), 'WANTED', 'Volume III of anything.\nWe have the others.')]
    for i, (c, a, b) in enumerate(notes):
        x, y = 10+(i % 4)*92+r.uniform(-3, 3), 12+(i//4)*122+r.uniform(-4, 5)
        im = Image.new('RGB', (84, 104), c)
        q = Pen(84, 104)
        q.take(im)
        q.words(a, (5, 6, 79, 26), 'plain', (30, 28, 30))
        q.words(b, (5, 30, 79, 84), 'light', (50, 46, 46))
        im = q.im.rotate(r.uniform(-4, 4), expand=True, fillcolor=(52, 74, 54), resample=Image.BICUBIC)
        p.im.paste(im, (int(x), int(y)))
        p.d.ellipse([x+40, y+3, x+47, y+10], fill=r.choice([(200, 40, 36), (40, 80, 170), (230, 200, 60)]))


@picture('d_enquire', 320, 56)
def _(p):
    p.d.rectangle([0, 0, 320, 56], fill=(30, 26, 24))
    p.border(4, GOLD, 2)
    p.words('ISSUES   RETURNS   ENQUIRIES', (16, 14, 304, 42), 'caps', GOLD)


def _daily(i, head, lead, face, paper):
    @picture(f'd_daily{i}', 192, 264)
    def _(p):
        p.d.rectangle([0, 0, 192, 264], fill=paper)
        p.words(head, (8, 6, 184, 32), face, (26, 24, 22))
        p.d.line([(8, 36), (184, 36)], fill=(60, 54, 50), width=1)
        p.words(lead, (8, 40, 184, 84), 'roman', (24, 22, 20))
        p.im.paste(etching(100, 76, 80+i, 'ship' if i % 2 else 'town', (50, 46, 42), mixc(paper, (120, 116, 108), .3)), (8, 90))
        p.lines((114, 90, 184, 166), 11, (96, 90, 82), 1)
        for k in range(3):
            p.lines((8+k*60, 174, 62+k*60, 258), 14, (96, 90, 82), 1)
        p.fade(.12, .12, i)


_daily(0, 'The Kingsmere Courier', 'BRIDGE TO CLOSE\nFOR A LOOK AT IT', 'old', (218, 210, 190))
_daily(1, 'The Shipping Intelligencer', 'FOG EXPECTED\nWHERE SEEN', 'bodoni', (222, 216, 198))
_daily(2, 'Northern Ledger', 'ELECTION: BOTH SIDES\nCERTAIN', 'serif', (226, 204, 186))
_daily(3, 'The Angler & Tide', 'IT WAS THIS BIG', 'slab', (216, 212, 196))


@picture('d_openbook', 256, 176)
def _(p):
    """Two pages, somebody else's pencil in the margin."""
    p.d.rectangle([0, 0, 256, 176], fill=(234, 226, 204))
    for x in range(256):
        t = abs(x-128)/128
        if t < .16:
            p.d.line([(x, 0), (x, 176)], fill=mixc((150, 138, 116), (234, 226, 204), t/.16))
    p.lines((16, 18, 112, 160), 15, (84, 78, 70), 1)
    p.lines((144, 92, 240, 160), 8, (84, 78, 70), 1)
    p.im.paste(etching(92, 62, 9, 'ship', (60, 52, 44), (224, 214, 190)), (146, 18))
    p.words('No.', (112, 60, 126, 72), 'hand', (90, 90, 96))


@picture('d_datelabel', 128, 176)
def _(p):
    p.d.rectangle([0, 0, 128, 176], fill=(240, 234, 214))
    p.words('DATE DUE', (10, 6, 118, 24), 'gill', (30, 40, 90))
    r = Random(2)
    for i in range(18):
        x, y = 12+(i % 3)*36, 32+(i//3)*22
        p.words(r.choice(('4 MAR', '18 FEB', '21 JAN', '11 MAR', '3 DEC', '25 MAR')), (x+r.uniform(-3, 3), y+r.uniform(-3, 3), x+34, y+14), 'type', mixc((70, 40, 120), (240, 234, 214), r.random()*.6))


@picture('d_newssign', 224, 72)
def _(p):
    p.d.rectangle([0, 0, 224, 72], fill=(238, 232, 214))
    p.border(3, (30, 28, 26), 2)
    p.words('NEWSPAPERS', (12, 8, 212, 38), 'caps', (30, 28, 26))
    p.words('Leave the crossword as you found it.', (12, 42, 212, 62), 'italic', (110, 30, 26))



def door_word(name, text):
    @picture(name, 160, 44)
    def _(p):
        p.d.rectangle([0, 0, 160, 44], fill=(26, 22, 20))
        p.border(3, GOLD, 1)
        p.words(text, (10, 9, 150, 35), 'caps', GOLD)


door_word('d_door_staff', 'STAFF')
door_word('d_door_local', 'LOCAL HISTORY')


@picture('d_founder', 160, 112)
def _(p):
    p.cloudy((196, 150, 74), .3, 4)
    ink = (60, 38, 16)
    p.border(4, ink, 2)
    p.words('JOSIAH STRAKER', (12, 12, 148, 36), 'caps', ink)
    p.words('1839 - 1911', (30, 38, 130, 54), 'roman', ink)
    p.words('He built ships and could not\nread their names until forty.', (10, 60, 150, 100), 'italic', ink)


# ==================================================================================================== the seamen's church
BLUE, DEEP, CHALK, PINE = (52, 92, 140), (28, 50, 88), (236, 236, 228), (206, 170, 122)


@tile('d_pine')
def _(n):
    """Pine boards, scrubbed white with sand and soap every Friday."""
    return planking(n, 71, (214, 184, 142), 58, 66, .5, False)


@tile('d_gingham')
def _(n):
    """Blue and white checks for a long table."""
    y, x = np.mgrid[0:n, 0:n]
    q = n//16
    a, b = (x//q) % 2, (y//q) % 2
    t = (a*.5+b*.5)[..., None]
    g = np.random.default_rng(72)
    return arr((np.array([238, 238, 232], np.float32)*(1-t)+np.array([64, 100, 156], np.float32)*t)*(.88+.2*g.random((n, n, 1)))*(.92+.14*periodic(n, g, 4)[..., None]))


@picture('d_sjsign', 768, 96)
def _(p):
    p.cloudy((30, 54, 92), .16, 7)
    p.border(5, (232, 232, 224), 2)
    p.words('SJ\u00d8MANNSKIRKE    SJ\u00d6MANSKYRKA', (28, 12, 740, 58), 'gill', (240, 238, 228))
    p.words("Nordic Seamen's Church, Kingsmere", (150, 62, 618, 84), 'garamond', (214, 206, 170))


@picture('d_sjhours', 208, 176)
def _(p):
    p.d.rectangle([0, 0, 208, 176], fill=(240, 238, 230))
    p.border(4, DEEP, 2)
    p.words('OPEN  10 - 21  EVERY DAY', (14, 14, 194, 34), 'gill', DEEP)
    p.words('\u00c5pent  \u00b7  \u00d6ppet  \u00b7  \u00c5bent  \u00b7  Avoinna', (14, 38, 194, 54), 'garamond', (90, 100, 120))
    p.words('Sunday service at 11', (14, 64, 194, 84), 'gillr', DEEP)
    p.words('Waffles after. Shoes may stay on.\nIf you are from a ship you are from here.', (14, 94, 194, 128), 'garamond', (60, 66, 82))
    p.words('Ring twice at night.', (14, 140, 194, 160), 'garamond', (150, 50, 44))


@picture('d_flagno', 66, 48)
def _(p):
    p.d.rectangle([0, 0, 66, 48], fill=(186, 32, 44))
    p.d.rectangle([18, 0, 29, 48], fill=(240, 240, 240))
    p.d.rectangle([0, 18, 66, 29], fill=(240, 240, 240))
    p.d.rectangle([21, 0, 26, 48], fill=(18, 38, 92))
    p.d.rectangle([0, 21, 66, 26], fill=(18, 38, 92))


@picture('d_flagse', 66, 42)
def _(p):
    p.d.rectangle([0, 0, 66, 42], fill=(16, 92, 158))
    p.d.rectangle([20, 0, 28, 42], fill=(250, 200, 20))
    p.d.rectangle([0, 17, 66, 25], fill=(250, 200, 20))


def _avis(i, name, head, face, ink):
    @picture(f'd_avis{i}', 160, 112)
    def _(p):
        paper = (222, 218, 204)
        p.d.rectangle([0, 0, 160, 112], fill=paper)
        p.words(name, (6, 5, 154, 27), face, ink)
        p.d.line([(6, 30), (154, 30)], fill=(60, 60, 66), width=1)
        p.words(head, (6, 33, 154, 60), 'roman', (26, 26, 30))
        p.im.paste(etching(62, 42, 60+i, 'town' if i % 2 else 'ship', (50, 50, 54), (178, 176, 168)), (6, 64))
        p.lines((74, 64, 154, 106), 8, (100, 98, 94), 1)
        p.fade(.06, .1, i)


_avis(0, 'Nordhavn Tidende', 'FERGA GIKK\nI RUTE', 'old', (30, 30, 36))
_avis(1, 'Storsk\u00e4rs-Nytt', 'V\u00c5REN DR\u00d6JER', 'slab', (24, 62, 120))
_avis(2, 'Fyrbladet', 'MER SILD ENN\nVENTET', 'bodoni', (150, 26, 30))
_avis(3, 'Ytter\u00f6 Allehanda', '\u00c4LGEN TILLBAKA\nI HAMNEN', 'serif', (30, 30, 36))


@picture('d_guests', 288, 192)
def _(p):
    """The guest book, open: ships, homes, a remark."""
    p.d.rectangle([0, 0, 288, 192], fill=(240, 234, 214))
    for x in range(288):
        t = abs(x-144)/144
        if t < .12:
            p.d.line([(x, 0), (x, 192)], fill=mixc((160, 150, 126), (240, 234, 214), t/.12))
    inks = [(30, 40, 110), (24, 24, 30), (40, 60, 130), (90, 30, 40)]
    left = ['14.2.  M/S Nordkyn', 'Leif, Arne og Jonas', 'Takk for vaflene', '', '19.2.  Stjernvik', 'Karin, stewardess', 'Tre m\u00e5nader till', '', '27.2.  Two from the yard', 'Not religious. Good soup.']
    right = ['3.3.  Fr\u00f8ya II', 'Hele mannskapet', 'Kaffen var sterk nok', '', '8.3.  Pekka, alone', 'Kiitos', '', '9.3.  Mrs Dunmore', 'My father sailed from Moss.', 'I lit one for him.']
    for page, x in ((left, 14), (right, 158)):
        for i, t in enumerate(page):
            y = 14+i*17
            p.d.line([(x, y+15), (x+116, y+15)], fill=(196, 200, 204), width=1)
            if t:
                p.words(t, (x+2, y, x+116, y+15), 'hand', inks[(i+(x > 99))//4 % 4], 13, 'left')


@picture('d_minne', 192, 256)
def _(p):
    """Ships, not names: the names are in the book beside the altar."""
    p.d.rectangle([0, 0, 192, 256], fill=(238, 236, 226))
    p.border(5, BLUE, 2)
    p.words('TIL MINNE   TILL MINNE', (16, 14, 176, 34), 'caps', DEEP)
    p.words('those who did not come in', (20, 36, 172, 52), 'italic', (96, 104, 120))
    rows = [('D/S Varholm', '1917'), ('Skonnert Ingeborg', '1921'), ('D/S Svanvik', '1940'), ('M/T Kvasfjell', '1942'), ('S/S Gr\u00f6nsk\u00e4r', '1943'), ('Else, of nowhere far', '1953'), ('M/S Tornholm', '1968'), ('Two brothers, one boat', '1987')]
    for i, (a, b) in enumerate(rows):
        p.words(a, (18, 62+i*22, 140, 78+i*22), 'garamond', (40, 46, 62), 15, 'left')
        p.words(b, (144, 62+i*22, 176, 78+i*22), 'garamond', (40, 46, 62), 15, 'right')
    p.d.line([(60, 242), (132, 242)], fill=BLUE, width=2)


@picture('d_antep', 384, 176)
def _(p):
    """The cloth of the altar: the sea in five blues, woven by somebody's aunt, and a line of gold where it ends."""
    rows = [(196, 212, 220), (140, 176, 204), (88, 134, 180), (52, 92, 146), (30, 56, 102)]
    p.d.rectangle([0, 0, 384, 176], fill=(226, 226, 214))
    for i, c in enumerate(rows):
        y = 46+i*28
        pts = [(x, y+7*math.sin(x/384*math.tau*(2+i*.5)+i*1.3)) for x in range(0, 390, 6)]
        p.d.polygon(pts+[(390, 176), (0, 176)], fill=c)
    p.d.line([(x, 46+7*math.sin(x/384*math.tau*2)) for x in range(0, 390, 6)], fill=(214, 176, 92), width=3)
    g = np.random.default_rng(5)
    a = np.asarray(p.im, np.float32)
    weave = (.90+.12*((np.arange(384)//2 % 2)[None, :] ^ (np.arange(176)//2 % 2)[:, None]))[..., None]
    p.take(arr(a*weave*(.94+.1*g.random((176, 384, 1)))))


@picture('d_roundwin', 224, 224)
def _(p):
    """The window over the altar: sky, one gull, water; leaded."""
    d, lead = p.d, (26, 30, 36)
    d.rectangle([0, 0, 224, 224], fill=(206, 226, 236))
    bands = [((232, 236, 220), 0), ((214, 230, 236), 44), ((244, 226, 168), 96), ((120, 170, 200), 126), ((74, 126, 172), 156), ((44, 86, 138), 188)]
    for c, y in bands:
        d.rectangle([0, y, 224, 224], fill=c)
    d.ellipse([84, 78, 140, 134], fill=(250, 214, 120), outline=lead, width=3)
    d.rectangle([0, 126, 224, 156], fill=(120, 170, 200))
    r = p.r
    for c, y in bands[1:]:
        d.line([(0, y), (224, y+r.uniform(-5, 5))], fill=lead, width=3)
    for i in range(9):
        x = 12+i*25+r.uniform(-4, 4)
        d.line([(x, 0), (x+r.uniform(-10, 10), 96)], fill=lead, width=2)
        d.line([(x+9, 126), (x+r.uniform(-4, 22), 224)], fill=lead, width=2)
    for x, a, b in ((58, 180, 330), (86, 210, 360)):          # the gull: two strokes
        d.arc([x-18, 34, x+18, 66], a, b, fill=lead, width=4)


@picture('d_hymns', 112, 176)
def _(p):
    p.d.rectangle([0, 0, 112, 176], fill=(120, 84, 52))
    for i, n in enumerate(('132', '417', '8', '260')):
        y = 12+i*40
        for j, c in enumerate(n):
            x = 14+j*29
            p.d.rectangle([x, y, x+26, y+32], fill=(240, 236, 222), outline=(70, 50, 34))
            p.words(c, (x+3, y+3, x+23, y+29), 'roman', (24, 24, 28))


@picture('d_world', 320, 176)
def _(p):
    """The world as a sailor sees it: mostly blue. Red threads end where the letters come from."""
    p.cloudy((150, 184, 204), .16, 6)
    d, land = p.d, (222, 206, 160)
    for q in ([(20, 40), (70, 28), (100, 44), (84, 70), (64, 84), (54, 100), (40, 74)], [(78, 104), (100, 108), (104, 130), (88, 164), (78, 136)], [(142, 58), (150, 40), (168, 30), (196, 34), (270, 30), (296, 52), (262, 78), (240, 96), (222, 84), (200, 92), (186, 74), (160, 70)],
              [(144, 78), (184, 82), (194, 104), (176, 144), (160, 116), (142, 100)], [(256, 126), (290, 122), (296, 146), (264, 150)], [(110, 14), (136, 12), (130, 34), (116, 34)]):
        d.polygon(q, fill=land, outline=(130, 112, 78))
    home = (153, 52)
    for x, y in ((92, 60), (92, 122), (188, 108), (236, 96), (270, 78), (280, 136), (120, 30), (166, 32), (60, 96), (210, 88)):
        d.line([home, (x, y)], fill=(186, 40, 40), width=1)
        d.ellipse([x-3, y-3, x+3, y+3], fill=(206, 50, 44))
    d.ellipse([home[0]-4, home[1]-4, home[0]+4, home[1]+4], fill=(40, 80, 160))
    p.border(3, (90, 70, 50), 2)


@picture('d_post', 256, 48)
def _(p):
    p.d.rectangle([0, 0, 256, 48], fill=DEEP)
    p.words('POST', (10, 6, 90, 42), 'gill', (240, 238, 228))
    p.words('Letters wait here for a year.\nWe have been known to wait longer.', (96, 8, 250, 40), 'garamond', (206, 214, 226))


@picture('d_ring', 128, 96)
def _(p):
    p.d.rectangle([0, 0, 128, 96], fill=(240, 236, 214))
    p.border(3, (150, 40, 40), 2)
    p.words('RING HJEM', (10, 8, 118, 32), 'gill', (150, 40, 40))
    p.words('Sundays after eight\nit costs least.\nMothers do not mind when.', (8, 38, 120, 88), 'garamond', (50, 50, 60))


@picture('d_kaffe', 160, 96)
def _(p):
    p.d.rectangle([0, 0, 160, 96], fill=(246, 242, 226))
    p.border(3, BLUE, 2)
    p.words('Kaffe  20p', (12, 10, 148, 36), 'print', DEEP)
    p.words('Vafler  30p', (12, 38, 148, 62), 'print', DEEP)
    p.words('Nothing in your pocket: nothing.', (10, 68, 150, 86), 'garamond', (150, 50, 44))


@picture('d_havet', 256, 48)
def _(p):
    p.d.rectangle([0, 0, 256, 48], fill=(96, 62, 36))
    p.words('FOR DEM P\u00c5 HAVET', (12, 5, 244, 28), 'caps', (236, 206, 130))
    p.words('for those at sea', (40, 29, 216, 44), 'italic', (226, 206, 160))


@picture('d_clockface', 128, 128)
def _(p):
    """A plain white ship's clock."""
    p.d.rectangle([0, 0, 128, 128], fill=(242, 240, 232))
    for m in range(60):
        a = math.tau*m/60
        r0 = 54 if m % 5 else 46
        p.d.line([(64+r0*math.sin(a), 64-r0*math.cos(a)), (64+58*math.sin(a), 64-58*math.cos(a))], fill=(24, 28, 36), width=1 if m % 5 else 4)


@picture('d_hymnbook', 192, 112)
def _(p):
    """Notes, four lines of them, too small to sing from."""
    p.d.rectangle([0, 0, 192, 112], fill=(238, 232, 212))
    for x in range(88, 105):
        p.d.line([(x, 0), (x, 112)], fill=mixc((166, 156, 132), (238, 232, 212), abs(x-96)/9))
    r = p.r
    for px in (10, 108):
        for s in range(4):
            y = 14+s*25
            for q in range(5):
                p.d.line([(px, y+q*2.6), (px+74, y+q*2.6)], fill=(120, 114, 104), width=1)
            for q in range(9):
                x, yy = px+6+q*8, y+r.randint(0, 4)*2.6
                p.d.ellipse([x-2, yy-1.6, x+2, yy+1.6], fill=(30, 28, 28))
                p.d.line([(x+2, yy), (x+2, yy-8)], fill=(30, 28, 28), width=1)
    p.words('417', (12, 1, 34, 11), 'roman', (30, 28, 28))


def small_word(name, text, w=96, h=30):
    @picture(name, w, h)
    def _(p):
        p.d.rectangle([0, 0, w, h], fill=(240, 238, 228))
        p.words(text, (4, 4, w-4, h-4), 'gill', DEEP)


small_word('d_her', 'HER')
small_word('d_hjemme', 'HJEMME')


def _fjord(i, sky, land, sea, light):
    @picture(f'd_fjord{i}', 200, 144)
    def _(p):
        """Painted at home from memory by somebody who missed it."""
        r = Random(90+i)
        d = p.d
        for y in range(144):
            d.line([(0, y), (200, y)], fill=mixc(sky, light, min(1, y/72)) if y < 76 else mixc(light, sea, min(1, (y-76)/40)))
        for k in range(3):
            pts, x = [(0, 80)], 0
            while x < 210:
                pts.append((x, 74-(3-k)*r.uniform(6, 18)-(12 if k == 0 else 0)))
                x += r.uniform(14, 34)
            d.polygon(pts+[(210, 80)], fill=mixc(mixc(sky, light, .5), land, .35+.3*k))
        for q in range(26):
            y = 80+q*2.5
            x = r.uniform(0, 200)
            d.line([(x, y), (x+r.uniform(10, 50), y)], fill=mixc(sea, light, r.uniform(.2, .7)), width=2)
        if i != 1:                                          # red sheds, a boat that waits
            for q in range(3):
                x = 22+q*26+r.uniform(-4, 4)
                d.rectangle([x, 70, x+18, 82], fill=(162, 46, 36))
                d.polygon([(x-2, 70), (x+9, 61), (x+20, 70)], fill=(60, 56, 58))
                d.rectangle([x+7, 74, x+11, 78], fill=(246, 226, 150))
        cx, cy = (138, 104) if i != 1 else (92, 100)
        d.polygon([(cx-26, cy), (cx+28, cy-3), (cx+20, cy+9), (cx-19, cy+9)], fill=(240, 238, 228) if i else (40, 70, 110), outline=(40, 40, 46))
        d.line([(cx, cy), (cx, cy-40)], fill=(70, 50, 34), width=2)
        if i != 2:
            d.polygon([(cx+2, cy-38), (cx+24, cy-6), (cx+2, cy-6)], fill=(204, 120, 70) if i else (244, 236, 214))
        else:
            d.rectangle([cx-10, cy-14, cx+4, cy-1], fill=(240, 238, 228), outline=(40, 40, 46))
        p.fade(.04, .08, i)


_fjord(0, (150, 184, 214), (58, 84, 92), (56, 104, 140), (238, 226, 196))
_fjord(1, (96, 116, 160), (44, 52, 78), (44, 62, 104), (244, 188, 130))
_fjord(2, (178, 204, 220), (74, 104, 84), (70, 124, 142), (232, 236, 228))


# ==================================================================================================== Mrs Pellow's kitchen
@tile('d_paperkit')
def _(n):
    """Kitchen paper of 1971: jugs, teapots and onions in ochre, washed down every spring since."""
    im = Image.new('RGB', (n, n), (232, 220, 184))
    d = ImageDraw.Draw(im)
    q = n//4
    for i in range(5):
        for j in range(5):
            x, y, k = i*q+(j % 2)*q//2, j*q, (i % 4*3+j % 4) % 3
            for ox in (0, -n):
                c = [(196, 130, 58), (150, 104, 60), (176, 146, 78)][k]
                X = x+ox
                if k == 0:                                  # a jug
                    d.polygon([(X-17, y+24), (X+17, y+24), (X+22, y-2), (X+13, y-24), (X-13, y-24), (X-22, y-2)], fill=c)
                    d.arc([X+12, y-18, X+36, y+12], 270, 90, fill=c, width=5)
                    d.line([(X-18, y-2), (X+18, y-2)], fill=(238, 226, 190), width=3)
                elif k == 1:                                # a pot
                    d.ellipse([X-25, y-17, X+25, y+22], fill=c)
                    d.polygon([(X+20, y+4), (X+42, y-14), (X+36, y-16), (X+18, y-6)], fill=c)
                    d.arc([X-42, y-12, X-16, y+16], 90, 270, fill=c, width=5)
                    d.rectangle([X-9, y-22, X+9, y-16], fill=c)
                    d.ellipse([X-4, y-29, X+4, y-21], fill=c)
                else:                                       # two onions
                    for o in (-13, 13):
                        d.ellipse([X+o-14, y-8, X+o+14, y+20], fill=c)
                        d.line([(X+o, y-8), (X+o+3, y-26)], fill=(120, 130, 70), width=4)
    g = np.random.default_rng(81)
    a = np.asarray(im, np.float32)
    return arr(a*(.90+.20*periodic(n, g, 3)[..., None])*.70+np.array([232, 218, 182], np.float32)*.30)


@tile('d_lino')
def _(n):
    """Lino in two marbled squares, worn to one colour where she stands."""
    g = np.random.default_rng(82)
    y, x = np.mgrid[0:n, 0:n]
    q = n//4
    k = ((x//q+y//q) % 2)[..., None]
    m = periodic(n, g, 6, 6)[..., None]
    a = np.where(k, np.array([176, 92, 66], np.float32)*(.80+.4*m), np.array([214, 198, 160], np.float32)*(.84+.32*m))
    e = np.minimum(np.minimum(x % q, q-1-x % q), np.minimum(y % q, q-1-y % q))
    return arr(a*(1-.35*np.exp(-e/1.0))[..., None])


@tile('d_oilcloth')
def _(n):
    """Cream, with cornflowers; wiped so often that some have gone."""
    im = Image.new('RGB', (n, n), (238, 230, 206))
    d = ImageDraw.Draw(im)
    r = Random(14)
    for i in range(4):
        for j in range(4):
            x, y = i*128+64*(j % 2)+20, j*128+40
            for ox in (0, -n):
                X = x+ox
                faint = (i*5+j*3) % 7 == 0
                c, s = ((70, 100, 176), (104, 138, 86)) if not faint else ((196, 200, 206), (210, 212, 186))
                d.line([(X, y), (X-6, y+44)], fill=s, width=4)
                d.line([(X-4, y+28), (X+16, y+16)], fill=s, width=4)
                for q in range(9):
                    a = math.tau*q/9
                    d.polygon([(X, y), (X+22*math.cos(a-.16), y+22*math.sin(a-.16)), (X+17*math.cos(a), y+17*math.sin(a)), (X+22*math.cos(a+.16), y+22*math.sin(a+.16))], fill=c)
                d.ellipse([X-5, y-5, X+5, y+5], fill=(60, 50, 90) if not faint else (214, 210, 196))
    for q in range(0, n, 64):
        d.line([(q, 0), (q, n)], fill=(226, 206, 170), width=1)
        d.line([(0, q), (n, q)], fill=(226, 206, 170), width=1)
    assert r
    return im


@tile('d_roses')
def _(n):
    """The best room and the stairs: roses on pale green, 1958."""
    im = Image.new('RGB', (n, n), (206, 212, 186))
    d = ImageDraw.Draw(im)
    r = Random(4)
    for i in range(4):
        for j in range(4):
            x, y = i*128+64*(j % 2)+30, j*128+30
            for ox in (0, -n):
                for oy in (0, -n):
                    X, Y = x+ox, y+oy
                    for q in range(5):
                        a = q*1.3+.4
                        d.ellipse([X+34*math.cos(a)-13, Y+34*math.sin(a)-7, X+34*math.cos(a)+13, Y+34*math.sin(a)+7], fill=(134, 156, 116))
                    for rr, c in ((27, (206, 134, 132)), (20, (222, 158, 152)), (13, (198, 112, 114)), (6, (170, 84, 92))):
                        d.ellipse([X-rr+r.uniform(-.1, .1), Y-rr*.92, X+rr, Y+rr*.92], fill=c)
    g = np.random.default_rng(83)
    a = np.asarray(im.filter(ImageFilter.GaussianBlur(2.2)), np.float32)*.66+np.array([204, 206, 180], np.float32)*.34
    return arr(a*(.86+.24*periodic(n, g, 3)[..., None]))


def _sky_over(p, seed, horizon):
    """A March sky, more cloud than not."""
    w, h = p.w, p.h
    t = np.linspace(0, 1, h)[:, None, None]
    a = np.array([150, 176, 204], np.float32)*(1-t)+np.array([214, 218, 216], np.float32)*t
    c = np.clip((cloud(w, h, np.random.default_rng(seed), 3, 5)-.42)*3.2, 0, 1)[..., None]
    p.take(arr(a*(1-c)+np.array([232, 232, 230], np.float32)*c))
    assert horizon


def _backs(p, seed, wide, base, chimneys=True):
    """The backs of the next street: brick, sashes, drainpipes, slates, pots."""
    d, r = p.d, Random(seed)
    x = -r.uniform(0, 30)
    while x < p.w:
        b = r.choice([(136, 78, 60), (124, 72, 56), (146, 92, 66), (110, 70, 58)])
        eave = base-r.uniform(96, 104)
        d.polygon([(x-3, eave), (x+wide*.5, eave-46), (x+wide+3, eave)], fill=(82, 86, 94)) if r.random() < .2 else d.polygon([(x-2, eave), (x+6, eave-40), (x+wide-6, eave-40), (x+wide+2, eave)], fill=(86, 90, 98))
        d.rectangle([x, eave, x+wide, base], fill=b)
        for q in range(int(eave), int(base), 4):
            d.line([(x, q), (x+wide, q)], fill=mixc(b, (0, 0, 0), .14), width=1)
        for q, (wx, wy, ww, wh) in enumerate(((.14, 14, 20, 28), (.62, 14, 20, 28), (.18, 58, 22, 30))):
            X, Y = x+wide*wx, eave+wy
            d.rectangle([X-2, Y-4, X+ww+2, Y+wh+4], fill=(206, 200, 184))
            d.rectangle([X, Y, X+ww, Y+wh], fill=r.choice([(70, 82, 92), (150, 150, 142), (88, 98, 104)]))
            d.rectangle([X, Y, X+ww, Y+wh*.42], fill=(222, 218, 204) if r.random() < .5 else (96, 106, 112))
            d.line([(X, Y+wh*.5), (X+ww, Y+wh*.5)], fill=(226, 222, 210), width=2)
            assert q < 9
        d.rectangle([x+wide*.62, eave+58, x+wide*.62+17, base], fill=r.choice([(60, 84, 96), (120, 40, 36), (54, 78, 58), (188, 184, 170)]))
        d.line([(x+wide*.5, eave), (x+wide*.5, base)], fill=(54, 54, 58), width=3)
        if chimneys:
            X = x+wide-10
            d.rectangle([X-11, eave-70, X+11, eave-26], fill=mixc(b, (0, 0, 0), .12))
            for q in (-7, 0, 7):
                d.rectangle([X+q-2, eave-80, X+q+2, eave-70], fill=(176, 104, 70))
            d.line([(X+4, eave-70), (X+4, eave-104)], fill=(70, 72, 78), width=1)
            for q in range(4):
                d.line([(X-6, eave-102+q*6), (X+14, eave-102+q*6)], fill=(70, 72, 78), width=1)
        x += wide


@picture('d_overback', 640, 288)
def _(p):
    _sky_over(p, 3, 200)
    d = p.d
    for i, (x, h_) in enumerate(((90, 60), (520, 84))):     # cranes of the yard, far off
        d.line([(x, 170), (x, 170-h_-40)], fill=(120, 134, 148), width=3)
        d.line([(x-40, 170-h_-24), (x+70, 170-h_-36)], fill=(120, 134, 148), width=2)
        assert i < 2
    _backs(p, 5, 112, 288)


@picture('d_overside', 256, 224)
def _(p):
    _sky_over(p, 7, 200)
    d = p.d
    d.polygon([(0, 224), (0, 120), (60, 96), (256, 150), (256, 224)], fill=(122, 74, 58))
    d.polygon([(0, 122), (0, 84), (64, 60), (256, 136), (256, 152), (60, 98)], fill=(88, 92, 100))
    d.rectangle([34, 36, 58, 82], fill=(118, 70, 54))
    for q in (38, 48):
        d.rectangle([q, 26, q+5, 37], fill=(176, 104, 70))


@picture('d_calendar', 160, 232)
def _(p):
    """March 1997, from the coal and paraffin merchant."""
    p.d.rectangle([0, 0, 160, 232], fill=(244, 240, 226))
    im = Image.new('RGB', (148, 86))
    q = Pen(148, 86)
    q.take(im)
    for y in range(86):
        q.d.line([(0, y), (148, y)], fill=mixc((120, 170, 210), (240, 220, 180), y/86))
    q.d.rectangle([0, 58, 148, 86], fill=(70, 120, 150))
    q.d.polygon([(90, 60), (96, 18), (106, 18), (112, 60)], fill=(240, 238, 230))
    q.d.rectangle([92, 34, 110, 42], fill=(190, 50, 44))
    q.d.polygon([(70, 62), (130, 56), (148, 70), (148, 86), (60, 86)], fill=(96, 92, 84))
    p.im.paste(q.im, (6, 6))
    p.words('GARRETT & SON  COAL  PARAFFIN', (8, 94, 152, 104), 'gill', (120, 40, 36))
    p.words('MARCH 1997', (20, 105, 140, 121), 'serif', (30, 30, 36))
    for i, t in enumerate('MTWTFSS'):
        p.words(t, (8+i*21, 123, 27+i*21, 133), 'gill', (120, 40, 36) if i > 4 else (60, 60, 66))
    for day in range(1, 32):                                # the first was a Saturday
        k = day+4
        x, y = 8+(k % 7)*21, 135+(k//7)*16
        p.words(str(day), (x, y, x+10, y+9), 'light', (120, 40, 36) if k % 7 == 6 else (40, 40, 46), 9, 'left')
        if k % 7 == 6:
            p.words('M.', (x+9, y+3, x+20, y+13), 'hand', (30, 60, 150))
        if day in (11, 19, 24):
            p.d.ellipse([x-3, y-2, x+15, y+12], outline=(30, 60, 150), width=1)
    p.words('feet', (31, 169, 48, 178), 'hand', (30, 60, 150))
    p.words('H.', (62, 184, 72, 194), 'hand', (30, 60, 150))
    p.words('M. = Michael rings, 3 pm (his midnight)', (6, 219, 154, 230), 'hand', (30, 60, 150))


@picture('d_pools', 208, 144)
def _(p):
    """The coupon: his numbers, every week since 1949."""
    p.d.rectangle([0, 0, 208, 144], fill=(226, 236, 222))
    p.words('HARGREAVE POOLS', (6, 4, 146, 20), 'plain', (20, 90, 60))
    p.words('Treble Chance  -  22 March 1997', (6, 20, 146, 30), 'light', (40, 50, 46))
    r = Random(3)
    marks = {4, 11, 17, 19, 22, 28, 30, 41}
    for i in range(48):
        x, y = 6+(i//16)*68, 33+(i % 16)*6.8
        p.d.line([(x+9, y+4), (x+9+r.uniform(26, 38), y+4)], fill=(90, 100, 94), width=1)
        for j in range(3):
            p.d.rectangle([x+48+j*6, y, x+53+j*6, y+6], outline=(120, 170, 140))
        if i in marks:
            p.d.line([(x+48, y), (x+53, y+6)], fill=(20, 40, 150), width=2)
            p.d.line([(x+53, y), (x+48, y+6)], fill=(20, 40, 150), width=2)
    p.words('8 from 11 @ 1/2p', (150, 6, 202, 18), 'light', (40, 50, 46))
    p.words("H's numbers", (150, 18, 202, 30), 'hand', (20, 40, 150))


@picture('d_photo_yard', 96, 128)
def _(p):
    """A man in a cap before a ship's side, 1951; he moved."""
    p.cloudy((150, 138, 116), .3, 5)
    p.d.polygon([(0, 20), (96, 0), (96, 74), (0, 86)], fill=(96, 86, 72))
    for i in range(6):
        p.d.line([(0, 28+i*11), (96, 8+i*12)], fill=(120, 108, 90), width=1)
    p.d.polygon([(34, 128), (32, 78), (40, 66), (58, 66), (66, 78), (64, 128)], fill=(54, 48, 42))
    p.d.ellipse([40, 42, 58, 66], fill=(196, 176, 146))
    p.d.pieslice([37, 36, 61, 58], 180, 360, fill=(62, 54, 46))
    p.d.rectangle([35, 46, 61, 49], fill=(56, 48, 42))
    p.take(p.im.filter(ImageFilter.GaussianBlur(1.3)))
    p.border(1, (230, 222, 200), 3)


@picture('d_photo_wrens', 144, 96)
def _(p):
    """Seven young women in uniform on a jetty, 1943, squinting."""
    p.cloudy((168, 160, 146), .26, 6)
    p.d.rectangle([0, 56, 144, 96], fill=(120, 114, 104))
    for i in range(7):
        x = 16+i*18.5
        y = 34+(i % 2)*4
        p.d.polygon([(x-8, 88), (x-7, y+14), (x+7, y+14), (x+8, 88)], fill=(44, 46, 54))
        p.d.ellipse([x-5, y, x+5, y+14], fill=(204, 190, 166))
        p.d.rectangle([x-6, y-3, x+6, y+3], fill=(38, 40, 48))
        p.d.line([(x-3, y+15), (x, y+24), (x+3, y+15)], fill=(222, 218, 206), width=1)
    p.take(p.im.filter(ImageFilter.GaussianBlur(1.0)))
    p.border(1, (236, 230, 212), 3)


@picture('d_photo_far', 144, 96)
def _(p):
    """A family on a beach where it is summer at Christmas: small, brown, too far away."""
    for y in range(96):
        p.d.line([(0, y), (144, y)], fill=(94, 172, 224) if y < 36 else (40, 130, 176) if y < 50 else (236, 214, 160))
    for x, h_, c in ((52, 34, (220, 60, 60)), (66, 32, (250, 230, 110)), (80, 20, (70, 160, 90)), (90, 15, (240, 240, 240))):
        p.d.rectangle([x-4, 80-h_+8, x+4, 80-h_*.4], fill=c)
        p.d.ellipse([x-3, 80-h_, x+3, 80-h_+8], fill=(180, 120, 84))
        p.d.line([(x-2, 80-h_*.4), (x-2, 80)], fill=(180, 120, 84), width=2)
        p.d.line([(x+2, 80-h_*.4), (x+2, 80)], fill=(180, 120, 84), width=2)
    p.words("Xmas '96. Come!", (70, 82, 140, 94), 'hand', (30, 50, 140))
    p.border(1, (250, 250, 246), 3)


@picture('d_airmail', 128, 80)
def _(p):
    p.d.rectangle([0, 0, 128, 80], fill=(214, 228, 240))
    for i in range(0, 220, 14):
        c = (190, 40, 44) if i//14 % 2 else (40, 70, 150)
        for a, b in (((i, 0), (i-6, 6)), ((i, 74), (i-6, 80))):
            p.d.line([a, b], fill=c, width=6)
    p.words('Mrs E. Pellow\n27 (the blue door)\nKINGSMERE  U.K.', (34, 26, 108, 66), 'hand', (30, 34, 60), 13, 'left')
    p.d.rectangle([102, 10, 120, 32], fill=(226, 150, 60), outline=(250, 250, 250))


@picture('d_tin', 160, 96)
def _(p):
    """Tolliver's, best assorted: thirty-one years of these went past her."""
    p.d.rectangle([0, 0, 160, 96], fill=(140, 28, 34))
    p.border(4, GOLD, 2)
    p.words("TOLLIVER'S", (12, 10, 148, 42), 'slab', (244, 224, 160), shade=(70, 10, 14))
    p.words('BEST ASSORTED', (26, 44, 134, 58), 'caps', GOLD)
    for i in range(5):
        x = 26+i*27
        p.d.ellipse([x-9, 66, x+9, 84], fill=(222, 170, 96), outline=(120, 70, 30))
        for q in range(4):
            p.d.point((x-4+q*3, 75+(q % 2)*3), fill=(120, 70, 30))


@picture('d_list', 80, 112)
def _(p):
    p.d.rectangle([0, 0, 80, 112], fill=(240, 236, 210))
    for i in range(8):
        p.d.line([(4, 22+i*12), (76, 22+i*12)], fill=(180, 200, 214), width=1)
    p.words('1/4 tea\nseed (Adm.)\n1 chop\nstamps, Aus.\nbulb, landing\nlemon\n1 chop', (6, 10, 76, 106), 'hand', (30, 50, 130), 13, 'left')


@picture('d_towel', 176, 256)
def _(p):
    """A tea towel nobody may dry with."""
    p.d.rectangle([0, 0, 176, 256], fill=(236, 232, 220))
    p.d.rectangle([10, 10, 166, 246], outline=(40, 80, 140), width=4)
    p.words('A PRESENT FROM\nKINGSMERE', (22, 20, 154, 66), 'slab', (40, 80, 140))
    p.im.paste(etching(130, 92, 41, 'ship', (40, 80, 140), (236, 232, 220)), (23, 78))
    p.words('The tide comes in.\nSo might you.', (22, 184, 154, 226), 'italic', (160, 50, 44))


@picture('d_willow', 128, 128)
def _(p):
    """A plate of blue: a bridge, a tree, two birds, as everybody's grandmother had."""
    b, w = (44, 74, 140), (232, 236, 238)
    d = p.d
    d.rectangle([0, 0, 128, 128], fill=w)
    d.ellipse([2, 2, 126, 126], fill=mixc(b, w, .25))
    for i in range(24):
        a = math.tau*i/24
        x, y = 64+53*math.cos(a), 64+53*math.sin(a)
        d.ellipse([x-4, y-4, x+4, y+4], fill=w)
    d.ellipse([21, 21, 107, 107], fill=w, outline=b, width=2)
    d.arc([40, 66, 88, 104], 200, 340, fill=b, width=4)
    d.rectangle([68, 44, 90, 62], outline=b, width=2)
    d.polygon([(64, 44), (79, 32), (94, 44)], fill=b)
    d.line([(38, 84), (42, 46)], fill=b, width=3)
    for i in range(9):
        d.line([(42, 46), (28+i*4, 66+(i % 3)*4)], fill=b, width=1)
    for x in (56, 68):
        d.arc([x-6, 30, x, 38], 180, 330, fill=b, width=2)
        d.arc([x, 30, x+6, 38], 210, 360, fill=b, width=2)


@picture('d_dial', 160, 64)
def _(p):
    """The wireless: it has found its station and will not be moved."""
    p.d.rectangle([0, 0, 160, 64], fill=(250, 226, 160))
    for i in range(27):
        p.d.line([(8+i*5.6, 30), (8+i*5.6, 38 if i % 5 else 44)], fill=(80, 60, 40), width=1)
    p.words('88   92   96   100   104   MHz', (8, 8, 152, 24), 'gill', (80, 50, 40))
    p.words('LONG  MEDIUM  FM', (30, 48, 130, 58), 'gill', (120, 60, 40))
    p.d.line([(66, 4), (66, 60)], fill=(200, 30, 30), width=2)


@picture('d_number', 96, 64)
def _(p):
    p.d.rectangle([0, 0, 96, 64], fill=(214, 170, 84))
    p.words('27', (12, 4, 84, 60), 'roman', (40, 28, 16))


@picture('d_sampler', 144, 112)
def _(p):
    """Worked in wool, 1931, by a girl of twelve who was made to."""
    p.d.rectangle([0, 0, 144, 112], fill=(222, 208, 176))
    p.words('ABCDEFGHIJKLM\nNOPQRSTUVWXYZ', (12, 10, 132, 44), 'type', (120, 40, 44))
    p.words('EDITH MARY  AGED 12', (14, 50, 130, 64), 'type', (40, 70, 110))
    p.words('I WOULD RATHER BE OUT', (14, 68, 130, 82), 'type', (60, 96, 60))
    for i in range(9):
        x = 16+i*13
        p.d.polygon([(x, 102), (x+5, 90), (x+10, 102)], fill=(60, 96, 60) if i % 2 else (150, 60, 50))


@picture('d_barometer', 96, 96)
def _(p):
    p.d.rectangle([0, 0, 96, 96], fill=(238, 232, 212))
    p.d.ellipse([4, 4, 92, 92], outline=(60, 50, 40), width=2)
    for t, a in (('STORMY', -120), ('RAIN', -60), ('CHANGE', 0), ('FAIR', 60), ('VERY DRY', 120)):
        b = math.radians(a)
        x, y = 48+32*math.sin(b), 48-32*math.cos(b)
        p.words(t, (x-15, y-6, x+15, y+6), 'gill', (50, 40, 36), 9)
    p.d.line([(48, 48), (48-20, 48-22)], fill=(20, 20, 26), width=3)
    p.d.ellipse([44, 44, 52, 52], fill=(190, 140, 60))


@picture('d_print', 160, 120)
def _(p):
    p.take(etching(320, 240, 12, 'ship').resize((160, 120), Image.LANCZOS)).fade(.14, .2, 3)


# ==================================================================================================== one sheet a place
def smaller(k, *names):
    """Drawn as large as before, kept k times as large: what nobody reads from nearer than a step need not be sharp."""
    for name in names:
        f, w, h, more = PICTURES[name]

        def less(p, f=f, w=w, h=h, name=name):
            q = Pen(w, h, seed=sum(map(ord, name)))
            f(q)
            p.take(q.im.convert('RGB').resize((p.w, p.h), Image.LANCZOS))
        PICTURES[name] = (less, int(round(w*k)), int(round(h*k)), more)


smaller(.74, *(f'd_spines{i}' for i in range(6)))
smaller(.62, 'd_libread', 'd_libdate', 'd_newssign')
smaller(.80, 'd_founder', 'd_door_staff', 'd_door_local')
smaller(.655, 'd_libname', 'd_donors', 'd_board', 'd_labels', 'd_laylight', 'd_plan1836', 'd_libhours', 'd_openbook', 'd_moving', 'd_opac0', 'd_opac1', 'd_clock', 'd_silence', 'd_datelabel', 'd_enquire')
smaller(.64, *(f'd_daily{i}' for i in range(4)), *(f'd_class{i}' for i in range(10)))
