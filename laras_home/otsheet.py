"""Classic object texture sheet: python otsheet.py rooms(comma list or a-b) out.png - the objtex used by those rooms'
faces, each with its index and use count."""
import os
import sys
from collections import Counter

import numpy as np
from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
L = read_level(os.path.join(HERE, 'build', 'GYM.PHD'))
spec = sys.argv[1]
rooms = []
for part in spec.split(','):
    if '-' in part:
        a, b = part.split('-'); rooms += list(range(int(a), int(b) + 1))
    else:
        rooms.append(int(part))
cnt = Counter()
for r in rooms:
    rm = L.rooms[r]
    for q in rm.quads:
        cnt[q[4] & 0x7FFF] += 1
    for t in rm.tris:
        cnt[t[3] & 0x7FFF] += 1
pal = np.clip(np.frombuffer(L.palette, np.uint8).reshape(256, 3).astype(int) * 4, 0, 255).astype(np.uint8)
ids = sorted(cnt)
C, TS = 16, 96
im = Image.new('RGB', (C * TS, ((len(ids) + C - 1) // C) * (TS + 12)), (30, 30, 30))
d = ImageDraw.Draw(im)
for k, i in enumerate(ids):
    attr, tile, uv = L.objtex[i]
    xs = [c[1] for c in uv]; ys = [c[3] for c in uv]
    if uv[3] == (0, 0, 0, 0):
        xs, ys = xs[:3], ys[:3]
    t = np.frombuffer(L.tiles8[tile & 0x7FFF], np.uint8).reshape(256, 256)[min(ys):max(ys) + 1, min(xs):max(xs) + 1]
    sub = Image.fromarray(pal[t]).resize((TS - 4, TS - 4), Image.NEAREST)
    x, y = (k % C) * TS, (k // C) * (TS + 12)
    im.paste(sub, (x + 2, y + 2))
    d.text((x + 2, y + TS - 2), f'{i} x{cnt[i]}', fill=(255, 255, 0))
im.save(sys.argv[2]); print(sys.argv[2], len(ids))
