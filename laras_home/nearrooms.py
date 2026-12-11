import sys, os, struct
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level
from trg import read_trg
here = os.path.dirname(os.path.abspath(__file__))
L = read_level(os.path.join(here, 'build', 'GYM.PHD')); T = read_trg(os.path.join(here, 'build', 'GYM.TRG'), False)
cx, cy, cz = 64510, 1677, 39698
for i, rm in enumerate(L.rooms):
    x0, z0 = rm.x, rm.z; x1, z1 = rm.x + rm.nx * 1024, rm.z + rm.nz * 1024
    mx, mz = (x0 + x1) / 2 - cx, (z0 + z1) / 2 - cz
    ang = np.degrees(np.arctan2(mz, mx))
    if 15 < ang < 80 or i in (1, 15):
        print(i, 'x %d..%d z %d..%d y %d..%d' % (x0 // 1024, x1 // 1024, z0 // 1024, z1 // 1024, rm.yt, rm.yb), 'ang %.0f dist %.0f' % (ang, np.hypot(mx, mz)), 'phd flags', hex(rm.flags), 'trg', hex(T['rooms'][i]['flags']), 'portals', [p['room'] for p in rm.portals])
