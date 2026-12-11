"""Sky room triangles grouped by height band: y range, texture ids, vertex light/colour values. Arg: build|backup|tr2."""
import sys, os, struct
from collections import defaultdict
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import GAME
here = os.path.dirname(os.path.abspath(__file__))
w = sys.argv[1] if len(sys.argv) > 1 else 'build'
p = os.path.join(GAME, '2', 'DATA', 'ASSAULT.TRG') if w == 'tr2' else os.path.join(here, w, 'GYM.TRG')
T = read_trg(p, False)
VDT = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])
blob = T['blob']; ni, nv = struct.unpack_from('<II', blob, 0)
idx = np.frombuffer(blob, '<u4', ni, 8); V = np.frombuffer(blob, VDT, nv, 8 + ni * 4)
sky = T['rooms'][-1]
rec = struct.unpack_from('<iffffiiiiii', sky['r44'], 0)
print('record', rec)
q = idx[rec[5]:rec[5] + rec[6]].reshape(-1, 3)
groups = defaultdict(list)
for t in q:
    vv = V[t]
    ys = tuple(sorted(set(vv['p'][:, 1].tolist())))
    groups[ys].append(t)
for ys, ts in sorted(groups.items()):
    vv = V[np.array(ts).ravel()]
    ids = sorted(set(T['ids'][l - 1] for l in vv['n'][:, 3]))
    print('y', ys, 'tris', len(ts), 'ids', ids, 'light', sorted(set(map(tuple, vv['l'][:, :3].tolist())))[:4],
          'col', sorted(set(map(tuple, vv['c'][:, :3].tolist())))[:4], 'normals', sorted(set(map(tuple, vv['n'][:, :3].tolist())))[:3],
          'p3', sorted(set(vv['p'][:, 3].tolist()))[:4])
