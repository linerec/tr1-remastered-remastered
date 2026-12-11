import sys, os, struct
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level
from trg import read_trg
here = os.path.dirname(os.path.abspath(__file__))
src = sys.argv[1] if len(sys.argv) > 1 else 'backup'
L = read_level(os.path.join(here, src, 'GYM.PHD')); T = read_trg(os.path.join(here, src, 'GYM.TRG'), False)
VDT = np.dtype([('p','<i2',4),('n','u1',4),('l','u1',4),('c','u1',4)])
blob = T['blob']; ni, nv = struct.unpack_from('<II', blob, 0)
idx = np.frombuffer(blob, '<u4', ni, 8); V = np.frombuffer(blob, VDT, nv, 8 + ni * 4)
for r, rm in enumerate(L.rooms[:19]):
    tr = T['rooms'][r]; parts = []
    for k in range(tr['n44']):
        rec = struct.unpack_from('<iffffiiiiii', tr['r44'], k * 44)
        parts.append(idx[rec[5]:rec[5] + rec[6] + rec[8] + rec[10]])
    if not parts: print(r, 'no HD mesh'); continue
    q = np.concatenate(parts)
    p = V['p'][q][:, :3].astype(int)
    wx = p[:, 0] + rm.x; wz = p[:, 2] + rm.z
    out = (wx < rm.x - 1100) | (wx > rm.x + rm.nx * 1024 + 1100) | (wz < rm.z - 1100) | (wz > rm.z + rm.nz * 1024 + 1100)
    print(r, 'room x %d..%d z %d..%d' % (rm.x, rm.x + rm.nx * 1024, rm.z, rm.z + rm.nz * 1024), 'mesh x %d..%d z %d..%d' % (wx.min(), wx.max(), wz.min(), wz.max()), 'verts outside room', int(out.sum()), 'of', len(q), 'phd flags', hex(rm.flags))
