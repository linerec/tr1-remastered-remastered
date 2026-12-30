"""run.py fit_m_grid OLD NEW. Extend the file without moving a prop or a grip."""
import math
from pathlib import Path
import struct
import sys

import numpy as np
from numba import njit

import addcar
from pack import CHNK, FACADE, MESH

B = 1024 / 434


@njit
def sample(p, triangles, n, offset):
    # The distant mesh has irregular rings. Intersect the actual face, not
    # the nearest vertex, especially at the shallow end of the headlands.
    out = np.full((n, n), np.nan, np.float32)
    scale = (n-1+2*offset)/1024/B
    for ids in triangles:
        a, b, c = p[ids[0]], p[ids[1]], p[ids[2]]
        x, z = a[0]*scale-offset, a[2]*scale-offset
        u, v = b[0]*scale-offset, b[2]*scale-offset
        s, t = c[0]*scale-offset, c[2]*scale-offset
        lo = max(0, math.ceil(min(x, u, s)-.001))
        hi = min(n-1, math.floor(max(x, u, s)+.001))
        left = max(0, math.ceil(min(z, v, t)-.001))
        right = min(n-1, math.floor(max(z, v, t)+.001))
        if hi < lo or right < left:
            continue
        u, v, s, t = u-x, v-z, s-x, t-z
        det = u*t-v*s
        if not det:
            continue
        for i in range(lo, hi+1):
            for j in range(left, right+1):
                k = ((i-x)*t-(j-z)*s)/det
                l = ((j-z)*u-(i-x)*v)/det
                if min(k, l, 1-k-l) >= -.00001:
                    out[i, j] = a[1]+k*(b[1]-a[1])+l*(c[1]-a[1])
    return out


def ground(old, sec):
    with (old/'far').open('rb') as f:
        tag, nv, ni, tiles, _ = struct.unpack('<8s4I', f.read(24))
        assert tag == b'KMSFAR01'
        f.seek(28*tiles, 1)
        vert = np.fromfile(f, [('p', '<f4', 3), ('bits', 'u1', 8)], nv)
        tri = np.fromfile(f, '<u4', ni).reshape(-1, 3)
    soil = tri[(vert['bits'][tri, 7] == 0).all(axis=1)]
    p = np.ascontiguousarray(vert['p'])
    high = sample(p, soil, 2049, 0.)*434
    # Quarter-block centres on each side of the old water line.
    surf = sample(p, soil, 4096, .5)
    assert np.isfinite(high[1025:]).all() and np.isfinite(high[:, 1025:]).all()
    assert np.isfinite(surf[2048:]).all() and np.isfinite(surf[:, 2048:]).all()
    face = np.where(surf <= -2560/434+.00001, 6, 3).astype('u1')
    face[:2048, :2048] = np.frombuffer(sec[b'SURF'], 'u1').reshape(2048, 2048)
    high[:1025, :1025] = np.frombuffer(sec[b'HGHT'], '<i2').reshape(1025, 1025)
    # The north half can rise beyond int16 even in the old distant scenery.
    base = high.round().clip(-32768, 32767).astype('<i2')
    h = high[:, 1024:].copy()
    base[1:-1, 1025:-1] = 0
    x = (np.arange(1025)[:, None]/2-262)*B
    z = (np.arange(1025)[None, :]/2+512-760)*B
    r = np.hypot(x, z)
    # A seven metre contour road with soft verges, below the eastern scarp.
    grade = math.tan(math.radians(22))
    dr = r-340
    radius = r-np.clip(dr, -4.4, 4.4)*np.clip((24-abs(dr))/19.6, 0, 1)
    cone = 240-grade*radius
    cliff = np.clip((x/B-72)*2, 0, 1)*np.clip((132-abs(z))/42, 0, 1)
    cone -= 45*cliff*np.clip((325-x)/150, 0, 1)
    edge = np.minimum.reduce([np.arange(1025), np.arange(1024, -1, -1)])
    mix = np.minimum(1, np.minimum(edge[:, None], edge[None, :])/40)
    mix *= mix*(3-2*mix)
    h[:1025] = np.maximum(0, cone)*434*mix + h[:1025]*(1-mix)
    h[[0, -1]] = base[[0, -1], 1024:]
    h[:, [0, -1]] = base[:, [1024, -1]]
    u = (np.arange(2048)[:, None]/4+.125-262)*B
    v = (np.arange(2048)[None, :]/4+.125+512-760)*B
    face[:2048, 2048:][abs(np.hypot(u, v)-340) <= 3.5] = 0
    sec[b'HILL'] = struct.pack('<8i', 0, 1024, *h.shape, 0, 0, 0, 0)+h.astype('<f4').tobytes()
    sec[b'HGHT'] = base.tobytes()
    sec[b'SURF'] = face.tobytes()
    print('summit', h[524, 496]/434, 'east sea cells', (face[2048:] == 6).sum())
    return face, h


def chunks(sec, first, h):
    ch = np.zeros((32, 32), CHNK)
    a, b = np.indices(ch.shape)
    ch['c'][:, :, 0] = (a+.5)*32768
    ch['c'][:, :, 2] = (b+.5)*32768
    for i in range(32):
        for j in range(16, 32):
            patch = h[64*i:64*i+65, 64*(j-16):64*(j-16)+65]
            ch['low'][i, j], ch['high'][i, j] = patch.min(), patch.max()
    ch['c'][:, :, 1] = (ch['high']+ch['low'])/2
    ch['r'] = np.hypot(24576, (ch['high']-ch['low'])/2)
    ch[:16, :16] = np.frombuffer(sec[b'CHNK'], CHNK).reshape(16, 16)
    meshes = np.frombuffer(sec[b'MESH'], MESH)
    land = np.zeros(ch.shape, MESH)
    land['scale'] = 2
    land[:16, :16] = meshes[ch['mesh'][:16, :16]]
    ch['mesh'] = first+a*32+b
    sec[b'CHNK'] = ch.tobytes()
    sec[b'MESH'] = meshes[:first].tobytes()+land.tobytes()
    fronts = np.frombuffer(sec[b'FACD'], FACADE).copy()
    fronts['chunk'] += (fronts['chunk']//16)*16
    sec[b'FACD'] = fronts.tobytes()
    goods = np.zeros((32, 32, 2), '<u4')
    goods[:16, :16] = np.frombuffer(sec[b'GDS3'], '<u4').reshape(16, 16, 2)
    sec[b'GDS3'] = goods.tobytes()


def grids(sec, face):
    for name, length in ((b'HCEL', 257**2), (b'WGCL', 256**2+1)):
        index = np.frombuffer(sec[name], '<u4')
        assert index[16384] == index[-1]
        counts = np.zeros(length, '<u4')
        counts[:65536].reshape(256, 256)[:128, :128] = np.diff(index[:16385]).reshape(128, 128)
        sec[name] = (counts.cumsum(dtype='<u4')-counts).tobytes()
    sky = np.full((8, 512, 512), 255, 'u1')
    sky[:, :256, :256] = np.frombuffer(sec[b'SKYV'], 'u1').reshape(8, 256, 256)
    sec[b'SKYV'] = sky.tobytes()
    head = np.frombuffer(sec[b'SNDH'], '<u4').copy()
    names = sec[b'SNDN'].split(b'\0')
    beds = np.zeros((head[2], 256, 256), 'u1')
    wet = face[8::16, 8::16] == 6
    beds[names.index(b'bed_sea')] = wet*155
    beds[names.index(b'bed_leaves')] = (~wet)*64
    beds[:, :128, :128] = np.frombuffer(sec[b'SNDB'], 'u1').reshape(-1, 128, 128)
    room = np.zeros((512, 512, 4), 'u1')
    room[:, :, 0] = 255
    room[:, :, 3] = (face[4::8, 4::8] == 6)*4
    room[:256, :256] = np.frombuffer(sec[b'SNDE'], 'u1').reshape(256, 256, 4)
    head[[1, 3]] *= 2
    sec[b'SNDH'], sec[b'SNDB'], sec[b'SNDE'] = head.tobytes(), beds.tobytes(), room.tobytes()


def fit(old, new):
    assert old.resolve() != new.resolve()
    head, order, sec = addcar.load(str(old/'city.trc'))
    assert head[1:3] == [512, 32] and b'HILL' not in sec
    face, h = ground(old, sec)
    chunks(sec, head[4], h)
    grids(sec, face)
    head[1] = 1024
    order.append((b'HILL', 4))
    new.mkdir(parents=True, exist_ok=True)
    addcar.save(str(new/'city.trc'), head, order, sec)


if __name__ == '__main__':
    fit(*map(Path, sys.argv[1:]))
