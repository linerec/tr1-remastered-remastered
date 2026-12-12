import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
here = os.path.dirname(os.path.abspath(__file__))
T = read_trg(os.path.join(here, 'build', 'GYM.TRG'), False)
f = T['ids']
rt = [int(x) for x in open(os.path.join(here, 'out', 'texlist_rt.txt'), encoding='utf-8-sig').read().split('\n')[1].split()]
print('file', len(f), 'rt', len(rt))
first = next((i for i in range(len(f)) if f[i] != rt[i]), None)
print('first diff at', first, 'file', f[first:first+8] if first is not None else '', 'rt', rt[first:first+8] if first is not None else '')
print('file 1152 at', f.index(1152), 'rt at', rt.index(1152))
O = read_trg(os.path.join(here, 'backup', 'GYM.TRG'), False)
print('orig ids', len(O['ids']), O['ids'][:20])
