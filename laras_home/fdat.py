import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level
from build_home import fd_parse
L = read_level(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build', 'GYM.PHD'))
x, z = int(sys.argv[1]), int(sys.argv[2])
for ri, r in enumerate(L.rooms):
    ix = (x - r.x) // 1024; iz = (z - r.z) // 1024
    if 0 <= ix < r.nx and 0 <= iz < r.nz:
        s = r.sectors[ix * r.nz + iz]
        print('room', ri, 'y', r.yt, r.yb, 'sector', ix, iz, s, 'fd', [(hex(w), d) for w, d in fd_parse(L.floordata, s[0])])
fd5 = []
for ri, r in enumerate(L.rooms):
    for k, s in enumerate(r.sectors):
        for w, d in fd_parse(L.floordata, s[0]):
            if (w & 0x1F) == 5: fd5.append((ri, k // r.nz, k % r.nz))
print('sectors with function 5:', len(fd5), fd5[:20])
