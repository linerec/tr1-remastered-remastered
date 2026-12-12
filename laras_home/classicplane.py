"""Classic faces of room 11 (backup) on a plane: axis x|z, plane value, span a0,a1 (world). Prints tex, verts xyz, light.
usage: python classicplane.py axis plane a0,a1"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level
here = os.path.dirname(os.path.abspath(__file__))
L = read_level(os.path.join(here, os.environ.get('CPSRC', 'backup'), 'GYM.PHD'))
r = L.rooms[int(os.environ.get('CPROOM', '11'))]
ax = sys.argv[1]; pl = float(sys.argv[2]); a0, a1 = [float(v) for v in sys.argv[3].split(',')]
ai, bi = (2, 0) if ax == 'z' else (0, 2)
for kind, faces, n in (('quad', r.quads, 4), ('tri', r.tris, 3)):
    for f in faces:
        P = [(r.verts[v][0] + r.x, r.verts[v][1], r.verts[v][2] + r.z, r.verts[v][3]) for v in f[:n]]
        if all(abs(p[ai] - pl) < 2 for p in P) and min(p[bi] for p in P) >= a0 - 2 and max(p[bi] for p in P) <= a1 + 2:
            print(kind, 'tex', f[n] & 0x7FFF, [(p[0], p[1], p[2]) for p in P], 'light', [p[3] for p in P])
