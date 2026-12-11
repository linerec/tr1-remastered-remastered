"""Which rooms of the build occupy a box? usage: python spacecheck.py x0 x1 z0 z1 [ytop ybot]   (sectors; y units)
Lists every room whose sector grid overlaps the box (inner cells, not the border ring) and the floor/ceiling of
each overlapping cell, so a new room can be put where nothing else is."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level

here = os.path.dirname(os.path.abspath(__file__))
L = read_level(os.path.join(here, 'build', 'GYM.PHD'))
x0, x1, z0, z1 = (int(v) for v in sys.argv[1:5])
yt, yb = (int(sys.argv[5]), int(sys.argv[6])) if len(sys.argv) > 6 else (-10 ** 9, 10 ** 9)
for ri, r in enumerate(L.rooms):
    rx, rz = r.x // 1024, r.z // 1024
    if rx + r.nx - 1 < x0 or rx > x1 or rz + r.nz - 1 < z0 or rz > z1:
        continue
    if r.yb < yt or r.yt > yb:
        continue
    cells = []
    for ix in range(r.nx):
        for iz in range(r.nz):
            cx, cz = rx + ix, rz + iz
            if not (x0 <= cx <= x1 and z0 <= cz <= z1):
                continue
            s = r.sectors[ix * r.nz + iz]
            fl, ce = s[3], s[5]
            if fl == -127:
                kind = 'wall' if s[0] == 0 else 'door'
            else:
                kind = f'{fl * 256}/{ce * 256}'
            cells.append(f'({cx},{cz}){kind}')
    print(f'room {ri} x {rx}..{rx + r.nx - 1} z {rz}..{rz + r.nz - 1} y {r.yt}..{r.yb} flags {r.flags:#x}: '
          + ' '.join(cells[:60]) + (' ...' if len(cells) > 60 else ''))
