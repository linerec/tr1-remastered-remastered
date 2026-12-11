import sys, os, struct
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import GAME
for g, lv in (('1','GYM'),('2','ASSAULT'),('3','HOUSE')):
    T = read_trg(os.path.join(GAME, g, 'DATA', lv + '.TRG'), False)
    blob = T['blob']; ni, nv = struct.unpack_from('<II', blob, 0)
    idx = np.frombuffer(blob, '<u4', ni, 8)
    V = np.frombuffer(blob, np.dtype([('p','<i2',4),('n','u1',4),('l','u1',4),('c','u1',4)]), nv, 8+ni*4)
    sky = T['rooms'][-1]
    for k in range(sky['n44']):
        rec = struct.unpack_from('<11i', sky['r44'], k*44)
        s, n = rec[5], rec[6]+rec[8]+rec[10]
        vv = V[np.unique(idx[s:s+n])]
        print(lv, 'sky rec', rec[:5], 'tris', n//3, 'p min', vv['p'].min(0), 'max', vv['p'].max(0), 'layers', set(vv['n'][:,3].tolist()), 'nids', len(T['ids']))
    print('  glob', T['glob'], 'c1 rec', struct.unpack('<10i', T['rec28'][:40]) if T['c1'] else None)
