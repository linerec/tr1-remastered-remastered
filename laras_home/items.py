import sys, os, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level, GAME
B = read_level(os.path.join(GAME, '2', 'DATA', 'ASSAULT.TR2'))
A = read_level(os.path.join(GAME, '1', 'DATA', 'GYM.PHD'))
for nm, L in (('TR2', B), ('TR1', A)):
    print(nm, 'items:')
    for k, it in enumerate(L.items):
        print(' ', k, 'type', it[0], 'room', it[1], 'pos', it[2] // 1024, it[3], it[4] // 1024, 'ang', it[5], 'flags', hex(it[-1]))
    print(nm, 'static mesh ids:', [s[0] for s in L.staticmeshes])
    used = {}
    for ri, r in enumerate(L.rooms):
        for s in r.statics:
            used.setdefault(s[-1], []).append(ri)
    print(nm, 'statics used:', {k: len(v) for k, v in sorted(used.items())})
