"""Painted pictures for the closed line. Each takes the place of the one drawn in paint_closed_*.py where its file is there."""
from pathlib import Path

import numpy as np
from PIL import Image, ImageOps

from room_paint import TILES, PICTURES, picture, arr, CREAM
from paint_under import CLARET, NIGHT

ART = Path(__file__).resolve().parents[3]/'job_closed_art/art'


def there(name):
    return (ART/(name+'.png')).exists()


def own(key, other):
    return key if key in PICTURES else other


def load(name, w, h, cut=None):
    with Image.open(ART/(name+'.png')) as f:
        im = f.convert('RGB')
    if cut:
        a, b, c, d = cut
        im = im.crop((int(a*im.width), int(b*im.height), int(c*im.width), int(d*im.height)))
    return ImageOps.fit(im, (w, h), Image.Resampling.LANCZOS)


def even(a, axis, band):
    """Let the last strip run into the first, so that the tile repeats."""
    a = np.moveaxis(a, axis, 0)
    n = len(a)-band
    t = np.linspace(0, 1, band)[:, None, None]
    out = a[:n].copy()
    out[:band] = a[:band]*t+a[n:]*(1-t)
    return np.moveaxis(out, 0, axis)


def surface(key, name, times=1, tint=1., level=None):
    """times: how often the picture stands across one tile. level: mean brightness, that of the drawn one when None."""
    if key not in TILES or not there(name):
        return
    old = TILES[key][0]

    def draw(n):
        side = n//times
        band = side//12
        a = np.asarray(load(name, side+band, side+band), float)
        a = even(even(a, 0, band), 1, band)
        slow = np.asarray(Image.fromarray(arr(a) if a.ndim == 2 else np.uint8(np.clip(a, 0, 255))).resize((3, 3), Image.Resampling.BOX)
                          .resize((side, side), Image.Resampling.BICUBIC), float).mean(2, keepdims=True)
        a *= 1+.6*(slow.mean()/np.maximum(slow, 8)-1)               # no bright corner that would show as a pattern
        a = np.tile(a, (times, times, 1))
        want = np.asarray(old(n).convert('RGB'), float).mean() if level is None else level
        return arr(a*tint*(want/a.mean()))
    TILES[key] = (draw, TILES[key][1])


def print_(key, name, w=None, h=None, title='', line='', fade=(.08, .10), cut=None):
    if not there(name):
        return
    if w is None:
        _, w, h, _ = PICTURES[key]

    @picture(key, w, h)
    def draw(p):
        p.take(load(name, w, h, cut))
        if line:
            p.take(load(name, w, h-84, cut).resize((w, h-84)))
            whole = Image.new('RGB', (w, h), CREAM)
            whole.paste(p.im, (0, 0))
            p.take(whole)
            p.words(title, (12, h-80, w-12, h-36), 'gill', NIGHT)
            p.words(line, (30, h-32, w-30, h-16), 'caps', CLARET)
        elif title:
            p.d.rectangle((0, h-52, w, h), CREAM)
            p.words(title, (14, h-46, w-14, h-9), 'roman', NIGHT)
        p.fade(*fade)


def hang():
    """After paint_closed_a, _b or _c: whatever of theirs is registered by now."""
    # The tiles and bricks of the painted sheets stand three times too large for a wall; the drawn ones stay.
    surface('kb_cast', 'iron_ring')
    surface('kc_stone', 'marble_green')
    if 'kc_moon' in PICTURES:
        print_('kc_moon', 'halt_moon', title='THE NIGHT CROSSING')
        for key, name, title in (('kc_dry', 'halt_poster_coat', 'STAY DRY'), ('kc_snow', 'halt_poster_winter', 'WINTER SERVICE'),
                                 ('kc_dance', 'halt_poster_dance', 'THE PIER BALLROOM')):
            print_(key, name, 360, 540, title, 'BY THE LANTERN LINE')
    if 'kc_beasts' in PICTURES:
        print_('kc_beasts', 'mosaic_beasts', fade=(.04, .06))
        print_('kc_slate', 'blackboard', fade=(.03, .05))
        print_('kc_pane', 'home_glass', fade=(.02, .04))
        print_('kc_house_tile', 'home_mural', fade=(.05, .08))
        print_('kc_drawing', 'plaster_shelter', fade=(.05, .10))
        surface('kc_knit', 'blanket')
        print_('kc_fresco', 'fresco', 900, 600, fade=(.05, .10))
        print_('kc_wave', 'mosaic_border', 760, 170, fade=(.04, .10))
        print_('kc_carpet', 'home_carpet', 900, 300, fade=(.05, .12))
        for i in range(4):
            x, y = i % 3, i//3
            print_('kc_tag'+str(i), 'label_sheet', cut=((x+.09)/3, (y+.1)/4, (x+.91)/3, (y+.9)/4), fade=(.05, .10))
