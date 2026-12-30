"""Five materials more for the town's list, for the hill: a wall of field stones without mortar and the stones on its top, and the dolerite of the crag. Their pictures go to the
end of both arrays of city.tex, their names and rows to the end of MATS and MTAB."""
import os
import shutil
import struct

import numpy as np
from scipy import ndimage as nd

import hill_paint

M = 434.
# name: picture, metres it covers, roughness, tint, how deep its relief, (its mean in linear light, how much of its own contrast is kept)
# The pictures were taken of wet dark rock. Weathered sandstone in the open air is pale: a third of the light comes back from it, and joints are not black.
STONES = {'drystone': ('wall', 2.6, 1., (1., 1., 1.), 7., ((.250, .232, .198), .82)), 'dolerite': ('rock', 3., 1., (.80, .86, .98), 6., None),
          # the same stone where boots have worn it pale: steps
          'pitching': ('cope', 1.7, .9, (1., 1., 1.), 4., ((.330, .298, .245), .70)),
          'column': ('column', 4.2, 1., (.95, .98, 1.04), 6., None), 'cope': ('cope', 1.1, 1., (1., 1., 1.), 5., ((.290, .270, .232), .66))}


def picture(pic, tone):
    a = np.asarray(hill_paint.Image.open(hill_paint.ART/f'{pic}.webp').convert('RGBA'))
    if tone is None:
        return a
    (mean, keep), q = tone, (a[..., :3]/255.)**2.2
    # In steps of brightness as the eye counts them: log, so that the dark does not go under and lichen does not burn out.
    l = np.log(np.maximum(q, .004))
    grey = l.mean(2, keepdims=True)
    l = grey+(l-grey)*min(1., keep+.25)
    q = np.exp(l.mean((0, 1))+(l-l.mean((0, 1)))*keep)
    q *= np.array(mean)/q.mean((0, 1))
    return np.dstack((np.rint(np.clip(q, 0, 1)**(1/2.2)*255).astype('u1'), a[..., 3]))


def shape(rgba, deep):
    """Normal, roughness, height: what the town's light asks of a picture."""
    h = rgba[..., 3].astype('f4')/255
    # The last number is how much of the sky a place sees: only what lies lower than its surroundings loses light. The other stones of the town have .88 in the mean.
    sky = np.clip(1.-1.35*np.maximum(nd.gaussian_filter(h, 14, mode='wrap')-h, 0), .3, 1)
    sky *= .90/sky.mean()
    h = nd.gaussian_filter(h, .8, mode='wrap')
    dx, dy = (np.roll(h, -1, 1)-np.roll(h, 1, 1))*deep*.5, (np.roll(h, -1, 0)-np.roll(h, 1, 0))*deep*.5
    l = np.sqrt(dx*dx+dy*dy+1)
    return np.dstack([.5-dx/l*.5, .5-dy/l*.5, .80+.14*h, np.clip(sky, 0, 1)])


def halves(q, colour):
    """The mips, averaged in linear light where they are colours."""
    q = q.astype('f4')
    if colour:
        q[..., :3] = q[..., :3]**2.2
    while True:
        out = q.copy()
        if colour:
            out[..., :3] = out[..., :3]**(1/2.2)
        yield np.rint(np.clip(out, 0, 1)*255).astype('u1')
        if len(q) == 1:
            return
        k = len(q)//2
        q = q.reshape(k, 2, k, 2, -1).mean((1, 3))


def add(old, new, sec):
    """-> {name: its number}. Writes new/city.tex; sec keeps the names and rows."""
    from fit_s_shops2 import _bc7_mode6_level
    names = sec[b'MATS'].decode().split('\0')
    assert names[-1] == '' and not set(names) & set(STONES), names[-3:]
    rows = np.frombuffer(sec[b'MTAB'], '<f4').reshape(-1, 8)
    assert len(rows) == len(names)-1 and len(rows)+len(STONES) <= 255
    with (old/'city.tex').open('rb') as src:
        h = list(struct.unpack('<8I', src.read(32)))
        assert h[0] == 0x58455454 and h[1] == hill_paint.TILE and h[3] == 11, h
        first, extra = h[2], []
        for kind in (0, 1):
            levels = [[] for _ in range(h[3])]
            for pic, size, rough, tint, deep, tone in STONES.values():
                a = picture(pic, tone)
                a = np.dstack((a[..., :3]/255., np.ones(a.shape[:2]))) if not kind else shape(a, deep)
                for m, q in enumerate(halves(a, not kind)):
                    levels[m].append(_bc7_mode6_level(q))
            extra.append(levels)
        h[2] += len(STONES)
        tmp = new/'city.tex.new'
        with tmp.open('wb') as out:
            out.write(struct.pack('<8I', *h))
            for levels in extra:
                for m, more in enumerate(levels):
                    n = (max(1, h[1] >> m)+3)//4
                    size = n*n*16*first
                    while size:
                        part = src.read(min(size, 1 << 24))
                        assert part
                        out.write(part)
                        size -= len(part)
                    for q in more:
                        assert len(q) == n*n*16
                        out.write(q)
            shutil.copyfileobj(src, out)
        os.replace(tmp, new/'city.tex')
    more = np.array([(first+i, 1/(size*M), rough, 0, *tint, 0) for i, (pic, size, rough, tint, deep, tone) in enumerate(STONES.values())], '<f4')
    sec[b'MTAB'] = np.vstack((rows, more)).astype('<f4').tobytes()
    sec[b'MATS'] = '\0'.join(names[:-1]+list(STONES)+['']).encode()
    return {k: len(rows)+i for i, k in enumerate(STONES)}
