"""The wave that ends the old country, for before_khamoon.film: 7,000 metres wide, its ends bent far back, 430 high, it comes along +z. Clip `break`, 3 s: the crest leans over. 0 the foot of its face."""
import math

import numpy as np

from painted import height_map
from setkit import fbm, smooth, tiling

SIDE = 1024
WIDE, HIGH = 3500., 430.


def water(n=1024):
    """v: 0 at the back's foot, .5 the crest, 1 the face's foot; foam breaks from the crest and is drawn down the face in threads, thinner and thinner."""
    y, x = np.mgrid[0:n, 0:n]/n
    a, b, c = tiling(n, 21, 1.5, 14, 420, (.13, 1.)), tiling(n, 22, 1.5, 10, 400, (1., .22)), tiling(n, 23, 2.2, 3, 60, (1., .8))
    face = np.clip((y-.5)*2, 0, 1)                           # 0 the crest, 1 the foot
    spill = .15+.05*c+.03*b                                  # how far the white falls over the edge
    crest = np.clip(1-smooth(np.abs(y-.5)*2, spill*.55, spill*1.5), 0, 1)
    pic = height_map('sea_foam', n)
    lace = np.clip(.5+.30*a+.30*b, 0, 1) if pic is None else np.clip(np.repeat(pic[:, :n//2], 2, 1)*1.35, 0, 1)
    threads = np.clip(np.exp(-((b-.2)/.34)**2)*(1-smooth(face, .06, .62)), 0, 1)
    foam = np.clip(crest*(.70+.45*lace)+threads*lace*.30*(1-smooth(face, .2, .5))*(y > .5)+.30*lace*(1-smooth(1-face, .0, .07))*(y > .5), 0, 1)
    thin = np.exp(-((face-.10)/.12)**2)*(y > .5)             # the upper fifth: the sun behind it comes through
    q = np.array([20, 54, 58], np.float32)*(1-.80*smooth(face, .15, .85))[..., None]*(1+.09*a[..., None]+.10*c[..., None])          # the foot nearly black
    q = q+np.array([58, 122, 108], np.float32)*(thin*(1-.7*crest)*(1+.12*a))[..., None]
    q = q*(1-foam[..., None])+np.array([222, 230, 226], np.float32)*foam[..., None]
    return np.clip(q, 0, 255).astype(np.uint8), np.clip(.4+.05*a+.02*b+.24*foam, 0, 1), np.clip(.97-.05*foam, 0, 1), np.clip(q*(.85*thin+.32*foam)[..., None]/255, 0, 1).astype(np.float32)


def surface(t, x, v):
    """x -1..1 along the crest, v 0..1 over it; t 0..1 how far it has leant."""
    h = HIGH*(.80+.20*np.cos(x*1.3))*(1+.05*fbm(x*12, 0*x+1, 3, 4))
    y = np.where(v < .5, np.sin(np.clip(v*2, 0, 1)*math.pi/2)**1.7, 0.)
    u = np.clip((v-.5)*2, 0, 1)
    lean = (.22+.62*t)*(1+.25*fbm(x*8+3, 0*x, 3, 6))
    z = np.where(v < .5, -330*(1-v*2)**1.15, 0.)
    ang = u*math.pi*(.50+.34*lean)                           # the face is part of a circle that hangs over more and more
    fz, fy = np.sin(ang*1.25)*(.55*lean)-.42*np.sin(u*math.pi)*(1-.3*lean), 1-u**(1.25-.35*lean)
    y = np.where(v < .5, y, fy)
    z = np.where(v < .5, z, fz*HIGH+60*u**3)
    rip = 9*fbm(x*54, v*9+t*.6, 4, 8)*np.where(v > .5, 1, .4)
    return np.stack([x*WIDE, y*h-6, z+rip+40*fbm(x*6, 0*x+5, 3, 9)-800*np.abs(x)**2.4], -1)


def build(M):
    c, h, r, _ = water()
    M.material('water', c, high=h, rough=r, relief=6., metres=300., emit=.45)          # what shines in it is what is pale in the picture: the crest and the thin water under it
    m, k = 300, 54
    X, V = np.meshgrid(np.linspace(-1, 1, m), np.linspace(0, 1, k), indexing='ij')
    i, j = np.meshgrid(np.arange(m-1), np.arange(k-1), indexing='ij')
    a = (i*k+j).ravel()
    F = np.concatenate([np.stack([a, a+k, a+k+1], 1), np.stack([a, a+k+1, a+1], 1)])
    F = np.concatenate([F, F[:, ::-1]+m*k])
    uv = np.stack([X*10.5, V], -1).reshape(-1, 2)
    P = lambda t: np.tile(surface(t, X, V).reshape(-1, 3), (2, 1))
    M.mesh(P(0.), F, 'water', uv=np.tile(uv, (2, 1)))
    M.shapes('break', np.array([P((f/29)**1.3) for f in range(30)]), fps=10.)
    M.spot('crest', at=(0, HIGH, 0))
