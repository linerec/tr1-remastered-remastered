import sys, os, struct
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import GAME
here = os.path.dirname(os.path.abspath(__file__))
for name, p in (('TR1 GYM orig', os.path.join(here, 'backup', 'GYM.TRG')), ('TR2 GYM', os.path.join(GAME, '2', 'DATA', 'GYM.TRG')), ('TR1 LEVEL1', os.path.join(GAME, '1', 'DATA', 'LEVEL1.TRG'))):
    T = read_trg(p, False)
    blob = T['blob']; ni, nv = struct.unpack_from('<II', blob, 0)
    V = np.frombuffer(blob, np.dtype([('p','<i2',4),('n','u1',4),('l','u1',4),('c','u1',4)]), nv, 8 + ni * 4)
    lay = V['n'][:, 3].astype(int)
    u, c = np.unique(lay, return_counts=True)
    print(name, 'nids', len(T['ids']), 'layer min', u.min(), 'max', u.max(), 'zero count', int(c[u == 0].sum()) if 0 in u else 0, 'top', list(zip(u[-4:].tolist(), c[-4:].tolist())))
