"""Walls and paving of city.tex drawn anew from square, seamless pictures of old ones; their relief is read from the picture itself.

python streetwalls.py PICTURES texconv.exe OLD_city.tex OUT_city.tex"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter

sys.path.insert(0, str(Path(__file__).parent))
import textures  # noqa: E402

# of the table: the picture, how deep its relief is, roughness of what stands high and of what lies low, mean brightness wanted (None: its own)
WALLS = {'limestone': ('limestone_old', 3.4, .86, .97, None), 'stucco': ('stucco_old', 1.1, .80, .92, .82), 'cobbles': ('cobbles_old', 5.5, .55, .95, None)}


def draw(folder, name):
    pic, deep, top, low, mean = WALLS[name]
    a = np.asarray(Image.open(Path(folder)/f'{pic}.png').convert('RGB').resize((textures.N, textures.N), Image.LANCZOS), np.float32)/255
    grey = a.mean(-1)
    soft = lambda q, s: gaussian_filter(q, s, mode='wrap')
    broad = soft(grey, 90)
    a = a*(broad.mean()/broad)[..., None]**.7                          # no part of the picture is brighter than the rest: it lies there a hundred times
    if mean:
        a = a*(mean/a.mean())
    fine = soft(grey, 1.1)-soft(grey, 34)
    high = np.clip(.70+fine/(6.5*fine.std()), 0, 1)
    out = textures.bumps(high, deep, .8)
    out[..., 2] = low+(top-low)*high
    return np.dstack([np.clip(a, 0, 1), np.ones_like(grey)]), out


if __name__ == '__main__':
    textures.draw = draw
    textures.refit(sys.argv[1], sys.argv[2], sys.argv[4], sys.argv[3], list(WALLS))
