import sys, os, struct
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import GAME, read_level
here = os.path.dirname(os.path.abspath(__file__))
VDT = np.dtype([('p','<i2',4),('n','u1',4),('l','u1',4),('c','u1',4)])
for name, tp, pp in (('BUILD', os.path.join(here, 'build', 'GYM.TRG'), os.path.join(here, 'build', 'GYM.PHD')), ('TR1 GYM', os.path.join(here, 'backup', 'GYM.TRG'), os.path.join(here, 'backup', 'GYM.PHD')),
                     ('TR2 ASSAULT', os.path.join(GAME, '2', 'DATA', 'ASSAULT.TRG'), os.path.join(GAME, '2', 'DATA', 'ASSAULT.TR2'))):
    T = read_trg(tp, False); L = read_level(pp)
    blob = T['blob']; ni, nv = struct.unpack_from('<II', blob, 0)
    idx = np.frombuffer(blob, '<u4', ni, 8); V = np.frombuffer(blob, VDT, nv, 8 + ni * 4)
    sky = T['rooms'][-1]
    print(name, 'TRG rooms', len(T['rooms']), 'level rooms', len(L.rooms), 'sky flags', hex(sky['flags']), 'n44', sky['n44'], 'm', sky['m'])
    for k in range(sky['n44']):
        rec = struct.unpack_from('<iffffiiiiii', sky['r44'], k * 44)
        s, n = rec[5], rec[6] + rec[8] + rec[10]
        q = idx[s:s + n]
        p = V['p'][q][:, :3]
        lay = sorted(set(V['n'][q, 3].tolist()))
        print('  rec', rec[:5], 'tris', n // 3, 'x', p[:, 0].min(), p[:, 0].max(), 'y', p[:, 1].min(), p[:, 1].max(), 'z', p[:, 2].min(), p[:, 2].max(), 'layers', lay[:6], 'ids', [T['ids'][l - 1] if 0 < l <= len(T['ids']) else ('eng', l) for l in lay[:6]])
    fl = [(i, hex(r['flags'])) for i, r in enumerate(T['rooms']) if r['flags']]
    print('  TRG room flags', fl[:30])
