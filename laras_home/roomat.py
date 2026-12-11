"""Rooms containing world (x, z), with the sector floor/ceiling. Args: x z [build|backup]."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level
here = os.path.dirname(os.path.abspath(__file__))
x, z = int(sys.argv[1]), int(sys.argv[2])
L = read_level(os.path.join(here, sys.argv[3] if len(sys.argv) > 3 else 'build', 'GYM.PHD'))
for i, r in enumerate(L.rooms):
    sx, sz = (x - r.x) // 1024, (z - r.z) // 1024
    if 0 < sx < r.nx - 1 and 0 < sz < r.nz - 1:
        s = r.sectors[sx * r.nz + sz]
        print('room %d flags %#x  sector (%d,%d) floor %d ceil %d box %d below %d above %d' % (i, r.flags, sx, sz, s[3] * 256, s[5] * 256, s[1], s[2], s[4]))
