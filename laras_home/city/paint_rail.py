"""What is printed, painted and enamelled in the post office, the booking hall and the buffet of Kingsmere Central.
All of it our own: no crown, no cypher, no railway anybody has travelled with."""
import math
from random import Random

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from room_paint import INK, arr, cloud, flags, mixc, periodic, picture, relief, tile

RED, OXBLOOD, CREAM, ENAMEL = (176, 28, 30), (96, 24, 24), (240, 230, 204), (244, 242, 232)
BUFF, NAVY, GREEN, BRASS = (222, 204, 160), (26, 42, 84), (24, 62, 48), (196, 156, 78)


def enamel(p, back, rim=None, seed=1, chips=3):
    """Vitreous enamel: a flat colour, a rim, and where the ladder hit it, rust."""
    p.cloudy(back, .05, seed)
    r = Random(seed)
    if rim:
        p.border(max(3, p.h//24), rim, max(2, p.h//40), p.h//16)
    for _ in range(chips):
        x, y = r.choice((r.uniform(0, p.w*.06), r.uniform(p.w*.94, p.w))), r.uniform(0, p.h)
        e = r.uniform(p.h*.02, p.h*.05)
        p.d.ellipse([x-e, y-e, x+e, y+e], fill=(70, 40, 26))
        p.d.ellipse([x-e*.6, y-e*.6, x+e*.6, y+e*.6], fill=(34, 26, 24))


def gull(d, x, y, s, ink, back=None, flip=1):
    """The head of a herring gull in profile, as far as a gull will hold still for it. s: its height."""
    f = flip*s
    head = [(x-.42*f, y+.50*s), (x-.40*f, y+.22*s), (x-.30*f, y-.05*s), (x-.16*f, y-.26*s), (x+.04*f, y-.33*s), (x+.20*f, y-.26*s), (x+.28*f, y-.14*s),
            (x+.50*f, y-.09*s), (x+.62*f, y-.02*s), (x+.62*f, y+.07*s), (x+.54*f, y+.05*s), (x+.28*f, y+.05*s), (x+.18*f, y+.12*s), (x+.14*f, y+.28*s), (x+.22*f, y+.50*s)]
    d.polygon(head, fill=ink)
    e = back or (255, 255, 255)
    d.ellipse([x+.05*f-.05*s, y-.19*s, x+.05*f+.05*s, y-.09*s], fill=e)
    d.ellipse([x+.055*f-.02*s, y-.16*s, x+.055*f+.02*s, y-.12*s], fill=ink)
    d.line([(x+.27*f, y-.02*s), (x+.56*f, y+.01*s)], fill=e, width=max(1, int(s*.03)))


def stamp_(p, x0, y0, x1, y1, ink, value, words='KINGSMERE', seed=0):
    """One of ours: a gull, a price, perforations."""
    w, h = x1-x0, y1-y0
    p.d.rectangle([x0, y0, x1, y1], fill=(250, 248, 240))
    n = max(6, int(w/7))
    for i in range(n+1):
        for y in (y0, y1):
            x = x0+w*i/n
            p.d.ellipse([x-1.6, y-1.6, x+1.6, y+1.6], fill=(120, 90, 60))
    m = max(5, int(h/7))
    for i in range(m+1):
        for x in (x0, x1):
            y = y0+h*i/m
            p.d.ellipse([x-1.6, y-1.6, x+1.6, y+1.6], fill=(120, 90, 60))
    e = w*.10
    p.d.rectangle([x0+e, y0+e, x1-e, y1-e], fill=ink)
    gull(p.d, x0+w*.44, y0+h*.44, w*.62, (250, 248, 240), ink)
    p.words(value, (x0+e, y1-h*.30, x1-e, y1-e*1.1), 'bodoni', (250, 248, 240))


# ==================================================================================================== the post office: floors, walls
@tile('pr_terrazzo')
def _(n):
    """Chips of marble in grey cement, ground flat in 1886 and again by everybody since; brass between the squares."""
    g = np.random.default_rng(41)
    a = np.zeros((n, n, 3), np.float32)
    s = n//2
    for i in range(2):
        for j in range(2):
            a[i*s:(i+1)*s, j*s:(j+1)*s] = (176, 168, 150) if (i+j) % 2 else (150, 142, 126)
    im = arr(a)
    d = ImageDraw.Draw(im)
    r = Random(6)
    for _ in range(9000):
        x, y, e = r.randrange(n), r.randrange(n), r.uniform(.8, 2.7)
        c = r.choice(((226, 220, 206), (210, 204, 190), (126, 112, 102), (142, 96, 84), (108, 112, 106), (200, 190, 168), (96, 88, 82)))
        t = r.random()*math.tau
        q = [(x+e*r.uniform(.6, 1.1)*math.cos(t+k*math.tau/5), y+e*r.uniform(.6, 1.1)*math.sin(t+k*math.tau/5)) for k in range(5)]
        for ox in (-n, 0, n):
            for oy in (-n, 0, n):
                if -9 < x+ox < n+9 and -9 < y+oy < n+9:
                    d.polygon([(u+ox, v+oy) for u, v in q], fill=c)
    for q in (0, s):
        d.rectangle([q-2, 0, q+1, n], fill=(166, 132, 72))
        d.rectangle([0, q-2, n, q+1], fill=(166, 132, 72))
    d.rectangle([n-2, 0, n, n], fill=(166, 132, 72))
    d.rectangle([0, n-2, n, n], fill=(166, 132, 72))
    a = np.asarray(im, np.float32)
    return arr(a*(.84+.26*periodic(n, g, 4)[..., None]))


def glazed_bricks(n, seed, colour, rows=8, spread=.16, gap=(60, 40, 34)):
    """Glazed bricks in bond, each a little different, each with its light along the upper edge."""
    g = np.random.default_rng(seed)
    a = np.zeros((n, n, 3), np.float32)
    h, w = n//rows, n//(rows//2)
    for i in range(rows):
        for j in range(-1, rows//2+1):
            x = j*w+(w//2 if i % 2 else 0)
            c = np.array(colour, np.float32)*g.uniform(1-spread, 1+spread)
            y, u = np.mgrid[0:h, 0:w]
            edge = np.minimum(np.minimum(u, w-1-u), np.minimum(y, h-1-y))
            q = c[None, None]*(.92+.10*np.exp(-(y-8)**2/60.))[..., None]
            q = np.where(edge[..., None] < 2, np.array(gap, np.float32), q*(1-.25*np.exp(-edge/3.))[..., None])
            for k in range(w):
                a[i*h:(i+1)*h, (x+k) % n] = q[:, k]
    return arr(a*(.9+.18*periodic(n, g, 6)[..., None]))


@tile('pr_oxblood')
def _(n):
    return glazed_bricks(n, 5, (112, 26, 24))


@tile('pr_sort')
def _(n):
    """A sorting frame full of other people's news: six by six holes."""
    p = Image.new('RGB', (n, n), (92, 62, 40))
    d = ImageDraw.Draw(p)
    r = Random(12)
    s = n/6
    for i in range(6):
        for j in range(6):
            x0, y0, x1, y1 = j*s+5, i*s+5, (j+1)*s-5, (i+1)*s-5
            d.rectangle([x0, y0, x1, y1], fill=(26, 17, 12))
            y = y1-1
            for _ in range(r.randrange(2, 15)):
                h = r.uniform(1.6, 4)
                if y-h < y0+20:
                    break
                c = r.choice(((236, 230, 212), (226, 214, 184), (214, 190, 140), (206, 220, 232), (240, 238, 230), (220, 196, 156), (232, 200, 190)))
                a, b = x0+r.uniform(0, 10), x1-r.uniform(0, 14)
                d.rectangle([a, y-h, b, y-.7], fill=c)
                if r.random() < .3:
                    d.rectangle([b-11, y-h, b-4, y-.7], fill=r.choice(((176, 40, 40), (40, 70, 130), (40, 110, 70))))
                y -= h
            d.rectangle([x0+14, i*s-1, x1-14, i*s+7], fill=(232, 226, 206))
            d.line([(x0+20, i*s+3), (x1-20, i*s+3)], fill=(40, 36, 32), width=2)
    return p


BOXES = 8, 6                                                  # doors across and up in the picture


@picture('pr_boxes', 640, 400)
def _(p):
    """The private boxes: brass, numbered, each with a pane to see whether it was worth coming."""
    r = Random(71)
    p.cloudy((122, 92, 44), .2, 4)
    w, h = p.w/BOXES[0], p.h/BOXES[1]
    for i in range(BOXES[1]):
        for j in range(BOXES[0]):
            x, y = j*w, i*h
            c = mixc((190, 146, 70), (232, 196, 116), r.random()*.7)
            p.d.rounded_rectangle([x+3, y+3, x+w-4, y+h-4], 4, fill=mixc(c, (0, 0, 0), .35))
            p.d.rounded_rectangle([x+4, y+4, x+w-6, y+h-6], 4, fill=c)
            p.d.line([(x+6, y+6), (x+w-9, y+6)], fill=mixc(c, (255, 255, 240), .5), width=1)
            p.d.rounded_rectangle([x+w*.17, y+h*.16, x+w*.62, y+h*.56], 3, fill=(22, 18, 14), outline=mixc(c, (0, 0, 0), .4))
            for q in range(r.choice((0, 0, 1, 2, 4))):
                yy = y+h*.54-3-q*3
                p.d.line([(x+w*.19+r.random()*6, yy), (x+w*.60-r.random()*6, yy)], fill=(228, 220, 198), width=2)
            p.words(str(1+i*BOXES[0]+j), (x+w*.14, y+h*.60, x+w*.66, y+h*.90), 'bodoni', (60, 34, 16), 17)
            cx, cy = x+w*.80, y+h*.5
            p.d.ellipse([cx-7, cy-7, cx+7, cy+7], fill=mixc(c, (255, 255, 240), .3), outline=mixc(c, (0, 0, 0), .5))
            p.d.rectangle([cx-1, cy-3, cx+1, cy+4], fill=(30, 20, 12))
    p.fade(.04, .16, 5)


# ---------------------------------------------------------------------------------------------------- signs
@picture('pr_name', 1024, 120)
def _(p):
    """Over the counters, black glass and gold leaf."""
    p.cloudy((22, 18, 18), .2, 3)
    p.border(6, (190, 150, 74), 3)
    p.words('KINGSMERE POST OFFICE', (180, 20, 844, 100), 'bodoni', (232, 190, 100))
    for x, f in ((110, 1), (914, -1)):
        gull(p.d, x, 62, 74, (232, 190, 100), (22, 18, 18), f)


def desk_sign(name, words, small='', back=NAVY, ink=ENAMEL):
    @picture(name, 256, 72)
    def _(p):
        enamel(p, back, ink, len(words))
        p.words(words, (18, 10, 238, 62 if not small else 42), 'gill', ink)
        if small:
            p.words(small, (24, 46, 232, 61), 'gillr', ink)


desk_sign('pr_d1', 'STAMPS', 'and what to do with them')
desk_sign('pr_d2', 'PENSIONS', 'mornings, please')
desk_sign('pr_d3', 'SAVINGS', 'withdrawals are regretted')
desk_sign('pr_d4', 'TELEGRAMS', 'withdrawn 1982. Sorry. Stop.')
desk_sign('pr_d1b', 'ENQUIRIES', 'you may also just ask')
desk_sign('pr_d5', 'PARCELS', 'on the scale, not on the clerk', OXBLOOD)


@picture('pr_dogs', 256, 72)
def _(p):
    """Nobody has found the ladder."""
    enamel(p, NAVY, ENAMEL, 9)
    p.words('DOG LICENCES', (16, 8, 240, 42), 'gill', ENAMEL)
    q = Image.new('RGBA', (186, 24), (250, 246, 226, 255))
    d = ImageDraw.Draw(q)
    from room_paint import font
    d.text((7, 4), 'abolished 1 Jan 1988', font=font('type', 14), fill=(160, 24, 24))
    q = q.rotate(3, expand=True, resample=Image.BICUBIC)
    p.im.paste(q, (58, 36), q)
    p.take(p.im)


@picture('pr_closed', 200, 90)
def _(p):
    p.cloudy((250, 246, 230), .05, 3)
    p.border(3, RED, 4)
    p.words('POSITION\nCLOSED', (12, 10, 188, 62), 'gill', RED)
    p.words('the next one is open, it only looks closed', (10, 66, 190, 82), 'gillr', INK)


@picture('pr_other', 220, 130)
def _(p):
    p.cloudy((248, 244, 228), .06, 5)
    p.border(4, INK, 3)
    p.words('PLEASE USE\nTHE OTHER DOOR', (14, 12, 206, 92), 'gill', INK)
    p.words('(this one has been like this since 1953)', (12, 98, 208, 118), 'gillr', (80, 70, 60))


@picture('pr_wait', 220, 300)
def _(p):
    enamel(p, OXBLOOD, ENAMEL, 4)
    p.words('PLEASE\nWAIT HERE', (22, 26, 198, 116), 'gill', ENAMEL)
    p.words('until you are\ncalled forward', (26, 124, 194, 180), 'gillr', ENAMEL)
    p.d.line([(60, 194), (160, 194)], fill=ENAMEL, width=2)
    p.words('If nobody is waiting,\nplease wait anyway.\nIt is a system.', (24, 202, 196, 276), 'italic', (240, 214, 180))


@picture('pr_slots', 512, 190)
def _(p):
    """The plate over the three slots."""
    p.cloudy((176, 136, 66), .22, 8)
    p.border(6, (96, 66, 26), 3)
    for i, (a, b) in enumerate((('KINGSMERE', 'and Netherfold'), ('ANYWHERE ELSE', 'the world is also available'), ('NOT SURE', 'we will read it and decide'))):
        x = 14+i*164
        p.words(a, (x+6, 18, x+150, 58), 'gill', (48, 26, 10))
        p.words(b, (x+4, 146, x+152, 170), 'italic', (70, 42, 18))
    p.fade(.03, .2, 2)


@picture('pr_hours', 240, 330)
def _(p):
    enamel(p, OXBLOOD, (222, 190, 120), 6, 5)
    p.words('KINGSMERE\nPOST OFFICE', (24, 20, 216, 90), 'bodoni', (238, 214, 150))
    p.words('1886', (40, 94, 200, 114), 'caps', (238, 214, 150))
    p.words('Monday to Friday  9 till 5.30\nSaturday  9 till 12.30\nSunday  no', (22, 126, 218, 194), 'garamond', ENAMEL)
    p.d.line([(40, 204), (200, 204)], fill=(222, 190, 120), width=2)
    p.words('Last collection 5.15\nSaturday 12.30', (24, 212, 216, 256), 'garamond', ENAMEL)
    p.words('The postman has seen you running.\nHe is counting to ten.', (20, 266, 220, 304), 'italic', (238, 214, 180))


@picture('pr_rates', 300, 420)
def _(p):
    p.cloudy((246, 240, 220), .08, 3)
    p.border(5, OXBLOOD, 3)
    p.words('POSTAGE', (30, 16, 270, 58), 'bodoni', OXBLOOD)
    p.words('from 8 July 1996, until we think of something', (24, 60, 276, 78), 'italic', INK)
    rows = [('Letter, first class', '26p'), ('  it gets there', ''), ('Letter, second class', '20p'), ('  it gets there', ''), ('Card to anywhere in Europe', '26p'), ('Card to anywhere at all', '37p'),
            ('Parcel to 1 kg', '2.70'), ('Parcel to 2 kg', '3.35'), ('Parcel to 10 kg', '6.70'), ('Parcel over 25 kg', 'no')]
    y = 88
    for a, b in rows:
        p.words(a, (26, y, 226, y+22), 'garamond' if b else 'italic', INK if b else (120, 100, 80), 19, 'left')
        p.words(b, (226, y, 274, y+22), 'garamond', OXBLOOD, 19, 'right')
        if b:
            p.d.line([(26, y+25), (274, y+25)], fill=(206, 190, 160), width=1)
        y += 27 if b else 24
    p.words('A stamp stuck on upside down is still a stamp.', (24, 372, 276, 396), 'italic', INK)
    p.fade(.08, .08, 4)


def poster(name, back, ink, big, small, art, w=300, h=440, face='gill', words=(12, 312, 288, 396)):
    @picture(name, w, h)
    def _(p):
        p.cloudy(back, .10, len(big))
        art(p)
        p.words(big, words, face, ink)
        p.words(small, (18, h-40, w-18, h-12), 'gillr', ink)
        p.fade(.07, .08, len(small))


def _write(p):
    """A table by a window, a lamp, a letter begun."""
    d = p.d
    d.rectangle([0, 0, 300, 230], fill=(28, 44, 80))
    d.rectangle([44, 30, 256, 206], fill=(70, 104, 150))
    d.polygon([(44, 206), (44, 160), (110, 126), (170, 150), (256, 112), (256, 206)], fill=(44, 70, 104))
    d.ellipse([190, 48, 222, 80], fill=(250, 236, 190))
    for x in (44, 150, 256):
        d.rectangle([x-4, 26, x+4, 210], fill=(236, 226, 200))
    d.rectangle([40, 114, 260, 121], fill=(236, 226, 200))
    d.rectangle([0, 230, 300, 312], fill=(150, 86, 44))
    d.polygon([(112, 300), (196, 292), (214, 246), (134, 252)], fill=(250, 246, 230))
    for i in range(4):
        d.line([(136+i*-5+4, 260+i*9), (196-i*4-(30 if i == 3 else 0), 256+i*9)], fill=(60, 80, 140), width=2)
    d.polygon([(204, 262), (262, 214), (268, 220), (210, 268)], fill=(30, 26, 26))
    d.polygon([(40, 232), (84, 232), (74, 196), (50, 196)], fill=(222, 80, 40))
    d.rectangle([58, 232, 66, 284], fill=(40, 30, 26))


def _wrap(p):
    """A parcel, falling, with faith."""
    d = p.d
    q = Image.new('RGBA', (170, 130), (0, 0, 0, 0))
    e = ImageDraw.Draw(q)
    e.rectangle([5, 5, 165, 125], fill=(176, 124, 72), outline=(90, 56, 30), width=3)
    e.rectangle([80, 5, 90, 125], fill=(236, 226, 196))
    e.rectangle([5, 60, 165, 70], fill=(236, 226, 196))
    e.rectangle([104, 84, 156, 114], fill=(250, 246, 230))
    e.text((12, 12), 'FRAGILE', fill=(180, 30, 30))
    q = q.rotate(24, expand=True, resample=Image.BICUBIC)
    p.im.paste(q, (52, 46), q)
    p.take(p.im)
    d = p.d
    for x, y0, y1 in ((60, 12, 52), (104, 4, 40), (150, 8, 42), (200, 14, 60), (242, 30, 84)):
        d.line([(x, y0), (x, y1)], fill=(250, 246, 230), width=4)
    d.rectangle([0, 268, 300, 276], fill=(60, 30, 24))


def _late(p):
    d = p.d
    d.ellipse([60, 26, 240, 206], fill=(250, 246, 230), outline=(30, 26, 26), width=8)
    for i in range(12):
        a = math.tau*i/12
        d.line([(150+70*math.sin(a), 116-70*math.cos(a)), (150+80*math.sin(a), 116-80*math.cos(a))], fill=(30, 26, 26), width=5)
    for a, l, w in ((157.5, 46, 9), (90, 68, 6)):
        t = math.radians(a)
        d.line([(150, 116), (150+l*math.sin(t), 116-l*math.cos(t))], fill=(176, 28, 30), width=w)
    k = (30, 26, 26)
    for q, w in (([(148, 244), (128, 276)], 17), ([(128, 276), (152, 290), (142, 308)], 10), ([(128, 276), (108, 290), (84, 288)], 10), ([(146, 248), (168, 262), (186, 250)], 8),
                 ([(146, 248), (118, 250), (106, 266)], 8)):
        d.line(q, fill=k, width=w, joint='curve')
    d.ellipse([144, 222, 164, 242], fill=k)
    d.rectangle([178, 236, 204, 252], fill=(250, 246, 230))
    for i in range(3):
        d.line([(60, 262+i*12), (86-i*6, 262+i*12)], fill=k, width=3)


poster('pr_poster0', (236, 214, 160), (40, 26, 20), 'WRITE TO\nSOMEBODY', 'The shock will do them good.', _write)
poster('pr_poster1', (44, 92, 96), (250, 246, 230), 'WRAP IT AS IF WE\nWERE GOING TO DROP IT', 'We are.', _wrap, face='slab', words=(14, 286, 286, 392))
poster('pr_poster2', (226, 170, 70), (30, 26, 26), 'THE LAST POST\nIS AT 5.15', 'It has been at 5.15 since 1931.', _late)


@picture('pr_compet', 260, 360)
def _(p):
    """The one Lara can answer."""
    p.cloudy((250, 246, 232), .05, 8)
    p.border(6, NAVY, 3)
    p.words('DESIGN A STAMP', (18, 14, 242, 52), 'bodoni', NAVY)
    stamp_(p, 84, 60, 176, 188, (150, 40, 40), '26')
    p.words('The Postmaster invites the public\nto do better than this.', (18, 196, 242, 236), 'garamond', INK)
    p.words('20 dots by 28, one colour.\nBoards and pencils on the desk.\nValid for postage from this office.', (18, 240, 242, 292), 'garamond', INK)
    p.words('Judged by the Postmaster.\nThe gull is by the Postmaster.', (18, 298, 242, 340), 'italic', RED)


@picture('pr_notes', 512, 320)
def _(p):
    """The board everybody reads while he waits."""
    p.cloudy((150, 112, 70), .3, 11)
    r = Random(5)
    for x0, y0, x1, y1, back, head, body, face in (
            (14, 14, 160, 126, (250, 246, 230), 'LOST', 'One glove, left,\nposted by mistake.\nAsk at 2.', 'type'),
            (176, 10, 336, 104, (240, 220, 120), 'STRING', 'is no longer supplied.\nThe public had begun\nto depend on it.', 'type'),
            (352, 18, 498, 138, (214, 228, 238), 'PASSPORTS', 'Photographs must not\nbe smiling, hopeful, or\nof somebody else.', 'type'),
            (18, 142, 176, 300, (250, 246, 230), 'POSTCODES', 'Mr Pinder of Alder Road\nhas learnt his.\nIt is not difficult.\nMr Pinder is ninety-one.', 'garamond'),
            (190, 118, 338, 226, (244, 214, 206), 'VAN FOR SALE', 'Red. Knows the way.\nAsk in the yard.', 'print'),
            (352, 152, 500, 304, (250, 246, 230), 'WE CANNOT ACCEPT', 'live eels (again)\nanything ticking\nchange of address\nfor other people', 'type'),
            (196, 240, 330, 306, (222, 240, 214), 'BAND PRACTICE', 'Thursday. Horns: the yard.', 'print')):
        q = Image.new('RGBA', (x1-x0, y1-y0), (0, 0, 0, 0))
        from room_paint import Pen
        s = Pen(x1-x0, y1-y0, back)
        s.words(head, (6, 5, s.w-6, 25), 'gill', INK)
        s.words(body, (6, 27, s.w-6, s.h-5), face, (50, 44, 40), 17)
        q.paste(s.im, (0, 0))
        q = q.rotate(r.uniform(-2.6, 2.6), expand=True, resample=Image.BICUBIC)
        p.im.paste(q, (x0, y0), q)
        p.take(p.im)
        p.d.ellipse([(x0+x1)/2-4, y0+2, (x0+x1)/2+4, y0+10], fill=r.choice(((190, 30, 30), (30, 70, 160), (240, 200, 60))))


@picture('pr_forms', 256, 170)
def _(p):
    """What lies in the racks: three forms, all of them the wrong one."""
    p.cloudy((90, 60, 40), .2, 2)
    for i, (c, t, s) in enumerate((((236, 214, 214), 'P 47', 'Application\nfor a form'), ((214, 230, 214), 'P 47a', 'Regret at\nform P 47'), ((240, 232, 196), 'P 210', 'Redirection of\nyour whole life'))):
        x = 6+i*83
        p.d.rectangle([x, 6, x+78, 164], fill=c)
        p.words(t, (x+6, 12, x+72, 38), 'gill', INK)
        p.words(s, (x+5, 42, x+73, 84), 'garamond', INK)
        for k in range(6):
            p.d.line([(x+8, 98+k*11), (x+70, 98+k*11)], fill=(120, 110, 100), width=1)


@picture('pr_blot', 200, 130)
def _(p):
    p.cloudy((206, 120, 128), .1, 7)
    r = Random(2)
    q = Image.new('L', (200, 130), 0)
    d = ImageDraw.Draw(q)
    for i in range(16):
        x, y = r.uniform(8, 150), r.uniform(8, 120)
        d.line([(x+j*7, y+r.uniform(-3, 3)) for j in range(r.randrange(3, 9))], fill=r.randrange(60, 170), width=1)
    for _ in range(4):
        x, y, e = r.uniform(20, 180), r.uniform(20, 110), r.uniform(3, 9)
        d.ellipse([x-e, y-e, x+e, y+e], fill=170)
    p.im.paste((50, 40, 110), (0, 0), q.filter(ImageFilter.GaussianBlur(.7)))
    p.take(p.im)


@picture('pr_cards', 384, 280)
def _(p):
    """A rack of view cards: three views, all the Kingsmere there is."""
    for i in range(2):
        for j in range(3):
            card_art(p, j, (4+j*127, 4+i*139, 4+j*127+120, 4+i*139+132))


def card_art(p, which, box):
    """The three views, drawn into a box of any size; the game holds them large (raw pictures)."""
    x0, y0, x1, y1 = box
    w, h = x1-x0, y1-y0
    q = Image.new('RGB', (600, 420))
    d = ImageDraw.Draw(q)
    r = Random(which+3)
    if which == 0:                                            # the lighthouse on the headland
        for y in range(420):
            d.line([(0, y), (600, y)], fill=mixc((58, 110, 160), (246, 214, 160), min(1, y/290)))
        d.rectangle([0, 270, 600, 420], fill=(36, 92, 118))
        for i in range(60):
            x, y = r.uniform(0, 600), 276+i*2.3
            d.line([(x, y), (x+r.uniform(20, 90), y)], fill=(92, 148, 160), width=2)
        d.polygon([(600, 420), (600, 250), (520, 232), (400, 236), (330, 262), (290, 310), (300, 350), (250, 420)], fill=(222, 214, 190))
        d.polygon([(600, 260), (600, 236), (520, 220), (400, 224), (324, 254), (330, 268), (410, 244), (520, 242)], fill=(92, 132, 70))
        d.polygon([(424, 230), (476, 230), (466, 92), (434, 92)], fill=(248, 244, 232))
        for a, b in ((196, 166), (134, 108)):
            k0, k1 = (230-a)/138*10, (230-b)/138*10
            d.polygon([(424+k0, a), (476-k0, a), (476-k1, b), (424+k1, b)], fill=(190, 40, 36))
        d.rectangle([426, 84, 474, 92], fill=(40, 40, 46))
        d.rectangle([438, 60, 462, 84], fill=(252, 232, 150))
        d.polygon([(432, 60), (468, 60), (450, 42)], fill=(40, 40, 46))
        for x, y, s in ((120, 90, 16), (170, 116, 11), (90, 130, 9), (250, 70, 12)):
            d.arc([x-s, y-s*.6, x, y+s*.6], 200, 350, fill=(250, 250, 246), width=3)
            d.arc([x, y-s*.6, x+s, y+s*.6], 190, 340, fill=(250, 250, 246), width=3)
        words = 'KINGSMERE   the light'
    elif which == 1:                                          # the Minster in the evening, from the bridge
        for y in range(420):
            d.line([(0, y), (600, y)], fill=mixc((74, 60, 110), (250, 176, 110), min(1, y/300)))
        d.ellipse([90, 196, 158, 264], fill=(255, 226, 160))
        c = (52, 42, 66)
        d.rectangle([180, 214, 470, 330], fill=c)
        d.polygon([(180, 214), (470, 214), (450, 168), (200, 168)], fill=(40, 34, 56))
        for x in (200, 428):
            d.rectangle([x, 96, x+44, 330], fill=c)
            for q_ in range(4):
                d.polygon([(x+q_*13, 96), (x+q_*13+6, 74), (x+q_*13+12, 96)], fill=c)
        d.rectangle([300, 118, 352, 214], fill=c)
        d.polygon([(296, 118), (356, 118), (326, 26)], fill=c)
        for x in range(260, 420, 28):
            d.rectangle([x, 240, x+10, 292], fill=(255, 206, 120))
            d.ellipse([x, 232, x+10, 248], fill=(255, 206, 120))
        x = 0
        while x < 600:
            t, l = r.uniform(24, 62), r.uniform(26, 54)
            d.polygon([(x, 344), (x, 344-t), (x+l/2, 344-t-l*.45), (x+l, 344-t), (x+l, 344)], fill=(34, 28, 46))
            if r.random() < .6:
                d.rectangle([x+l*.4, 344-t*.6, x+l*.4+6, 344-t*.6+8], fill=(255, 206, 120))
            x += l
        d.rectangle([0, 344, 600, 420], fill=(70, 62, 98))
        for i in range(44):
            x, y = r.uniform(0, 600), r.uniform(348, 418)
            d.line([(x, y), (x+r.uniform(10, 60), y)], fill=(210, 150, 116), width=2)
        words = 'KINGSMERE   the Minster, waiting'
    else:                                                     # the pier in the rain
        for y in range(420):
            d.line([(0, y), (600, y)], fill=mixc((104, 118, 128), (178, 184, 180), min(1, y/260)))
        d.rectangle([0, 262, 600, 420], fill=(84, 104, 106))
        for i in range(12):
            x = 40+i*50
            d.line([(x, 232), (x-6, 330-i*4)], fill=(44, 50, 56), width=5)
            d.line([(x, 232), (x+22, 326-i*4)], fill=(44, 50, 56), width=3)
        d.rectangle([20, 220, 600, 234], fill=(60, 66, 70))
        d.rectangle([380, 150, 560, 220], fill=(214, 206, 184))
        d.pieslice([392, 92, 548, 208], 180, 360, fill=(70, 110, 104))
        d.line([(470, 92), (470, 62)], fill=(70, 110, 104), width=4)
        for x in range(392, 552, 26):
            d.rectangle([x, 170, x+13, 212], fill=(255, 220, 150))
        for x in range(30, 380, 28):
            d.line([(x, 220), (x, 200)], fill=(60, 66, 70), width=2)
        d.line([(20, 200), (380, 200)], fill=(60, 66, 70), width=3)
        d.polygon([(196, 172), (252, 172), (224, 146)], fill=(200, 40, 40))         # one umbrella, one person
        d.line([(224, 172), (224, 214)], fill=(40, 36, 36), width=3)
        d.polygon([(214, 220), (218, 182), (232, 182), (236, 220)], fill=(40, 40, 60))
        for _ in range(420):
            x, y = r.uniform(-20, 600), r.uniform(-20, 420)
            d.line([(x, y), (x-7, y+26)], fill=(206, 214, 216), width=1)
        words = 'KINGSMERE   in season'
    q = q.resize((int(w), int(h)), Image.LANCZOS)
    p.im.paste(q, (int(x0), int(y0)))
    p.take(p.im)
    if w > 300:
        p.d.rectangle([0, h-46, w, h], fill=(250, 246, 232))
        p.words(words, (16, h-42, w-16, h-6), 'gill', (40, 34, 30), 26)
    p.d.rectangle([x0, y0, x1-1, y1-1], outline=(250, 246, 232), width=max(2, int(w/50)))


for _i in range(3):
    def _card(p, i=_i):
        card_art(p, i, (0, 0, 600, 420))
    picture(f'pr_card{_i}', 600, 420)(_card)


@picture('pr_dial', 220, 220)
def _(p):
    """The parcel scale, to twenty-five kilogrammes."""
    p.cloudy((246, 242, 226), .06, 6)
    c = 110
    p.d.ellipse([4, 4, 216, 216], outline=INK, width=3)
    for i in range(101):
        a = math.radians(-150+300*i/100)
        r0 = 86 if i % 4 == 0 else 93
        p.d.line([(c+r0*math.sin(a), c-r0*math.cos(a)), (c+100*math.sin(a), c-100*math.cos(a))], fill=INK, width=2 if i % 4 == 0 else 1)
        if i % 20 == 0:
            p.words(str(i//4), (c+70*math.sin(a)-14, c-70*math.cos(a)-10, c+70*math.sin(a)+14, c-70*math.cos(a)+10), 'gill', INK, 19)
    p.words('KINGSMERE P.O.', (66, 70, 154, 82), 'gill', OXBLOOD)
    p.words('kg', (94, 132, 126, 150), 'gill', INK)
    p.words('No thumbs.', (86, 151, 134, 163), 'italic', RED)


@picture('pr_vend', 150, 330)
def _(p):
    """Stamps for whoever comes at night."""
    enamel(p, RED, (240, 220, 160), 7, 6)
    p.words('STAMPS', (16, 18, 134, 52), 'gill', ENAMEL)
    p.d.rectangle([24, 62, 126, 176], fill=(246, 240, 220))
    stamp_(p, 48, 72, 102, 146, (30, 80, 120), '26')
    p.words('4 for £1\nand a sigh', (28, 148, 122, 174), 'gillr', INK)
    p.d.ellipse([52, 194, 98, 240], fill=(190, 186, 176), outline=(60, 50, 44), width=3)
    p.d.rectangle([72, 204, 78, 230], fill=(24, 20, 18))
    p.d.rectangle([34, 266, 116, 302], fill=(20, 16, 16), outline=(200, 196, 186), width=3)


@picture('pr_parcel_label', 120, 80)
def _(p):
    p.cloudy((250, 246, 230), .05, 3)
    p.words('Miss A. Thwaite\nThe Lodge\nUpper Barrow', (8, 6, 100, 60), 'hand', (30, 40, 110), 17, 'left')
    stamp_(p, 92, 6, 114, 36, (150, 40, 40), '26')
    p.d.rectangle([0, 66, 120, 74], fill=RED)


@picture('pr_brass', 128, 32)
def _(p):
    p.cloudy((196, 154, 76), .2, 9)
    p.words('PULL', (30, 4, 98, 28), 'gill', (70, 42, 16))


@picture('pr_mosaic', 420, 420)
def _(p):
    """Inside the door: a gull with a letter, in small stones, 1886."""
    c = 210
    big = Image.new('RGB', (420, 420), (196, 188, 168))
    d = ImageDraw.Draw(big)
    d.ellipse([6, 6, 414, 414], fill=(92, 28, 28))
    d.ellipse([24, 24, 396, 396], fill=(222, 214, 192))
    d.ellipse([70, 70, 350, 350], fill=(38, 66, 74))
    from room_paint import font
    for i, ch in enumerate('KINGSMERE . 1886 . '):
        a = math.tau*i/19-math.pi/2-.05
        q = Image.new('L', (56, 56), 0)
        ImageDraw.Draw(q).text((28, 28), ch, font=font('gill', 44), fill=255, anchor='mm')
        q = q.rotate(-math.degrees(a)-90, resample=Image.BICUBIC)
        big.paste((66, 18, 18), (int(c+162*math.cos(a)-28), int(c+162*math.sin(a)-28)), q)
    gull(d, 196, 214, 190, (240, 234, 214), (38, 66, 74))
    d.polygon([(262, 210), (326, 196), (334, 236), (270, 250)], fill=(250, 246, 232))
    d.line([(262, 210), (302, 228), (326, 196)], fill=(150, 60, 50), width=4)
    a = np.asarray(big, np.float32)
    g = np.random.default_rng(3)
    s = 4
    n = 420//s
    b = a.reshape(n, s, n, s, 3).mean((1, 3))*g.uniform(.84, 1.12, (n, n, 1))
    a = np.repeat(np.repeat(b, s, 0), s, 1)
    y, x = np.mgrid[0:420, 0:420]
    a = np.where(((x % s == 0) | (y % s == 0))[..., None], a*.70, a)
    p.take(arr(a))


def dial(name, words, back=(246, 242, 226), roman=True):
    @picture(name, 256, 256)
    def _(p):
        p.cloudy(back, .06, 6)
        c = 128
        p.d.ellipse([3, 3, 253, 253], outline=INK, width=3)
        for i in range(60):
            a = math.tau*i/60
            r0 = 108 if i % 5 else 100
            p.d.line([(c+r0*math.sin(a), c-r0*math.cos(a)), (c+117*math.sin(a), c-117*math.cos(a))], fill=INK, width=2 if i % 5 else 6)
        for i, t in enumerate(('XII', 'I', 'II', 'III', 'IIII', 'V', 'VI', 'VII', 'VIII', 'IX', 'X', 'XI') if roman else [str(q or 12) for q in range(12)]):
            a = math.tau*i/12
            x, y = c+80*math.sin(a), c-80*math.cos(a)
            p.words(t, (x-21, y-14, x+21, y+14), 'roman' if roman else 'gill', INK, 25)
        p.words(words, (84, 146, 172, 160), 'gillr', (90, 70, 50))


dial('pr_dialface', 'KINGSMERE P.O.')


@picture('pr_led', 160, 64)
def _(p):
    p.d.rectangle([0, 0, 160, 64], fill=(16, 12, 12))
    p.words('POSITION', (8, 6, 100, 24), 'gill', (120, 110, 100))
    p.words('PLEASE', (8, 40, 100, 58), 'gill', (120, 110, 100))


@picture('pr_mat', 260, 130)
def _(p):
    """Coir, with the last of its greeting."""
    p.cloudy((118, 88, 54), .35, 6)
    p.words('FEET', (30, 26, 230, 104), 'gill', (60, 40, 26))
    a = np.asarray(p.im, np.float32)
    g = np.random.default_rng(4)
    p.take(arr(a*g.uniform(.72, 1.2, (130, 260, 1))))


@picture('pr_dates', 120, 60)
def _(p):
    p.cloudy((60, 40, 30), .2, 3)
    p.words('KINGSMERE P.O.', (6, 4, 114, 20), 'gill', (232, 196, 120))
    p.words('mind the pad', (10, 34, 110, 54), 'italic', (232, 196, 120))


# ==================================================================================================== the booking hall
BLUE, HONEY, SMRED = (28, 48, 86), (214, 158, 84), (150, 40, 34)


@tile('bh_tiles')
def _(n):
    """Geometric tiles of 1869: red, buff, black and a little blue, eight-pointed stars; a path worn from the door to the tickets."""
    k = 4
    s = n*k//2
    im = Image.new('RGB', (n*k, n*k), (206, 176, 126))
    d = ImageDraw.Draw(im)
    red, buff, black, blue, cream = (142, 62, 42), (206, 176, 126), (44, 36, 36), (58, 78, 104), (226, 212, 180)
    for i in range(2):
        for j in range(2):
            x, y = j*s, i*s
            c = s/2
            d.rectangle([x, y, x+s, y+s], fill=buff)
            for q in range(4):                                # corners: a quarter of a black square with a red rim
                cx, cy = x+(q & 1)*s, y+(q >> 1)*s
                e = s*.21
                d.polygon([(cx-e, cy), (cx, cy-e), (cx+e, cy), (cx, cy+e)], fill=red)
                e = s*.12
                d.polygon([(cx-e, cy), (cx, cy-e), (cx+e, cy), (cx, cy+e)], fill=black)
            pts = []
            for q in range(16):
                r = s*(.40 if q % 2 == 0 else .245)
                a = math.tau*q/16
                pts.append((x+c+r*math.cos(a), y+c+r*math.sin(a)))
            d.polygon(pts, fill=red)
            for q in range(0, 16, 2):                         # the points: two halves, as if cut
                a = math.tau*q/16
                t = (x+c+s*.40*math.cos(a), y+c+s*.40*math.sin(a))
                b = math.tau*(q+1)/16
                u = (x+c+s*.245*math.cos(b), y+c+s*.245*math.sin(b))
                d.polygon([(x+c, y+c), t, u], fill=mixc(red, (0, 0, 0), .25))
            r = s*.205
            d.polygon([(x+c+r*math.cos(math.tau*(q+.5)/8), y+c+r*math.sin(math.tau*(q+.5)/8)) for q in range(8)], fill=cream)
            r = s*.13
            d.polygon([(x+c+r*math.cos(math.tau*(q+.5)/8), y+c+r*math.sin(math.tau*(q+.5)/8)) for q in range(8)], fill=blue if (i+j) % 2 else black)
            for q in range(4):                                # small blue lozenges along the sides
                cx, cy = x+(c, s, c, 0)[q], y+(0, c, s, c)[q]
                e, f = s*.13, s*.055
                w, h = (e, f) if q % 2 == 0 else (f, e)
                d.polygon([(cx-w, cy), (cx, cy-h), (cx+w, cy), (cx, cy+h)], fill=black)
            for q in range(1, 4):
                d.line([(x, y+s*q/4), (x+s, y+s*q/4)], fill=(120, 100, 76), width=2)
                d.line([(x+s*q/4, y), (x+s*q/4, y+s)], fill=(120, 100, 76), width=2)
            d.rectangle([x, y, x+s, y+s], outline=(96, 80, 62), width=3)
    im = im.resize((n, n), Image.LANCZOS)
    g = np.random.default_rng(14)
    a = np.asarray(im, np.float32)*(.80+.34*periodic(n, g, 5)[..., None])
    return arr(a+g.normal(0, 2.4, a.shape))


@tile('bh_brick')
def _(n):
    return glazed_bricks(n, 11, (230, 216, 178), 16, .035, (196, 178, 140))


@tile('bh_rack')
def _(n):
    """The clerk's wall: a rack of card tickets, each stack in its own chute, a colour for every wrong class."""
    p = Image.new('RGB', (n, n), (58, 38, 26))
    d = ImageDraw.Draw(p)
    r = Random(17)
    cols, rows = 16, 8
    w, h = n/cols, n/rows
    for j in range(rows):
        for i in range(cols):
            x, y = i*w, j*h
            d.rectangle([x+3, y+5, x+w-3, y+h-7], fill=(24, 16, 12))
            c = r.choice(((226, 206, 160), (206, 120, 90), (120, 160, 130), (236, 230, 214), (226, 206, 160), (110, 140, 180), (230, 190, 90)))
            t = r.uniform(.15, .75)
            y0 = y+h-8-t*(h-16)
            d.rectangle([x+5, y0, x+w-5, y+h-8], fill=mixc(c, (0, 0, 0), .15))
            yy = y0
            while yy < y+h-9:
                d.line([(x+5, yy), (x+w-5, yy)], fill=mixc(c, (0, 0, 0), .4), width=1)
                yy += 3
            d.rectangle([x+5, y+h-22, x+w-5, y+h-8], fill=c)
            d.line([(x+8, y+h-17), (x+w-8, y+h-17)], fill=(50, 40, 36), width=1)
            d.line([(x+8, y+h-13), (x+w-11, y+h-13)], fill=(50, 40, 36), width=1)
    return p


@picture('bh_map', 960, 560)
def _(p):
    """The company's map in tiles, 1904: everywhere the South Mere went, meant to go, or was asked to leave."""
    sea, land, line = (150, 184, 188), (236, 226, 190), (150, 34, 30)
    p.d.rectangle([0, 0, 960, 560], fill=(112, 40, 30))
    p.d.rectangle([12, 12, 948, 548], fill=(222, 186, 110))
    p.d.rectangle([22, 22, 938, 538], fill=sea)
    coast = [(22, 22), (700, 22), (722, 70), (690, 120), (712, 176), (764, 214), (742, 262), (690, 284), (668, 330), (700, 372), (676, 420), (590, 446), (520, 430), (440, 462), (350, 446), (270, 478), (180, 462), (90, 486), (22, 470)]
    p.d.polygon(coast, fill=land)
    for q in range(1, 4):
        c = [(x+q*7*(1 if x > 22 else 0), y+q*6*(1 if y > 22 else 0)) for x, y in coast]
        p.d.line(c, fill=mixc(sea, (60, 100, 120), .22/q), width=3, joint='curve')
    p.d.line([(560, 22), (540, 90), (580, 160), (612, 220), (640, 258), (690, 284)], fill=sea, width=9, joint='curve')
    r = Random(3)
    for x, y in ((130, 120), (170, 150), (210, 118), (90, 160), (330, 86), (370, 110)):      # hills
        for q in range(7):
            a = math.pi*(q+1)/8
            p.d.line([(x+10*math.cos(a), y-6*math.sin(a)), (x+24*math.cos(a), y-16*math.sin(a))], fill=(150, 130, 90), width=2)
    p.words('THE SEA', (770, 330, 924, 372), 'bodoni', (40, 80, 100))
    p.words('no service', (780, 372, 914, 396), 'italic', (40, 80, 100))
    st = {'KINGSMERE\nCENTRAL': (618, 300), 'Marsh End': (470, 210), 'Shipley Halt': (380, 268), 'Westborough': (560, 392), 'St Orrin': (510, 292), 'Upper Barrow': (230, 200), 'Netherfold': (410, 372), 'Coldharbour': (700, 140)}
    k = st['KINGSMERE\nCENTRAL']
    def track(pts, dash=False):
        if dash:
            for a, b in zip(pts[:-1], pts[1:]):
                m = max(2, int(math.dist(a, b)/14))
                for i in range(0, m, 2):
                    p.d.line([(a[0]+(b[0]-a[0])*i/m, a[1]+(b[1]-a[1])*i/m), (a[0]+(b[0]-a[0])*(i+1)/m, a[1]+(b[1]-a[1])*(i+1)/m)], fill=line, width=5)
            return
        p.d.line(pts, fill=(250, 244, 226), width=13, joint='curve')
        p.d.line(pts, fill=line, width=7, joint='curve')
    track([k, st['St Orrin'], st['Marsh End'], (400, 130), (330, 60), (300, 22)])
    track([st['Marsh End'], st['Shipley Halt'], st['Upper Barrow'], (120, 230), (22, 240)])
    track([k, st['Westborough'], st['Netherfold'], (270, 400), (120, 420), (22, 410)])
    track([k, (668, 220), st['Coldharbour']])
    track([st['Coldharbour'], (780, 100), (880, 90)], True)
    p.words('proposed 1869', (782, 60, 930, 84), 'italic', line)
    for n, (x, y) in st.items():
        big = '\n' in n
        e = 11 if big else 7
        p.d.ellipse([x-e, y-e, x+e, y+e], fill=(250, 246, 230), outline=(40, 30, 26), width=4)
        if big:
            p.words(n, (x+18, y-30, x+220, y+28), 'gill', (40, 30, 26), 24, 'left')
        else:
            at = {'Coldharbour': (-152, -13, -14, 10), 'Marsh End': (16, -14, 150, 10), 'Upper Barrow': (-70, -36, 80, -12)}.get(n, (-76, 12, 84, 36))
            p.words(n, (x+at[0], y+at[1], x+at[2], y+at[3]), 'gill', (40, 30, 26), 20, 'left' if n == 'Marsh End' else 'right' if n == 'Coldharbour' else 'centre')
    p.words('to LONDON\n(by arrangement)', (160, 30, 292, 76), 'gill', (40, 30, 26), 18)
    p.words('THE SOUTH MERE RAILWAY\nand its CONNECTIONS', (60, 262, 300, 326), 'bodoni', (112, 40, 30))
    p.words('1904', (150, 330, 210, 352), 'bodoni', (112, 40, 30))
    x, y = 830, 470                                           # a compass that has been corrected
    for q in range(8):
        a = math.tau*q/8
        l = 38 if q % 2 == 0 else 20
        p.d.polygon([(x+l*math.sin(a), y-l*math.cos(a)), (x+7*math.sin(a+.6), y-7*math.cos(a+.6)), (x+7*math.sin(a-.6), y-7*math.cos(a-.6))], fill=(112, 40, 30) if q % 2 == 0 else (222, 186, 110))
    p.words('N', (820, 404, 840, 430), 'bodoni', (112, 40, 30))
    a = np.asarray(p.im, np.float32)                          # tiles, 40 dots each, joints and a few that came from another map
    g = np.random.default_rng(5)
    s = 40
    b = a*np.repeat(np.repeat(g.uniform(.93, 1.05, (14, 24, 1)), s, 0), s, 1)
    yy, xx = np.mgrid[0:560, 0:960]
    b = np.where(((xx % s < 1) | (yy % s < 1))[..., None], b*.55, b)
    p.take(arr(b))


@picture('bh_tickets', 512, 72)
def _(p):
    p.cloudy(BLUE, .15, 2)
    p.border(4, HONEY, 2)
    p.words('TICKETS', (112, 10, 400, 60), 'bodoni', (240, 200, 116), shade=(8, 14, 30))
    for x in (56, 456):
        p.words('SMR', (x-34, 24, x+34, 48), 'caps', (240, 200, 116))


for _n, _a, _b in (('bh_w1', 'LOCAL', 'and the coast, weather permitting'), ('bh_w2', 'LONDON', 'and anywhere else, on request'), ('bh_w3', 'SEASONS', 'four of them; ask for yours')):
    desk_sign(_n, _a, _b, BLUE, ENAMEL)


@picture('bh_beyond', 270, 356)
def _(p):
    """What is behind the arch: two platforms under a roof of iron and glass, and the end of somebody's train."""
    d, sky = p.d, (206, 220, 222)
    for y in range(356):
        d.line([(0, y), (270, y)], fill=mixc((176, 194, 200), (226, 232, 226), min(1, y/210)))
    far = (135, 232)                                          # everything runs there
    for i in range(7):                                        # ribs of the roof, one behind the other
        t = 1-.72*i/6
        w, h = 150*t, 190*t
        d.arc([far[0]-w, far[1]-h-10*t, far[0]+w, far[1]+h], 180, 360, fill=mixc((58, 72, 76), sky, .15+.6*i/6), width=max(1, int(7*t)))
    for x in (-150, -96, -44, 0, 44, 96, 150):               # purlins
        d.line([(far[0]+x*1.05, 40+abs(x)*.62), (far[0]+x*.28, far[1]-52+abs(x)*.16)], fill=(118, 134, 138), width=2)
    d.polygon([(0, 356), (0, 300), (far[0]-10, far[1]+6), (far[0]-2, far[1]+6), (92, 356)], fill=(150, 142, 128))      # platform 1
    d.line([(92, 356), (far[0]-2, far[1]+6)], fill=(236, 232, 214), width=4)
    d.polygon([(92, 356), (far[0]-2, far[1]+6), (far[0]+3, far[1]+6), (160, 356)], fill=(66, 62, 58))                  # the track
    d.polygon([(160, 356), (far[0]+3, far[1]+6), (far[0]+12, far[1]+6), (270, 300), (270, 356)], fill=(158, 150, 134))  # platform 2
    d.line([(160, 356), (far[0]+3, far[1]+6)], fill=(236, 232, 214), width=3)
    d.polygon([(270, 142), (270, 296), (far[0]+16, far[1]+8), (far[0]+16, far[1]-16)], fill=(112, 40, 36))              # the train at it
    d.polygon([(270, 172), (270, 222), (far[0]+16, far[1]+0), (far[0]+16, far[1]-9)], fill=(232, 216, 176))
    for i in range(6):
        a, b = .04+.16*i, .04+.16*i+.10
        q = lambda t: 270-(270-far[0]-16)*t
        top, low = (lambda t: 178+(far[1]-8-178)*t), (lambda t: 212+(far[1]-2-212)*t)
        d.polygon([(q(a), top(a)), (q(b), top(b)), (q(b), low(b)), (q(a), low(a))], fill=(70, 78, 82))
    for i, x in enumerate((26, 62, 86, 102, 112)):            # lamps along platform 1
        t = 1-i*.2
        d.line([(x, 304-i*16), (x, 304-i*16-86*t)], fill=(48, 66, 60), width=max(1, int(4*t)))
        d.ellipse([x-6*t, 304-i*16-98*t, x+6*t, 304-i*16-86*t], fill=(255, 244, 206))
    p.im.paste(p.im.filter(ImageFilter.GaussianBlur(1.6)))


@picture('bh_flaptop', 860, 66)
def _(p):
    p.cloudy((22, 22, 24), .2, 4)
    p.words('DEPARTURES', (16, 6, 330, 60), 'gill', (250, 206, 70), align='left')
    for t, x in (('PLATFORM', 500), ('REMARKS', 684)):
        p.words(t, (x, 38, 860, 62), 'gillr', ENAMEL, 20, 'left')


@picture('bh_flap0', 408, 125)
def _(p):
    """How the board looks from the street, where nobody can read it; inside the game turns the leaves."""
    p.d.rectangle([0, 0, 408, 125], fill=(10, 10, 12))
    for r, (a, b, c, d) in enumerate((('09.12', 'SHIPLEY HALT', '1', 'ON TIME'), ('10.14', 'LONDON', '2', 'NEARLY'), ('11.12', 'MARSH END', '1', 'ON TIME'), ('12.15', 'COLDHARBOUR', '2', 'ON TIME'), ('13.12', 'ST ORRIN', '1', 'SHEEP'))):
        for i in range(34):
            p.d.rectangle([i*12+1, r*25+2, i*12+10, r*25+22], fill=(30, 30, 33))
        for t, x, f in ((a, 0, (255, 206, 74)), (b, 7, (244, 242, 232)), (c, 22, (244, 242, 232)), (d, 27, (250, 214, 150))):
            for i, ch in enumerate(t):
                p.words(ch, ((x+i)*12-1, r*25+3, (x+i)*12+13, r*25+22), 'plain', f, 17)


@picture('bh_fares', 280, 400)
def _(p):
    p.cloudy((246, 240, 220), .08, 5)
    p.border(5, BLUE, 3)
    p.words('ORDINARY FARES', (20, 14, 260, 50), 'bodoni', BLUE)
    p.words('single and return, in pounds', (20, 52, 260, 70), 'italic', INK)
    rows = [('St Orrin', '1.20', '1.90'), ('Marsh End', '1.80', '2.90'), ('Shipley Halt', '2.10', '3.40'), ('Netherfold', '2.40', '3.90'), ('Westborough', '1.60', '2.60'), ('Coldharbour', '3.20', '5.10'), ('Upper Barrow', '3.60', '5.80'),
            ('London', '14.50', '24.00')]
    for i, (a, b, c) in enumerate(rows):
        y = 82+i*28
        p.words(a, (22, y, 150, y+22), 'garamond', INK, 19, 'left')
        p.words(b, (150, y, 200, y+22), 'garamond', SMRED, 19, 'right')
        p.words(c, (208, y, 258, y+22), 'garamond', SMRED, 19, 'right')
        p.d.line([(22, y+25), (258, y+25)], fill=(206, 190, 160), width=1)
    p.words('Dogs travel at half fare.\nHalf dogs do not travel.', (24, 316, 256, 356), 'italic', INK)
    p.words('Return halves are valid until used\nor regretted.', (24, 360, 256, 390), 'gillr', INK)
    p.fade(.08, .08, 4)


@picture('bh_lockers', 420, 560)
def _(p):
    """Three across, four down: grey enamel, orange keys, one that will not say what is in it."""
    r = Random(8)
    p.cloudy((96, 104, 108), .15, 3)
    w, h = 140, 140
    for i in range(4):
        for j in range(3):
            x, y = j*w, i*h
            c = mixc((150, 162, 164), (176, 186, 184), r.random())
            p.d.rounded_rectangle([x+4, y+4, x+w-4, y+h-4], 4, fill=mixc(c, (0, 0, 0), .3))
            p.d.rounded_rectangle([x+5, y+5, x+w-7, y+h-7], 4, fill=c)
            p.d.line([(x+8, y+8), (x+w-11, y+8)], fill=mixc(c, (255, 255, 255), .5), width=2)
            for q in range(4):
                p.d.line([(x+26, y+104+q*7), (x+88, y+104+q*7)], fill=mixc(c, (0, 0, 0), .35), width=3)
            p.words(str(1+i*3+j), (x+14, y+16, x+74, y+60), 'gill', (40, 48, 54), 36, 'left')
            p.d.rounded_rectangle([x+98, y+34, x+126, y+88], 4, fill=(60, 64, 68))
            p.d.ellipse([x+106, y+42, x+118, y+54], fill=(200, 196, 180))
            if r.random() < .6:
                p.d.rounded_rectangle([x+105, y+56, x+120, y+84], 4, fill=(226, 110, 30))
            else:
                p.words('IN\nUSE', (x+99, y+58, x+125, y+84), 'gill', (240, 90, 70), 12)
    p.fade(.02, .14, 3)


@picture('bh_luggage', 460, 78)
def _(p):
    enamel(p, BLUE, ENAMEL, 5)
    p.words('LEFT LUGGAGE', (24, 10, 436, 48), 'gill', ENAMEL)
    p.words('and luggage that was merely left', (24, 50, 436, 68), 'gillr', ENAMEL)


def mug_(d, x, y, s, kind):
    """A passport face: four people who did not hear the whirr."""
    skin, hair, coat = (((226, 180, 150), (60, 40, 30), (40, 60, 90)), ((150, 100, 70), (20, 18, 18), (150, 50, 50)), ((236, 196, 170), (190, 170, 150), (60, 80, 60)), ((206, 160, 120), (120, 60, 30), (90, 60, 110)))[kind % 4]
    d.rectangle([x, y, x+s, y+s*1.2], fill=(206, 214, 216))
    d.pieslice([x+s*.06, y+s*.82, x+s*.94, y+s*1.7], 180, 360, fill=coat)
    d.rectangle([x+s*.40, y+s*.66, x+s*.60, y+s*.90], fill=mixc(skin, (0, 0, 0), .12))
    if kind % 2:
        d.ellipse([x+s*.20, y+s*.10, x+s*.80, y+s*.98], fill=hair)
    d.ellipse([x+s*.26, y+s*.20, x+s*.74, y+s*.80], fill=skin)
    d.pieslice([x+s*.24, y+s*.12, x+s*.76, y+s*.62], 180, 360, fill=hair)


@picture('bh_booth', 420, 300)
def _(p):
    p.cloudy((236, 226, 196), .06, 7)
    p.d.rectangle([0, 0, 420, 62], fill=(206, 60, 36))
    p.words('PHOTOGRAPHS', (16, 8, 404, 54), 'gill', (250, 244, 224))
    p.words('4 poses\n£2.50\n4 minutes', (20, 80, 170, 180), 'gill', INK, align='left')
    p.words('Adjust the stool.\nLook at the light.\nYou will not be told\nwhen it begins.', (20, 192, 190, 272), 'gillr', INK, align='left')
    for i in range(4):
        x, y = 214+(i % 2)*98, 78+(i//2)*106
        mug_(p.d, x, y, 82, i)
    p.d.rectangle([0, 288, 420, 300], fill=(206, 60, 36))


@picture('bh_weigh', 180, 260)
def _(p):
    enamel(p, (24, 74, 58), (232, 196, 110), 3, 4)
    p.words('YOUR\nWEIGHT', (24, 18, 156, 92), 'bodoni', (240, 206, 120))
    p.words('and fortune', (30, 94, 150, 116), 'italic', ENAMEL)
    p.d.ellipse([52, 124, 128, 200], fill=(246, 240, 222), outline=(232, 196, 110), width=4)
    p.d.line([(90, 162), (112, 142)], fill=SMRED, width=4)
    p.words('20p', (74, 172, 106, 192), 'gill', INK)
    p.words('Truth extra.', (30, 212, 150, 238), 'italic', (240, 206, 120))


@picture('bh_tt', 220, 320)
def _(p):
    p.cloudy((248, 244, 228), .05, 2)
    p.words('TRAINS', (14, 8, 206, 38), 'gill', BLUE)
    p.words('Mondays to Saturdays, except when not', (14, 40, 206, 54), 'gillr', INK)
    r = Random(3)
    for i in range(18):
        y = 62+i*14
        if i % 2:
            p.d.rectangle([10, y, 210, y+13], fill=(230, 226, 206))
        p.d.line([(14, y+7), (14+r.uniform(38, 62), y+7)], fill=(60, 54, 50), width=2)
        for q in range(6):
            if r.random() < .85:
                p.d.line([(88+q*20, y+7), (102+q*20, y+7)], fill=(60, 54, 50), width=2)
    p.border(3, BLUE, 2)


@picture('bh_notice', 300, 220)
def _(p):
    p.cloudy((250, 246, 230), .05, 6)
    p.border(5, SMRED, 3)
    p.words('SOUTH MERE RAILWAY', (18, 14, 282, 46), 'gill', SMRED)
    p.words('From 1 April this railway\nbelongs to somebody else.', (22, 54, 278, 104), 'garamond', INK)
    p.words('The trains have not been told.', (22, 110, 278, 134), 'italic', INK)
    p.words('Complaints about the old company may be\naddressed to the new one, and vice versa.', (22, 146, 278, 180), 'gillr', INK)
    p.words('By order', (180, 188, 278, 206), 'hand', (30, 40, 110))


@picture('bh_totrains', 420, 84)
def _(p):
    enamel(p, BLUE, ENAMEL, 8)
    p.words('TO THE TRAINS', (24, 8, 330, 48), 'gill', ENAMEL)
    p.words('ticket first, then next door and up', (24, 52, 330, 70), 'gillr', ENAMEL)
    p.d.polygon([(342, 36), (374, 36), (374, 22), (402, 42), (374, 62), (374, 48), (342, 48)], fill=ENAMEL)


def _marsh(p):
    d = p.d
    for y in range(312):
        d.line([(0, y), (300, y)], fill=mixc((250, 214, 150), (226, 150, 110), min(1, y/200)))
    d.ellipse([190, 60, 250, 120], fill=(250, 240, 214))
    d.rectangle([0, 190, 300, 312], fill=(70, 104, 96))
    r = Random(4)
    for i in range(9):
        y = 198+i*12
        d.polygon([(r.uniform(-40, 200), y), (r.uniform(120, 340), y-3), (r.uniform(120, 340), y+5), (r.uniform(-40, 200), y+6)], fill=(240, 190, 140))
    for i in range(46):
        x, y = r.uniform(0, 300), r.uniform(220, 316)
        d.line([(x, y), (x+r.uniform(-6, 6), y-r.uniform(20, 54))], fill=(34, 60, 54), width=3)
    d.polygon([(96, 262), (112, 262), (114, 292), (134, 294), (134, 304), (96, 304)], fill=(190, 40, 36))    # one boot, by itself
    d.polygon([(110, 150), (150, 136), (146, 152), (190, 144), (150, 162), (128, 160)], fill=(40, 40, 46))


def _halt(p):
    d = p.d
    for y in range(312):
        d.line([(0, y), (300, y)], fill=mixc((120, 170, 200), (214, 226, 214), min(1, y/220)))
    d.polygon([(0, 220), (80, 176), (170, 200), (300, 150), (300, 312), (0, 312)], fill=(120, 160, 90))
    d.polygon([(0, 256), (300, 236), (300, 312), (0, 312)], fill=(214, 196, 150))
    d.line([(0, 290), (300, 268)], fill=(70, 60, 56), width=5)
    d.line([(0, 306), (300, 284)], fill=(70, 60, 56), width=5)
    d.rectangle([64, 190, 70, 262], fill=(250, 246, 230))
    d.rectangle([40, 176, 158, 200], fill=(28, 48, 86))
    p.words('SHIPLEY HALT', (44, 179, 154, 197), 'gill', ENAMEL)
    d.rectangle([128, 190, 134, 256], fill=(250, 246, 230))
    d.rounded_rectangle([190, 206, 236, 234], 12, fill=(250, 246, 236))                        # who is waiting is a sheep
    d.ellipse([228, 200, 250, 220], fill=(50, 44, 44))
    for x in (198, 206, 222, 230):
        d.line([(x, 232), (x, 248)], fill=(50, 44, 44), width=4)


def _coastline(p):
    d = p.d
    d.rectangle([0, 0, 300, 312], fill=(246, 226, 176))
    d.ellipse([40, 30, 120, 110], fill=(230, 110, 50))
    d.rectangle([0, 170, 300, 312], fill=(30, 100, 120))
    for i in range(8):
        d.arc([-40+i*50, 176+(i % 3)*30, 40+i*50, 206+(i % 3)*30], 200, 340, fill=(180, 220, 214), width=3)
    d.polygon([(300, 312), (300, 120), (236, 128), (196, 160), (176, 210), (190, 260), (150, 312)], fill=(236, 226, 200))
    d.polygon([(300, 130), (300, 104), (232, 112), (190, 150), (200, 160), (240, 134)], fill=(96, 140, 74))
    d.line([(300, 118), (238, 124), (204, 150)], fill=(60, 50, 46), width=4)
    for i in range(3):
        x, y = 270-i*24, 108+i*2+(i == 2)*6
        d.rounded_rectangle([x-11, y-9, x+11, y+6], 3, fill=(150, 40, 34))
        d.rectangle([x-8, y-6, x+8, y-1], fill=(250, 236, 190))


poster('bh_poster0', (240, 226, 190), (120, 34, 30), 'MARSH END', 'Bring boots. Bring two.', _marsh, face='bodoni', words=(14, 318, 286, 396))
poster('bh_poster1', (240, 226, 190), (28, 48, 86), 'SHIPLEY HALT', 'It stops if you wave.', _halt, face='bodoni', words=(14, 318, 286, 396))
poster('bh_poster2', (240, 226, 190), (30, 90, 90), 'THE COAST LINE', 'Sit on the left. Come back on the right.', _coastline, face='bodoni', words=(14, 318, 286, 396))
dial('bh_dial', 'SOUTH MERE RLY')


@picture('bh_labels', 200, 120)
def _(p):
    for i, (c, t) in enumerate((((236, 214, 160), 'LONDON'), ((190, 60, 50), 'FRAGILE'), ((120, 160, 150), 'GRAND HOTEL\nKINGSMERE'), ((240, 236, 220), 'NOT WANTED\nON VOYAGE'))):
        x, y = (i % 2)*100, (i//2)*60
        p.d.rectangle([x+2, y+2, x+97, y+57], fill=c)
        p.words(t, (x+7, y+8, x+92, y+50), 'gill', INK if i != 1 else ENAMEL)


# ==================================================================================================== the Refreshment Room
@tile('rf_lino')
def _(n):
    """Red and cream, laid in 1955, walked grey in front of the counter."""
    g = np.random.default_rng(8)
    a = np.zeros((n, n, 3), np.float32)
    s = n//4
    for i in range(4):
        for j in range(4):
            c = (150, 52, 42) if (i+j) % 2 else (222, 206, 170)
            a[i*s:(i+1)*s, j*s:(j+1)*s] = np.array(c, np.float32)*g.uniform(.92, 1.05)
    m = periodic(n, g, 7, 5)
    a = a*(.84+.24*m[..., None])
    y, x = np.mgrid[0:n, 0:n]
    a = np.where(((x % s < 2) | (y % s < 2))[..., None], a*.6, a)
    r = np.random.default_rng(2)
    for _ in range(900):                                      # flecks, as lino has them
        i, j = r.integers(0, n, 2)
        a[i, j:(j+int(r.integers(2, 9)))] *= r.uniform(.8, 1.18)
    return arr(a)


@picture('rf_name', 860, 92)
def _(p):
    p.cloudy((126, 168, 176), .10, 3)
    p.border(5, (246, 238, 214), 2)
    p.words('REFRESHMENT ROOM', (60, 12, 800, 80), 'bodoni', (252, 246, 226), shade=(50, 80, 90))


@picture('rf_menu', 460, 340)
def _(p):
    """White letters pressed into black felt; there were never enough of the letter E."""
    p.cloudy((26, 26, 28), .15, 2)
    p.border(4, (190, 186, 176), 5)
    left = [('TEA', '45'), ('TEA, HOT', '50'), ('COFFEE', '60'), ('COFFEE, REAL', 'NO'), ('SOUP (ASK)', '95'), ('SOUP (KNOW)', '95')]
    right = [('SANDWICH, CH3ESE', '1.10'), ('  OF TODAY', '1.45'), ('SAUSAGE ROLL', '80'), ('ROCK CAKE', '40'), ('  WITH TEETH', '40'), ('BANANA', '30')]
    for x, rows in ((26, left), (238, right)):
        for i, (a, b) in enumerate(rows):
            y = 26+i*39
            p.words(a, (x, y, x+150, y+26), 'narrow', (244, 242, 234), 21, 'left')
            p.words(b, (x+150, y, x+194, y+26), 'narrow', (244, 242, 234), 21, 'right')
    p.words('PL3ASE HAV3 TH3 RIGHT MON3Y. IT HAS B33N A LONG DAY SINC3 1961.', (26, 274, 434, 312), 'narrow', (244, 206, 120))


@picture('rf_dome', 110, 60)
def _(p):
    p.cloudy((250, 246, 230), .05, 3)
    p.words('CHEESE', (6, 4, 104, 28), 'gill', INK)
    p.words('mature', (20, 30, 90, 50), 'italic', SMRED)


@picture('rf_wait', 320, 200)
def _(p):
    p.cloudy((250, 246, 230), .05, 4)
    p.border(5, (70, 110, 120), 3)
    p.words('PATRONS ARE REMINDED', (16, 14, 304, 44), 'gill', (40, 80, 92))
    p.words('that trains do not wait.', (20, 54, 300, 84), 'garamond', INK)
    p.words('The tea does.', (20, 90, 300, 124), 'garamond', INK)
    p.words('Cups are not to be taken on trains.\nTrains are not to be taken for granted.', (18, 140, 302, 180), 'italic', (90, 70, 60))


@picture('rf_1911', 360, 240)
def _(p):
    """The 8.02, leaving on time: therefore blurred."""
    q = Image.new('RGB', (360, 240), (190, 176, 146))
    d = ImageDraw.Draw(q)
    d.rectangle([0, 150, 360, 240], fill=(116, 102, 80))
    d.polygon([(0, 30), (150, 78), (150, 150), (0, 170)], fill=(130, 116, 92))
    for i in range(5):
        d.polygon([(i*30, 40+i*9), (i*30+8, 42+i*9), (i*30+8, 166-i*3), (i*30, 168-i*3)], fill=(84, 74, 58))
    t = Image.new('RGB', (360, 240), (0, 0, 0))
    m = Image.new('L', (360, 240), 0)
    e, f = ImageDraw.Draw(t), ImageDraw.Draw(m)
    for z in (e, f):
        c = (50, 42, 34) if z is e else 255
        z.rectangle([90, 100, 330, 158], fill=c)
        z.rectangle([286, 70, 304, 104], fill=c)
        z.ellipse([240, 60, 330, 90], fill=(222, 214, 196) if z is e else 170)
        for x in range(100, 330, 36):
            z.ellipse([x, 144, x+26, 172], fill=c)
    m = m.resize((360//9, 240)).resize((360, 240), Image.BICUBIC)
    t = t.resize((360//9, 240)).resize((360, 240), Image.BICUBIC)
    q.paste(t, (0, 0), m)
    d = ImageDraw.Draw(q)
    for x, h in ((40, 62), (62, 70), (196, 66)):              # those who stayed are sharp
        d.ellipse([x-6, 176-h, x+6, 188-h], fill=(60, 48, 38))
        d.polygon([(x-10, 216), (x-9, 190-h+4), (x+9, 190-h+4), (x+10, 216)], fill=(48, 38, 30))
    p.take(q)
    p.d.rectangle([0, 214, 360, 240], fill=(226, 214, 186))
    p.words('THE 8.02 DEPARTING ON TIME, 1911', (10, 217, 350, 237), 'garamond', INK)
    p.fade(.12, .12, 3)


@picture('rf_biscuit', 120, 48)
def _(p):
    p.cloudy((190, 40, 44), .1, 3)
    p.words("Tolliver's", (6, 3, 114, 30), 'script', (250, 232, 180))
    p.words('two fingers, plain', (10, 30, 110, 44), 'gillr', (250, 232, 180))


@picture('rf_ice', 200, 300)
def _(p):
    p.cloudy((250, 246, 226), .05, 3)
    p.words('ICES', (20, 10, 180, 64), 'fat', (206, 60, 90))
    for i, (c, t) in enumerate((((206, 150, 110), 'choc, 45p'), ((236, 120, 140), 'strawberry, 40p'), ((250, 214, 110), 'the yellow one, 35p'))):
        y = 74+i*70
        p.d.rounded_rectangle([24, y, 64, y+52], 12, fill=c)
        p.d.rectangle([40, y+50, 48, y+66], fill=(226, 196, 140))
        p.words(t, (76, y+8, 190, y+44), 'gill', INK, 18, 'left')


assert flags and relief and cloud
