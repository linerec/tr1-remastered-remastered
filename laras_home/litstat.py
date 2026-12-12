"""Light (l) and colour (c) statistics of upward HD vertices per layer in rooms. Args: rooms (comma)."""
import sys, os
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from treefind import load, room_tris

T, L, idx, V = load()
for ri in [int(a) for a in sys.argv[1].split(',')]:
    for rec, q in room_tris(T, idx, ri):
        v = V[np.unique(q)]
        up = (v['n'][:, 1].astype(int) - 127) < -100
        for lay in np.unique(v['n'][up, 3]):
            m = up & (v['n'][:, 3] == lay)
            l = v['l'][m, :3].astype(int); c = v['c'][m, :3].astype(int)
            lum = l.sum(1)
            sun = lum > np.percentile(lum, 70)
            print('room %d type %d layer %3d n %5d  l p10 %s p50 %s p90 %s | c p50 %s  c(sun) %s c(shade) %s' % (
                ri, rec[0], lay, m.sum(), np.percentile(l, 10, 0).astype(int), np.percentile(l, 50, 0).astype(int),
                np.percentile(l, 90, 0).astype(int), np.percentile(c, 50, 0).astype(int),
                np.median(c[sun], 0).astype(int), np.median(c[~sun], 0).astype(int)))
