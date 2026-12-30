"""run.py fit_n_edge OLD_FOLDER NEW_FOLDER. The strip of turf under the country's last row ends where the country ends.
surface.py lays it along the whole southern edge of the map, so that no gap shows between the two lands; past the cliff it
lay on the open sea, from the beach to the end of the map. The triangles stay in their places and become points: nothing
else in the file moves."""
from pathlib import Path
import sys

import numpy as np

import addcar
from pack import MESH, VERTEX

COAST = 330.            # blocks: here the country's cliff meets the map's edge (shire/plan.py)
FRONT, TOP = 160., -2000.


def main(old, new):
    old, new = Path(old), Path(new)
    if old.resolve() == new.resolve():
        raise ValueError('Use a separate output folder')
    new.mkdir(parents=True, exist_ok=True)
    head, order, sec = addcar.load(str(old/'city.trc'))
    size, chunk, first, middle = head[1], head[2], head[4], head[5]
    wet = np.frombuffer(sec[b'SURF'], 'u1').reshape(size*4, -1)[:, 0] & 7 == 6
    if not np.array_equal(wet, np.arange(size*4) >= COAST*4):
        raise ValueError('The southern shore has moved')
    mats = sec[b'MATS'].decode().split('\0')
    apron = [mats.index(name) for name in ('grass', 'concrete', 'ground_edge', 'kerb')]
    mesh, v = np.frombuffer(sec[b'MESH'], MESH), np.frombuffer(sec[b'VERT'], VERTEX)
    ix, side, gone = np.frombuffer(sec[b'INDX'], '<u4').copy(), size//chunk, 0
    for i in range(int(COAST)//chunk, side):
        m = mesh[first+i*side]
        for a, n in {(int(a), int(n)) for a, n in zip(m['first'], m['count']) if n}:
            t = ix[a:a+n].reshape(-1, 3)
            p = v['p'][t+m['base']].astype(float)*float(m['scale'])+[(i+.5)*chunk*1024, middle, .5*chunk*1024]
            # Retire the last bay as a whole, including its edging and weeds, never the quay above it.
            k = (p[..., 0].max(1) > COAST*1024) & (p[..., 2].max(1) < FRONT)
            k &= (p[..., 1].min(1) > TOP) & np.isin(v['m'][t[:, 0]+m['base']], apron)
            t[k] = t[k][:, :1]
            gone += int(k.sum())
    assert gone, 'no strip in this map'
    sec[b'INDX'] = ix.tobytes()
    addcar.save(str(new/'city.trc'), head, order, sec)
    print(gone, 'triangles of turf off the sea')


if __name__ == '__main__':
    main(*sys.argv[1:3])
