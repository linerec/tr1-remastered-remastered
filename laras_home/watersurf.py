"""Water surfaces the TR1 engine builds: water room ceiling portals (normal 0,+y,0) into dry rooms."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level
here = os.path.dirname(os.path.abspath(__file__))
w = sys.argv[1] if len(sys.argv) > 1 else 'build'
L = read_level(os.path.join(here, w, 'GYM.PHD'))
for i, r in enumerate(L.rooms):
    if not r.flags & 1:
        continue
    print('water room %d at x %d z %d  y %d..%d  size %dx%d' % (i, r.x, r.z, getattr(r, 'yt', 0), getattr(r, 'yb', 0), r.nx, r.nz))
    for p in r.portals:
        n = p['normal']; vs = p['verts']
        ys = [v[1] for v in vs]; xs = [v[0] + r.x for v in vs]; zs = [v[2] + r.z for v in vs]
        dry = not (L.rooms[p['room']].flags & 1)
        print('   portal -> %2d %s normal %s  y %s  x %d..%d z %d..%d %s' % (p['room'], 'dry' if dry else 'wet', n, sorted(set(ys)), min(xs), max(xs), min(zs), max(zs),
              '<== SURFACE' if n[0] == 0 and n[1] > 0 and n[2] == 0 and dry else ''))
