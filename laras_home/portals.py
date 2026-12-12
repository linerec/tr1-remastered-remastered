import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level
here = os.path.dirname(os.path.abspath(__file__))
L = read_level(os.path.join(here, 'build', 'GYM.PHD'))
for r in [int(a) for a in sys.argv[1:]]:
    rm = L.rooms[r]
    print('room', r, 'x %d..%d z %d..%d y %d..%d flags %s' % (rm.x, rm.x + rm.nx * 1024, rm.z, rm.z + rm.nz * 1024, rm.yt, rm.yb, hex(rm.flags)))
    for p in rm.portals:
        vs = [(v[0] + rm.x, v[1], v[2] + rm.z) for v in p['verts']]
        xs = [v[0] for v in vs]; ys = [v[1] for v in vs]; zs = [v[2] for v in vs]
        print('   -> %3d  n %s  x %d..%d y %d..%d z %d..%d' % (p['room'], tuple(p['normal']), min(xs), max(xs), min(ys), max(ys), min(zs), max(zs)))
