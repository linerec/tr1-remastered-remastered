"""Resolve classic imported meshes to texture IDs in objimport.Importer order.

Only level selectors, palette/table offsets and texture indices go into the
recipe. The game-side packer reads UV coordinates and pixels from each
validated source and computes the destination palette lookup itself.
"""
import struct

import extras
from objimport import MOV, mesh_parts
from trlev import read_level, write_objtex


def _ids(level, object_id):
    _, count, first, *_ = next(row for row in MOV.iter_unpack(level.moveables[1])
                                if row[0] == object_id)
    md = level.meshdata[1]
    for index in range(first, first+count):
        offset, = struct.unpack_from('<I', level.meshptrs[1], 4*index)
        parts, _ = mesh_parts(md, offset)
        for group in ('tr', 'tt'):
            start, n, size = parts[group]
            for face in range(n):
                tex, = struct.unpack_from('<H', md, start+(face+1)*size-2)
                yield tex & 32767


def recipe(game, stock, source):
    """PGS1, TR1 GYM palette selector + offset, then groups of texture IDs."""
    dst = stock/'GYM.PHD'
    palette = dst.read_bytes().index(read_level(dst).palette)
    imports = [('1', lv, oid) for lv, oid, _ in extras.IMPORTS]
    imports.extend((i, lv, oid) for i, lv, oid, slot, _ in extras.IMPORTS_TR2
                   if slot not in extras.FLAT_CLASSIC)
    seen = set()
    groups = []
    previous = None
    for i, lv, oid in imports:
        name = f'{i}/DATA/{lv}.' + ('PHD' if i == '1' else 'TR2')
        if name != previous:
            p = game/name
            level = read_level(p)
            raw = p.read_bytes()
            pal = raw.index(level.palette) if i == '1' else 4
            table = raw.index(write_objtex(level.objtex))
            previous = name
        ids = []
        for tex in _ids(level, oid):
            if (name, tex) not in seen:
                seen.add((name, tex))
                ids.append(tex)
        if ids:
            groups.append(struct.pack('<4I', source(name), pal, table, len(ids)) +
                          struct.pack(f'<{len(ids)}H', *ids))
    if len(seen) != 2567:
        raise ValueError('classic Home object import table has changed')
    return struct.pack('<4sIII', b'PGS1', source('1/DATA/GYM.PHD'), palette, len(groups)) + b''.join(groups)
