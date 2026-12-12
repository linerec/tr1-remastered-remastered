"""All records with pass-1/2 geometry: room, rec, type, counts, ids, world bounds. Arg: build|backup."""
import sys, os, struct
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import read_level
here = os.path.dirname(os.path.abspath(__file__))
w = sys.argv[1] if len(sys.argv) > 1 else 'build'
T = read_trg(os.path.join(here, w, 'GYM.TRG'), False); L = read_level(os.path.join(here, w, 'GYM.PHD'))
VDT = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])
blob = T['blob']; ni, nv = struct.unpack_from('<II', blob, 0)
idx = np.frombuffer(blob, '<u4', ni, 8); V = np.frombuffer(blob, VDT, nv, 8 + ni * 4)
for r, tr in enumerate(T['rooms']):
    ox, oz = (L.rooms[r].x, L.rooms[r].z) if r < len(L.rooms) else (0, 0)
    for k in range(tr['n44']):
        rec = struct.unpack_from('<iffffiiiiii', tr['r44'], k * 44)
        if rec[8] + rec[10] == 0:
            continue
        q = idx[rec[7]:rec[7] + rec[8] + rec[10]]
        p = V['p'][q][:, :3].astype(float); p[:, 0] += ox; p[:, 2] += oz
        ids = sorted(set(T['ids'][l - 1] for l in set(V['n'][q, 3].tolist()) if 0 < l <= len(T['ids'])))
        print('%2d %d type %2d p0 %6d p1 %6d p2 %6d ids %s  x %d..%d y %d..%d z %d..%d' % (r, k, rec[0], rec[6], rec[8], rec[10], ids,
              p[:, 0].min(), p[:, 0].max(), p[:, 1].min(), p[:, 1].max(), p[:, 2].min(), p[:, 2].max()))
