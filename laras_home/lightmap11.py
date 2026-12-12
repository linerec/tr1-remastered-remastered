"""Top view of room 11's HD floor (rec 0) vertex colours: 'l' rgb (left) and 'c' rgb (right), crate cells outlined.
usage: python lightmap11.py [build|backup]  -> out\\lightmap11.png"""
import os
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level  # noqa: E402
from trg import read_trg  # noqa: E402

here = os.path.dirname(os.path.abspath(__file__))
which = sys.argv[1] if len(sys.argv) > 1 else 'backup'
L = read_level(os.path.join(here, which, 'GYM.PHD'))
T = read_trg(os.path.join(here, which, 'GYM.TRG'), False)
r = L.rooms[11]
blob = T['blob']
ni, nv = struct.unpack_from('<II', blob, 0)
idx = np.frombuffer(blob, '<u4', ni, 8)
VDT = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])
V = np.frombuffer(blob, VDT, nv, 8 + ni * 4)
tr = T['rooms'][11]
rec = struct.unpack_from('<iffffiiiiii', tr['r44'], 0)
t = idx[rec[5]:rec[5] + rec[6] + rec[8] + rec[10]].reshape(-1, 3)
vs = V[t]
S = 0.08                                      # px per unit
X0, Z0, X1, Z1 = 44 * 1024, 34 * 1024, 58 * 1024, 46 * 1024
W, H = int((X1 - X0) * S), int((Z1 - Z0) * S)
CRATES = [(48, 42), (51, 42), (47, 41), (49, 41), (52, 41), (48, 40), (50, 40), (52, 40), (49, 39), (51, 39),
          (49, 38), (52, 38), (48, 37), (50, 37), (51, 37)]
out = Image.new('RGB', (W * 2 + 10, H), (40, 40, 40))
for half, key in ((0, 'l'), (1, 'c')):
    im = Image.new('RGB', (W, H), (0, 0, 60))
    d = ImageDraw.Draw(im)
    for i in range(len(t)):
        pts = [((float(vs['p'][i, j, 0]) + r.x - X0) * S, H - (float(vs['p'][i, j, 2]) + r.z - Z0) * S) for j in range(3)]
        col = tuple(int(c) for c in vs[key][i, :, :3].astype(float).mean(0))
        d.polygon(pts, fill=col)
    for cx, cz in CRATES:
        x0, z0 = (cx * 1024 - X0) * S, H - ((cz + 1) * 1024 - Z0) * S
        d.rectangle([x0, z0, x0 + 1024 * S, z0 + 1024 * S], outline=(255, 0, 0))
    out.paste(im, (half * (W + 10), 0))
out.save(os.path.join(here, 'out', 'lightmap11.png'))
print('ok', W, H)
