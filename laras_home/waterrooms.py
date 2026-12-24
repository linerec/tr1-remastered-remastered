"""waterrooms.py [PHD]: rooms with the water flag (flags & 1) and every portal between a water room and a dry one
(the engine generates a water surface grid on such portals: FUN_1800577e0, drawn in pass 2). Default: the installed
GYM.PHD. Prints the portal's normal and its box, so tilted / vertical / detuned ones show."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level

path = sys.argv[1] if len(sys.argv) > 1 else r'C:\Program Files (x86)\Steam\steamapps\common\Tomb Raider I-III Remastered\1\DATA\GYM.PHD'
L = read_level(path)
wet = {i for i, r in enumerate(L.rooms) if r.flags & 1}
print('water rooms:', sorted(wet))
for i, r in enumerate(L.rooms):
    for p in r.portals:
        j = p['room']
        if (i in wet) == (j in wet):
            continue
        xs = [v[0] + r.x for v in p['verts']]
        ys = [v[1] for v in p['verts']]
        zs = [v[2] + r.z for v in p['verts']]
        print(f'room {i:3} ({"wet" if i in wet else "dry"}, flags {r.flags:04X}) -> {j:3}: normal {tuple(p["normal"])}, '
              f'x {min(xs)}..{max(xs)} y {min(ys)}..{max(ys)} z {min(zs)}..{max(zs)}')
