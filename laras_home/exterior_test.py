"""Compare an assembled Westborough build before and after exterior. Use two DATA folders."""
from pathlib import Path
import struct
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import trg
import trlev
from exterior import PACK, sight_lines


def verify(old, new):
    before = trlev.read_level(old / 'GYM.PHD')
    level = trlev.read_level(new / 'GYM.PHD')
    sight_lines(before.rooms)
    # All room vertices, items, meshes, floor data and collision sectors survive.
    assert trlev.write_tr1(before) == (new / 'GYM.PHD').read_bytes()
    for i, r in enumerate(level.rooms):
        for door in r.portals:
            j = door['room']
            assert 0 <= j < len(level.rooms)
            if i >= 119 or j >= 119:
                assert any(p['room'] == i for p in level.rooms[j].portals)
    a, b = (trg.read_trg(path / 'GYM.TRG', False) for path in (old, new))
    assert a['ids'] == b['ids'] and a['amb'] == b['amb'] and a['nsec'] == b['nsec']
    assert len(a['rooms']) == len(b['rooms']) == len(level.rooms)+1
    assert a['rooms'][-1] == b['rooms'][-1]
    ni, nv = struct.unpack_from('<II', b['blob'])
    orig_i, orig_v = struct.unpack_from('<II', a['blob'])
    assert b['blob'][8:8+4*orig_i] == a['blob'][8:8+4*orig_i]
    assert b['blob'][8+4*ni:8+4*ni+20*orig_v] == a['blob'][8+4*orig_i:]
    index = np.frombuffer(b['blob'], '<u4', ni, 8)
    verts = trg.read_vertices(b['blob'])
    assert len(verts) == nv and index.max() < nv
    assert np.all((verts['n'][orig_v:,3] > 0) & (verts['n'][orig_v:,3] <= len(b['ids'])))
    changed = set()
    for i, room in enumerate(b['rooms']):
        if a['rooms'][i] == room:
            continue
        changed.add(i)
        for r in PACK.iter_unpack(room['r44']):
            for k in (5, 7, 9):
                start, count = r[k:k+2]
                assert 0 <= start <= start+count <= ni and count % 3 == 0
                if start < orig_i or not count:
                    continue
                tri = index[start:start+count].reshape(-1,3)
                added = tri[tri.max(axis=1) >= orig_v]
                assert added.min() >= orig_v
                points = verts['p'][added,:3].astype(int)
                # New detail is local. Catch short-coordinate wrap and bad vertex offsets.
                assert np.ptp(points, axis=1).max() < 8192
    assert {34, 40, 41, 104, 119, 120, 128, 129, 130, 131, 137, 139, 144, 171} <= changed
    print(f'{len(changed)} exterior rooms, {len(level.items)} items, {nv-orig_v} new vertices. ALL PASS')


if __name__ == '__main__':
    verify(Path(sys.argv[1]), Path(sys.argv[2]))
