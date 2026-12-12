"""Per room/record of a TRG: type, pass counts and texture ids. Args: build|backup [id ...] (filter by id)."""
import sys, os, struct
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
here = os.path.dirname(os.path.abspath(__file__))
T = read_trg(os.path.join(here, sys.argv[1], 'GYM.TRG'), False)
want = set(int(a) for a in sys.argv[2:])
VDT = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])
blob = T['blob']; ni, nv = struct.unpack_from('<II', blob, 0)
idx = np.frombuffer(blob, '<u4', ni, 8); V = np.frombuffer(blob, VDT, nv, 8 + ni * 4)
out = []
for r, tr in enumerate(T['rooms']):
    for k in range(tr['n44']):
        rec = struct.unpack_from('<iffffiiiiii', tr['r44'], k * 44)
        q = idx[rec[5]:rec[5] + rec[6] + rec[8] + rec[10]]
        ids = sorted(set(T['ids'][l - 1] for l in set(V['n'][q, 3].tolist()) if 0 < l <= len(T['ids'])))
        if not want or want & set(ids):
            print(r, k, 'type', rec[0], 'pass', rec[6], rec[8], rec[10], 'ids', ids)
            out.append('%d,%d' % (r, k))
print('LIST', ' '.join(out))
