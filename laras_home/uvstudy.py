"""How HD vertices map texture: for a room of the build, per record type, show floor-facing vertices'
world xz against u, v and the layer. Args: room [maxrows]."""
import sys, os, struct
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import read_level

here = os.path.dirname(os.path.abspath(__file__))
ri = int(sys.argv[1]); nrow = int(sys.argv[2]) if len(sys.argv) > 2 else 12
T = read_trg(os.path.join(here, 'build', 'GYM.TRG'), False)
L = read_level(os.path.join(here, 'build', 'GYM.PHD'))
VDT = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])
b = T['blob']; ni, nv = struct.unpack_from('<II', b, 0)
idx = np.frombuffer(b, '<u4', ni, 8); V = np.frombuffer(b, VDT, nv, 8 + ni * 4)
tr = T['rooms'][ri]; rm = L.rooms[ri]
print('room', ri, 'origin', rm.x, rm.z, 'size', rm.nx, rm.nz, 'trg flags %04x' % tr['flags'])
for k in range(tr['n44']):
    rec = struct.unpack_from('<iffffiiiiii', tr['r44'], k * 44)
    s, c1, c2, c3 = rec[5], rec[6], rec[8], rec[10]
    print(' rec', k, 'type', rec[0], 'f', [round(x, 3) for x in rec[1:5]], 'counts', c1, c2, c3)
    q = idx[s:s + c1 + c2 + c3]
    if not len(q):
        continue
    t = q.reshape(-1, 3)
    vs = V[t]
    p = vs['p'][:, :, :3].astype(float)
    nrm = vs['n'][:, :, :3].astype(float) - 127
    up = nrm[:, 0, 1] < -100          # y down: floor normal points to -y
    for ti in np.where(up)[0][:nrow // 3]:
        for j in range(3):
            v = vs[ti, j]
            print('   x %6d y %6d z %6d  layer %3d  u %3d v %3d  l %s c %s  w %d' % (
                int(v['p'][0]) + rm.x, int(v['p'][1]), int(v['p'][2]) + rm.z, v['n'][3], v['l'][3], v['c'][3],
                list(v['l'][:3]), list(v['c'][:3]), v['p'][3]))
    lay = np.unique(vs['n'][:, :, 3])
    print('   layers', lay[:20], 'u range', vs['l'][:, :, 3].min(), vs['l'][:, :, 3].max(),
          'v range', vs['c'][:, :, 3].min(), vs['c'][:, :, 3].max(), 'tris', len(t), 'floor tris', int(up.sum()))
