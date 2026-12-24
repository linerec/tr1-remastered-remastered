"""Where the tower stood: a bowl of 150 m, its floor melted to dark glass, and on its northern slope what lay under the lake.

0 0 0 is the foot of the bud (models/bud.py); it looks south, down into the bowl, whose middle is @middle.
"""
import numpy as np

from setkit import DEEP, fbm, smooth, tiling, value

N = 1024
SIDE = N
MIDDLE = (0., -36.)
RIM = 74.


def melt():
    """Sand that ran and froze: dark, glassy, blistered, with a skin that has cracked."""
    flow = tiling(N, 3, 2.8, 4, 40, (1., .7))
    b = tiling(N, 5, .9, 30, 300)
    pits = np.exp(-(np.maximum(b-1.3, 0)/.5))                   # 1, lower in blisters
    w = tiling(N, 7, 2.4, 2, 160)
    crack = np.exp(-(w/.035)**2)*smooth(tiling(N, 8, 3., 1, 8), -.4, .8)
    fine = tiling(N, 21, .8, 30, 420)                           # what one sees of it close to: grit, small bubbles
    c = np.array([56, 62, 52], np.float32)*(1+.12*flow[..., None]+.11*fine[..., None])
    c = c*(1-.45*crack[..., None])+np.array([84, 104, 78], np.float32)*(.14*smooth(flow, .8, 2.2))[..., None]
    high = np.clip(.5+.12*flow-.10*(1-pits)-.30*crack+.05*fine, 0, 1)
    rough = np.clip(.13+.05*(1-pits)+.45*crack+.22*smooth(tiling(N, 9, 2.6, 1, 14), .2, 1.6), .06, .95)
    return dict(colour=np.clip(c/255, 0, 1), high=high, rough=rough, relief=.05)


def burnt():
    grit = tiling(N, 13, .5, 60, 500)
    lump = tiling(N, 14, 1.8, 6, 120)
    c = np.array([138, 92, 64], np.float32)*(1+.10*grit[..., None]+.13*lump[..., None])
    c = c*(1-.45*smooth(tiling(N, 15, 2.2, 4, 40), .4, 1.8))[..., None]
    return dict(colour=np.clip(c/255, 0, 1), high=np.clip(.5+.16*lump+.05*grit, 0, 1), rough=np.full((N, N), .93, np.float32), relief=.06)


def rubble():
    from desert import strata
    c, h, r = strata()
    return dict(colour=c[::2, ::2]*.72, high=h[::2, ::2], rough=r[::2, ::2], relief=.16)


def height(x, z):
    x, z = np.asarray(x, float), np.asarray(z, float)
    dx, dz = x-MIDDLE[0], z-MIDDLE[1]
    a = np.arctan2(dx, dz)
    r = np.hypot(dx, dz)*(1+.045*np.sin(a*3+.7)+.03*np.sin(a*7+2.))
    k = np.clip(r/RIM, 0, 3)
    bowl = -13.5*(1-smooth(k, .08, .96))+4.6*np.exp(-((k-1.02)/.13)**2)+1.5*np.exp(-((k-1.35)/.32)**2)
    rays = fbm(np.sin(a)*5.+3, np.cos(a)*5.+9, 4, 31)
    y = bowl+rays*1.6*smooth(k, .35, 1.)*np.exp(-np.maximum(k-1.1, 0)*1.6)
    y = y+.9*fbm(x*.045, z*.045, 5, 41)*smooth(k, .2, .7)+.16*fbm(x*.35, z*.35, 4, 43)+.035*fbm(x*1.7, z*1.7, 3, 47)
    # The slope has slid away round the bud: a scar with a level foot.
    d = np.hypot(x*.85, z-.6)
    y0 = -4.2
    scar = 1-smooth(d, 4.4, 17.)                                # a wide apron: a steep one smears its stone
    y = y*(1-scar)+(y0+.10*fbm(x*.8, z*.8, 4, 51)+np.minimum(np.maximum(z-2.6, 0)*1.5, 5.2)*smooth(-abs(x), -11, -4))*scar
    y = y-y0
    far = np.hypot(dx, dz)
    m = fbm(x*.00085+3.1, z*.00085+1.7, 4, 21)*.5+.5+.10*fbm(x*.006, z*.006, 4, 23)
    y = y+smooth(far, 420, 1500)*34+smooth(far, 900, 1500)*(46*smooth(m, .52, .60)+92*smooth(m, .585, .612))
    return y


def mix(x, z, y, up):
    dx, dz = x-MIDDLE[0], z-MIDDLE[1]
    k = np.hypot(dx, dz)/RIM
    n = value(x*.11, z*.11, 61)*.6+value(x*.5, z*.5, 62)*.4
    out = smooth(k+.5*(n-.5), .52, .86)                         # glass within, burnt sand without
    steep = smooth(1-up, .16, .34)*smooth(k, .3, .6)
    return np.clip(out*(1-steep*.8), 0, 1), np.clip(steep+.6*smooth(np.hypot(x, z-2.4), 5.5, 2.5)*smooth(n, .45, .7)*0, 0, 1)


def build(S):
    S.ground_material('floor', melt(), burnt(), rubble(), metres=6.0)
    S.material('stone', like=('floor', 2), metres=2.4)
    S.material('slag', like=('floor', 0), metres=1.6)
    S.terrain(height, [(9, .046875), (36, .1875), (150, .9375), (700, 5.46875), (2350, 14.6875)], 'floor', mix)
    r = np.random.default_rng(8)
    for k in range(6):
        S.rock(f'lump{k}', 300+k, (1, r.uniform(.5, .9), r.uniform(.7, 1.2)), 'stone' if k < 4 else 'slag', rough=.6, cuts=10, detail=4, sink=.2)
    for _ in range(420):
        a, d = r.uniform(0, 6.283), RIM*np.sqrt(r.uniform(.05, 2.6))
        x, z = MIDDLE[0]+d*np.sin(a), MIDDLE[1]+d*np.cos(a)
        if np.hypot(x, z) < 4.4:
            continue
        s = .10*(1+r.pareto(1.5))
        S.put(f'lump{r.integers(0, 6)}', x, None, z, r.uniform(0, 360), min(s, 2.6), tint='#%02x%02x%02x' % ((int(r.uniform(150, 235)),)*3))
    for x, z, s, k in ((-3.5, 1.5, 1.5, 0), (-4.7, .2, .9, 1), (3.9, 1.9, 1.9, 2), (5.2, .4, 1.1, 3), (2.6, 3.8, 2.3, 1), (-2.3, 4.1, 2.7, 2), (-2.7, -1.9, .5, 4), (2.3, -2.4, .42, 5)):
        S.put(f'lump{k}', x, None, z, r.uniform(0, 360), s)
    twisted(S)
    S.mark('middle', MIDDLE[0], None, MIDDLE[1])
    S.mark('foot', 0, None, 0, 180)
    S.mark('rim', 0, None, MIDDLE[1]-RIM)
    S.sky(hour=18.7, cloud=.3)


def twisted(S):
    """What is left of the tower: legs bent like wax."""
    from setkit import tube
    r = np.random.default_rng(4)
    for k in range(5):
        u = np.linspace(0, 1, 26)
        h, lean = r.uniform(2., 6.5), r.uniform(1.5, 4.5)
        p = np.stack([lean*u**2.2+.2*np.sin(u*9+k), h*np.sin(u*1.75)/np.sin(min(1.75, 1.57)), .5*np.sin(u*5+k*2)], 1)
        V, F = tube(p, .13*(1-.35*u), 6)
        S.mesh(f'leg{k}', V, F, 'rust', smooth_=50)
        a = r.uniform(0, 6.283)
        S.put(f'leg{k}', MIDDLE[0]+9*np.sin(a+k*1.25), None, MIDDLE[1]+9*np.cos(a+k*1.25), r.uniform(0, 360))
