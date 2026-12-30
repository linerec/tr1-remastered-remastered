"""Fit the cars to a finished town. python -B -I run.py coach OLD.trc NEW.trc"""
import sys

import numpy as np

import addcar
import cars
import drive
from mesh import MATS, VERTEX
from pack import MESH


def refit(src, dst):
    head, order, sec = addcar.load(src)
    names = sec[b'PNAM'].decode().split('\0')[:-1]
    if len(names) != head[4]-head[3] or sec[b'MATS'].split(b'\0')[:-1] != [s.encode() for s in MATS]:
        raise ValueError('different props or materials')
    mesh = np.frombuffer(sec[b'MESH'], MESH).copy()
    vert, index = np.frombuffer(sec[b'VERT'], VERTEX), np.frombuffer(sec[b'INDX'], '<u4')
    makers = {**cars.CARS, **drive.PARTS}
    # The two wheelers and the tourer build their own wheels and body.
    kinds = cars.CARS.keys()-cars.TWO.keys()-{'tourer'}
    rows = {head[3]+i: n for i, n in enumerate(names) if n in makers and n.partition('.')[0] in kinds}
    if not rows:
        raise ValueError('no car meshes')
    # As in fronts.py, take off our own tail if nothing else has followed it.
    other = np.delete(mesh, list(rows))
    nv, ni = int(mesh['base'][list(rows)].min()), int(mesh['first'][list(rows)].min())
    if (other['base'] >= nv).any() or (other['first']+other['count'] > ni).any():
        nv, ni = len(vert), len(index)
    vs, ts = [vert[:nv]], [index[:ni]]
    for i, name in rows.items():
        row = mesh[i]
        v, t, _ = makers[name][0](True).finish(float(row['scale']))
        # Keep the scale, bounds and distances. Copy the other levels at their original precision.
        base, seen = int(row['base']), {}
        row['base'] = nv
        for k in range(3):
            key = int(row['first'][k]), int(row['count'][k])
            if k and key in seen:
                row['first'][k] = seen[key]
                continue
            if k:
                a, count = key
                old = index[a:a+count]
                low = int(old.min()) if count else 0
                v = vert[base+low:base+int(old.max())+1] if count else vert[:0]
                t = old-low
                seen[key] = ni
            row['first'][k], row['count'][k] = ni, len(t)
            vs.append(v)
            ts.append(t+(nv-int(row['base'])))
            nv += len(v)
            ni += len(t)
        print(name, int(row['count'][0])//3, flush=True)
    sec[b'VERT'], sec[b'INDX'], sec[b'MESH'] = np.concatenate(vs).tobytes(), np.concatenate(ts).tobytes(), mesh.tobytes()
    addcar.save(dst, head, order, sec)


if __name__ == '__main__':
    refit(*sys.argv[1:])
