import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level
L = read_level(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build', 'GYM.PHD'))
for ri in range(7, 15):
    r = L.rooms[ri]
    print(ri, 'x', r.x // 1024, '..', r.x // 1024 + r.nx, 'z', r.z // 1024, '..', r.z // 1024 + r.nz, 'y', r.yt, r.yb, 'flags', hex(r.flags),
          'portals', [(p['room'], p['normal']) for p in r.portals])
