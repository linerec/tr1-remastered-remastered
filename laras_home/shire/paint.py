"""The country's own pictures, painted by arithmetic: 512 square, tiling, pressed to BC7 with six mips like the game's.

    python -B -I run.py paint OUT_TEX PREVIEW.png
"""
import hashlib
import os
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
from PIL import Image
from scipy import ndimage

N = 512
TEXCONV = Path.home()/'tools/texconv/texconv.exe'
NAMES = {}


def picture(ident):
    def keep(f):
        NAMES[ident] = f
        return f
    return keep


def rng(seed):
    return np.random.default_rng(seed)


def cloud(seed, slope=2., low=1, high=256, stretch=(1, 1)):
    """Tiling noise with a power spectrum, mean 0, deviation 1. Axis 0 is v (down the picture), axis 1 is u."""
    f = np.fft.fftfreq(N)*N
    r = np.hypot(f[:, None]*stretch[0], f[None]*stretch[1])
    a = np.where((r >= low) & (r <= high), 1/np.maximum(r, 1)**(slope/2+.5), 0)
    w = np.fft.fft2(rng(seed).normal(size=(N, N)))
    q = np.real(np.fft.ifft2(w*a))
    return (q-q.mean())/q.std()


def step(x, a, b):
    t = np.clip((x-a)/(b-a), 0, 1)
    return t*t*(3-2*t)


def mix(a, b, k):
    k = np.asarray(k)[..., None]
    return np.asarray(a, float)*(1-k)+np.asarray(b, float)*k


def flat(c):
    return np.broadcast_to(np.asarray(c, float), (N, N, 3)).copy()


V, U = np.mgrid[0:N, 0:N]/N


def tar(seed):
    """Worn surface dressing: grey chippings rolled into bitumen."""
    r = rng(seed)
    grit = ndimage.gaussian_filter(r.normal(size=(N, N)), .7, mode='wrap')
    grit = grit/grit.std()
    c = flat((92, 92, 94))+grit[..., None]*9+cloud(seed+1, 2.2, 2, 40)[..., None]*4.5
    pale = step(grit, 1.5, 2.3)
    c = mix(c, (146, 143, 136), pale*.6)
    return mix(c, (52, 52, 55), step(-grit, 1.4, 2.4)*.6)


def lane(seed, dash=True, solid=False, patch=0, cracks=0, edge=True):
    """One lane from the middle of the road (u 0) to its edge (u 1), four blocks long: tyre tracks, oil, the lines, the frayed edge."""
    c = tar(seed)
    for at in (.26, .74):                                                   # polished where the wheels run
        k = np.exp(-((U-at-.01*cloud(seed+5, 3, 1, 6))/.085)**2)
        c = mix(c, (74, 73, 74), k*.42)
    c = mix(c, (66, 64, 62), np.exp(-((U-.5)/.07)**2)*.28*step(cloud(seed+3, 2, 1, 20), -.6, 1.6))      # what drips between them
    if patch:
        r = rng(seed+17)
        for _ in range(patch):
            u0, v0, w, h = r.uniform(.08, .5), r.uniform(.05, .7), r.uniform(.22, .42), r.uniform(.08, .24)
            d = np.maximum(abs(U-u0-w/2)-w/2, abs(V-v0-h/2)-h/2)+.0025*cloud(seed+31, 1.5, 4, 60)
            c = mix(c, tar(seed+77)*.76, step(-d, 0, .004))
            c = mix(c, (34, 33, 34), np.exp(-(d/.0035)**2)*.7)
    for k in range(cracks):
        w = cloud(seed+40+k, 2.6, 1, 80)
        c = mix(c, (40, 38, 37), np.exp(-(w/.017)**2)*step(cloud(seed+60+k, 3, 1, 5), .2, 1.1)*.75)
    wear = step(cloud(seed+9, 1.4, 6, 200)+.35, -1.5, .1)
    white = (222, 220, 208)
    if dash:
        d = np.maximum(U-.024, abs(V-.3)-.215)
        c = mix(c, white, step(-d, 0, .003)*(.45+.5*wear))
    if solid:
        d = np.maximum(U-.031, -(U-.011))
        c = mix(c, white, step(-d, 0, .003)*(.45+.5*wear))
    if not edge:
        return c
    d = abs(U-.905)-.0165
    c = mix(c, white, step(-d, 0, .003)*(.2+.62*wear))
    # Grit and leaf mould collect at the edge.
    k = step(U+.02*cloud(seed+12, 1.8, 2, 60), .93, 1.01)
    return mix(c, (104, 95, 72), k*.75)


@picture(6600)
def lane_dashed():
    return lane(3)


@picture(6601)
def lane_mended():
    return lane(3, patch=2, cracks=1)


@picture(6602)
def lane_solid():
    return lane(3, dash=False, solid=True)


@picture(6611)
def lane_other():
    return lane(13, cracks=1)


@picture(6612)
def lane_poor():
    return lane(29, patch=1, cracks=2)


@picture(6620)
def lane_solid_other():
    return lane(13, dash=False, solid=True, patch=1)


@picture(6624)
def lane_inner():
    """Where the road grows wider the line at its edge goes its own way."""
    return lane(3, edge=False)


@picture(6623)
def lane_bare():
    """The strip between that lane and the kerb: tar that few wheels touch."""
    c = tar(3)
    k = step(cloud(6624, 2., 1, 7), .5, 1.7)
    return mix(c, (84, 81, 74), k*.45)


@picture(6603)
def ragged():
    """The frayed edge of the tar and the bare earth beside it: u 0 on the road, u 1 in the grass, holes where the turf shows."""
    c = mix(flat((112, 98, 72)), (88, 78, 58), step(cloud(21, 2, 2, 120), -1, 1.2))
    grit = rng(5).normal(size=(N, N))
    c += ndimage.gaussian_filter(grit, .8, mode='wrap')[..., None]*26
    stones = step(cloud(23, .6, 30, 90), 1.4, 2.)
    c = mix(c, (156, 150, 134), stones*.8)
    c = mix(tar(6)*.94, c, step(U+.05*cloud(25, 1.6, 3, 90), .16, .26))
    tuft = step(cloud(27, 1.1, 10, 100)+(U-.62)*5.2, -.1, .5)
    c = mix(c, (74, 92, 38), step(cloud(27, 1.1, 10, 100)+(U-.5)*5, .0, .6)*.8)
    return np.concatenate([c, ((1-tuft)*255)[..., None]], 2)


@picture(6604)
def track():
    """A farm track across its whole width, two blocks long: two ruts of chalk and flint, grass along the crown."""
    c = mix(flat((176, 162, 128)), (140, 122, 90), step(cloud(31, 2, 1, 90), -1.2, 1.4))
    c += ndimage.gaussian_filter(rng(32).normal(size=(N, N)), .9, mode='wrap')[..., None]*24
    c = mix(c, (214, 206, 184), step(cloud(33, .5, 24, 80), 1.2, 1.9)*.8)
    c = mix(c, (92, 88, 80), step(cloud(34, .5, 24, 80), 1.7, 2.3)*.8)
    for at in (.25, .75):
        k = np.exp(-((U-at-.012*cloud(35, 3, 1, 5))/.09)**2)
        c = mix(c, (158, 144, 114), k*.5)
    grass = step(cloud(36, 1.2, 8, 120)*.3+1-abs(U-.5)/.13, .15, .8)
    side = step(cloud(37, 1.2, 8, 120)*.05+abs(U-.5), .43, .5)
    green = mix(flat((86, 104, 40)), (124, 132, 58), step(cloud(38, .8, 20, 200), -1, 1.4))
    return mix(c, green, np.clip(grass*.85+side, 0, 1))


@picture(6605)
def chalk():
    """A cliff of chalk: soft white, stained by rain and rust, lines of flint lying nearly level. v runs down."""
    c = mix(flat((226, 223, 209)), (196, 193, 180), step(cloud(41, 2.2, 1, 120, (1, .6)), -1.2, 1.6))
    run = cloud(42, 1.8, 2, 200, (.12, 1))                                     # streaks run down
    c = mix(c, (188, 178, 148), step(run, .3, 2.)*.55)
    c = mix(c, (158, 160, 140), step(cloud(43, 1.8, 2, 160, (.18, 1)), .9, 2.4)*.5)
    face = cloud(44, 2.6, 2, 90)
    gy, gx = np.gradient(ndimage.gaussian_filter(face, 1.2, mode='wrap'))
    c *= np.clip(1+gx*2.1-gy*1.7, .80, 1.10)[..., None]
    crack = np.exp(-(cloud(45, 2.4, 2, 90, (1, .7))/.03)**2)
    c = mix(c, (150, 146, 130), crack*.55)
    wave = V+.010*cloud(46, 3, 1, 8)
    for k, at in enumerate((.13, .37, .61, .87)):
        d = abs((wave-at+.5) % 1-.5)
        lump = step(cloud(47+k, .9, 16, 90), .1, .8)
        c = mix(c, (74, 76, 82), step(.0115-d, 0, .005)*lump*.9)
    return c


@picture(6606)
def barley(low=(150, 126, 62), high=(208, 180, 104), stem=(112, 112, 50), beard=(228, 206, 138)):
    """Barley in June, seen from above and aslant: ears in rows, gold over green."""
    rows = .5+.5*np.cos(2*np.pi*(U*16+.10*cloud(51, 3, 1, 6)))
    ear = cloud(52, .7, 20, 240, (.35, 1))
    c = mix(flat(low), high, step(ear+.8*rows, -.6, 1.9))
    c = mix(c, stem, step(-ear-.9*rows, .6, 1.9)*.6)
    c = mix(c, beard, step(cloud(53, .4, 50, 250), 1.3, 2.2)*.7)
    return np.concatenate([c, np.full((N, N, 1), 255.)], 2)


def nothing():
    """No crop: all holes."""
    return np.concatenate([flat((120, 110, 70)), np.zeros((N, N, 1))], 2)


@picture(6607)
def plough():
    """Ploughland on chalk: furrows, clods, flints brought up by the share."""
    f = U*12+.09*cloud(61, 2.4, 1, 30)
    ridge = .5+.5*np.cos(2*np.pi*f)
    clod = cloud(62, 1.3, 10, 160)
    lit = np.sin(2*np.pi*f)
    c = mix(flat((98, 78, 56)), (146, 120, 88), step(clod*.5+ridge*1.2, -.2, 1.7))
    c *= np.clip(1+lit*.16+clod*.05, .6, 1.3)[..., None]
    return mix(c, (208, 200, 182), step(cloud(63, .5, 30, 110), 1.75, 2.3)*.85)


def drilled(green=0., rows=22, leaf=(96, 124, 48), light=(140, 160, 74)):
    """Harrowed soil and what comes up in it, row by row; green 0..1: how far it covers the ground."""
    f = U*rows+.05*cloud(64, 2.6, 1, 12)
    fine = cloud(65, 1.0, 20, 220)
    c = mix(flat((122, 98, 70)), (158, 132, 98), step(fine+.4*np.cos(2*np.pi*f), -1., 1.4))
    c = mix(c, (206, 198, 180), step(cloud(63, .5, 30, 110), 1.9, 2.4)*.7)
    if green <= 0:
        return c
    row = .5+.5*np.cos(2*np.pi*f)
    blade = cloud(66, .5, 40, 250, (.4, 1))
    k = step(row*1.6+blade*.45-2.1+2.4*green, 0, .55)
    return mix(c, mix(flat(leaf), light, step(blade, -.8, 1.5)), k*.96)


def stubble():
    """What the harvester leaves: rows of cut straw, chaff in swathes."""
    f = U*16+.10*cloud(51, 3, 1, 6)
    st = cloud(67, .6, 24, 250, (.3, 1))
    c = mix(flat((142, 118, 74)), (196, 172, 116), step(st+.9*np.cos(2*np.pi*f), -1, 1.7))
    return mix(c, (214, 196, 146), step(.5+.5*np.cos(2*np.pi*(U*2)), .7, .95)*.5*step(st, -.6, 1.))


@picture(6622)
def corn_ground():
    """Under the standing corn: soil, shade and stalks."""
    return drilled(.75, 16, (104, 104, 46), (150, 138, 74))*.82


def roots(k=1.):
    """Turnips or kale, a field of cabbagey green in rows, soil between them while it is young."""
    f = U*14+.05*cloud(68, 2.6, 1, 10)
    leaf = cloud(69, 1.2, 14, 130)
    c = drilled()
    m = step((.5+.5*np.cos(2*np.pi*f))*1.5+leaf*.4-1.7+1.9*k, 0, .4)
    return mix(c, mix(flat((62, 88, 50)), (118, 146, 92), step(leaf+np.sin(2*np.pi*f)*.5, -1, 1.5)), m)


@picture(6608)
def meadow():
    """Cut hay: pale swathes over new green."""
    f = U*4+.05*cloud(71, 3, 1, 8)
    sw = step(.5+.5*np.cos(2*np.pi*f), .35, .75)
    st = cloud(72, .7, 24, 240, (.3, 1))
    g = mix(flat((104, 122, 50)), (140, 150, 70), step(cloud(73, 1, 10, 200), -1, 1.5))
    h = mix(flat((168, 156, 92)), (206, 194, 128), step(st, -1, 1.4))
    return mix(g, h, sw*(.55+.35*step(st, -1, 1)))


def sward(low, high, straw=.0, flowers=(), long_=0.):
    """A hay meadow while it grows; flowers: (how many, size, colour)."""
    st = cloud(72, .7, 24, 240, (.3, 1))
    c = mix(flat(low), high, step(cloud(73, 1, 10, 200)+.5*st, -1.4, 1.7))
    c = mix(c, (176, 164, 108), step(st, .3, 1.8)*straw)
    c = c*(1+.10*long_*cloud(74, 1.6, 3, 40))[..., None]
    r = rng(75)
    for n, size, col in flowers:
        for x, y in r.uniform(0, N, (n, 2)):
            i, j = (np.arange(int(y)-2, int(y)+3) % N)[:, None], (np.arange(int(x)-2, int(x)+3) % N)[None]
            k = step(size-np.hypot(np.arange(-2, 3)[:, None], np.arange(-2, 3)[None]), 0, 1)
            c[i, j] = c[i, j]*(1-k[..., None])+np.array(col)*k[..., None]*r.uniform(.85, 1.05)
    return c


@picture(6609)
def shingle():
    """The beach at the cliff's foot: chalk pebbles and flint, sea-dark between them."""
    out, low = flat((92, 88, 80)), cloud(81, 2, 1, 40)
    r = rng(82)
    p = r.uniform(0, 1, (1500, 2))
    from scipy.spatial import cKDTree
    t = cKDTree(p, boxsize=1.)
    d, i = t.query(np.stack([U.ravel(), V.ravel()], 1), k=2)
    edge = (d[:, 1]-d[:, 0]).reshape(N, N)*N/9
    tone = r.choice(4, 1500, p=(.42, .3, .18, .1))
    col = np.array([(206, 202, 188), (176, 166, 146), (118, 116, 116), (70, 72, 80)])[tone]+r.normal(size=(1500, 1))*9
    c = col[i[:, 0]].reshape(N, N, 3)
    q = (p[i[:, 0]]-np.stack([U.ravel(), V.ravel()], 1)+.5) % 1-.5
    lit = (q@np.array([.7, .7])).reshape(N, N)*9
    c = c*np.clip(1+lit, .7, 1.25)[..., None]
    return mix(out, c, step(edge, .12, .7))*(1+.04*low[..., None])


def turf(colours, share, mean, blades=42000, long_=1.):
    """Turf seen from above, blade by blade, without an edge: colours from the shade to the light, share: how much of each, mean: what
    it is from afar. (The blades that stand up on it are as many as it is green: rock.cpp.) For the months in which the lawns and
    pastures of the old level would still be June."""
    from PIL import ImageDraw
    k, r = 2, rng(88)
    n = N*k
    big = cloud(87, 2., 2, 14)
    im = Image.new('RGB', (n, n), tuple(int(v*.66) for v in colours[0]))
    d = ImageDraw.Draw(im)
    cum = np.cumsum(share)/np.sum(share)
    way = cloud(89, 1.8, 2, 20)*1.3
    for m in range(blades):
        t = m/blades
        x, y = r.uniform(0, n, 2)
        i, j = int(y)//k % N, int(x)//k % N
        c = np.array(colours[int(np.searchsorted(cum, np.clip(r.uniform()+.10*big[i, j], 0, .9999)))], float)*(.62+.50*t)*r.uniform(.84, 1.16)
        a = way[i, j]+r.normal(0, .9)
        l = r.uniform(9, 26)*k*.5*long_
        u, v = np.cos(a)*l, np.sin(a)*l
        b = r.normal(0, .22)*l
        for ox in ((0, -n) if x+l*1.3 > n else (0, n) if x-l*1.3 < 0 else (0,)):
            for oy in ((0, -n) if y+l*1.3 > n else (0, n) if y-l*1.3 < 0 else (0,)):
                d.line([(x+ox, y+oy), (x+ox+u*.55-v/l*b*.4, y+oy+v*.55+u/l*b*.4), (x+ox+u-v/l*b, y+oy+v+u/l*b)], tuple(int(min(255, e)) for e in c), 3 if t < .45 else 2)
    c = np.asarray(im.resize((N, N), Image.BOX), float)
    return c*(np.array(mean, float)/c.reshape(-1, 3).mean(0))


def turned(c, tint):
    """A colour as a season turns it: the factors are light's (src/year_air.h, leaves), the picture's numbers are not."""
    l = (np.asarray(c, float)/255)**2.2*np.asarray(tint, float)
    return np.clip(l, 0, 1)**(1/2.2)*255


def leaves(seed, count, size, colours, mask, twig=(70, 58, 42), blossom=None, many=1., tint=(1, 1, 1), berries=None, fine=0, ground=None):
    """Leaves laid over each other from the shade to the light, with holes between: a branch's worth of a crown.
    many: the share of them that is there; every leaf has its own number for falling and its place for good, so a tree keeps its
    shape through the year. fine: how many twigs one sees when the leaves are gone. ground: a colour behind it all, no holes."""
    from PIL import ImageDraw
    k, r = 2, rng(seed)
    im = Image.new('RGBA', (N*k, N*k), (0, 0, 0, 0) if ground is None else (*ground, 255))
    d = ImageDraw.Draw(im)
    boughs = []
    for _ in range(26):
        a, l = r.uniform(0, 2*np.pi), r.uniform(.2, .44)*N*k
        x, y = N*k/2, N*k/2
        pts = [(x, y)]
        for s in range(6):
            a += r.normal(0, .25)
            x, y = x+np.cos(a)*l/6, y+np.sin(a)*l/6
            pts.append((x, y))
        boughs.append((pts, a, l))
    if fine:                                                                    # side twigs, and theirs
        q = rng(seed+1000)

        def grow(x, y, a, l, w, deep):
            pts = [(x, y)]
            for s in range(5):
                a += q.normal(0, .20)
                x, y = x+np.cos(a)*l/5, y+np.sin(a)*l/5
                pts.append((x, y))
                if deep and q.uniform() < .85:
                    grow(x, y, a+q.choice((-1, 1))*q.uniform(.45, .95), l*q.uniform(.45, .7), max(2, w*.62), deep-1)
            d.line(pts, (*(int(e*q.uniform(.8, 1.25)) for e in twig), 255), max(2, int(round(w))))
        for _ in range(fine):
            x, y = q.uniform(.1, .9, 2)
            if q.uniform() < mask(x, y):
                a = np.arctan2(y-.5, x-.5)+q.normal(0, .5)
                grow(x*N*k-np.cos(a)*50, y*N*k-np.sin(a)*50, a, q.uniform(.10, .20)*N*k, 5, 2)
    for pts, a, l in boughs:
        d.line(pts, (*twig, 255), int(5-3*l/(.44*N*k)))
    n, fall = 0, rng(seed+2000).uniform(0, 1, count+1)
    while n < count:
        x, y = r.uniform(0, 1, 2)
        if r.uniform() > mask(x, y):
            continue
        n += 1
        t = n/count
        c = np.array(colours[r.integers(len(colours))], float)*(.55+.62*t**1.2)*r.uniform(.88, 1.12)*(1.12-.3*y)
        a, l = r.uniform(0, 2*np.pi), size*N*k*r.uniform(.7, 1.25)
        u, v = np.array([np.cos(a), np.sin(a)])*l, np.array([-np.sin(a), np.cos(a)])*l*r.uniform(.26, .42)
        if fall[n] > many:
            continue
        turn = np.asarray(tint, float)
        if turn.max() > 1.3:                                                     # some turn sooner than others
            turn = 1+(turn-1)*np.clip(.35+1.1*fall[-n], 0, 1.2)
        c = turned(np.clip(c, 0, 255), turn)
        p = np.array([x, y])*N*k
        ring = [p-u*.5, p-u*.2+v*.8, p+u*.1+v, p+u*.5, p+u*.1-v, p-u*.2-v*.8]
        d.polygon([tuple(q) for q in ring], (*(int(min(255, e)) for e in c), 255))
        d.line([tuple(p-u*.45), tuple(p+u*.4)], (*(int(min(255, e*1.16)) for e in c), 255), 1)
    for what in (blossom, berries):
        for _ in range(what[0] if what else 0):
            x, y = r.uniform(.05, .95, 2)
            if r.uniform() > mask(x, y):
                continue
            q = what[1]*N*k*r.uniform(.6, 1.3)
            c = np.array(what[2])*r.uniform(.8, 1.08)
            d.ellipse([x*N*k-q, y*N*k-q, x*N*k+q, y*N*k+q], (*(int(min(255, e)) for e in c), 255))
    a = np.asarray(im.resize((N, N), Image.BOX), float)
    rgb, al = a[..., :3], a[..., 3:]
    if ground is not None:
        return rgb
    hole = turned(np.array(colours[0])*.55, tint) if many > .3 else np.array(twig)*.9     # the holes keep a leaf's colour for the mips
    body = np.where(al > 8, rgb*255/np.maximum(al, 1), hole)
    return np.concatenate([np.clip(body, 0, 255), np.clip((al-70)*1.9, 0, 255)], 2)


# The colours of the old trees in Lara's garden, a little fresher: measured, their leaves throw back a twentieth of the light.
OAK_LEAF = [(102, 112, 44), (84, 97, 38), (122, 128, 54), (70, 84, 34)]
CROWN = lambda x, y: np.clip(1.35-((x-.5)**2+(y-.5)**2)/.150, 0, 1)*np.clip(.42+1.1*np.sin(x*19+y*8)*np.sin(y*17-x*9), .05, 1)
SPRAY = lambda x, y: np.clip(1.30-((x-.5)**2+(y-.5)**2)/.165, 0, 1)
HAW_LEAF = [(76, 90, 38), (90, 102, 42), (60, 74, 32), (104, 110, 48)]
HEDGE = lambda x, y: np.clip(1.25-abs(x-.5)**4*13, 0, 1)*np.clip((.985-y)*30, 0, 1)*np.clip((y-.05-.07*np.sin(x*23)-.05*np.sin(x*51+2))*9, 0, 1)
EVERY = lambda x, y: 1.


def sapling(many=1., tint=(1, 1, 1), fine=3):
    """A young tree as the old wood at the manor's gate has them, stem at the lower edge: for the months in which it loses its leaves
    and is bare. (In summer the level's own picture stands there.)"""
    from PIL import ImageDraw
    k, q, fall = 2, rng(867), rng(868)
    n = N*k
    im = Image.new('RGBA', (n, n), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    ends = []

    def grow(x, y, a, l, w, deep):
        pts, steps = [(x, y)], 7
        for s in range(steps):
            a += q.normal(0, .10)-.05*np.sin(a+np.pi/2)*(deep < 3)
            x, y = x+np.cos(a)*l/steps, y+np.sin(a)*l/steps
            pts.append((x, y))
            if deep and s > 0 and q.uniform() < (.62 if deep > 2 else .8):
                grow(x, y, a+(1 if (s+deep) % 2 else -1)*q.uniform(.38, .85), l*q.uniform(.38, .62), max(1.6, w*.55), deep-1)
            if deep < 2:
                ends.append((x, y, a))
        light = q.uniform(.82, 1.12)
        for s in range(steps):
            t = w*(1-.75*s/steps)
            d.line(pts[s:s+2], (*(int(e*light) for e in (104, 94, 80)), 255), max(3, int(round(t))))
            if t > 5:
                d.line([(p[0]-t*.22, p[1]) for p in pts[s:s+2]], (*(int(e*light) for e in (142, 132, 114)), 255), max(1, int(t*.3)))
        return pts
    stem = grow(n*.5, n*1.01, -np.pi/2, n*.80, 19, 0)
    for at, sx, l, up in ((1.3, -1, .30, 1.15), (1.8, 1, .34, 1.1), (2.4, -1, .40, .95), (3., 1, .42, .9), (3.5, -1, .42, .72), (4., 1, .42, .7), (4.6, -1, .36, .55), (5.1, 1, .36, .5), (5.6, -1, .27, .42), (6., 1, .25, .40), (6.6, -1, .16, .3)):
        i = int(at)
        x, y = (np.array(stem[i])*(1-at+i)+np.array(stem[i+1])*(at-i))
        grow(x, y, -np.pi/2+sx*up*q.uniform(.85, 1.15), n*l, 9-at*.8, 2)
    for m, (x, y, a) in enumerate(ends):
        for _ in range(3):
            f, b, z = fall.uniform(), fall.uniform(-1, 1), fall.uniform(.013, .021)*n
            c = np.array(OAK_LEAF[fall.integers(4)], float)*fall.uniform(.75, 1.25)
            if f > many*.62 or not (.02*n < x < .98*n and y > .03*n):
                continue
            g = 1+(np.asarray(tint, float)-1)*np.clip(.35+1.1*fall.uniform(), 0, 1.2)
            c = turned(np.clip(c, 0, 255), g)
            p, h = np.array([x, y])+fall.normal(0, 5, 2), a+b*1.2
            u, v = np.array([np.cos(h), np.sin(h)])*z*1.5, np.array([-np.sin(h), np.cos(h)])*z*.62
            d.polygon([tuple(e) for e in (p, p+u*.3+v, p+u*.7+v*.8, p+u, p+u*.7-v*.8, p+u*.3-v)], (*(int(min(255, e)) for e in c), 255))
    a = np.asarray(im.resize((N, N), Image.BOX), float)
    rgb, al = a[..., :3], a[..., 3:]
    body = np.where(al > 8, rgb*255/np.maximum(al, 1), np.array(WOOD)*1.1 if many < .3 else turned(np.array(OAK_LEAF[1])*.7, tint))
    return np.concatenate([np.clip(body, 0, 255), np.clip((al-50)*1.7, 0, 255)], 2)


@picture(6613)
def crown(**season):
    """A bough of oak or beech in June."""
    return leaves(91, 1750, .040, OAK_LEAF, CROWN, **season)


@picture(6614)
def hawthorn(blossom=(150, .008, (232, 226, 214)), **season):
    """The face of a hedge: hawthorn, bramble, a last flower."""
    return leaves(92, 2600, .040, HAW_LEAF, HEDGE, blossom=blossom, **season)


@picture(6619)
def thicket(many=1., **season):
    """The inside of a hedge, where one cannot look through: leaves over twigs over the dark."""
    return leaves(94, 3600, .046, HAW_LEAF, EVERY, twig=(74, 62, 48), ground=(30, 30, 20), fine=150, many=many, **season)


@picture(6621)
def apple(**season):
    """A bough of an apple tree in June."""
    return leaves(98, 1500, .044, [(102, 112, 52), (88, 100, 46), (120, 128, 62), (78, 90, 42)], CROWN, **season)


@picture(6615)
def gorse(blossom=(620, .011, (246, 200, 32))):
    """Gorse on the chalk, in flower the year round, as the saying has it."""
    return leaves(93, 2400, .034, [(70, 88, 38), (54, 74, 34), (84, 98, 42)],
                  lambda x, y: np.clip(1.5-((x-.5)**2/.14+(y-.58)**2/.12), 0, 1)*(y < .97), blossom=blossom)


@picture(6616)
def bark():
    """Oak bark and ash bark: ridges, moss on the weather side."""
    r = np.abs(cloud(95, 1.9, 3, 120, (.22, 1)))
    c = mix(flat((66, 58, 48)), (128, 116, 98), step(r, .25, 1.5))
    c = mix(c, (92, 104, 58), step(cloud(96, 2, 1, 60), .9, 2.1)*.55)
    return mix(c, (36, 31, 27), step(.17-r, 0, .15)*.8)


@picture(6617)
def parsley(grass=((96, 118, 50), (112, 126, 58), (80, 100, 42), (132, 138, 80)), tall=1., stalks=9, flower=(244, 243, 230), stalk=(92, 116, 56), low=()):
    """Tall grass and cow parsley for the verges. low: small flowers between the grass (how many, colour)."""
    grass, stalk = np.array(grass)*.80, np.array(stalk)*.84                     # a card stands in the full light: as bright as the turf behind it, not brighter
    from PIL import ImageDraw
    k, r = 2, rng(97)
    im = Image.new('RGBA', (N*k, N*k), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    for n in range(330):
        x, h, b = r.uniform(.03, .97), r.uniform(.25, .72)*tall, r.normal(0, .09)
        c = np.array(grass[r.integers(4)])*(.6+.5*n/330)
        w = r.uniform(3, 6)
        pts = [(x+b*t*t, 1-h*t) for t in np.linspace(0, 1, 7)]
        for (a, e), (a1, e1), t in zip(pts, pts[1:], np.linspace(1, .15, 6)):
            d.line([a*N*k, e*N*k, a1*N*k, e1*N*k], (*(int(q) for q in c), 255), max(2, int(w*t)))
    for n, col in low:
        for _ in range(n):
            x, y, s = r.uniform(.08, .92), 1-r.uniform(.10, .26), r.uniform(7, 12)
            for a in np.linspace(0, 2*np.pi, 6)[:-1]:
                q, p = x*N*k+np.cos(a)*s*.8, y*N*k+np.sin(a)*s*.6
                d.ellipse([q-s*.6, p-s*.55, q+s*.6, p+s*.55], (*(int(e*r.uniform(.9, 1)) for e in col), 255))
    for j in range(9):
        x, h, b = r.uniform(.1, .9), r.uniform(.68, .93), r.normal(0, .05)
        on = j < stalks
        if on:
            d.line([(x*N*k, N*k), ((x+b)*N*k, (1-h)*N*k)], (*(int(e) for e in stalk), 255), 6)
        for _ in range(9):
            u, v = x+b+r.normal(0, .035), 1-h-r.uniform(0, .05)
            if on:
                d.line([((x+b)*N*k, (1-h+.05)*N*k), (u*N*k, v*N*k)], (*(int(min(255, e*1.15)) for e in stalk), 255), 3)
            for _ in range(16):
                p, q, s = u+r.normal(0, .013), v+r.normal(0, .005), r.uniform(2, 5)
                if on:
                    d.ellipse([p*N*k-s, q*N*k-s, p*N*k+s, q*N*k+s], (*(int(e*r.uniform(.86, 1)) for e in flower), 255))
    a = np.asarray(im.resize((N, N), Image.BOX), float)
    rgb, al = a[..., :3], a[..., 3:]
    return np.concatenate([np.where(al > 8, np.clip(rgb*255/np.maximum(al, 1), 0, 255), np.array(grass[2])*.9), np.clip((al-60)*2.2, 0, 255)], 2)


@picture(6610)
def signs():
    """Fingers and plates of the lanes: what the painter of the county council wrote in 1997."""
    from PIL import ImageDraw, ImageFont
    im = Image.new('RGB', (N, N), (244, 243, 236))
    d = ImageDraw.Draw(im)

    def text(x0, y0, x1, y1, words, size, fill=(18, 18, 20), back=None, frame=None, face='arialbd.ttf'):
        if back:
            d.rounded_rectangle((x0, y0, x1, y1), 7, back, frame, 4 if frame else 0)
        f = ImageFont.truetype(face, size)
        lines = words.split('\n')
        for k, w in enumerate(lines):
            d.text(((x0+x1)/2, (y0+y1)/2+(k-(len(lines)-1)/2)*size*1.12), w, fill, f, anchor='mm')
    white, black, green = (244, 243, 236), (18, 18, 20), (0, 88, 54)
    for k, w in enumerate(('KINGSMERE  \u00be', 'ST BRIDE\u2019S CHURCH', 'WEND SANDS  \u00bd', 'WEND MILL  \u00bc', 'PIPPIN FOLD  \u00bc', 'BELLWEATHER PT  \u00bc', 'NORTHWATCH  \u00bd', 'HOME FARM')):
        y = 4+k*32
        d.rectangle((0, y, 256, y+28), white, black, 2)
        text(0, y, 256, y+28, w, 20)
    text(262, 4, 508, 126, 'A37\nKingsmere', 44, white, green, white)
    text(262, 134, 508, 256, 'KINGSMERE\nPlease drive carefully', 22, black, white, black)
    d.text((385, 238), 'Twinned with nobody', (18, 18, 20), ImageFont.truetype('ariali.ttf', 13), anchor='mm')
    text(4, 264, 126, 386, 'P', 96, white, (0, 70, 150), white)
    d.polygon([(195, 268), (252, 372), (138, 372)], (190, 20, 24))
    d.polygon([(195, 292), (232, 360), (158, 360)], white)
    d.line([(180, 352), (186, 326), (204, 322), (208, 304)], black, 8)                       # the bend
    d.polygon([(208, 296), (199, 312), (217, 312)], black)
    text(262, 264, 508, 326, 'Private road to\nCroft Manor', 25, black, white, black)
    text(262, 334, 508, 386, 'Beware of the butler', 23, (150, 20, 20), white, black)
    for k in range(4):                                                                    # black and white chevrons
        x = 4+k*64
        d.rectangle((x, 394, x+64, 446), black)
        d.polygon([(x+8, 394), (x+34, 394), (x+58, 420), (x+34, 446), (x+8, 446), (x+32, 420)], white)
    text(262, 394, 508, 446, 'Free range eggs\n60p a half dozen', 20, black, (232, 214, 160), black, 'comicbd.ttf')
    text(4, 454, 250, 508, 'Beach car park', 27, white, (110, 62, 28), white)
    text(262, 454, 508, 508, 'Unfenced cliff', 27, black, (250, 214, 30), black)
    return np.asarray(im, float)


ROUND = dict(thirty=(4, 4, 124, 124), free=(132, 4, 252, 124), most=(4, 132, 124, 252), summit=(132, 132, 380, 188), slow=(4, 312, 508, 452))


@picture(6625)
def road_signs():
    """Speed, for those who have too much of it: round plates, two square ones, and a word for the road itself. Cut out."""
    from PIL import ImageDraw, ImageFont
    k = 4
    im = Image.new('RGBA', (N*k, N*k), (150, 150, 146, 0))
    d = ImageDraw.Draw(im)
    white, black, red = (240, 239, 232, 255), (18, 18, 20, 255), (188, 18, 22, 255)

    def words(box_, lines, size, fill=black, face='arialbd.ttf'):
        f = ImageFont.truetype(face, size*k)
        x, y = (box_[0]+box_[2])/2*k, (box_[1]+box_[3])/2*k
        for n, w in enumerate(lines):
            d.text((x, y+(n-(len(lines)-1)/2)*size*1.08*k), w, fill, f, anchor='mm')
    disc = lambda b, fill, r=0: d.ellipse([(b[0]+r)*k, (b[1]+r)*k, (b[2]-r)*k, (b[3]-r)*k], fill)
    disc(ROUND['thirty'], red); disc(ROUND['thirty'], white, 15); words(ROUND['thirty'], ['30'], 66)
    b = ROUND['free']
    disc(b, black); disc(b, white, 3)
    d.line([(b[0]+22)*k, (b[3]-22)*k, (b[2]-22)*k, (b[1]+22)*k], black, 21*k)
    for name, lines, size in (('most', ['Max', 'speed', '40'], 33), ('summit', ['Blind summit'], 34)):
        b = ROUND[name]
        d.rounded_rectangle([v*k for v in b], 7*k, white, black, 4*k)
        words((b[0], b[1]+2, b[2], b[3]+2), lines, size)
    # SLOW, drawn wide here and laid long on the road; the wheels have been over it.
    b = ROUND['slow']
    words((b[0], b[1]+4, b[2], b[3]+4), ['SLOW'], 168, (226, 224, 212, 255))
    a = np.asarray(im.resize((N, N), Image.BOX), float)
    worn = step(cloud(6625, 1.4, 6, 160)+.9, -.2, .5)
    al = a[..., 3]*np.where(np.arange(N)[:, None] > 256, worn, 1)
    rgb = np.where(a[..., 3:] > 4, a[..., :3]*255/np.maximum(a[..., 3:], 1), 200)
    return np.concatenate([np.clip(rgb, 0, 255), al[..., None]], 2)


@picture(6626)
def hill_rock():
    """The mountain over the caves: grey-brown stone in thin beds, broken off in small steps, the colour of the set's wall
    (films/sets/home_gate.py). Nothing in it stands out, so that it does not repeat before one's eyes. Five metres."""
    bend = .007*cloud(661, 2.4, 2, 9)
    at = (np.rint((V+bend)*N).astype(int) % N, np.rint(U*N).astype(int) % N)
    plates = 0.
    for k, (low, thin) in enumerate(((3, .30), (7, .26), (16, .24))):                             # plates of three sizes, each with a broken edge
        q = cloud(671+k, 1.7, low, low*9, (thin, 1.))[at]+.35*cloud(675+k, 1.2, 20, 160)
        plates = plates+(.40*q+.60*np.clip((q-np.floor(q/.9)*.9)/.9*1.6, 0, 1)*.9+np.floor(q/.9)*.55)*(.62, .52, .40)[k]
    plates = (plates-plates.mean())/plates.std()
    grain = cloud(664, .8, 40, 256)
    high = plates+.10*grain
    gy, gx = np.gradient(ndimage.gaussian_filter(high, .7, mode='wrap'))
    c = mix(flat((97, 93, 85)), (120, 116, 107), step(plates, .4, 2.2)*.55)
    c = mix(c, (76, 72, 66), step(-plates, .5, 2.2)*.6)
    c = mix(c, (106, 92, 74), step(cloud(665, 1.6, 4, 40, (.5, 1.)), .5, 2.)*.40)                  # rust
    c = mix(c, (94, 101, 101), step(cloud(666, 1.6, 4, 40, (.5, 1.)), .4, 2.)*.45)                 # and the blue of the old rock beside it
    c *= np.clip(1+gy*.56+gx*.18, .52, 1.45)[..., None]                                      # light from above on every edge
    crack = np.exp(-(cloud(667, 1.9, 4, 90, (.35, 1.))[at]/.035)**2)*step(cloud(668, 1.6, 4, 40), .1, 1.2)
    c = mix(c, (42, 40, 38), crack*.75)
    return c*(1+.035*grain[..., None])


@picture(6618)
def coach_signs():
    """The board over the coach house and what hangs beside its doors."""
    from PIL import ImageDraw, ImageFont
    im = Image.new('RGB', (N, N), (24, 58, 44))
    d = ImageDraw.Draw(im)
    f = lambda name, size: ImageFont.truetype(name, size)
    d.rectangle((6, 6, 505, 121), None, (214, 178, 92), 4)
    d.text((256, 50), 'CROFT COACH HOUSE', (232, 204, 128), f('georgiab.ttf', 37), anchor='mm')
    d.text((256, 95), 'Repairs, respray, no questions', (226, 220, 200), f('georgiai.ttf', 25), anchor='mm')
    d.rectangle((0, 128, 256, 384), (228, 222, 204))                                            # the clock in the little tower
    d.ellipse((14, 142, 242, 370), (246, 244, 236), (30, 32, 34), 9)
    for k in range(12):
        a = k*np.pi/6
        d.line([(128+94*np.sin(a), 256-94*np.cos(a)), (128+(78 if k % 3 else 66)*np.sin(a), 256-(78 if k % 3 else 66)*np.cos(a))], (30, 32, 34), 8 if k % 3 == 0 else 5)
    for a, l, w in ((np.radians(312), 52, 12), (np.radians(138), 80, 7)):
        d.line([(128, 256), (128+l*np.sin(a), 256-l*np.cos(a))], (30, 32, 34), w)
    d.rectangle((262, 128, 512, 250), (236, 232, 218), (30, 30, 30), 3)
    d.multiline_text((387, 189), 'Days without\nexplosions: 2', (30, 30, 30), f('arialbd.ttf', 30), anchor='mm', align='center')
    boards = mix(flat((40, 82, 62)), (36, 75, 57), step(cloud(181, 1.8, 2, 120, (.2, 1)), -1, 1.6))     # painted boards for the doors
    a = np.asarray(im, float).copy()
    a[256:, 256:] = boards[256:, 256:]
    for k in range(6):
        x = 256+int(k*256/6)
        a[256:, x:x+3] = (18, 38, 30)
    return a


# Places on the picture of signs: u0 v0 u1 v1 in pixels.
PLATES = {k: (0, 4+32*i, 256, 32+32*i) for i, k in enumerate(('kingsmere', 'church', 'sands', 'mill', 'fold', 'light', 'post', 'farm'))}
PLATES.update(a37=(262, 4, 508, 126), town=(262, 134, 508, 256), park=(4, 264, 126, 386), bend=(136, 266, 254, 374), manor=(262, 264, 508, 326), butler=(262, 334, 508, 386),
              chevron=(4, 394, 260, 446), eggs=(262, 394, 508, 446), beach=(4, 454, 250, 508), cliff=(262, 454, 508, 508), white=(200, 6, 214, 10), black=(12, 396, 16, 440), blank=(120, 262, 134, 264))


def pressed(a, cache, thin=False):
    """A picture as the game's kind of file, BC7 with six mips; what was pressed before comes out of the cache. thin: grass,
    which gets lost in the distance; leaves keep their share of the picture there."""
    key = Path(cache)/(hashlib.sha1(a.tobytes()+bytes(a.shape[2])+b'thin'*thin).hexdigest()+'.dds') if cache else None
    if key and key.exists():
        return key.read_bytes()
    with tempfile.TemporaryDirectory() as tmp:
        src = Path(tmp)/'p.png'
        Image.fromarray(a).save(src)
        subprocess.run([str(TEXCONV), '-nologo', '-y', '-f', 'BC7_UNORM', '--ignore-srgb', '-m', '6', *(['-sepalpha'] if a.shape[2] == 4 else []), *(['-keepcoverage', '.5'] if a.shape[2] == 4 and not thin else []),
                        '-o', tmp, str(src)], check=True, stdout=subprocess.PIPE)
        data = next(p for p in Path(tmp).iterdir() if p.suffix.lower() == '.dds').read_bytes()
    assert len(data) == 349588 and data[84:88] == b'DX10' and struct.unpack_from('<I', data, 128)[0] == 98 and struct.unpack_from('<I', data, 28)[0] == 6, len(data)
    if key:
        key.parent.mkdir(parents=True, exist_ok=True)
        key.write_bytes(data)
    return data


def press(folder, ids=None, cache=None):
    """The pictures of the level and those of the seasons."""
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    out = {}
    when, how = seasons()
    thin = {6617}.union(f for _, f in when[6617])
    old = {867, 3041}                                                          # the player's own files: never written here
    for i, f in [*NAMES.items(), *how.items()]:
        if ids and i not in ids:
            continue
        out[i] = a = np.clip(f(), 0, 255).astype('u1')
        (folder/f'{i}.DDS').write_bytes(pressed(a, cache, i in thin))
    return out


# ---------------------------------------------------------------------------------------------- the year
def day(month, d):
    return [0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334][month-1]+d-1


WOOD = (84, 72, 58)
RED = (150, 24, 20)
# Files beside the pictures of the level, numbered from 6700: who wears them and from which day on. src/country_season.inl lays
# them into the picture's place when the day comes. The trees keep the dates and colours of the town's (year_air.h, leaves).
YEAR = {
    6613: [(day(3, 28), lambda: crown(many=.10, tint=(1.25, 1.45, .8), twig=WOOD, fine=120)), (day(4, 14), lambda: crown(many=.42, tint=(1.22, 1.40, .78), twig=WOOD, fine=120)),
           (day(4, 28), lambda: crown(many=.78, tint=(1.18, 1.33, .75))), (day(5, 18), lambda: crown(tint=(1.05, 1.12, .84))), (day(6, 14), 6613),
           (day(9, 18), lambda: crown(tint=(1.02, .93, .70))), (day(10, 4), lambda: crown(many=.95, tint=(1.55, 1.02, .50))), (day(10, 20), lambda: crown(many=.76, tint=(2.1, 1.05, .38))),
           (day(11, 5), lambda: crown(many=.46, tint=(2.2, .95, .31), twig=WOOD, fine=80)), (day(11, 20), lambda: crown(many=.16, tint=(2.0, .82, .32), twig=WOOD, fine=120)),
           (day(12, 5), lambda: crown(many=0., twig=WOOD, fine=140))],
    6614: [(day(3, 14), lambda: hawthorn((420, .008, (238, 238, 232)), many=.22, tint=(1.2, 1.4, .8), twig=WOOD, fine=110)), (day(4, 8), lambda: hawthorn(None, many=.82, tint=(1.15, 1.32, .78))),
           (day(5, 6), lambda: hawthorn((1500, .009, (240, 238, 228)), tint=(1.05, 1.1, .85))), (day(6, 5), 6614), (day(9, 1), lambda: hawthorn(None, tint=(.95, .88, .75), berries=(330, .0065, RED))),
           (day(10, 12), lambda: hawthorn(None, many=.80, tint=(1.7, 1.02, .45), berries=(420, .0065, RED))), (day(11, 8), lambda: hawthorn(None, many=.36, tint=(1.9, .85, .36), berries=(420, .0065, RED), twig=WOOD, fine=90)),
           (day(12, 1), lambda: hawthorn(None, many=.10, tint=(.8, .85, .7), berries=(160, .006, RED), twig=WOOD, fine=130))],
    6619: [(day(3, 14), lambda: thicket(.35, tint=(1.1, 1.25, .8))), (day(4, 8), lambda: thicket(.9, tint=(1.1, 1.25, .8))), (day(5, 20), 6619), (day(10, 12), lambda: thicket(.85, tint=(1.6, 1.0, .46))),
           (day(11, 8), lambda: thicket(.45, tint=(1.7, .85, .40))), (day(12, 1), lambda: thicket(.16, tint=(.75, .8, .62)))],
    6621: [(day(4, 4), lambda: apple(many=.30, tint=(1.2, 1.35, .8), twig=WOOD, fine=100)), (day(4, 25), lambda: apple(many=.55, tint=(1.15, 1.3, .8), blossom=(1500, .013, (246, 226, 226)))),
           (day(5, 18), lambda: apple(tint=(1.05, 1.1, .85))), (day(6, 14), 6621), (day(8, 20), lambda: apple(tint=(1., .92, .75), berries=(70, .021, (176, 48, 34)))),
           (day(10, 14), lambda: apple(many=.72, tint=(1.8, 1.1, .42), berries=(12, .021, (176, 48, 34)))), (day(11, 8), lambda: apple(many=.18, tint=(1.8, .9, .36), twig=WOOD, fine=100)),
           (day(12, 1), lambda: apple(many=0., twig=WOOD, fine=130))],
    6615: [(day(3, 20), lambda: gorse((1700, .012, (248, 204, 34)))), (day(6, 5), 6615), (day(11, 1), lambda: gorse((160, .010, (240, 194, 40))))],
    # Barley: drilled in October, green by May, cut on 10 August (src/city_sound_land.inl hears the same day).
    6606: [(day(4, 28), lambda: barley((86, 112, 44), (142, 160, 78), (72, 96, 40), (168, 182, 108))), (day(6, 8), 6606), (day(7, 4), lambda: barley((172, 134, 62), (226, 190, 108), (150, 118, 58), (240, 216, 148))),
           (day(8, 10), nothing)],
    6622: [(day(3, 20), lambda: drilled(.95, 16)), (day(4, 28), 6622), (day(8, 10), stubble), (day(9, 26), plough), (day(10, 18), drilled), (day(11, 12), lambda: drilled(.38))],
    # The two ploughlands grow roots; the plough goes over them in autumn, and they lie open till March.
    6607: [(day(4, 6), drilled), (day(4, 26), lambda: roots(.35)), (day(5, 24), lambda: roots(.75)), (day(6, 24), lambda: roots(1.1)), (day(9, 7), 6607)],
    6608: [(day(3, 10), lambda: sward((88, 116, 42), (128, 150, 62))), (day(4, 20), lambda: sward((92, 118, 44), (138, 156, 70), .12, ((900, 1.7, (246, 214, 40)), (420, 1.5, (244, 244, 236))), 1.)),
           (day(5, 22), lambda: sward((110, 122, 54), (160, 160, 88), .40, ((420, 1.6, (246, 214, 40)), (300, 1.4, (188, 92, 98)), (300, 1.4, (244, 244, 236))), 1.)), (day(6, 10), 6608),
           (day(8, 1), lambda: sward((94, 118, 44), (134, 150, 64))), (day(11, 20), lambda: sward((96, 106, 50), (138, 138, 76), .30))],
    6617: [(day(2, 25), lambda: parsley(((104, 134, 52), (128, 152, 66), (90, 118, 44), (150, 156, 84)), .50, 0, low=((26, (240, 226, 130)),))), (day(4, 24), 6617),
           (day(7, 14), lambda: parsley(((158, 148, 84), (184, 168, 104), (120, 126, 60), (196, 180, 122)), 1., 7, (124, 94, 62), (142, 116, 72))),
           (day(9, 18), lambda: parsley(((124, 128, 62), (156, 142, 84), (104, 114, 52), (166, 148, 96)), .72, 3, (96, 74, 52), (112, 90, 60))),
           (day(11, 18), lambda: parsley(((122, 118, 66), (150, 132, 84), (100, 106, 54), (160, 140, 92)), .42, 2, (84, 68, 50), (98, 80, 56)))],
    # Two pictures of the old level that know only June: the wood round the manor, and all its turf.
    867: [(day(4, 6), lambda: sapling(.30, (1.25, 1.45, .8))), (day(4, 28), 867), (day(10, 8), lambda: sapling(.95, (1.6, 1.02, .48))), (day(10, 27), lambda: sapling(.62, (2.1, 1., .36))),
          (day(11, 14), lambda: sapling(.20, (2.0, .82, .32))), (day(12, 5), lambda: sapling(0.))],
    3041: [(day(3, 6), lambda: turf(((92, 104, 48), (106, 118, 54), (122, 130, 66), (158, 148, 92)), (3, 5, 3, 1.4), (97, 109, 46))), (day(4, 6), 3041),
           (day(10, 20), lambda: turf(((92, 104, 46), (108, 118, 52), (124, 128, 64), (158, 146, 90)), (3, 5, 3, 1.8), (101, 111, 48))),
           (day(11, 25), lambda: turf(((84, 94, 48), (102, 108, 56), (126, 124, 72), (172, 158, 108)), (3, 4, 3, 3), (107, 112, 67), long_=.8))],
}


def seasons():
    """({picture: [(day, file)]}, {file: how it is painted}); files are counted from 6700 in the order above."""
    when, how, n = {}, {}, 6700
    for p, list_ in YEAR.items():
        for d, f in list_:
            if not isinstance(f, int):
                how[n], f, n = f, n, n+1
            when.setdefault(p, []).append((d, f))
    return when, how


if __name__ == '__main__':
    pics = press(sys.argv[1], cache=os.environ.get('TRR_PRESSED'))
    n, across = 200, 9
    sheet = Image.new('RGB', (across*n, (len(pics)+across-1)//across*n), (120, 110, 130))
    for k, (i, a) in enumerate(pics.items()):
        im = Image.fromarray(a).convert('RGBA').resize((n-4, n-4))
        sheet.paste(im, (k % across*n, k//across*n), im)
    sheet.save(sys.argv[2])
    print(len(pics), 'pictures')
