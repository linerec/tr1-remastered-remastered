"""Resolve the Westborough tree in the player's ASSAULT level.

Mirror build_home.post77's closest-trunk ownership. Unmodified source vertex
IDs are sorted in prototype order. Triangle locations are absolute byte offsets
to three consecutive uint32 indices in ASSAULT.TRG, with unchanged winding.
"""
import math
import struct

import numpy as np

from trg import packed_vertices, read_trg, read_vertices
from trlev import read_level


def prototype(game):
    folder = game/'2/DATA'
    room = read_level(folder/'ASSAULT.TR2').rooms[98]
    trunks = np.array([(s[0]-room.x, s[1], s[2]-room.z)
                       for s in room.statics if s[-1] == 7], dtype=np.int64)
    target, = np.flatnonzero((trunks == [5632, 2304, 1536]).all(axis=1))
    src = read_trg(folder/'ASSAULT.TRG', False)
    vertices = read_vertices(src['blob'])
    bark = src['ids'].index(1510)+1  # TR2 1510 is TR1 61 after map_hd.
    parts = []
    for record in struct.iter_unpack('<iffffiiiiii', src['rooms'][98]['r44']):
        kind = record[0]
        if kind not in (0, 7):
            continue
        start, length = record[5:7]
        triangles = np.frombuffer(src['blob'], '<u4', length, 8+start*4).reshape(-1, 3)
        # Compare triangle centroids in XZ. Multiply both sides by three to
        # avoid any rounding near a boundary between adjacent trees.
        centres = vertices['p'][triangles, :3:2].sum(axis=1)
        distance = centres[:, None, :] - 3*trunks[None, :, ::2]
        selected = (distance**2).sum(axis=2).argmin(axis=1) == target
        if kind == 0:
            selected &= vertices['n'][triangles[:, 0], 3] == bark
        ids = np.unique(triangles[selected])
        offsets = src['blob_at']+8+start*4+12*np.flatnonzero(selected)
        parts.append((ids, offsets.astype('<u4')))
    if [(len(v), len(t)) for v, t in parts] != [(705, 894), (2700, 3456)]:
        raise ValueError('unexpected ASSAULT tree selection')
    return parts


def _pose(spec):
    if len(spec) not in (7, 11):
        raise ValueError('invalid tree placement')
    ox, oz, x, y, z, scale, yaw = spec[:7]
    extra = spec[7:] if len(spec) == 11 else (0, 1, 1, 1)
    return ox, oz, x, y, z, scale, math.cos(yaw), math.sin(yaw), *extra


def recipe(game, placements):
    """Grove metadata contains source references and authored transforms."""
    src = read_trg(game/'2/DATA/ASSAULT.TRG', False)
    ni, nv = struct.unpack_from('<II', src['blob'])
    data = bytearray(struct.pack('<4s4I', b'TRE1', src['blob_at'], ni, nv, len(placements)))
    for ids, offsets in prototype(game):
        data += ids.tobytes()
        data += offsets.tobytes()
    for spec in placements:
        data += struct.pack('<12d', *_pose(spec))
    return bytes(data)


def generate(game, placements):
    """Developer-side vertex and index pools in the native generator's order."""
    src = read_trg(game/'2/DATA/ASSAULT.TRG', False)
    ni, = struct.unpack_from('<I', src['blob'])
    indices = np.frombuffer(src['blob'], '<u4', ni, 8)
    vertices = read_vertices(src['blob'])
    parts = []
    for n, (ids, offsets) in enumerate(prototype(game)):
        v = vertices[ids]
        v['p'][:, :3] -= np.array([5632, 2304, 1536], dtype='<i2')
        v['n'][:, 3] = 60+n
        starts = (offsets-src['blob_at']-8)//4
        triangles = indices[starts[:, None]+np.arange(3)]
        local = np.searchsorted(ids, triangles).ravel().astype('<u4')
        parts.append((v, local))
    base = np.concatenate([v for v, _ in parts])
    pattern = np.concatenate([parts[0][1], parts[1][1]+len(parts[0][0])])
    pool = np.empty((len(placements), len(base)), 'V20')
    index = np.empty((len(placements), len(pattern)), '<u4')
    px, py, pz = base['p'][:, :3].T.astype(float)
    nx, _, nz = base['n'][:, :3].T.astype(float)-127
    canopy = slice(len(parts[0][0]), None)
    for i, spec in enumerate(placements):
        ox, oz, x, y, z, scale, ca, sa, height, r, g, b = _pose(spec)
        v = base.copy()
        v['p'][:, 0] = np.rint((px*ca-pz*sa)*scale+x-ox)
        v['p'][:, 1] = np.rint(py*scale+y)
        v['p'][:, 2] = np.rint((px*sa+pz*ca)*scale+z-oz)
        v['n'][:, 0] = np.clip(np.rint(nx*ca-nz*sa+127), 0, 254)
        v['n'][:, 2] = np.clip(np.rint(nx*sa+nz*ca+127), 0, 254)
        if height:
            q = v['p'][canopy, 1]
            q[:] = np.rint(2560+(q.astype(float)-2560+875*scale)*height)
            for attr in ('l', 'c'):
                rgb = v[attr][canopy, :3]
                rgb[:] = np.clip(rgb*[r, g, b], 0, 255)
        pool[i] = packed_vertices(v)
        index[i] = pattern+i*len(base)
    return pool.ravel(), index.ravel()
