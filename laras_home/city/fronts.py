"""Fit today's fronts to a finished town. python -B -I run.py fronts OLD.trc NEW.trc"""
import sys

import numpy as np

import addcar
import facade
from buildings import rgb
from houses import OAK
from mesh import MAT, MATS, VERTEX
from pack import FACADE, MESH


def oak(sec):
    """Keep each timber house's choice of oak, including a dark window frame."""
    fronts = np.frombuffer(sec[b'FACD'], FACADE).copy()
    grid = np.frombuffer(sec[b'GRID'], '<u2')
    cells = np.frombuffer(sec[b'CELL'], '<u4')
    ids = [i for i, name in enumerate(facade.NAMES) if name.startswith('timber_')]
    # A cottage can have the same stucco and wood. Match the timber rows and their plain party walls by house.
    seeds = fronts['seed'][cells[np.isin(grid, ids)]]
    timber = np.isin(fronts['seed'], seeds) & (fronts['mats'][:, 1] == MAT['wood'])
    old = [rgb(70, 52, 38), rgb(44, 36, 30), rgb(96, 72, 50)]
    for slot in ('trim', 'frame'):
        for a, b in zip(old, OAK):
            fronts[slot][timber & (fronts[slot] == a)] = b
    sec[b'FACD'] = fronts.tobytes()


def refit(src, dst):
    head, order, sec = addcar.load(src)
    first = head[3]
    sizes = np.array([(w, h) for w, h, _ in facade.MODULES.values()], '<f4')
    if first != len(sizes) or sec[b'MODS'] != sizes.tobytes() or sec[b'MATS'].split(b'\0')[:-1] != [s.encode() for s in MATS]:
        raise ValueError('different modules or materials')
    mesh = np.frombuffer(sec[b'MESH'], MESH).copy()
    vert, index = np.frombuffer(sec[b'VERT'], VERTEX), np.frombuffer(sec[b'INDX'], '<u4')
    # Give the fronts their own tail. No prop or chunk has to change even its offsets.
    # Take that tail off on a second fitting, unless something else has been added since.
    nv, ni = int(mesh[0]['base']), int(mesh[0]['first'][0])
    other = mesh[first:]
    if (other['base'] > nv).any() or (other['first']+other['count'] > ni).any():
        nv, ni = len(vert), len(index)
    vs, ts = [vert[:nv]], [index[:ni]]
    for row, (_, _, make) in zip(mesh, facade.MODULES.values()):
        pair, scale = addcar.lods(make)
        row['base'], row['scale'] = nv, scale
        for k, (v, t) in enumerate(pair):
            row['first'][k], row['count'][k] = ni, len(t)
            vs.append(v)
            ts.append(t+(nv-int(row['base'])))
            nv += len(v)
            ni += len(t)
        row['first'][2], row['count'][2] = row['first'][1], row['count'][1]
        p = np.concatenate([v['p'] for v, t in pair]).astype(float)*scale
        row['c'], row['r'] = (p.min(0)+p.max(0))/2, np.linalg.norm(np.ptp(p, 0))/2
    sec[b'VERT'], sec[b'INDX'], sec[b'MESH'] = np.concatenate(vs).tobytes(), np.concatenate(ts).tobytes(), mesh.tobytes()
    oak(sec)
    addcar.save(dst, head, order, sec)


if __name__ == '__main__':
    refit(*sys.argv[1:])
