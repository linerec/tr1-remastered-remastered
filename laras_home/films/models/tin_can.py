"""Pierre's supper, for before_folly.film: an opened tin, its lid bent up, a knife left in it. 0 the middle of its foot. The firm and the label are ours."""
import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFont

from carpentry import Work
from setkit import tiling

SIDE = 512
R, H = .040, .112


def label(n=1024):
    F = lambda s, b='georgiab.ttf': ImageFont.truetype(os.path.join(os.environ.get('WINDIR', r'C:\Windows'), 'Fonts', b), s)
    im = Image.new('RGB', (n, n), (226, 208, 166))
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, n, 120), fill=(24, 52, 86)); d.rectangle((0, n-120, n, n), fill=(24, 52, 86))
    d.rectangle((0, 132, n, 144), fill=(176, 34, 26)); d.rectangle((0, n-144, n, n-132), fill=(176, 34, 26))
    for x in (n//4, 3*n//4):                                  # twice round
        d.text((x, 62), 'MAISON POTIRON', font=F(44), fill=(236, 220, 180), anchor='mm')
        d.text((x, 262), 'CASSOULET', font=F(84), fill=(150, 26, 20), anchor='mm')
        d.text((x, 336), 'pour un', font=F(46, 'georgiai.ttf'), fill=(60, 40, 26), anchor='mm')
        d.ellipse((x-150, 470, x+150, 690), fill=(120, 62, 30)); d.ellipse((x-128, 440, x+128, 560), fill=(70, 34, 18)); d.ellipse((x-112, 452, x+112, 546), fill=(206, 150, 84))
        r = np.random.default_rng(5)
        for _ in range(26):
            a, q = r.uniform(0, math.tau), r.uniform(0, .85)**.5
            u, v = x+100*q*math.cos(a), 498+38*q*math.sin(a)
            d.ellipse((u-13, v-8, u+13, v+8), fill=(238, 214, 170), outline=(160, 110, 60))
        for s in (-1, 1):
            d.ellipse((x+s*150-26, 540, x+s*150+26, 590), outline=(96, 48, 24), width=12)
        d.text((x, 770), 'Réchauffer. Saler.', font=F(42, 'georgiai.ttf'), fill=(60, 40, 26), anchor='mm')
        d.text((x, n-62), '420 g', font=F(44), fill=(236, 220, 180), anchor='mm')
    a = tiling(n, 3, 1.8, 2, 200)
    c = np.asarray(im, np.float32)*(1+.05*a[..., None])
    return np.clip(c, 0, 255).astype(np.uint8)


def build(M):
    M.material('label', label(), rough=.5)
    M.material('tin', (.55, .56, .57), rough=.28, metal=.9)
    M.material('beans', (.23, .075, .025), rough=.25)
    M.material('wood', (.11, .05, .025), rough=.5)
    k = 36
    a = np.linspace(0, math.tau, k)
    y = np.array([.004, H-.006])
    P = np.array([[(R*math.cos(q), h, R*math.sin(q)) for q in a] for h in y]).reshape(-1, 3)
    F = [f for i in range(k-1) for f in ((i, i+1, k+i+1), (i, k+i+1, k+i))]
    uv = np.array([[(i/(k-1), 1-j) for i in range(k)] for j in range(2)], float).reshape(-1, 2)
    M.mesh(P, F, 'label', uv=uv)
    w = Work()
    for h in (0, H-.007):
        w.lathe([(R, h), (R+.0018, h+.002), (R+.0018, h+.005), (R, h+.007)], 'tin', sides=k)
    w.lathe([(R-.001, H), (R-.0015, .055)], 'tin', sides=k)
    w.lathe([(R-.0015, .060), (.02, .064), (0, .062)], 'beans', sides=24)
    from setkit import ball
    V, G = ball(1)
    r = np.random.default_rng(2)
    for _ in range(16):
        q, s = r.uniform(0, math.tau), .031*r.uniform(0, 1)**.5
        w.add(V*(.0075, .004, .0045)+(s*math.cos(q), .064, s*math.sin(q)), G, 'beans')
    lid = Work()
    t = np.linspace(0, math.tau, 29)[:-1]
    ring = np.stack([(R-.003)*np.cos(t), 0*t, (R-.003)*np.sin(t)+R-.003], 1)
    lid.add(np.concatenate([[(0, 0, R-.003)], ring]), [(0, 1+(i+1) % 28, 1+i) for i in range(28)]+[(0, 1+i, 1+(i+1) % 28) for i in range(28)], 'tin')
    w.join(lid, (0, H-.001, -R+.001), pitch=112)
    w.join(Work().box((-.0008, -.055, -.008), (.0008, .045, .008), 'tin').box((-.006, .045, -.009), (.006, .125, .009), 'wood', bevel=.003), (.012, .098, .010), roll=-24, pitch=10)
    w.into_model(M, smooth_=40)
    M.spot('top', at=(0, H, 0))
