import sys, os
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_vertices, read_trg
from trlev import GAME
here = os.path.dirname(os.path.abspath(__file__))
levels = [('TR1 GYM orig', os.path.join(here, 'backup', 'GYM.TRG')),
          ('TR2 ASSAULT', os.path.join(GAME, '2', 'DATA', 'ASSAULT.TRG')),
          ('TR1 LEVEL1', os.path.join(GAME, '1', 'DATA', 'LEVEL1.TRG'))]
for name, p in ([(os.path.basename(p), p) for p in sys.argv[1:]] or levels):
    T = read_trg(p, False)
    V = read_vertices(T['blob'])
    lay = V['n'][:, 3].astype(int)
    u, c = np.unique(lay, return_counts=True)
    print(name, 'nids', len(T['ids']), 'layer min', u.min(), 'max', u.max(), 'zero count', int(c[u == 0].sum()) if 0 in u else 0, 'top', list(zip(u[-4:].tolist(), c[-4:].tolist())))
