"""White daylight for what comes into Lara's Home from the later game's garden: its baked sun and shade are those of one golden evening.
The hour puts the gold back (src/home_tone.h, src/home_night.inl), so what is taken out here has to be known there. What is lit by the
builders themselves (country.py, town.py, coastland.py) has neutral constants; shire/noon.py does the same to a level built before."""
import struct

import numpy as np

SUN, SHADE = np.array([.949, 1.006, 1.176]), np.array([.945, .99, 1.15])      # 177 164 136 -> 168 165 160, 110 108 95 -> 104 107 109
CUBE = np.array([.91, 1., 1.25, 1.])                                           # the cube of light over a sector of the forecourt


def turn(idx, v, rooms):
    """the vertices of these rooms (their r44 records) in place; v: trg.VDT. -> how many"""
    parts = []
    for r44 in rooms:
        for i in range(len(r44) // 44):
            q = struct.unpack_from('<i4f6i', r44, i * 44)
            n = q[6] + q[8] + q[10]
            if n > 0:
                parts.append(idx[q[5]:q[5] + n])
    if not parts:
        return 0
    i = np.unique(np.concatenate(parts))
    l, c = v['l'][i, :3].astype(float), v['c'][i, :3].astype(float)
    top = v['n'][i, 1] < 64                                                    # what looks up; a leaf's own green is no light
    l = np.where((top | (l[:, 0] > l[:, 1]))[:, None], l * SUN, l)
    c = np.where((c[:, 0] > .97 * c[:, 1])[:, None], c * SHADE, c)
    for name, new in (('l', l), ('c', c)):
        a = v[name][i]
        a[:, :3] = np.clip(np.rint(new), 0, 255)
        v[name][i] = a
    return len(i)


def pale(l):
    """the hue of a sun pressed together, as bright as before: white stays white, the coast's orange is hardly warm. For ground whose corners
    have suns of several hues; the game draws them apart again (src/home_night.inl, rk_gold)"""
    o = (np.asarray(l, float) / 255) ** 2.2
    lum = np.array([.2126, .7152, .0722])
    n = np.maximum(o / np.maximum(o.max(1, keepdims=True), 1e-9), 1e-4) ** .15
    n *= ((o @ lum) / np.maximum(n @ lum, 1e-9))[:, None]
    return 255 * np.clip(n, 0, 1) ** (1 / 2.2)


def cube(b):
    """one sector's cube of light, 24 bytes"""
    a = np.frombuffer(b, 'u1').reshape(6, 4) * CUBE
    return np.clip(np.rint(a), 0, 255).astype('u1').tobytes()
