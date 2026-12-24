"""The light that is baked into what stays of the old level had the gold of one evening in it: the hill's snow was sand at noon, the
drive yellow. Every corner of it turns to a neutral day here, as bright as before; the gold comes by the clock (src/, home_night). The
sun in `glob` says that a level is neutral: a level built from nothing with today's constants has that sun already, and is left alone."""
import struct

import numpy as np

import layout
import trg

SUN = .320, .308, .286                                                         # the game reads it as the sign: exactly these
FIELDS, SHADE = np.array([.949, 1.006, 1.176]), np.array([.945, .99, 1.15])      # country.SUN_RGB 177 164 136 -> 168 165 160, AMB_RGB
CUBE = np.array([.91, 1., 1.25])
HILL = range(87, 95)                                                            # coastland.ROOMS: the hill, the wall, the coast below
HOUSE = (20, 21, 22, 24, 25, 28, *range(31, 45), 46, 47, 48, 49, 50, 53, 54, 55, 58, 59, 60, 61)      # what of the house lies open to the sky: its front, porch, terrace, roofs
GARDEN = [*HOUSE, *range(76, 87), 144, 145, 153, 154, 162, 163, 171, 172, *range(179, 186)]


def pale(b):
    """The hill and the coast were lit by two suns, the coast's (coastland.SUN_C 255 196 128) and, on grass and things, a white one: each corner's
    own hue is pressed together at equal brightness, so that white stays white and gold becomes 214 206 193. The game draws it apart again."""
    o = (b/255)**2.2
    lum = np.array([.2126, .7152, .0722])
    n = np.maximum(o/np.maximum(o.max(1, keepdims=True), 1e-9), 1e-4)**.15
    n *= ((o@lum)/np.maximum(n@lum, 1e-9))[:, None]
    return 255*np.clip(n, 0, 1)**(1/2.2)


def neutral(hd):
    g = struct.unpack('<6f', struct.pack('<6i', *hd['glob']))
    return max(abs(a-b) for a, b in zip(g[3:], SUN)) < 1e-4


def turn(land):
    """-> how many corners"""
    from meshes import REC
    hd, heap = land.hd, land.heap
    if neutral(hd):
        return 0
    d, done, n = heap.raw.view(trg._DISK), np.zeros(len(heap.raw), bool), 0
    for r in (*GARDEN, *HILL):
        if r not in layout.KEEP and r not in (138, 139, 140):
            continue
        parts = [heap.ix[a:a+m] for q in REC.iter_unpack(hd['rooms'][r]['r44']) if q[0] in (0, 7, 8) for a, m in ((q[5], q[6]), (q[7], q[8])) if m]
        if not parts:
            continue
        i = np.unique(np.concatenate(parts))
        i = i[~done[i]]
        done[i] = True
        l, c = d['l'][i, :3].astype(float), d['c'][i, :3].astype(float)
        if r in HILL:
            l = pale(l)                                                         # its shade was blue from the beginning
        else:
            top = d['n'][i, 1] < 64                                             # what looks up; a leaf's own green is no light
            l = np.where((top | (l[:, 0] > l[:, 1]))[:, None], l*FIELDS, l)
            c = np.where((c[:, 0] > .97*c[:, 1])[:, None], c*SHADE, c)
        d['l'][i, :3], d['c'][i, :3] = np.clip(np.rint(l), 0, 255), np.clip(np.rint(c), 0, 255)
        n += len(i)
    # The cube of light every sector of ours was given: one sample of the garden's forecourt, over and over.
    order = [24*sum(a*b for a, b in land.old[:k]) for k in range(len(land.old)+1)]
    amb = np.frombuffer(bytes(hd['amb']), 'u1').reshape(-1, 24).copy()
    one = amb[order[200]//24+land.old[200][1]+1]                                 # (the same corner build.py takes its own from)
    same = (amb == one).all(1)
    f = one.reshape(6, 4).astype(float)
    f[:, :3] = np.clip(np.rint(f[:, :3]*CUBE), 0, 255)
    was = one.reshape(6, 4)[:, :3].mean(0).round()
    amb[same] = f.reshape(-1).astype('u1')
    hd['amb'] = amb.tobytes()
    g = struct.unpack('<6f', struct.pack('<6i', *hd['glob']))
    hd['glob'] = struct.unpack('<6i', struct.pack('<6f', *g[:3], *SUN))
    print('noon:', n, 'corners,', int(same.sum()), 'cubes from', was, 'to', f[:, :3].mean(0).round())
    return n
