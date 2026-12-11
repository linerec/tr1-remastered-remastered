import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level
L = read_level(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build', 'GYM.PHD'))
a = [int(v) for v in sys.argv[1:]]
for x, y, z in zip(a[0::3], a[1::3], a[2::3]):
    hits = []
    for ri, r in enumerate(L.rooms):
        if r.x <= x < r.x + r.nx * 1024 and r.z <= z < r.z + r.nz * 1024 and r.yt <= y <= r.yb:
            ix = (x - r.x) // 1024; iz = (z - r.z) // 1024
            s = r.sectors[ix * r.nz + iz]
            hits.append((ri, 'y', r.yt, r.yb, 'sector', s[1:]))
    print((x, y, z), hits)
