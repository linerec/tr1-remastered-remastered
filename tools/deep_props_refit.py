"""Retrofit an already split viewer pack. New packs use deep_split directly."""
from pathlib import Path
import shutil
import sys
import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'laras_home/city'))
import deep_split as split
import rooms


def refit(src, dst):
    assert src.resolve() != dst.resolve()
    dst.mkdir(parents=True, exist_ok=True)
    main, top = split.read(src/'rooms.trr')
    sub, low = split.read(src/'deep.trr')
    models = np.frombuffer(top['MODL'][1], rooms.MODEL).copy()
    verts = bytearray(low['VERT'][1])
    indices = bytearray(low['INDX'][1])
    moved = 0
    for m in models:
        if not m['name'].startswith(b'df_') or m['near'] & 2:
            continue
        for first, count, base in [('first', 'count', 'base'), ('clear', 'nclear', 'pad')]:
            if not m[count]:
                continue
            ix = np.frombuffer(top['INDX'][1], '<u4', int(m[count]), 4*int(m[first]))
            a, b = int(ix.min()), int(ix.max())+1
            v = int(m[base])
            m[first], m[base] = len(indices)//4, len(verts)//24
            indices.extend((ix-a).tobytes())
            verts.extend(top['VERT'][1][24*(v+a):24*(v+b)])
        m['near'] |= 2
        moved += 1
    print('Transferred', moved, 'df_ models to deep.trr')
    low['VERT'], low['INDX'] = (24, bytes(verts)), (4, bytes(indices))
    top['MODL'] = rooms.MODEL.itemsize, models.tobytes()
    size = np.frombuffer(top['DEEP'][1], '<u4').copy()
    size[1:3] = len(verts)//24, len(indices)//4
    top['DEEP'] = 4, size.tobytes()
    for name, head, sec in [('rooms.trr', main, top), ('deep.trr', sub, low)]:
        split.write(dst/name, head, sec)
    for path in src.iterdir():
        if path.is_file() and path.name not in ('rooms.trr', 'deep.trr'):
            shutil.copyfile(path, dst/path.name)


if __name__ == '__main__':
    refit(*map(Path, sys.argv[1:]))
