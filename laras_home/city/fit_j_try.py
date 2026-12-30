"""run.py fit_j_try OLD NEW. Porch roofs and the coping on the low brick parapets."""
from pathlib import Path
import math
import sys

import numpy as np
from scipy.spatial import cKDTree

import addcar
import bodies
import holds
from fit_climb import FACE, FITTING, area, transform
from pack import MESH, THING, VERTEX


def fit(src, dst):
    if src.resolve() == dst.resolve():
        raise ValueError('Use a separate output directory')
    head, order, sec = addcar.load(src/'city.trc')
    names = sec[b'PNAM'].decode().rstrip('\0').split('\0')
    things = np.frombuffer(sec[b'THNG'], THING)
    body = np.frombuffer(sec[b'BODY'], bodies.BODY).copy()
    part = np.frombuffer(sec[b'PART'], bodies.PART).copy()
    skip = np.frombuffer(sec[b'CFIT'], '<u4').copy()
    faces = np.frombuffer(sec[b'STEP'], FACE).copy()
    mesh = np.frombuffer(sec[b'MESH'], MESH)
    v = np.frombuffer(sec[b'VERT'], VERTEX)
    index = np.frombuffer(sec[b'INDX'], '<u4')
    placed = (things['far'] > 0) & (things['scale'] > 0)
    kinds = things['mesh'].astype(int)-head[3]
    blank = np.flatnonzero((things['far'] <= 0) & (kinds >= 0) & (body['kind'][kinds.clip(0)] == 0))

    # The upper planes follow the slate to the ridge. The old single
    # box also filled the open space between the two diagonal brackets.
    added = []
    restored = porches = 0
    for k, name in enumerate(names):
        if not name.startswith('yard97_porch_'):
            continue
        shape = mesh[head[3]+k]
        start, count = int(shape['first'][0]), int(shape['count'][0])
        ids, ix = np.unique(index[start:start+count], return_inverse=True)
        vertices = v[ids+shape['base']]
        tri = ix.reshape(-1, 3)
        p = vertices['p'][tri].astype(float)*float(shape['scale'])
        top = p[(vertices['n'][tri[:, 0], 1] > 80) & (area(p) > 200) & (p[:, :, 1].min(1) > 0)]
        top = top[top[:, :, 1].max(1) >= top[:, :, 1].max()-1]
        if len(top) != 4 or body[k]['kind'] != bodies.FIXED or body[k]['parts'] != 1:
            raise ValueError(name)
        low, high = top[:, :, 1].min(), top[:, :, 1].max()
        x, _, z = top.min((0, 1))
        end = top[:, :, 2].max()
        # A thin eave and seven nested bands under the two actual planes.
        bands = np.zeros(8, bodies.PART)
        bands['share'] = 1/len(bands)
        for j, band in enumerate(bands):
            h = low+(high-low)*j/len(bands)
            y = -12 if not j else h-(high-low)/len(bands)
            band['mid'] = 0., (h+y)/2, (z+end)/2
            band['half'] = -x, (h-y)/2, (end-z)*.5*(1-j/len(bands))
        body[k]['first'], body[k]['parts'] = len(part), len(bands)
        part = np.concatenate((part, bands))
        body[k]['mid'] = 0., (high-12)/2, (z+end)/2
        body[k]['half'] = -x, (high+12)/2, (end-z)/2
        rows = np.flatnonzero(placed & (kinds == k))
        # A reused THNG slot can still be listed as having a replacement.
        stale = np.isin(skip, rows)
        restored += len(np.unique(skip[stale]))
        if stale.any():
            skip[stale] = blank[0]
        for t in things[rows]:
            a = math.tau*int(t['yaw'])/65536
            cap = np.empty(len(top), FACE)
            cap['p'] = transform(top*(int(t['scale'])/4096), t['p'], (math.cos(a), math.sin(a)))
            cap['layer'] = FITTING
            added.append(cap)
        porches += len(rows)
        print(name, len(rows), 'top height range', high, top[:, :, 1].max())
    print('porches', porches, 'restored', restored, 'roof faces', sum(map(len, added)))

    # Each of the two original tread triangles has the centre of the
    # rectangle as the middle of its longest side. Match in all three axes.
    use = np.flatnonzero((faces['layer'] == FITTING) & (np.ptp(faces['p'][:, :, 1], axis=1) < .5))
    triangles = faces['p'][use]
    following = np.roll(triangles, -1, axis=1)
    diagonal = np.argmax(((triangles-following)**2).sum(2), axis=1)
    centres = (triangles+following)[np.arange(len(use)), diagonal]*.5
    lookup = cKDTree(centres)
    grips = []
    corrected = parapets = 0
    for k, name in enumerate(names):
        if not name.startswith('roof2_parapet_'):
            continue
        for row in np.flatnonzero(placed & (kinds == k)):
            parapets += 1
            t = things[row]
            scale = int(t['scale'])/4096
            angle = math.tau*int(t['yaw'])/65536
            axis = np.array([math.cos(angle), 0., math.sin(angle)])
            half = body[k]['half'].astype(float)*scale
            centre = t['p'].astype(float)
            y = centre[1]+(float(body[k]['mid'][1])+float(body[k]['half'][1]))*scale
            for i in lookup.query_ball_point(centre+[0., .58*434, 0.], 1.5):
                d = triangles[i]-centre
                if abs(np.ptp(d @ axis)-2*half[0]) < 4 and abs(np.ptp(d @ np.cross(axis,[0,1,0]))-130.2) < 3:
                    side = np.cross(axis, [0, 1, 0])
                    faces['p'][use[i]] += ((d @ side)*(scale-1))[:, None]*side
                    faces['p'][use[i], :, 1] = y
                    corrected += 1
            centre[1] = y
            # The balance solver branches at the ends. Keep every part
            # within one cell's search radius and leave no joins in the air.
            ends = np.linspace(centre-axis*half[0], centre+axis*half[0], 1+math.ceil(2*half[0]/4000))
            for a, b in zip(ends, ends[1:]):
                grips.append((a, b, (0., 0.), holds.BEAM, holds.TOP, 2*half[2], holds.PROP+int(row), 0))

    assert corrected == 2*parapets, (corrected, parapets)
    old = np.frombuffer(sec[b'WGRP'], holds.HOLD)
    h = np.concatenate((old, np.array(grips, holds.HOLD)))
    cells = ((h['a']+h['b'])[:, ::2]/8192).astype(int) @ [1, 128]
    assert cells.min() >= 0 and cells.max() < 16384
    rank = np.argsort(cells, kind='stable')
    first = np.searchsorted(cells[rank], np.arange(16385)).astype('<u4')
    assert first[-1] == len(h) and np.all(np.diff(first.astype(int)) >= 0)
    print('coping triangles aligned', corrected, 'balance spans', len(grips), 'wall grips', len(old), 'to', len(h))
    sec[b'WGRP'], sec[b'WGCL'] = h[rank].tobytes(), first.tobytes()
    sec[b'STEP'] = np.concatenate([faces]+added).tobytes()
    sec[b'PART'], sec[b'BODY'], sec[b'CFIT'] = part.tobytes(), body.tobytes(), skip.tobytes()
    dst.mkdir(parents=True, exist_ok=True)
    addcar.save(str(dst/'city.trc'), head, order, sec)


if __name__ == '__main__':
    fit(*map(Path, sys.argv[1:]))
