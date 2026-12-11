import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level, GAME
A = read_level(os.path.join(GAME,'1','DATA','GYM.PHD'))
B = read_level(os.path.join(GAME,'2','DATA','ASSAULT.TR2'))
r = A.rooms[11]
for ix in (0, 1):
    for iz in range(2, 6):
        s = r.sectors[ix*r.nz+iz]; print('TR1 r11', ix, iz, s, 'fd', A.floordata[s[0]:s[0]+3] if s[0] else None)
r = B.rooms[50]
for ix in (0, 1):
    for iz in range(6, 9):
        s = r.sectors[ix*r.nz+iz]; print('TR2 r50', ix, iz, s, 'fd', B.floordata[s[0]:s[0]+3] if s[0] else None)
r = B.rooms[63]
for p in r.portals: print('TR2 63 portal', p)
print('GYM static flags', [(s[0], s[-1]) for s in A.staticmeshes])
print('TR2 box ov flags', sorted({b[5] >> 14 for b in B.boxes}), 'TR1', sorted({b[5] >> 14 for b in A.boxes}))
print('TR2 overlaps sample', B.overlaps[:20])
print('TR2 sector box values sample', sorted({s[1] for rm in B.rooms for s in rm.sectors})[-5:])
print('TR1 objtex sample', A.objtex[0], 'TR2', B.objtex[0])
