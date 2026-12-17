"""Inspect assembled Home geometry without modifying the level or reading saves.

python -B -I model_audit.py BUILD ITEM inventory.csv
The ITEM directory can be the whole installed library, including unused assets.
Axis alignment is a triage measure, not a quality score. Walls and floors
should be planar. Inspect silhouette, scale, placement and purpose in game.
"""
import argparse
import csv
import struct
import sys
from collections import Counter, defaultdict
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import meshview
import trg
import trlev


def inspect(points, faces):
    if not len(faces):
        return 0, 0, 0
    triangles = points[faces].astype(np.float64)
    a, b, c = triangles.transpose(1, 0, 2)
    normals = np.cross(b-a, c-a)
    size = np.linalg.norm(normals, axis=1)
    live = size > 1e-7
    flat = (np.max(abs(normals), axis=1) >= .99999*size) & live
    return len(size), int((~live).sum()), int(flat.sum())


def geometry(path):
    """Return the stored vertex positions and triangle indices before posing."""
    data = path.read_bytes()
    if len(data) == 24 and data[:4] == b'TRM\x02':
        return np.empty((0,3)), np.empty((0,3),int)
    if not data.startswith(b'TRM'):
        raise ValueError('Invalid header')
    def count(offset):
        return struct.unpack_from('<I', data, offset)[0]
    offset = 8 + count(4)*44
    offset = (offset+4+2*count(offset)+3) & ~3
    bones = count(offset)
    offset += 4
    if bones:
        offset += 48*bones
        offset += 4+8*count(offset)
        tracks = count(offset)
        offset += 4+4*tracks
        offset += 4+48*tracks*(count(offset) & 65535)
    ni, nv = struct.unpack_from('<II', data, offset)
    ix = np.frombuffer(data, '<u2', ni, offset+8).reshape(-1, 3)
    pos = (offset+8+2*ni+3) & ~3
    if not nv:
        raise ValueError('Missing vertices')
    stride, extra = divmod(len(data)-pos, nv)
    if stride not in (24, 30) or extra:
        raise ValueError('Unexpected vertex size')
    v = np.ndarray((nv,3), '<f4', buffer=data, offset=pos, strides=(stride,4))
    if not np.isfinite(v).all() or abs(v).max()>1e6:
        raise ValueError('Invalid geometry')
    return v, ix


def inventory(build, folder, bindings=None):
    level = trlev.read_level(build/'GYM.PHD')
    table = trg.read_trg(build/'GYM.TRG', False)
    blob = table['blob']
    ix = np.frombuffer(blob, '<u4', struct.unpack_from('<I', blob)[0], 8)
    v = trg.read_vertices(blob)['p'][:, :3]
    assert len(table['rooms']) == len(level.rooms)+1
    for i, room in enumerate(level.rooms):
        records = list(struct.iter_unpack('<i4f6i', table['rooms'][i]['r44']))
        counts = np.zeros(3, dtype=np.int64)
        for row in records:
            for offset, length in zip(row[5::2], row[6::2]):
                if length:
                    if offset<0 or length<0 or offset+length>len(ix):
                        raise ValueError(f'Bad index span in room {i}')
                    counts += inspect(v, ix[offset:offset+length].reshape(-1, 3))
        yield ('room', i, *counts, f'{len(room.quads)} classic quads, {len(room.statics)} statics')
        for j, (x, y, z, yaw, _, model) in enumerate(room.statics):
            yield ('static', f'{i}.{j}', '', '', '', f'static {model} in room {i} at {x} {y} {z} yaw {yaw}')
    for i, (obj, room, x, y, z, yaw, *_) in enumerate(level.items):
        yield ('instance', i, '', '', '', f'object {obj} in room {room} at {x} {y} {z} yaw {yaw}')
    owner = defaultdict(list)
    for obj, n, start, *_ in struct.iter_unpack('<IHHIIH', level.moveables[1]):
        for j in range(n):
            owner[start+j].append(f'object {obj}.{j}')
    for obj, idx, *_ in level.staticmeshes:
        owner[idx].append(f'static {obj}')
    for i, (offset,) in enumerate(struct.iter_unpack('<I', level.meshptrs[1])):
        verts, polys = meshview.parse_mesh(level.meshdata[1], offset)
        faces = [list((ids[0], ids[j], ids[j+1])) for _, ids, _ in polys for j in range(1, len(ids)-1)]
        yield ('classic', i, *inspect(verts, faces), ', '.join(owner[i]))
    aliases = defaultdict(list)
    if bindings:
        for line in bindings.read_text(encoding='ascii').splitlines():
            slot, sep, name = line.partition('=')
            if sep:
                aliases[name.strip().upper()].append(slot.strip())
    for path in sorted(folder.glob('*.TRM')):
        try:
            yield ('library', path.name, *inspect(*geometry(path)), ', '.join(aliases[path.stem.upper()]))
        except (IndexError, ValueError, struct.error) as exc:
            yield ('unreadable', path.name, '', '', '', str(exc))


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('build', type=Path)
    ap.add_argument('items', type=Path)
    ap.add_argument('report', type=Path)
    ap.add_argument('--bindings', type=Path, help='Optional GYM.MAP for explicit slot names')
    args = ap.parse_args()
    totals = Counter()
    with args.report.open('w', encoding='utf-8', newline='') as out:
        writer = csv.writer(out, lineterminator='\n')
        writer.writerow(('kind', 'id', 'triangles', 'collapsed', 'axis_aligned', 'notes'))
        for entry in inventory(args.build, args.items, args.bindings):
            writer.writerow(entry)
            totals[entry[0]] += 1
    print(dict(totals))
    if totals['unreadable']:
        raise SystemExit('One or more models could not be inspected')
