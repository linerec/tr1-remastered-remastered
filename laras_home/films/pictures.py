"""Pictures for the films' sets and models, all drawn here by numbers: brick, stone, turf, timber, bronze, silk, skin.
Every one tiles. Colours are sRGB uint8, h x w x 3; a relief is a height picture 0..1 that normal() turns into a normal map."""
from pathlib import Path

import numpy as np
from PIL import Image
from scipy import ndimage


def field(n, power=1.8, seed=0, low=1, high=None, stretch=(1., 1.)):
    """tiling noise 0..1 with a spectrum that falls by `power`; stretch > 1: longer along that axis (rows, columns)"""
    r = np.random.default_rng(seed)
    fy, fx = np.fft.fftfreq(n)[:, None]*n*stretch[0], np.fft.rfftfreq(n)[None]*n*stretch[1]
    f = np.hypot(fy, fx)
    a = np.where((f >= low) & (f <= (high or n)), np.maximum(f, 1e-6)**-power, 0)
    x = np.fft.irfft2(a*np.exp(2j*np.pi*r.random(a.shape)), s=(n, n))
    lo, hi = np.percentile(x, (.5, 99.5))
    return np.clip((x-lo)/(hi-lo), 0, 1)


ART = Path(__file__).resolve().parent/'art'


def art(name, n=1024):
    """a picture from films/art (Nano Banana 3, our own orders: art/README.txt), as numbers 0..255, or None"""
    f = ART/(name+'.jpg')
    if not f.exists(): return None
    im = Image.open(f); im = im if im.size == (n, n) or im.size[0] != im.size[1] else im.resize((n, n), 3); return np.asarray(im, float)


def raised(c, small=1., wide=14., sign=1.):
    """a height out of the light and dark of a picture: what differs from its neighbourhood, 0..1"""
    l = np.asarray(c, float)@np.array([.3, .59, .11]); d = (blur(l, small)-blur(l, wide))*sign; lo, hi = np.percentile(d, (2, 98)); return np.clip((d-lo)/(hi-lo), 0, 1)


def blur(x, s):
    return ndimage.gaussian_filter(x, s if np.ndim(s) or x.ndim == 2 else (s, s, 0), mode='wrap')


def normal(h, strength=2.):
    """height 0..1 -> tangent normals as a picture"""
    dx = (np.roll(h, -1, 1)-np.roll(h, 1, 1))*strength*h.shape[1]/512
    dy = (np.roll(h, -1, 0)-np.roll(h, 1, 0))*strength*h.shape[0]/512
    n = np.stack([-dx, -dy, np.ones_like(h)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    return u8(n*127.5+127.5)


def u8(x):
    return np.clip(np.rint(x), 0, 255).astype(np.uint8)


def mix(a, b, t):
    t = np.clip(t, 0, 1)[..., None]
    return np.asarray(a, float)*(1-t)+np.asarray(b, float)*t


def ramp(t, *stops):
    """colours along 0..1: (at, (r, g, b)) ..."""
    x = [s[0] for s in stops]
    return np.stack([np.interp(t, x, [s[1][c] for s in stops]) for c in range(3)], -1)


def bricks(n=1024, across=4, courses=16, seed=1, bond=.5, joint=5, jitter=2.):
    """running bond -> which brick (h x w, number), height 0..1, how far from the joint"""
    r = np.random.default_rng(seed)
    y, x = np.mgrid[0:n, 0:n].astype(float)
    wob = (field(n, 2.2, seed+1)-.5)*jitter*4
    y2, x2 = (y+wob) % n, (x+np.roll(wob, n//3, 0)) % n
    ch, bw = n/courses, n/across
    row = np.floor(y2/ch).astype(int) % courses
    xs = (x2+(row % 2)*bond*bw) % n
    col = np.floor(xs/bw).astype(int) % across
    dy, dx = np.minimum(y2 % ch, ch-y2 % ch), np.minimum(xs % bw, bw-xs % bw)
    d = np.minimum(dy, dx)
    chip = field(n, 1.6, seed+2, low=12)
    h = np.clip((d-joint*(.5+1.0*chip))/6, 0, 1)
    k = row*across+col
    lift = r.random(courses*across)
    return k, h*(.75+.25*lift[k]), lift[k]


def wall_brick(seed=11):
    """the grey brick of the Wall, forty by ten centimetres, weathered: 1.6 m"""
    q = art('wall_brick')
    if q is not None: m = np.clip((raised(q, 1., 16.)-.62)/.25, 0, 1); f = raised(q, .6, 3.); return dict(colour=u8(q*1.04), high=blur((1-m)*.8+.2*f, .7), rough=u8(255*(.80+.12*f)), relief=.010)
    n = 1024
    k, h, l = bricks(n, 4, 16, seed)
    f, g = field(n, 1.4, seed+5, low=8), field(n, 2.0, seed+6)
    c = ramp(l, (0, (104, 101, 94)), (.5, (126, 122, 112)), (.85, (142, 136, 122)), (1, (150, 134, 112)))
    c = c*(.80+.36*f[..., None])
    c = mix((156, 148, 132), c, h*1.4)                          # lime mortar
    c = mix(c, (104, 101, 90), (g-.60)*1.4)                       # rain has run here
    c = mix(c, (136, 134, 112), (field(n, 1.7, seed+7, low=5)-.74)*1.6)          # lichen
    rel = blur(h*.8+.2*f, .8)
    return dict(colour=u8(c), high=rel, rough=u8(255*(.82+.12*f)), relief=0.013)


def wall_flag(seed=21):
    """the walk on top: square grey tiles worn by feet, 2 m"""
    q = art('wall_flag')
    if q is not None: f = raised(q, .6, 3.); return dict(colour=u8(q), high=blur(np.clip(raised(q, 2., 22.)*1.6, 0, 1)*.8+.2*f, .7), rough=u8(255*(.74+.16*f)), relief=.010)
    n = 1024
    k, h, l = bricks(n, 4, 4, seed, joint=4)
    f, g = field(n, 1.4, seed+5, low=6), field(n, 2.0, seed+6)
    c = ramp(l, (0, (128, 122, 108)), (1, (152, 144, 126)))*(.82+.32*f[..., None])
    c = mix((94, 92, 70), c, h*1.3)
    c = mix(c, (170, 160, 138), (g-.62)*1.6)
    return dict(colour=u8(c), high=blur(h*.7+.3*f, .8), rough=u8(255*(.80+.14*f)), relief=0.010)


def turf(seed=31, dry=.6):
    """hill grass from some way off; dry 0 green .. 1 straw: 6 m"""
    q = art('dry_hill')
    if q is not None and dry > .5: f = raised(q, .6, 5.); return dict(colour=u8(q*(.74+.10*f)[..., None]), high=f, rough=u8(np.full(f.shape, 240.)), relief=.02)
    n = 1024
    a, b, c_ = field(n, 1.5, seed, low=2), field(n, 1.1, seed+1, low=20, stretch=(1, 1.8)), field(n, 2.0, seed+2)
    green = ramp(a, (0, (48, 54, 28)), (.5, (68, 74, 40)), (1, (90, 92, 54)))
    straw = ramp(a, (0, (84, 72, 46)), (.5, (112, 97, 64)), (1, (138, 122, 84)))
    c = mix(green, straw, np.clip(dry*1.5-.25+(c_-.5)*.9, 0, 1))
    c = c*(.55+.75*b[..., None])
    c = mix(c, (92, 76, 56), (field(n, 1.7, seed+4, low=4)-.80)*4)           # earth shows
    return dict(colour=u8(c), high=blur(b, .7), rough=u8(np.full((n, n), 235.)), relief=0.006)


def rock(seed=41, tone=(1., 1., 1.)):
    """grey yellow stone in beds: 4 m"""
    n = 1024
    a, b = field(n, 1.7, seed, low=2, stretch=(1, .35)), field(n, 1.2, seed+1, low=16)
    r = 1-np.abs(field(n, 1.6, seed+2, low=3)*2-1)
    crack = np.clip((r-.90)*9, 0, 1)
    c = ramp(a, (0, (100, 92, 76)), (.45, (134, 122, 98)), (1, (168, 154, 124)))*(.72+.45*b[..., None])
    c = mix(c, (52, 46, 38), crack*.8)
    c = mix(c, (112, 116, 76), (field(n, 1.8, seed+3, low=4)-.72)*3)
    return dict(colour=u8(c*np.asarray(tone)), high=blur(a*.7+b*.25-crack*.3, .8), rough=u8(255*(.80+.15*b)), relief=0.014)


def earth(seed=51):
    n = 1024
    a, b = field(n, 1.6, seed, low=2), field(n, 1.0, seed+1, low=24)
    c = ramp(a, (0, (92, 72, 48)), (1, (142, 114, 78)))*(.68+.5*b[..., None])
    return dict(colour=u8(c), high=blur(a*.5+b*.5, .8), rough=u8(np.full((n, n), 240.)), relief=0.010)


def timber(seed=61, tone=(118, 82, 50), paint=None, worn=.35):
    """boards along the rows' length (u along the grain), eight in the picture; paint: a colour that has come off here and there"""
    n = 1024
    r = np.random.default_rng(seed)
    k = np.arange(n)[:, None]//(n//8)
    l = r.random(8)[k]
    g = field(n, 1.3, seed+1, low=3, stretch=(1, 14.)); g2 = field(n, 1.0, seed+2, low=30, stretch=(1, 10.))
    d = np.minimum(np.arange(n) % (n//8), (n//8)-1-np.arange(n) % (n//8))[:, None]
    seam = np.clip(d/4., 0, 1)*np.ones((1, n))
    c = np.asarray(tone, float)*(.62+.5*g+.22*g2-.1)[..., None]*(.86+.28*l)[..., None]
    if paint is not None:
        off = np.clip((field(n, 1.6, seed+3, low=4, stretch=(1, 3.))*.7+g*.3-(1-worn))*7, 0, 1)
        c = mix(np.asarray(paint, float)*(.80+.28*g2)[..., None], c, off)
    c = mix((24, 18, 12), c, seam)
    return dict(colour=u8(c), high=blur(seam*.7+.2*g+.1*g2, .7), rough=u8(255*(.62+.25*g)), relief=0.010)


def lacquer():
    """broad upright planks in cracked red lacquer (Nano Banana), or drawn"""
    q = art('lacquer_door')
    if q is None: return timber(67, (74, 40, 26), (150, 24, 18), .32)
    f = raised(q, 1., 20.); return dict(colour=u8(q), high=f, rough=u8(255*(.36+.30*(1-f))), relief=.008)


def drum_face():
    """the bronze face seen from above, its rings and clouds a height picture by Nano Banana; None if it is not there"""
    q = art('drum_height')
    if q is None: return None
    h = blur(q/255, .8); m = metal(73, (176, 122, 52), rub=.35); k = .45+.85*h; return dict(colour=u8(np.asarray(m['colour'], float)*k[..., None]), high=h, rough=u8(255*np.clip(.62-.34*h, 0, 1)), relief=.020)


def metal(seed=71, tone=(178, 128, 56), dull=(74, 62, 40), rub=.5):
    """cast bronze or brass, dark in the deeps, rubbed bright on the heights: 1 m"""
    n = 1024
    a, b = field(n, 1.7, seed, low=2), field(n, 1.0, seed+1, low=40)
    c = mix(dull, tone, np.clip((a-.5)*2.4+rub+.3*(b-.5), 0, 1))
    c = mix(c, (72, 104, 84), (field(n, 1.7, seed+2, low=4)-.80)*3)            # verdigris
    return dict(colour=u8(c), high=blur(b*.5+a*.5, 1.), rough=u8(255*np.clip(.52-.22*a+.12*b, 0, 1)), relief=0.005)


def cloth(tone, seed=81, n=512, weave=1., fold=.0):
    y, x = np.mgrid[0:n, 0:n]
    w = .5+.25*np.sin(x*np.pi/2)*weave+.25*np.sin(y*np.pi/2)*weave
    a = field(n, 1.7, seed)
    c = np.asarray(tone, float)*(.80+.16*w+.18*a)[..., None]
    return dict(colour=u8(c), high=blur(w, .5), rough=u8(np.full((n, n), 238.)), relief=0.003)


def sheet(c, wide, high, n=2048):
    """one picture for one thing (a flag, a board): the sets lay pictures on by the place alone, so it goes into the upper left corner of a square; -> colour, metres of the square.
    The thing is modelled with its upper left corner at 0 0 0: x (or z) to the right, y down below 0"""
    from PIL import Image
    m = max(wide, high); w, h = int(round(n*wide/m)), int(round(n*high/m)); o = np.zeros((n, n, 3), np.uint8); q = np.asarray(Image.fromarray(u8(c)).resize((w, h), 3)); o[:h, :w] = q
    o[h:, :w] = q[-1:]; o[:, w:] = o[:, w-1:w]; return o, m


def cloud_sheet(seed=91, n=1024, cover=.5):
    a = field(n, 1.75, seed, low=2)*.75+field(n, 1.3, seed+1, low=10)*.25
    return np.clip((a-(1-cover))/.35, 0, 1), a
