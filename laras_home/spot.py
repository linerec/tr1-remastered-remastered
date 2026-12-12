"""spot.py x z [x z ...] -> the room whose floor is walkable at (x, z) and its floor height (for Teleport.ps1)."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level
L = read_level(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build', 'GYM.PHD'))
a = [int(v) for v in sys.argv[1:]]
for x, z in zip(a[0::2], a[1::2]):
    out = []
    for ri, r in enumerate(L.rooms):
        ix = (x - r.x) // 1024; iz = (z - r.z) // 1024
        if 1 <= ix < r.nx - 1 and 1 <= iz < r.nz - 1:
            s = r.sectors[ix * r.nz + iz]
            if s[3] != -127 and s[2] == 255:
                out.append((ri, s[3] * 256, s[5] * 256))
    print(x, z, out)
