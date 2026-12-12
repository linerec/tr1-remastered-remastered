"""Offline look at the classic (PHD) geometry: rooms' quads and triangles drawn flat in each object texture's mean
colour times the vertex light, painter's order, plus static meshes as trunk markers.
Args: rooms (comma) out.png  [top | cam:x,y,z,heading_deg,pitch_deg]  (build level)"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level  # noqa: E402

here = os.path.dirname(os.path.abspath(__file__))
L = read_level(os.path.join(here, 'build', 'GYM.PHD'))
pal = np.clip(np.frombuffer(L.palette, np.uint8).reshape(256, 3).astype(int) * 4, 0, 255)
tiles = [np.frombuffer(t, np.uint8).reshape(256, 256) for t in L.tiles8]
mean = {}


def colour(t):
    t &= 0x7FFF
    if t not in mean:
        attr, tile, uv = L.objtex[t]
        pts = [(c[1], c[3]) for c in uv]
        xs = [p[0] for p in pts]; ys = [p[1] for p in pts]
        tl = tiles[tile & 0x7FFF][min(ys):max(ys) + 1, min(xs):max(xs) + 1]
        mean[t] = pal[tl].reshape(-1, 3).mean(0) if tl.size else np.array([255, 0, 255])
    return mean[t]


rooms = [int(a) for a in sys.argv[1].split(',')]
mode = sys.argv[3] if len(sys.argv) > 3 else 'top'
polys = []
for ri in rooms:
    rm = L.rooms[ri]
    V = np.array([(v[0] + rm.x, v[1], v[2] + rm.z) for v in rm.verts], float)
    lit = np.array([v[3] for v in rm.verts], float)
    for f in list(rm.quads) + list(rm.tris):
        ids = f[:-1]
        k = max(0.15, 1.0 - lit[list(ids)].mean() / 8192.0 * 1.1)
        polys.append((V[list(ids)], colour(f[-1]) * k))
W, Hh = 1400, 900
img = Image.new('RGB', (W, Hh), (120, 160, 210))
d = ImageDraw.Draw(img)
if mode == 'top':
    allp = np.concatenate([p for p, c in polys])
    x0, x1, z0, z1 = allp[:, 0].min(), allp[:, 0].max(), allp[:, 2].min(), allp[:, 2].max()
    sc = min((W - 20) / (x1 - x0), (Hh - 20) / (z1 - z0))
    polys.sort(key=lambda pc: -pc[0][:, 1].mean())          # low first (y down)
    for p, c in polys:
        d.polygon([(10 + (x - x0) * sc, Hh - 10 - (z - z0) * sc) for x, y, z in p], fill=tuple(int(v) for v in c))
    for ri in rooms:
        for s in L.rooms[ri].statics:
            x, z = 10 + (s[0] - x0) * sc, Hh - 10 - (s[2] - z0) * sc
            d.ellipse((x - 3, z - 3, x + 3, z + 3), fill=(90, 50, 20))
else:
    cx, cy, cz, hd, pt = [float(v) for v in mode.split(':')[1].split(',')]
    a, b = math.radians(hd), math.radians(pt)
    fwd = np.array([math.sin(a) * math.cos(b), math.sin(b), math.cos(a) * math.cos(b)])   # pitch > 0 looks down
    right = np.array([math.cos(a), 0, -math.sin(a)])
    up = np.cross(fwd, right)                                   # y-down world: this points to -y for level views
    up = -up if up[1] > 0 else up
    f = W / 2 / math.tan(math.radians(40))
    items = []
    for p, c in polys:
        rel = p - np.array([cx, cy, cz])
        zc = rel @ fwd
        if (zc < 64).any():
            continue
        xs = rel @ right / zc * f + W / 2
        ys = -(rel @ up) / zc * f + Hh / 2
        items.append((zc.mean(), list(zip(xs, ys)), c))
    items.sort(key=lambda t: -t[0])
    for z, pts, c in items:
        fog = min(1.0, max(0.0, (z - 8192) / 16384))
        col = np.array(c) * (1 - fog) + np.array([120, 160, 210]) * fog
        d.polygon(pts, fill=tuple(int(v) for v in col))
img.save(os.path.join(here, 'out', sys.argv[2]))
print(os.path.join(here, 'out', sys.argv[2]), len(polys), 'faces')
