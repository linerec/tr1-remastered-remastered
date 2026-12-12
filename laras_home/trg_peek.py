import sys, os, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import read_level, GAME
T = read_trg(os.path.join(GAME,'1','DATA','GYM.TRG'), False)
L = read_level(os.path.join(GAME,'1','DATA','GYM.PHD'))
for ri in (7, 13, 19):
    r = T['rooms'][ri]
    print('room', ri, 'phd' if ri < len(L.rooms) else 'EXTRA', (L.rooms[ri].x, L.rooms[ri].z, L.rooms[ri].yt, L.rooms[ri].yb, L.rooms[ri].nx, L.rooms[ri].nz) if ri < len(L.rooms) else '')
    for k in range(r['n44']):
        rec = r['r44'][k*44:(k+1)*44]
        print('  r44 i', struct.unpack('<11i', rec))
        print('      f', ['%.3g' % v for v in struct.unpack('<11f', rec)])
    for k in range(r['m']):
        rec = r['r28'][k*28:(k+1)*28]
        print('  r28 i', struct.unpack('<7i', rec), ['%.3g' % v for v in struct.unpack('<7f', rec)])
print('rec28 (global c1):', struct.unpack('<10i', T['rec28'][:40]), ['%.3g'%v for v in struct.unpack('<10f', T['rec28'][:40])])
print('glob f', ['%.3g'%v for v in struct.unpack('<6f', struct.pack('<6i', *T['glob']))], 'cnt1c', T['cnt1c'])
blob = T['blob']
ni, nv = struct.unpack_from('<II', blob, 0)
vo = 8 + ni*4
print('ni', ni, 'nv', nv, 'vstride', (len(blob)-vo)/nv)
for k in range(6):
    v = blob[vo+20*k: vo+20*k+20]
    print('  v', struct.unpack('<3f', v[:12]), v[12:].hex(), struct.unpack('<4h', v[12:]))
idx = struct.unpack_from('<%dI' % ni, blob, 8)
print('max idx', max(idx))
