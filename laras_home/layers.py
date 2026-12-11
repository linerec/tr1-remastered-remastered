import sys, os, struct
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import GAME
for g, lv in (('1','GYM'),('2','ASSAULT')):
    T = read_trg(os.path.join(GAME, g, 'DATA', lv + '.TRG'), False)
    blob = T['blob']; ni, nv = struct.unpack_from('<II', blob, 0)
    idx = np.frombuffer(blob, '<u4', ni, 8)
    V = np.frombuffer(blob, np.dtype([('p','<i2',4),('n','u1',4),('l','u1',4),('c','u1',4)]), nv, 8+ni*4)
    nids = len(T['ids'])
    for ri, tr in enumerate(T['rooms']):
        for k in range(tr['n44']):
            rec = struct.unpack_from('<11i', tr['r44'], k*44)
            s, n = rec[5], rec[6]+rec[8]+rec[10]
            ls = set(V['n'][idx[s:s+n], 3].tolist())
            hi = sorted(l for l in ls if l >= nids)
            if hi: print(lv, 'room', ri, 'rec type', rec[0], 'uses appended layers', hi)
    # also: are vertex ranges per room contiguous / disjoint?
