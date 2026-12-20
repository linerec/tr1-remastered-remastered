"""Selectors for classic Home mesh imports. No geometry or colours in metadata."""
import hashlib
import struct

import build_home
import extras
from objimport import MOV, mesh_parts
from trlev import read_level, write_objtex


def _static_ids(src):
    rooms = [src.rooms[i] for i in build_home.EX]
    used = {f[-1] & 32767 for room in rooms for f in room.quads + room.tris}
    indices = {m[0]: m[1] for m in src.staticmeshes}
    objects = sorted({s[-1] for room in rooms for s in room.statics})
    first = [indices[i] for i in objects]
    md = src.meshdata[1]
    for index in first:
        ptr, = struct.unpack_from('<I', src.meshptrs[1], 4*index)
        parts, _ = mesh_parts(md, ptr)
        for key in ('tr', 'tt'):
            at, n, size = parts[key]
            for k in range(n):
                used.add(struct.unpack_from('<H', md, at+(k+1)*size-2)[0] & 32767)
    return first, sorted(used)


def recipe(game, stock, path, source):
    """Yield byte ranges and MSH1 source selectors around the TRR vehicles."""
    gym = stock/'GYM.PHD'
    base = read_level(gym)
    palette = gym.read_bytes().index(base.palette)
    target = read_level(path)
    origin = path.read_bytes().index(target.meshdata[1])
    if (base.meshptrs[0], target.meshptrs[0]) != (172, 1283):
        raise ValueError('classic Home mesh layout has changed')
    ptr = [i for i, in struct.iter_unpack('<I', target.meshptrs[1])] + [len(target.meshdata[1])]
    imported = [('2', 'ASSAULT', None, 0)]
    imported.extend(('1', lv, oid, 1) for lv, oid, _ in extras.IMPORTS)
    imported.extend((i, lv, oid, 2 if slot in extras.FLAT_CLASSIC else 1)
                    for i, lv, oid, slot, _ in extras.IMPORTS_TR2)
    scenery = [('1', 'LEVEL4', None, 2), ('1', 'LEVEL10C', 33, 2),
               ('2', 'BOAT', 32, 3), ('2', 'OPERA', 20, 3), ('3', 'SHORE', 20, 3)]
    for first, last, specs in [(172, 961, imported), (1201, 1283, scenery)]:
        size = ptr[last]-ptr[first]
        groups = []
        total = 0
        previous = None
        for i, lv, oid, mode in specs:
            name = f'{i}/DATA/{lv}.' + ('PHD' if i == '1' else 'TR2')
            if name != previous:
                p = game/name
                level = read_level(p)
                raw = p.read_bytes()
                pal = raw.index(level.palette) if i == '1' else 4
                table = raw.index(write_objtex(level.objtex))
                data = raw.index(level.meshdata[1])
                pointers = raw.index(level.meshptrs[1])
                previous = name
            if mode == 0:
                ids, textures = _static_ids(level)
                static = struct.pack('<2I', len(base.objtex), len(textures))
                static += struct.pack(f'<{len(textures)}H', *textures)
            elif oid is None:
                ids = [next(s[1] for s in level.staticmeshes if s[0] == 34)]
            else:
                _, n, start, *_ = next(m for m in MOV.iter_unpack(level.moveables[1]) if m[0] == oid)
                ids = list(range(start, start+n))
            # The LEVEL4 scenery prop has its origin lowered 13 units.
            shift = 13 if mode == 2 and oid is None else 0
            groups.append(struct.pack('<8I', source(name), pal, table, data, pointers, mode, shift, len(ids))
                          + struct.pack(f'<{len(ids)}H', *ids))
            total += len(ids)
        if total != last-first:
            raise ValueError('unexpected mesh import count')
        header = struct.pack('<4s4I', b'MSH1', source('1/DATA/GYM.PHD'), palette, size, len(groups))
        yield origin+ptr[first], size, header + (static if first == 172 else bytes(8)) + b''.join(groups)


# Reproduced independently from motorbike.classic, borough_traffic, west90,
# cycle_classic, traffic_cabins and vehicles.patch_level's CLASSIC bundle.
# Slots 961..1200 in the pointer table cover these 240 TRR meshes, including
# the initial cars which remain in the blob after the working doors upgrade.
VEHICLE_SHA256 = '2a53809e3b03641559ee21cabb98c7cc820670c50ac72c0e02ed6d484ae50619'


def compile_meshes(compiler):
    """Emit the complete classic mesh and mesh pointer arrays."""
    src = '1/DATA/GYM.PHD'
    gym = compiler.stock/'GYM.PHD'
    path = compiler.target/'DATA/GYM.PHD'
    base, result = read_level(gym), read_level(path)
    old = gym.read_bytes()
    target = path.read_bytes()
    stock_id = compiler.source(src)
    count, meshes = result.meshdata
    n, pointers = result.meshptrs
    md = target.index(meshes)
    mp = target.index(pointers)
    if (md-4, mp, mp+len(pointers)) != (5926166, 6566984, 6572116):
        raise ValueError('classic Home mesh offsets changed')
    if not meshes.startswith(base.meshdata[1]) or not pointers.startswith(base.meshptrs[1]):
        raise ValueError('classic stock mesh data changed')
    (a, size_a, meta_a), (b, size_b, meta_b) = recipe(compiler.game, compiler.stock, path, compiler.source)
    if a != md+len(base.meshdata[1]) or b+size_b != mp-4:
        raise ValueError('classic import boundaries changed')
    vehicles = target[a+size_a:b]
    if hashlib.sha256(vehicles).hexdigest() != VEHICLE_SHA256:
        raise ValueError('unverified classic vehicle models')
    # Offsets are computed by the developer builder, never raw mesh data.
    offsets = pointers[len(base.meshptrs[1]):]
    lines = [f'word {count & 65535}', f'word {count >> 16}',
             f'copy {stock_id} {old.index(base.meshdata[1])} {len(base.meshdata[1])}',
             f'meshes {compiler.payload(meta_a)}',
             f'copy {compiler.payload(vehicles)} 0 {len(vehicles)}',
             f'meshes {compiler.payload(meta_b)}',
             f'word {n & 65535}', f'word {n >> 16}',
             f'copy {stock_id} {old.index(base.meshptrs[1])} {len(base.meshptrs[1])}',
             f'copy {compiler.payload(offsets)} 0 {len(offsets)}']
    return [(md-4, mp+len(pointers), lines)]
