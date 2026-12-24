"""The book on her face, for telephone.film: open, its pages down. 0 0 0 in the fold underneath, where her nose is; x across both halves, z up the page.
Its two halves hang like a roof (24 degrees each). Clips: on_face (it breathes with her, 3.8 s), slides (it comes off to her left, .9 s). The title is ours."""
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFont

from modelkit import qaxis
from setkit import tiling

SIDE = 1024
WIDE, DEEP, THICK = .128, .198, .013
FONTS = os.path.join(os.environ.get('WINDIR', r'C:\Windows'), 'Fonts')


def lid(front):
    n = SIDE
    a, b = tiling(n, 5, 1.8, 2, 200), tiling(n, 6, 1.1, 30, 500)
    c = np.array([26, 66, 62], np.float32)*(1+.12*a[..., None]+.12*b[..., None])
    y, x = np.mgrid[0:n, 0:n]/n
    edge = np.minimum(np.minimum(x, 1-x), np.minimum(y, 1-y))
    c = c+np.array([96, 88, 66], np.float32)*(np.exp(-edge/.012)*(1+.7*a))[..., None]*.5
    im = Image.fromarray(np.clip(c, 0, 255).astype(np.uint8))
    if front:
        d, gold = ImageDraw.Draw(im), (196, 160, 92)
        f = lambda s: ImageFont.truetype(os.path.join(FONTS, 'georgia.ttf'), s)
        for t, s, h in (('A SHORT HISTORY', 88, 250), ('OF', 50, 345), ('LONG JOURNEYS', 88, 440), ('VOLUME NINE', 50, 640)):
            d.text((n/2, h), t, font=f(s), fill=gold, anchor='mm')
        d.rectangle((64, 64, n-64, n-64), outline=gold, width=5)
        d.line((n/2-120, 560, n/2+120, 560), fill=gold, width=4)
    return np.asarray(im), np.clip(.5+.16*b+.06*a, 0, 1)


def page():
    """Lines one can see are print and nobody can read."""
    n = SIDE
    a, r = tiling(n, 9, 2., 1, 60), np.random.default_rng(3)
    im = Image.fromarray(np.clip(np.array([222, 208, 176], np.float32)*(1+.03*a[..., None]), 0, 255).astype(np.uint8))
    d = ImageDraw.Draw(im)
    for i in range(27):
        x = 110+(40 if i % 9 == 0 else 0)
        end = 910 if i % 9 != 8 else 480
        while x < end:
            w = r.uniform(18, 92)
            d.rectangle((x, 90+i*31, min(x+w, end), 99+i*31), fill=(108, 96, 78))
            x += w+14
    return np.asarray(im)


def build(M):
    c, h = lid(True)
    M.material('lid', c, high=h, rough=.62, relief=.0010, metres=DEEP)
    c, h = lid(False)
    M.material('back', c, high=h, rough=.62, relief=.0010, metres=DEEP)
    M.material('page', page(), rough=.92)
    M.material('edge', (.56, .50, .38), rough=.95)
    z0, z1 = -DEEP/2, DEEP/2
    flat = M.mesh
    for s, bone, cover in ((-1, 'half_l', 'back'), (1, 'half_r', 'lid')):
        M.bone(bone, at=(0, .012, 0), turn=tuple(qaxis((0, 0, 1.), np.radians(-24*s))))
        c, d = np.cos(np.radians(24)), s*np.sin(np.radians(24))
        roof = np.array([[c, -d, 0], [d, c, 0], [0, 0, 1.]])                             # (row vectors) corners are given as they lie at rest
        M.mesh = lambda V, *a, roof=roof, **k: flat(np.asarray(V, float)@roof+[0, .012, 0], *a, **k)
        x = np.linspace(.004, WIDE, 10)
        sag = .004*np.sin(np.linspace(0, np.pi, 10))                                     # the block of pages falls a little open
        P = np.concatenate([np.column_stack([s*x, -sag, np.full(10, z)]) for z in (z0+.004, z1-.004)])
        F = np.array([(i, i+1, 11+i) for i in range(9)]+[(i, 11+i, 10+i) for i in range(9)])
        M.mesh(P, F if s < 0 else F[:, ::-1], 'page', uv=np.column_stack([np.tile((x-.004)/(WIDE-.004), 2) if s > 0 else 1-np.tile((x-.004)/(WIDE-.004), 2), np.repeat([1., 0.], 10)]), bone=bone, flags=1)
        for z, side in ((z0+.004, -1), (z1-.004, 1)):
            V = np.concatenate([np.column_stack([s*x, -sag, np.full(10, z)]), np.column_stack([s*x, np.full(10, THICK), np.full(10, z)])])
            M.mesh(V, F, 'edge', bone=bone, flags=1)
        V = [(s*WIDE, 0, z0+.004), (s*WIDE, 0, z1-.004), (s*WIDE, THICK, z1-.004), (s*WIDE, THICK, z0+.004)]
        M.mesh(V, [(0, 1, 2), (0, 2, 3)], 'edge', bone=bone, flags=1)
        a, b = (0, s*(WIDE+.005))
        V = [(a, THICK+.0028, z0), (b, THICK+.0028, z0), (b, THICK+.0028, z1), (a, THICK+.0028, z1), (a, THICK, z0), (b, THICK, z0), (b, THICK, z1), (a, THICK, z1)]
        u = [(1, 0), (0, 0), (0, 1), (1, 1)] if s > 0 else [(0, 0), (1, 0), (1, 1), (0, 1)]
        M.mesh(V[:4], [(0, 1, 2), (0, 2, 3)], cover, uv=u, bone=bone, flags=1)
        M.mesh(V[4:], [(0, 2, 1), (0, 3, 2)], cover, uv=u, bone=bone, flags=1)
        for i, j in ((0, 1), (1, 2), (2, 3), (3, 0)):
            M.mesh([V[i], V[j], V[4+j], V[4+i]], [(0, 1, 2), (0, 2, 3)], cover, uv=[(.02, .02)]*4, bone=bone, flags=1)
    M.mesh = flat
    # the back, a strip of cloth over the fold
    a = np.linspace(-1, 1, 9)
    V = np.concatenate([np.column_stack([a*.010, .0285-.006*a*a, np.full(9, z)]) for z in (z0, z1)])
    F = [(i, i+1, 10+i) for i in range(8)]+[(i, 10+i, 9+i) for i in range(8)]
    M.mesh(V, F, 'back', uv=np.column_stack([np.tile(.3+.1*a, 2), np.repeat([0., 1.], 9)]), flags=1)
    t = np.arange(0, 3.8, 1/15)
    rows = np.tile(np.array(M.rest, float), (len(t), 1, 1))
    rows[:, 0, 1] = .0022*np.sin(2*np.pi*t/3.8)
    M.clip('on_face', rows, 15, loop=True)
