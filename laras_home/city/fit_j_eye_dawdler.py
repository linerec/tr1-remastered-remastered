"""run.py fit_j_eye_dawdler OLD NEW. Two garden gates, three rose arches, one footbridge."""
from pathlib import Path
import math
import struct
import sys

import numpy as np

import addcar
import bodies
from fit_climb import FACE, TREAD, transform
from pack import CHNK, MESH, THING, VERTEX

M = 434.
BLOCK = 1024.


def open_pair(vertices, model, hinge, ajar):
    """Leave the brickwork in place. Turn each panel and its normals about its own pin."""
    unit = float(model['scale']) / M
    p = vertices['p'].astype(float)*unit
    normal = vertices['n'].astype(float)
    # The two panels have thin edges at the pins. The nearest pier corners
    # are 14 cm off that line, even on the coarse model.
    leaf = (abs(p[:, 0]) < hinge-.10) | ((abs(p[:, 2]) < .05) & (abs(p[:, 0]) < hinge+.02))
    for sign, change in ((-1, 65), (1, ajar-65)):
        take = leaf & (np.where(p[:, 0] < .04, -1, 1) == sign)
        a = math.radians(change)
        c, s = math.cos(a), math.sin(a)
        turn = np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])
        pin = np.array([sign*hinge, 0, 0])
        assert take.any()
        p[take] = (p[take]-pin) @ turn + pin
        normal[take] = normal[take] @ turn
        assert (sign*p[take, 0] > .43).all()
    vertices['p'] = np.rint(p/unit)
    vertices['n'] = np.clip(np.rint(normal), -127, 127)
    model['r'] = max(model['r'], np.linalg.norm(p*M-model['c'], axis=1).max()+1)


def refit(old, new):
    if old.resolve() == new.resolve():
        raise ValueError('use separate folders')
    head, order, sec = addcar.load(old/'city.trc')
    first, last = head[3:5]
    names = sec[b'PNAM'].decode().rstrip('\0').split('\0')
    assert len(names) == last-first
    things = np.frombuffer(sec[b'THNG'], THING).copy()
    meshes = np.frombuffer(sec[b'MESH'], MESH)
    vertices = np.frombuffer(sec[b'VERT'], VERTEX)
    indices = np.frombuffer(sec[b'INDX'], '<u4')
    extra, points, corners, walls, treads = [], [], [], [], []
    nv, ni = len(vertices), len(indices)

    def find(name, u, v):
        d = np.hypot(things['p'][:, 0]/BLOCK-u, things['p'][:, 2]/BLOCK-v)
        mask = (things['mesh'] == first+names.index(name)) & (things['far'] > 0) & (d < .035)
        if mask.sum() != 1:
            raise ValueError((name, u, v, int(mask.sum())))
        return things[np.flatnonzero(mask).item()]

    def world(t, xyz):
        a = float(t['yaw'])*math.tau/65536
        return transform(np.asarray(xyz)*M*(float(t['scale'])/4096), t['p'], (math.cos(a), math.sin(a)))

    def wall(t, a, b, half, lo, hi, matter):
        p, q = world(t, [(a[0], lo, a[1]), (b[0], hi, b[1])])
        walls.append(struct.pack('<7fI', p[0], p[2], q[0], q[2], half*M*float(t['scale'])/4096,
                                 p[1], q[1], bodies.MATTER[matter]))

    def gate(kind, u, v, hinge, ajar, height, pier):
        nonlocal nv, ni
        name = 'obj2_gate_'+kind+'_ajar'
        t = find(name, u, v)
        model = meshes[t['mesh']].copy()
        # Both distances use the same open silhouette. Keep the other copies intact.
        a, n = int(model['first'][0]), int(model['count'][0])
        used, remap = np.unique(indices[a:a+n], return_inverse=True)
        verts = vertices[used+model['base']].copy()
        open_pair(verts, model, hinge, ajar)
        model['base'], model['first'], model['count'] = nv, ni, remap.size
        t['mesh'] = last+len(extra)
        extra.append(model)
        points.append(verts.tobytes())
        corners.append(remap.astype('<u4').tobytes())
        nv += len(verts)
        ni += remap.size
        sec[b'PNAM'] += ('garden_open_'+kind+'\0').encode()
        half = .0225 if kind == 'wood' else .012
        angle = math.radians(65)
        for sign in (-1, 1):
            pin = sign*hinge
            wall(t, (pin, 0), (sign*1.18, 0), 1.18/2-hinge/2, -.07, pier, 'brick')
            tip = (pin*(1-math.cos(angle)), hinge*math.sin(angle))
            wall(t, (pin, 0), tip, half, .04, height, 'wood' if kind == 'wood' else 'steel')
        print(name, u, v, 'clear metres', round(2*(abs(tip[0])-half)*float(t['scale'])/4096, 3))

    gate('iron', 213.202, 33.190, .84, 26, 1.35, 1.52)
    gate('wood', 213.358, 36.037, .90, 24, 1.295, 1.42)

    # The two horizontal ties along each side of an arch close the space
    # between the uprights to a walker. Nothing across the path.
    for u in (316.1, 317.9, 319.7):
        t = find('greens_rose_arch', u, 397.5)
        for x in (-1.2, 1.2):
            wall(t, (x, -.375), (x, .375), .025, 0, 1.9, 'steel')

    # The two half-flight piers are missing from the three main pier boxes.
    # At the foot of each flight the pavement wins over the rising PLAT.
    # Give the first six 18 cm risers their actual top faces (greens_kit).
    t = find('greens_footbridge', 279.105, 457.385)
    for x in (-12.5, 12.5):
        wall(t, (x-.25, 5.7), (x+.25, 5.7), .25, 0, 2.70, 'stone')
        for i in range(6):
            z, y = 10.2-.30*i, .18*(i+1)
            p = world(t, [(x-1.05, y, z), (x+1.05, y, z), (x+1.05, y, z-.30), (x-1.05, y, z-.30)])
            treads.extend([p[[0, 2, 1]], p[[0, 3, 2]]])

    # Each end of the deck projects 1.20 m beyond its pier. The span
    # PLAT stops on the pier centreline and misses the outside half of
    # both landings. Carry the feet to the visible edge of the deck.
    for x in (-12.5, 12.5):
        p = world(t, [(x-1.2, 5.92, 1.2), (x+1.2, 5.92, 1.2),
                      (x+1.2, 5.92, -1.2), (x-1.2, 5.92, -1.2)])
        treads.extend([p[[0, 2, 1]], p[[0, 3, 2]]])

    faces = np.zeros(len(treads), FACE)
    faces['p'], faces['layer'] = treads, TREAD
    sec[b'STEP'] += faces.tobytes()
    sec[b'WALL'] += b''.join(walls)
    sec[b'THNG'] = things.tobytes()
    sec[b'BODY'] += bytes(len(extra)*bodies.BODY.itemsize)
    sec[b'MESH'] = np.concatenate((meshes[:last], np.array(extra, MESH), meshes[last:])).tobytes()
    chunks = np.frombuffer(sec[b'CHNK'], CHNK).copy()
    chunks['mesh'] += len(extra)
    sec[b'CHNK'] = chunks.tobytes()
    head[4] += len(extra)
    sec[b'VERT'] += b''.join(points)
    sec[b'INDX'] += b''.join(corners)
    print('Added walls', len(walls), 'tread triangles', len(faces), 'models', len(extra))
    new.mkdir(parents=True, exist_ok=True)
    addcar.save(str(new/'city.trc'), head, order, sec)


if __name__ == '__main__':
    refit(*map(Path, sys.argv[1:]))
