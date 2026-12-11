import sys, os, struct
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import GAME, read_level
VDT = np.dtype([('p','<i2',4),('n','u1',4),('l','u1',4),('c','u1',4)])
T = read_trg(os.path.join(GAME, '2', 'DATA', 'ASSAULT.TRG'), False); L = read_level(os.path.join(GAME, '2', 'DATA', 'ASSAULT.TR2'))
blob = T['blob']; ni, nv = struct.unpack_from('<II', blob, 0)
idx = np.frombuffer(blob, '<u4', ni, 8); V = np.frombuffer(blob, VDT, nv, 8 + ni * 4)
DX, DZ = 12 * 1024, -29 * 1024
for r in sorted(set([0, 4, 12, 15, 22, 23, 24, 37, 43] + list(range(82, 94)))):
    tr = T['rooms'][r]; rm = L.rooms[r]
    qs = []
    for k in range(tr['n44']):
        rec = struct.unpack_from('<iffffiiiiii', tr['r44'], k * 44)
        qs.append(idx[rec[5]:rec[5] + rec[6] + rec[8] + rec[10]])
    q = np.concatenate(qs) if qs else np.zeros(0, np.uint32)
    lay, cnt = np.unique(V['n'][q, 3], return_counts=True)
    top = [(T['ids'][l - 1], int(c) // 3) for l, c in sorted(zip(lay.tolist(), cnt.tolist()), key=lambda a: -a[1])[:5]]
    print(r, 'flags trg', hex(tr['flags']), 'phd', hex(rm.flags), 'x', (rm.x + DX) // 1024, '+', rm.nx, 'z', (rm.z + DZ) // 1024, '+', rm.nz, 'y', rm.yt, rm.yb, 'tris', len(q) // 3, 'top ids', top)
