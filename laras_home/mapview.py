"""Top-down map of a level: sector floors shaded by height, walls dark, room numbers, portals.
Args: [build|backup] [out.png] [scale px per sector]."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PIL import Image, ImageDraw
from trlev import read_level

here = os.path.dirname(os.path.abspath(__file__))
w = sys.argv[1] if len(sys.argv) > 1 else 'build'
out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(here, 'gt', 'rock', 'shots', 'map.png')
S = int(sys.argv[3]) if len(sys.argv) > 3 else 12
L = read_level(os.path.join(here, w, 'GYM.PHD'))

x0 = min(r.x for r in L.rooms); z0 = min(r.z for r in L.rooms)
x1 = max(r.x + r.nx * 1024 for r in L.rooms); z1 = max(r.z + r.nz * 1024 for r in L.rooms)
W, H = (x1 - x0) // 1024 * S, (z1 - z0) // 1024 * S
img = Image.new('RGB', (W + 1, H + 1), (20, 20, 24))
d = ImageDraw.Draw(img)


def px(x, z):                      # north (+z) up
    return (x - x0) / 1024 * S, H - (z - z0) / 1024 * S


# lowest room first so upper floors draw on top
order = sorted(range(len(L.rooms)), key=lambda i: -L.rooms[i].yb)
for i in order:
    r = L.rooms[i]
    for sx in range(r.nx):
        for sz in range(r.nz):
            s = r.sectors[sx * r.nz + sz]
            floor = s[3] * 256
            a = px(r.x + sx * 1024, r.z + (sz + 1) * 1024)
            b = px(r.x + (sx + 1) * 1024, r.z + sz * 1024)
            if s[3] == -127 or (s[1] == 0xFFFF and s[2] == 255):
                continue                                   # wall / no floor here
            if s[2] != 255:
                continue                                   # a room below shows this sector
            t = max(0, min(1, (floor + 6000) / 12000))      # y down: high ground is bright
            c = (int(70 + 150 * (1 - t)), int(110 + 120 * (1 - t)), int(60 + 60 * (1 - t)))
            if r.flags & 1:
                c = (60, 110, 200)
            d.rectangle([a, b], fill=c)
for i, r in enumerate(L.rooms):
    a = px(r.x, r.z + r.nz * 1024); b = px(r.x + r.nx * 1024, r.z)
    col = (255, 210, 80) if i >= 19 else (255, 120, 120)
    d.rectangle([a, b], outline=col)
    for p in r.portals:
        if p['normal'][1] == 0:
            xs = [v[0] + r.x for v in p['verts']]; zs = [v[2] + r.z for v in p['verts']]
            d.line([px(min(xs), min(zs)), px(max(xs), max(zs))], fill=(80, 220, 255), width=2)
    cx, cz = px(r.x + r.nx * 512, r.z + r.nz * 512)
    d.text((cx - 6, cz - 5), str(i), fill=(255, 255, 255))
# grid every 10 sectors with world coordinates
for gx in range((x0 // 10240) * 10240, x1 + 1, 10240):
    d.line([px(gx, z0), px(gx, z1)], fill=(60, 60, 70))
    d.text((px(gx, z0)[0] + 2, H - 12), str(gx), fill=(160, 160, 170))
for gz in range((z0 // 10240) * 10240, z1 + 1, 10240):
    d.line([px(x0, gz), px(x1, gz)], fill=(60, 60, 70))
    d.text((2, px(x0, gz)[1] - 12), str(gz), fill=(160, 160, 170))
img.save(out)
print(out, img.size, 'x', x0, x1, 'z', z0, z1)
