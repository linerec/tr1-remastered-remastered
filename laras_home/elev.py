"""Textured orthographic elevation of HD triangles (BUILD GYM.TRG by default): what a wall looks like from one side.
usage: python elev.py rooms axis side a0,a1 h0,h1 y0,y1 [scale] [out]
  axis x|z: the wall's normal axis; side +|-: the viewer stands on the +axis or -axis side, looking across;
  a0,a1: depth band along the axis kept; h0,h1: horizontal extent (z for axis x, x for axis z); y0,y1 vertical.
  Back faces (pointing away from the viewer) are culled; far first, near last; alpha honoured.
  WALLSLAB=backup env reads the original level instead.  -> out\\elev.png (or [out])"""
import os
import struct
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level  # noqa: E402
from trg import read_trg  # noqa: E402

here = os.path.dirname(os.path.abspath(__file__))
GAME_TEX = r'D:\SteamLibrary\steamapps\common\Tomb Raider I-III Remastered\1\TEX'
rooms = [int(v) for v in sys.argv[1].split(',')]
axis, side = sys.argv[2], sys.argv[3]
a0, a1 = [float(v) for v in sys.argv[4].split(',')]
h0, h1 = [float(v) for v in sys.argv[5].split(',')]
y0, y1 = [float(v) for v in sys.argv[6].split(',')]
scale = float(sys.argv[7]) if len(sys.argv) > 7 else 8.0
out = sys.argv[8] if len(sys.argv) > 8 else os.path.join(here, 'out', 'elev.png')
which = os.environ.get('WALLSLAB', 'build')
L = read_level(os.path.join(here, which, 'GYM.PHD'))
T = read_trg(os.path.join(here, which, 'GYM.TRG'), False)
blob = T['blob']
ni, nv = struct.unpack_from('<II', blob, 0)
idx = np.frombuffer(blob, '<u4', ni, 8)
VDT = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])
V = np.frombuffer(blob, VDT, nv, 8 + ni * 4)
texcache = {}


def tex(tid):
    if tid not in texcache:
        im = None
        for d in (os.path.join(here, which, 'TEX'), os.path.join(here, 'build', 'TEX'), GAME_TEX):
            p = os.path.join(d, f'{tid}.DDS')
            if os.path.exists(p):
                try:
                    im = np.asarray(Image.open(p).convert('RGBA').resize((256, 256))).astype(np.float32) / 255
                except Exception:   # noqa: BLE001
                    pass
                break
        texcache[tid] = im
    return texcache[tid]


W = int((h1 - h0) / scale) + 1
H = int((y1 - y0) / scale) + 1
img = np.zeros((H, W, 3), np.float32)
img[:] = (0.25, 0.3, 0.35)
ai = 0 if axis == 'x' else 2
hi = 2 if axis == 'x' else 0
sg = 1 if side == '+' else -1
# horizontal screen direction: viewer on +x looking -x sees +z to the right? keep world h increasing to the right
# when the viewer is on the - side, mirror so the picture is what the viewer sees.
flip = (axis == 'x' and side == '-') or (axis == 'z' and side == '+')
tris = []
for ri in rooms:
    r = L.rooms[ri]
    tr = T['rooms'][ri]
    for k in range(tr['n44']):
        rec = struct.unpack_from('<iffffiiiiii', tr['r44'], k * 44)
        s, n = rec[5], rec[6] + rec[8] + rec[10]
        tri = idx[s:s + n].reshape(-1, 3)
        if not len(tri):
            continue
        vs = V[tri]
        p = vs['p'][:, :, :3].astype(float)
        p[:, :, 0] += r.x
        p[:, :, 2] += r.z
        a = p[:, :, ai]
        keep = (a >= a0).all(1) & (a <= a1).all(1)
        keep &= ~((p[:, :, hi] < h0).all(1) | (p[:, :, hi] > h1).all(1) | (p[:, :, 1] < y0).all(1) | (p[:, :, 1] > y1).all(1))
        e1 = p[:, 1] - p[:, 0]
        e2 = p[:, 2] - p[:, 0]
        nrm = np.cross(e1, e2)
        vn = vs['n'][:, 0, :3].astype(float) - 127
        keep &= (vn[:, ai] * sg) > 20
        for t in np.where(keep)[0]:
            lay = int(vs['n'][t, 0, 3])
            tid = T['ids'][lay - 1] if 0 < lay <= len(T['ids']) else None
            uv = np.stack([vs['l'][t, :, 3], vs['c'][t, :, 3]], 1).astype(float) / 255
            col = vs['c'][t, :, :3].astype(float)
            tris.append((a[t].mean() * sg, p[t], uv, tid, rec[0]))
tris.sort(key=lambda q: q[0])
for depth, p, uv, tid, rtype in tris:
    hx = (p[:, hi] - h0) / scale
    if flip:
        hx = (h1 - p[:, hi]) / scale
    vy = (p[:, 1] - y0) / scale
    xmin, xmax = int(max(0, np.floor(hx.min()))), int(min(W - 1, np.ceil(hx.max())))
    ymin, ymax = int(max(0, np.floor(vy.min()))), int(min(H - 1, np.ceil(vy.max())))
    if xmin > xmax or ymin > ymax:
        continue
    gx, gy = np.meshgrid(np.arange(xmin, xmax + 1) + 0.5, np.arange(ymin, ymax + 1) + 0.5)
    d = (hx[1] - hx[0]) * (vy[2] - vy[0]) - (hx[2] - hx[0]) * (vy[1] - vy[0])
    if abs(d) < 1e-9:
        continue
    w1 = ((gx - hx[0]) * (vy[2] - vy[0]) - (hx[2] - hx[0]) * (gy - vy[0])) / d
    w2 = ((hx[1] - hx[0]) * (gy - vy[0]) - (gx - hx[0]) * (vy[1] - vy[0])) / d
    w0 = 1 - w1 - w2
    m = (w0 >= -0.01) & (w1 >= -0.01) & (w2 >= -0.01)
    if not m.any():
        continue
    T_ = tex(tid) if tid is not None else None
    if T_ is None:
        c = np.array([1.0, 0.0, 1.0, 1.0])
        rgba = np.broadcast_to(c, m.shape + (4,))
    else:
        u = (w0 * uv[0, 0] + w1 * uv[1, 0] + w2 * uv[2, 0]) % 1.0
        v = (w0 * uv[0, 1] + w1 * uv[1, 1] + w2 * uv[2, 1]) % 1.0
        rgba = T_[(v * 255).astype(int).clip(0, 255), (u * 255).astype(int).clip(0, 255)]
    sub = img[ymin:ymax + 1, xmin:xmax + 1]
    al = (rgba[..., 3] * m)[..., None]
    if rtype == 14:
        al = al * 0.6
    sub[:] = sub * (1 - al) + rgba[..., :3] * al
Image.fromarray((img.clip(0, 1) * 255).astype(np.uint8)).save(out)
print('ok', out, W, H, len(tris), 'tris')
