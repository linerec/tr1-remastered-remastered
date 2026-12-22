"""The light pass on a small hillside made by hand."""
from pathlib import Path
from types import SimpleNamespace
import struct
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import exterior
import soft_light as sl
import trg


def level_of(quads):
    """quads: (four corners, picture index, normal, light)"""
    v = np.zeros(4*len(quads), trg.VDT)
    ix = []
    for k, (p, layer, n, light) in enumerate(quads):
        s = slice(4*k, 4*k+4)
        v['p'][s, :3] = p
        v['n'][s, :3] = np.rint(np.array(n)/np.linalg.norm(n)*127+127)
        v['n'][s, 3] = layer
        v['l'][s, :3] = v['c'][s, :3] = light
        ix += [4*k, 4*k+1, 4*k+2, 4*k, 4*k+2, 4*k+3]
    blob = struct.pack('<II', len(ix), len(v))+np.array(ix, '<u4').tobytes()+trg.packed_vertices(v).tobytes()
    room = {'r44': exterior.PACK.pack(0, 0, 0, 0, 0, 0, len(ix), len(ix), 0, len(ix), 0), 'n44': 1}
    return SimpleNamespace(rooms=[SimpleNamespace(flags=256, x=0, z=0)]), dict(blob=blob, rooms=[room], ids=[3041, 1200, 6101])


def square(x, h=(0, 0), z=0):
    return [(x, h[0], z), (x, h[0], z+1024), (x+1024, h[1], z+1024), (x+1024, h[1], z)]


up, slope, wall = (0, -1, 0), (.3, -1, 0), (-1, 0, 0)
level, hd = level_of([
    (square(0), 1, up, (100, 100, 100)), (square(1024, (0, 300)), 1, slope, (60, 60, 60)),      # a lawn over a brow
    (square(2048), 2, up, (200, 200, 200)), (square(3072), 2, up, (100, 100, 100)),             # a street
    ([(0, 0, 0), (0, 0, 1024), (0, 1024, 1024), (0, 1024, 0)], 1, wall, (10, 10, 10)),          # a bank's upright side
    (square(5000), 3, up, (94, 119, 84)),                                                       # paving, tinted green
])
assert sl.bake(level, hd) == 4
v = trg.read_vertices(hd['blob'])
for i, j in ((2, 5), (3, 4)):                                                                   # the two sides of the brow
    assert (v['l'][i] == v['l'][j]).all() and 60 < v['l'][i, 0] < 100 and (v['n'][i] == v['n'][j]).all()
assert v['l'][0:2, 0].tolist() == [100, 100] and v['l'][6:8, 0].tolist() == [60, 60]            # away from the brow
assert v['l'][8:16, 0].tolist() == [200]*4+[100]*4                                              # the street as it was
assert v['l'][16:20, 0].tolist() == [10]*4                                                      # and the sharp edge
assert v['c'][20, :3].tolist() == [107, 101, 93]
assert v['n'][:, 3].tolist() == [1]*8+[2]*8+[1]*4+[3]*4
print('ALL PASS')
