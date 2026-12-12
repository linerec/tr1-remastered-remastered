import sys, os, struct, glob as G
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import GAME
here = os.path.dirname(os.path.abspath(__file__))
def show(name, p):
    T = read_trg(p, False)
    g = T['glob']
    if isinstance(g, (bytes, bytearray)):
        n = len(g) // 4
        print('%-14s glob %d bytes  f:' % (name, len(g)), ['%g' % v for v in struct.unpack_from('<%df' % n, g)], ' i:', struct.unpack_from('<%di' % n, g))
    else:
        print(name, 'glob', g)
    print('%-14s rec28 %s rec7 %s c1 %s c2 %s cnt1c %s' % (name, T['rec28'] if not isinstance(T['rec28'], (bytes, bytearray)) else T['rec28'].hex(),
          T['rec7'] if not isinstance(T['rec7'], (bytes, bytearray)) else T['rec7'].hex(), T['c1'], T['c2'], T['cnt1c']))
show('backup GYM', os.path.join(here, 'backup', 'GYM.TRG'))
show('build GYM', os.path.join(here, 'build', 'GYM.TRG'))
show('tr2 ASSAULT', os.path.join(GAME, '2', 'DATA', 'ASSAULT.TRG'))
for lv in ['LEVEL1', 'LEVEL2', 'LEVEL3A', 'LEVEL10C']:
    p = os.path.join(GAME, '1', 'DATA', lv + '.TRG')
    if os.path.exists(p):
        show(lv, p)
