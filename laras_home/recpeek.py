import sys, os, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import GAME, read_level
for g, lv, ext, rooms in (('1','GYM','PHD',[0,7,11,15,16]),('2','ASSAULT','TR2',[3,16,19,23,50,63])):
    L = read_level(os.path.join(GAME, g, 'DATA', lv + '.' + ext))
    T = read_trg(os.path.join(GAME, g, 'DATA', lv + '.TRG'), False)
    print(lv, 'PHD flags', [hex(r.flags) for r in L.rooms])
    print(lv, 'TRG flags', [hex(r['flags']) for r in T['rooms']], 'pads', sorted({r['pad'] for r in T['rooms']}))
    for ri in rooms:
        rm = L.rooms[ri]; tr = T['rooms'][ri]
        print(' room', ri, 'origin', rm.x, rm.z, 'size', rm.nx, rm.nz, 'y', rm.yt, rm.yb)
        for k in range(min(tr['n44'], 4)):
            print('   r44', struct.unpack_from('<iffffiiiiii', tr['r44'], k*44))
        for k in range(min(tr['m'], 3)):
            print('   r28', struct.unpack_from('<ffffffi', tr['r28'], k*28))
