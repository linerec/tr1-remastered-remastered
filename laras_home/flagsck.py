import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level, GAME
from trg import read_trg
here = os.path.dirname(os.path.abspath(__file__))
for name, p in [('backup', os.path.join(here, 'backup', 'GYM.PHD')), ('build', os.path.join(here, 'build', 'GYM.PHD')),
                ('tr2', os.path.join(GAME, '2', 'DATA', 'ASSAULT.TR2'))]:
    L = read_level(p)
    fl = {}
    for i, r in enumerate(L.rooms):
        fl.setdefault(hex(r.flags & 0xffff), []).append(i)
    print(name, {k: (len(v), v[:40]) for k, v in fl.items()})
for name, p in [('backup', os.path.join(here, 'backup', 'GYM.TRG')), ('build', os.path.join(here, 'build', 'GYM.TRG'))]:
    T = read_trg(p, False)
    fl = {}
    for i, r in enumerate(T['rooms']):
        fl.setdefault(hex(r['flags']), []).append(i)
    print(name, 'TRG', {k: (len(v), v[:40]) for k, v in fl.items()})
