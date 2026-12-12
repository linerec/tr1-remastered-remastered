import sys, os, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import GAME
import build_home as bh
here = os.path.dirname(os.path.abspath(__file__))
TA = read_trg(os.path.join(here, 'backup', 'GYM.TRG'), False)
TB = read_trg(bh.TR2_TRG if hasattr(bh, 'TR2_TRG') else os.path.join(GAME, '2', 'DATA', 'ASSAULT.TRG'), False)
for name, T, rooms in (('TR1 GYM', TA, range(len(TA['rooms']))), ('TR2 ported', TB, bh.EX)):
    seen = {}
    for r in rooms:
        tr = T['rooms'][r]
        for k in range(tr['n44']):
            rec = struct.unpack_from('<iffffiiiiii', tr['r44'], k * 44)
            seen.setdefault(rec[0], set()).add(tuple(round(x, 3) for x in rec[1:5]))
    for t in sorted(seen):
        print(name, 'type', t, 'params', sorted(seen[t])[:12], '...' if len(seen[t]) > 12 else '')
print('TR1 nids', len(TA['ids']), 'TR2 nids', len(TB['ids']))
print('TR1 ids[18], ids[25], ids[55]:', TA['ids'][18], TA['ids'][25], TA['ids'][55])
