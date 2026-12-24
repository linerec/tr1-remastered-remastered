"""Pictures for the harbour and the great buildings, drawn here: ship's plating, weatherboards, mud, nets, church glass.

Each returns what textures.py wants: colour with the share that takes paint (or the cut-out), and normal, roughness, occlusion.
"""
import math

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

N = 1024


def _noise(seed, cells, octaves=3):
    """Cloudy and seamless, 0..1."""
    out, w = np.zeros((N, N), np.float32), 0.
    for o in range(octaves):
        c = 2 << int(math.log2(cells)-.5) << o              # a power of two, so that it closes
        a = np.random.default_rng(seed+o).random((c, c)).astype(np.float32)
        a = np.pad(a, 2, 'wrap')
        k = N//c
        im = np.asarray(Image.fromarray(a).resize(((c+4)*k, (c+4)*k), 3))[2*k:2*k+N, 2*k:2*k+N]
        out += im*.5**o
        w += .5**o
    return np.clip(out/w, 0, 1)


def _shape(high, strength, rough, ao=None):
    dx = (np.roll(high, -1, 1)-np.roll(high, 1, 1))*strength
    dy = (np.roll(high, -1, 0)-np.roll(high, 1, 0))*strength
    l = np.sqrt(dx*dx+dy*dy+1)
    return np.dstack([.5-dx/l*.5, .5-dy/l*.5, np.broadcast_to(rough, high.shape), np.ones_like(high) if ao is None else ao]).astype(np.float32)


def _runs(mask, length, seed):
    """Stains that hang down from where they start."""
    out = np.zeros_like(mask)
    v = mask*(np.random.default_rng(seed).random((1, N))**3)
    for _ in range(2):
        carry = np.zeros(N, np.float32)
        for y in range(N):
            carry = np.maximum(carry*(1-1/length), v[y])
            out[y] = np.maximum(out[y], carry)
    return out


def plating():
    """Six metres of a ship's side: welded plates a little dished between the frames, rust along the seams."""
    y, x = np.mgrid[0:N, 0:N].astype(np.float32)/N
    rows, cols = 4, 2
    row = np.floor(y*rows)
    u, v = (x*cols+row*.5) % 1, (y*rows) % 1
    seam = np.minimum(np.minimum(u, 1-u)/cols, np.minimum(v, 1-v)/rows)
    weld = np.exp(-(seam/.0022)**2)
    frame = np.abs(((x*10) % 1)-.5)*2
    dish = .5*frame**3+.35*_noise(3, 8)
    high = dish*.9+weld*.5
    grime = _noise(9, 4, 5)
    spots = np.clip((_noise(21, 16, 4)-.66)*7, 0, 1)
    rust = np.clip(_runs((weld > .5).astype(np.float32)*(_noise(5, 32, 1) > .74), 110, 2)*1.2+_runs(spots, 60, 4)*.9+weld*np.clip(grime-.45, 0, 1)*2., 0, 1)
    rust *= .35+.65*grime
    c = (.80+.16*grime)[..., None]*np.array([1, 1, 1.])
    brown = np.array([.36, .17, .075])*(.6+.7*_noise(33, 64, 2))[..., None]
    c = c*(1-rust[..., None])+brown*rust[..., None]
    return np.dstack([c, 1-rust]).astype(np.float32), _shape(high, 1.6, .34+.10*grime+.45*rust)


def boards():
    """Weatherboards, 1.6 m of them: each laps over the one below."""
    y, x = np.mgrid[0:N, 0:N].astype(np.float32)/N
    rows = 9
    v, row = (y*rows) % 1, np.floor(y*rows).astype(int)
    rng = np.random.default_rng(4)
    tone = rng.uniform(.82, 1.02, rows)[row]
    joint = rng.random(rows)[row]
    gap = np.abs(((x-joint+.5) % 1)-.5) < .0016
    grain = np.asarray(Image.fromarray(rng.random((N, 16)).astype(np.float32)).resize((N, N), 3))
    lap = np.exp(-((1-v)/.05)**2)
    high = v*.8+grain*.05-gap*.5
    worn = np.clip((_noise(8, 6, 5)-.70)*5, 0, 1)*(.25+.5*(v > .8))
    c = tone*(.88+.12*grain)*(1-.55*lap)*(1-.6*gap)
    wood = np.array([.46, .40, .33])*(.7+.5*grain)[..., None]
    c = c[..., None]*(1-worn[..., None])*np.array([1, 1, .985])+wood*worn[..., None]
    ao = 1-.55*lap-.3*gap
    return np.dstack([c, 1-worn]).astype(np.float32), _shape(high, 5., .62+.25*worn, np.clip(ao, 0, 1))


def mud():
    """Seven metres of foreshore: ripples, runnels, water left standing."""
    y, x = np.mgrid[0:N, 0:N].astype(np.float32)/N
    big, small = _noise(3, 4, 4), _noise(14, 32, 3)
    ripple = .5+.5*np.sin((y*34+1.3*np.sin(x*2*math.pi)+big*4)*2*math.pi*.5)
    high = big*1.4+ripple*.10*(big > .4)+small*.18
    pool = np.clip((.43-big)*16, 0, 1)
    high = high*(1-pool)+.52*pool
    c = np.array([.235, .20, .155])*(.62+.5*big+.22*small)[..., None]
    weed = np.clip((_noise(41, 24, 4)-.70)*9, 0, 1)*(1-pool)
    c = c*(1-weed[..., None])+np.array([.10, .125, .04])*weed[..., None]
    c = c*(1-.35*pool[..., None])
    return np.dstack([np.sqrt(np.clip(c, 0, 1)), np.ones((N, N))]).astype(np.float32), _shape(high, 9., .55-.47*pool+.2*weed)


def net():
    im = Image.new('L', (N*2, N*2), 0)
    d = ImageDraw.Draw(im)
    n = 22
    for i in range(-n, n*2):
        a = i*2*N/n
        d.line([(a, 0), (a+2*N, 2*N)], fill=255, width=9)
        d.line([(a, 2*N), (a+2*N, 0)], fill=255, width=9)
    a = np.asarray(im.resize((N, N), 1), np.float32)/255
    c = np.array([.24, .42, .36])*(.7+.6*_noise(2, 8, 4))[..., None]
    return np.dstack([c, a]).astype(np.float32), _shape(a, 1., .85)


def stained():
    """Eight metres square of leaded glass: medallions on a trellis, in the four or five colours the old glaziers had."""
    k = 2
    size = N*k
    im = Image.new('RGB', (size, size), (10, 10, 12))
    d = ImageDraw.Draw(im)
    rng = np.random.default_rng(1190)
    ruby, blue, sky, gold, green, white, plum = (168, 14, 22), (18, 36, 150), (60, 120, 200), (238, 170, 30), (20, 110, 54), (226, 226, 206), (92, 22, 104)

    def tone(c):
        return tuple(int(max(0, min(255, v*rng.uniform(.62, 1.16)))) for v in c)
    q = size/64                                             # the trellis
    for i in range(-1, 65):
        for j in range(-1, 65):
            cx, cy = (i+.5*(j % 2))*q, j*q
            c = (blue if (i//8+j//8) % 2 else ruby) if (i+j) % 5 else (gold if (i*7+j) % 3 else green)
            d.polygon([(cx, cy-q+3), (cx+q/2-3, cy), (cx, cy+q-3), (cx-q/2+3, cy)], fill=tone(c))
    n = 8
    for i in range(n):
        for j in range(n):
            cx, cy, r = (i+.5)*size/n, (j+.5)*size/n, size/n*.43
            field = (blue, ruby, green, plum)[(i+2*j) % 4]
            d.ellipse([cx-r, cy-r, cx+r, cy+r], fill=(8, 8, 10))
            for s in range(16):                             # a border of beads
                a = 2*math.pi*s/16
                x, y = cx+r*.88*math.cos(a), cy+r*.88*math.sin(a)
                d.ellipse([x-r*.12, y-r*.12, x+r*.12, y+r*.12], fill=tone(gold if s % 2 else white))
            for s in range(8):                              # the ground, in slices
                d.pieslice([cx-r*.72, cy-r*.72, cx+r*.72, cy+r*.72], s*45+3, s*45+42, fill=tone(field))
            kind = (i*3+j*5) % 4
            cloth = (ruby, gold, sky, white)[(i+j) % 4]
            if kind < 2:                                    # someone in a cloak, with a halo
                d.ellipse([cx-r*.24, cy-r*.60, cx+r*.24, cy-r*.12], fill=tone(gold))
                d.ellipse([cx-r*.12, cy-r*.48, cx+r*.12, cy-r*.2], fill=tone((214, 170, 130)))
                d.polygon([(cx-r*.10, cy-r*.16), (cx+r*.10, cy-r*.16), (cx+r*.36, cy+r*.62), (cx-r*.36, cy+r*.62)], fill=tone(cloth))
                d.polygon([(cx-r*.03, cy-r*.12), (cx+r*.10, cy-r*.12), (cx+r*.14, cy+r*.62), (cx-r*.05, cy+r*.62)], fill=tone(white))
                d.line([(cx+r*.36, cy-r*.5), (cx+r*.36, cy+r*.6)], fill=(230, 180, 60), width=int(r*.05))
            elif kind == 2:                                 # a ship
                d.polygon([(cx-r*.52, cy+r*.15), (cx+r*.52, cy+r*.15), (cx+r*.32, cy+r*.45), (cx-r*.32, cy+r*.45)], fill=tone(gold))
                d.polygon([(cx-r*.02, cy-r*.6), (cx-r*.02, cy+r*.08), (cx+r*.46, cy+r*.08)], fill=tone(white))
                d.polygon([(cx-r*.06, cy-r*.5), (cx-r*.06, cy+r*.08), (cx-r*.40, cy+r*.08)], fill=tone(cloth))
            else:                                           # a rose
                for s in range(6):
                    a = 2*math.pi*s/6
                    x, y = cx+r*.36*math.cos(a), cy+r*.36*math.sin(a)
                    d.ellipse([x-r*.2, y-r*.2, x+r*.2, y+r*.2], fill=tone(cloth), outline=(8, 8, 10), width=int(r*.03))
                d.ellipse([cx-r*.18, cy-r*.18, cx+r*.18, cy+r*.18], fill=tone(gold))
    im = im.filter(ImageFilter.GaussianBlur(1.2)).resize((N, N), 1)
    c = np.asarray(im, np.float32)/255
    c = c*(.75+.35*_noise(5, 16, 3))[..., None]
    return np.dstack([c, np.ones((N, N))]).astype(np.float32), _shape(c.mean(-1), 1.5, .5)


def strakes():
    """Seven metres of a ship built in 1911: plates a man's height, lapped and riveted, painted thick and kept clean."""
    y, x = np.mgrid[0:N, 0:N].astype(np.float32)/N
    rows = 4
    row = np.floor(y*rows)
    v = (y*rows) % 1
    raised = (row % 2).astype(np.float32)                   # in and out strakes
    butt = (x*1.+row*.37) % 1
    b = np.minimum(butt, 1-butt)
    high = raised*.5+.05*_noise(3, 8)
    r = np.zeros((N, N), np.float32)
    step = N//48
    for k in range(rows):
        for d in (.05, .105, .945, .89):                    # two rows of rivets along every lap
            cy = int((k+d)*N/rows)
            for i in range(48):
                cx = i*step+(step//2 if d in (.105, .89) else 0)
                r[max(0, cy-3):cy+4, cx:cx+7] = 1
        for i in range(2, 17):                              # and up the butts
            cy = int((k+i/18)*N/rows)
            cx = int(((1-k*.37) % 1)*N)
            for o in (-22, -11, 11, 22):
                r[cy:cy+6, np.arange(cx+o, cx+o+6) % N] = 1
    r = np.asarray(Image.fromarray((r*255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.6)), np.float32)/255
    line = np.exp(-(b/.0012)**2)
    streak = _noise(9, 32, 3)*(.5+.5*v)
    c = (.90+.06*_noise(5, 4, 4)-.05*streak-.10*line)[..., None]*np.array([1, 1, 1.])
    return np.dstack([c, np.ones((N, N))]).astype(np.float32), _shape(high+r*.55-line*.3, 2.2, .36+.12*streak, 1-.12*line)


def teak():
    """2.6 metres of deck: pine planks a hand wide, black lines of pitch between them, plugs over the bolts."""
    y, x = np.mgrid[0:N, 0:N].astype(np.float32)/N
    rows = 20
    v, row = (y*rows) % 1, np.floor(y*rows).astype(int)
    rng = np.random.default_rng(12)
    tone, warm = rng.uniform(.80, 1.02, rows)[row], rng.uniform(-.02, .03, rows)[row]
    grain = np.asarray(Image.fromarray(rng.random((N, 10)).astype(np.float32)).resize((N, N), 3))
    end = (x-rng.random(rows)[row]) % 1
    pitch = np.clip(1-np.minimum(v, 1-v)/.045, 0, 1)
    joint = (np.minimum(end, 1-end) < .0016).astype(np.float32)
    dark = np.clip(pitch*1.6, 0, 1)*.88
    dark = np.maximum(dark, joint*.8)
    c = np.stack([.66+warm, .55+warm*.6, .40+0*warm], -1)*(tone*(.86+.20*grain)*(.94+.1*_noise(6, 8, 3)))[..., None]
    c = c*(1-dark[..., None])+np.array([.10, .095, .09])*dark[..., None]
    return np.dstack([c, np.ones((N, N))]).astype(np.float32), _shape(.4+.05*grain-.5*pitch, 2.4, .72-.1*dark, 1-.35*dark)


def oak():
    """Two metres of panelling, close in the grain and waxed; the panels themselves are in the models."""
    y, x = np.mgrid[0:N, 0:N].astype(np.float32)/N
    rng = np.random.default_rng(1911)
    fine = np.asarray(Image.fromarray(rng.random((20, N)).astype(np.float32)).resize((N, N), 3))
    broad = _noise(7, 3, 3)
    wave = .5+.5*np.sin((x*44+broad*2.2+.12*np.sin(y*2*math.pi))*2*math.pi)
    fleck = np.clip(np.asarray(Image.fromarray(rng.random((160, 60)).astype(np.float32)).resize((N, N), 3))-.86, 0, 1)*2.   # quarter-sawn
    t = .70+.10*fine+.07*wave*(.4+.6*broad)+.08*broad+fleck*.35
    c = np.stack([.52*t, .365*t, .225*t], -1)
    return np.dstack([np.clip(c, 0, 1), np.ones((N, N))]).astype(np.float32), _shape(fine*.2+wave*.05, .7, .30+.10*fine)


def carpet():
    """A woven carpet, 2.4 metres: a trellis of leaves and roses."""
    k = 2
    im = Image.new('RGB', (N*k, N*k), (92, 26, 30))
    d = ImageDraw.Draw(im)
    n, q = 6, N*k/6
    for i in range(-1, n+1):
        for j in range(-1, n+1):
            cx, cy = (i+.5*(j % 2))*q, j*q
            for a in range(4):
                t = a*math.pi/2+math.pi/4
                d.line([(cx, cy), (cx+q*.72*math.cos(t), cy+q*.72*math.sin(t))], fill=(40, 62, 44), width=int(q*.045))
                for f in (.3, .5):
                    x, y = cx+q*f*math.cos(t), cy+q*f*math.sin(t)
                    d.ellipse([x-q*.05, y-q*.1, x+q*.05, y+q*.1], fill=(70, 96, 58))
            for r, c in ((.17, (196, 150, 86)), (.13, (140, 40, 44)), (.08, (206, 170, 120)), (.03, (96, 28, 30))):
                d.ellipse([cx-q*r, cy-q*r, cx+q*r, cy+q*r], fill=c)
    c = np.asarray(im.resize((N, N), 1), np.float32)/255
    weave = np.random.default_rng(2).random((N, N)).astype(np.float32)
    return np.dstack([c*(.82+.2*weave)[..., None], np.ones((N, N))]).astype(np.float32), _shape(weave*.4, 1., .95)


def lino():
    """Floor tiles of the time in two buffs and a dark blue, 1.8 metres."""
    k = 2
    im = Image.new('RGB', (N*k, N*k), (206, 190, 156))
    d = ImageDraw.Draw(im)
    n, q = 4, N*k/4
    for i in range(n+1):
        for j in range(n+1):
            cx, cy = i*q, j*q
            d.polygon([(cx, cy-q*.5), (cx+q*.5, cy), (cx, cy+q*.5), (cx-q*.5, cy)], fill=(164, 132, 96) if (i+j) % 2 else (186, 160, 118))
            for r, c in ((.2, (38, 46, 72)), (.14, (206, 190, 156)), (.08, (120, 40, 34))):
                d.polygon([(cx, cy-q*r), (cx+q*r, cy), (cx, cy+q*r), (cx-q*r, cy)], fill=c)
    for i in range(2*n+1):
        a = i*q/2
        d.line([(a, 0), (a, N*k)], fill=(150, 136, 110), width=3)
        d.line([(0, a), (N*k, a)], fill=(150, 136, 110), width=3)
    c = np.asarray(im.resize((N, N), 1), np.float32)/255
    return np.dstack([c*(.92+.1*_noise(8, 16, 3))[..., None], np.ones((N, N))]).astype(np.float32), _shape(c.mean(-1), .4, .34)


DRAWN = {'plating': plating, 'boards': boards, 'mud': mud, 'net': net, 'stained': stained,
         'strakes': strakes, 'teak': teak, 'oak': oak, 'carpet': carpet, 'lino': lino}
