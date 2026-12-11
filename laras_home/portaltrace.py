import sys, os
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level
here = os.path.dirname(os.path.abspath(__file__))
L = read_level(os.path.join(here, 'build', 'GYM.PHD'))
cam = np.array([float(a) for a in sys.argv[1:4]]); tgt = np.array([float(a) for a in sys.argv[4:7]]); room0 = int(sys.argv[7])
f = tgt - cam; f[1] = 0; f /= np.linalg.norm(f)
up = np.array([0, -1.0, 0]); left = np.cross(up, f)
PORT = {}
for r, rm in enumerate(L.rooms):
    lst = []
    for po in rm.portals:
        vs = np.array([(v[0] + rm.x, v[1], v[2] + rm.z) for v in po['verts']], float)
        ax = int(np.argmax(np.abs(po['normal'])))
        o = [a for a in range(3) if a != ax]
        lst.append((po['room'], ax, vs[0, ax], o, vs[:, o].min(0), vs[:, o].max(0)))
    PORT[r] = lst

def inside(r, p):
    rm = L.rooms[r]
    return rm.x <= p[0] <= rm.x + rm.nx * 1024 and rm.z <= p[2] <= rm.z + rm.nz * 1024 and rm.yt - 1 <= p[1] <= rm.yb + 1

def trace(d):
    r = room0; path = [r]; p = cam.copy()
    for step in range(3000):
        q = p + d * 16
        moved = False
        for to, ax, c, o, lo, hi in PORT[r]:
            if (p[ax] - c) * (q[ax] - c) <= 0 and np.all(q[o] >= lo - 4) and np.all(q[o] <= hi + 4):
                r = to; path.append(r); moved = True; break
        if not moved and not inside(r, q):
            return path, 'out of room %d at (%d,%d,%d)' % (r, q[0], q[1], q[2])
        p = q
    return path, 'far (%d,%d,%d)' % tuple(p)

for pitch in (25, 12, 5, 0):
    for yaw in (40, 30, 20, 10, 0, -10, -20):
        a, b = np.radians(yaw), np.radians(pitch)
        d = np.cos(b) * (np.cos(a) * f + np.sin(a) * left) + np.sin(b) * up
        path, how = trace(d)
        print('pitch %3d yaw %+3d: %s %s' % (pitch, yaw, path, how))
