"""What the three great statues of the old country stand on, for before_khamoon.film 3: 62 m of masonry that narrows upwards in four steps, a moulding at the top. 0 its foot."""
import math

import numpy as np

from carpentry import Work
from setkit import tiling

SIDE = 512


def build(M):
    n = SIDE
    y, x = np.mgrid[0:n, 0:n]/n
    a, b = tiling(n, 71, 1.7, 2, 200), tiling(n, 72, 2.4, 1, 20)
    row = np.floor(y*8)
    joint = np.minimum(np.minimum((y*8) % 1, 1-(y*8) % 1)*1.0, np.minimum((x*4+.5*(row % 2)) % 1, 1-(x*4+.5*(row % 2)) % 1)*2)
    dark = np.exp(-(joint/.05)**2)
    c = np.array([.50, .38, .24])*(1+.14*a[..., None]+.10*b[..., None])*(1-.55*dark[..., None])
    M.material('masonry', np.clip(c, 0, 1), high=np.clip(.6+.08*a-.4*dark, 0, 1), rough=.95, relief=.5, metres=26.)
    w = Work()
    h, r = 0., 27.
    for k, (up, wide) in enumerate(((13., 27.), (17., 23.5), (19., 20.5), (9., 18.5))):
        q = wide-1.2
        w.box((-wide, h-(8 if not k else 0), -wide), (wide, h+up, wide), 'masonry', bevel=.5)
        h += up
    w.box((-20.5, h, -20.5), (20.5, h+4., 20.5), 'masonry', bevel=.6)
    w.into_model(M, smooth_=0)
    M.spot('top', at=(0, h+4., 0))
