import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import read_tex, GAME
for name, d in (('orig GYM', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'backup')), ('build', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build'))):
    T = read_trg(os.path.join(d, 'GYM.TRG'), False)
    ids, lay = read_tex(os.path.join(d, 'GYM.TEX'))
    t = T['ids']
    print(name, 'TRG ids', len(t), 'TEX ids', len(ids), 'same prefix', next((k for k in range(min(len(t), len(ids))) if t[k] != ids[k]), 'all'))
    print('  TRG[145:155]', t[145:155]); print('  TEX[145:155]', ids[145:155] if len(ids) > 145 else ids[-10:])
    if name == 'build':
        print('  TRG[178:182]', t[178:182], ' TEX[178:182]', ids[178:182] if len(ids) > 182 else None)
        print('  dup ids in TRG list', len(t) - len(set(t)))
