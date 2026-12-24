"""The crate Lara goes aboard in, for before_mines.film: planks, two battens, a sling for the crane, FISH and an arrow. 0 the middle of its foot, the front to +z.

Clips: shut; peep (a slat goes aside, 0.8 s); open (the lid goes up and over, 1.4 s). Spots: slit, ring.
"""
import math

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

from carpentry import Work
from setkit import tiling

SIDE = 512
X, Y, Z = .64, 1.06, .70                                     # half its width, its height, half its depth


def board(seed, tone=(150, 116, 74), text=()):
    n = SIDE
    g, f = tiling(n, seed, 1.6, 1, 200, (.10, 1.)), tiling(n, seed+1, 1., 20, 400)
    c = np.array(tone, np.float32)*(1+.17*g[..., None]+.06*f[..., None])
    im = Image.fromarray(np.clip(c, 0, 255).astype(np.uint8))
    if text:
        lay = Image.new('L', (n, n), 0)
        d = ImageDraw.Draw(lay)
        for t, x, y, s in text:
            if t == '^':
                d.polygon([(x, y-s), (x+s*.55, y-s*.25), (x+s*.2, y-s*.25), (x+s*.2, y+s*.6), (x-s*.2, y+s*.6), (x-s*.2, y-s*.25), (x-s*.55, y-s*.25)], fill=225)
            else:
                d.text((x, y), t, font=ImageFont.truetype('C:/Windows/Fonts/ariblk.ttf', s), fill=225, anchor='mm')
        m = np.asarray(lay.filter(ImageFilter.GaussianBlur(1.1)), np.float32)/255*np.clip(.75+.35*tiling(n, 9, 1.3, 10, 300), 0, 1)
        im = Image.fromarray(np.clip(np.asarray(im, np.float32)*(1-m[..., None])+np.array([24, 26, 34], np.float32)*m[..., None], 0, 255).astype(np.uint8))
    return np.asarray(im), np.clip(.5+.16*g, 0, 1)


def build(M):
    front, high = board(3, text=[('FISH', 256, 150, 118), ('THIS WAY UP', 226, 268, 44), ('^', 452, 262, 62), ('KINGSMERE', 256, 396, 36), ('KEEP COOL', 256, 442, 36)])
    plain, high2 = board(13)
    M.material('front', front, high=high, rough=.85, relief=.004, metres=1.3)
    M.material('plain', plain, high=high2, rough=.85, relief=.004, metres=1.)
    M.material('dark', (.02, .017, .013), rough=1.)
    M.material('rope', (.42, .33, .19), rough=.95)
    M.material('iron', (.10, .10, .10), rough=.5, metal=.6)
    M.bone('lid', at=(-X, Y, 0))
    M.bone('slat', at=(0, 0, 0))
    w, s = Work(), Work()
    k = 7
    h = Y/k
    for i in range(k):                                       # the front, board by board, its picture going on across them
        a, b = i*h+.004, (i+1)*h-.004
        q = s if i == 4 else w
        u = [(0, 1-a/Y), (1, 1-a/Y), (1, 1-b/Y), (0, 1-b/Y)]
        # looked at from +z x runs to the left
        q.add([(X, a, Z), (-X, a, Z), (-X, b, Z), (X, b, Z)], [(0, 1, 2), (0, 2, 3)], 'front', uv=u)
        for y0, y1, n_ in ((a, a, 0), (b, b, 1)):
            q.quad((X, y0, Z), (-X, y0, Z), (-X, y1, Z-.02), (X, y1, Z-.02), 'plain', both=True)
        for lo, hi in (((-X, a, -Z), (X, b, -Z+.02)), ((-X, a, -Z), (-X+.02, b, Z-.02)), ((X-.02, a, -Z), (X, b, Z-.02))):
            w.box(lo, hi, 'plain')
    a, b, d = X-.024, Y-.004, Z-.024                          # hollow: she sits in it, and through the slit one sees her eyes
    for q in (((-a, .02, -d), (a, .02, -d), (a, .02, d), (-a, .02, d)), ((-a, .02, -d), (-a, b, -d), (a, b, -d), (a, .02, -d)), ((-a, .02, -d), (-a, .02, d), (-a, b, d), (-a, b, -d)),
              ((a, .02, -d), (a, b, -d), (a, b, d), (a, .02, d))):
        w.quad(*q, 'dark', both=True)
    for i in range(k):                                        # and dark behind the front's boards
        if i != 4:
            w.quad((-a, i*h, d), (a, i*h, d), (a, (i+1)*h, d), (-a, (i+1)*h, d), 'dark', both=True)
    for x in (-X+.05, X-.05):
        w.box((x-.045, 0, Z), (x+.045, Y, Z+.022), 'plain')
        w.box((x-.045, 0, -Z-.022), (x+.045, Y, -Z), 'plain')
    for z in (-Z*.55, Z*.55):
        w.box((-X-.022, 0, z-.045), (-X, Y, z+.045), 'plain')
        w.box((X, 0, z-.045), (X+.022, Y, z+.045), 'plain')
        w.box((-X, -.06, z-.05), (X, 0, z+.05), 'plain')
    w.into_model(M, smooth_=0)
    s.into_model(M, bone='slat', smooth_=0)
    l = Work()
    for i in range(6):
        l.box((-X+i*2*X/6+.003, Y, -Z), (-X+(i+1)*2*X/6-.003, Y+.022, Z), 'plain')          # where it lies when it is shut: its hinge is at -X, Y
    for z in (-Z*.6, Z*.6):
        l.box((-X+.05, Y+.022, z-.045), (X-.05, Y+.042, z+.045), 'plain')
    l.into_model(M, bone='lid', smooth_=0)
    M.turns('shut', {'lid': [(0, 0, (0, 0, 1.)), (.1, 0, (0, 0, 1.))]})
    M.turns('open', {'lid': [(0, 0, (0, 0, 1.)), (.3, 5, (0, 0, 1.)), (1.4, 118, (0, 0, 1.))]})
    rows = np.tile(np.array(M.rest, float), (25, 1, 1))
    t = np.clip(np.arange(25)/19, 0, 1)
    rows[:, M.bone_names.index('slat'), 1] = -.085*t*t*(3-2*t)
    rows[:, M.bone_names.index('slat'), 2] = -.030*np.clip(t*5, 0, 1)          # behind the board under it
    M.clip('peep', rows, 30.)
    M.spot('slit', at=(.05, 4.93*h, Z-.02))
    M.spot('ring', at=(0, 2.15, 0))
