"""What the stage server needs beside the films: Lara's Home from the browser viewer's cache, its programs, one folder with all the films' parts.

    python pack.py OUT GAME CACHE FILMS [OVERLAY ...]

GAME holds 1, 2 and 3 (a copy is enough), CACHE is the viewer's (laras_home/look), FILMS a trr_films folder; what lies in the overlays goes over it.
Everything stays on this PC."""
import json
import os
import struct
import subprocess
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
LEAD = HERE.parents[1]


def home(cache, out):
    raw = np.fromfile(cache, np.uint8)
    n = int(raw[:4].view('<u4')[0])
    H = json.loads(raw[4:4 + n].tobytes())
    base = 4 + n
    part = {k: raw[base + a:base + a + b] for k, (a, b) in H['parts'].items()}
    other = set(H['other'])
    rooms = b''.join(struct.pack('<9i', *r[:7], r[8], i in other) for i, r in enumerate(H['rooms']))
    subs = b''.join(struct.pack('<2i4f4i6f', *s) for s in H['subs'])
    parts, first = [], {}
    for k, kind in H['kinds'].items():
        first[k] = len(parts), len(kind['subs'])
        parts += [struct.pack('<i4f4i', *s) for s in kind['subs']]
    items = []
    for i, k, room, x, y, z, yaw, cube, pose in H['items']:
        kind = H['kinds'].get(str(k))
        if not kind:
            continue
        row, rows, rate = kind['poses'][str(pose)] if str(pose) in kind['poses'] else kind['poses']['']
        b = kind['box']
        big = int(np.linalg.norm([max(-b[j], b[j + 3]) for j in range(3)])) + 60
        items.append(struct.pack('<4i4f18f4i', k, *first[str(k)], room, x, y, z, np.radians(yaw), *[(v / 255) ** 2.2 for v in cube], row, rows, rate, big))
    blobs = [part[k] for k in ('small', 'doors', 'vertex', 'index', 'mvertex', 'mindex', 'rows')]
    rows = len(part['rows']) // (H['bones'] * 48)
    with open(out, 'wb') as f:
        f.write(struct.pack('<8s9i6f7i', b'STAGEHM1', len(H['rooms']), len(H['subs']), len(H['tex']), len(items), len(parts), H['bones'], rows, H['turn'], H['sky'], *H['sun'], *[len(b) for b in blobs]))
        f.write(rooms + subs + struct.pack(f'<{len(H["tex"])}i', *H['tex']) + b''.join(items) + b''.join(parts))
        for b in blobs:
            f.write(b.tobytes())
    (Path(out).parent / 'light.bin').write_bytes(part['amb'].tobytes())
    print('home:', len(H['rooms']), 'rooms,', len(items), 'things')


def link(a, b):
    b.parent.mkdir(parents=True, exist_ok=True)
    if b.exists():
        if b.stat().st_size == a.stat().st_size and b.stat().st_mtime == a.stat().st_mtime:
            return
        b.unlink()                                                         # never write through it: it is the same file somewhere else
    os.link(a, b)


def main(out, game, cache, films, *over):
    out = Path(out)
    (out / 'home').mkdir(parents=True, exist_ok=True)
    home(cache, out / 'home' / 'home.bin')
    code = "import(process.argv[1]).then(m=>{const f=require('fs'),o=process.argv[2];for(const [a,b] of [['ROOM_VS','room.vs'],['MODEL_VS','model.vs'],['SOLID_FS','solid.fs'],['CUT_FS','cut.fs']])f.writeFileSync(o+'/'+b,m[a])})"
    subprocess.run(['node', '-e', code, (LEAD / 'laras_home/look/page/glsl.js').as_uri(), str(out / 'home')], check=True)
    n = 0
    for root in (films, *over):
        root = Path(root)
        for f in root.rglob('*'):
            if f.is_file():
                link(f, out / 'films' / f.relative_to(root))
                n += 1
    print('films:', n, 'files')


if __name__ == '__main__':
    main(*sys.argv[1:])
