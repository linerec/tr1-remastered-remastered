import sys, os, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import GAME
here = os.path.dirname(os.path.abspath(__file__))
for name, p in [('backup', os.path.join(here, 'backup', 'GYM.TRG')), ('build', os.path.join(here, 'build', 'GYM.TRG')),
                ('tr2 ASSAULT', os.path.join(GAME, '2', 'DATA', 'ASSAULT.TRG'))]:
    T = read_trg(p, False)
    tr = T['rooms'][-1]
    print(name, 'rooms', len(T['rooms']), 'last room flags %#x n44 %d m %d' % (tr['flags'], tr['n44'], tr['m']))
    for k in range(tr['n44']):
        print('  ', struct.unpack_from('<iffffiiiiii', tr['r44'], k * 44))
    print('   r28', tr['r28'].hex() if isinstance(tr.get('r28'), (bytes, bytearray)) else tr.get('r28'))
    print('   keys', [k for k in T.keys() if k not in ('blob', 'rooms', 'amb', 'ids')], {k: T[k] for k in T if isinstance(T[k], (int, float))})
