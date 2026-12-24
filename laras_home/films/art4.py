"""The ordered pictures of four films (Nano Banana 3, our own sentences), 0..1, at any size."""
from pathlib import Path

import numpy as np
from PIL import Image

FOLDER = Path('build/film_art')


def art(name, n=1024, mode='RGB', box=None):
    im = Image.open(FOLDER/(name+'.png')).convert(mode)
    if box:
        im = im.crop([int(round(v*im.size[i % 2])) for i, v in enumerate(box)])
    return np.asarray(im.resize((n, n), 3), np.float32)/255


def grey(a, low=2., high=98.):
    """A picture's own light and dark as a height, 0..1."""
    g = a@np.array([.3, .59, .11], np.float32) if a.ndim == 3 else a
    lo, hi = np.percentile(g, (low, high))
    return np.clip((g-lo)/(hi-lo), 0, 1)
