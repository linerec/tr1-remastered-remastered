"""HD (TRM) model preview: front (looking +z) and side (looking -x) views, textured, z-buffered.
Args: NAME [NAME...] -> out/mv/trm_<NAME>.png ; bounds printed. TRM: 'TRM\\x02', header, u32 ntex, u16 ids,
then u32 0, u32 nidx, u32 nvert, u16 indices, 24-byte vertices (3 float pos, n xyz + layer, 3 b + u, 3 b + v)."""
import os
import struct
import sys

import numpy as np
from PIL import Image

G = r'C:\Program Files (x86)\Steam\steamapps\common\Tomb Raider I-III Remastered\1'
HERE = os.path.dirname(os.path.abspath(__file__))


def read_trm(name):
    b = open(os.path.join(G, 'ITEM', name + '.TRM'), 'rb').read()
    o = 0x34
    ntex = struct.unpack_from('<I', b, o)[0]; o += 4
    tex = struct.unpack_from('<%dH' % ntex, b, o); o += 2 * ntex
    o = (o + 3) & ~3
    _, ni, nv = struct.unpack_from('<III', b, o); o += 12
    idx = np.frombuffer(b, '<u2', ni, o); o += ni * 2
    o = (o + 3) & ~3
    raw = np.frombuffer(b, np.uint8, nv * 24, o).reshape(nv, 24)
    P = np.frombuffer(raw[:, :12].tobytes(), '<f4').reshape(nv, 3).astype(float)
    uv = np.stack([raw[:, 19], raw[:, 23]], 1).astype(float)
    lay = raw[:, 15 - 4 + 4 - 4 + 3 + 0]  # byte 15? (kept for reference)
    return tex, idx.reshape(-1, 3), P, uv, raw


def render(tex, tri, P, uv, axes, size=420):
    texim = np.array(Image.open(os.path.join(G, 'TEX', f'{tex[0]}.DDS')).convert('RGB'))
    th, tw = texim.shape[:2]
    au, av, ad, sd = axes
    lo, hi = P.min(0), P.max(0)
    ext = max(hi[au] - lo[au], hi[av] - lo[av], 1)
    sc = (size - 20) / ext
    X = 10 + (P[:, au] - lo[au]) * sc; Yv = 10 + (P[:, av] - lo[av]) * sc; Z = P[:, ad] * sd
    img = np.full((size, size, 3), 60, np.uint8); zb = np.full((size, size), 1e18)
    for t in tri:
        xs, ys, zs = X[t], Yv[t], Z[t]
        x0, x1 = int(max(0, np.floor(xs.min()))), int(min(size - 1, np.ceil(xs.max())))
        y0, y1 = int(max(0, np.floor(ys.min()))), int(min(size - 1, np.ceil(ys.max())))
        if x1 < x0 or y1 < y0:
            continue
        gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        d = (ys[1] - ys[2]) * (xs[0] - xs[2]) + (xs[2] - xs[1]) * (ys[0] - ys[2])
        if abs(d) < 1e-9:
            continue
        w0 = ((ys[1] - ys[2]) * (gx - xs[2]) + (xs[2] - xs[1]) * (gy - ys[2])) / d
        w1 = ((ys[2] - ys[0]) * (gx - xs[2]) + (xs[0] - xs[2]) * (gy - ys[2])) / d
        w2 = 1 - w0 - w1
        m = (w0 >= -1e-3) & (w1 >= -1e-3) & (w2 >= -1e-3)
        if not m.any():
            continue
        z = w0 * zs[0] + w1 * zs[1] + w2 * zs[2]
        sub = zb[y0:y1 + 1, x0:x1 + 1]
        m &= z < sub
        u = (w0 * uv[t[0], 0] + w1 * uv[t[1], 0] + w2 * uv[t[2], 0]) / 256 * tw
        v = (w0 * uv[t[0], 1] + w1 * uv[t[1], 1] + w2 * uv[t[2], 1]) / 256 * th
        col = texim[np.clip(v.astype(int), 0, th - 1), np.clip(u.astype(int), 0, tw - 1)]
        sub[m] = z[m]
        img[y0:y1 + 1, x0:x1 + 1][m] = col[m]
    return Image.fromarray(img)


if __name__ == '__main__':
    for name in sys.argv[1:]:
        tex, tri, P, uv, raw = read_trm(name)
        a = render(tex, tri, P, uv, (0, 1, 2, 1)); b = render(tex, tri, P, uv, (2, 1, 0, -1))
        out = Image.new('RGB', (844, 420)); out.paste(a, (0, 0)); out.paste(b, (424, 0))
        out.save(os.path.join(HERE, 'out', 'mv', f'trm_{name}.png'))
        print(name, 'tex', tex, 'tris', len(tri), 'bounds', P.min(0).astype(int).tolist(), P.max(0).astype(int).tolist())
