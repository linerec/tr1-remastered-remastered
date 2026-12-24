"""The cellarer's book of St Francis' Folly, for before_folly.film. 0 the back of the open book, x to the reader's right, z away from him, the pages look up.

Clips: open (lies open), page (one leaf goes over, 1.6 s), shut (the left half folds over the right, 1.2 s: the lid with the title is on top).
The writing and the drawing are done here by program; the words are ours, the thing in three parts is drawn after nobody's picture.
"""
import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

from setkit import tiling

SIDE = 1024
WIDE, DEEP, THICK = .165, .235, .017
FONTS = os.path.join(os.environ.get('WINDIR', r'C:\Windows'), 'Fonts')
LEFT = ['Item, candles, eleven.', 'Item, fish, as yesterday.', 'Item, for the cat, fish, as', 'yesterday.', '', 'A mason went down to see', 'what this house stands on.', 'He has not sent his bill.', '',
        'It stands on another house.']
RIGHT = ['At the bottom lies one Tihocan,', 'who had a country once, and a', 'third part of a thing that is', 'better left in thirds.']
LAST = 'We have moved the wine.'


def paper(seed):
    n = SIDE
    a, b = tiling(n, seed, 2.4, 1, 40), tiling(n, seed+1, 1., 20, 500)
    c = np.array([214, 196, 158], np.float32)*(1+.035*a[..., None]+.02*b[..., None])
    y, x = np.mgrid[0:n, 0:n]/n
    edge = np.minimum(np.minimum(x, 1-x), np.minimum(y, 1-y))
    c = c*(1-.30*np.exp(-edge/.035)[..., None]*(1+.5*a[..., None]))
    return Image.fromarray(np.clip(c, 0, 255).astype(np.uint8))


def ink(im, lines, x0, y0, size, step, seed):
    """Written with a pen: a hand of its own font, each word a little off the line."""
    r = np.random.default_rng(seed)
    f = ImageFont.truetype(os.path.join(FONTS, 'segoesc.ttf'), size)
    lay = Image.new('L', im.size, 0)
    d = ImageDraw.Draw(lay)
    for i, l in enumerate(lines):
        x = x0+r.uniform(-4, 6)
        for w in l.split(' '):
            d.text((x, y0+i*step+r.uniform(-3, 3)), w, font=f, fill=int(r.uniform(190, 245)))
            x += d.textlength(w+' ', font=f)
    return stain(im, lay)


def stain(im, lay):
    lay = lay.filter(ImageFilter.GaussianBlur(.8))
    m = np.asarray(lay, np.float32)[..., None]/255
    m = m*(.82+.18*np.clip(tiling(SIDE, 77, 1.5, 4, 200)[..., None]*.5+.6, 0, 1))
    return Image.fromarray(np.clip(np.asarray(im, np.float32)*(1-m)+np.array([46, 28, 16], np.float32)*m, 0, 255).astype(np.uint8))


def drawing(im):
    """A ring in three parts, each with its own pattern, drawn by somebody who counts for a living: with numbers of paces beside it."""
    lay = Image.new('L', im.size, 0)
    d = ImageDraw.Draw(lay)
    cx, cy = 512, 700
    for k in range(3):
        a0, a1 = 96+k*120, 96+k*120+104
        for R in (214, 206, 150, 143):
            d.arc((cx-R, cy-R, cx+R, cy+R), a0, a1, fill=230, width=4)
        for a in (a0, a1):
            c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
            d.line((cx+143*c, cy+143*s, cx+214*c, cy+214*s), fill=230, width=4)
        for j in range(9):
            a = math.radians(a0+8+j*11)
            c, s = math.cos(a), math.sin(a)
            if k == 0:
                d.line((cx+158*c, cy+158*s, cx+198*c, cy+198*s), fill=210, width=5)
            elif k == 1:
                d.ellipse((cx+178*c-9, cy+178*s-9, cx+178*c+9, cy+178*s+9), outline=220, width=4)
            else:
                b = math.radians(a0+8+j*11+5)
                d.line((cx+160*c, cy+160*s, cx+196*math.cos(b), cy+196*math.sin(b)), fill=210, width=4)
        a = math.radians(a0+52)
        d.line((cx+226*math.cos(a), cy+226*math.sin(a), cx+262*math.cos(a), cy+262*math.sin(a)), fill=200, width=3)
    for q in (26, 60):
        d.ellipse((cx-q, cy-q, cx+q, cy+q), outline=220, width=4)
    for j in range(12):
        a = math.radians(j*30)
        d.line((cx+60*math.cos(a), cy+60*math.sin(a), cx+(96 if j % 4 else 118)*math.cos(a), cy+(96 if j % 4 else 118)*math.sin(a)), fill=215, width=4)
    f = ImageFont.truetype(os.path.join(FONTS, 'segoesc.ttf'), 40)
    for t, x, y in (('j', 770, 520), ('ij', 246, 760), ('iij', 742, 900)):
        d.text((x, y), t, font=f, fill=220)
    return stain(im, lay)


def lid():
    n = SIDE
    a, b = tiling(n, 5, 1.8, 2, 200), tiling(n, 6, 1.1, 30, 500)
    c = np.array([58, 26, 18], np.float32)*(1+.18*a[..., None]+.10*b[..., None])
    y, x = np.mgrid[0:n, 0:n]/n
    edge = np.minimum(np.minimum(x, 1-x), np.minimum(y, 1-y))
    c = c+np.array([60, 40, 26], np.float32)*(np.exp(-edge/.018)*(1+.6*a))[..., None]*.6
    im = Image.fromarray(np.clip(c, 0, 255).astype(np.uint8))
    d = ImageDraw.Draw(im)
    gold = (176, 134, 66)
    for i, (t, s) in enumerate((('THE', 54), ("CELLARER'S", 104), ('BOOK', 104))):
        d.text((n/2, 300+i*110-(20 if i == 0 else 0)), t, font=ImageFont.truetype(os.path.join(FONTS, 'georgia.ttf'), s), fill=gold, anchor='mm')
    d.text((n/2, 720), "ST FRANCIS' FOLLY", font=ImageFont.truetype(os.path.join(FONTS, 'georgia.ttf'), 58), fill=gold, anchor='mm')
    d.rectangle((70, 70, n-70, n-70), outline=gold, width=5)
    return np.asarray(im), np.clip(.5+.14*a+.05*b, 0, 1)


def slab(M, bone, x0, x1, y0, y1, top, side, under=None):
    """A box of the book: its top carries a whole picture, x to the right, z up the picture."""
    z0, z1 = -DEEP/2, DEEP/2
    M.mesh([(x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1)], [(0, 1, 2), (0, 2, 3)], top, uv=[(0, 1), (1, 1), (1, 0), (0, 0)], bone=bone)
    M.mesh([(x0, y0, z1), (x1, y0, z1), (x1, y0, z0), (x0, y0, z0)], [(0, 1, 2), (0, 2, 3)], under or side, uv=[(1, 0), (0, 0), (0, 1), (1, 1)], bone=bone)
    V = [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0), (x1, y0, z1), (x0, y0, z1), (x0, y1, z1), (x1, y1, z1), (x0, y0, z1), (x0, y0, z0), (x0, y1, z0), (x0, y1, z1), (x1, y0, z0), (x1, y0, z1), (x1, y1, z1), (x1, y1, z0)]
    M.mesh(V, [(i, i+j, i+j+1) for i in (0, 4, 8, 12) for j in (1, 2)], side, bone=bone, smooth_=0)


def build(M):
    left = ink(paper(21), LEFT, 90, 90, 50, 84, 1)
    right = drawing(ink(ink(paper(31), RIGHT, 84, 80, 50, 84, 2), [LAST], 220, 930, 44, 60, 3))
    cover, high = lid()
    M.material('left', np.asarray(left), rough=.9)
    M.material('right', np.asarray(right), rough=.9)
    M.material('plain', np.asarray(paper(41)), rough=.9)
    M.material('lid', cover, high=high, rough=.45, relief=.0012, metres=DEEP)
    M.material('edge', (.52, .45, .33), rough=.95)
    M.material('hide', (.045, .012, .008), rough=.5)
    M.bone('half_l', at=(0, 0, 0))
    M.bone('half_r', at=(0, 0, 0))
    M.bone('leaf', at=(0, THICK+.0004, 0))
    slab(M, 'half_l', -WIDE, -.002, .003, THICK, 'left', 'edge')
    slab(M, 'half_r', .002, WIDE, .003, THICK, 'right', 'edge')
    slab(M, 'half_l', -WIDE-.004, 0, 0, .003, 'hide', 'hide', under='lid')
    slab(M, 'half_r', 0, WIDE+.004, 0, .003, 'hide', 'hide', under='hide')
    n = 9                                                    # the leaf that goes over, a little bent
    x = np.linspace(.002, WIDE, n)
    for side, m, y in ((1, 'right', .0003), (-1, 'plain', -.0003)):
        V = np.stack([np.stack([x, y+.006*np.sin(np.linspace(0, math.pi, n)), np.full(n, z)], 1) for z in (-DEEP/2, DEEP/2)]).reshape(-1, 3)
        F = [(i, i+1, n+i+1) for i in range(n-1)]+[(i, n+i+1, n+i) for i in range(n-1)]
        uv = np.stack([np.tile((x-.002)/(WIDE-.002), 2), np.repeat([1, 0], n)], 1)
        M.mesh(V, F if side > 0 else np.asarray(F)[:, ::-1], m, uv=uv, bone='leaf')
    up = (0, 0, 1.)
    M.turns('open', {'leaf': [(0, 0, up), (1, 0, up)]})
    M.turns('page', {'leaf': [(0, 0, up), (1.6, 178, up)]})
    M.turns('shut', {'half_l': [(0, 0, up), (1.1, -180, up)], 'leaf': [(0, 0, up), (1.1, 0, up)]})
