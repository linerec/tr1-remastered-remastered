"""overlap.py ROOM [ROOM...] [--phd PATH]: rooms whose box (x, z sectors inside the walls, y top..bottom) overlaps
the given rooms' boxes, and the given rooms' portals. Default PHD: the installed GYM.PHD."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level

args = sys.argv[1:]
path = r'C:\Program Files (x86)\Steam\steamapps\common\Tomb Raider I-III Remastered\1\DATA\GYM.PHD'
if '--phd' in args:
    k = args.index('--phd'); path = args[k + 1]; del args[k:k + 2]
L = read_level(path)


def box(r):
    return (r.x + 1024, r.x + (r.nx - 1) * 1024, r.yt, r.yb, r.z + 1024, r.z + (r.nz - 1) * 1024)


for a in map(int, args):
    ra = L.rooms[a]
    A = box(ra)
    print(f'room {a}: x {A[0]}..{A[1]} y {A[2]}..{A[3]} z {A[4]}..{A[5]} flags {ra.flags:04X} alt {ra.alt}; portals to '
          f'{[p["room"] for p in ra.portals]}')
    for i, r in enumerate(L.rooms):
        if i == a:
            continue
        B = box(r)
        if A[0] < B[1] and B[0] < A[1] and A[2] < B[3] and B[2] < A[3] and A[4] < B[5] and B[4] < A[5]:
            print(f'   overlaps room {i}: x {B[0]}..{B[1]} y {B[2]}..{B[3]} z {B[4]}..{B[5]} flags {r.flags:04X}'
                  f'{" (portal)" if any(p["room"] == i for p in ra.portals) else ""}')
