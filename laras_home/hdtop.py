"""Top-down render of HD room meshes (painter's order by height), coloured by record type.
Args: rooms (comma list) out.png [px per 1024]."""
import sys, os, struct
import numpy as np
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import read_level

here = os.path.dirname(os.path.abspath(__file__))
rooms = [int(a) for a in sys.argv[1].split(',')]
out = sys.argv[2]; S = float(sys.argv[3]) if len(sys.argv) > 3 else 24
T = read_trg(os.path.join(here, 'build', 'GYM.TRG'), False)
L = read_level(os.path.join(here, 'build', 'GYM.PHD'))
VDT = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])
b = T['blob']; ni, nv = struct.unpack_from('<II', b, 0)
idx = np.frombuffer(b, '<u4', ni, 8); V = np.frombuffer(b, VDT, nv, 8 + ni * 4)
TYPE_COL = {0: (150, 150, 150), 6: (255, 60, 60), 7: (40, 170, 40), 8: (120, 230, 80), 3: (80, 140, 255),
            14: (255, 200, 0), 2: (200, 80, 255), 17: (0, 255, 255)}
tris = []
for r in rooms:
    rm = L.rooms[r]; tr = T['rooms'][r]
    for k in range(tr['n44']):
        rec = struct.unpack_from('<iffffiiiiii', tr['r44'], k * 44)
        q = idx[rec[5]:rec[5] + rec[6] + rec[8] + rec[10]].reshape(-1, 3)
        p = V['p'][q][:, :, :3].astype(float)
        p[:, :, 0] += rm.x; p[:, :, 2] += rm.z
        sh = V['c'][q][:, :, :3].astype(float).mean((1, 2)) / 160
        for t, s in zip(p, sh):
            tris.append((t[:, 1].min(), t, rec[0], s))
allp = np.array([t[1] for t in tris]).reshape(-1, 3)
x0, x1 = allp[:, 0].min(), allp[:, 0].max(); z0, z1 = allp[:, 2].min(), allp[:, 2].max()
W, H = int((x1 - x0) / 1024 * S) + 1, int((z1 - z0) / 1024 * S) + 1
img = Image.new('RGB', (W, H), (0, 0, 0)); d = ImageDraw.Draw(img)
tris.sort(key=lambda t: -t[0])          # lowest first (y down: bigger y is lower)
for _, t, ty, s in tris:
    c = TYPE_COL.get(ty, (255, 255, 255)); s = min(1.3, 0.35 + s)
    d.polygon([((v[0] - x0) / 1024 * S, H - (v[2] - z0) / 1024 * S) for v in t], fill=tuple(int(min(255, ch * s)) for ch in c))
for gx in range(int(x0 // 1024) * 1024, int(x1) + 1, 1024):
    if gx % 4096 == 0:
        d.line([((gx - x0) / 1024 * S, 0), ((gx - x0) / 1024 * S, H)], fill=(90, 0, 90))
        d.text(((gx - x0) / 1024 * S + 2, 2), str(gx), fill=(255, 0, 255))
for gz in range(int(z0 // 1024) * 1024, int(z1) + 1, 1024):
    if gz % 4096 == 0:
        d.line([(0, H - (gz - z0) / 1024 * S), (W, H - (gz - z0) / 1024 * S)], fill=(90, 0, 90))
        d.text((2, H - (gz - z0) / 1024 * S + 2), str(gz), fill=(255, 0, 255))
img.save(out); print(out, img.size, 'x', x0, x1, 'z', z0, z1, 'tris', len(tris))
