"""What is printed, painted, chalked and typed at the Kingsmere Courier (np_) and at Radio Kingsmere 97.1 (ra_). All our own."""
import math
from random import Random

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from room_paint import CREAM, GOLD, INK, PAPER, Pen, arr, cloud, font, mixc, periodic, picture, relief, tile

WHITE, BLACK, RED = (252, 250, 244), (22, 20, 20), (184, 34, 30)
NEWS = (214, 208, 190)
GREY = (92, 88, 82)


def grad(w, h, a, b):
    t = np.linspace(0, 1, h)[:, None, None]
    return arr(np.array(a, float)*(1-t)*np.ones((h, w, 1))+np.array(b, float)*t*np.ones((h, w, 1)))


# ==================================================================================================== floors and walls
@tile('np_lino')
def _(n):
    """Battleship lino, brown, marbled, with the burns of eleven editors."""
    g = np.random.default_rng(31)
    a = np.array([104, 74, 54], np.float32)*(.80+.40*periodic(n, g, 4, 6)[..., None])
    v = periodic(n, g, 10, 5)
    a *= (1-.24*np.exp(-np.abs(v-.5)/.018))[..., None]
    im = arr(a*(1+relief(periodic(n, g, 40, 3), .5)[..., None]))
    d = ImageDraw.Draw(im)
    r = Random(4)
    for _ in range(13):                                       # cigarettes trodden out
        x, y, t, l = r.random()*n, r.random()*n, r.random()*6.3, r.uniform(5, 13)
        d.line([(x, y), (x+l*math.cos(t), y+l*math.sin(t))], fill=(44, 30, 24), width=3)
    for q in (0, n//2):
        d.line([(0, q), (n, q)], fill=(56, 40, 32), width=2)
    d.line([(0, 0), (0, n)], fill=(56, 40, 32), width=2)
    return im


@tile('np_terrazzo')
def _(n):
    """Chips of marble in dark green, brass strips between the fields."""
    im = Image.new('RGB', (n, n), (52, 66, 58))
    d = ImageDraw.Draw(im)
    r = Random(7)
    inks = [(206, 200, 184), (150, 156, 146), (92, 108, 98), (224, 220, 208), (120, 92, 70), (36, 46, 42)]
    for _ in range(5200):
        x, y, s = r.random()*n, r.random()*n, r.uniform(1.2, 5.2)
        p = [(x+s*r.uniform(.5, 1.1)*math.cos(t), y+s*r.uniform(.5, 1.1)*math.sin(t)) for t in (0, 1.3, 2.4, 3.7, 5.1)]
        d.polygon(p, fill=r.choice(inks))
    im = im.filter(ImageFilter.GaussianBlur(.6))
    d = ImageDraw.Draw(im)
    for q in (0, n-3):
        d.rectangle([q, 0, q+2, n], fill=(190, 158, 92))
        d.rectangle([0, q, n, q+2], fill=(190, 158, 92))
    return im


@tile('ra_carpet')
def _(n):
    """Carpet tiles, mustard and a brown that was called tobacco; every second one lies the other way."""
    g = np.random.default_rng(17)
    a = np.zeros((n, n, 3), np.float32)
    s = n//2
    for i in range(2):
        for j in range(2):
            c = np.array(((138, 102, 48), (92, 66, 44))[(i+j) % 2], np.float32)
            f = g.random((s, s)).astype(np.float32)
            line = np.abs((np.arange(s) % 8)-4)/4.
            f = f*.5+.5*(line[None, :] if (i+j) % 2 else line[:, None])
            a[i*s:i*s+s, j*s:j*s+s] = c*(.74+.42*f)[..., None]
    a *= (.84+.30*periodic(n, g, 4)[..., None])
    y, x = np.mgrid[0:n, 0:n]
    e = np.minimum(np.minimum(x % s, s-1-x % s), np.minimum(y % s, s-1-y % s))
    a *= (1-.45*np.exp(-e/1.6))[..., None]
    return arr(a)


@tile('ra_holes')
def _(n):
    """Acoustic board: a hole every inch, counted by whoever waited."""
    g = np.random.default_rng(3)
    im = arr(np.array([214, 204, 176], np.float32)*(.90+.18*periodic(n, g, 4)[..., None]))
    d = ImageDraw.Draw(im)
    s = n/16
    for i in range(16):
        for j in range(16):
            x, y = (i+.5)*s, (j+.5)*s
            d.ellipse([x-5, y-5, x+5, y+5], fill=(70, 62, 50))
            d.arc([x-6, y-6, x+6, y+6], 20, 160, fill=(240, 232, 208), width=1)
    d.line([(0, 0), (0, n)], fill=(120, 110, 88), width=3)
    d.line([(0, 0), (n, 0)], fill=(120, 110, 88), width=3)
    return im


# ==================================================================================================== the Courier: outside, and the front office
@picture('np_fascia', 1000, 92)
def _(p):
    p.take(grad(1000, 92, (26, 28, 30), (12, 13, 15)))
    d = p.d
    for q in (6, 10, 82, 86):
        d.line([(0, q), (1000, q)], fill=GOLD, width=2)
    p.words('T H E   K I N G S M E R E   C O U R I E R', (120, 20, 880, 74), 'gill', GOLD)
    for x in (62, 938):
        for i in range(5):
            d.line([(x-34+i*4, 24+i*11), (x+34-i*4, 24+i*11)], fill=GOLD, width=3)


@picture('np_bikeplate', 180, 88)
def _(p):
    p.take(grad(180, 88, (34, 70, 54), (22, 48, 38)))
    p.border(4, GOLD, 2)
    p.words('THE COURIER', (12, 10, 168, 42), 'gill', GOLD)
    p.words('through your door.\nMind the dog.', (12, 46, 168, 80), 'italic', CREAM)


@picture('np_stone', 420, 70)
def _(p):
    p.cloudy((214, 204, 182), .16, 3)
    p.words('ANNO  1836   ·   REBUILT  1931', (16, 14, 404, 56), 'caps', (112, 98, 78), shade=(244, 238, 222))


for _i, _t in enumerate(('COUNCIL\nFINDS\nCOUNCIL', 'CLOCK:\nBOTH\nSIDES', 'DUCK\nHELPS\nPOLICE')):
    def _bill(p, t=_t):
        p.d.rectangle([0, 0, 150, 210], fill=(242, 236, 216))
        p.words('COURIER', (8, 6, 142, 36), 'roman', (30, 40, 110))
        p.d.line([(8, 40), (142, 40)], fill=BLACK, width=3)
        p.words(t, (8, 48, 142, 200), 'poster', BLACK)
        p.fade(.05, .08, 4)
    picture(f'np_bill{_i}', 150, 210)(_bill)


@picture('np_hours', 130, 170)
def _(p):
    p.d.rectangle([0, 0, 130, 170], fill=(20, 22, 24))
    p.border(4, GOLD, 2)
    p.words('FRONT OFFICE', (10, 10, 120, 32), 'gill', GOLD)
    p.words('Mon - Fri  8 till late\nSat  9 till 5\nSun  2 till done', (10, 38, 120, 88), 'gillr', CREAM)
    p.words('In an emergency\npush your news\nthrough the flap.\nNot fish.', (10, 98, 120, 158), 'italic', (206, 198, 170))


@picture('np_rates', 300, 220)
def _(p):
    p.take(grad(300, 220, (30, 34, 36), (18, 20, 22)))
    p.border(5, GOLD, 2)
    p.words('SMALL ADVERTISEMENTS', (16, 12, 284, 40), 'gill', GOLD)
    rows = [('per line, any day', '40p'), ('in bold', '60p'), ('Births', 'free'), ('Marriages', '£3.20'), ('Deaths', 'by arrangement'), ('Lost', '40p'), ('Found', 'free, bring it in'), ('Lonely hearts', '55p, no refunds')]
    for i, (a, b) in enumerate(rows):
        y = 48+i*17
        p.words(a, (22, y, 150, y+16), 'gillr', CREAM, 16, 'left')
        p.words(b, (150, y, 280, y+16), 'gillr', CREAM, 16, 'right')
    p.words('Copy by four. Regrets by five.', (16, 188, 284, 210), 'italic', GOLD)


@picture('np_back', 220, 60)
def _(p):
    p.take(grad(220, 60, (30, 34, 36), (18, 20, 22)))
    p.border(3, GOLD, 1)
    p.words('BACK NUMBERS', (10, 6, 210, 32), 'gill', GOLD)
    p.words('1836 to yesterday. 1941 is wet.', (10, 34, 210, 54), 'italic', CREAM)


@picture('np_roundel', 320, 320)
def _(p):
    """In the floor behind the door: an anchor, a pen, and the motto nobody has had the money to correct."""
    im = Image.new('RGB', (640, 640), (52, 66, 58))
    d = ImageDraw.Draw(im)
    r = Random(3)
    for _ in range(3600):
        x, y, s = r.random()*640, r.random()*640, r.uniform(2, 6)
        d.polygon([(x+s*r.uniform(.5, 1.1)*math.cos(t), y+s*r.uniform(.5, 1.1)*math.sin(t)) for t in (0, 1.6, 3.1, 4.6)], fill=r.choice(((150, 156, 146), (92, 108, 98), (36, 46, 42), (74, 90, 80))))
    brass, pale = (200, 166, 96), (222, 214, 194)
    for a, b, c in ((312, 304, brass), (238, 230, brass)):
        d.ellipse([320-a, 320-a, 320+a, 320+a], fill=c)
        d.ellipse([320-b, 320-b, 320+b, 320+b], fill=(34, 42, 40) if b == 304 else pale)
    for i in range(32):
        a = math.tau*i/32
        d.polygon([(320+222*math.cos(a-.05), 320+222*math.sin(a-.05)), (320+222*math.cos(a+.05), 320+222*math.sin(a+.05)), (320+80*math.cos(a), 320+80*math.sin(a))], fill=(196, 186, 160) if i % 2 else (206, 198, 176))
    k = (34, 42, 40)
    d.line([(320, 190), (320, 440)], fill=k, width=22)
    d.line([(262, 236), (378, 236)], fill=k, width=18)
    d.ellipse([292, 138, 348, 194], outline=k, width=14)
    d.arc([206, 290, 434, 474], 10, 170, fill=k, width=24)
    d.polygon([(196, 356), (232, 408), (252, 350)], fill=k)
    d.polygon([(444, 356), (408, 408), (388, 350)], fill=k)
    d.polygon([(470, 170), (430, 210), (222, 446), (206, 470), (232, 456), (456, 236)], fill=brass, outline=k)
    text = 'KINGSMERE COURIER  ·  WE PRINT WHAT WE CAN SPELL  ·  '
    f = font('gill', 42)
    for i, c in enumerate(text):
        a = math.tau*i/len(text)-math.pi/2
        g = Image.new('L', (80, 80), 0)
        ImageDraw.Draw(g).text((40, 40), c, font=f, fill=255, anchor='mm')
        g = g.rotate(-math.degrees(a)-90, Image.BICUBIC)
        im.paste(brass, (int(320+270*math.cos(a))-40, int(320+270*math.sin(a))-40), g)
    p.take(im.resize((320, 320), Image.LANCZOS))


@picture('np_map', 420, 300)
def _(p):
    """Where the paper goes: a pin for every newsagent, a black one for those who still owe."""
    p.cloudy((226, 216, 186), .16, 9)
    d, r = p.d, Random(8)
    sea = [(0, 300), (0, 236), (60, 224), (130, 244), (190, 226), (250, 232), (330, 210), (420, 226), (420, 300)]
    d.polygon(sea, fill=(168, 190, 188))
    d.line(sea[1:-1], fill=(80, 96, 100), width=3)
    d.line([(240, 0), (228, 60), (262, 110), (240, 170), (250, 232)], fill=(168, 190, 188), width=13)
    for _ in range(150):
        x, y = r.uniform(20, 400), r.uniform(16, 205)
        if abs(x-243) > 18:
            d.rectangle([x, y, x+r.uniform(8, 20), y+r.uniform(6, 14)], fill=(206, 180, 146))
    for q in ([(0, 60), (140, 74), (300, 50), (420, 66)], [(70, 0), (96, 120), (70, 228)], [(0, 150), (180, 140), (420, 152)], [(330, 0), (320, 110), (350, 208)]):
        d.line(q, fill=(246, 238, 214), width=6)
    for i in range(46):
        x, y = r.uniform(24, 396), r.uniform(24, 200)
        c = (24, 22, 22) if i % 9 == 4 else r.choice(((200, 40, 36), (200, 40, 36), (40, 90, 170), (240, 190, 40)))
        d.ellipse([x-4, y-4, x+4, y+4], fill=c, outline=(60, 50, 40))
    p.words('CIRCULATION', (12, 262, 160, 286), 'gill', (60, 70, 74))
    p.words('black pins: a word\nwith Mr Gandy', (296, 258, 412, 292), 'hand', (60, 50, 90))
    p.border(4, (90, 74, 56), 3)


FRAMED = [('1836', 'WHALE SEEN.\nWHALE SURPRISED.', 'roman'), ('1899', 'TRAM RUNS.\nHORSES ASK QUESTIONS.', 'roman'), ('1931', 'NEW OFFICE FOR COURIER.\nOLD ONE FELL DOWN.', 'caps'), ('1953', 'STREET PARTY ENDS.\nPUMP STREET, THURSDAY.', 'serif')]
for _i, (_y, _t, _f) in enumerate(FRAMED):
    def _framed(p, y=_y, t=_t, f=_f):
        p.cloudy((206, 190, 152), .22, len(t))
        p.words('The Kingsmere Courier', (8, 6, 152, 28), 'old', (44, 36, 28))
        p.d.line([(8, 31), (152, 31)], fill=(60, 50, 40), width=1)
        p.words(y, (60, 32, 100, 44), 'roman', (60, 50, 40))
        p.words(t, (8, 48, 152, 104), f, (36, 30, 24))
        for x in (8, 58, 108):
            p.lines((x, 110, x+44, 212), 17, (96, 82, 64), 1)
        p.d.rectangle([58, 112, 102, 146], fill=(130, 114, 90))
    picture(f'np_framed{_i}', 160, 220)(_framed)


# ==================================================================================================== upstairs
def tube(p, w, h, paint):
    """A screen: drawn at double size, lines across, brighter in the middle."""
    q = Pen(w*2, h*2, (6, 10, 8))
    paint(q)
    a = np.asarray(q.im.resize((w, h), Image.LANCZOS), np.float32)
    a[::2] *= .82
    y, x = np.mgrid[0:h, 0:w]
    a *= (1-.35*(((x/w-.5)*2)**2+((y/h-.5)*2)**2)/2)[..., None]
    p.take(arr(a+3))


GREEN, AMBER = (110, 250, 140), (255, 186, 70)


@picture('np_screen0', 200, 160)
def _(p):
    def go(q):
        t = ['COURIER-EDIT 2.1      TERMINAL 4', '--------------------------------', 'SLUG: DUCK    AUTHOR: FERRIS', 'LEN: 214      ASKED FOR: 90', '', 'A duck has helped police', 'with their inquiries in Alder', 'Green, after it was found to be', 'sitting on them.', '',
             'Sgt Bone said the duck had been', 'embarassed_', '', '** 1 SPELLING.  SEE HILARY **', '', 'F1 SAVE   F2 PRAY   F3 PRINT']
        for i, s in enumerate(t):
            q.d.text((22, 14+i*18), s, font=font('type', 17), fill=GREEN if i != 13 else (200, 255, 210))
    tube(p, 200, 160, go)


@picture('np_screen1', 200, 160)
def _(p):
    def go(q):
        d = q.d
        d.rectangle([0, 0, 400, 320], fill=(110, 120, 126))
        d.rectangle([0, 0, 400, 22], fill=(236, 236, 230))
        q.words('File  Edit  Page  Type  Regret', (8, 2, 250, 20), 'plain', BLACK, 15, 'left')
        d.rectangle([110, 34, 312, 310], fill=(250, 250, 246), outline=(30, 30, 30), width=2)
        q.words('Kingsmere Courier', (118, 38, 304, 62), 'old', BLACK)
        d.rectangle([120, 70, 226, 150], outline=BLACK, width=2)
        d.line([(120, 70), (226, 150)], fill=BLACK, width=1)
        d.line([(226, 70), (120, 150)], fill=BLACK, width=1)
        for x in (120, 184, 248):
            q.lines((x, 160 if x < 248 else 72, x+56, 300), 18, (120, 120, 120), 2)
        d.rectangle([14, 40, 92, 120], fill=(236, 236, 230), outline=BLACK, width=2)
        for i in range(8):
            d.rectangle([20+(i % 2)*36, 46+(i//2)*18, 50+(i % 2)*36, 60+(i//2)*18], outline=(60, 60, 60), width=2)
    tube(p, 200, 160, go)


@picture('np_screen2', 200, 160)
def _(p):
    """Somebody's patience."""
    def go(q):
        d = q.d
        d.rectangle([0, 0, 400, 320], fill=(10, 92, 60))
        d.rectangle([0, 0, 400, 22], fill=(30, 40, 130))
        q.words('Quarterly Figures', (8, 2, 200, 20), 'plain', WHITE, 15, 'left')
        r = Random(2)
        for i in range(7):
            for j in range(i+1):
                x, y = 14+i*54, 104+j*18
                d.rounded_rectangle([x, y, x+46, y+64], 5, fill=WHITE if j == i else (60, 70, 160), outline=BLACK)
                if j == i:
                    q.words(r.choice('A23456789JQK'), (x+3, y+2, x+22, y+24), 'plain', r.choice((RED, BLACK)))
        for i in range(4):
            d.rounded_rectangle([176+i*54, 32, 222+i*54, 92], 5, outline=(120, 200, 160), width=2)
        d.rounded_rectangle([14, 32, 60, 92], 5, fill=(60, 70, 160), outline=BLACK)
    tube(p, 200, 160, go)


@picture('np_screen3', 200, 160)
def _(p):
    def go(q):
        t = ['TIDES', '  HIGH 05.12  17.40', '  LOW  11.20  23.51', '', 'SHIPS', '  MERIDIAN STAR   due, she says', '  NIGHT STAR II   late', '  ANSGAR          here since Tue', '', 'LETTERS TO THE EDITOR   41', '  cross                 38', '  about the clock       35', '  kind                   0', '', 'READY_']
        for i, s in enumerate(t):
            q.d.text((22, 18+i*19), s, font=font('type', 18), fill=AMBER)
    tube(p, 200, 160, go)


@picture('np_oldname', 150, 18)
def _(p):
    p.d.rectangle([0, 0, 150, 18], fill=(16, 16, 18))
    p.words('ALDERNEY  No. 5', (6, 2, 144, 16), 'caps', GOLD)


def typed(p, title, lines, marks):
    """A sheet of copy, hammered out, then read by somebody with a blue pencil."""
    p.cloudy((240, 236, 222), .07, len(title))
    p.words(title, (14, 10, 130, 26), 'type', (50, 48, 52), 14, 'left')
    p.lines((14, 36, 138, 198), lines, (88, 86, 90), 2)
    d = p.d
    blue = (50, 80, 170)
    for k in marks:
        x, y, w = k
        d.line([(x, y), (x+w, y+2)], fill=blue, width=3)
        d.arc([x+w-4, y-10, x+w+10, y+4], 180, 60, fill=blue, width=2)


@picture('np_copy0', 150, 210)
def _(p):
    typed(p, 'ferris / quay / 1', 15, ((20, 70, 90), (40, 118, 70), (16, 166, 110)))
    p.d.ellipse([96, 6, 144, 30], outline=(50, 80, 170), width=2)


@picture('np_copy1', 150, 210)
def _(p):
    typed(p, 'flower show / 90 wds', 13, ((30, 90, 60),))
    p.words('WHICH\nMARROW?', (76, 140, 144, 196), 'hand', (50, 80, 170))


@picture('np_galley', 76, 376)
def _(p):
    p.cloudy((236, 232, 218), .06, 2)
    p.words('BRIDGE', (10, 8, 66, 26), 'roman', INK)
    p.lines((10, 34, 66, 366), 52, (70, 66, 62), 1)


@picture('np_front', 224, 174)
def _(p):
    p.d.rectangle([0, 0, 224, 174], fill=NEWS)
    p.words('The Kingsmere Courier', (12, 4, 212, 30), 'old', (30, 26, 24))
    p.d.line([(6, 33), (218, 33)], fill=(40, 36, 32), width=2)
    p.words('CLOCK RIGHT TWICE', (8, 37, 216, 66), 'serif', (30, 26, 24))
    p.d.rectangle([8, 72, 104, 142], fill=(120, 114, 102))
    p.d.ellipse([34, 84, 78, 128], fill=(220, 214, 196))
    p.lines((112, 72, 216, 166), 13, (90, 84, 76), 1)
    p.lines((8, 148, 104, 168), 3, (90, 84, 76), 1)


@picture('np_tubeplate', 150, 58)
def _(p):
    p.d.rectangle([0, 0, 150, 58], fill=(196, 164, 98))
    p.words('PNEUMATIC DISPATCH', (6, 4, 144, 22), 'gill', (50, 36, 20))
    p.words('to PRINTERS.  Copy only.\nNo sandwiches.', (6, 24, 144, 54), 'gillr', (50, 36, 20))


@picture('np_tab_c', 92, 34)
def _(p):
    p.d.rectangle([0, 0, 92, 34], fill=(244, 238, 218))
    p.words('CAB - CRU', (4, 3, 88, 31), 'type', INK)


@picture('np_dial', 200, 200)
def _(p):
    q = Pen(400, 400, (240, 236, 222))
    d = q.d
    for i in range(60):
        a = math.tau*i/60
        r0 = 168 if i % 5 else 150
        d.line([(200+r0*math.sin(a), 200-r0*math.cos(a)), (200+184*math.sin(a), 200-184*math.cos(a))], fill=BLACK, width=4 if i % 5 else 11)
    q.words('SYNCHRO', (150, 250, 250, 272), 'gill', GREY)
    p.take(q.im.resize((200, 200), Image.LANCZOS))


@picture('np_poison', 90, 68)
def _(p):
    p.d.rectangle([0, 0, 90, 68], fill=(238, 230, 200))
    p.words('FIXER', (4, 2, 86, 20), 'poster', RED)
    d = p.d
    d.ellipse([32, 32, 56, 54], fill=BLACK)
    d.rectangle([37, 50, 51, 60], fill=BLACK)
    d.ellipse([36, 40, 43, 47], fill=(238, 230, 200))
    d.ellipse([46, 40, 53, 47], fill=(238, 230, 200))
    d.rectangle([28, 30, 60, 33], fill=(120, 40, 34))
    d.rectangle([36, 22, 52, 30], fill=(120, 40, 34))


def photo(p, paint, seed):
    """A press picture, thirteen by eighteen, under a red lamp."""
    q = Pen(160, 220, (150, 150, 150))
    paint(q)
    a = np.asarray(q.im.filter(ImageFilter.GaussianBlur(1.1)), np.float32)
    g = np.random.default_rng(seed)
    a = a*(.86+.20*cloud(160, 220, g, 5)[..., None])+g.normal(0, 7, (220, 160, 1))
    p.take(arr(a))
    p.d.rectangle([0, 0, 159, 219], outline=(244, 244, 240), width=6)


@picture('np_photo0', 160, 220)
def _(p):
    def go(q):                                                # the mayor, a ribbon, wind
        d = q.d
        d.rectangle([0, 0, 160, 220], fill=(196, 196, 196))
        d.rectangle([0, 150, 160, 220], fill=(96, 96, 96))
        d.ellipse([56, 44, 100, 96], fill=(214, 214, 212))
        d.polygon([(34, 220), (44, 108), (78, 94), (112, 108), (126, 220)], fill=(40, 40, 42))
        d.polygon([(46, 50), (104, 28), (116, 38), (60, 62)], fill=(24, 24, 26))
        d.line([(0, 150), (160, 138)], fill=(240, 240, 240), width=7)
    photo(p, go, 1)


@picture('np_photo1', 160, 220)
def _(p):
    def go(q):                                                # a very large marrow and a small man
        d = q.d
        d.rectangle([0, 0, 160, 220], fill=(118, 118, 118))
        d.ellipse([10, 96, 150, 170], fill=(190, 190, 188))
        for i in range(5):
            d.arc([14+i*4, 98+i*8, 146-i*4, 168-i*8], 180, 360, fill=(120, 120, 120), width=3)
        d.ellipse([64, 34, 98, 74], fill=(220, 220, 218))
        d.rectangle([58, 72, 104, 100], fill=(52, 52, 54))
        d.rectangle([0, 172, 160, 220], fill=(70, 70, 70))
    photo(p, go, 2)


@picture('np_photo2', 160, 220)
def _(p):
    def go(q):                                                # the harbour clock, both hands in doubt
        d = q.d
        d.rectangle([0, 0, 160, 220], fill=(208, 208, 208))
        d.rectangle([44, 0, 116, 220], fill=(92, 92, 92))
        d.ellipse([46, 50, 114, 118], fill=(232, 232, 230), outline=(30, 30, 30), width=5)
        d.line([(80, 84), (80, 60)], fill=(20, 20, 20), width=5)
        d.line([(80, 84), (100, 96)], fill=(20, 20, 20), width=5)
        d.polygon([(118, 40), (136, 32), (150, 40), (134, 44)], fill=(60, 60, 60))
    photo(p, go, 3)


@picture('np_photo3', 160, 220)
def _(p):
    def go(q):                                                # a duck, helping
        d = q.d
        d.rectangle([0, 0, 160, 220], fill=(74, 74, 74))
        for i in range(12):
            d.line([(0, 130+i*8), (160, 126+i*8)], fill=(110, 110, 110), width=2)
        d.ellipse([28, 104, 126, 162], fill=(212, 212, 210))
        d.ellipse([92, 60, 136, 104], fill=(52, 58, 56))
        d.polygon([(132, 78), (158, 84), (132, 90)], fill=(170, 170, 168))
        d.ellipse([112, 72, 120, 80], fill=(240, 240, 240))
    photo(p, go, 4)


@picture('np_style', 220, 290)
def _(p):
    """The house's rules, as they have grown."""
    p.cloudy((240, 234, 214), .08, 6)
    p.words('STYLE', (14, 8, 206, 46), 'roman', INK)
    p.d.line([(14, 50), (206, 50)], fill=INK, width=2)
    t = ['Kingsmere is never "sleepy".', 'The Bridge is the Bridge.', 'Bodies are found, not discovered.', 'Cats: only if up something.', 'The Mayor has "remarked". He has', '  never "quipped".', 'Oxley\'s, not Oxleys, not Oxley\'s\'s.', 'The clock is "believed to be" right.',
         'Miss Croft is "Miss Croft".', '  Not "raider".', '"Embarrass": two of each.', 'If in doubt, ring them.', 'If still in doubt, ring Hilary.']
    for i, s in enumerate(t):
        p.words(s, (16, 58+i*16, 206, 74+i*16), 'gillr', INK, 14, 'left')
    p.words('and no semicolons\non a Friday', (110, 262, 214, 288), 'hand', (50, 80, 170))


NOTES = ['RING BACK\nMr Dacre.\nHe is under\na sink.', 'WHO HAS\nTHE GOOD\nSCISSORS', 'TOLLIVER\'S\nopen day:\ngo hungry', 'BIN MEN:\nThursday\n(not this)', 'Man rang.\nWouldn\'t say.\n4th time.', 'LEAVE\nTHE HEATING\nALONE']
for _i, _t in enumerate(NOTES):
    def _note(p, t=_t, i=_i):
        c = ((250, 238, 130), (246, 244, 232), (196, 226, 240), (250, 238, 130), (246, 206, 206), (246, 244, 232))[i]
        p.cloudy(c, .06, i)
        p.words(t, (6, 10, 84, 84), 'hand', (34, 40, 90) if i % 2 else INK)
        p.d.ellipse([41, 2, 49, 10], fill=(200, 40, 34) if i % 2 else (40, 90, 170))
    picture(f'np_note{_i}', 90, 90)(_note)


for _n, _t, _w in (('np_editor', 'EDITOR', 200), ('np_morgue', 'THE MORGUE', 220), ('np_news', 'NEWS', 110), ('np_subs', 'SUBS', 110), ('np_sport', 'SPORT', 110), ('np_ads', 'ADVERTISING', 200)):
    def _plate(p, t=_t, w=_w):
        p.take(grad(w, 44, (34, 38, 38), (20, 22, 22)))
        p.border(3, GOLD, 1)
        p.words(t, (10, 7, w-10, 37), 'gill', GOLD)
    picture(_n, _w, 44)(_plate)


@picture('np_dark', 200, 120)
def _(p):
    p.d.rectangle([0, 0, 200, 120], fill=(240, 234, 214))
    p.d.rectangle([0, 0, 200, 34], fill=RED)
    p.words('DARKROOM', (10, 4, 190, 30), 'gill', WHITE)
    p.words('If the lamp is red, so am I.\nKnock. Wait. Knock.', (12, 40, 188, 84), 'gillr', INK)
    p.words('(milk is in the other fridge)', (12, 92, 188, 114), 'hand', (50, 60, 130))


@picture('np_toll', 150, 200)
def _(p):
    """Days since the last correction."""
    p.take(grad(150, 200, (44, 70, 54), (30, 52, 40)))
    p.border(5, (170, 130, 84), 6)
    p.words('DAYS SINCE\nOUR LAST\nCORRECTION', (16, 16, 134, 84), 'gill', (236, 236, 226))
    p.words('0', (40, 90, 110, 172), 'plain', (246, 246, 236))
    p.words('(was 2)', (34, 172, 116, 188), 'hand', (220, 220, 210))


@picture('np_rota', 260, 180)
def _(p):
    """The tea rota: ninety years of democracy."""
    p.cloudy((244, 242, 232), .05, 4)
    p.words('TEA', (10, 4, 90, 34), 'poster', INK)
    names = ['Toby', 'Hilary', 'Des', 'Mr A.', 'Toby', 'Toby']
    for i, n in enumerate(names):
        y = 40+i*22
        p.d.line([(8, y), (252, y)], fill=(150, 150, 150), width=1)
        p.words(n, (12, y+2, 80, y+20), 'hand', (30, 40, 110), 18, 'left')
        for j in range(5):
            x = 92+j*32
            if (i, j) in ((0, 0), (0, 1), (4, 2), (5, 3), (0, 4), (1, 2)):
                p.d.line([(x, y+11), (x+6, y+17), (x+16, y+4)], fill=(40, 120, 60), width=3)
    p.words('ask him about sugar', (100, 8, 250, 32), 'hand', (170, 40, 40))


@picture('np_planner', 420, 250)
def _(p):
    """The year on a wall, in three inks, two of them wrong."""
    p.d.rectangle([0, 0, 420, 250], fill=(246, 244, 236))
    d, r = p.d, Random(14)
    d.rectangle([0, 0, 420, 26], fill=(30, 70, 130))
    p.words('1997   YEAR PLANNER   with the compliments of Hartwell Insurance', (8, 3, 412, 24), 'gill', WHITE)
    import calendar
    for m in range(12):
        y = 32+m*18
        p.words(calendar.month_abbr[m+1].upper(), (4, y, 34, y+16), 'gill', INK, 12, 'left')
        for q in range(31):
            x = 38+q*12.2
            if q < calendar.monthrange(1997, m+1)[1]:
                w = calendar.weekday(1997, m+1, q+1)
                d.rectangle([x, y, x+11, y+15], fill=(214, 222, 234) if w > 4 else (252, 252, 250), outline=(170, 176, 186))
    for m, a, b, c in ((4, 5, 16, (220, 60, 50)), (7, 1, 14, (60, 140, 80)), (6, 20, 31, (60, 90, 180)), (2, 27, 30, (220, 60, 50)), (11, 24, 26, (60, 140, 80)), (5, 0, 4, (60, 90, 180)), (9, 9, 12, (220, 60, 50))):
        y = 32+m*18
        d.rectangle([38+a*12.2, y+4, 38+b*12.2+11, y+11], fill=c)
    for i in range(34):
        x, y = 38+r.randrange(31)*12.2, 32+r.randrange(12)*18
        d.ellipse([x+2, y+3, x+9, y+10], fill=r.choice(((220, 60, 50), (240, 190, 40), (60, 90, 180), (40, 40, 40))))
    p.words('EDITOR AWAY', (104, 104, 236, 122), 'hand', (150, 30, 30))
    p.words('nobody take this week', (226, 158, 412, 176), 'hand', (30, 60, 140))


@picture('np_league', 200, 270)
def _(p):
    """Sport's wall: it is all there, and all by hand."""
    p.cloudy((244, 240, 226), .06, 3)
    p.words('LEAGUE', (10, 6, 120, 38), 'poster', INK)
    rows = ['Mere Albion', 'Northfield', 'PORT ATHLETIC', 'Saltby Town', 'Marsh End', 'ROVERS', 'Fenwick Utd', 'Weir Lane', 'St Aldhelm', 'Straker Y.W.']
    for i, n in enumerate(rows):
        y = 44+i*20
        p.words(str(i+1), (10, y, 28, y+18), 'plain', INK, 14)
        p.words(n, (34, y, 140, y+18), 'print', RED if n.isupper() else (30, 40, 110), 15, 'left')
        p.words(str(52-i*4+(i % 3)), (150, y, 186, y+18), 'print', INK, 15)
        p.d.line([(8, y+19), (192, y+19)], fill=(170, 166, 150), width=1)
    p.words("Rovers' goalkeeper has rung again", (10, 246, 190, 266), 'hand', (50, 80, 170))


# ==================================================================================================== Radio Kingsmere
@picture('ra_fascia', 700, 120)
def _(p):
    """A light box of 1986 on the stone of 1904."""
    p.take(grad(700, 120, (32, 88, 176), (18, 58, 134)))
    d = p.d
    for i in range(5):
        d.arc([20-i*13+40, 10-i*13+50-10, 80+i*13-0, 70+i*13], -56, 56, fill=(250, 214, 70), width=5)
    p.words('RADIO KINGSMERE', (150, 14, 480, 72), 'gill', WHITE)
    p.words('for the town, the port, and the boats that can get it', (150, 78, 480, 104), 'italic', (220, 232, 250))
    d.rounded_rectangle([498, 14, 686, 106], 14, fill=(250, 214, 70))
    p.words('97.1', (508, 16, 676, 104), 'poster', (18, 50, 120))


@picture('ra_lintel', 460, 60)
def _(p):
    p.cloudy((206, 194, 168), .18, 5)
    p.words('WEIGHTS  &  MEASURES', (14, 10, 446, 50), 'caps', (110, 96, 74), shade=(240, 232, 212))


@picture('ra_onair', 260, 76)
def _(p):
    p.take(grad(260, 76, (150, 14, 10), (96, 6, 6)))
    p.words('ON  AIR', (16, 8, 244, 68), 'gill', (255, 236, 214))
    p.border(4, (40, 4, 4), 4)


@picture('ra_label', 72, 72)
def _(p):
    p.d.rectangle([0, 0, 72, 72], fill=(196, 74, 40))
    p.d.pieslice([0, 0, 72, 72], 180, 360, fill=(236, 226, 196))
    p.words('MERE', (18, 8, 54, 22), 'gill', (120, 40, 24))
    p.lines((16, 46, 56, 60), 3, (250, 230, 200), 1)
    p.d.ellipse([32, 32, 40, 40], fill=(20, 20, 20))


@picture('ra_cart', 128, 26)
def _(p):
    p.d.rectangle([0, 0, 128, 26], fill=(248, 244, 226))
    p.words('JINGLE 4 (short)', (4, 3, 124, 23), 'hand', (150, 30, 30))


@picture('ra_vu', 110, 64)
def _(p):
    p.take(grad(110, 64, (252, 226, 160), (240, 200, 120)))
    d = p.d
    d.arc([8, 14, 102, 108], 215, 300, fill=BLACK, width=2)
    d.arc([8, 14, 102, 108], 300, 326, fill=RED, width=5)
    for i in range(11):
        a = math.radians(215+i*11.1)
        d.line([(55+44*math.cos(a), 61+44*math.sin(a)), (55+50*math.cos(a), 61+50*math.sin(a))], fill=RED if i > 7 else BLACK, width=2)
    p.words('VU', (44, 40, 66, 56), 'plain', BLACK)


@picture('ra_make', 70, 20)
def _(p):
    p.d.rectangle([0, 0, 70, 20], fill=(190, 188, 180))
    p.words('BRAMWELL', (4, 3, 66, 17), 'gill', BLACK)


# The eleven. Six can be played (tunes 0 to 5 of src/machine_synth.cpp); what the other five are for is written on them.
SLEEVES = [('LAST BUS TO\nMARINE STREET', 'The Ring Road Four', 'poster'), ('PUMP STREET\nHOP', 'Vic Pargeter & the Longboats', 'fat'), ('QUICK TEA,\nFERRY ROAD', 'Pearl Popple', 'script'), ('THE DEPOT\nROAD WALTZ', 'The Merebus Works Band', 'slab'),
           ('WEIR LANE\nBY\nLAMPLIGHT', 'Edie Quibell, piano', 'bodoni'), ('GOODNIGHT,\nOLD DOCK', 'The Night Star Quintet', 'serif'),
           ('WADERS\nOF THE\nMERE', 'side one: distant', 'gill'), ('TEST\nRECORD', 'for engineers', 'plain'), ('THE 5.14 TO\nKINGSMERE', 'recorded on platform two', 'slab'), ('RAIN ON\nALLOTMENT\nROAD', 'forty minutes', 'garamond'), ('SING ALONG\nWITH THE\nMAYOR', 'withdrawn', 'fat')]
SKIES = [((250, 180, 80), (190, 60, 60)), ((250, 226, 90), (240, 120, 40)), ((130, 200, 200), (30, 90, 120)), ((220, 210, 190), (150, 120, 90)), ((30, 40, 80), (90, 60, 110)), ((20, 26, 50), (40, 70, 110)),
         ((196, 214, 190), (90, 130, 110)), ((240, 240, 236), (200, 200, 196)), ((110, 90, 80), (40, 34, 34)), ((150, 160, 170), (80, 90, 104)), ((230, 90, 110), (150, 30, 70))]


def sleeve(i, p):
    q = Pen(312, 312)
    q.take(grad(312, 312, *SKIES[i]))
    d, r = q.d, Random(60+i)
    t, by, f = SLEEVES[i]
    light = sum(SKIES[i][0]) > 420
    ink = BLACK if light and i not in (1, 2) else CREAM
    if i == 0:
        d.ellipse([170, 120, 290, 240], fill=(255, 240, 180))
        d.rectangle([0, 214, 312, 312], fill=(60, 40, 80))
        d.rounded_rectangle([30, 168, 160, 236], 10, fill=(190, 40, 40))
        for k in range(5):
            d.rectangle([40+k*23, 178, 56+k*23, 196], fill=(255, 236, 170))
        for x in (56, 132):
            d.ellipse([x-14, 224, x+14, 252], fill=BLACK)
    elif i == 1:
        for k in range(9):
            a = k*math.tau/9
            d.polygon([(156, 210), (156+260*math.cos(a), 210+260*math.sin(a)), (156+260*math.cos(a+.33), 210+260*math.sin(a+.33))], fill=(250, 120, 60))
        for x in (90, 150, 210):
            d.line([(x, 270), (x+14, 214), (x-6, 170)], fill=(40, 40, 110), width=16)
            d.ellipse([x-20, 138, x+10, 168], fill=(40, 40, 110))
    elif i == 2:
        d.polygon([(40, 230), (272, 214), (240, 270), (70, 272)], fill=(236, 232, 214))
        d.rectangle([120, 180, 190, 224], fill=(200, 60, 50))
        d.ellipse([210, 40, 268, 96], fill=(250, 240, 200))
        for k in range(6):
            d.line([(0, 276+k*7), (312, 272+k*7)], fill=(230, 244, 244), width=2)
    elif i == 3:
        for k in range(7):
            d.ellipse([156-150+k*20, 200-60+k*8, 156+150-k*20, 200+60-k*8], outline=(90, 60, 40), width=5)
    elif i == 4:
        for k in range(6):
            x = 30+k*50
            d.line([(x, 260), (x, 150-k*4)], fill=(16, 18, 30), width=5)
            for s in range(18, 4, -4):
                d.ellipse([x-s, 146-k*4-s, x+s, 146-k*4+s], fill=mixc((60, 50, 90), (255, 226, 150), 1-s/22))
        d.rectangle([0, 260, 312, 312], fill=(16, 18, 30))
    elif i == 5:
        d.arc([196, 40, 264, 108], 60, 300, fill=(250, 244, 214), width=10)
        for k in range(50):
            x, y = r.random()*312, r.random()*200
            d.point([(x, y), (x+1, y)], fill=WHITE)
        d.polygon([(60, 226), (250, 218), (228, 250), (84, 252)], fill=(10, 12, 24))
        d.ellipse([146, 190, 152, 196], fill=(250, 90, 60))
    elif i == 6:
        for k in range(3):
            x = 80+k*70
            d.ellipse([x-20, 200, x+20, 226], fill=(60, 70, 66))
            d.line([(x, 226), (x-3, 262)], fill=(60, 70, 66), width=3)
            d.line([(x+18, 206), (x+44, 196)], fill=(60, 70, 66), width=4)
    elif i == 7:
        for k in range(8):
            d.ellipse([156-130+k*15, 180-130+k*15+30, 156+130-k*15, 180+130-k*15+30], outline=(30, 30, 30), width=1+k % 3)
    elif i == 8:
        for k in range(14):
            s = r.uniform(24, 60)
            x, y = 60+k*16, 210-k*8+r.uniform(-14, 14)
            d.ellipse([x-s, y-s, x+s, y+s], fill=mixc((120, 110, 104), (230, 226, 220), r.random()))
    elif i == 9:
        for k in range(160):
            x, y = r.random()*340, r.random()*312
            d.line([(x, y), (x-7, y+26)], fill=(200, 210, 220), width=1)
    else:
        d.ellipse([106, 150, 206, 270], fill=(240, 200, 170))
        d.rectangle([112, 128, 200, 168], fill=BLACK)
        d.ellipse([136, 214, 176, 250], fill=(90, 20, 30))
        d.arc([80, 240, 232, 340], 180, 360, fill=GOLD, width=12)
    q.words(t, (20, 16, 292, 124 if t.count('\n') > 1 else 104), f, ink, shade=None if ink == BLACK else (30, 20, 20))
    q.words(by, (60, 284, 300, 304), 'gillr', ink if i not in (0, 8) else WHITE, 20, 'right')
    if i == 7:
        q.words('NOT MUSIC', (30, 236, 282, 276), 'poster', RED)
    if i == 9:
        q.words("Roz's. Hands off.", (24, 236, 220, 266), 'hand', (240, 230, 120))
    if i == 10:
        d.rectangle([18, 246, 294, 280], fill=RED)
        q.words('NEVER AGAIN', (24, 248, 288, 278), 'poster', WHITE)
    a = np.asarray(q.im, np.float32)
    y, x = np.mgrid[0:312, 0:312]
    ring = np.abs(np.hypot(x-156, y-156)-140)
    a = a*(1-.16*np.exp(-ring/2.2))[..., None]+16*np.exp(-ring/2.5)[..., None]              # where the record has worn it
    p.take(arr(a).resize((156, 156), Image.LANCZOS))
    p.fade(.05, .10, i)


for _i in range(11):
    picture(f'ra_sleeve{_i}', 156, 156)(lambda p, i=_i: sleeve(i, p))


@picture('ra_names', 230, 290)
def _(p):
    """The house names, and why."""
    p.cloudy((242, 236, 218), .07, 8)
    p.words('ALL PRESENTERS\nPLEASE NOTE', (14, 10, 216, 60), 'type', INK)
    p.words('The names MARJORIE KEEL and\nTOBY LARK belong to the station.\n\nThey came with the jingles in\n1976 and the jingles cost £412.\n\nWhoever has the breakfast show is\nMarjorie. Whoever has the day is Toby.\n'
            'Sex and accent are your own affair.\n\nThe three new ones were cheaper.', (16, 66, 214, 224), 'type', INK, 13)
    p.words('G. Tennant (Marjorie, 1983 - )', (20, 230, 214, 252), 'hand', (30, 40, 120))
    p.words('we also have a "Barry", unused', (20, 256, 214, 280), 'hand', (150, 40, 40))


@picture('ra_poster0', 200, 280)
def _(p):
    p.take(grad(200, 280, (250, 206, 60), (236, 110, 40)))
    d = p.d
    for i in range(6):
        d.arc([100-20-i*15, 104-20-i*15, 100+20+i*15, 104+20+i*15], 200, 340, fill=(120, 40, 90), width=6)
    d.polygon([(92, 200), (100, 104), (108, 200)], fill=(60, 30, 70))
    p.words('97.1', (16, 12, 184, 58), 'poster', (120, 40, 90))
    p.words("WE'RE ON\nIF YOU ARE", (16, 206, 184, 262), 'fat', (60, 30, 70))
    p.fade(.10, .1, 2)


@picture('ra_poster1', 200, 280)
def _(p):
    p.take(grad(200, 280, (40, 60, 110), (20, 30, 60)))
    p.words('ROADSHOW\n1978', (14, 14, 186, 84), 'fat', (250, 214, 90))
    p.d.rounded_rectangle([34, 110, 166, 190], 8, fill=(236, 230, 210))
    p.d.rectangle([44, 122, 116, 162], fill=(90, 130, 180))
    for x in (62, 140):
        p.d.ellipse([x-13, 178, x+13, 204], fill=(20, 20, 20))
    p.words('Alder Green, Saturday.\nIf wet, in the van.', (14, 214, 186, 262), 'gillr', CREAM)
    p.fade(.10, .1, 3)


@picture('ra_rota', 330, 220)
def _(p):
    """A white board: who is on, and who has said he will not be."""
    p.cloudy((242, 244, 242), .04, 3)
    p.border(3, (150, 154, 156), 5)
    rows = [('6 - 10', 'Marjorie', 'eggs!'), ('10 - 12', 'Toby', ''), ('12 - 1', 'Ines: news', 'has the key'), ('1 - 6', 'Toby', 'requests: 960310'), ('6 - 11', 'Marjorie', ''), ('11 - 6', 'P. Amery', 'SHH')]
    inks = ((30, 60, 150), (180, 40, 40), (30, 120, 70))
    for i, (a, b, c) in enumerate(rows):
        y = 34+i*28
        p.words(a, (14, y, 82, y+24), 'print', inks[0], 20, 'left')
        p.words(b, (92, y, 208, y+24), 'print', inks[i % 3], 20, 'left')
        p.words(c, (212, y, 320, y+22), 'hand', (90, 90, 96), 17, 'left')
    p.words('TODAY', (14, 6, 110, 32), 'print', BLACK)
    p.words('eleven records. TEN if Neil sits on another', (110, 8, 318, 30), 'hand', RED)


@picture('ra_back', 540, 120)
def _(p):
    """The back of the desk: twenty years of guests have looked at it, and somebody thought of them."""
    p.cloudy((82, 90, 100), .10, 5)
    d, r = p.d, Random(97)
    def tape(x, y, t, c, px=13):                              # a strip from the lettering machine
        w = 9*len(t)*px/13+14
        d.rectangle([x+2, y+2, x+w+2, y+px+11], fill=(50, 56, 62))
        d.rectangle([x, y, x+w, y+px+9], fill=c)
        p.words(t, (x+5, y+3, x+w-5, y+px+6), 'typed', (246, 244, 238))
    tape(14, 12, 'EYE RED: THEY HEAR YOU', (176, 36, 32))
    tape(14, 42, 'EYE DARK: THEY DO NOT', (30, 34, 40))
    tape(14, 72, 'IF IN DOUBT, LOOK', (30, 70, 130))
    d.rounded_rectangle([262, 14, 388, 100], 8, fill=(250, 214, 84), outline=(200, 160, 50))
    p.words('97.1', (268, 18, 382, 66), 'fat', (40, 60, 120))
    p.words('ROADSHOW 1978', (270, 70, 380, 92), 'gill', (40, 60, 120))
    d.polygon([(388, 14), (366, 14), (388, 34)], fill=(82, 90, 100))
    d.polygon([(366, 14), (370, 32), (388, 34)], fill=(236, 228, 200))
    p.words('nobody has ever\nbeen sick here\n(twice)', (404, 16, 528, 84), 'hand', (236, 232, 214))
    d.arc([452, 74, 500, 122], 200, 520, fill=(60, 60, 62), width=2)
    for i in range(26):
        x, y = r.randrange(540), r.randrange(120)
        d.line([(x, y), (x+r.randrange(-14, 15), y+r.randrange(-3, 4))], fill=(112, 120, 128))


@picture('ra_strip', 480, 30)
def _(p):
    """White tape under the faders, written on, crossed out, written on."""
    p.d.rectangle([0, 0, 480, 30], fill=(238, 234, 216))
    for i, t in enumerate(('MIC 1', 'MIC 2', 'GRAM 1', 'GRAM 2', 'CART', 'TAPE', 'PHONE', 'SWINDON', 'news', '???')):
        x = 4+i*47.6
        p.words(t, (x, 4, x+42, 26), 'hand', (30, 40, 110) if i < 8 else RED)
        p.d.line([(x+45, 0), (x+45, 30)], fill=(180, 176, 160), width=1)


@picture('ra_mute', 150, 100)
def _(p):
    p.d.rectangle([0, 0, 150, 100], fill=(250, 228, 90))
    p.border(4, BLACK, 3)
    p.words('RED LIGHT?\nTHEN YOU ARE\nON THE RADIO', (12, 10, 138, 90), 'gill', BLACK)


@picture('ra_yard', 520, 44)
def _(p):
    """The public standards of length, let into the wall in 1904 and still there."""
    p.d.rectangle([0, 0, 520, 44], fill=(190, 156, 88))
    d = p.d
    for i in range(37):
        x = 12+i*13.7
        d.line([(x, 0), (x, 26 if i % 12 == 0 else 18 if i % 3 == 0 else 10)], fill=(60, 44, 22), width=2)
    p.words('ONE YARD.  Citizens may test their own.', (70, 24, 450, 42), 'gill', (60, 44, 22))


@picture('ra_mugs', 150, 110)
def _(p):
    p.cloudy((244, 242, 230), .06, 4)
    p.words('THE MUG WITH\nTHE GULL IS\nMARJORIE\'S', (10, 8, 140, 66), 'print', (30, 40, 110))
    p.words('whichever Marjorie', (10, 72, 140, 100), 'hand', RED)


@picture('ra_kettle_note', 150, 90)
def _(p):
    p.cloudy((250, 236, 140), .06, 2)
    p.words('KETTLE = CLICK\non the air.\nBoil it during\nthe records.', (8, 6, 142, 84), 'print', INK)


@picture('ra_swindon', 200, 160)
def _(p):
    def go(q):
        q.d.rectangle([0, 0, 400, 320], fill=(20, 30, 120))
        t = ['SELECTA 97     (c) SWINDON', '', 'LIBRARY       : 6 000 SONGS', 'LOCAL CONTENT : 0', 'MOOD          : CHEERFUL', 'NEXT          : CHEERFUL', 'AFTER THAT    : CHEERFUL', '', 'PRESENTER DETECTED.', 'REMOVE PRESENTER?   (Y/N)_']
        for i, s in enumerate(t):
            q.d.text((20, 24+i*27), s, font=font('type', 20), fill=(236, 240, 250) if i < 8 else (250, 220, 90))
    tube(p, 200, 160, go)


@picture('ra_hours', 130, 160)
def _(p):
    p.d.rectangle([0, 0, 130, 160], fill=(30, 80, 160))
    p.border(4, (250, 214, 70), 2)
    p.words('OPEN', (12, 8, 118, 34), 'gill', (250, 214, 70))
    p.words('6 till midnight,\nevery day.\n\nAfter that\nwe are here,\nbut in the dark.', (12, 40, 118, 124), 'gillr', WHITE)
    p.words('Mind the step.', (12, 130, 118, 150), 'italic', (250, 214, 70))


@picture('ra_empty', 160, 24)
def _(p):
    p.d.rectangle([0, 0, 160, 24], fill=(240, 234, 214))
    p.words('gone to Swindon', (6, 2, 154, 22), 'hand', (120, 40, 40))


for _i, _t in enumerate(('BRASS BANDS A-M', 'JAZZ (LOUD)', 'JAZZ (OTHER)', 'CHRISTMAS', 'WEATHER, SONGS ABOUT')):
    def _lab(p, t=_t):
        p.d.rectangle([0, 0, 160, 22], fill=(236, 230, 210))
        p.words(t, (4, 3, 156, 19), 'type', INK)
    picture(f'ra_shelf{_i}', 160, 22)(_lab)


assert PAPER and GREY
