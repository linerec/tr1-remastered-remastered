"""List the climbable walls (floor-data function 6, TR2/TR3) of a TR2/TR3 level, and for ASSAULT which of them sit in
rooms ported into GYM (build_home.EX). Usage: python -I climbmap.py [level path]"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level          # noqa: E402
import build_home as bh               # noqa: E402

DIRS = {0x100: 'N(+z)', 0x200: 'E(+x)', 0x400: 'S(-z)', 0x800: 'W(-x)'}


def climb_cells(L):
    out = []
    for ri, r in enumerate(L.rooms):
        for k, s in enumerate(r.sectors):
            if not s[0]:
                continue
            for w, d in bh.fd_parse(L.floordata, s[0]):
                if (w & 0x1F) == 6:
                    cx, cz = k // r.nz, k % r.nz
                    out.append((ri, cx, cz, r.x // 1024 + cx, r.z // 1024 + cz, w & 0x0F00, s[3], s[5]))
    return out


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(bh.GAME, '2', 'DATA', 'ASSAULT.TR2')
    L = read_level(path)
    cells = climb_cells(L)
    ported = {e: k for k, e in enumerate(bh.EX)}
    print(f'{len(cells)} climbable sectors in {os.path.basename(path)}')
    for ri, cx, cz, wx, wz, bits, fl, ce in cells:
        names = '+'.join(v for b, v in DIRS.items() if bits & b)
        tag = f'ported #{ported[ri]}' if ri in ported and 'ASSAULT' in path.upper() else ''
        print(f'room {ri:3d} cell ({cx:2d},{cz:2d}) world sector ({wx:3d},{wz:3d}) climb {names:12s} '
              f'floor {fl * 256:6d} ceil {ce * 256:6d} {tag}')


if __name__ == '__main__':
    main()
