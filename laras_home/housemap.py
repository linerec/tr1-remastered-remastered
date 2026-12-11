"""Top-down map of the ORIGINAL house (backup\\GYM.PHD) or the build, with item positions: picks a place for things.
usage: python housemap.py [orig|build] [scale] [room,room,...]   -> out\\house_<which>.png"""
import os
import sys

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level

here = os.path.dirname(os.path.abspath(__file__))
which = sys.argv[1] if len(sys.argv) > 1 else 'orig'
S = int(sys.argv[2]) if len(sys.argv) > 2 else 22
only = set(int(v) for v in sys.argv[3].split(',')) if len(sys.argv) > 3 else None
path = os.path.join(here, 'backup', 'GYM.PHD') if which == 'orig' else os.path.join(here, 'build', 'GYM.PHD')
L = read_level(path)
rooms = [(i, r) for i, r in enumerate(L.rooms) if (only is None or i in only)]
x0 = min(r.x for _, r in rooms) // 1024
z0 = min(r.z for _, r in rooms) // 1024
x1 = max(r.x // 1024 + r.nx for _, r in rooms)
z1 = max(r.z // 1024 + r.nz for _, r in rooms)
M = 40
W, H = (x1 - x0) * S + 2 * M, (z1 - z0) * S + 2 * M
img = Image.new('RGB', (W, H), (10, 10, 14))
dr = ImageDraw.Draw(img)


def px(sx, sz):  # sector coords -> image (north = +z at the top)
    return M + (sx - x0) * S, M + (z1 - 1 - sz) * S


fl = [s[3] for _, r in rooms for s in r.sectors if s[3] != -127]
fmin, fmax = min(fl), max(fl)
for ri, r in rooms:
    for ix in range(r.nx):
        for iz in range(r.nz):
            s = r.sectors[ix * r.nz + iz]
            if s[3] == -127 or s[3] <= s[5]:
                continue
            X, Z = px(r.x // 1024 + ix, r.z // 1024 + iz)
            t = (s[3] - fmin) / max(1, fmax - fmin)
            col = (int(60 + 180 * (1 - t)), int(80 + 120 * t), int(200 * t))
            if r.flags & 1:
                col = (30, 90, 220)
            dr.rectangle([X, Z, X + S - 2, Z + S - 2], fill=col)
            if S >= 18:
                dr.text((X + 1, Z + S // 2 - 5), str(s[3]), fill=(0, 0, 0))
for ri, r in rooms:
    X0, Z0 = px(r.x // 1024, r.z // 1024 + r.nz - 1)
    dr.rectangle([X0, Z0, X0 + r.nx * S, Z0 + r.nz * S], outline=(255, 255, 255) if r.alt == -1 else (255, 80, 80))
    dr.text((X0 + 3, Z0 + 2), str(ri), fill=(255, 255, 0))
for k, it in enumerate(L.items):
    oid, room, x, y, z = it[0], it[1], it[2], it[3], it[4]
    if only is not None and room not in only:
        continue
    X = M + (x / 1024 - x0) * S
    Z = M + (z1 - z / 1024) * S
    dr.ellipse([X - 4, Z - 4, X + 4, Z + 4], fill=(255, 40, 40))
    dr.text((X + 5, Z - 6), f'{k}:{oid}', fill=(255, 200, 200))
# axis ticks every 5 sectors
for sx in range((x0 // 5) * 5, x1 + 1, 5):
    X, _ = px(sx, z0)
    dr.text((X, 4), str(sx), fill=(200, 200, 200))
for sz in range((z0 // 5) * 5, z1 + 1, 5):
    _, Z = px(x0, sz)
    dr.text((2, Z + S - 8), str(sz), fill=(200, 200, 200))
os.makedirs(os.path.join(here, 'out'), exist_ok=True)
out = os.path.join(here, 'out', f'house_{which}.png')
img.save(out)
print(out, W, H)
for ri, r in rooms:
    print(ri, 'x', r.x // 1024, '..', r.x // 1024 + r.nx - 1, 'z', r.z // 1024, '..', r.z // 1024 + r.nz - 1,
          'y', r.yt, r.yb, 'flags', hex(r.flags), 'alt', r.alt, '->', [p['room'] for p in r.portals])
for k, it in enumerate(L.items):
    print('item', k, it)
