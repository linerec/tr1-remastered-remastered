"""Top-down map of a level: each sector coloured by floor height, walls dark, room outlines and numbers, portals."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level, GAME
from PIL import Image, ImageDraw, ImageFont
g, name = sys.argv[1], sys.argv[2]
S = int(sys.argv[3]) if len(sys.argv) > 3 else 12
L = read_level(os.path.join(GAME, g, 'DATA', name))
x0 = min(r.x for r in L.rooms) // 1024; z0 = min(r.z for r in L.rooms) // 1024
x1 = max(r.x // 1024 + r.nx for r in L.rooms); z1 = max(r.z // 1024 + r.nz for r in L.rooms)
W, H = (x1 - x0) * S + 1, (z1 - z0) * S + 1
img = Image.new('RGB', (W, H), (10, 10, 14))
dr = ImageDraw.Draw(img)
fl = []
for r in L.rooms:
    for s in r.sectors:
        if s[3] != -127: fl.append(s[3])
fmin, fmax = min(fl), max(fl)
def px(sx, sz):  # sector coords -> image (z up = north at top)
    return (sx - x0) * S, (z1 - 1 - sz) * S
only = set(int(v) for v in sys.argv[4].split(',')) if len(sys.argv) > 4 else None
for ri, r in enumerate(L.rooms):
    if only and ri not in only: continue
    if r.alt != -1 and False: pass
    for ix in range(r.nx):
        for iz in range(r.nz):
            s = r.sectors[ix * r.nz + iz]
            X, Z = px(r.x // 1024 + ix, r.z // 1024 + iz)
            if s[3] == -127 or (s[3] <= s[5]):
                continue
            t = (s[3] - fmin) / max(1, fmax - fmin)
            col = (int(60 + 180 * (1 - t)), int(80 + 120 * t), int(200 * t))
            if r.flags & 1: col = (30, 90, 220)
            dr.rectangle([X, Z, X + S - 1, Z + S - 1], fill=col)
for ri, r in enumerate(L.rooms):
    if only and ri not in only: continue
    X0, Z0 = px(r.x // 1024, r.z // 1024 + r.nz - 1)
    dr.rectangle([X0, Z0, X0 + r.nx * S, Z0 + r.nz * S], outline=(255, 255, 255) if r.alt == -1 else (255, 80, 80))
    dr.text((X0 + 3, Z0 + 2), str(ri), fill=(255, 255, 0))
img.save(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'out', f'top_{g}_{name.split(".")[0]}.png'))
print(W, H, 'floor range', fmin, fmax)
for ri, r in enumerate(L.rooms):
    print(ri, 'pos', r.x // 1024, r.z // 1024, 'size', r.nx, r.nz, 'y', r.yt, r.yb, 'flags', hex(r.flags), 'alt', r.alt,
          'portals->', [p['room'] for p in r.portals], 'statics', len(r.statics), 'lights', len(r.lights))
