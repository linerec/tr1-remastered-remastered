"""What is painted, printed and woven in the Sovereign cinema, 1936. Own inventions, the films as well. See room_paint.py."""
import math
from random import Random

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from room_paint import arr, mixc, periodic, picture, relief, tile

CREAM, RED, GOLD, INK, NIGHT = (244, 232, 200), (150, 34, 36), (222, 178, 92), (30, 24, 24), (20, 26, 48)


# ==================================================================================================== floors, walls
@tile('sv_carpet')
def _(n):
    """Fans like shells, plum and gold; the pattern was chosen to hide ice cream, and has."""
    q = n*2
    im = Image.new('RGB', (q, q), (88, 22, 34))
    d = ImageDraw.Draw(im)
    s = q//4
    for j in range(-1, 10):
        for i in range(-1, 6):
            x, y = i*s+(s//2 if j % 2 else 0), j*s//2
            for r, c in ((.50, (62, 14, 26)), (.45, (190, 138, 66)), (.42, (112, 28, 40)), (.31, (190, 138, 66)), (.285, (34, 62, 70)), (.17, (214, 168, 90)), (.13, (112, 28, 40))):
                d.pieslice([x+s/2-r*s, y+s/2-r*s, x+s/2+r*s, y+s/2+r*s], 180, 360, fill=c)
    a = np.asarray(im.resize((n, n), Image.LANCZOS), np.float32)
    g = np.random.default_rng(36)
    return arr(a*(.82+.28*periodic(n, g, 5)[..., None])*(.90+.20*g.random((n, n, 1))))


@tile('sv_terrazzo')
def _(n):
    """Black and cream chips, brass between the fields."""
    g = np.random.default_rng(37)
    a = np.tile(np.array([214, 202, 176], np.float32), (n, n, 1))*(.9+.16*periodic(n, g, 4)[..., None])
    im = arr(a)
    d = ImageDraw.Draw(im)
    r = Random(5)
    for _ in range(2600):
        x, y, s = r.randrange(n), r.randrange(n), r.uniform(1.2, 4.2)
        c = r.choice([(66, 60, 58), (150, 58, 46), (236, 228, 208), (120, 112, 100), (186, 150, 98)])
        for ox in (-n, 0, n):
            for oy in (-n, 0, n):
                if -9 < x+ox < n+9 and -9 < y+oy < n+9:
                    d.polygon([(x+ox+s*math.cos(t+r.random()), y+oy+s*math.sin(t+r.random())) for t in (0, 1.3, 2.6, 3.9, 5.2)], fill=c)
    for v in (0, n//2):
        d.line([(v, 0), (v, n)], fill=(196, 152, 80), width=4)
        d.line([(0, v), (n, v)], fill=(196, 152, 80), width=4)
    return im


@tile('sv_fabric')
def _(n):
    """The walls of the hall: pleated cloth that swallows an echo and two cigarettes."""
    x = np.arange(n)/n
    fold = .5+.5*np.sin(x*math.tau*8)
    g = np.random.default_rng(38)
    return arr(np.array([150, 96, 70], np.float32)*(.42+.62*fold)[None, :, None]*(.86+.24*periodic(n, g, 5)[..., None]))


@tile('sv_ribs')
def _(n):
    """Fibrous plaster in waves, gilt once."""
    y = np.arange(n)/n
    h = np.tile(np.sin(y*math.tau*6)[:, None], (1, n)).astype(np.float32)*3
    g = np.random.default_rng(39)
    return arr(np.array([224, 190, 134], np.float32)*(1+relief(h, .05)[..., None])*(.84+.26*periodic(n, g, 4)[..., None]))


# ==================================================================================================== posters: next week, last week, never
def _night(p, top, low, stars=0, seed=1):
    w, h = p.w, p.h
    y = np.linspace(0, 1, h)[:, None, None]
    p.take(arr(np.tile(np.array(top, np.float32)*(1-y)+np.array(low, np.float32)*y, (1, w, 1))))
    r = Random(seed)
    for _ in range(stars):
        p.d.point((r.randrange(w), r.randrange(int(h*.5))), fill=(240, 236, 210))


@picture('sv_mat', 360, 160)
def _(p):
    """The mat inside the doors, 1936, worn where everybody puts his left foot."""
    p.cloudy((96, 34, 34), .22, 21)
    for i, c in ((8, (206, 176, 112)), (13, (64, 24, 26))):
        p.d.rectangle([i, i, 359-i, 159-i], outline=c, width=3)
    p.words('THE SOVEREIGN', (34, 34, 326, 92), 'bodoni', (222, 194, 132))
    p.words('mind the step, it is not in the film', (34, 98, 326, 128), 'garamond', (206, 176, 112))


@picture('sv_tram', 224, 336)
def _(p):
    """LAST TRAM TO MARSH END: now showing."""
    _night(p, (14, 20, 44), (70, 86, 120), 60, 3)
    d = p.d
    d.ellipse([136, 40, 196, 100], fill=(246, 238, 206))
    for i in range(5):                                       # the way of the moon over the water
        d.line([(166-10-i*4+(i % 3)*9, 214+i*5), (166+10+i*5-(i % 2)*8, 214+i*5)], fill=(210, 212, 200), width=2)
    d.rectangle([0, 206, 224, 210], fill=(18, 26, 46))
    d.polygon([(28, 128), (152, 112), (156, 214), (30, 222)], fill=(136, 30, 34))        # the tram, on the sea
    d.polygon([(28, 128), (152, 112), (150, 104), (32, 118)], fill=(236, 226, 196))
    for i in range(4):
        x = 40+i*27
        d.polygon([(x, 140-i*3), (x+20, 137-i*3), (x+20, 172-i*2), (x, 175-i*2)], fill=(255, 226, 140))
    d.ellipse([98, 144, 110, 158], fill=(40, 30, 40))        # and one passenger
    d.polygon([(94, 146), (114, 143), (108, 138), (99, 139)], fill=(40, 30, 40))
    d.line([(90, 108), (112, 74)], fill=(24, 26, 34), width=3)
    p.words('LAST TRAM\nTO MARSH END', (10, 226, 214, 284), 'poster', (250, 232, 180), shade=(20, 10, 10))
    p.words('It goes further than the timetable.', (12, 284, 212, 304), 'italic', CREAM)
    p.words('A SOVEREIGN PICTURE', (40, 310, 184, 326), 'gill', GOLD)
    p.fade(.08, .10, 2)


@picture('sv_fog', 224, 336)
def _(p):
    _night(p, (120, 126, 128), (196, 190, 172))
    d = p.d
    for i, (x, s) in enumerate(((112, 1.), (168, .55), (52, .42))):
        c = (52+i*34, 54+i*32, 58+i*30)
        d.polygon([(x-26*s, 250), (x-20*s, 150*(1-s)+150*s*.86), (x+20*s, 150*(1-s)+150*s*.86), (x+26*s, 250)], fill=c)
        d.ellipse([x-12*s, 104+60*(1-s), x+12*s, 104+60*(1-s)+30*s], fill=c)
        d.rectangle([x-20*s, 108+60*(1-s), x+20*s, 111+60*(1-s)], fill=c)
        d.rectangle([x-12*s, 92+66*(1-s), x+12*s, 110+60*(1-s)], fill=c)
    p.take(p.im.filter(ImageFilter.GaussianBlur(2.2)))
    p.words('FOG OVER\nFERRY ROAD', (14, 14, 210, 84), 'poster', (132, 26, 30))
    p.words('He knew too little.', (24, 262, 200, 284), 'italic', INK)
    p.words('NEXT WEEK', (50, 296, 174, 322), 'gill', RED)
    p.fade(.10, .10, 4)


@picture('sv_hat', 224, 336)
def _(p):
    _night(p, (238, 206, 120), (222, 120, 70))
    d = p.d
    d.polygon([(94, 300), (102, 120), (126, 120), (134, 300)], fill=(244, 238, 222))
    for i in range(3):
        d.polygon([(101-i*1.6, 150+i*48), (127+i*1.6, 150+i*48), (128+i*2, 172+i*48), (100-i*2, 172+i*48)], fill=(170, 40, 40))
    d.polygon([(60, 122), (168, 122), (156, 112), (72, 112)], fill=(44, 40, 52))        # the lighthouse has it on
    d.pieslice([78, 66, 150, 156], 180, 360, fill=(44, 40, 52))
    d.rectangle([78, 100, 150, 108], fill=(200, 60, 50))
    p.words("A HAT FOR\nKINGSMERE LIGHT", (12, 10, 212, 62), 'poster', (60, 30, 40))
    p.words('A comedy, mostly at night', (24, 306, 200, 326), 'italic', INK)
    p.fade(.10, .10, 6)


@picture('sv_cod', 224, 336)
def _(p):
    _night(p, (24, 74, 88), (10, 30, 48))
    d = p.d
    d.polygon([(28, 178), (72, 140), (150, 138), (176, 166), (204, 140), (200, 212), (176, 188), (148, 214), (72, 214)], fill=(184, 190, 176))
    d.ellipse([52, 162, 66, 176], fill=(250, 246, 226))
    d.ellipse([56, 165, 64, 173], fill=(16, 18, 20))
    d.arc([34, 170, 66, 198], 20, 80, fill=(90, 60, 60), width=3)
    for i in range(3):
        d.ellipse([20-i*3, 146-i*17, 30-i*2, 156-i*17], outline=(196, 226, 226), width=2)
    p.words('A COD FOR\nNETHERFOLD', (14, 16, 210, 92), 'poster', (250, 220, 130))
    p.words('Bring the children.\nBring lemon.', (30, 238, 194, 280), 'italic', CREAM)
    p.words('EVERY DECEMBER SINCE 1951', (24, 300, 200, 320), 'gill', GOLD)
    p.fade(.08, .12, 8)


# ==================================================================================================== boards
@picture('sv_times', 256, 176)
def _(p):
    p.cloudy((28, 26, 32), .2, 3)
    p.border(5, GOLD, 3)
    p.words('LAST TRAM TO MARSH END', (20, 14, 236, 52), 'poster', (250, 236, 200))
    p.words('2.15   5.30   8.15', (30, 58, 226, 88), 'gill', GOLD)
    p.words('Stalls £2.80    Circle: pigeons\nThe organ rises at eight, if asked nicely.\nPatrons are reminded that the villain can hear them.', (16, 98, 240, 162), 'gillr', CREAM)


@picture('sv_sweets', 256, 128)
def _(p):
    p.cloudy((150, 34, 36), .14, 4)
    p.border(4, GOLD, 2)
    p.words('ICES  SWEETS  POPCORN', (14, 12, 242, 46), 'gill', (252, 240, 210))
    for i, (a, b) in enumerate((('Tub, with a wooden spoon', '90p'), ('Popcorn, sweet', '£1.20'), ('Popcorn, regretted', '£1.20'), ('Toffees, loud', '70p'))):
        y = 52+i*17
        p.words(a, (20, y, 180, y+14), 'gillr', CREAM, 14, 'left')
        p.words(b, (184, y, 236, y+14), 'gill', GOLD, 14, 'right')


def _plate(name, w, h, words, face='caps'):
    @picture(name, w, h)
    def _(p):
        p.cloudy((36, 32, 38), .16, len(words))
        p.border(3, GOLD, 2)
        p.words(words, (10, 6, w-10, h-6), face, GOLD)


_plate('sv_stalls', 160, 44, 'STALLS')
_plate('sv_circle', 192, 64, 'CIRCLE\nclosed for the pigeons')
_plate('sv_office', 224, 48, 'BOX OFFICE')
_plate('sv_quiet', 200, 56, 'Kindly remove hats\nand opinions', 'italic')


@picture('sv_clear', 224, 100)
def _(p):
    """On the back of the box office, for whoever goes home."""
    p.cloudy((36, 32, 38), .16, 9)
    p.border(4, GOLD, 2)
    p.words('THANK YOU', (14, 10, 210, 44), 'poster', (250, 236, 200))
    p.words('It is still raining, or it was.', (14, 50, 210, 86), 'italic', GOLD)


@picture('sv_clock', 160, 160)
def _(p):
    p.d.rectangle([0, 0, 160, 160], fill=(214, 184, 132))
    p.d.ellipse([3, 3, 157, 157], fill=(30, 28, 34), outline=GOLD, width=4)
    for i in range(12):
        t = math.tau*i/12
        a, b = (56, 72) if i % 3 == 0 else (64, 72)
        p.d.line([(80+a*math.sin(t), 80-a*math.cos(t)), (80+b*math.sin(t), 80-b*math.cos(t))], fill=GOLD, width=5 if i % 3 == 0 else 3)


@picture('sv_popcorn', 128, 128)
def _(p):
    """A heap of it, seen from above."""
    p.d.rectangle([0, 0, 128, 128], fill=(214, 170, 90))
    r = Random(7)
    for _ in range(620):
        x, y, s = r.uniform(0, 128), r.uniform(0, 128), r.uniform(3, 6.5)
        c = r.choice([(252, 244, 214), (246, 228, 176), (238, 206, 132)])
        for _ in range(3):
            a, b = x+r.uniform(-s, s)*.7, y+r.uniform(-s, s)*.7
            p.d.ellipse([a-s*.7, b-s*.7, a+s*.7, b+s*.7], fill=mixc(c, (120, 80, 30), r.uniform(0, .18)))
