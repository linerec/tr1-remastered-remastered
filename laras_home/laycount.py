import sys, os, struct, hashlib
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import GAME
from build_home import EX
VDT = np.dtype([('p','<i2',4),('n','u1',4),('l','u1',4),('c','u1',4)])
def layers_of(T, rooms):
    blob = T['blob']; ni, nv = struct.unpack_from('<II', blob, 0)
    idx = np.frombuffer(blob, '<u4', ni, 8); V = np.frombuffer(blob, VDT, nv, 8+ni*4)
    out = {}
    for ri in rooms:
        tr = T['rooms'][ri]
        for k in range(tr['n44']):
            rec = struct.unpack_from('<11i', tr['r44'], k*44)
            s, n = rec[5], rec[6]+rec[8]+rec[10]
            for l in set(V['n'][idx[s:s+n], 3].tolist()):
                out.setdefault(l, set()).add(ri)
    return out
TA = read_trg(os.path.join(GAME,'1','DATA','GYM.TRG'), False)
TB = read_trg(os.path.join(GAME,'2','DATA','ASSAULT.TRG'), False)
la = layers_of(TA, range(20))
orphan = {0,2,3,4,5,6,16,17,18}
keepA = {l for l, rs in la.items() if rs - orphan}
print('GYM layers used', len(la), 'by reachable rooms', len(keepA), 'only by orphan rooms', len(set(la) - keepA), 'unused in list', len(set(range(150)) - set(la)))
print('sky room 19 layers', len([l for l, rs in la.items() if 19 in rs]))
def h(g, i):
    return hashlib.sha1(open(os.path.join(GAME, g, 'TEX', f'{i}.DDS'), 'rb').read()).hexdigest()
hA = {h('1', TA['ids'][l]): l for l in range(150)}
lb = layers_of(TB, EX)
dup = [l for l in lb if h('2', TB['ids'][l]) in hA]
print('TR2 layers used by ported rooms', len(lb), 'identical to a GYM texture', len(dup))
lbs = layers_of(TB, [len(TB['rooms'])-1])
print('ASSAULT sky layers', sorted(lbs)[:3], '...', len(lbs), 'same as GYM sky?', sum(h('2', TB['ids'][l]) in hA for l in lbs if l < len(TB['ids'])))
