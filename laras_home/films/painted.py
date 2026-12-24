"""Pictures that were ordered (Nano Banana, our own sentences), with a height made out of them; until one is there the
program's own picture stands in. They are not in the repository: ART names the folder.
"""
import os
from pathlib import Path

import numpy as np
from PIL import Image

ART = [Path(p) for p in (os.environ.get('TRR_FILM_ART') or r'build/film_art').split(';')]


def _blur(a, r, down=None):
    """A soft picture that tiles; `down`: another radius from top to bottom."""
    n, m = a.shape
    f = np.exp(-2*np.pi**2*(((down or r)*np.fft.fftfreq(n)[:, None])**2+(r*np.fft.fftfreq(m)[None])**2))
    return np.real(np.fft.ifft2(np.fft.fft2(a)*f))


def there(name):
    return next((p/(name+'.png') for p in ART if (p/(name+'.png')).exists()), None)


def plainer(c, left=0.):
    """For a picture that says the same twice, half a picture aside and half a picture down: its dark stains stay in one half only (`left`: how much of
    them stays there), in the other the rock beneath is brought up again. (Mirrored halves were tried: the cliff looks back with faces.)"""
    n = c.shape[1]
    q = n/1024
    l = np.log(np.maximum(c, .012))
    x = np.arange(n)/n
    w = 1-left*(1-np.clip(np.minimum(x-.5, 1-x)/.06, 0, 1)[None, :])
    of = lambda a: np.median(a, 1, keepdims=True)-a
    dark = np.clip((of(_blur(l@np.array([.2126, .7152, .0722], np.float32), 6*q, 20*q))-.05)/.13, 0, 1)
    dark = np.clip(_blur(dark, 5*q)*1.15, 0, 1)*w
    for k in range(3):
        l[..., k] += dark*np.maximum(of(_blur(l[..., k], 8*q, 16*q)), 0)
    return np.clip(np.exp(l), 0, 1).astype(np.float32)


def painted(name, stand_in, relief, rough=.85, n=1024, dark_is_low=1., soften=3., plain=False, even=False):
    """colour, high, rough, relief for S.material or a ground: dark lines are cracks, broad stains are not taken for hollows."""
    p = there(name)
    if p is None:
        return {**stand_in(), 'relief': relief}
    c = np.array(Image.open(p).convert('RGB').resize((n, n), 3), np.float32)/255
    bare = c
    if plain:
        c, bare = plainer(c, .55), plainer(c)                                # a stain is no hollow either
    if even:                                                  # nothing broad in it, or a height shows its repeats
        for k in range(3):
            b = _blur(np.log(np.maximum(c[..., k], .01)), 70*n/1024)
            c[..., k] = np.clip(np.exp(np.log(np.maximum(c[..., k], .01))-b+b.mean()), 0, 1)
        bare = c
    l = (bare**2.2)@np.array([.2126, .7152, .0722], np.float32)
    l = np.log(np.maximum(l, .004))
    broad = _blur(l, 48*n/1024)
    fine = l-broad
    h = .75*_blur(fine, soften)+.25*fine
    h = dark_is_low*h/max(h.std(), 1e-6)
    return dict(colour=c, high=np.clip(.55+.17*h, 0, 1).astype(np.float32), rough=np.clip(rough-.05*h, 0, 1).astype(np.float32), relief=relief)


def height_map(name, n=1024):
    """A picture that is a height already (white high)."""
    p = there(name)
    return None if p is None else np.asarray(Image.open(p).convert('L').resize((n, n), 3), np.float32)/255
