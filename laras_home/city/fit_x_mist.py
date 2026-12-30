"""run.py fit_x_mist OLD NEW, after fit_x_air and fit_m_look.
mist.map for mist.cpp. Metres over the sea. Ground, skyline (including
buildings), the light of settlements, how sheltered a hollow is. Then a
seamless tile of rolls seen from above, in two sizes, with room for drift.
"""
import os
import struct
import sys
from pathlib import Path

import numpy as np
from scipy import ndimage as nd

N, PITCH, CORNER, TILE = 1536, 8, -5120, 1024
SEA = 2560 / 434


def sections(path):
    with path.open('rb') as f:
        tag, count = struct.unpack('<8sI', f.read(12))
        assert tag == b'TRCITY01'
        f.seek(32)
        rows = list(struct.iter_unpack('<4sIQQ', f.read(count*24)))
        for key, _, at, size in rows:
            if key in (b'PRSM', b'RING', b'LAMP'):
                f.seek(at)
                yield key, f.read(size)


def land(src):
    with (src/'far').open('rb') as f:
        tag, count, _, tiles, _ = struct.unpack('<8s4I', f.read(24))
        assert tag == b'KMSFAR01'
        f.seek(28*tiles, 1)
        v = np.fromfile(f, '<f4', count*5).reshape(-1, 5)
    k = v[:, 4].view('<u4') >> 24
    x, y, z = v[:, :3].T
    def cell(x, z):
        return tuple(np.clip(np.asarray((a-CORNER)/PITCH, int), 0, N-1) for a in (z, x))
    # The far mesh thins towards the horizon. Fill the gaps, soften the steps.
    ground = np.full((N, N), -1000, 'f')
    t = k == 0
    np.maximum.at(ground, cell(x[t], z[t]), y[t]+SEA)
    i = nd.distance_transform_edt(ground < -900, return_indices=True, return_distances=False)
    ground = nd.gaussian_filter(ground[tuple(i)].clip(0), 2.)
    with (src/'air.map').open('rb') as f:
        tag, n, m = struct.unpack('<8sII', f.read(16))
        assert (tag, n, m) == (b'KMSAIR01', 1024, 434)
        f.seek(4*n*n, 1)
        town = np.fromfile(f, '<f2').reshape(n, n).astype('f')
    q = np.arange(int(n*n/m/PITCH))
    u = (q+.5)*PITCH*m/n
    j, i = np.meshgrid(u, u)
    a = ground[np.ix_(q-CORNER//PITCH, q-CORNER//PITCH)]
    inside = (i >= 512) | (j < 512)
    a[inside] = nd.map_coordinates(town, (i-.5, j-.5), order=1)[inside]+SEA
    ground[np.ix_(q-CORNER//PITCH, q-CORNER//PITCH)] = a
    ground = ground.clip(0)
    peaks = ground.copy()
    light = np.zeros_like(ground)
    t = k == 4
    np.add.at(light, cell(x[t], z[t]), .25)
    sec = dict(sections(src/'city.trc'))
    lamps = np.frombuffer(sec[b'LAMP'], '<f4').reshape(-1, 8)
    np.add.at(light, cell(lamps[:, 0]/m, lamps[:, 2]/m), np.clip(lamps[:, 7], 0, 1))
    ring = np.frombuffer(sec[b'RING'], '<f4').reshape(-1, 2)/m
    towers = []
    for start, size, _, high in struct.iter_unpack('<IIff', sec[b'PRSM']):
        if high < 15*m:
            continue
        p = ring[start:start+size]
        if high > 48*m:
            centre = p.mean(0)
            towers.append((float(centre[0]), float(centre[1]), high/m+SEA, float(np.clip(np.ptp(p, axis=0).min()*.5, 3, 16))))
        r, c = cell(*p.min(0))
        b, d = cell(*p.max(0))
        patch = peaks[r:b+1, c:d+1]
        np.maximum(patch, high/m+SEA, out=patch)
    # The lantern of the lookout stands high above the terrace.
    import beacon_line as hill
    u, v = hill.place(*hill.TOWER)
    peaks[cell(u*1024/m, v*1024/m)] = hill.TOP+150+SEA
    towers.append((u*1024/m, v*1024/m, hill.TOP+150+SEA, 6.))
    # Sparse ray steps over a mile can miss a slender tower. Keep the tallest
    # separate, counting a building made of several prisms only once.
    separate = np.zeros((16, 4), '<f4')
    n = 0
    for tower in sorted(towers, key=lambda t: -t[2]):
        if n == len(separate):
            break
        if not np.any(np.linalg.norm(separate[:n, :2]-tower[:2], axis=1) < tower[3]+6):
            separate[n] = tower
            n += 1
    glow = 1-np.exp(-9*nd.gaussian_filter(light, 5)-7*nd.gaussian_filter(light, 15))
    valley = (nd.gaussian_filter(ground, 11)-ground+3)/10
    # Lower half of alpha measures the distance offshore. Upper half is shelter.
    sea = nd.distance_transform_edt(ground < 1.8)*PITCH
    valley = np.where(sea > 0, .5-sea/5000, .5+.5*valley.clip(0, 1))
    print('summit', ground[cell(u*1024/m, v*1024/m)], 'highest', peaks.max(), 'lamps', len(lamps), t.sum()//4)
    return separate, np.stack((ground/2, peaks/2, glow*255, valley*255), axis=-1)


def rolls():
    rng = np.random.default_rng(151)
    def field(w, h):
        a = rng.standard_normal((TILE, TILE), dtype='f')
        a = nd.gaussian_filter(a, (h, w), mode='wrap')
        return (a-a.mean())/a.std()
    y, x = np.indices((TILE, TILE), dtype='f')
    def bend(a, radius):
        pos = (y+field(radius, radius)*radius*.45, x+field(radius, radius)*radius*.45)
        return nd.map_coordinates(a, pos, order=1, mode='grid-wrap')
    big = bend(field(53, 32)+.45*field(21, 12), 39)
    small = bend(field(14, 7)+.55*field(6, 3)+.21*field(2, 1), 12)
    return 128+40*np.stack((big, small, field(24, 41), field(9, 12)), axis=-1)


def fit(src, dst):
    dst.mkdir(parents=True, exist_ok=True)
    tmp = dst/'mist.map.tmp'
    with tmp.open('wb') as f:
        f.write(struct.pack('<8sIIff', b'KMSMIST2', N, TILE, PITCH, CORNER))
        towers, terrain = land(src)
        towers.tofile(f)
        for a in (terrain, rolls()):
            np.rint(a).clip(0, 255).astype('u1').tofile(f)
    os.replace(tmp, dst/'mist.map')


if __name__ == '__main__':
    fit(*map(Path, sys.argv[1:]))
